#pragma once
#include "core.h"

namespace dusk {
constexpr int unit=10000;
constexpr int maxScreens=32;
constexpr int maxRows=3;

// The existing desktop matrix is shared. Each screen only needs the fraction
// left over, e.g. 25% and 55% use a shared 25% plus 40% on the second screen.
inline int remainingGain(int target,int shared) {
    shared=limit(shared,0,maxDim);
    target=limit(target,shared,maxDim);
    const int base=100-shared;
    return ((100-target)*unit+base/2)/base;
}
inline int opacity(int remaining,int curveGain) {
    curveGain=limit(curveGain,1,unit);
    return limit(((curveGain-remaining)*255+curveGain/2)/curveGain,0,230);
}
inline int preferredGain(int desired) {
    // A conservative lower bound for a temporary SDR output curve.
    return limit(desired,5100,unit);
}
struct Levels {
    int count=0;
    int value[maxScreens]={};
    void all(int n) {
        for (int i=0;i<count;++i) value[i]=limit(n,0,maxDim);
    }
    void change(int i,int n) {
        if (i>=0 && i<count) value[i]=limit(n,0,maxDim);
    }
    int minimum() const {
        int lo=count ? value[0] : 0;
        for (int i=1;i<count;++i) if (value[i]<lo) lo=value[i];
        return lo;
    }
    int maximum() const {
        int hi=0;
        for (int i=0;i<count;++i) if (value[i]>hi) hi=value[i];
        return hi;
    }
    bool mixed() const {return minimum()!=maximum();}
    int index(int page,int row) const {
        int i=page*maxRows+row;
        return page>=0 && row>=0 && row<maxRows && i<count ? i : -1;
    }
    int pages() const {return count ? (count+maxRows-1)/maxRows : 1;}
};
inline uint64_t hashName(const wchar_t *name) {
    uint64_t h=14695981039346656037ULL;
    for (;*name;++name) {
        wchar_t c=*name;
        if (c>=L'a' && c<=L'z') c-=L'a'-L'A';
        h=(h^uint64_t(c))*1099511628211ULL;
    }
    return h;
}
struct Ramp {
    uint16_t v[3][256]{};
    bool close(const Ramp &other,int tolerance=0) const {
        for (int c=0;c<3;++c) for (int i=0;i<256;++i) {
            int d=int(v[c][i])-other.v[c][i];
            if (d>tolerance || d< -tolerance) return false;
        }
        return true;
    }
    bool neutral() const {
        // Respect custom calibration, night shifts and nonstandard readbacks.
        for (int i=0;i<256;++i) {
            int d=int(v[0][i])-i*257;
            if (d>256 || d< -256 || v[0][i]!=v[1][i] || v[1][i]!=v[2][i]) return false;
            if (i && v[0][i]<v[0][i-1]) return false;
        }
        return true;
    }
    Ramp scale(int gain) const {
        Ramp out;
        for (int c=0;c<3;++c) for (int i=0;i<256;++i)
            out.v[c][i]=uint16_t((int(v[c][i])*gain+unit/2)/unit);
        return out;
    }
};
static_assert(sizeof(Ramp)==3*256*2,"Win32 gamma table size");
struct OutputCurve {
    Ramp original, last;
    int gain=unit;
    bool blocked=false;
    bool active() const {return gain!=unit;}
    void relinquish() {gain=unit;blocked=true;}
    template<class Device> bool check(Device &dev) {
        if (!active()) return true;
        Ramp current;
        if (!dev.read(current)) return false;
        if (!current.close(last)) {relinquish();return false;}
        return true;
    }
    template<class Device> bool release(Device &dev) {
        if (!active()) return true;
        Ramp current;
        if (!dev.read(current)) return false;
        if (!current.close(last)) {relinquish();return true;}
        dev.write(original);
        if (!dev.read(current)) return false;
        if (current.close(original,256)) {gain=unit;return true;}
        if (!current.close(last)) {relinquish();return false;}
        return false;
    }
    // No write on HDR/unknown outputs or on an existing non-neutral curve.
    // Never re-scale our own output. Verify the result because the Windows
    // driver may silently decline a gamma change even after returning TRUE.
    template<class Device> bool adjust(Device &dev,int requested,bool allow,bool preview) {
        const int next=allow && !blocked ? preferredGain(requested) : unit;
        if (next==gain) return true;
        if (preview && gain>=requested && allow) return true;
        if (preview || next==unit) return release(dev);
        Ramp before;
        if (!dev.read(before)) {blocked=true;return !active();}
        if (active()) {
            if (!before.close(last)) {relinquish();return true;}
        } else {
            if (!before.neutral()) {blocked=true;return true;}
            original=before;
        }
        Ramp target=original.scale(next);
        bool accepted=dev.write(target);
        Ramp readback;
        if (!dev.read(readback)) {
            // If a write may have succeeded, retain ownership information for
            // a conditional restore when the driver becomes readable again.
            if (accepted) {last=target;gain=next;}
            blocked=true;
            return release(dev);
        }
        if (readback.close(target,256) && !readback.close(before)) {
            gain=next;last=readback;return true;
        }
        blocked=true;
        if (readback.close(before)) return release(dev);
        // Some devices quantize by more than one 8-bit code. Only roll back
        // values still close to our most recent request.
        if (readback.close(target,768)) {gain=next;last=readback;return release(dev);}
        relinquish();return true;
    }
};
} // namespace dusk
