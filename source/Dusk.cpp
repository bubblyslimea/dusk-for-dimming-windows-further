#define _UNICODE
#define NOMINMAX
#define WINVER 0x0a00
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include "windows_display.h"
#include "view.h"
#include "software.h"
#include "startup_windows.h"

using namespace dusk;
using namespace ui;
namespace {
constexpr wchar_t className[] = L"Dusk.Display.Window.v1";
constexpr wchar_t mutexName[] = L"Local\\Dusk.Display.Instance.v1";
constexpr UINT trayMessage = WM_APP + 12, reveal = WM_APP + 14;
constexpr UINT_PTR saveTimer = 1, pollTimer = 2, iconTimer = 4, settleTimer=5, badgeTimer=6, refreshTimer=7, creditTimer=8;
constexpr int resetKey = 1;
constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
constexpr COLORREF bg=RGB(22,25,35),
    accent=RGB(255,204,138), textColor=RGB(244,245,250), muted=RGB(172,181,201),
    outline=RGB(61,68,89), faint=RGB(128,138,158),
    warning=RGB(255,172,151), focusColor=RGB(167,203,255);
HINSTANCE instance;
HWND mainWnd, controls[LastId - DesktopTab] = {};
HFONT normalFont, mediumFont, headerFont, numberFont, smallFont;
int dpi=96, hovered=-1, activeTab=DesktopTab;
UINT taskbarCreated;
bool launchInTray=false, copiedDiscord=false, supportFailed=false;
LoginShortcut login;
LinkState loginState=LinkState::unavailable;
TrayWait trayWait;
const wchar_t *settingsError=nullptr;
bool useCurves=true, rebuilding=false, hotkey=false, iconShown=false,
    drag=false, stopping=false, iconNeedsRetry=false;
int dragId=-1, fallbackLevel=0;
bool clearHistory=false, startupBypass=false;
const wchar_t *softwareNote=nullptr;
Outputs screens;
int clientHeight() {return pageHeight(activeTab,screens.count());}
int rowIndex(int id) {return screens.levels.index(screens.page,id-Row0);}
int sliderValue(int id) {
    if (rowSlider(id)) {int i=rowIndex(id);return i<0?0:screens.levels.value[i];}
    return screens.levels.minimum();
}
wchar_t iniPath[32768]={};
const wchar_t *deskNote=nullptr;
bool saveError=false, needsSave=false;
HICON smallIcon=nullptr, bigIcon=nullptr;
WindowsDesktop api;
Desktop desk;
NOTIFYICONDATAW tray = {};
HWND item(int id) { return controls[id-DesktopTab]; }
int px(int dip) { return MulDiv(dip, dpi, 96); }
void repaint() { InvalidateRect(mainWnd, nullptr, FALSE); }
void syncControls();
void showApp();
void setDim(int);
void exitApp();
void addTray();
void layout();
void fitAt(int,int,bool);
void applySoftware(bool preview);
void rebuildOutputs();
void queueSave();
void switchPage(int id);
void setPage(int page);
void setRows();
void configureDisplay(bool initial);
void resizeForPage();

struct Buffer {
    PAINTSTRUCT ps{};
    HWND hwnd;
    HDC target, dc;
    HBITMAP bitmap, old;
    int w,h;
    explicit Buffer(HWND win) : hwnd(win) {
        target=BeginPaint(hwnd,&ps);
        RECT r; GetClientRect(hwnd,&r); w=r.right; h=r.bottom;
        dc=CreateCompatibleDC(target);
        bitmap=CreateCompatibleBitmap(target,w,h);
        old=(HBITMAP)SelectObject(dc,bitmap);
        SetBkMode(dc,TRANSPARENT);
        SetDCBrushColor(dc,bg);
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    ~Buffer() {
        BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);
        SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc);
        EndPaint(hwnd,&ps);
    }
};

