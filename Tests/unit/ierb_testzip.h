// Helpers that build a ZIP archive and a CRX package for the tests.
//
// The tests need real packages, because the browser has to read the bytes
// of a package that somebody else wrote.  The helpers build the archives by
// hand, so that the tests do not depend on an archiver.

#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace ierb::test {

// Appends a little endian value to a buffer.
inline void AppendUInt16(std::string* out, uint16_t value) {
    out->push_back(static_cast<char>(value & 0xff));
    out->push_back(static_cast<char>((value >> 8) & 0xff));
}

inline void AppendUInt32(std::string* out, uint32_t value) {
    out->push_back(static_cast<char>(value & 0xff));
    out->push_back(static_cast<char>((value >> 8) & 0xff));
    out->push_back(static_cast<char>((value >> 16) & 0xff));
    out->push_back(static_cast<char>((value >> 24) & 0xff));
}

// One entry of the archive that the test builds.
struct ZipEntry {
    std::string name;
    std::string content;
    // The raw deflate stream of the entry.  The tests do not compress, so
    // the bytes are prepared in advance.
    std::string compressed;
    bool deflate = false;
};

// Builds a ZIP archive with the given entries.
//
// The archive holds a local header, a central directory and the end of
// central directory record of every entry.  The reader does not check the
// checksums, so the tests leave them empty.
inline std::string BuildZip(const std::vector<ZipEntry>& entries) {
    std::string out;
    std::vector<uint32_t> offsets;
    std::vector<uint32_t> compressed_sizes;
    std::vector<uint32_t> uncompressed_sizes;

    for (const ZipEntry& entry : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const std::string& payload = entry.deflate ? entry.compressed : entry.content;
        compressed_sizes.push_back(static_cast<uint32_t>(payload.size()));
        uncompressed_sizes.push_back(static_cast<uint32_t>(entry.content.size()));

        AppendUInt32(&out, 0x04034b50);   // the local file header
        AppendUInt16(&out, 20);           // the version that is needed
        AppendUInt16(&out, 0);            // the flags
        AppendUInt16(&out, entry.deflate ? 8 : 0);
        AppendUInt16(&out, 0);            // the time
        AppendUInt16(&out, 0);            // the date
        AppendUInt32(&out, 0);            // the checksum
        AppendUInt32(&out, static_cast<uint32_t>(payload.size()));
        AppendUInt32(&out, static_cast<uint32_t>(entry.content.size()));
        AppendUInt16(&out, static_cast<uint16_t>(entry.name.size()));
        AppendUInt16(&out, 0);            // the extra field
        out += entry.name;
        out += payload;
    }

    const uint32_t directory_offset = static_cast<uint32_t>(out.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        const ZipEntry& entry = entries[i];
        AppendUInt32(&out, 0x02014b50);   // the central file header
        AppendUInt16(&out, 20);           // the version that made the entry
        AppendUInt16(&out, 20);           // the version that is needed
        AppendUInt16(&out, 0);            // the flags
        AppendUInt16(&out, entry.deflate ? 8 : 0);
        AppendUInt16(&out, 0);            // the time
        AppendUInt16(&out, 0);            // the date
        AppendUInt32(&out, 0);            // the checksum
        AppendUInt32(&out, compressed_sizes[i]);
        AppendUInt32(&out, uncompressed_sizes[i]);
        AppendUInt16(&out, static_cast<uint16_t>(entry.name.size()));
        AppendUInt16(&out, 0);            // the extra field
        AppendUInt16(&out, 0);            // the comment
        AppendUInt16(&out, 0);            // the disk number
        AppendUInt16(&out, 0);            // the internal attributes
        AppendUInt32(&out, 0);            // the external attributes
        AppendUInt32(&out, offsets[i]);
        out += entry.name;
    }
    const uint32_t directory_size = static_cast<uint32_t>(out.size()) - directory_offset;

    AppendUInt32(&out, 0x06054b50);   // the end of central directory record
    AppendUInt16(&out, 0);            // the disk number
    AppendUInt16(&out, 0);            // the disk with the directory
    AppendUInt16(&out, static_cast<uint16_t>(entries.size()));
    AppendUInt16(&out, static_cast<uint16_t>(entries.size()));
    AppendUInt32(&out, directory_size);
    AppendUInt32(&out, directory_offset);
    AppendUInt16(&out, 0);            // the length of the comment
    return out;
}

// Builds a CRX2 package around a ZIP archive.
inline std::string BuildCrx2(const std::string& zip) {
    std::string out;
    out += "Cr24";
    AppendUInt32(&out, 2);       // the version of the package
    AppendUInt32(&out, 4);       // the length of the public key
    AppendUInt32(&out, 4);       // the length of the signature
    out += std::string(8, '\0');  // the public key and the signature
    out += zip;
    return out;
}

// Writes a file and returns its path.
inline std::wstring WriteFile(const std::wstring& path, const std::string& bytes) {
    std::ofstream out(std::filesystem::path(path), std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return path;
}

// Reads a file.
inline std::string ReadFile(const std::wstring& path) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                        std::istreambuf_iterator<char>());
}

} // namespace ierb::test
