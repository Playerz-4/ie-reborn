#include "ierb_extensions.h"

#include "ierb_text.h"
#include "ierb_zip.h"

#include <cctype>
#include <filesystem>
#include <fstream>

namespace ierb::extensions {

const char kCrxMagic[4] = { 'C', 'r', '2', '4' };

namespace {

uint32_t ReadUInt32LE(const unsigned char* bytes) {
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) |
           (static_cast<uint32_t>(bytes[3]) << 24);
}

// The largest CRX package the inspector accepts.  Anything bigger is refused
// before it is read into memory.
constexpr uint64_t kMaxCrxSize = 100ull * 1024ull * 1024ull;

// ---------------------------------------------------------------------------
// A small JSON scanner
// ---------------------------------------------------------------------------

// The scanner reads the top level fields of the manifest of an extension.
// The manifest is a plain JSON object, so a full parser would be more than
// the job needs; the scanner only has to find the name and the version.
class JsonScanner {
public:
    explicit JsonScanner(const std::string& text) : text_(text) {}

    // Reads a field of the object.  The function returns false when the
    // document is not a JSON object or when it does not hold the field.
    bool Field(const std::string& key, std::wstring* out) {
        size_t pos = 0;
        if (!SkipWhitespace(pos)) return false;
        if (pos >= text_.size() || text_[pos] != '{') return false;
        ++pos;
        for (;;) {
            if (!SkipWhitespace(pos)) return false;
            if (pos < text_.size() && text_[pos] == '}') return false;
            std::string name;
            if (!ReadString(pos, &name)) return false;
            if (!SkipWhitespace(pos)) return false;
            if (pos >= text_.size() || text_[pos] != ':') return false;
            ++pos;
            if (!SkipWhitespace(pos)) return false;
            const size_t start = pos;
            if (!SkipValue(pos)) return false;
            const size_t end = pos;
            if (name == key) {
                if (start < end && text_[start] == '"') {
                    std::string raw;
                    size_t quote = start;
                    if (!ReadString(quote, &raw)) return false;
                    *out = text::Trim(text::Utf8ToWide(raw));
                } else {
                    // A number or a keyword; the surrounding spaces are not
                    // part of the value.
                    *out = text::Trim(text::Utf8ToWide(text_.substr(start, end - start)));
                }
                return true;
            }
            if (!SkipWhitespace(pos)) return false;
            if (pos < text_.size() && text_[pos] == ',') {
                ++pos;
                continue;
            }
            return false;
        }
    }

private:
    bool SkipWhitespace(size_t& pos) {
        while (pos < text_.size() &&
               (text_[pos] == ' ' || text_[pos] == '\t' || text_[pos] == '\r' ||
                text_[pos] == '\n')) {
            ++pos;
        }
        return true;
    }

    // Reads a quoted string.  The function expects the opening quote at the
    // position and leaves the position behind the closing quote.
    bool ReadString(size_t& pos, std::string* out) {
        if (pos >= text_.size() || text_[pos] != '"') return false;
        ++pos;
        std::string value;
        while (pos < text_.size() && text_[pos] != '"') {
            char c = text_[pos];
            if (c == '\\') {
                ++pos;
                if (pos >= text_.size()) return false;
                const char escaped = text_[pos];
                switch (escaped) {
                    case 'n': value.push_back('\n'); break;
                    case 'r': value.push_back('\r'); break;
                    case 't': value.push_back('\t'); break;
                    case 'b': value.push_back('\b'); break;
                    case 'f': value.push_back('\f'); break;
                    case '"': value.push_back('"'); break;
                    case '\\': value.push_back('\\'); break;
                    case '/': value.push_back('/'); break;
                    case 'u': {
                        // The code point is kept as it is; the name and the
                        // version of an extension never use one.
                        if (pos + 4 >= text_.size()) return false;
                        value += text_.substr(pos + 1, 4);
                        pos += 4;
                        break;
                    }
                    default: value.push_back(escaped); break;
                }
                ++pos;
                continue;
            }
            value.push_back(c);
            ++pos;
        }
        if (pos >= text_.size()) return false;
        ++pos;  // the closing quote
        *out = value;
        return true;
    }

