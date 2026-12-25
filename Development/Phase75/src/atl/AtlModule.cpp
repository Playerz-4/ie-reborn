#define _ATL_APARTMENT_THREADED
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include <fstream>
#include <string>
#include "atl/AtlBho.h"
#include "atl/AtlDocObject.h"

class RebornAtlModule : public ATL::CAtlDllModuleT<RebornAtlModule> {
 public:
  // No typelib / no registry resource script. Registration is handled by explicit
  // Phase 7.5 scripts when explicitly authorized; this phase does not register.
};

static RebornAtlModule g_atlModule;

static void AtlDiagLog(const char* event, const char* detail) {
  try {
    char tmp[MAX_PATH] = {};
    DWORD n = GetTempPathA(MAX_PATH, tmp);
    std::string path = (n > 0 && n < MAX_PATH) ? (std::string(tmp) + "ie_reborn_bho_atl.log") : std::string("ie_reborn_bho_atl.log");
    std::ofstream f(path, std::ios::app);
    if (!f) return;
    f << "event=" << (event ? event : "") << " detail=" << (detail ? detail : "")
      << " pid=" << GetCurrentProcessId() << " tid=" << GetCurrentThreadId() << "\r\n";
  } catch (...) {}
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
  if (dwReason == DLL_PROCESS_ATTACH) AtlDiagLog("DllMain", "PROCESS_ATTACH");
  else if (dwReason == DLL_PROCESS_DETACH) AtlDiagLog("DllMain", "PROCESS_DETACH");
  return g_atlModule.DllMain(dwReason, lpReserved);
}

STDAPI DllCanUnloadNow(void) {
  return g_atlModule.DllCanUnloadNow();
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
  AtlDiagLog("DllGetClassObject", "called");
  return g_atlModule.DllGetClassObject(rclsid, riid, ppv);
}

STDAPI DllRegisterServer(void) {
  return g_atlModule.DllRegisterServer(FALSE);
}

STDAPI DllUnregisterServer(void) {
  return g_atlModule.DllUnregisterServer(FALSE);
}
