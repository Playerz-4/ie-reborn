#define _ATL_APARTMENT_THREADED
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include "atl/AtlBho.h"
#include "atl/AtlDocObject.h"

class RebornAtlModule : public ATL::CAtlDllModuleT<RebornAtlModule> {
 public:
  // No typelib / no registry resource script. Registration is handled by explicit
  // Phase 7.5 scripts when explicitly authorized; this phase does not register.
};

static RebornAtlModule g_atlModule;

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
  return g_atlModule.DllMain(dwReason, lpReserved);
}

STDAPI DllCanUnloadNow(void) {
  return g_atlModule.DllCanUnloadNow();
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
  return g_atlModule.DllGetClassObject(rclsid, riid, ppv);
}

STDAPI DllRegisterServer(void) {
  return g_atlModule.DllRegisterServer(FALSE);
}

STDAPI DllUnregisterServer(void) {
  return g_atlModule.DllUnregisterServer(FALSE);
}
