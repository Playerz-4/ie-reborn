#define _ATL_APARTMENT_THREADED
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include <objbase.h>
#include <shlwapi.h>
#include "atl/AtlBho.h"
#include "atl/AtlDocObject.h"

class RebornAtlModule : public ATL::CAtlDllModuleT<RebornAtlModule> {
 public:
  // No typelib / no registry resource script. Registration is handled by explicit
  // Phase 7.5 scripts when explicitly authorized; this phase does not register.
};

static RebornAtlModule g_atlModule;

static void SafeAppendDiag(const char* line) {
  if (!line) return;
  char path[MAX_PATH * 2] = {};
  DWORD n = GetTempPathA(MAX_PATH, path);
  if (n == 0 || n >= MAX_PATH) {
    lstrcpynA(path, "C:\\Windows\\Temp\\ie_reborn_bho_atl.log", (int)sizeof(path));
  } else {
    lstrcatA(path, "ie_reborn_bho_atl.log");
  }
  HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return;
  DWORD written = 0;
  DWORD len = (DWORD)lstrlenA(line);
  WriteFile(h, line, len, &written, NULL);
  CloseHandle(h);
}

static void FormatGuid(const GUID& g, char* out, int outCch) {
  if (!out || outCch < 40) return;
  wnsprintfA(out, outCch, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
    g.Data1, (unsigned)g.Data2, (unsigned)g.Data3,
    g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
}

static const char* ArchName() {
#if defined(_M_X64)
  return "x64";
#elif defined(_M_IX86)
  return "x86";
#else
  return "unknown";
#endif
}

static void LogEventf(const char* event, const char* detail) {
  char line[768] = {};
  SYSTEMTIME st = {};
  GetLocalTime(&st);
  wnsprintfA(line, sizeof(line), "ts=%04u-%02u-%02uT%02u:%02u:%02u.%03uZ event=%s detail=%s pid=%lu tid=%lu arch=%s\r\n",
    (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
    (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds,
    event ? event : "", detail ? detail : "",
    (unsigned long)GetCurrentProcessId(), (unsigned long)GetCurrentThreadId(), ArchName());
  SafeAppendDiag(line);
}

static void LogClassObjectRequest(REFCLSID rclsid, REFIID riid, HRESULT hr) {
  char clsid[48] = {}; char iid[48] = {}; char detail[256] = {};
  FormatGuid(rclsid, clsid, sizeof(clsid));
  FormatGuid(riid, iid, sizeof(iid));
  wnsprintfA(detail, sizeof(detail), "clsid=%s iid=%s hr=0x%08lX", clsid, iid, (unsigned long)hr);
  LogEventf("DllGetClassObject", detail);
}

// Phase 7.5.3I.2 root-cause fix:
// Use OBJECT_ENTRY_AUTO so CAtlDllModuleT's ATL7+ auto object map is populated.
// The previous BEGIN_OBJECT_MAP/OBJECT_ENTRY named map was never wired into
// CAtlDllModuleT, leaving the object map empty and causing DllGetClassObject to
// return CLASS_E_CLASSNOTAVAILABLE (0x80040111) for valid CLSIDs.
using phase75::atl::RebornAtlBho;
using phase75::atl::RebornDocObject;
OBJECT_ENTRY_AUTO(phase75::atl::CLSID_RebornBhoAtl, RebornAtlBho)
OBJECT_ENTRY_AUTO(phase75::atl::CLSID_RebornDocObject, RebornDocObject)

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD dwReason, LPVOID lpReserved) {
  if (dwReason == DLL_PROCESS_ATTACH) {
    LogEventf("DllMain", "PROCESS_ATTACH");
  } else if (dwReason == DLL_PROCESS_DETACH) {
    LogEventf("DllMain", "PROCESS_DETACH");
  }
  return g_atlModule.DllMain(dwReason, lpReserved);
}

STDAPI DllCanUnloadNow(void) {
  return g_atlModule.DllCanUnloadNow();
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
  const HRESULT hr = g_atlModule.DllGetClassObject(rclsid, riid, ppv);
  LogClassObjectRequest(rclsid, riid, hr);
  return hr;
}

STDAPI DllRegisterServer(void) {
  return g_atlModule.DllRegisterServer(FALSE);
}

STDAPI DllUnregisterServer(void) {
  return g_atlModule.DllUnregisterServer(FALSE);
}
