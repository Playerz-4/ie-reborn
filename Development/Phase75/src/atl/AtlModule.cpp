#define _ATL_APARTMENT_THREADED
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include "atl/AtlBho.h"
#include "atl/AtlDocObject.h"

class RebornAtlModule : public ATL::CAtlDllModuleT<RebornAtlModule> {
 public:
  // no typelib
};

static RebornAtlModule g_atlModule;

BEGIN_OBJECT_MAP(ObjectMap)
  OBJECT_ENTRY(phase75::atl::CLSID_RebornBhoAtl, phase75::atl::RebornAtlBho)
  OBJECT_ENTRY(phase75::atl::CLSID_RebornDocObject, phase75::atl::RebornDocObject)
END_OBJECT_MAP()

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

