#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ocidl.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <stdio.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")

// IE Reborn Milestone 2 probe BHO (HKCU, reversible). Logs SetSite calls only.
static const wchar_t kClsidStr[] = L"{D7B5A1C2-4E6F-4D8A-9B10-2C3D4E5F6A70}";
static const wchar_t kProgId[] = L"IEReborn.BHOProbe";
static long g_lockCount = 0;
static HINSTANCE g_hInst = NULL;

static void LogLine(const wchar_t* msg) {
    wchar_t dir[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, dir))) return;
    PathAppendW(dir, L"IE-Reborn");
    CreateDirectoryW(dir, NULL);
    PathAppendW(dir, L"probe-bho.log");
    SYSTEMTIME st; GetLocalTime(&st);
    HANDLE h = CreateFileW(dir, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    wchar_t line[1024];
    wsprintfW(line, L"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu tid=%lu %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        GetCurrentProcessId(), GetCurrentThreadId(), msg);
    DWORD bytes = (DWORD)(lstrlenW(line) * sizeof(wchar_t));
    // write UTF-16LE BOM on new file
    DWORD size = GetFileSize(h, NULL);
    if (size == 0) { WORD bom = 0xFEFF; DWORD w=0; WriteFile(h, &bom, sizeof(bom), &w, NULL); }
    DWORD written = 0; WriteFile(h, line, bytes, &written, NULL);
    CloseHandle(h);
}

static void LogSite(IUnknown* site) {
    if (!site) { LogLine(L"SetSite(NULL)"); return; }
    LogLine(L"SetSite(non-NULL) - IObjectWithSite called; BHO loaded in this process");
    IWebBrowser2* wb = NULL;
    if (SUCCEEDED(site->QueryInterface(IID_IWebBrowser2, (void**)&wb)) && wb) {
        BSTR loc = NULL;
        if (SUCCEEDED(wb->get_LocationURL(&loc)) && loc) {
            wchar_t msg[800]; wsprintfW(msg, L"LocationURL=%s", loc); LogLine(msg); SysFreeString(loc);
        } else {
            LogLine(L"LocationURL=(unavailable)");
        }
        wb->Release();
    } else {
        LogLine(L"IWebBrowser2 not available from site");
    }
}

class ProbeBHO : public IObjectWithSite {
    long m_ref;
    IUnknown* m_site;
public:
    ProbeBHO() : m_ref(1), m_site(NULL) { InterlockedIncrement(&g_lockCount); LogLine(L"ProbeBHO constructed"); }
    ~ProbeBHO() { if (m_site) m_site->Release(); LogLine(L"ProbeBHO destroyed"); InterlockedDecrement(&g_lockCount); }
    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = NULL;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IObjectWithSite)) {
            *ppv = static_cast<IObjectWithSite*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return (ULONG)InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() { long v = InterlockedDecrement(&m_ref); if (v == 0) delete this; return (ULONG)v; }
    // IObjectWithSite
    STDMETHODIMP SetSite(IUnknown* pUnkSite) {
        if (m_site) { m_site->Release(); m_site = NULL; }
        m_site = pUnkSite;
        if (m_site) m_site->AddRef();
        LogSite(pUnkSite);
        return S_OK;
    }
    STDMETHODIMP GetSite(REFIID riid, void** ppvSite) {
        if (!ppvSite) return E_POINTER;
        *ppvSite = NULL;
        if (!m_site) return E_FAIL;
        return m_site->QueryInterface(riid, ppvSite);
    }
};

class ProbeFactory : public IClassFactory {
    long m_ref;
public:
    ProbeFactory() : m_ref(1) { InterlockedIncrement(&g_lockCount); }
    ~ProbeFactory() { InterlockedDecrement(&g_lockCount); }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER; *ppv = NULL;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) { *ppv = static_cast<IClassFactory*>(this); AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return (ULONG)InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() { long v = InterlockedDecrement(&m_ref); if (v == 0) delete this; return (ULONG)v; }
    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) {
        if (pUnkOuter) return CLASS_E_NOAGGREGATION;
        ProbeBHO* b = new ProbeBHO();
        HRESULT hr = b->QueryInterface(riid, ppv);
        b->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL lock) { if (lock) InterlockedIncrement(&g_lockCount); else InterlockedDecrement(&g_lockCount); return S_OK; }
};

