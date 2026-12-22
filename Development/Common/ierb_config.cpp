#include "ierb_config.h"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <shlobj.h>

namespace ierb::config {
namespace {

std::wstring Trim(const std::wstring& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) ++b;
    while (e > b && std::isspace((unsigned char)s[e - 1])) --e;
    return s.substr(b, e - b);
}

std::wstring DecodeValue(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            ++i;
            if (s[i] == L'n') out += L'\n';
            else if (s[i] == L'r') out += L'\r';
            else if (s[i] == L't') out += L'\t';
            else out += s[i];
        } else out += s[i];
    }
    return out;
}

std::wstring EncodeValue(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t ch : s) {
        if (ch == L'\\') out += L"\\\\";
        else if (ch == L'\n') out += L"\\n";
        else if (ch == L'\r') out += L"\\r";
        else if (ch == L'\t') out += L"\\t";
        else out += ch;
    }
    return out;
}

} // namespace

std::wstring Root() {
    return GetAppDataRoot();
}

std::wstring ExtensionsFile() { return Root() + L"\\extensions.txt"; }
std::wstring ThemesFile()     { return Root() + L"\\theme.txt"; }
std::wstring ProfileFile()    { return Root() + L"\\profile.txt"; }
std::wstring DownloadsFile()  { return Root() + L"\\downloads.jsonl"; }
std::wstring DownloadsDir()   { return Root() + L"\\Downloads"; }
std::wstring HstsFile()       { return Root() + L"\\hsts.txt"; }
std::wstring ProfilesRoot()   { return Root() + L"\\Profiles"; }

void EnsureDirectories() {
    std::wstring root = Root();
    CreateDirectoryW(root.c_str(), NULL);
    CreateDirectoryW((root + L"\\Extensions").c_str(), NULL);
    CreateDirectoryW(DownloadsDir().c_str(), NULL);
    CreateDirectoryW((root + L"\\Profiles").c_str(), NULL);
}

std::vector<std::wstring> ReadLines(const std::wstring& file) {
    std::vector<std::wstring> result;
    std::ifstream in(file, std::ios::binary);
    if (!in) return result;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::wstring wide = ToWString(line);
        if (!Trim(wide).empty()) result.push_back(wide);
    }
    return result;
}

bool WriteLines(const std::wstring& file, const std::vector<std::wstring>& lines) {
    EnsureDirectories();
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    for (const auto& line : lines) out << ToUtf8(line) << "\n";
    return out.good();
}

bool AppendLine(const std::wstring& file, const std::wstring& line) {
    EnsureDirectories();
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) return false;
    out << ToUtf8(line) << "\n";
    return out.good();
}

std::wstring ReadValue(const std::wstring& key, const std::wstring& fallback) {
    for (const auto& line : ReadLines(ProfileFile())) {
        size_t pos = line.find(L'=');
        if (pos == std::wstring::npos) continue;
        if (Trim(line.substr(0, pos)) == key) return DecodeValue(Trim(line.substr(pos + 1)));
    }
    return fallback;
}

bool WriteValue(const std::wstring& key, const std::wstring& value) {
    auto lines = ReadLines(ProfileFile());
    bool found = false;
    std::wstring encoded = EncodeValue(value);
    for (auto& line : lines) {
        size_t pos = line.find(L'=');
        if (pos != std::wstring::npos && Trim(line.substr(0, pos)) == key) {
            line = key + L"=" + encoded;
            found = true;
            break;
        }
    }
    if (!found) lines.push_back(key + L"=" + encoded);
    return WriteLines(ProfileFile(), lines);
}

std::vector<std::wstring> ExtensionPaths() {
    auto lines = ReadLines(ExtensionsFile());
    std::vector<std::wstring> paths;
    for (auto line : lines) {
        line = Trim(line);
        if (line.empty() || line[0] == L'#') continue;
        paths.push_back(line);
    }
    return paths;
}

bool SetExtensionPaths(const std::vector<std::wstring>& paths) {
    std::vector<std::wstring> lines;
    lines.push_back(L"# One unpacked extension directory per line.");
    for (const auto& path : paths) lines.push_back(path);
    return WriteLines(ExtensionsFile(), lines);
}

bool AddExtensionPath(const std::wstring& path) {
    auto paths = ExtensionPaths();
    if (std::find(paths.begin(), paths.end(), path) != paths.end()) return true;
    paths.push_back(path);
    return SetExtensionPaths(paths);
}

bool RemoveExtensionPath(const std::wstring& path) {
    auto paths = ExtensionPaths();
    paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
    return SetExtensionPaths(paths);
}

urlpolicy::HstsStore LoadHsts() {
    return urlpolicy::HstsStore::Deserialize(ReadLines(HstsFile()));
}

bool SaveHsts(const urlpolicy::HstsStore& store) {
    return WriteLines(HstsFile(), store.Serialize());
}

std::wstring EscapeJson(const std::wstring& value) {
    std::wstring out;
    out.reserve(value.size() + 8);
    for (wchar_t ch : value) {
        switch (ch) {
            case L'\\': out += L"\\\\"; break;
            case L'"':  out += L"\\\""; break;
            case L'\b': out += L"\\b"; break;
            case L'\f': out += L"\\f"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (ch < 0x20) {
                    wchar_t buf[8];
                    swprintf_s(buf, L"\\u%04x", (unsigned int)ch);
                    out += buf;
                } else out += ch;
        }
    }
    return out;
}

bool AppendDownloadRecord(const std::wstring& json) {
    return AppendLine(DownloadsFile(), json);
}

std::vector<std::wstring> DownloadRecords(size_t limit) {
    auto lines = ReadLines(DownloadsFile());
    if (lines.size() <= limit) return lines;
    return std::vector<std::wstring>(lines.end() - (long)limit, lines.end());
}

void ClearDownloadRecords() {
    WriteLines(DownloadsFile(), {});
}

} // namespace ierb::config
