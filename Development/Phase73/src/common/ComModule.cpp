#include "ComModule.h"
#include <objbase.h>
#include <strsafe.h>

namespace reborn::com {

static long g_locks = 0;
static HINSTANCE g_inst = nullptr;

void ModuleAddRef() { InterlockedIncrement(&g_locks); }
void ModuleRelease() { InterlockedDecrement(&g_locks); }
long ModuleLockCount() { return g_locks; }
HINSTANCE ModuleInstance() { return g_inst; }
void SetModuleInstance(HINSTANCE h) { g_inst = h; }

std::wstring GuidToString(REFGUID guid) {
    wchar_t buf[64] = {};
    StringFromGUID2(guid, buf, 64);
    return std::wstring(buf);
}

static HRESULT SetRegString(HKEY root, const std::wstring& subkey, const wchar_t* name, const std::wstring& value) {
    HKEY h = nullptr;
    LONG r = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr);
    if (r != ERROR_SUCCESS) return HRESULT_FROM_WIN32(r);
    r = RegSetValueExW(h, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(h);
    return r == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(r);
}

HRESULT RegisterComServerHKCU(REFGUID clsid, const wchar_t* name, const wchar_t* threadingModel, const wchar_t* modulePath) {
    // HKCU only. No HKLM.
    const std::wstring clsidStr = GuidToString(clsid);
    const std::wstring base = L"Software\\Classes\\CLSID\\" + clsidStr;
    wchar_t pathBuf[MAX_PATH] = {};
    const wchar_t* path = modulePath;
    if (!path || !*path) {
        if (!GetModuleFileNameW(g_inst, pathBuf, MAX_PATH)) return HRESULT_FROM_WIN32(GetLastError());
        path = pathBuf;
    }
    HRESULT hr = SetRegString(HKEY_CURRENT_USER, base, nullptr, name ? name : L"ReB0rn COM Object");
    if (FAILED(hr)) return hr;
    hr = SetRegString(HKEY_CURRENT_USER, base + L"\\InprocServer32", nullptr, path);
    if (FAILED(hr)) return hr;
    hr = SetRegString(HKEY_CURRENT_USER, base + L"\\InprocServer32", L"ThreadingModel", threadingModel ? threadingModel : L"Apartment");
    return hr;
}

HRESULT UnregisterComServerHKCU(REFGUID clsid) {
    const std::wstring clsidStr = GuidToString(clsid);
    const std::wstring base = L"Software\\Classes\\CLSID\\" + clsidStr;
    // delete child then parent
    RegDeleteTreeW(HKEY_CURRENT_USER, (base + L"\\InprocServer32").c_str());
    RegDeleteTreeW(HKEY_CURRENT_USER, base.c_str());
    return S_OK;
}

HRESULT RegisterBHOUnderHKCU(REFGUID clsid, const wchar_t* name) {
    const std::wstring clsidStr = GuidToString(clsid);
    const std::wstring base = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\" + clsidStr;
    // value name "NoExplorer"=1 is common? No - do not set unknown policy values. Just create key and default.
    return SetRegString(HKEY_CURRENT_USER, base, nullptr, name ? name : L"ReB0rn BHO");
}

HRESULT UnregisterBHOUnderHKCU(REFGUID clsid) {
    const std::wstring clsidStr = GuidToString(clsid);
    const std::wstring base = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\" + clsidStr;
    RegDeleteTreeW(HKEY_CURRENT_USER, base.c_str());
    return S_OK;
}

} // namespace reborn::com


