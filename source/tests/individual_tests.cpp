#include "../individual.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
using namespace dusk;
static Ramp identity() {
    Ramp r;
    for(int i=0;i<256;++i) for(auto &channel:r.v) channel[i]=uint16_t(i*257);
    return r;
}
struct Driver {
    Ramp state=identity();
    int reads=0,writes=0,failedRead=-1;
    bool pretend=false, fail=false,quantize=false;
    bool read(Ramp &v) {++reads;v=state;return reads!=failedRead;}
    bool write(Ramp &v) {
        ++writes;if(fail) return false;
        if (!pretend) {
            state=v;
            if (quantize) for(auto &channel:state.v) for(auto &n:channel) n&=0xff00;
        }
        return true;
    }
};
static void confirm(int target,int common,int applied) {
    int want=remainingGain(target,common);
    int alpha=opacity(want,applied);
    double rendered=(100-common)*(applied/double(unit))*(1-alpha/255.0);
    assert(std::abs(rendered-(100-target))<0.21);
    assert(alpha>=0 && alpha<=230);
}
int main() {
    for(int s=0;s<=90;++s) for(int n=s;n<=90;++n) {
        int v=remainingGain(n,s);
        assert(v>=1000 && v<=unit);
        confirm(n,s,unit);
        confirm(n,s,preferredGain(v));
        if (n==s) assert(v==unit);
        if (v>=5100) assert(opacity(v,preferredGain(v))==0);
    }
    assert(remainingGain(55,25)==6000);
    assert(hashName(L"MonitorA")==hashName(L"MONITORA"));
    assert(hashName(L"MonitorA")!=hashName(L"MonitorB"));
    for(int n=1;n<=maxScreens;++n) {
        Levels l;l.count=n;
        for(int j=0;j<n;++j) assert(l.index(j/maxRows,j%maxRows)==j);
        assert(l.index(l.pages(),0)==-1 && l.index(-1,0)==-1);
        l.all(35);assert(l.minimum()==35 && l.maximum()==35 && !l.mixed());
        for(int i=0;i<n;++i) {
            Levels before=l;
            l.change(i,(i*17+3)%91);
            for(int j=0;j<n;++j) if(i!=j) assert(l.value[j]==before.value[j]);
        }
        l.all(0);assert(l.minimum()==0 && l.maximum()==0);
    }
    OutputCurve c;Driver d;
    assert(c.adjust(d,7500,false,false) && !c.active() && !d.writes && !d.reads);
    assert(c.adjust(d,7500,true,true) && !d.writes);
    assert(c.adjust(d,7500,true,false) && c.gain==7500 && d.writes==1);
    assert(c.adjust(d,7500,true,false) && d.writes==1);
    assert(c.adjust(d,5500,true,false) && d.state.close(identity().scale(5500)));
    assert(c.adjust(d,1000,true,false) && c.gain==5100);
    assert(c.adjust(d,9600,true,true) && !c.active() && d.state.close(identity()));
    assert(c.adjust(d,6600,true,false) && c.active());
    d.state=identity().scale(8250);
    auto external=d.state;
    assert(!c.check(d) && !c.active() && c.blocked);
    assert(c.release(d) && d.state.close(external));
    d=Driver{};c=OutputCurve{};d.state.v[2][170]=105;
    assert(c.adjust(d,7000,true,false) && !d.writes && !c.active() && c.blocked);
    d=Driver{};c=OutputCurve{};d.pretend=true;
    assert(c.adjust(d,7300,true,false) && !c.active() && c.blocked && d.writes==1);
    d=Driver{};c=OutputCurve{};d.fail=true;
    assert(c.adjust(d,7500,true,false) && !c.active() && c.blocked);
    d=Driver{};c=OutputCurve{};d.quantize=true;
    assert(c.adjust(d,7500,true,false) && c.active());
    assert(c.release(d) && d.state.close(identity(),256));
    d=Driver{};c=OutputCurve{};d.failedRead=2;
    assert(c.adjust(d,7500,true,false) && !c.active() && d.state.close(identity()));
    d=Driver{};c=OutputCurve{};
    assert(c.adjust(d,6000,true,false) && c.active());
    d.pretend=true;
    assert(!c.release(d) && c.active());
    d.pretend=false;
    assert(c.release(d) && !c.active() && d.state.close(identity()));
    // Simulate three independent displays, an SDR output, an HDR display and
    // a driver that accepts writes but does not change the color table.
    Driver devices[3];devices[2].pretend=true;
    OutputCurve curves[3];Levels group;group.count=3;
    for (int k=0;k<400;++k) {
        int j=k%3;
        Levels before=group;group.change(j,(k*37)%91);
        for (int i=0;i<3;++i) {
            if (i!=j) assert(before.value[i]==group.value[i]);
            int left=remainingGain(group.value[i],group.minimum());
            assert(curves[i].adjust(devices[i],left,i!=1,false));
            confirm(group.value[i],group.minimum(),curves[i].gain);
        }
        assert(!devices[1].reads && !devices[1].writes);
    }
    for(int i=0;i<3;++i) {
        assert(curves[i].release(devices[i]));
        assert(devices[i].state.close(identity()));
    }
    puts("PASS: all 4,186 dimming pairs, 400 three-display changes, SDR/HDR, silent failures, calibration, reset and paging.");
}
