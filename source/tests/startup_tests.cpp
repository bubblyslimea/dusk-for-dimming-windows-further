#include "../startup.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace dusk;
struct Links {
    LinkState state=LinkState::absent;
    int installs=0,removes=0;
    bool fail=false,silent=false;
    LinkState inspect() const {return state;}
    bool install(LinkState old) {
        assert(old==state);
        assert(old==LinkState::absent || old==LinkState::otherCopy);
        ++installs;
        if (!fail && !silent) state=LinkState::current;
        return !fail;
    }
    bool removeOwned() {
        assert(state==LinkState::current);
        ++removes;
        if (!fail && !silent) state=LinkState::absent;
        return !fail;
    }
};
struct TraySetting {
    bool stored=false,fail=false,silent=false;
    bool write(bool on) {if (!fail && !silent) stored=on;return !fail;}
    bool read(bool) const {return stored;}
};
int main() {
    Links links;
    assert(links.inspect()==LinkState::absent && !links.installs);
    assert(setLogin(links,LinkState::absent,true));
    assert(links.state==LinkState::current && links.installs==1);
    assert(setLogin(links,LinkState::current,true) && links.installs==1);
    assert(setLogin(links,LinkState::current,false) && links.removes==1);
    assert(setLogin(links,LinkState::absent,false) && links.removes==1);
    links.state=LinkState::otherCopy;
    assert(!setLogin(links,LinkState::otherCopy,false) && links.removes==1);
    assert(setLogin(links,LinkState::otherCopy,true) && links.installs==2);
    for (LinkState s:{LinkState::unrelated,LinkState::unavailable}) {
        links.state=s;
        assert(!canToggleLogin(s));
        for(bool on:{true,false}) {
            assert(!setLogin(links,s,on));
            assert(!setLogin(links,LinkState::current,on));
            assert(links.state==s && links.installs==2 && links.removes==1);
        }
    }
    for (bool fail:{true,false}) {
        links=Links{};links.fail=fail;links.silent=!fail;
        assert(!setLogin(links,LinkState::absent,true));
        links.state=LinkState::current;
        assert(!setLogin(links,LinkState::current,false));
    }
    bool pref=false;
    TraySetting ini;
    assert(shouldOpen(pref,false));
    assert(setTrayPreference(ini,pref,true) && pref);
    assert(!shouldOpen(pref,false) && shouldOpen(pref,true));
    ini.fail=true;
    assert(!setTrayPreference(ini,pref,false) && pref);
    ini.fail=false;ini.silent=true;
    assert(!setTrayPreference(ini,pref,false) && pref);
    ini.silent=false;
    assert(setTrayPreference(ini,pref,false) && !pref);
    for(bool login:{false,true}) for(bool hidden:{false,true}) {
        links=Links{};ini=TraySetting{};
        assert(setLogin(links,links.state,login));
        assert(setTrayPreference(ini,pref,hidden));
        assert((links.state==LinkState::current)==login);
        assert(shouldOpen(ini.read(false),false)==!hidden);
        assert(shouldOpen(ini.read(false),true));
    }
    TrayWait wait;
    for(int i=0;i<TrayWait::limit;++i) assert(!wait.attempt(false,true));
    assert(wait.attempt(false,true));
    assert(!wait.attempt(true,true) && wait.failures==0);
    assert(!wait.attempt(false,true) && !wait.attempt(true,true));
    assert(!wait.attempt(false,false) && wait.failures==0);
    puts("PASS: per-user startup toggle, unrelated items, stale changes, write failures, four preference combinations, Shift override and slow tray.");
}
