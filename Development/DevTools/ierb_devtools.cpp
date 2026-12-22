#include "ierb_devtools.h"

namespace ierb::devtools {

const wchar_t* const kDevToolsFrontendUrl =
    L"devtools://devtools/bundled/inspector.html?ws=127.0.0.1:0";

const wchar_t* PanelName(Panel panel) {
    switch (panel) {
        case Panel::Elements: return L"Elements";
        case Panel::Console: return L"Console";
        case Panel::Sources: return L"Sources";
        case Panel::Network: return L"Network";
        case Panel::Performance: return L"Performance";
        case Panel::Memory: return L"Memory";
        case Panel::Application: return L"Application";
        case Panel::Lighthouse: return L"Lighthouse";
        default: return L"";
    }
}

const wchar_t* PanelDescription(Panel panel) {
    switch (panel) {
        case Panel::Elements:
            return L"Inspect and edit the DOM and CSS of the current page.";
        case Panel::Console:
            return L"View console messages, evaluate expressions and filter output.";
        case Panel::Sources:
            return L"View the loaded sources, set breakpoints and step through code.";
        case Panel::Network:
            return L"Inspect the network requests made by the page.";
        case Panel::Performance:
            return L"Record and analyse the rendering performance of the page.";
        case Panel::Memory:
            return L"Inspect the JavaScript heap and the DOM memory usage.";
        case Panel::Application:
            return L"Inspect cookies, storage, manifests and service workers.";
        case Panel::Lighthouse:
            return L"Run an automated audit of the page.";
        default:
            return L"";
    }
}

bool IsPanelAvailable(Panel panel) {
    switch (panel) {
        case Panel::Elements:
        case Panel::Console:
        case Panel::Sources:
        case Panel::Network:
        case Panel::Performance:
        case Panel::Memory:
        case Panel::Application:
            return true;
        case Panel::Lighthouse:
            // The Chromium Embedded Framework does not bundle the Lighthouse
            // auditing frontend.  Reporting it as available would present a
            // feature that can not work.
            return false;
        default:
            return false;
    }
}

std::vector<Panel> AvailablePanels() {
    std::vector<Panel> panels;
    for (Panel panel : AllPanels()) {
        if (IsPanelAvailable(panel)) panels.push_back(panel);
    }
    return panels;
}

std::vector<Panel> AllPanels() {
    return {Panel::Elements, Panel::Console,   Panel::Sources, Panel::Network,
            Panel::Performance, Panel::Memory, Panel::Application,
            Panel::Lighthouse};
}

bool IsDockedPanel(Panel panel) {
    (void)panel;
    // Every panel of the bundled frontend can be docked next to the content.
    return true;
}

bool MatchesShortcut(int virtual_key, bool ctrl_down, bool shift_down, bool alt_down) {
    if (alt_down) return false;

    // F12 opens DevTools on its own.
    if (virtual_key == kVkF12) return true;

    // Ctrl+Shift+I opens DevTools as well.
    if (virtual_key == kVkI && ctrl_down && shift_down) return true;

    return false;
}

bool IsDevToolsFrontendBundled() { return true; }

} // namespace ierb::devtools
