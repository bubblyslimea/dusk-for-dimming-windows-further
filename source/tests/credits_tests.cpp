#include "../view.h"
#include <cassert>
#include <cwchar>
#include <cstdio>
#include <initializer_list>
using namespace ui;
struct Canvas {
    int w,h,words=0,marks=0;
    void bounds(int x,int y,int width,int height)const {
        assert(x>=0 && y>=0 && width>0 && height>0 && x+width<=w && y+height<=h);
    }
    void box(int x,int y,int width,int height,int r,Ink) {
        bounds(x,y,width,height);assert(r>=0);++marks;
    }
    void line(int x,int y,int a,int b,Ink) {
        bounds(x,y,1,1);bounds(a,b,1,1);++marks;
    }
    void text(const wchar_t* t,int x,int y,int width,int height,Font,Ink,Align=Align::left) {
        assert(t && *t);bounds(x,y,width,height);++words;
    }
};
int main(){
    int links=0,copies=0;
    for (int id=DesktopTab-1;id<=OpenMonitors+32;id++){
        auto c=creditFor(id);
        if(!isCredit(id)){assert(!c.target && (id<Creator || id>Project));continue;}
        assert(*c.heading && *c.detail && *c.accessible && c.target);
        if(c.action==CreditAction::browser) {
            ++links;assert(wcsncmp(c.target,L"https://",8)==0);
        } else {
            ++copies;assert(id==Discord && wcscmp(c.target,L"mushyslimea")==0);
        }
        auto b=control(id,SettingsTab,3);
        for (bool copied:{false,true}) {
            Canvas canvas{b.w,b.h};
            surface(canvas,b.w,b.h,{false,false,false,false,true,false});
            creditCard(canvas,id,copied);assert(canvas.words==2 && canvas.marks>=4);
        }
    }
    assert(links==3 && copies==1);
    assert(!wcscmp(creditFor(Creator).target,L"https://github.com/bubblyslimea"));
    assert(!wcscmp(creditFor(Inspiration).target,L"https://www.nelsonpires.com/software/dimmer"));
    assert(!wcscmp(creditFor(Project).target,L"https://github.com/bubblyslimea/dusk-for-dimming-windows-further"));
    assert(!wcscmp(tabs[CookieTab-DesktopTab],L"Cookie"));
    assert(!isCredit(Support) && !isCredit(CookieTab));
    for(int tab=DesktopTab;tab<=SettingsTab;++tab) {
        for(int id=DesktopTab;id<=OpenMonitors;++id) {
            assert(!supportLink(tab,id,false));
            auto url=supportLink(tab,id,true);
            if (tab==CookieTab && id==Support)
                assert(url && !wcscmp(url,L"https://ko-fi.com/ririfuji"));
            else assert(!url);
        }
    }
    for(bool failed:{false,true}) {
        Canvas note{width,pageHeight(CookieTab,3)};
        cookiePage(note,failed);
        assert(note.words==3 && note.marks>0);
        auto r=control(Support,CookieTab,3);
        Canvas link{r.w,r.h};
        supportButton(link,Ink::deep);
        assert(link.words==1 && link.marks==3);
    }
    for(int i=0;i<16;i++){
        Canvas canvas{392,54};startupCard(canvas,i&1,i&2,i&4,i&8);
        assert(canvas.words==2 && canvas.marks==2);
    }
    Canvas page{width,pageHeight(SettingsTab,1)};
    settingsHeader(page,nullptr);footer(page,page.h,true);assert(page.words==4);
    puts("pass  |  credit targets, Discord copy states, Cookie drawing and explicit Ko-fi activation");
}
