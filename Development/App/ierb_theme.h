// IE Reborn - browser themes.
//
// Themes belong to the IE Reborn application layer: the theme repaints the
// native IE11-style chrome (tab strip, tool bar, favourites bar, status bar).
// The content engine is not themed - the page keeps its own colours, exactly
// like in the original browser.
//
// A theme is a small JSON document that a user can import:
//
//   {
//     "name": "IE Reborn Dark",
//     "chrome_background": "#1E2A38",
//     "tab_background": "#26374B",
//     "tab_active_background": "#2E4258",
//     "accent": "#4CA6E8",
//     "text": "#E6EDF5",
//     "font_family": "Segoe UI",
//     "font_size": 9
//   }
//
// The module is portable so that the import rules can be unit tested.

#pragma once

#include <cstdint>
#include <string>

namespace ierb::theme {

// The colours and metrics of the IE Reborn chrome.
struct Theme {
    // The name shown in the theme picker.
    std::wstring name = L"Internet Explorer 11";

    // The background of the tool bar, the favourites bar and the status bar.
    uint32_t chrome_background = 0xF0F5FB;
    // The background of an inactive tab.
    uint32_t tab_background = 0xD8E5F3;
    // The background of the active tab.
    uint32_t tab_active_background = 0xFFFFFF;
    // The accent colour (the active tab border and the highlight colour).
    uint32_t accent = 0x0078D7;
    // The colour of the chrome text.
    uint32_t text = 0x202C3C;

    // The font family of the chrome.
    std::wstring font_family = L"Segoe UI";
    // The font height in points.  9 points is the size the original browser
    // used for its chrome.
    int font_size = 9;

    // True when the chrome uses light text on a dark background.
    bool dark = false;
};

// The theme the browser starts with.
Theme Default();

// Parses a theme from its JSON representation.
bool Parse(const std::wstring& json, Theme* out, std::wstring* error);

// Serialises a theme to its JSON representation.
std::wstring Serialize(const Theme& theme);

// Imports a theme from a file.
bool Import(const std::wstring& path, Theme* out, std::wstring* error);

// Writes a theme to a file.
bool Export(const std::wstring& path, const Theme& theme, std::wstring* error);

// Parses a "#rrggbb" or "rrggbb" colour.  Returns false for an invalid
// value.
bool ParseColor(const std::wstring& text, uint32_t* out);

// Formats a colour as "#rrggbb".
std::wstring FormatColor(uint32_t color);

// Extracts the red, green and blue components of a colour.
void SplitColor(uint32_t color, int* r, int* g, int* b);

} // namespace ierb::theme
