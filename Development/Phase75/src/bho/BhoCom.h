#pragma once
#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <olectl.h>
#include <exdisp.h>

// ReB0rn Phase 7.5 BHO CLSID (NOT REGISTERED; documented for future authorized HKCU registration only).
// {D7A4B8C1-6D31-4F2A-9E55-100000000001}
inline const CLSID CLSID_RebornBHO = {0xd7a4b8c1, 0x6d31, 0x4f2a, {0x9e, 0x55, 0x10, 0x0, 0x0, 0x0, 0x0, 0x1}};

namespace phase75 {
extern volatile LONG g_server_locks;
extern volatile LONG g_server_objects;

// DWebBrowserEvents2 BeforeNavigate2 DISPID.
constexpr DISPID kDispIdBeforeNavigate2 = 250;
} // namespace phase75