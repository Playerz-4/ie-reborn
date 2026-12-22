#include "ierb_theme.h"

#include "ierb_text.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ierb::theme {
namespace {

// Reads a JSON field.  Handles quoted strings and bare values.
bool JsonField(const std::wstring& line, const wchar_t* key, std::wstring* out) {
    std::wstring needle = L"\"";
    needle += key;
    needle += L"\"";
    size_t pos = line.find(needle);
    if (pos == std::wstring::npos) return false;
    pos = line.find(L':', pos + needle.size());
    if (pos == std::wstring::npos) return false;
    ++pos;
    while (pos < line.size() && (line[pos] == L' ' || line[pos] == L'\t')) ++pos;
    if (pos >= line.size()) return false;

    if (line[pos] == L'"') {
        ++pos;
        std::wstring value;
        while (pos < line.size() && line[pos] != L'"') {
            if (line[pos] == L'\\' && pos + 1 < line.size()) {
                ++pos;
                switch (line[pos]) {
                    case L'n': value.push_back(L'\n'); break;
                    case L'r': value.push_back(L'\r'); break;
                    case L't': value.push_back(L'\t'); break;
                    default: value.push_back(line[pos]);
                }
            } else {
                value.push_back(line[pos]);
            }
            ++pos;
        }
        *out = value;
        return true;
    }

    size_t end = pos;
    while (end < line.size() && line[end] != L',' && line[end] != L'}') ++end;
    *out = text::Trim(line.substr(pos, end - pos));
    return true;
}

bool JsonInt(const std::wstring& line, const wchar_t* key, int* out) {
    std::wstring raw;
    if (!JsonField(line, key, &raw)) return false;
    raw = text::Trim(raw);
    if (raw.empty()) return false;
    wchar_t* end = nullptr;
    const long value = std::wcstol(raw.c_str(), &end, 10);
    if (end == raw.c_str()) return false;
    *out = static_cast<int>(value);
    return true;
}

std::wstring Escape(const std::wstring& value) {
    std::wstring out;
    for (wchar_t c : value) {
        if (c == L'"' || c == L'\\') {
            out.push_back(L'\\');
            out.push_back(c);
        } else if (c == L'\n') {
            out += L"\\n";
        } else if (c == L'\r') {
            out += L"\\r";
        } else if (c == L'\t') {
            out += L"\\t";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

} // namespace

Theme Default() {
    return Theme();
}

bool ParseColor(const std::wstring& text, uint32_t* out) {
    if (!out) return false;
    std::wstring value = text::Trim(text);
    if (!value.empty() && value.front() == L'#') value = value.substr(1);
    if (value.size() != 6) return false;
    unsigned int color = 0;
    for (wchar_t c : value) {
        int digit = -1;
        if (c >= L'0' && c <= L'9') digit = c - L'0';
        else if (c >= L'a' && c <= L'f') digit = c - L'a' + 10;
        else if (c >= L'A' && c <= L'F') digit = c - L'A' + 10;
        if (digit < 0) return false;
        color = (color << 4) | static_cast<unsigned int>(digit);
    }
    *out = color & 0xFFFFFFu;
    return true;
}

std::wstring FormatColor(uint32_t color) {
    wchar_t buffer[16];
    std::swprintf(buffer, std::size(buffer), L"#%06x", color & 0xFFFFFFu);
    return buffer;
}

void SplitColor(uint32_t color, int* r, int* g, int* b) {
    if (r) *r = static_cast<int>((color >> 16) & 0xFF);
    if (g) *g = static_cast<int>((color >> 8) & 0xFF);
    if (b) *b = static_cast<int>(color & 0xFF);
}

bool Parse(const std::wstring& json, Theme* out, std::wstring* error) {
    if (!out) {
        if (error) *error = L"No theme was supplied.";
        return false;
    }
    const std::wstring trimmed = text::Trim(json);
    if (trimmed.empty() || trimmed.front() != L'{') {
        if (error) *error = L"The theme file does not contain a JSON object.";
        return false;
    }

    Theme theme;

    std::wstring value;
    if (JsonField(trimmed, L"name", &value)) theme.name = value;

    struct ColorField { const wchar_t* key; uint32_t* target; };
    const ColorField colors[] = {
        { L"chrome_background", &theme.chrome_background },
        { L"tab_background", &theme.tab_background },
        { L"tab_active_background", &theme.tab_active_background },
        { L"accent", &theme.accent },
        { L"text", &theme.text },
    };
    for (const ColorField& field : colors) {
        if (!JsonField(trimmed, field.key, &value)) continue;
        uint32_t color = 0;
        if (!ParseColor(value, &color)) {
            if (error) {
                *error = L"The colour \"" + value + L"\" of the field \"" +
                         field.key + L"\" is not a #rrggbb value.";
            }
            return false;
        }
        *field.target = color;
    }

    if (JsonField(trimmed, L"font_family", &value) && !value.empty()) {
        theme.font_family = value;
    }
    int size = theme.font_size;
    if (JsonInt(trimmed, L"font_size", &size) && size >= 6 && size <= 24) {
        theme.font_size = size;
    }

    // The chrome is dark when the background is darker than the text.
    int br = 0, bg = 0, bb = 0, tr = 0, tg = 0, tb = 0;
    SplitColor(theme.chrome_background, &br, &bg, &bb);
    SplitColor(theme.text, &tr, &tg, &tb);
    theme.dark = (br * 299 + bg * 587 + bb * 114) < (tr * 299 + tg * 587 + tb * 114);

    *out = theme;
    return true;
}

std::wstring Serialize(const Theme& theme) {
    std::wstring out;
    out += L"{\n";
    out += L"  \"name\": \"" + Escape(theme.name) + L"\",\n";
    out += L"  \"chrome_background\": \"" + FormatColor(theme.chrome_background) + L"\",\n";
    out += L"  \"tab_background\": \"" + FormatColor(theme.tab_background) + L"\",\n";
    out += L"  \"tab_active_background\": \"" + FormatColor(theme.tab_active_background) + L"\",\n";
    out += L"  \"accent\": \"" + FormatColor(theme.accent) + L"\",\n";
    out += L"  \"text\": \"" + FormatColor(theme.text) + L"\",\n";
    out += L"  \"font_family\": \"" + Escape(theme.font_family) + L"\",\n";
    out += L"  \"font_size\": " + std::to_wstring(theme.font_size) + L"\n";
    out += L"}\n";
    return out;
}

bool Import(const std::wstring& path, Theme* out, std::wstring* error) {
    std::ifstream in(fs::path(path), std::ios::binary);
    if (!in) {
        if (error) *error = L"The theme file could not be opened.";
        return false;
    }
    std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return Parse(text::Utf8ToWide(bytes), out, error);
}

bool Export(const std::wstring& path, const Theme& theme, std::wstring* error) {
    std::error_code ec;
    const fs::path target(path);
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = L"The theme file could not be written.";
        return false;
    }
    const std::string bytes = text::WideToUtf8(Serialize(theme));
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        if (error) *error = L"The theme file could not be written.";
        return false;
    }
    return true;
}

} // namespace ierb::theme
