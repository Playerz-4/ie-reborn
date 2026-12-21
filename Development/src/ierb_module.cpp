#include "ierb_atl.h"
#include "ierb_bho.h"
#include "ierb_command.h"
#include <shlwapi.h>

CIERebornModule _AtlModule;

extern "C" BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID lpReserved) {
    if (dwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hInstance);
        CIERebornBHO::RegisterWindowClass(hInstance);
    }
    return _AtlModule.DllMain(dwReason, lpReserved);
}

STDAPI DllCanUnloadNow(void) {
    return _AtlModule.DllCanUnloadNow();
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    return _AtlModule.DllGetClassObject(rclsid, riid, ppv);
}

// Registration is intentionally performed by per-user PowerShell scripts only.
STDAPI DllRegisterServer(void) {
    return S_OK;
}

STDAPI DllUnregisterServer(void) {
    return S_OK;
}
