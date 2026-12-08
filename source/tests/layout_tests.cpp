#include "../view.h"
#include "../individual.h"
#include <cstdio>
#include <cassert>
#include <initializer_list>
using namespace ui;
using namespace dusk;
bool visible(int i,int page,int count) {
    if (isCredit(i) || i==StartAtLogin || i==StartInTray) return page==SettingsTab;
    if (i==Support) return page==CookieTab;
    if (i>=Off && i<=High) return page==DesktopTab;
    if (i==Slider) return page==DesktopTab;
    if (rowSlider(i)) return page==IndividualTab && count>i-Row0;
    if (i==Identify || i==ClearAll) return page==IndividualTab;
    if (i==Refresh) return page==IndividualTab && count<=maxRows;
    if (i==Prev || i==Next) return page==IndividualTab && count>maxRows;
    return true;
}
bool intersects(Box a,Box b) {
    return a.x < b.x+b.w && a.x+a.w > b.x && a.y < b.y+b.h && a.y+a.h > b.y;
}
int main(int argc,char**) {
    for (int page : {DesktopTab,IndividualTab,CookieTab,SettingsTab}) for(int count=0;count<=32;++count) {
        bool individual=page==IndividualTab,settings=page==SettingsTab;
        for (int dpi : {96,120,144,168,192,216,240,288,384}) {
            auto px=[dpi](int n) {return (dpi*n+48)/96;};
            auto scaled=[px](Box b) {return Box{px(b.x),px(b.y),px(b.w),px(b.h)};};
            for (int id=DesktopTab;id<LastId;id++) {
                assert(visibleOn(id,page,count)==visible(id,page,count));
                if (rowSlider(id)) {
                    Levels levels;levels.count=count;
                    for(int p=0;p<levels.pages();++p)
                        assert(visibleOn(id,page,count,p)==(individual && levels.index(p,id-Row0)>=0));
                }
                if (!visible(id,page,count)) continue;
                auto a=scaled(control(id,page,count));
                if (dpi==96 && argc>1) printf("%d %d %d %d %d %d %d\n",page,count,id,a.x,a.y,a.w,a.h);
                assert(a.x>=0 && a.y>=0 && a.w>0 && a.h>0);
                assert(a.x+a.w<=px(width) && a.y+a.h<=px(pageHeight(page,count)));
                for (int j=id+1;j<LastId;j++) if (visible(j,page,count))
                    assert(!intersects(a,scaled(control(j,page,count))));
                if (individual && count>0 && rowSlider(id)) {
                    int y=rowLabel(id-Row0,count);
                    assert(px(y+25)<=a.y);
                    assert(a.y+a.h<=px(pageHeight(IndividualTab,count)-137));
                }
                if (settings) {
                    Box hint=scaled({24,187,392,25}), heading=scaled({24,212,392,29});
                    assert(!intersects(a,hint) && !intersects(a,heading));
                    if (isCredit(id)) assert(a.y+a.h<px(pageHeight(SettingsTab,count)-64));
                }
                if (page==CookieTab) {
                    assert(!isSlider(id) && !isCredit(id));
                    assert(!intersects(a,scaled({24,65,392,115})));
                    assert(!intersects(a,scaled({24,241,392,25})));
                }
                if (!isSlider(id)) continue;
                int w=a.w,edge=px(12),mx=maxDim,old=0;
                assert(hit(-100,edge,w,mx)==0 && hit(w+50,edge,w,mx)==mx);
                for (int x=0;x<=w;x++) {
                    int n=hit(x,edge,w,mx);
                    assert(n>=old && n-old<=1 && n<=mx);old=n;
                }
                assert(hit(w/2,edge,w,mx)==mx/2);
            }
        }
    }
    if (argc==1) puts("pass  |  all four pages, 0 to 32 displays, sliders, Cookie and credits at 100% to 400% scale");
}
