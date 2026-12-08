// Render the controls with example display data, without touching a real display
#include "../source/view.h"
#include <fstream>
#include <cwchar>
#include <string>
#include <cstdio>
#include <iostream>
using namespace ui;
using std::string;
string color(Ink c) {
    char v[16];std::snprintf(v,sizeof v,"#%06x",rgb(c));return v;
}
struct Svg {
    std::ostream& o;
    int dx=0,dy=0;
    void box(int x,int y,int w,int h,int radius,Ink c) {
        o<<"<rect x='"<<dx+x<<"' y='"<<dy+y<<"' width='"<<w<<"' height='"<<h
         <<"' rx='"<<radius<<"' fill='"<<color(c)<<"'/>\n";
    }
    void line(int x,int y,int x2,int y2,Ink c) {
        o<<"<path d='M"<<dx+x<<" "<<dy+y<<"L"<<dx+x2<<" "<<dy+y2
         <<"' fill='none' stroke='"<<color(c)<<"' stroke-width='1.7' stroke-linecap='round'/>\n";
    }
    void text(const wchar_t *s,int x,int y,int w,int h,Font f,Ink c,Align align=Align::left) {
        const char* anchor=align==Align::left?"start":align==Align::center?"middle":"end";
        const int tx=x+dx+(align==Align::right?w:align==Align::center?w/2:0);
        o<<"<text x='"<<tx<<"' y='"<<dy+y+h*.5+size(f)*.34<<"' fill='"<<color(c)
         <<"' font-size='"<<size(f)<<"' font-weight='"<<(bold(f)?600:400)<<"' text-anchor='"<<anchor<<"'>";
        for(;*s;++s) {
            if(*s==L'&')o<<"&amp;";
            else if(*s==L'<')o<<"&lt;";
            else if(*s>127)o<<"&#"<<int(*s)<<";";
            else o<<char(*s);
        }
        o<<"</text>\n";
    }
};
void render(std::ostream& o,int tab) {
    int h=pageHeight(tab,3);
    const bool settings=tab==SettingsTab;
    const bool cookie=tab==CookieTab;
    o<<"<svg xmlns='http://www.w3.org/2000/svg' width='440' height='"<<h<<"' viewBox='0 0 440 "<<h
     <<"' font-family='Segoe UI, Open Sans, sans-serif' xml:space='preserve'>\n";
    o<<"<title>Dusk "<<(settings?"settings and credits":cookie?"Cookie":"monitor controls")<<" preview</title>\n";
    Svg paper{o};
    paper.box(0,0,width,h,16,Ink::page);
    auto area=[&](int id){return control(id,tab,3);};
    auto button=[&](int id,const wchar_t* name) {
        Box b=area(id);Svg g{o,b.x,b.y};
        auto c=surface(g,b.w,b.h,{id==tab || id==Support});
        if (id==Support) supportButton(g,c);
        else if (isCredit(id)) creditCard(g,id,false);
        else if(id==StartAtLogin || id==StartInTray)startupCard(g,id==StartAtLogin,true,false,false);
        else g.text(name,4,0,b.w-8,b.h,Font::strong,c,Align::center);
    };
    for(int id=DesktopTab;id<=SettingsTab;++id)button(id,tabs[id-DesktopTab]);
    if(settings) {
        settingsHeader(paper,nullptr);
        for(int id=StartAtLogin;id<=Project;++id)button(id,L"");
    } else if (cookie) {
        cookiePage(paper,false);
        button(Support,supportLabel);
    } else {
        const wchar_t* labels[]={L"display 1",L"display 2",L"display 3"};
        const wchar_t* info[]={L"main  ·  2560 × 1440",L"1920 × 1080",L"1920 × 1080"};
        int levels[]={20,35,50};
        for(int i=0;i<3;i++) {
            int n=levels[i];std::wstring value=std::to_wstring(n)+L"%";
            rowText(paper,i,3,labels[i],info[i],value.c_str());
            Box b=area(Row0+i);
            Svg g{o,b.x,b.y};int y=b.h/2,len=b.w-24,thumb=12+(len*n+45)/90;
            g.box(12,y-3,len,6,3,Ink::border);
            g.box(12,y-3,thumb-12,6,3,Ink::peach);
            g.box(thumb-10,y-10,20,20,10,Ink::peach);
            g.box(thumb-5,y-5,10,10,5,Ink::page);
        }
        paper.text(sliderTip,24,h-137,392,25,Font::small,Ink::subtle);
        button(Identify,L"identify");button(ClearAll,L"reset all");button(Refresh,L"refresh");
    }
    footer(paper,h,true);button(Hide,L"hide to tray");o<<"</svg>\n";
}
int main() {
    std::ofstream mon("assets/monitors.svg"),settings("assets/settings.svg"),cookie("assets/cookie.svg");
    if(!mon || !settings || !cookie) {std::cerr<<"run this from the project folder\n";return 1;}
    render(mon,IndividualTab);render(settings,SettingsTab);render(cookie,CookieTab);
    return !mon || !settings || !cookie;
}