    // Skips over a value, whatever it is.
    bool SkipValue(size_t& pos) {
        if (pos >= text_.size()) return false;
        if (text_[pos] == '"') {
            std::string ignored;
            return ReadString(pos, &ignored);
        }
        if (text_[pos] == '{' || text_[pos] == '[') {
            const char open = text_[pos];
            const char close = open == '{' ? '}' : ']';
            int depth = 0;
            while (pos < text_.size()) {
                const char c = text_[pos];
                if (c == '"') {
                    std::string ignored;
                    if (!ReadString(pos, &ignored)) return false;
                    continue;
                }
                if (c == open) ++depth;
                else if (c == close) {
                    --depth;
                    ++pos;
                    if (depth == 0) return true;
                    continue;
                }
                ++pos;
            }
            return false;
        }
        while (pos < text_.size() && text_[pos] != ',' && text_[pos] != '}' &&
               text_[pos] != ']') {
            ++pos;
        }
        return true;
    }

    const std::string& text_;
};

// Turns the name or the version of an extension into a part of a directory
// name.  Everything that is not a letter, a digit, a dot, an underscore or
// a dash is replaced.
std::wstring SafeName(const std::wstring& value) {
    std::wstring out;
    for (wchar_t c : value) {
        const bool allowed = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                             (c >= L'0' && c <= L'9') || c == L'.' || c == L'_' ||
                             c == L'-';
        out.push_back(allowed ? c : L'_');
    }
    // A name that starts with a dot would be a hidden directory.
    while (!out.empty() && (out.front() == L'.' || out.front() == L'_')) {
        out.erase(out.begin());
    }
    while (!out.empty() && (out.back() == L'.' || out.back() == L'_')) {
        out.pop_back();
    }
    if (out.empty()) out = L"extension";
    return out;
}

// Reads the whole file into memory.  The function refuses a file that is
// bigger than the given limit.
bool ReadFile(const std::wstring& path, uint64_t limit, std::string* out) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size < 0 || static_cast<uint64_t>(size) > limit) return false;
    in.seekg(0, std::ios::beg);
    out->assign(static_cast<size_t>(size), '\0');
    if (size > 0) in.read(&(*out)[0], size);
    return static_cast<bool>(in);
}

} // namespace

CrxInfo InspectCrx(const std::wstring& path) {
    CrxInfo info;

    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) {
        info.error = L"The CRX package could not be opened.";
        return info;
    }

    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size < 0) {
        info.error = L"The CRX package could not be measured.";
        return info;
    }
    info.file_size = static_cast<uint64_t>(size);
    if (info.file_size < 16) {
        info.error = L"The CRX package is truncated.";
        return info;
    }
    if (info.file_size > kMaxCrxSize) {
        info.error = L"The CRX package is too large.";
        return info;
    }

    in.seekg(0, std::ios::beg);
    unsigned char header[16] = {0};
    in.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!in) {
        info.error = L"The CRX header could not be read.";
        return info;
    }

    if (header[0] != static_cast<unsigned char>(kCrxMagic[0]) ||
        header[1] != static_cast<unsigned char>(kCrxMagic[1]) ||
        header[2] != static_cast<unsigned char>(kCrxMagic[2]) ||
        header[3] != static_cast<unsigned char>(kCrxMagic[3])) {
        info.error = L"Not a CRX package (missing Cr24 magic).";
        return info;
    }

    const uint32_t version = ReadUInt32LE(header + 4);
    if (version == 2) {
        const uint32_t keyLength = ReadUInt32LE(header + 8);
        const uint32_t signatureLength = ReadUInt32LE(header + 12);
        info.payload_offset = 16ull + keyLength + signatureLength;
    } else if (version == 3) {
        const uint32_t headerLength = ReadUInt32LE(header + 8);
        if (headerLength == 0 || headerLength > 1024ull * 1024ull) {
            info.error = L"Invalid CRX3 header length.";
            return info;
        }
        info.payload_offset = 12ull + headerLength;
    } else {
        info.error = L"Unsupported CRX version.";
        return info;
    }

    if (info.payload_offset + 4 > info.file_size) {
        info.error = L"The CRX package has no ZIP payload.";
        return info;
    }

    // The payload must start with the ZIP magic.
    char zip[2] = {0};
    in.seekg(static_cast<std::streamoff>(info.payload_offset), std::ios::beg);
    in.read(zip, 2);
    if (!in || zip[0] != 'P' || zip[1] != 'K') {
        info.error = L"The CRX payload is not a ZIP archive.";
        return info;
    }

    info.version = static_cast<int>(version);
    info.valid = true;
    return info;
}

