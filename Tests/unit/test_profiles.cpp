// Tests for the local profile manager (Development/Profiles/ierb_profiles.*).

#include "ierb_test.h"
#include "ierb_profiles.h"

#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

// Creates a unique scratch directory for one test.
class TempDir {
public:
    TempDir() {
        static int counter = 0;
        (void)counter;
        path_ = fs::temp_directory_path() /
                ierb::test::TempPath(L"ierb_profile_test");
        std::error_code ec;
        fs::remove_all(path_, ec);
        fs::create_directories(path_, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path_, ec);
    }
    std::wstring path() const { return path_.wstring(); }

private:
    fs::path path_;
};

} // namespace

TEST(Profiles, ValidatesIdentifiers) {
    using ierb::profiles::ProfileStore;
    EXPECT_TRUE(ProfileStore::IsValidId(L"Default"));
    EXPECT_TRUE(ProfileStore::IsValidId(L"work-2024"));
    EXPECT_TRUE(ProfileStore::IsValidId(L"a_b.c"));
    EXPECT_TRUE(ProfileStore::IsValidId(L"1"));
    EXPECT_FALSE(ProfileStore::IsValidId(L""));
    EXPECT_FALSE(ProfileStore::IsValidId(L".."));
    EXPECT_FALSE(ProfileStore::IsValidId(L"."));
    EXPECT_FALSE(ProfileStore::IsValidId(L"bad name"));
    EXPECT_FALSE(ProfileStore::IsValidId(L"bad/name"));
    EXPECT_FALSE(ProfileStore::IsValidId(L"bad\\name"));
    EXPECT_FALSE(ProfileStore::IsValidId(L"colon:name"));
    EXPECT_FALSE(ProfileStore::IsValidId(std::wstring(65, L'a')));
}

TEST(Profiles, SanitizesIdentifiers) {
    using ierb::profiles::ProfileStore;
    EXPECT_EQ(ProfileStore::SanitizeId(L"My Profile"), std::wstring(L"My-Profile"));
    EXPECT_EQ(ProfileStore::SanitizeId(L"a/b\\c"), std::wstring(L"a-b-c"));
    EXPECT_EQ(ProfileStore::SanitizeId(L"   "), std::wstring(L"Profile"));
    EXPECT_EQ(ProfileStore::SanitizeId(L"..."), std::wstring(L"Profile"));
    EXPECT_TRUE(ProfileStore::IsValidId(ProfileStore::SanitizeId(L"weird!!name")));
}

TEST(Profiles, DerivesDisplayNames) {
    using ierb::profiles::ProfileStore;
    EXPECT_EQ(ProfileStore::DisplayNameFromId(L"Default"), std::wstring(L"Default"));
    EXPECT_EQ(ProfileStore::DisplayNameFromId(L"work-profile"),
              std::wstring(L"Work Profile"));
}

TEST(Profiles, CreatesProfilesWithIsolatedDataAreas) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());

    std::wstring error;
    EXPECT_TRUE(store.Create(L"work", L"Work", &error));
    EXPECT_TRUE(error.empty());
    EXPECT_TRUE(store.Exists(L"work"));

    // Each profile owns its own cache, downloads and extensions directory.
    EXPECT_NE(store.CacheDirectory(L"work"), store.CacheDirectory(L"Default"));
    EXPECT_NE(store.DownloadsDirectory(L"work"), store.DownloadsDirectory(L"Default"));
    EXPECT_NE(store.ExtensionsDirectory(L"work"), store.ExtensionsDirectory(L"Default"));
    EXPECT_TRUE(fs::is_directory(fs::path(store.CacheDirectory(L"work"))));
    EXPECT_TRUE(fs::is_directory(fs::path(store.DownloadsDirectory(L"work"))));
}

TEST(Profiles, RefusesDuplicateAndInvalidProfiles) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;

    EXPECT_TRUE(store.Create(L"work", L"", &error));
    EXPECT_FALSE(store.Create(L"work", L"", &error));
    EXPECT_FALSE(error.empty());

    error.clear();
    EXPECT_FALSE(store.Create(L"bad name", L"", &error));
    EXPECT_FALSE(error.empty());
}

TEST(Profiles, ListsProfilesWithTheDefaultAlwaysPresent) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;

    EXPECT_EQ(store.List().size(), static_cast<size_t>(1));
    EXPECT_EQ(store.List()[0].id, std::wstring(L"Default"));

    store.Create(L"work", L"Work", &error);
    store.Create(L"personal", L"Personal", &error);

    EXPECT_EQ(store.List().size(), static_cast<size_t>(3));
    bool saw_work = false, saw_personal = false;
    for (const auto& profile : store.List()) {
        if (profile.id == L"work") saw_work = true;
        if (profile.id == L"personal") saw_personal = true;
    }
    EXPECT_TRUE(saw_work);
    EXPECT_TRUE(saw_personal);
}

TEST(Profiles, SwitchesTheActiveProfile) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;

    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"Default"));

    store.Create(L"work", L"Work", &error);
    EXPECT_TRUE(store.SetActive(L"work", &error));
    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"work"));

    // Switching back is possible and does not lose the profile.
    EXPECT_TRUE(store.SetActive(L"Default", &error));
    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"Default"));
    EXPECT_TRUE(store.Exists(L"work"));
}

TEST(Profiles, RefusesToActivateAnUnknownProfile) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;
    EXPECT_FALSE(store.SetActive(L"ghost", &error));
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"Default"));
}

TEST(Profiles, RemovesProfilesButNotTheDefault) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;

    store.Create(L"work", L"Work", &error);
    EXPECT_TRUE(store.Remove(L"work", &error));
    EXPECT_FALSE(store.Exists(L"work"));

    EXPECT_FALSE(store.Remove(L"Default", &error));
    EXPECT_FALSE(error.empty());
}

TEST(Profiles, RemovingTheActiveProfileFallsBackToTheDefault) {
    TempDir temp;
    ierb::profiles::ProfileStore store(temp.path());
    std::wstring error;

    store.Create(L"work", L"Work", &error);
    store.SetActive(L"work", &error);
    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"work"));

    EXPECT_TRUE(store.Remove(L"work", &error));
    EXPECT_EQ(store.ActiveProfileId(), std::wstring(L"Default"));
}
