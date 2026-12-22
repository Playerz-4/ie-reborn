#pragma once
#include <windows.h>
#include <string>
#include <shlobj.h>

namespace ierb {

static const wchar_t kContainerClass[] = L"IERebornContainerClass";
static const wchar_t kHostMsgClass[]   = L"IERebornHostMsgClass";

// WM_APP range used by BHO <-> CEF host WM_COPYDATA IPC.
enum {
    IERB_HOST_READY    = WM_APP + 1,
    IERB_NAVIGATE      = WM_APP + 2,
    IERB_RESIZE        = WM_APP + 3,
    IERB_SETFOCUS      = WM_APP + 4,
    IERB_COMMAND       = WM_APP + 5,
    IERB_TITLE         = WM_APP + 10,
    IERB_LOADSTATE     = WM_APP + 11,
    IERB_DOWNLOAD      = WM_APP + 12,
    IERB_ERROR         = WM_APP + 13,
    // Opens a new tab with the URL in the payload.  Used by the proof of
    // concept automation channel.
    IERB_NEWTAB        = WM_APP + 14
};

struct CopyDataText {
    wchar_t text[4096];
};

struct CopyDataRect {
    RECT rect;
};

inline std::wstring GetAppDataRoot() {
    wchar_t path[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, path))) {
        return std::wstring(path) + L"\\IE-Reborn";
    }
    return L"C:\\IE-Reborn";
}

inline std::wstring GetModuleDir(HMODULE module) {
    wchar_t path[MAX_PATH] = {0};
    DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring s(path);
    size_t p = s.find_last_of(L"\\/");
    return p == std::wstring::npos ? s : s.substr(0, p);
}

inline std::wstring ToWString(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

inline std::string ToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0, NULL, NULL);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n, NULL, NULL);
    return out;
}

inline bool SendText(HWND target, UINT message, const std::wstring& text) {
    if (!::IsWindow(target)) return false;
    CopyDataText data = {0};
    wcsncpy_s(data.text, text.c_str(), _countof(data.text) - 1);
    COPYDATASTRUCT cds = {0};
    cds.dwData = message;
    cds.cbData = sizeof(data);
    cds.lpData = &data;
    return ::SendMessageW(target, WM_COPYDATA, 0, (LPARAM)&cds) != 0;
}

inline bool SendRect(HWND target, UINT message, const RECT& rect) {
    if (!::IsWindow(target)) return false;
    CopyDataRect data; data.rect = rect;
    COPYDATASTRUCT cds = {0};
    cds.dwData = message;
    cds.cbData = sizeof(data);
    cds.lpData = &data;
    return ::SendMessageW(target, WM_COPYDATA, 0, (LPARAM)&cds) != 0;
}

inline bool IsOverlayUrl(const std::wstring& url) {
    return url.empty() || url.compare(0, 6, L"about:") == 0 ||
           url.compare(0, 5, L"res:") == 0 ||
           url.compare(0, 8, L"chrome:") == 0 ||
           url.compare(0, 6, L"ierb:") == 0 ||
           url.compare(0, 9, L"file:///C:\\Windows") == 0;
}

} // namespace ierb
