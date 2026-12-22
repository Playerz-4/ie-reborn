#include "ierb_session.h"

#include "ierb_text.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ierb::session {
namespace {

std::wstring JsonEscape(const std::wstring& value) {
    std::wstring out;
    out.reserve(value.size() + 8);
    for (wchar_t c : value) {
        switch (c) {
            case L'"': out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20) {
                    wchar_t buf[8];
                    std::swprintf(buf, std::size(buf), L"\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(c);
                }
        }
    }
    return out;
}

// Reads the value of a JSON field.  Handles both string and bare values.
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

int64_t JsonInt(const std::wstring& line, const wchar_t* key, int64_t fallback) {
    std::wstring raw;
    if (!JsonField(line, key, &raw)) return fallback;
    raw = text::Trim(raw);
    if (raw.empty()) return fallback;
    wchar_t* end = nullptr;
    const long long value = std::wcstoll(raw.c_str(), &end, 10);
    if (end == raw.c_str()) return fallback;
    return static_cast<int64_t>(value);
}

bool JsonBool(const std::wstring& line, const wchar_t* key, bool fallback) {
    std::wstring raw;
    if (!JsonField(line, key, &raw)) return fallback;
    raw = text::AsciiLower(text::Trim(raw));
    if (raw == L"true") return true;
    if (raw == L"false") return false;
    return fallback;
}

} // namespace

const wchar_t* StateName(LoadState state) {
    switch (state) {
        case LoadState::Idle: return L"idle";
        case LoadState::Loading: return L"loading";
        case LoadState::Complete: return L"complete";
        case LoadState::Error: return L"error";
        default: return L"idle";
    }
}

bool ParseState(const std::wstring& name, LoadState* out) {
    if (!out) return false;
    const std::wstring key = text::AsciiLower(text::Trim(name));
    if (key == L"idle") { *out = LoadState::Idle; return true; }
    if (key == L"loading") { *out = LoadState::Loading; return true; }
    if (key == L"complete") { *out = LoadState::Complete; return true; }
    if (key == L"error") { *out = LoadState::Error; return true; }
    return false;
}

std::wstring Serialize(const State& state) {
    std::wstring out;
    out += L"{\"url\":\"" + JsonEscape(state.url) + L"\"";
    out += L",\"title\":\"" + JsonEscape(state.title) + L"\"";
    out += L",\"state\":\"" + std::wstring(StateName(state.load_state)) + L"\"";
    out += L",\"error\":\"" + JsonEscape(state.error) + L"\"";
    out += L",\"secure\":" + std::wstring(state.secure ? L"true" : L"false");
    out += L",\"can_go_back\":" + std::wstring(state.can_go_back ? L"true" : L"false");
    out += L",\"can_go_forward\":" + std::wstring(state.can_go_forward ? L"true" : L"false");
    out += L",\"tab_count\":" + std::to_wstring(state.tab_count);
    out += L",\"active_tab\":" + std::to_wstring(state.active_tab);
    out += L",\"frame_handle\":" + std::to_wstring(state.frame_handle);
    out += L",\"load_time_ms\":" + std::to_wstring(state.load_time_ms);
    out += L",\"engine\":\"" + JsonEscape(state.engine) + L"\"";
    out += L",\"engine_version\":\"" + JsonEscape(state.engine_version) + L"\"";
    out += L",\"probe_ok\":" + std::wstring(state.probe.ok ? L"true" : L"false");
    out += L",\"probe_user_agent\":\"" + JsonEscape(state.probe.user_agent) + L"\"";
    out += L",\"probe_ready_state\":\"" + JsonEscape(state.probe.ready_state) + L"\"";
    out += L",\"probe_protocol\":\"" + JsonEscape(state.probe.protocol) + L"\"";
    out += L",\"probe_blink\":" + std::wstring(state.probe.blink ? L"true" : L"false");
    out += L",\"probe_not_trident\":" + std::wstring(state.probe.not_trident ? L"true" : L"false");
    out += L",\"probe_modern_css\":" + std::wstring(state.probe.modern_css ? L"true" : L"false");
    out += L",\"probe_modern_js\":" + std::wstring(state.probe.modern_js ? L"true" : L"false");
    out += L",\"probe_webassembly\":" + std::wstring(state.probe.webassembly ? L"true" : L"false");
    out += L",\"probe_node_count\":" + std::to_wstring(state.probe.node_count);
    out += L",\"closed\":" + std::wstring(state.closed ? L"true" : L"false");
    out += L"}";
    return out;
}

