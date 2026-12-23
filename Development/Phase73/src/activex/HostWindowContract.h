#pragma once
#include <windows.h>
#include <string>

namespace reborn::activex {

// Window embedding contract for hosting a renderer child surface inside the ActiveX DocObject.
// Source-only: no real Vega child window exists until verified renderer is launched.
struct HostWindowContract {
    HWND parent = nullptr;   // provided by IE/DocObject site
    HWND child = nullptr;    // renderer-owned child window (when available)
    RECT bounds{0,0,0,0};
};

inline bool is_valid_parent(HWND parent) { return parent != nullptr && IsWindow(parent) != FALSE; }

inline bool apply_bounds(HWND child, const RECT& r) {
    if (!child || !IsWindow(child)) return false;
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;
    if (w < 0 || h < 0) return false;
    return MoveWindow(child, r.left, r.top, w, h, TRUE) != FALSE;
}

inline void detach_child(HWND& child) {
    if (child && IsWindow(child)) {
        ShowWindow(child, SW_HIDE);
        SetParent(child, nullptr);
    }
    child = nullptr;
}

} // namespace reborn::activex
