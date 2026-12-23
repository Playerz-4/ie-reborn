#include <windows.h>
#include <new>
#include "bho/BhoCom.h"
#include "bho/ClassFactory.h"

HINSTANCE g_hInst = nullptr;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID /*reserved*/) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_hInst = hModule;
    DisableThreadLibraryCalls(hModule);
  }
  return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
  if (!ppv) return E_POINTER;
  *ppv = nullptr;
  if (!IsEqualCLSID(rclsid, CLSID_RebornBHO)) return CLASS_E_CLASSNOTAVAILABLE;
  auto* factory = new (std::nothrow) phase75::RebornClassFactory();
  if (!factory) return E_OUTOFMEMORY;
  HRESULT hr = factory->QueryInterface(riid, ppv);
  factory->Release();
  return hr;
}

STDAPI DllCanUnloadNow() {
  const bool canUnload = (phase75::g_server_locks == 0 && phase75::g_server_objects == 0);
  return canUnload ? S_OK : S_FALSE;
}