bool Deserialize(const std::wstring& line, State* out) {
    if (!out) return false;
    const std::wstring trimmed = text::Trim(line);
    if (trimmed.empty() || trimmed.front() != L'{') return false;

    State state;
    if (!JsonField(trimmed, L"url", &state.url)) return false;
    JsonField(trimmed, L"title", &state.title);
    std::wstring load;
    if (JsonField(trimmed, L"state", &load)) {
        if (!ParseState(load, &state.load_state)) state.load_state = LoadState::Idle;
    }
    JsonField(trimmed, L"error", &state.error);
    state.secure = JsonBool(trimmed, L"secure", false);
    state.can_go_back = JsonBool(trimmed, L"can_go_back", false);
    state.can_go_forward = JsonBool(trimmed, L"can_go_forward", false);
    state.tab_count = static_cast<int>(JsonInt(trimmed, L"tab_count", 0));
    state.active_tab = static_cast<int>(JsonInt(trimmed, L"active_tab", 0));
    state.frame_handle = static_cast<uint64_t>(JsonInt(trimmed, L"frame_handle", 0));
    state.load_time_ms = JsonInt(trimmed, L"load_time_ms", 0);
    JsonField(trimmed, L"engine", &state.engine);
    JsonField(trimmed, L"engine_version", &state.engine_version);

    state.probe.ok = JsonBool(trimmed, L"probe_ok", false);
    JsonField(trimmed, L"probe_user_agent", &state.probe.user_agent);
    JsonField(trimmed, L"probe_ready_state", &state.probe.ready_state);
    JsonField(trimmed, L"probe_protocol", &state.probe.protocol);
    state.probe.blink = JsonBool(trimmed, L"probe_blink", false);
    state.probe.not_trident = JsonBool(trimmed, L"probe_not_trident", false);
    state.probe.modern_css = JsonBool(trimmed, L"probe_modern_css", false);
    state.probe.modern_js = JsonBool(trimmed, L"probe_modern_js", false);
    state.probe.webassembly = JsonBool(trimmed, L"probe_webassembly", false);
    state.probe.node_count = static_cast<int>(JsonInt(trimmed, L"probe_node_count", 0));
    state.closed = JsonBool(trimmed, L"closed", false);

    *out = state;
    return true;
}

bool Write(const std::wstring& path, const State& state, std::wstring* error) {
    if (path.empty()) {
        if (error) *error = L"No session file path was configured.";
        return false;
    }
    std::error_code ec;
    const fs::path target(path);
    if (target.has_parent_path()) {
        fs::create_directories(target.parent_path(), ec);
    }

    // Write to a temporary file and rename it, so that a reader never sees a
    // half written state.
    const fs::path temporary = target.parent_path() / (target.filename().wstring() + L".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = L"Could not open the session file for writing.";
            return false;
        }
        const std::string bytes = text::WideToUtf8(Serialize(state));
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.put('\n');
        if (!out) {
            if (error) *error = L"Could not write the session file.";
            return false;
        }
    }

    ec.clear();
    fs::rename(temporary, target, ec);
    if (ec) {
        // A rename over an existing file fails on Windows, so fall back to a
        // copy after removing the target.
        std::error_code removeError;
        fs::remove(target, removeError);
        ec.clear();
        fs::rename(temporary, target, ec);
        if (ec) {
            if (error) *error = L"Could not replace the session file.";
            return false;
        }
    }
    return true;
}

bool Read(const std::wstring& path, State* out, std::wstring* error) {
    if (path.empty()) {
        if (error) *error = L"No session file path was configured.";
        return false;
    }
    std::ifstream in(fs::path(path), std::ios::binary);
    if (!in) {
        if (error) *error = L"Could not open the session file.";
        return false;
    }
    std::string bytes;
    std::getline(in, bytes);
    if (!Deserialize(text::Utf8ToWide(bytes), out)) {
        if (error) *error = L"The session file does not contain a valid state.";
        return false;
    }
    return true;
}

std::wstring DefaultPath() {
    return L"session.json";
}

} // namespace ierb::session
