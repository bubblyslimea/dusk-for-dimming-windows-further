#pragma once
#include <stdint.h>
#include <math.h>

// The color transform multiplies RGB only. Alpha and the homogeneous
// coordinate stay at one. Keep at least 10% signal even at the darkest preset.
namespace dusk {
constexpr int maxDim = 90;
inline int limit(int n, int lo, int hi) {
    return n < lo ? lo : n > hi ? hi : n;
}
struct Matrix { float v[5][5]; };
static_assert(sizeof(Matrix) == 25 * sizeof(float), "MAGCOLOREFFECT layout");
inline Matrix filter(int percent) {
    Matrix m = {};
    float gain = (100 - limit(percent, 0, maxDim)) / 100.f;
    for (int i = 0; i < 5; ++i) m.v[i][i] = i < 3 ? gain : 1.f;
    return m;
}
inline bool equal(const Matrix &a, const Matrix &b) {
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 5; ++c)
            if (!(fabsf(a.v[r][c] - b.v[r][c]) <= 0.0001f)) return false;
    return true;
}

enum class Result { ok, unavailable, occupied, readFailed, writeFailed, changed };
struct Desktop {
    int amount = 0;
    Matrix last = filter(0);
    bool owned = false;

    // Never compound a filter. If a different client wrote to the desktop,
    // give it priority, including on reset and exit.
    template<class Device> Result set(Device &api, int next) {
        next = limit(next, 0, maxDim);
        if (!owned && !next) return Result::ok;
        if (!api.ready()) return Result::unavailable;
        Matrix current = {};
        if (!api.get(current)) return Result::readFailed;
        if (owned && !equal(last, current)) {
            owned = false;
            amount = 0;
        }
        if (!owned && !equal(current, filter(0))) return Result::occupied;
        if (!owned && !next) return Result::ok;
        Matrix target = filter(next);
        if (!equal(current, target) && !api.put(target)) return Result::writeFailed;
        last = target;
        amount = next;
        owned = next != 0;
        Matrix check = {};
        if (!api.get(check)) return Result::readFailed;
        if (!equal(check, target)) {
            amount = 0;
            owned = false;
            return Result::changed;
        }
        return Result::ok;
    }
    // Observe an external change, never fight another writer on a timer.
    template<class Device> Result observe(Device &api) {
        if (!owned) return Result::ok;
        Matrix current = {};
        if (!api.get(current)) return Result::readFailed;
        if (equal(current, last)) return Result::ok;
        amount = 0;
        owned = false;
        return Result::changed;
    }
};
} // namespace dusk
