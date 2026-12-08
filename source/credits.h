#pragma once
#include "layout.h"

namespace ui {
inline constexpr wchar_t release[]=L"Dusk 1.4.0";
inline constexpr wchar_t discordHandle[]=L"mushyslimea";
inline constexpr wchar_t supportUrl[]=L"https://ko-fi.com/ririfuji";
inline constexpr wchar_t supportLabel[]=L"give riri a cookie on Ko-fi";
inline constexpr wchar_t supportName[]=L"give riri a cookie on Ko-fi, opens in your browser";
inline constexpr const wchar_t* supportLink(int tab,int id,bool visible) {
    return tab==CookieTab && id==Support && visible ? supportUrl : nullptr;
}
enum class CreditAction { none, browser, copy };
struct Credit {
    CreditAction action;
    const wchar_t *heading, *detail, *accessible, *target;
};
inline constexpr Credit creditFor(int id) {
    switch (id) {
    case Creator:
        return {CreditAction::browser,L"Riri Fujiwara",L"creator · GitHub",
            L"open Riri Fujiwara's GitHub profile",L"https://github.com/bubblyslimea"};
    case Inspiration:
        return {CreditAction::browser,L"inspired by Dimmer",L"by Nelson Pires",
            L"open the original Dimmer by Nelson Pires",L"https://www.nelsonpires.com/software/dimmer"};
    case Discord:
        return {CreditAction::copy,L"Discord",L"copy mushyslimea",
            L"copy Riri's Discord name, mushyslimea",discordHandle};
    case Project:
        return {CreditAction::browser,L"Dusk on GitHub",L"code and issues",
            L"open Dusk on GitHub",L"https://github.com/bubblyslimea/dusk-for-dimming-windows-further"};
    default:
        return {CreditAction::none,L"",L"",L"",nullptr};
    }
}
inline constexpr bool isCredit(int id) {return creditFor(id).action!=CreditAction::none;}
inline constexpr const wchar_t* startupTip(bool login,bool moved) {
    return login ? (moved?L"turn this on to use this copy of Dusk":L"open Dusk when you sign in") :
        L"click the moon to bring Dusk back";
}
inline constexpr wchar_t shiftHint[]=L"hold Shift as Dusk opens to skip dimming once";
inline constexpr wchar_t sliderTip[]=L"slide right to dim just that screen";
inline constexpr wchar_t shadeTip[]=L"extra shading is on, Alt+Tab may look brighter";
inline constexpr wchar_t shortcut[]=L"Ctrl + Alt + 0    reset dimming";
inline constexpr const wchar_t* tabs[]={L"Desktop",L"Monitors",L"Cookie",L"Settings"};
}
