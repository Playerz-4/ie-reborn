#include <windows.h>
#include <new>
#include "../common/ComModule.h"
#include "../common/ClassFactory.h"
#include "../common/Guids.h"
#include "RebornBHO.h"

using reborn::bho::RebornBHO;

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
    if (!IsEqualCLSID(rclsid, CLSID_RebornBHO)) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) reborn::com::SimpleClassFactory<RebornBHO>();
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

STDAPI DllRegisterServer() {
    HRESULT hr = reborn::com::RegisterComServerHKCU(CLSID_RebornBHO, L"IE Reborn BHO (Phase73 prototype)", L"Apartment");
    if (FAILED(hr)) return hr;
    return reborn::com::RegisterBHOUnderHKCU(CLSID_RebornBHO, L"IE Reborn BHO (Phase73 prototype)");
}

STDAPI DllUnregisterServer() {
    reborn::com::UnregisterBHOUnderHKCU(CLSID_RebornBHO);
    reborn::com::UnregisterComServerHKCU(CLSID_RebornBHO);
    return S_OK;
}
