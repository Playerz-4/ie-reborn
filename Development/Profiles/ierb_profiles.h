// IE Reborn - local browser profile management.
//
// A profile is a directory below the profile root that owns an isolated
// cache, download folder, extension set and settings file.  Switching the
// active profile switches the whole data set, which is how IE Reborn keeps
// profile data isolated from one another.
//
// This module is portable (no Windows headers) so that its rules can be unit
// tested.  The Windows specific "Windows/Microsoft account" display name
// lookup lives in the interface layer.

#pragma once

#include <string>
#include <vector>

namespace ierb::profiles {

struct Profile {
    std::wstring id;           // directory safe identifier
    std::wstring display_name; // human readable name
    std::wstring directory;    // absolute path of the profile directory
};

class ProfileStore {
public:
    // Identifier of the profile that always exists.
    static const wchar_t* const kDefaultProfileId;

    explicit ProfileStore(std::wstring root);

    const std::wstring& root() const { return root_; }
    void SetRoot(std::wstring root) { root_ = std::move(root); }

    // Absolute paths of the per-profile data areas.  Every profile owns a
    // distinct set of them, which is what keeps the data isolated.
    std::wstring ProfileDirectory(const std::wstring& id) const;
    std::wstring CacheDirectory(const std::wstring& id) const;
    std::wstring DownloadsDirectory(const std::wstring& id) const;
    std::wstring ExtensionsDirectory(const std::wstring& id) const;
    std::wstring SettingsFile(const std::wstring& id) const;

    // True when the profile directory exists.
    bool Exists(const std::wstring& id) const;

    // Creates the profile and its data areas.  Returns false and fills
    // `error` when the id is invalid or the profile already exists.
    bool Create(const std::wstring& id, const std::wstring& display_name,
                std::wstring* error);

    // Removes the profile directory and its data.  The default profile can
    // not be removed.
    bool Remove(const std::wstring& id, std::wstring* error);

    // All known profiles.  The default profile is always present, even when
    // its directory has not been created yet.
    std::vector<Profile> List() const;

    // Identifier of the profile the browser currently uses.
    std::wstring ActiveProfileId() const;

    // Switches the active profile.  The profile must exist.
    bool SetActive(const std::wstring& id, std::wstring* error);

    // Identifier rules: letters, digits, '-', '_' and '.' only, 1..64
    // characters, and never "." or "..".
    static bool IsValidId(const std::wstring& id);

    // Turns arbitrary user input into a valid identifier.
    static std::wstring SanitizeId(const std::wstring& raw);

    // Derives a readable display name from an identifier.
    static std::wstring DisplayNameFromId(const std::wstring& id);

private:
    std::wstring root_;
};

} // namespace ierb::profiles
