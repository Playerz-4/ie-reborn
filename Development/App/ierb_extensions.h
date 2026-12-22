// IE Reborn - the extension registry.
//
// Extensions belong to the IE Reborn application layer.  The registry knows
// which extensions are installed, whether they are enabled and - for CRX
// packages - whether the package itself is valid.  The content engine only
// ever receives the list of directories it has to load; it does not manage
// the extensions itself.
//
// The module is portable so that the CRX validation rules can be unit
// tested.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ierb::extensions {

// How an extension is stored.
enum class Kind {
    Unpacked,  // a directory with a manifest.json
    Crx        // a .crx package
};

// An installed extension.
struct Entry {
    // The path of the package or of the unpacked directory.
    std::wstring path;
    // The display name of the extension.
    std::wstring name;
    // The version of the extension.
    std::wstring version;
    // How the extension is stored.
    Kind kind = Kind::Unpacked;
    // Whether the extension is enabled.
    bool enabled = true;
};

// The result of inspecting a CRX package.
struct CrxInfo {
    // True when the file is a valid CRX package.
    bool valid = false;
    // The CRX format version (2 or 3).
    int version = 0;
    // The offset of the ZIP payload inside the file.
    uint64_t payload_offset = 0;
    // The size of the file.
    uint64_t file_size = 0;
    // The reason the package was rejected.
    std::wstring error;
};

// The result of unpacking a CRX package.
struct UnpackResult {
    // True when the package was unpacked.
    bool ok = false;
    // The directory that holds the unpacked extension.
    std::wstring directory;
    // The name and the version of the extension, as the manifest states
    // them.
    std::wstring name;
    std::wstring version;
    // The reason the package was rejected.
    std::wstring error;
};

// The magic bytes every CRX package starts with.
extern const char kCrxMagic[4];

// Inspects a CRX package.  The function checks the magic bytes, the format
// version and the position of the ZIP payload.  It never executes or
// installs anything.
CrxInfo InspectCrx(const std::wstring& path);

// Unpacks a CRX package below the given directory.
//
// The package is validated first: it has to be a CRX file, it has to hold a
// manifest.json and the manifest has to name the extension and state a
// version.  The unpacked extension ends up in a directory that is named
// after the extension, so that an update replaces the previous version.
//
// The function returns the directory of the unpacked extension.  A package
// that is refused leaves nothing behind.
UnpackResult UnpackCrx(const std::wstring& path, const std::wstring& destination_root);

// The registry of installed extensions.
class Registry {
public:
    void Add(Entry entry);
    bool Remove(const std::wstring& path);
    void Clear();
    bool SetEnabled(const std::wstring& path, bool enabled);

    const std::vector<Entry>& All() const { return entries_; }
    size_t size() const { return entries_.size(); }
    bool empty() const { return entries_.empty(); }

    // The entries that are enabled.
    std::vector<Entry> Enabled() const;

    // The paths of the enabled extensions, in the order the engine has to
    // load them.  Only unpacked directories are returned: a CRX package
    // has to be unpacked before the engine can load it.
    std::vector<std::wstring> EnabledPaths() const;

    // Builds a registry from a list of paths.  A path that points at a .crx
    // file is recognised as a CRX package.
    static Registry FromPaths(const std::vector<std::wstring>& paths);

    // Serialization used to persist the registry next to the other profile
    // data.  One "enabled|kind|path" record per line.
    std::vector<std::wstring> Serialize() const;
    static Registry Deserialize(const std::vector<std::wstring>& lines);

private:
    std::vector<Entry> entries_;
};

} // namespace ierb::extensions