UnpackResult UnpackCrx(const std::wstring& path, const std::wstring& destination_root) {
    UnpackResult result;

    // The package has to be a CRX file before anything is written.
    const CrxInfo info = InspectCrx(path);
    if (!info.valid) {
        result.error = info.error;
        return result;
    }

    std::string bytes;
    if (!ReadFile(path, kMaxCrxSize, &bytes)) {
        result.error = L"The CRX package could not be read.";
        return result;
    }

    const size_t offset = static_cast<size_t>(info.payload_offset);
    if (offset > bytes.size()) {
        result.error = L"The CRX package is damaged.";
        return result;
    }

    zip::Archive archive;
    std::wstring error;
    const uint8_t* payload = reinterpret_cast<const uint8_t*>(bytes.data()) + offset;
    if (!zip::ReadArchive(payload, bytes.size() - offset, &archive, &error)) {
        result.error = error;
        return result;
    }

    // The manifest names the extension.
    std::string manifest;
    bool found_manifest = false;
    for (const zip::Entry& entry : archive.entries) {
        if (entry.is_directory) continue;
        if (entry.name != "manifest.json") continue;
        std::vector<uint8_t> content;
        if (!zip::Extract(payload, bytes.size() - offset, entry, &content, &error)) {
            result.error = error;
            return result;
        }
        manifest.assign(reinterpret_cast<const char*>(content.data()), content.size());
        found_manifest = true;
        break;
    }
    if (!found_manifest) {
        result.error = L"The CRX package has no manifest.json.";
        return result;
    }

    JsonScanner scanner(manifest);
    std::wstring name;
    std::wstring version;
    std::wstring manifest_version;
    if (!scanner.Field("name", &name) || name.empty()) {
        result.error = L"The manifest of the extension has no name.";
        return result;
    }
    if (!scanner.Field("version", &version) || version.empty()) {
        result.error = L"The manifest of the extension has no version.";
        return result;
    }
    if (!scanner.Field("manifest_version", &manifest_version)) {
        result.error = L"The manifest of the extension has no manifest version.";
        return result;
    }
    if (manifest_version != L"2" && manifest_version != L"3") {
        result.error = L"Only extensions with the manifest version 2 or 3 are supported.";
        return result;
    }

    // The extension is unpacked into a directory that is named after it, so
    // that an update replaces the previous version.
    std::wstring directory = destination_root;
    if (!directory.empty() && directory.back() != L'\\' && directory.back() != L'/') {
        directory += L'\\';
    }
    directory += SafeName(name) + L"-" + SafeName(version);

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(directory), ec);
    ec.clear();
    std::filesystem::create_directories(std::filesystem::path(directory), ec);
    if (ec) {
        result.error = L"The directory of the extension could not be created.";
        return result;
    }

    // Every entry of the package is written below the directory.  An entry
    // that tries to escape the directory is refused.
    for (const zip::Entry& entry : archive.entries) {
        if (entry.is_directory) continue;
        std::string relative;
        if (!zip::SafeRelativePath(entry.name, &relative)) {
            std::filesystem::remove_all(std::filesystem::path(directory), ec);
            result.error = L"The package contains an unsafe path.";
            return result;
        }

        std::vector<uint8_t> content;
        if (!zip::Extract(payload, bytes.size() - offset, entry, &content, &error)) {
            std::filesystem::remove_all(std::filesystem::path(directory), ec);
            result.error = error;
            return result;
        }

        const std::filesystem::path target =
            std::filesystem::path(directory) / std::filesystem::path(relative);
        ec.clear();
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            std::filesystem::remove_all(std::filesystem::path(directory), ec);
            result.error = L"The extension could not be written.";
            return result;
        }
        std::ofstream out(target, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::filesystem::remove_all(std::filesystem::path(directory), ec);
            result.error = L"The extension could not be written.";
            return result;
        }
        if (!content.empty()) {
            out.write(reinterpret_cast<const char*>(content.data()),
                      static_cast<std::streamsize>(content.size()));
        }
        out.close();
        if (!out) {
            std::filesystem::remove_all(std::filesystem::path(directory), ec);
            result.error = L"The extension could not be written.";
            return result;
        }
    }

    result.ok = true;
    result.directory = directory;
    result.name = name;
    result.version = version;
    return result;
}

