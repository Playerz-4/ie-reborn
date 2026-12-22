// IE Reborn - a minimal ZIP reader.
//
// A CRX package is a ZIP archive with a small header in front of it, so the
// browser has to be able to read ZIP archives in order to install an
// extension from a package.
//
// The reader is deliberately small and strict: it reads the central
// directory, it understands the two compression methods that a browser
// extension uses (stored and deflate) and it refuses everything else.  It is
// portable, so the rules can be unit tested on every platform.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ierb::zip {

// One entry of a ZIP archive.
struct Entry {
    // The path of the entry inside the archive.  The path uses forward
    // slashes and never starts with a slash.
    std::string name;
    // The size of the entry before and after the compression.
    uint64_t compressed_size = 0;
    uint64_t uncompressed_size = 0;
    // The compression method: 0 is stored, 8 is deflate.
    uint16_t method = 0;
    // The offset of the local header of the entry.
    uint64_t local_header_offset = 0;
    // True when the entry describes a directory.
    bool is_directory = false;
};

// The contents of the central directory of an archive.
struct Archive {
    std::vector<Entry> entries;
};

// The largest entry the reader accepts.  A browser extension is small, and
// the limit keeps a damaged archive from filling the memory.
extern const uint64_t kMaxEntrySize;

// Reads the central directory of the archive in the buffer.  The function
// never throws and never reads outside of the buffer.
bool ReadArchive(const uint8_t* data, size_t size, Archive* archive, std::wstring* error);

// Decompresses a raw deflate stream.  The function is the part that makes a
// package readable; it is exposed so that the unit tests can exercise it
// directly.
bool Inflate(const uint8_t* data, size_t size, std::vector<uint8_t>* out,
             std::wstring* error);

// Extracts one entry of the archive in the buffer.  The function fills the
// output with the content of the entry.
bool Extract(const uint8_t* data, size_t size, const Entry& entry,
             std::vector<uint8_t>* out, std::wstring* error);

// Turns the path of an entry into a path that is safe to write below a
// directory.  The function returns false when the path tries to escape the
// directory, which is the case for a malicious archive.
bool SafeRelativePath(const std::string& name, std::string* out);

} // namespace ierb::zip
