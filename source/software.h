#pragma once
#include <windows.h>
#include <strsafe.h>
#include <dwmapi.h>
#include "individual.h"

namespace dusk {
constexpr wchar_t shadeClass[]=L"Dusk.Software.Shade";
constexpr wchar_t badgeClass[]=L"Dusk.Software.Number";
constexpr DWORD passive=WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TOPMOST;

inline LRESULT CALLBACK surfaceProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:{
        PAINTSTRUCT p={};
        HDC dc=BeginPaint(w,&p);
        RECT r;GetClientRect(w,&r);
        wchar_t caption[32]{};
        if (GetWindowTextW(w,caption,ARRAYSIZE(caption))) {
            SetDCBrushColor(dc,RGB(22,25,35));
            FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
            SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,204,138));
            HFONT font=CreateFontW(-int(r.bottom*0.58),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            HGDIOBJ old=SelectObject(dc,font);
            DrawTextW(dc,caption,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
            SelectObject(dc,old);DeleteObject(font);
        } else FillRect(dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(w,&p);return 0;
    }
    }
    return DefWindowProcW(w,msg,wp,lp);
}
inline bool registerSurfaces(HINSTANCE h) {
    WNDCLASSW wc={};
    wc.lpfnWndProc=surfaceProc;wc.hInstance=h;wc.lpszClassName=shadeClass;
    if (!RegisterClassW(&wc)) return false;
    wc.lpszClassName=badgeClass;
    return RegisterClassW(&wc)!=0;
}
inline HWND makeSurface(const RECT &r,int alpha,const wchar_t *caption=nullptr) {
    // Mark these as non-fullscreen before first show. Both halves also have
    // strictly smaller client areas than the monitor, even at mixed DPI.
    HWND w=CreateWindowExW(passive,caption?badgeClass:shadeClass,caption?caption:L"",
          WS_POPUP,r.left,r.top,r.right-r.left,r.bottom-r.top,
          nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if (!w) return nullptr;
    BOOL disable=TRUE;
    DwmSetWindowAttribute(w,DWMWA_TRANSITIONS_FORCEDISABLED,&disable,sizeof(disable));
    if (!SetPropW(w,L"NonRudeHWND",(HANDLE)(INT_PTR)TRUE) ||
        !SetLayeredWindowAttributes(w,0,(BYTE)alpha,LWA_ALPHA) ||
        !SetWindowPos(w,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,
            SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER)) {
        DestroyWindow(w);return nullptr;
    }
    UpdateWindow(w);
    return w;
}
struct Shade {
    HWND part[2]={};
    int alpha=0;
    void clear() {
        for (auto &w:part) {if(w) DestroyWindow(w);w=nullptr;}
        alpha=0;
    }
    bool set(const RECT &bounds,int n) {
        if (n==alpha) return true;
        if (!n) {clear();return true;}
        RECT r[2]={bounds,bounds};
        r[0].bottom=r[1].top=bounds.top+(bounds.bottom-bounds.top)/2;
        for (int i=0;i<2;++i) {
            if (!part[i]) part[i]=makeSurface(r[i],n);
            else if (!SetLayeredWindowAttributes(part[i],0,(BYTE)n,LWA_ALPHA)) {clear();return false;}
            if (!part[i]) {clear();return false;}
        }
        alpha=n;return true;
    }
};
struct CurveDevice {
    HDC dc=nullptr;
    bool open(const wchar_t *name) {
        if (!dc && name && *name) dc=CreateDCW(name,name,nullptr,nullptr);
        return dc!=nullptr;
    }
    bool read(Ramp &r) {return dc && GetDeviceGammaRamp(dc,&r);}
    bool write(Ramp &r) {return dc && SetDeviceGammaRamp(dc,&r);}
    void close() {if(dc) DeleteDC(dc);dc=nullptr;}
};
struct Output {
    RECT rect{};
    wchar_t name[CCHDEVICENAME]{}, model[72]{}, key[40]{};
    int number=0;
    bool primary=false, sdr=false;
    HWND badge=nullptr;
    Shade shade;
    OutputCurve curve;
    CurveDevice device;
    void hideBadge() {if(badge) DestroyWindow(badge);badge=nullptr;}
    void identify() {
        hideBadge();
        wchar_t label[18];StringCchPrintfW(label,ARRAYSIZE(label),L"%d",number);
        int h=limit((rect.bottom-rect.top)/8,68,180);
        int x=rect.left+(rect.right-rect.left)/2,y=rect.top+(rect.bottom-rect.top)/2;
        RECT area={x-h,y-h/2,x+h,y-h/2+h};
        badge=makeSurface(area,248,label);
    }
    bool apply(int target,int shared,bool permit,bool preview) {
        const int gain=remainingGain(target,shared);
        bool canUse=sdr && permit && !curve.blocked && gain<unit;
        if (canUse && !preview && !device.open(name)) {curve.blocked=true;canUse=false;}
        bool ok=curve.adjust(device,gain,canUse,preview);
        if (!curve.active()) device.close();
        bool rendered=shade.set(rect,opacity(gain,curve.gain));
        return ok && rendered;
    }
    bool close() {
        hideBadge();shade.clear();
        bool restored=curve.release(device);
        if (!restored) restored=curve.release(device);
        device.close();return restored;
    }
};
struct Outputs {
    Output out[maxScreens]{};
    Levels levels;
    int page=0;
    int count() const {return levels.count;}
    Output *byName(const wchar_t *name) {
        for (int i=0;i<count();++i) if (!lstrcmpiW(out[i].name,name)) return &out[i];
        return nullptr;
    }
    static BOOL CALLBACK collect(HMONITOR hm,HDC,LPRECT,LPARAM data) {
        auto &s=*reinterpret_cast<Outputs*>(data);
        if (s.count()>=maxScreens) return FALSE;
        MONITORINFOEXW mi={};mi.cbSize=sizeof(mi);
        if (!GetMonitorInfoW(hm,&mi) || mi.rcMonitor.bottom<=mi.rcMonitor.top ||
            mi.rcMonitor.right<=mi.rcMonitor.left || s.byName(mi.szDevice)) return TRUE;
        int i=s.levels.count++;
        Output &o=s.out[i];
        StringCchCopyW(o.name,ARRAYSIZE(o.name),mi.szDevice);
        o.primary=(mi.dwFlags&MONITORINFOF_PRIMARY)!=0;
        o.rect=mi.rcMonitor;
        for (auto ch:o.name) {
            if (!ch) break;
            if (ch>=L'0' && ch<=L'9' && o.number<100000) o.number=o.number*10+(ch-L'0');
        }
        if (!o.number) o.number=i+1;
        DISPLAY_DEVICEW monitor={};monitor.cb=sizeof(monitor);
        bool found=EnumDisplayDevicesW(o.name,0,&monitor,EDD_GET_DEVICE_INTERFACE_NAME)!=FALSE;
        auto hash=hashName(found && *monitor.DeviceID ? monitor.DeviceID : o.name);
        StringCchPrintfW(o.key,ARRAYSIZE(o.key),L"Display_%08lX%08lX",DWORD(hash>>32),DWORD(hash));
        return TRUE;
    }
    void readPaths() {
        // Query active display paths, including direct connections and docks.
        // Unknown color modes and cloned outputs remain on the layer path.
        UINT32 np=0,nm=0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&np,&nm)!=ERROR_SUCCESS ||
            !np || !nm || np>128 || nm>512) return;
        DISPLAYCONFIG_PATH_INFO paths[128]={};
        DISPLAYCONFIG_MODE_INFO modes[512]={};
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&np,paths,&nm,modes,nullptr)!=ERROR_SUCCESS) return;
        int seen[maxScreens]={};
        for (UINT32 j=0;j<np;++j) {
            auto &p=paths[j];
            DISPLAYCONFIG_SOURCE_DEVICE_NAME src={};
            src.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(src),p.sourceInfo.adapterId,p.sourceInfo.id};
            if (DisplayConfigGetDeviceInfo(&src.header)!=ERROR_SUCCESS) continue;
            Output *o=byName(src.viewGdiDeviceName);
            if (!o) continue;
            if (++seen[o-out]>1) {
                o->sdr=false;
                StringCchCopyW(o->model,ARRAYSIZE(o->model),L"mirrored");
                continue;
            }
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color={};
            color.header={DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO,sizeof(color),p.targetInfo.adapterId,p.targetInfo.id};
            o->sdr=DisplayConfigGetDeviceInfo(&color.header)==ERROR_SUCCESS &&
                !color.advancedColorEnabled && !color.wideColorEnforced;
            DISPLAYCONFIG_TARGET_DEVICE_NAME target={};
            target.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(target),p.targetInfo.adapterId,p.targetInfo.id};
            if (DisplayConfigGetDeviceInfo(&target.header)==ERROR_SUCCESS) {
                target.monitorFriendlyDeviceName[63]=0;
                StringCchCopyW(o->model,ARRAYSIZE(o->model),target.monitorFriendlyDeviceName);
            }
        }
    }
    bool scan() {
        if (count()!=0) return false;
        if (!EnumDisplayMonitors(nullptr,nullptr,collect,reinterpret_cast<LPARAM>(this)) || !count()) return false;
        readPaths();
        for (int i=0;i<count();++i) {
            for (int j=i+1;j<count();++j) if (out[j].number<out[i].number) {
                Output tmp=out[i];out[i]=out[j];out[j]=tmp;
            }
        }
        // Duplicate device interface paths are rare. Include the GDI output
        // name in those keys so two identical panels do not share a setting.
        bool duplicate[maxScreens]={};
        for (int i=0;i<count();++i) for (int j=i+1;j<count();++j)
            if (!lstrcmpiW(out[i].key,out[j].key)) duplicate[i]=duplicate[j]=true;
        for (int i=0;i<count();++i) if (duplicate[i]) {
            wchar_t suffix[16];StringCchPrintfW(suffix,ARRAYSIZE(suffix),L"_%d",out[i].number);
            StringCchCatW(out[i].key,ARRAYSIZE(out[i].key),suffix);
        }
        return true;
    }
    bool anyShade() const {
        for (int i=0;i<count();++i) if (out[i].shade.alpha>0) return true;
        return false;
    }
    void hideNumbers() {for (int i=0;i<count();++i) out[i].hideBadge();}
    bool close() {
        bool ok=true;
        for (int i=0;i<count();++i) {if (!out[i].close()) ok=false;out[i]=Output{};}
        levels=Levels{};page=0;return ok;
    }
};
} // namespace dusk
