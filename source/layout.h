#pragma once
namespace ui {
constexpr int width=440,height=340;
enum Id {
    DesktopTab=100, IndividualTab, CookieTab, SettingsTab, Slider, Off, Low, Mid, High,
    Row0, Row1, Row2, Identify, ClearAll, Prev, Next, Refresh, Support,
    StartAtLogin, StartInTray, Creator, Inspiration, Discord, Project, Hide, LastId,
    OpenWindow, ExitApp, ToggleCurves, OpenMonitors
};
struct Box {int x,y,w,h;};
inline bool rowSlider(int id) {return id>=Row0 && id<=Row2;}
inline bool isSlider(int id) {return id==Slider || rowSlider(id);}
inline int pageHeight(int tab,int count) {
    if (tab==SettingsTab) return 434;
    return tab==IndividualTab && count>=3 ? 410 : height;
}
// The app and the layout tests share one map of which page owns each control.
inline bool visibleOn(int id,int tab,int count,int page=0) {
    if ((id>=DesktopTab && id<=SettingsTab) || id==Hide) return true;
    if (id>=Slider && id<=High) return tab==DesktopTab;
    if (id==Support) return tab==CookieTab;
    if (id>=StartAtLogin && id<=Project) return tab==SettingsTab;
    if (tab!=IndividualTab) return false;
    if (rowSlider(id)) return page*3+id-Row0<count;
    if (id==Refresh) return count<=3;
    if (id==Prev || id==Next) return count>3;
    return id==Identify || id==ClearAll;
}
inline int rowLabel(int row,int count) {
    return (count==1 ? 111 : 72)+row*70;
}
inline Box control(int id,int tab,int count) {
    int h=pageHeight(tab,count);
    switch (id) {
    case DesktopTab:case IndividualTab:case CookieTab:case SettingsTab:
        return {24+100*(id-DesktopTab),19,92,38};
    case Slider:return {24,143,392,34};
    case Off:case Low:case Mid:case High:return {24+(id-Off)*100,194,92,36};
    case Support:return {64,193,312,42};
    case Row0:case Row1:case Row2:return {24,rowLabel(id-Row0,count)+25,392,32};
    case Identify:return {24,h-105,110,32};
    case ClearAll:return {142,h-105,106,32};
    case Refresh:return {306,h-105,110,32};
    case Prev:return {272,h-105,42,32};
    case Next:return {374,h-105,42,32};
    case StartAtLogin:return {24,70,392,54};
    case StartInTray:return {24,130,392,54};
    case Creator:case Inspiration:case Discord:case Project:
        return {24+200*((id-Creator)%2),244+62*((id-Creator)/2),192,54};
    case Hide:return {292,h-51,124,34};
    default:return {};
    }
}
constexpr int levels[]={0,25,50,75};
inline int hit(int x,int edge,int total,int maximum) {
    int span=total-2*edge;
    if (span<=0 || x<=edge) return 0;
    if (x>=total-edge) return maximum;
    return ((x-edge)*maximum+span/2)/span;
}
}
