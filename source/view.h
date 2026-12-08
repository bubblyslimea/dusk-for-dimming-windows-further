#pragma once
#include "credits.h"

// The Windows controls and the example views use the same drawing instructions
namespace ui {
enum class Ink { page, panel, text, subtle, peach, deep, border, focus, dim, track, alert, hover, sun, down, picked };
enum class Font { small, body, strong, heading };
enum class Align { left, center, right };
inline constexpr unsigned rgb(Ink ink) {
    constexpr unsigned colors[]={0x161923,0x282d3c,0xf4f5fa,0xacb5c9,0xffcc8a,0x1e1d24,
        0x3d4459,0xa7cbff,0x808a9e,0x556077,0xffac97,0x363c4e,0xffdba5,0xe8af70,0x4b3a2e};
    return colors[static_cast<unsigned>(ink)];
}
inline constexpr int size(Font f) {return f==Font::heading?22:f==Font::small?14:15;}
inline constexpr bool bold(Font f) {return f==Font::strong || f==Font::heading;}
struct ButtonState {
    bool solid=false, disabled=false, hover=false, pressed=false, focused=false, preset=false;
};
template<class Draw> Ink surface(Draw& g,int w,int h,const ButtonState& s) {
    Ink fill=s.solid?Ink::peach:s.preset?Ink::picked:Ink::panel;
    if (s.hover) fill=s.solid?Ink::sun:Ink::hover;
    if (s.pressed) fill=s.solid?Ink::down:Ink::border;
    int gap=s.focused?2:s.preset?1:0;
    if (gap) g.box(0,0,w,h,9,s.focused?Ink::focus:Ink::peach);
    g.box(gap,gap,w-2*gap,h-2*gap,9-gap,fill);
    return s.disabled?Ink::dim:s.solid?Ink::deep:s.preset?Ink::peach:Ink::text;
}
template<class Draw> void settingsHeader(Draw& g,const wchar_t* error) {
    g.text(error?error:shiftHint,24,187,392,25,Font::small,error?Ink::alert:Ink::subtle);
    g.text(L"credits",24,212,180,29,Font::heading,Ink::text);
    g.text(release,211,215,205,24,Font::small,Ink::subtle,Align::right);
}
template<class Draw> void startupCard(Draw& g,bool login,bool on,bool moved,bool disabled) {
    g.text(login?L"Start with Windows":L"Start minimized to tray",14,4,299,23,Font::strong,disabled?Ink::dim:Ink::text);
    g.text(startupTip(login,moved),14,26,308,23,Font::small,disabled?Ink::dim:Ink::subtle);
    g.box(332,15,44,24,12,on?Ink::peach:disabled?Ink::border:Ink::track);
    g.box(on?355:335,18,18,18,9,on?Ink::deep:Ink::text);
}
template<class Draw> void creditCard(Draw& g,int id,bool copied) {
    const auto c=creditFor(id);
    const bool done=copied && id==Discord;
    g.text(c.heading,12,4,155,23,Font::strong,Ink::text);
    g.text(done?L"copied!":c.detail,12,26,169,23,Font::small,done?Ink::peach:Ink::subtle);
    if (done) {
        g.line(163,17,168,22,Ink::peach);g.line(168,22,178,11,Ink::peach);
    } else if(id==Discord) {
        g.line(166,13,166,10,Ink::peach);g.line(166,10,178,10,Ink::peach);
        g.line(178,10,178,21,Ink::peach);g.line(178,21,175,21,Ink::peach);
        g.line(162,15,173,15,Ink::peach);g.line(173,15,173,25,Ink::peach);
        g.line(173,25,162,25,Ink::peach);g.line(162,25,162,15,Ink::peach);
    } else {
        g.line(166,22,176,12,Ink::peach);g.line(167,12,176,12,Ink::peach);g.line(176,12,176,21,Ink::peach);
    }
}
// A cookie with a bite missing and a few crumbs, all drawn locally.
template<class Draw> void cookiePage(Draw& g,bool failed) {
    g.box(191,72,58,58,29,Ink::down);
    g.box(191,70,58,57,28,Ink::peach);
    g.box(197,75,43,43,21,Ink::sun);
    g.box(222,62,22,22,11,Ink::page);
    g.box(232,72,22,22,11,Ink::page);
    g.box(241,84,17,17,8,Ink::page);
    g.box(204,86,7,7,3,Ink::picked);g.box(220,91,6,6,3,Ink::picked);
    g.box(213,105,8,8,4,Ink::picked);g.box(234,102,6,6,3,Ink::picked);
    g.box(200,101,4,4,2,Ink::picked);g.box(226,116,4,4,2,Ink::picked);
    g.box(240,68,5,5,2,Ink::peach);g.box(252,79,4,4,2,Ink::sun);
    g.box(252,65,3,3,1,Ink::down);
    g.text(L"i made Dusk for my three screens",24,136,392,23,Font::body,Ink::text,Align::center);
    g.text(L"and now it's on yours too !!",24,157,392,23,Font::body,Ink::text,Align::center);
    g.text(failed?L"couldn't open your browser, try ko-fi.com/ririfuji":
        L"cookies help cover the time and tools i put into Dusk",
        24,241,392,25,Font::small,failed?Ink::alert:Ink::subtle,Align::center);
}
template<class Draw> void supportButton(Draw& g,Ink c) {
    g.text(supportLabel,8,0,282,42,Font::strong,c,Align::center);
    g.line(278,26,288,16,c);g.line(279,16,288,16,c);g.line(288,16,288,25,c);
}
template<class Draw> void rowText(Draw& g,int row,int count,const wchar_t *title,const wchar_t *info,const wchar_t *percent) {
    int y=rowLabel(row,count);
    g.text(title,24,y,96,26,Font::strong,Ink::text);
    g.text(info,122,y,213,26,Font::small,Ink::subtle);
    g.text(percent,338,y,78,26,Font::heading,Ink::peach,Align::right);
}
template<class Draw> void footer(Draw& g,int height,bool hotkey) {
    g.box(24,height-64,392,1,0,Ink::border);
    g.text(hotkey?shortcut:L"use reset all to clear dimming",24,height-51,260,34,Font::small,Ink::subtle);
}
}
