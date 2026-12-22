#include "ierb_extensions.h"

#include "ierb_text.h"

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
