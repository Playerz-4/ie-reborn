#pragma once
#include <windows.h>
#include <string>

namespace reborn::com {

void ModuleAddRef();
void ModuleRelease();
long ModuleLockCount();
HINSTANCE ModuleInstance();
void SetModuleInstance(HINSTANCE h);

std::wstring GuidToString(REFGUID guid);
HRESULT RegisterComServerHKCU(REFGUID clsid, const wchar_t* name, const wchar_t* threadingModel, const wchar_t* modulePath = nullptr);
HRESULT UnregisterComServerHKCU(REFGUID clsid);
HRESULT RegisterBHOUnderHKCU(REFGUID clsid, const wchar_t* name);
HRESULT UnregisterBHOUnderHKCU(REFGUID clsid);

} // namespace reborn::com
