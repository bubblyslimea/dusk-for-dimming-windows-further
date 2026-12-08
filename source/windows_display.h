#pragma once
#include <windows.h>
#include <strsafe.h>
#include "core.h"

namespace dusk {
template<class T> bool loadProc(HMODULE h, const char *symbol, T &dst) {
    FARPROC addr = h ? GetProcAddress(h, symbol) : nullptr;
    static_assert(sizeof(dst) == sizeof(addr), "Procedure address size");
    memcpy(&dst, &addr, sizeof(dst));
    return dst != nullptr;
}

struct WindowsDesktop {
    HMODULE dll = nullptr;
    BOOL (WINAPI *init)() = nullptr, (WINAPI *end)() = nullptr;
    BOOL (WINAPI *read)(Matrix*) = nullptr, (WINAPI *write)(Matrix*) = nullptr;
    bool started = false;
    bool ready() {
        if (started) return true;
        if (!dll) dll = LoadLibraryExW(L"Magnification.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        started = dll && loadProc(dll, "MagInitialize", init) &&
            loadProc(dll, "MagUninitialize", end) &&
            loadProc(dll, "MagGetFullscreenColorEffect", read) &&
            loadProc(dll, "MagSetFullscreenColorEffect", write) && init();
        return started;
    }
    bool get(Matrix &m) { return started && read(&m); }
    bool put(Matrix &m) { return started && write(&m); }
    void close() {
        if (started) end();
        if (dll) FreeLibrary(dll);
        dll = nullptr; started = false;
    }
};
} // namespace dusk