void Registry::Add(Entry entry) {
    for (Entry& existing : entries_) {
        if (text::AsciiLower(existing.path) == text::AsciiLower(entry.path)) {
            existing = entry;
            return;
        }
    }
    entries_.push_back(entry);
}

bool Registry::Remove(const std::wstring& path) {
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (text::AsciiLower(entries_[i].path) != text::AsciiLower(path)) continue;
        entries_.erase(entries_.begin() + static_cast<ptrdiff_t>(i));
        return true;
    }
    return false;
}

void Registry::Clear() {
    entries_.clear();
}

bool Registry::SetEnabled(const std::wstring& path, bool enabled) {
    for (Entry& entry : entries_) {
        if (text::AsciiLower(entry.path) != text::AsciiLower(path)) continue;
        entry.enabled = enabled;
        return true;
    }
    return false;
}

std::vector<Entry> Registry::Enabled() const {
    std::vector<Entry> result;
    for (const Entry& entry : entries_) {
        if (entry.enabled) result.push_back(entry);
    }
    return result;
}

std::vector<std::wstring> Registry::EnabledPaths() const {
    std::vector<std::wstring> result;
    for (const Entry& entry : entries_) {
        // The engine loads unpacked directories.  A CRX package has to be
        // unpacked first, so it is not handed to the engine.
        if (!entry.enabled || entry.path.empty()) continue;
        if (entry.kind != Kind::Unpacked) continue;
        result.push_back(entry.path);
    }
    return result;
}

Registry Registry::FromPaths(const std::vector<std::wstring>& paths) {
    Registry registry;
    for (const std::wstring& path : paths) {
        if (path.empty()) continue;
        Entry entry;
        entry.path = path;
        entry.name = path;
        const size_t slash = path.find_last_of(L"\\/");
        if (slash != std::wstring::npos) entry.name = path.substr(slash + 1);

        std::wstring lower = text::AsciiLower(path);
        if (text::EndsWith(lower, L".crx")) {
            entry.kind = Kind::Crx;
            const CrxInfo info = InspectCrx(path);
            if (!info.valid) {
                // An invalid package is not registered as an enabled
                // extension; the content engine would only ignore it.
                entry.enabled = false;
            }
        } else {
            entry.kind = Kind::Unpacked;
        }
        registry.Add(entry);
    }
    return registry;
}

std::vector<std::wstring> Registry::Serialize() const {
    std::vector<std::wstring> lines;
    for (const Entry& entry : entries_) {
        std::wstring line = entry.enabled ? L"1" : L"0";
        line += L"|";
        line += (entry.kind == Kind::Crx) ? L"crx" : L"dir";
        line += L"|";
        line += entry.path;
        lines.push_back(line);
    }
    return lines;
}

Registry Registry::Deserialize(const std::vector<std::wstring>& lines) {
    Registry registry;
    for (const std::wstring& raw : lines) {
        const std::wstring line = text::Trim(raw);
        if (line.empty() || line[0] == L'#') continue;
        const std::vector<std::wstring> fields = text::Split(line, L'|');
        Entry entry;
        if (fields.size() >= 3) {
            entry.enabled = fields[0] == L"1" || text::AsciiLower(fields[0]) == L"true";
            entry.kind = text::AsciiLower(fields[1]) == L"crx" ? Kind::Crx : Kind::Unpacked;
            entry.path = fields[2];
        } else {
            // A file that was written before the extension manager existed
            // only holds the path of every extension.  Such an extension is
            // an unpacked one, and it is enabled.
            entry.enabled = true;
            entry.kind = Kind::Unpacked;
            entry.path = fields.empty() ? line : fields[0];
        }
        entry.name = entry.path;
        const size_t slash = entry.path.find_last_of(L"\\/");
        if (slash != std::wstring::npos) entry.name = entry.path.substr(slash + 1);
        registry.Add(entry);
    }
    return registry;
}

} // namespace ierb::extensions
