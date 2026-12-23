#include <windows.h>
#include <new>
#include "../common/ComModule.h"
#include "../common/ClassFactory.h"
#include "../common/Guids.h"
#include "RebornDocObject.h"

using reborn::activex::RebornDocObject;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        reborn::com::SetModuleInstance(hModule);
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

STDAPI DllCanUnloadNow() {
    return reborn::com::ModuleLockCount() == 0 ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, CLSID_RebornDocObject)) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) reborn::com::SimpleClassFactory<RebornDocObject>();
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

STDAPI DllRegisterServer() {
    // HKCU-only COM class registration. DocObject/MIME activation keys are NOT auto-written here
    // beyond class registration; see per-user test utility/report for explicit test steps.
    return reborn::com::RegisterComServerHKCU(CLSID_RebornDocObject, L"IE Reborn DocObject (Phase73 prototype)", L"Apartment");
}

STDAPI DllUnregisterServer() {
    return reborn::com::UnregisterComServerHKCU(CLSID_RebornDocObject);
}