Gdiplus::Color color(COLORREF c) {
    return Gdiplus::Color(255,GetRValue(c),GetGValue(c),GetBValue(c));
}
void rounded(HDC dc, int x,int y,int w,int h,int radius,COLORREF c) {
    if (w<=0 || h<=0) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::SolidBrush brush(color(c));
    int d=2*radius;
    if (d>w) d=w;
    if (d>h) d=h;
    if (d<2) { g.FillRectangle(&brush,x,y,w,h);return; }
    if (w==h && w==d) {g.FillEllipse(&brush,x,y,w,h);return;}
    Gdiplus::GraphicsPath p;
    p.AddArc(x,y,d,d,180,90); p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90); p.AddArc(x,y+h-d,d,d,90,90);
    p.CloseFigure(); g.FillPath(&brush,&p);
}
void label(HDC dc, const wchar_t *s, RECT r, HFONT font,COLORREF c,UINT flags=DT_LEFT) {
    HGDIOBJ old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,c);
    DrawTextW(dc,s,-1,&r,flags|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
    SelectObject(dc,old);
}
RECT rect(int x,int y,int w,int h) {return {px(x),px(y),px(x+w),px(y+h)};}
constexpr COLORREF winInk(Ink ink) {
    unsigned c=ui::rgb(ink);
    return RGB((c>>16)&255,(c>>8)&255,c&255);
}
struct PaintUI {
    HDC dc;
    void box(int x,int y,int w,int h,int radius,Ink ink) {
        rounded(dc,px(x),px(y),px(w),px(h),px(radius),winInk(ink));
    }
    void line(int x,int y,int x2,int y2,Ink ink) {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen pen(color(winInk(ink)),1.7f*dpi/96);
        pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&pen,px(x),px(y),px(x2),px(y2));
    }
    void text(const wchar_t *s,int x,int y,int w,int h,ui::Font f,Ink c,Align align=Align::left) {
        HFONT face=f==ui::Font::heading?headerFont:f==ui::Font::strong?mediumFont:f==ui::Font::small?smallFont:normalFont;
        label(dc,s,rect(x,y,w,h),face,winInk(c),align==Align::right?DT_RIGHT:align==Align::center?DT_CENTER:DT_LEFT);
    }
};
void drawWindow() {
    Buffer b(mainWnd);
    HDC dc=b.dc;
    PaintUI g{dc};
    wchar_t temp[96] = {};
    int h=clientHeight();
    auto &lv=screens.levels;
    if (activeTab==SettingsTab) {
        const wchar_t *hint=settingsError;
        if (!hint && loginState==LinkState::unrelated)
            hint=L"there's already another shortcut with that name";
        if (!hint && loginState==LinkState::unavailable)
            hint=L"can't reach the startup folder, try reopening Dusk";
        settingsHeader(g,hint);
    } else if (activeTab==IndividualTab) {
        for (int row=0;row<maxRows;++row) {
            int i=lv.index(screens.page,row);
            if (i<0) continue;
            auto &o=screens.out[i];
            wchar_t title[44],details[140];
            StringCchPrintfW(title,ARRAYSIZE(title),L"display %d",o.number);
            if (*o.model)
                StringCchPrintfW(details,ARRAYSIZE(details),L"%ls%ls",o.primary?L"main  ·  ":L"",o.model);
            else
                StringCchPrintfW(details,ARRAYSIZE(details),L"%ls%ld × %ld",o.primary?L"main  ·  ":L"",
                    o.rect.right-o.rect.left,o.rect.bottom-o.rect.top);
            StringCchPrintfW(temp,ARRAYSIZE(temp),L"%d%%",lv.value[i]);
            rowText(g,row,screens.count(),title,details,temp);
        }
        if (screens.count()==0) label(dc,L"no screens yet, try refresh",rect(24,88,392,62),normalFont,muted);
        if (lv.pages()>1) {
            StringCchPrintfW(temp,ARRAYSIZE(temp),L"%d / %d",screens.page+1,lv.pages());
            label(dc,temp,rect(314,h-105,60,32),smallFont,muted,DT_CENTER);
        }
        const wchar_t *line=softwareNote;
        if (!line && saveError) line=L"couldn't save, is the Dusk folder writable?";
        bool warn=line!=nullptr;
        if (!line && screens.anyShade() && !drag) line=shadeTip;
        if (!line) line=sliderTip;
        label(dc,line,rect(24,h-137,392,25),smallFont,warn?warning:muted);
    } else if (activeTab==DesktopTab) {
        label(dc,L"desktop dimming",rect(24,77,254,31),headerFont,textColor);
        if (lv.mixed()) StringCchCopyW(temp,ARRAYSIZE(temp),L"move this to match all screens");
        else if (lv.count>1) StringCchPrintfW(temp,ARRAYSIZE(temp),L"all %d screens together",lv.count);
        else StringCchCopyW(temp,ARRAYSIZE(temp),L"all screens");
        label(dc,temp,rect(24,108,252,23),normalFont,muted);
        if (lv.mixed()) StringCchCopyW(temp,ARRAYSIZE(temp),L"mixed");
        else StringCchPrintfW(temp,ARRAYSIZE(temp),L"%d%%",lv.minimum());
        label(dc,temp,rect(270,73,146,60),numberFont,accent,DT_RIGHT);
        const wchar_t *line=softwareNote ? softwareNote : deskNote;
        if (!line && saveError) line=L"couldn't save, is the Dusk folder writable?";
        label(dc,line ? line : (lv.mixed()?L"open Monitors to adjust just one screen":L"quitting Dusk clears the filter"),
            rect(24,241,392,26),normalFont,line?warning:muted);
    } else {
        cookiePage(g,supportFailed);
    }
    footer(g,h,hotkey);
}
void drawButton(const DRAWITEMSTRUCT &s) {
    int id=s.CtlID;
    bool disabled=(s.itemState&ODS_DISABLED)!=0, pressed=(s.itemState&ODS_SELECTED)!=0;
    bool current=id==activeTab;
    bool preset=id>=Off && id<=High && !screens.levels.mixed() && screens.levels.minimum()==levels[id-Off];
    bool solid=(current || id==Support) && !disabled;
    bool over=hovered==id && !disabled;
    bool focus=(s.itemState&ODS_FOCUS) && !(s.itemState&ODS_NOFOCUSRECT);
    int w=s.rcItem.right,h=s.rcItem.bottom;
    HDC dc=s.hDC;
    SetDCBrushColor(dc,bg);FillRect(dc,&s.rcItem,(HBRUSH)GetStockObject(DC_BRUSH));
    PaintUI canvas{dc};
    const Box area=control(id,activeTab,screens.count());
    const Ink foreground=surface(canvas,area.w,area.h,{solid,disabled,over,pressed,focus,preset});
    if (id==Support) {supportButton(canvas,foreground);return;}
    if (isCredit(id)) {creditCard(canvas,id,copiedDiscord);return;}
    if (id==StartAtLogin || id==StartInTray) {
        bool loginButton=id==StartAtLogin;
        startupCard(canvas,loginButton,loginButton?loginState==LinkState::current:launchInTray,
                    loginState==LinkState::otherCopy,disabled);
        return;
    }
    wchar_t caption[220]={};
    GetWindowTextW(s.hwndItem,caption,ARRAYSIZE(caption));
    RECT r={px(4),0,w-px(4),h};
    label(dc,caption,r,mediumFont,winInk(foreground),DT_CENTER);
}
void drawSlider(HWND win) {
    Buffer b(win);
    int edge=px(12), y=b.h/2, len=b.w-2*edge;
    int max=maxDim, n=sliderValue(GetDlgCtrlID(win));
    int thumb=edge+MulDiv(len,n,max);
    bool on=IsWindowEnabled(win);
    int th=px(6);
    rounded(b.dc,edge,y-th/2,len,th,th,outline);
    if (on) rounded(b.dc,edge,y-th/2,thumb-edge,th,th,accent);
    int radius=px(drag && dragId==GetDlgCtrlID(win)?11:10), inner=px(5);
    if (GetFocus()==win && !(SendMessageW(win,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS))
        rounded(b.dc,thumb-edge,y-edge,2*edge,2*edge,edge,focusColor);
    rounded(b.dc,thumb-radius,y-radius,2*radius,2*radius,radius,on ? accent : faint);
    rounded(b.dc,thumb-inner,y-inner,2*inner,2*inner,inner,bg);
}
HFONT font(int height,int weight) {
    return CreateFontW(-px(height),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
}
void freeFonts() {
    HFONT fonts[]={normalFont,mediumFont,headerFont,numberFont,smallFont};
    for (auto f:fonts) if(f) DeleteObject(f);
}
void refreshFonts() {
    freeFonts();
    normalFont=font(size(ui::Font::body),400); mediumFont=font(size(ui::Font::strong),600); headerFont=font(size(ui::Font::heading),600);
    numberFont=font(40,600); smallFont=font(size(ui::Font::small),400);
}
void layout() {
    for (int id=DesktopTab;id<LastId;++id) {
        Box b=control(id,activeTab,screens.count());
        MoveWindow(item(id),px(b.x),px(b.y),px(b.w),px(b.h),TRUE);
    }
}
void showOnly(int id,bool visible) {
    HWND w=item(id); bool shown=(GetWindowLongPtrW(w,GWL_STYLE)&WS_VISIBLE)!=0;
    if (shown!=visible) ShowWindow(w,visible ? SW_SHOWNA : SW_HIDE);
}
void refreshSettings() {
    loginState=login.inspect();
    launchInTray=TrayPreference{iniPath}.read();
    EnableWindow(item(StartAtLogin),canToggleLogin(loginState));
    SetWindowTextW(item(StartAtLogin),loginState==LinkState::current ?
        L"Start with Windows, on" : L"Start with Windows, off");
    SetWindowTextW(item(StartInTray),launchInTray ?
        L"Start minimized to tray, on" : L"Start minimized to tray, off");
    InvalidateRect(item(StartAtLogin),nullptr,FALSE);
    InvalidateRect(item(StartInTray),nullptr,FALSE);
    if (activeTab==SettingsTab) repaint();
}
void toggleStartup(int id) {
    settingsError=nullptr;
    if (id==StartAtLogin) {
        if (!setLogin(login,loginState,loginState!=LinkState::current))
            settingsError=L"couldn't update the shortcut, check the startup folder";
    } else {
        TrayPreference pref{iniPath};
        if (!setTrayPreference(pref,launchInTray,!launchInTray))
            settingsError=L"couldn't save, try a folder you can write to";
    }
    refreshSettings();
    if (settingsError && activeTab!=SettingsTab) {
        const wchar_t *error=settingsError;
        switchPage(SettingsTab);settingsError=error;showApp();repaint();
    }
}
void syncControls() {
    if (!item(Slider)) return;
    for (int id=Slider;id<Hide;++id)
        showOnly(id,visibleOn(id,activeTab,screens.count(),screens.page));
    EnableWindow(item(Prev),screens.page>0);
    EnableWindow(item(Next),screens.page+1<screens.levels.pages());
    EnableWindow(item(Identify),screens.count()>0);
    for (int id=Row0;id<=Row2;++id) {
        int i=rowIndex(id);
        if (activeTab==IndividualTab && i>=0) {
            SendMessageW(item(id),TBM_SETPOS,FALSE,screens.levels.value[i]);
            InvalidateRect(item(id),nullptr,FALSE);
        }
    }
    SendMessageW(item(Slider),TBM_SETPOS,FALSE,sliderValue(Slider));
    for (int i=Off;i<=High;++i) InvalidateRect(item(i),nullptr,FALSE);
    InvalidateRect(item(Slider),nullptr,FALSE);
    repaint();
}
void syncTray() {
    if (!iconShown) return;
    tray.uFlags=NIF_TIP;
    if (screens.levels.mixed()) StringCchPrintfW(tray.szTip,ARRAYSIZE(tray.szTip),L"Dusk  |  individual dimming %d–%d%%",
        screens.levels.minimum(),screens.levels.maximum());
    else if (screens.levels.minimum()) StringCchPrintfW(tray.szTip,ARRAYSIZE(tray.szTip),L"Dusk  |  desktop dimmed by %d%%",screens.levels.minimum());
    else StringCchCopyW(tray.szTip,ARRAYSIZE(tray.szTip),L"Dusk  |  dimming is off");
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
void addTray() {
    tray.cbSize=sizeof(tray); tray.hWnd=mainWnd; tray.uID=1;
    tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=trayMessage; tray.hIcon=smallIcon;
    StringCchCopyW(tray.szTip,ARRAYSIZE(tray.szTip),L"Dusk");
    iconShown=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
    if (!iconShown) iconShown=Shell_NotifyIconW(NIM_MODIFY,&tray)!=FALSE;
    const bool revealOnFailure=trayWait.attempt(iconShown,!IsWindowVisible(mainWnd));
    if (!iconShown) {
        if (!iconNeedsRetry) iconNeedsRetry=SetTimer(mainWnd,iconTimer,2500,nullptr)!=0;
        if (revealOnFailure || !iconNeedsRetry) showApp();
    } else {
        iconNeedsRetry=false;KillTimer(mainWnd,iconTimer);syncTray();
    }
    EnableWindow(item(Hide),iconShown);
}
void configPath() {
    DWORD n=GetModuleFileNameW(nullptr,iniPath,ARRAYSIZE(iniPath));
    if (!n || n>=ARRAYSIZE(iniPath)) { iniPath[0]=0; return; }
    wchar_t *slash=wcsrchr(iniPath,L'\\');
    if (!slash || FAILED(StringCchCopyW(slash+1,ARRAYSIZE(iniPath)-(slash+1-iniPath),L"Dusk.ini"))) iniPath[0]=0;
}
void queueSave() {
    needsSave=true;startupBypass=false;
    SetTimer(mainWnd,saveTimer,450,nullptr);
}
void save() {
    KillTimer(mainWnd,saveTimer);
    if (!needsSave) return;
    auto put=[](const wchar_t *section,const wchar_t *key,int n) {
        wchar_t value[16];StringCchPrintfW(value,ARRAYSIZE(value),L"%d",n);
        return WritePrivateProfileStringW(section,key,value,iniPath)!=FALSE;
    };
    bool ok=iniPath[0]!=0;
    if (ok) {
        if (clearHistory) {
            ok=WritePrivateProfileStringW(L"Displays",nullptr,nullptr,iniPath)!=FALSE;
            if (ok) clearHistory=false;
        }
        ok=put(L"Desktop",L"Dim",fallbackLevel) && ok;
        ok=put(L"Desktop",L"UseCurves",useCurves?1:0) && ok;
        for (int i=0;i<screens.count();++i)
            ok=put(L"Displays",screens.out[i].key,screens.levels.value[i]) && ok;
    }
    saveError=!ok;needsSave=!ok;
    repaint();
}
int savedLevel(const wchar_t *section,const wchar_t *key,int fallback) {
    if (!iniPath[0] || startupBypass) return fallback;
    const UINT n=GetPrivateProfileIntW(section,key,fallback,iniPath);
    return n<=maxDim ? int(n) : fallback;
}
const wchar_t *explain(Result r) {
    switch (r) {
    case Result::ok: return nullptr;
    case Result::unavailable: return L"desktop filter unavailable, using local dimming";
    case Result::occupied: return L"another filter is on, dimming each screen";
    case Result::readFailed: return L"can't verify the filter, try off or quit Dusk";
    case Result::writeFailed: return L"Windows declined the filter, try Monitors";
    case Result::changed: return L"the filter changed, choose a level to try again";
    }
    return nullptr;
}
bool sharedInterrupted=false;
void applySoftware(bool preview) {
    if (stopping) return;
    auto &lv=screens.levels;
    int common=lv.minimum();
    softwareNote=nullptr;
    Result r=Result::ok;
    if (!sharedInterrupted && (common!=desk.amount || (!common && desk.owned)))
        r=desk.set(api,common);
    deskNote=explain(r);
    if (desk.amount>common && desk.owned && r!=Result::ok) {
        desk.set(api,0);
        if (desk.owned) softwareNote=L"couldn't clear the filter, try reset all";
    }
    bool watch=desk.owned;
    for (int i=0;i<screens.count();++i) {
        auto &o=screens.out[i];
        if (!o.apply(lv.value[i],desk.amount,useCurves,preview))
            softwareNote=L"couldn't confirm the change, try refresh";
        watch=watch || o.curve.active();
    }
    if (watch) SetTimer(mainWnd,pollTimer,2500,nullptr);
    else KillTimer(mainWnd,pollTimer);
    syncControls();syncTray();
}
void setDim(int n) {
    if (drag && rowSlider(dragId)) {drag=false;dragId=-1;ReleaseCapture();}
    if (n==0) {screens.hideNumbers();KillTimer(mainWnd,badgeTimer);}
    KillTimer(mainWnd,settleTimer);
    fallbackLevel=limit(n,0,maxDim);
    screens.levels.all(fallbackLevel);
    clearHistory=true;sharedInterrupted=false;
    applySoftware(false);queueSave();
}
void setOne(int index,int n,bool preview) {
    if (index<0 || index>=screens.count()) return;
    const int v=limit(n,0,maxDim);
    if (screens.levels.value[index]==v && !softwareNote && !sharedInterrupted) return;
    screens.levels.change(index,v);
    sharedInterrupted=false;applySoftware(preview);queueSave();
    if (preview) SetTimer(mainWnd,settleTimer,160,nullptr);
}
void setRows() {
    for(int id=Row0;id<=Row2;++id) {
        int i=rowIndex(id);
        if (i<0) continue;
        wchar_t title[80];
        StringCchPrintfW(title,ARRAYSIZE(title),L"display %d software dimming",screens.out[i].number);
        SetWindowTextW(item(id),title);
    }
}
void setPage(int page) {
    screens.page=limit(page,0,screens.levels.pages()-1);
    setRows();syncControls();
}
void configureDisplay(bool initial) {
    wchar_t oldKeys[maxScreens][40]{};
    Levels old=screens.levels;
    int page=screens.page;
    if (!initial) {
        if (needsSave) save();
        for(int i=0;i<old.count;++i)
            StringCchCopyW(oldKeys[i],ARRAYSIZE(oldKeys[i]),screens.out[i].key);
    }
    bool cleared=screens.close();
    bool scannedOK=screens.scan();
    if (initial) {
        fallbackLevel=savedLevel(L"Desktop",L"Dim",0);
        if (*iniPath) useCurves=GetPrivateProfileIntW(L"Desktop",L"UseCurves",1,iniPath)!=0;
    }
    if (scannedOK) {
        for(int i=0;i<screens.count();++i) {
            int v=savedLevel(L"Displays",screens.out[i].key,fallbackLevel);
            for(int j=0;j<old.count;++j)
                if (!lstrcmpiW(oldKeys[j],screens.out[i].key)) {v=old.value[j];break;}
            screens.levels.change(i,v);
        }
    } else screens.close();
    screens.page=limit(page,0,screens.levels.pages()-1);
    sharedInterrupted=false;
    setRows();applySoftware(false);
    if (!cleared) softwareNote=L"your screens changed, check the restored colors";
    if (!initial) {resizeForPage();syncControls();}
}
void rebuildOutputs() {
    KillTimer(mainWnd,refreshTimer);
    if (drag) {drag=false;dragId=-1;ReleaseCapture();}
    KillTimer(mainWnd,settleTimer);
    if (rebuilding || stopping) return;
    rebuilding=true;
    configureDisplay(false);
    rebuilding=false;
}
void setSlider(HWND win,int n) {
    int id=GetDlgCtrlID(win);
    if (rowSlider(id)) {
        if (activeTab==IndividualTab) setOne(rowIndex(id),n,true);
    } else if (activeTab==DesktopTab && (n!=screens.levels.minimum() || screens.levels.mixed() || deskNote)) setDim(n);
}
void fromMouse(HWND win,int x) {
    RECT r;GetClientRect(win,&r);setSlider(win,hit(x,px(12),r.right,maxDim));
}
void endDrag(HWND win) {
    if (dragId!=GetDlgCtrlID(win)) return;
    dragId=-1;drag=false;
    if (GetCapture()==win) ReleaseCapture();
    InvalidateRect(win,nullptr,FALSE);
    if (rowSlider(GetDlgCtrlID(win))) SetTimer(mainWnd,settleTimer,65,nullptr);
}
LRESULT CALLBACK sliderProc(HWND win,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR) {
    switch (msg) {
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:drawSlider(win);return 0;
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:
        SetFocus(win);SetCapture(win);drag=true;dragId=GetDlgCtrlID(win);
        fromMouse(win,GET_X_LPARAM(lp));return 0;
    case WM_MOUSEMOVE:
        if (drag && GetCapture()==win) fromMouse(win,GET_X_LPARAM(lp));
        return 0;
    case WM_LBUTTONUP:
        if (drag && GetCapture()==win) {fromMouse(win,GET_X_LPARAM(lp));endDrag(win);}
        return 0;
    case WM_CAPTURECHANGED:case WM_CANCELMODE:endDrag(win);break;
    case WM_MOUSEWHEEL:
        if (GetFocus()==win) setSlider(win,sliderValue(GetDlgCtrlID(win))+GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA);
        return 0;
    case WM_SETFOCUS:case WM_KILLFOCUS:case WM_UPDATEUISTATE:case WM_ENABLE:
        InvalidateRect(win,nullptr,FALSE);break;
    }
    return DefSubclassProc(win,msg,wp,lp);
}
LRESULT CALLBACK buttonProc(HWND win,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR) {
    int id=GetDlgCtrlID(win);
    if (msg==WM_SETCURSOR && (isCredit(id) || id==Support) && IsWindowEnabled(win)) {
        SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
    }
    if (msg==WM_MOUSEMOVE && hovered!=id) {
        hovered=id;TRACKMOUSEEVENT tm={sizeof(tm),TME_LEAVE,win,0};TrackMouseEvent(&tm);
        InvalidateRect(win,nullptr,FALSE);
    } else if (msg==WM_MOUSELEAVE || msg==WM_SHOWWINDOW) {
        if (hovered==id) hovered=-1;
        InvalidateRect(win,nullptr,FALSE);
    }
    return DefSubclassProc(win,msg,wp,lp);
}
bool createControls() {
    const wchar_t *names[]={
        tabs[0],tabs[1],tabs[2],tabs[3],L"desktop dimming",
        L"off",L"25%",L"50%",L"75%",
        L"display dimming",L"display dimming",L"display dimming",L"identify",L"reset all",L"‹",L"›",L"refresh",
        supportName,L"Start with Windows",L"Start minimized to tray",
        creditFor(Creator).accessible,creditFor(Inspiration).accessible,
        creditFor(Discord).accessible,creditFor(Project).accessible,L"hide to tray"
    };
    static_assert(ARRAYSIZE(names)==LastId-DesktopTab,"Control names");
    for (int id=DesktopTab;id<LastId;++id) {
        bool slider=isSlider(id);
        HWND w=CreateWindowExW(0,slider ? TRACKBAR_CLASSW : L"BUTTON",names[id-DesktopTab],
            WS_CHILD|WS_TABSTOP|(slider ? TBS_HORZ|TBS_NOTICKS : BS_OWNERDRAW|BS_NOTIFY),
            0,0,10,10,mainWnd,(HMENU)(INT_PTR)id,instance,nullptr);
        if (!w) return false;
        controls[id-DesktopTab]=w;
        if (!SetWindowSubclass(w,slider?sliderProc:buttonProc,1,0)) return false;
    }
    for(int id=DesktopTab;id<LastId;++id) if (isSlider(id)) {
        SendMessageW(item(id),TBM_SETPAGESIZE,0,10);
        SendMessageW(item(id),TBM_SETLINESIZE,0,1);
        SendMessageW(item(id),TBM_SETRANGEMAX,FALSE,maxDim);
    }
    layout();
    showOnly(DesktopTab,true);showOnly(IndividualTab,true);showOnly(CookieTab,true);showOnly(SettingsTab,true);showOnly(Slider,true);showOnly(Hide,true);
    syncControls();return true;
}

void resizeForPage() {
    RECT r={};
    if (GetWindowRect(mainWnd,&r)) fitAt(r.left,r.top,false);
    layout();
}
void switchPage(int id) {
    if (drag) {drag=false;dragId=-1;ReleaseCapture();}
    if (activeTab==SettingsTab && id!=SettingsTab && copiedDiscord) {
        KillTimer(mainWnd,creditTimer);
        copiedDiscord=false;
        SetWindowTextW(item(Discord),creditFor(Discord).accessible);
    }
    activeTab=id;
    supportFailed=false;
    if (activeTab==SettingsTab) {settingsError=nullptr;refreshSettings();}
    resizeForPage();
    setRows();syncControls();
    for (int tab=DesktopTab;tab<=SettingsTab;++tab) InvalidateRect(item(tab),nullptr,FALSE);
}
void showApp() {
    if (!IsWindow(mainWnd)) return;
    ShowWindow(mainWnd,IsIconic(mainWnd)?SW_RESTORE:SW_SHOW);
    SetForegroundWindow(mainWnd);
}
void hideApp() {
    if (iconShown) ShowWindow(mainWnd,SW_HIDE);
    else ShowWindow(mainWnd,SW_MINIMIZE);
}
bool copyDiscordName() {
    // Prepare the complete Unicode text before taking ownership of the clipboard
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,sizeof(discordHandle));
    if (!memory) return false;
    void* target=GlobalLock(memory);
    if (!target) {GlobalFree(memory);return false;}
    memcpy(target,discordHandle,sizeof(discordHandle));
    GlobalUnlock(memory);
    if (!OpenClipboard(mainWnd)) {GlobalFree(memory);return false;}
    const bool ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory)!=nullptr;
    CloseClipboard();
    if (!ok) GlobalFree(memory);
    return ok;
}
void showCopyState(bool done) {
    copiedDiscord=done;
    SetWindowTextW(item(Discord),done?L"copied mushyslimea to the clipboard":creditFor(Discord).accessible);
    InvalidateRect(item(Discord),nullptr,FALSE);
}
void openCredit(int id) {
    if (activeTab!=SettingsTab || !isCredit(id) || !IsWindowVisible(item(id))) return;
    const Credit card=creditFor(id);
    settingsError=nullptr;
    if (card.action==CreditAction::copy) {
        KillTimer(mainWnd,creditTimer);
        bool ok=copyDiscordName();
        showCopyState(ok);
        if (!ok) settingsError=L"couldn't copy my Discord name, it's mushyslimea";
        else if (!SetTimer(mainWnd,creditTimer,2200,nullptr)) showCopyState(false);
    } else if (card.action==CreditAction::browser) {
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(mainWnd,L"open",card.target,nullptr,nullptr,SW_SHOWNORMAL))<=32)
            settingsError=L"couldn't open the link, check your default browser";
    }
    repaint();
}
void command(int id) {
    if (isCredit(id)) {openCredit(id);return;}
    switch (id) {
    case DesktopTab:case IndividualTab:case CookieTab:case SettingsTab:switchPage(id);break;
    case StartAtLogin:case StartInTray:toggleStartup(id);break;
    case ClearAll:setDim(0);break;
    case Identify:
        for (int i=0;i<screens.count();++i) screens.out[i].identify();
        SetTimer(mainWnd,badgeTimer,1900,nullptr);break;
    case Prev:setPage(screens.page-1);break;
    case Next:setPage(screens.page+1);break;
    case Refresh:rebuildOutputs();break;
    case OpenMonitors:switchPage(IndividualTab);showApp();break;
    case ToggleCurves:useCurves=!useCurves;applySoftware(false);queueSave();break;
    case Support:
        if (const wchar_t* link=supportLink(activeTab,id,IsWindowVisible(item(Support))!=FALSE)) {
            supportFailed=reinterpret_cast<INT_PTR>(ShellExecuteW(mainWnd,L"open",link,nullptr,nullptr,SW_SHOWNORMAL))<=32;
            repaint();
        }
        break;
    case Off:case Low:case Mid:case High:setDim(levels[id-Off]);break;
    case Hide:hideApp();break;
    case OpenWindow:showApp();break;
    case ExitApp:exitApp();break;
    }
}
void trayMenu() {
    refreshSettings();
    POINT p; GetCursorPos(&p);
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,OpenWindow,L"open Dusk");
    SetMenuDefaultItem(menu,OpenWindow,FALSE);
    AppendMenuW(menu,MF_STRING,OpenMonitors,L"individual monitors");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    const wchar_t *names[]={L"reset all",L"all screens   25%",L"all screens   50%",L"all screens   75%"};
    for (int i=0;i<4;++i)
        AppendMenuW(menu,MF_STRING|(!screens.levels.mixed() && screens.levels.minimum()==levels[i]?MF_CHECKED:0),Off+i,names[i]);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(loginState==LinkState::current?MF_CHECKED:0)|
        (canToggleLogin(loginState)?0:MF_GRAYED),StartAtLogin,
        loginState==LinkState::otherCopy ? L"start this copy with Windows" : L"Start with Windows");
    AppendMenuW(menu,MF_STRING|(launchInTray?MF_CHECKED:0),StartInTray,L"Start minimized to tray");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(useCurves?MF_CHECKED:0),ToggleCurves,L"use temporary SDR color curves");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,ExitApp,L"quit and clear dimming");
    SetForegroundWindow(mainWnd);
    int id=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_BOTTOMALIGN,
        p.x,p.y,0,mainWnd,nullptr);
    DestroyMenu(menu);PostMessageW(mainWnd,WM_NULL,0,0);
    if (id) command(id);
}
void exitApp() {
    if (stopping) return;
    stopping=true;
    if (IsWindow(mainWnd)) DestroyWindow(mainWnd);
}
void cleanup() {
    KillTimer(mainWnd,creditTimer);
    if (hotkey) UnregisterHotKey(mainWnd,resetKey);
    if (iconShown) Shell_NotifyIconW(NIM_DELETE,&tray);
    if (needsSave) save();
    screens.close();
    if (desk.owned) desk.set(api,0);
    api.close();
    freeFonts();
}
void fitAt(int x,int y,bool center) {
    RECT bounds={0,0,px(width),px(clientHeight())};
    AdjustWindowRectExForDpi(&bounds,style,FALSE,0,dpi);
    int ww=bounds.right-bounds.left,hh=bounds.bottom-bounds.top;
    POINT p={x,y};
    MONITORINFO mi={};mi.cbSize=sizeof(mi);
    if (GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)) {
        RECT r=mi.rcWork;
        if (center) {x=(r.left+r.right-ww)/2;y=(r.top+r.bottom-hh)/2;}
        x=limit(x,r.left,r.right-ww);
        y=limit(y,r.top,r.bottom-hh);
    }
    SetWindowPos(mainWnd,nullptr,x,y,ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
}
void displaysChanged() {
    if (rebuilding || stopping) return;
    SetTimer(mainWnd,refreshTimer,550,nullptr);
    repaint();
}
LRESULT CALLBACK wndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if (taskbarCreated && msg==taskbarCreated && !stopping) {addTray();return 0;}
    switch (msg) {
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:drawWindow();return 0;
    case WM_DRAWITEM:
        if (wp>=DesktopTab && wp<LastId) {drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}
        break;
    case WM_COMMAND:
        if (HIWORD(wp)==BN_CLICKED) {
            if (LOWORD(wp)==IDCANCEL) hideApp();
            else command(LOWORD(wp));
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp)!=WA_INACTIVE && activeTab==SettingsTab && item(StartInTray)) refreshSettings();
        if (LOWORD(wp)!=WA_INACTIVE && item(Slider) && GetFocus()==w)
            SetFocus(activeTab==DesktopTab ? item(Slider) :
                     activeTab==IndividualTab && screens.count() ? item(Row0) : item(activeTab));
        break;
    case WM_HSCROLL:
        if (lp && isSlider(GetDlgCtrlID((HWND)lp)) && LOWORD(wp)!=TB_ENDTRACK)
            setSlider((HWND)lp,(int)SendMessageW((HWND)lp,TBM_GETPOS,0,0));
        return 0;
    case WM_HOTKEY:
        if (wp==resetKey) {if (drag) {drag=false;dragId=-1;ReleaseCapture();}setDim(0);}
        return 0;
    case WM_SYSCOMMAND:if ((wp&0xfff0)==SC_MINIMIZE && iconShown) {hideApp();return 0;} break;
    case WM_CLOSE:exitApp();return 0;
    case WM_QUERYENDSESSION:return TRUE;
    case WM_ENDSESSION:if (wp) exitApp();return 0;
    case WM_DESTROY:cleanup();PostQuitMessage(0);return 0;
    case WM_DPICHANGED:
        if (item(Hide)) {
            RECT r=*reinterpret_cast<RECT*>(lp);dpi=HIWORD(wp);
            refreshFonts();fitAt(r.left,r.top,false);layout();
            RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        }
        return 0;
    case WM_DISPLAYCHANGE:if (item(Hide)) displaysChanged();return 0;
    case WM_POWERBROADCAST:
        if (wp==PBT_APMRESUMEAUTOMATIC || wp==PBT_APMRESUMESUSPEND) displaysChanged();
        return TRUE;
    case WM_TIMER:
        if (wp==creditTimer) {KillTimer(w,creditTimer);showCopyState(false);}
        else if (wp==saveTimer) save();
        else if (wp==badgeTimer) {KillTimer(w,badgeTimer);screens.hideNumbers();}
        else if (wp==refreshTimer) rebuildOutputs();
        else if (wp==settleTimer) {
            if (!drag) {KillTimer(w,settleTimer);applySoftware(false);}
        } else if (wp==pollTimer && !drag) {
            bool changed=false;
            if (desk.owned && desk.observe(api)==Result::changed) {
                changed=true;sharedInterrupted=true;
            }
            for(int i=0;i<screens.count();++i) {
                auto &o=screens.out[i];
                if (o.curve.active() && !o.curve.check(o.device) && !o.curve.active()) changed=true;
            }
            if (changed) applySoftware(false);
        } else if (wp==iconTimer) addTray();
        return 0;
    case trayMessage:
        if (lp==WM_LBUTTONUP) showApp();
        else if (lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU) trayMenu();
        return 0;
    case reveal:showApp();return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR args,int) {
    instance=inst;
    const bool atSignIn=args && !lstrcmpiW(args,loginArgument);
    HANDLE mutex=CreateMutexW(nullptr,FALSE,mutexName);
    if (!mutex || GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND old=FindWindowW(className,nullptr);
        if (!atSignIn) {
            if (old) PostMessageW(old,reveal,0,0);
            else MessageBoxW(nullptr,L"couldn't open a second copy of Dusk",L"Dusk",MB_OK|MB_ICONINFORMATION);
        }
        if (mutex) CloseHandle(mutex);
        return 0;
    }
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR gdip=0;
    if (Gdiplus::GdiplusStartup(&gdip,&input,nullptr)!=Gdiplus::Ok) return 1;
    INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&cc)) return 1;
    dpi=GetDpiForSystem();
    smallIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,px(16),px(16),LR_DEFAULTCOLOR);
    bigIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,px(32),px(32),LR_DEFAULTCOLOR);
    WNDCLASSEXW wc={};
    wc.cbSize=sizeof(wc);wc.hInstance=inst;wc.lpfnWndProc=wndProc;
    wc.lpszClassName=className;wc.hIcon=bigIcon;wc.hIconSm=smallIcon;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if (!RegisterClassExW(&wc) || !registerSurfaces(inst)) return 1;
    mainWnd=CreateWindowExW(0,className,L"Dusk",style,CW_USEDEFAULT,CW_USEDEFAULT,
        px(width),px(height),nullptr,nullptr,inst,nullptr);
    if (!mainWnd) return 1;
    dpi=GetDpiForWindow(mainWnd);
    BOOL yes=TRUE;
    if (FAILED(DwmSetWindowAttribute(mainWnd,20,&yes,sizeof(yes)))) DwmSetWindowAttribute(mainWnd,19,&yes,sizeof(yes));
    POINT pt={};GetCursorPos(&pt);
    fitAt(pt.x,pt.y,true);dpi=GetDpiForWindow(mainWnd);fitAt(pt.x,pt.y,true);
    refreshFonts();
    if (!createControls()) {
        MessageBoxW(mainWnd,L"Windows couldn't open the display controls",L"Dusk",MB_ICONERROR);
        exitApp();return 1;
    }
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    hotkey=RegisterHotKey(mainWnd,resetKey,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'0')!=0;
    const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    login.init(SUCCEEDED(com));
    configPath();launchInTray=TrayPreference{iniPath}.read();
    addTray();
    bool skip=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
    // Dimmer uses this mutex. Avoid applying two sets of dimming at once
    HANDLE original=OpenMutexW(SYNCHRONIZE,FALSE,L"Dimmer");
    if (original) {
        CloseHandle(original);
        skip=true;
        MessageBoxW(mainWnd,L"Dimmer is still running, so i left your saved dimming off this time\n\nquit Dimmer from the tray first, then reopen Dusk to bring your levels back",L"Dusk",MB_OK|MB_ICONINFORMATION);
    }
    startupBypass=skip;
    configureDisplay(true);
    switchPage(screens.count()>1 ? IndividualTab : DesktopTab);
    if (shouldOpen(launchInTray,skip) || (!iconShown && !iconNeedsRetry)) {
        ShowWindow(mainWnd,SW_SHOWNORMAL);UpdateWindow(mainWnd);
        SetFocus(item(activeTab==IndividualTab?Row0:Slider));
    }
    MSG msg={};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (msg.message==WM_KEYDOWN && msg.wParam==VK_RETURN && msg.hwnd && IsChild(mainWnd,msg.hwnd)) {
            int id=GetDlgCtrlID(msg.hwnd);
            if (!(msg.lParam & (1LL<<30)) && !isSlider(id) && id>=DesktopTab && id<LastId &&
                IsWindowVisible(msg.hwnd) && IsWindowEnabled(msg.hwnd)) command(id);
            continue;
        }
        if (msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE) {hideApp();continue;}
        if (!IsDialogMessageW(mainWnd,&msg)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if (!stopping && IsWindow(mainWnd)) exitApp();
    if (bigIcon) DestroyIcon(bigIcon);
    if (smallIcon) DestroyIcon(smallIcon);
    if (SUCCEEDED(com)) CoUninitialize();
    Gdiplus::GdiplusShutdown(gdip);
    CloseHandle(mutex);
    return 0;
}
