#include "../core.h"
#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <limits>
using namespace dusk;
struct SimDesktop {
    bool online = true, reading = true, writing = true, ignore = false;
    int writes = 0, reads = 0, badRead = -1;
    Matrix state = filter(0);
    bool ready() { return online; }
    bool get(Matrix &m) { ++reads; m = state; return reading && reads != badRead; }
    bool put(Matrix &m) { ++writes; if (!writing) return false; if (!ignore) state = m; return true; }
};
int main() {
    for (int d = -200; d <= 300; ++d) {
        Matrix m = filter(d);
        float expected = d <= 0 ? 1.f : d >= 90 ? 0.1f : (100-d)/100.f;
        for (int i=0;i<5;++i) for (int j=0;j<5;++j)
            assert(m.v[i][j] == (i == j ? (i < 3 ? expected : 1.f) : 0.f));
    }
    Matrix bad = filter(0); bad.v[0][0] = std::numeric_limits<float>::quiet_NaN();
    assert(!equal(bad, filter(0)));
    Desktop d; SimDesktop a;
    assert(d.set(a, 0) == Result::ok && a.writes == 0);
    assert(d.set(a, 30) == Result::ok && d.amount == 30 && equal(a.state,filter(30)));
    assert(d.set(a, 30) == Result::ok && a.writes == 1);
    assert(d.set(a, 60) == Result::ok && equal(a.state,filter(60)));
    assert(d.set(a, 900) == Result::ok && d.amount == 90);
    assert(d.set(a, 0) == Result::ok && !d.owned && equal(a.state,filter(0)));
    a.state = filter(12);
    assert(d.set(a, 55) == Result::occupied && equal(a.state,filter(12)));
    a.state = filter(0);
    assert(d.set(a, 20) == Result::ok);
    a.state = filter(62);
    assert(d.set(a, 0) == Result::occupied && !d.owned && equal(a.state,filter(62)));
    a.state = filter(0);
    a.online = false; assert(d.set(a, 10) == Result::unavailable);
    a.online = true; a.reading = false; assert(d.set(a, 10) == Result::readFailed);
    a.reading = true; a.writing = false; assert(d.set(a, 10) == Result::writeFailed && !d.owned);
    a.writing = true; a.ignore = true; assert(d.set(a, 10) == Result::changed && !d.owned);
    a.ignore = false; a.badRead = a.reads + 2;
    assert(d.set(a, 35) == Result::readFailed && d.owned);
    assert(d.set(a, 0) == Result::ok && equal(a.state,filter(0)));
    assert(d.set(a, 50) == Result::ok);
    a.state = filter(0);
    int savedWrites = a.writes;
    assert(d.observe(a) == Result::changed && a.writes == savedWrites && !d.owned);
    puts("PASS: color matrices, filter ownership, reset and failure handling.");
}