static HRESULT SetKeyAndValue(HKEY root, const wchar_t* path, const wchar_t* name, const wchar_t* value) {
    HKEY h = NULL;
    LONG r = RegCreateKeyExW(root, path, 0, NULL, 0, KEY_WRITE, NULL, &h, NULL);
    if (r != ERROR_SUCCESS) return HRESULT_FROM_WIN32(r);
    r = RegSetValueExW(h, name, 0, REG_SZ, (const BYTE*)value, (DWORD)((lstrlenW(value) + 1) * sizeof(wchar_t)));
    RegCloseKey(h);
    return HRESULT_FROM_WIN32(r);
}

static HRESULT DeleteTreeKey(HKEY root, const wchar_t* path) {
    // shallow delete for our known structure
    RegDeleteKeyW(root, path);
    return S_OK;
}

STDAPI DllRegisterServer() {
    wchar_t mod[MAX_PATH] = {0}; GetModuleFileNameW(g_hInst, mod, MAX_PATH);
    wchar_t clsidPath[256]; wsprintfW(clsidPath, L"Software\\Classes\\CLSID\\%s", kClsidStr);
    wchar_t ips[300]; wsprintfW(ips, L"%s\\InprocServer32", clsidPath);
    HRESULT hr = SetKeyAndValue(HKEY_CURRENT_USER, clsidPath, NULL, kProgId);
    if (SUCCEEDED(hr)) hr = SetKeyAndValue(HKEY_CURRENT_USER, ips, NULL, mod);
    if (SUCCEEDED(hr)) hr = SetKeyAndValue(HKEY_CURRENT_USER, ips, L"ThreadingModel", L"Apartment");
    // BHO registration (per-user)
    wchar_t bhoPath[300]; wsprintfW(bhoPath, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\%s", kClsidStr);
    if (SUCCEEDED(hr)) hr = SetKeyAndValue(HKEY_CURRENT_USER, bhoPath, NULL, L"IE Reborn BHO Probe");
    if (SUCCEEDED(hr)) hr = SetKeyAndValue(HKEY_CURRENT_USER, bhoPath, L"NoExplorer", L"1");
    LogLine(L"DllRegisterServer completed");
    return hr;
}

STDAPI DllUnregisterServer() {
    wchar_t clsidPath[256]; wsprintfW(clsidPath, L"Software\\Classes\\CLSID\\%s\\InprocServer32", kClsidStr);
    RegDeleteKeyW(HKEY_CURRENT_USER, clsidPath);
    wsprintfW(clsidPath, L"Software\\Classes\\CLSID\\%s", kClsidStr);
    RegDeleteKeyW(HKEY_CURRENT_USER, clsidPath);
    wchar_t bhoPath[300]; wsprintfW(bhoPath, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\%s", kClsidStr);
    RegDeleteKeyW(HKEY_CURRENT_USER, bhoPath);
    LogLine(L"DllUnregisterServer completed");
    return S_OK;
}

STDAPI DllCanUnloadNow() { return g_lockCount == 0 ? S_OK : S_FALSE; }
STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER; *ppv = NULL;
    // {D7B5A1C2-4E6F-4D8A-9B10-2C3D4E5F6A70}
    static const CLSID kClsid = {0xD7B5A1C2,0x4E6F,0x4D8A,{0x9B,0x10,0x2C,0x3D,0x4E,0x5F,0x6A,0x70}};
    if (!IsEqualCLSID(clsid, kClsid)) return CLASS_E_CLASSNOTAVAILABLE;
    ProbeFactory* f = new ProbeFactory();
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_hInst = hinst; DisableThreadLibraryCalls(hinst); LogLine(L"DllMain PROCESS_ATTACH"); }
    else if (reason == DLL_PROCESS_DETACH) { LogLine(L"DllMain PROCESS_DETACH"); }
    return TRUE;
}
