// IE Reborn - Chromium DevTools integration policy.
//
// The DevTools frontend itself is supplied by the Chromium engine; this module
// owns the decisions around it: which keyboard shortcuts open it, which
// panels are available in the embedded engine, and how the DevTools window is
// hosted.
//
// Portable (no Windows / Chromium headers) so the rules can be unit tested.

#pragma once

#include <string>
#include <vector>

namespace ierb::devtools {

// Virtual key codes used by the shortcut check.  These match the Win32
// VK_ values so that the browser can pass its key event straight through.
constexpr int kVkF12 = 0x7B;
constexpr int kVkI = 0x49;

enum class Panel {
    Elements,
    Console,
    Sources,
    Network,
    Performance,
    Memory,
    Application,
    Lighthouse
};

// Display name of a panel, as shown in the DevTools UI.
const wchar_t* PanelName(Panel panel);

// One line description of what the panel shows.
const wchar_t* PanelDescription(Panel panel);

// True when the embedded Chromium engine ships the panel.
//
// Lighthouse is NOT available: the Chromium Embedded Framework does not bundle
// the Lighthouse auditing frontend.  It is reported as unavailable instead of
// being advertised and then failing at runtime.
bool IsPanelAvailable(Panel panel);

// All panels that are available, in the order the DevTools UI lists them.
std::vector<Panel> AvailablePanels();

// All known panels, including the unavailable ones.
std::vector<Panel> AllPanels();

// True when the panel needs to be opened as a separate window rather than
// docked next to the content.
bool IsDockedPanel(Panel panel);

// True when the given key combination opens DevTools.
// F12 and Ctrl+Shift+I are both supported.
bool MatchesShortcut(int virtual_key, bool ctrl_down, bool shift_down, bool alt_down);

// URL of the DevTools frontend bundled with the engine.
extern const wchar_t* const kDevToolsFrontendUrl;

// True when the engine was built with the DevTools frontend included.  The
// release builds of the Chromium Embedded Framework do include it.
bool IsDevToolsFrontendBundled();

} // namespace ierb::devtools
