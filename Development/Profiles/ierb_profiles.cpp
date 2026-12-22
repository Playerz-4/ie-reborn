#include "ierb_profiles.h"

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace ierb::profiles {

const wchar_t* const ProfileStore::kDefaultProfileId = L"Default";

namespace {

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Minimal UTF-8 <-> UTF-16 conversion.  The marker files are plain UTF-8 so
// that they stay readable in a text editor and are not endianness dependent.
std::wstring Utf8ToWide(const std::string& bytes) {
    std::wstring out;
    size_t i = 0;
    while (i < bytes.size()) {
        unsigned char c = static_cast<unsigned char>(bytes[i]);
        unsigned int code = 0;
        size_t extra = 0;
        if (c < 0x80) {
            code = c;
        } else if ((c & 0xE0) == 0xC0) {
            code = c & 0x1Fu;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            code = c & 0x0Fu;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            code = c & 0x07u;
            extra = 3;
        } else {
            ++i;
            continue;
        }
        if (i + extra >= bytes.size()) break;
        bool valid = true;
        for (size_t k = 1; k <= extra; ++k) {
            unsigned char cc = static_cast<unsigned char>(bytes[i + k]);
            if ((cc & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            code = (code << 6) | (cc & 0x3Fu);
        }
        if (!valid) {
            ++i;
            continue;
        }
        i += extra + 1;
        if (code <= 0xFFFF) {
            out.push_back(static_cast<wchar_t>(code));
        } else {
            code -= 0x10000;
            out.push_back(static_cast<wchar_t>(0xD800 + (code >> 10)));
            out.push_back(static_cast<wchar_t>(0xDC00 + (code & 0x3FF)));
        }
    }
    return out;
}

std::string WideToUtf8(const std::wstring& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned int code = static_cast<unsigned int>(text[i]);
        if (code >= 0xD800 && code <= 0xDBFF && i + 1 < text.size()) {
            unsigned int low = static_cast<unsigned int>(text[i + 1]);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }
        if (code < 0x80) {
            out.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (code >> 6)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else if (code < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (code >> 12)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (code >> 18)));
            out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
    }
    return out;
}

std::wstring ReadTextFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return L"";
    std::string bytes((std::istreambuf_iterator<char>(in)),
                      std::istreambuf_iterator<char>());
    return Utf8ToWide(bytes);
}

bool WriteTextFile(const fs::path& path, const std::wstring& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    const std::string bytes = WideToUtf8(text);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

} // namespace

ProfileStore::ProfileStore(std::wstring root) : root_(std::move(root)) {}

std::wstring ProfileStore::ProfileDirectory(const std::wstring& id) const {
    return (fs::path(root_) / id).wstring();
}

std::wstring ProfileStore::CacheDirectory(const std::wstring& id) const {
    return (fs::path(root_) / id / L"Cache").wstring();
}

std::wstring ProfileStore::DownloadsDirectory(const std::wstring& id) const {
    return (fs::path(root_) / id / L"Downloads").wstring();
}

std::wstring ProfileStore::ExtensionsDirectory(const std::wstring& id) const {
    return (fs::path(root_) / id / L"Extensions").wstring();
}

std::wstring ProfileStore::SettingsFile(const std::wstring& id) const {
    return (fs::path(root_) / id / L"settings.txt").wstring();
}

bool ProfileStore::Exists(const std::wstring& id) const {
    if (!IsValidId(id)) return false;
    std::error_code ec;
    return fs::is_directory(fs::path(ProfileDirectory(id)), ec);
}

bool ProfileStore::Create(const std::wstring& id, const std::wstring& display_name,
                          std::wstring* error) {
    auto fail = [&](const std::wstring& message) {
        if (error) *error = message;
        return false;
    };
    if (!IsValidId(id)) return fail(L"Invalid profile identifier.");
    if (Exists(id)) return fail(L"Profile already exists.");

    std::error_code ec;
    const fs::path base(ProfileDirectory(id));
    if (!fs::create_directories(base, ec) || ec) {
        return fail(L"Could not create the profile directory.");
    }
    fs::create_directories(CacheDirectory(id), ec);
    fs::create_directories(DownloadsDirectory(id), ec);
    fs::create_directories(ExtensionsDirectory(id), ec);

    if (!display_name.empty()) {
        WriteTextFile(fs::path(SettingsFile(id)) / L"profile.name", display_name);
    }
    return true;
}

bool ProfileStore::Remove(const std::wstring& id, std::wstring* error) {
    auto fail = [&](const std::wstring& message) {
        if (error) *error = message;
        return false;
    };
    if (!IsValidId(id)) return fail(L"Invalid profile identifier.");
    if (id == kDefaultProfileId) return fail(L"The default profile can not be removed.");
    if (!Exists(id)) return fail(L"Profile does not exist.");

    std::error_code ec;
    fs::remove_all(fs::path(ProfileDirectory(id)), ec);
    if (ec) return fail(L"Could not remove the profile directory.");

    if (ActiveProfileId() == id) {
        SetActive(kDefaultProfileId, error);
    }
    return true;
}

std::vector<Profile> ProfileStore::List() const {
    std::vector<Profile> profiles;
    Profile def;
    def.id = kDefaultProfileId;
    def.display_name = DisplayNameFromId(kDefaultProfileId);
    def.directory = ProfileDirectory(kDefaultProfileId);
    profiles.push_back(def);

    std::error_code ec;
    if (!fs::is_directory(fs::path(root_), ec)) return profiles;
    for (const auto& entry : fs::directory_iterator(fs::path(root_), ec)) {
        if (!entry.is_directory()) continue;
        std::wstring id = entry.path().filename().wstring();
        if (!IsValidId(id)) continue;
        if (id == kDefaultProfileId) continue;
        Profile profile;
        profile.id = id;
        profile.display_name = DisplayNameFromId(id);
        profile.directory = entry.path().wstring();
        std::wstring stored = Trim(ReadTextFile(entry.path() / L"settings.txt" / L"profile.name"));
        if (!stored.empty()) profile.display_name = stored;
        profiles.push_back(profile);
    }
    std::sort(profiles.begin(), profiles.end(),
              [](const Profile& a, const Profile& b) { return a.id < b.id; });
    return profiles;
}

std::wstring ProfileStore::ActiveProfileId() const {
    std::wstring stored = Trim(ReadTextFile(fs::path(root_) / L"active.txt"));
    if (!stored.empty() && IsValidId(stored)) return stored;
    return kDefaultProfileId;
}

bool ProfileStore::SetActive(const std::wstring& id, std::wstring* error) {
    auto fail = [&](const std::wstring& message) {
        if (error) *error = message;
        return false;
    };
    if (!IsValidId(id)) return fail(L"Invalid profile identifier.");
    if (id != kDefaultProfileId && !Exists(id)) return fail(L"Profile does not exist.");
    if (!WriteTextFile(fs::path(root_) / L"active.txt", id)) {
        return fail(L"Could not write the active profile marker.");
    }
    return true;
}

bool ProfileStore::IsValidId(const std::wstring& id) {
    if (id.empty() || id.size() > 64) return false;
    if (id == L"." || id == L"..") return false;
    for (wchar_t c : id) {
        const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                        (c >= L'0' && c <= L'9') || c == L'-' || c == L'_' || c == L'.';
        if (!ok) return false;
    }
    return true;
}

std::wstring ProfileStore::SanitizeId(const std::wstring& raw) {
    std::wstring out;
    for (wchar_t c : raw) {
        const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                        (c >= L'0' && c <= L'9') || c == L'-' || c == L'_' || c == L'.';
        if (ok) {
            out.push_back(c);
        } else if (!out.empty() && out.back() != L'-') {
            out.push_back(L'-');
        }
    }
    while (!out.empty() && (out.front() == L'-' || out.front() == L'.')) {
        out.erase(out.begin());
    }
    while (!out.empty() && (out.back() == L'-' || out.back() == L'.')) {
        out.pop_back();
    }
    if (out.size() > 64) out = out.substr(0, 64);
    if (out.empty()) out = L"Profile";
    if (!IsValidId(out)) out = L"Profile";
    return out;
}

std::wstring ProfileStore::DisplayNameFromId(const std::wstring& id) {
    if (id == kDefaultProfileId) return L"Default";
    std::wstring out;
    bool upper_next = true;
    for (wchar_t c : id) {
        if (c == L'-' || c == L'_' || c == L'.') {
            out.push_back(L' ');
            upper_next = true;
            continue;
        }
        out.push_back(upper_next ? static_cast<wchar_t>(std::towupper(c)) : c);
        upper_next = false;
    }
    return out.empty() ? id : out;
}

} // namespace ierb::profiles
