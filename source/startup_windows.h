#pragma once
#include "startup.h"
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <strsafe.h>

namespace dusk {
constexpr wchar_t loginArgument[]=L"--dusk-login";
constexpr wchar_t linkDescription[]=L"Dusk display dimming at sign-in";
constexpr wchar_t linkFilename[]=L"Dusk - Display dimming.lnk";

struct TrayPreference {
    const wchar_t *path;
    bool read(bool fallback=false) const {
        if (!path || !*path) return fallback;
        return GetPrivateProfileIntW(L"Startup",L"MinimizeToTray",fallback?1:0,path)==1;
    }
    bool write(bool on) const {
        return path && *path && WritePrivateProfileStringW(L"Startup",L"MinimizeToTray",on?L"1":L"0",path);
    }
};

struct ShortcutObject {
    IShellLinkW *shell=nullptr;
    IPersistFile *file=nullptr;
    ShortcutObject() {
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,
                            IID_IShellLinkW,reinterpret_cast<void**>(&shell))))
            shell->QueryInterface(IID_IPersistFile,reinterpret_cast<void**>(&file));
    }
    ~ShortcutObject() {if (file) file->Release(); if (shell) shell->Release();}
    ShortcutObject(const ShortcutObject&)=delete;
    ShortcutObject& operator=(const ShortcutObject&)=delete;
};

struct LoginShortcut {
    wchar_t exe[MAX_PATH]{}, folder[MAX_PATH]{}, shortcut[MAX_PATH]{};
    bool available=false;
    bool init(bool comReady) {
        if (!comReady) return false;
        DWORD n=GetModuleFileNameW(nullptr,exe,ARRAYSIZE(exe));
        if (!n || n>=ARRAYSIZE(exe)) return false;
        if (FAILED(StringCchCopyW(folder,ARRAYSIZE(folder),exe))) return false;
        wchar_t *sep=wcsrchr(folder,L'\\');
        if (!sep) return false;
        if (sep==folder+2 && folder[1]==L':') ++sep;
        *sep=0;
        available=locate(false);
        return available;
    }
    bool locate(bool create) {
        PWSTR path=nullptr;
        HRESULT hr=SHGetKnownFolderPath(FOLDERID_Startup,
            create?KF_FLAG_CREATE:KF_FLAG_DONT_VERIFY,nullptr,&path);
        if (SUCCEEDED(hr) && path)
            hr=StringCchPrintfW(shortcut,ARRAYSIZE(shortcut),L"%ls\\%ls",path,linkFilename);
        CoTaskMemFree(path);
        return SUCCEEDED(hr) && *shortcut;
    }
    LinkState inspectFile(const wchar_t *path) const {
        DWORD attrs=GetFileAttributesW(path);
        if (attrs==INVALID_FILE_ATTRIBUTES) {
            DWORD error=GetLastError();
            if (error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND) return LinkState::absent;
            return LinkState::unavailable;
        }
        if (attrs & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) return LinkState::unrelated;
        ShortcutObject obj;
        if (!obj.file || FAILED(obj.file->Load(path,STGM_READ|STGM_SHARE_DENY_WRITE))) return LinkState::unavailable;
        wchar_t args[256]{},description[256]{},target[MAX_PATH]{};
        if (FAILED(obj.shell->GetArguments(args,ARRAYSIZE(args))) ||
            FAILED(obj.shell->GetDescription(description,ARRAYSIZE(description))) ||
            lstrcmpW(args,loginArgument) || lstrcmpW(description,linkDescription))
            return LinkState::unrelated;
        if (FAILED(obj.shell->GetPath(target,ARRAYSIZE(target),nullptr,SLGP_RAWPATH)) || !*target)
            return LinkState::unavailable;
        return CompareStringOrdinal(target,-1,exe,-1,TRUE)==CSTR_EQUAL ?
            LinkState::current : LinkState::otherCopy;
    }
    LinkState inspect() const {
        return available?inspectFile(shortcut):LinkState::unavailable;
    }
    bool createFile(const wchar_t *dest) const {
        ShortcutObject obj;
        return obj.file && SUCCEEDED(obj.shell->SetPath(exe)) &&
            SUCCEEDED(obj.shell->SetArguments(loginArgument)) &&
            SUCCEEDED(obj.shell->SetWorkingDirectory(folder)) &&
            SUCCEEDED(obj.shell->SetDescription(linkDescription)) &&
            SUCCEEDED(obj.shell->SetShowCmd(SW_SHOWNORMAL)) &&
            SUCCEEDED(obj.file->Save(dest,TRUE));
    }
    bool install(LinkState old) {
        if (!available || (old!=LinkState::absent && old!=LinkState::otherCopy) ||
            !locate(true) || inspect()!=old) return false;
        // Build and inspect a unique temporary link outside the Startup folder.
        GUID guid{};wchar_t suffix[48]{},tempDir[MAX_PATH]{},tempFile[MAX_PATH]{};
        DWORD n=GetTempPathW(ARRAYSIZE(tempDir),tempDir);
        if (!n || n>=ARRAYSIZE(tempDir) || FAILED(CoCreateGuid(&guid)) ||
            !StringFromGUID2(guid,suffix,ARRAYSIZE(suffix)) ||
            FAILED(StringCchPrintfW(tempFile,ARRAYSIZE(tempFile),L"%lsDusk-%ls.lnk",tempDir,suffix))) return false;
        if (GetFileAttributesW(tempFile)!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
        bool ok=createFile(tempFile) && inspectFile(tempFile)==LinkState::current && inspect()==old;
        DWORD flags=MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH;
        if (old==LinkState::otherCopy) flags|=MOVEFILE_REPLACE_EXISTING;
        if (ok) ok=MoveFileExW(tempFile,shortcut,flags)!=FALSE;
        if (!ok) DeleteFileW(tempFile);
        return ok;
    }
    bool removeOwned() const {
        return inspect()==LinkState::current && DeleteFileW(shortcut)!=FALSE;
    }
};
} // namespace dusk
