// Tests for the extension registry and for the ZIP reader that unpacks a
// CRX package.
//
// The browser installs an extension from a package, so both parts have to
// work without Windows and without Chromium: the tests build a package by
// hand, unpack it and look at the result.

#include "ierb_test.h"
#include "ierb_testzip.h"

#include "ierb_app.h"
#include "ierb_extensions.h"
#include "ierb_zip.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using ierb::test::BuildCrx2;
using ierb::test::BuildZip;
using ierb::test::ReadFile;
using ierb::test::WriteFile;
using ierb::test::ZipEntry;

// The manifest of the test extension.
const char kManifest[] =
    "{\"name\": \"IE Reborn Demo\", \"version\": \"1.2.3\", \"manifest_version\": 3}";

// A deflate stream of the manifest above.  The stream was produced with a
// standard deflate compressor.
const unsigned char kDeflatedManifest[] = {
    0xab, 0x56, 0xca, 0x4b, 0xcc, 0x4d, 0x55, 0xb2, 0x52, 0x50, 0xf2, 0x74, 0x55,
    0x08, 0x4a, 0x4d, 0xca, 0x2f, 0xca, 0x53, 0x70, 0x49, 0xcd, 0xcd, 0x57, 0xd2,
    0x51, 0x50, 0x2a, 0x4b, 0x2d, 0x2a, 0xce, 0xcc, 0xcf, 0x03, 0x49, 0x1a, 0xea,
    0x19, 0xe9, 0x19, 0x83, 0xc4, 0x72, 0x13, 0xf3, 0x32, 0xd3, 0x52, 0x8b, 0x4b,
    0xe2, 0x11, 0x92, 0xc6, 0xb5, 0x00
};

// A deflate stream that holds a repeated text, so that the decoder has to
// copy the bytes it has already written.
const unsigned char kDeflatedRepeated[] = {
    0xab, 0x56, 0xca, 0x4b, 0xcc, 0x4d, 0x55, 0xb2, 0x52, 0x50, 0xf2, 0x74, 0x55,
    0x08, 0x4a, 0x4d, 0xca, 0x2f, 0xca, 0x53, 0x70, 0x49, 0xcd, 0xcd, 0x57, 0xd2,
    0x51, 0x50, 0x2a, 0x4b, 0x2d, 0x2a, 0xce, 0xcc, 0xcf, 0x03, 0x49, 0x1a, 0xea,
    0x19, 0xe9, 0x19, 0x83, 0xc4, 0x72, 0x13, 0xf3, 0x32, 0xd3, 0x52, 0x8b, 0x4b,
    0xe2, 0x11, 0x92, 0xc6, 0x40, 0xe1, 0x94, 0xd4, 0xe2, 0xe4, 0xa2, 0xcc,
    0x82, 0x12, 0xa8, 0x72, 0x84, 0x59, 0xa9, 0x15, 0x25, 0xa9, 0x79, 0x20, 0x85,
    0x7a, 0x0a, 0xa3, 0x82, 0xa3, 0x82, 0xa3, 0x82, 0x24, 0x09, 0x2a, 0xd5, 0x02,
    0x00
};

// The text that the repeated stream holds.
std::string RepeatedText() {
    const std::string head =
        "{\"name\": \"IE Reborn Demo\", \"version\": \"1.2.3\", \"manifest_version\": 3, "
        "\"description\": \"";
    std::string out = head;
    for (int i = 0; i < 40; ++i) out += "IE Reborn extension. ";
    out += "\"}";
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// The ZIP reader
// ---------------------------------------------------------------------------

TEST(Zip, TheCentralDirectoryIsRead) {
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, "", false },
        { "background.js", "console.log('hello');", "", false },
    });

    ierb::zip::Archive entries;
    std::wstring error;
    const uint8_t* data = reinterpret_cast<const uint8_t*>(archive.data());
    EXPECT_TRUE(ierb::zip::ReadArchive(data, archive.size(), &entries, &error));
    EXPECT_EQ(entries.entries.size(), static_cast<size_t>(2));
    EXPECT_EQ(entries.entries[0].name, std::string("manifest.json"));
    EXPECT_EQ(entries.entries[0].method, static_cast<uint16_t>(0));
    EXPECT_EQ(entries.entries[0].uncompressed_size, static_cast<uint64_t>(std::strlen(kManifest)));
    EXPECT_EQ(entries.entries[1].name, std::string("background.js"));
}

TEST(Zip, StoredEntriesAreExtracted) {
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, "", false },
    });

    ierb::zip::Archive entries;
    std::wstring error;
    const uint8_t* data = reinterpret_cast<const uint8_t*>(archive.data());
    EXPECT_TRUE(ierb::zip::ReadArchive(data, archive.size(), &entries, &error));

    std::vector<uint8_t> content;
    EXPECT_TRUE(ierb::zip::Extract(data, archive.size(), entries.entries[0], &content, &error));
    EXPECT_EQ(std::string(content.begin(), content.end()), std::string(kManifest));
}

TEST(Zip, DeflatedEntriesAreExtracted) {
    const std::string compressed(reinterpret_cast<const char*>(kDeflatedManifest),
                                  sizeof(kDeflatedManifest));
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, compressed, true },
    });

    ierb::zip::Archive entries;
    std::wstring error;
    const uint8_t* data = reinterpret_cast<const uint8_t*>(archive.data());
    EXPECT_TRUE(ierb::zip::ReadArchive(data, archive.size(), &entries, &error));
    EXPECT_EQ(entries.entries[0].method, static_cast<uint16_t>(8));

    std::vector<uint8_t> content;
    EXPECT_TRUE(ierb::zip::Extract(data, archive.size(), entries.entries[0], &content, &error));
    EXPECT_EQ(std::string(content.begin(), content.end()), std::string(kManifest));
}

TEST(Zip, RepeatedTextIsCopiedFromTheOutput) {
    // A deflate stream that repeats a text, so that the decoder has to copy
    // the bytes it has already written.
    const std::string compressed(reinterpret_cast<const char*>(kDeflatedRepeated),
                                  sizeof(kDeflatedRepeated));
    const std::string expected = RepeatedText();

    std::vector<uint8_t> content;
    std::wstring error;
    const uint8_t* data = reinterpret_cast<const uint8_t*>(compressed.data());
    EXPECT_TRUE(ierb::zip::Inflate(data, compressed.size(), &content, &error));
    EXPECT_EQ(std::string(content.begin(), content.end()), expected);
}

TEST(Zip, DamagedArchivesAreRejected) {
    ierb::zip::Archive entries;
    std::wstring error;

    const std::string empty;
    EXPECT_FALSE(ierb::zip::ReadArchive(reinterpret_cast<const uint8_t*>(empty.data()),
                                        empty.size(), &entries, &error));
    EXPECT_FALSE(error.empty());

    const std::string garbage(64, 'x');
    EXPECT_FALSE(ierb::zip::ReadArchive(reinterpret_cast<const uint8_t*>(garbage.data()),
                                        garbage.size(), &entries, &error));
    EXPECT_FALSE(error.empty());
}

TEST(Zip, DamagedStreamsAreRejected) {
    std::vector<uint8_t> content;
    std::wstring error;
    const unsigned char broken[] = { 0xab, 0x56, 0xca, 0x4b, 0xff };
    EXPECT_FALSE(ierb::zip::Inflate(broken, sizeof(broken), &content, &error));
    EXPECT_FALSE(error.empty());
}

TEST(Zip, UnsafePathsAreRefused) {
    std::string relative;
    EXPECT_TRUE(ierb::zip::SafeRelativePath("manifest.json", &relative));
    EXPECT_EQ(relative, std::string("manifest.json"));
    EXPECT_TRUE(ierb::zip::SafeRelativePath("js\\background.js", &relative) == false);
    EXPECT_TRUE(ierb::zip::SafeRelativePath("../escape.txt", &relative) == false);
    EXPECT_TRUE(ierb::zip::SafeRelativePath("js/../../escape.txt", &relative) == false);
    EXPECT_TRUE(ierb::zip::SafeRelativePath("C:/escape.txt", &relative) == false);
    EXPECT_TRUE(ierb::zip::SafeRelativePath("", &relative) == false);
}

// ---------------------------------------------------------------------------
// The installation of a package
// ---------------------------------------------------------------------------

TEST(Extensions, APackageIsUnpacked) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_package");
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, "", false },
        { "background.js", "console.log('hello');", "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(result.name, std::wstring(L"IE Reborn Demo"));
    EXPECT_EQ(result.version, std::wstring(L"1.2.3"));
    EXPECT_TRUE(result.directory.find(L"IE_Reborn_Demo-1.2.3") != std::wstring::npos);

    // The extension is unpacked, so that the engine can load it.
    EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(result.directory) / "manifest.json"));
    EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(result.directory) / "background.js"));
    EXPECT_EQ(ReadFile((std::filesystem::path(result.directory) / "manifest.json").wstring()),
              std::string(kManifest));

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(Extensions, ADeflatedPackageIsUnpacked) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_deflate");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_deflate_package");
    const std::string compressed(reinterpret_cast<const char*>(kDeflatedManifest),
                                  sizeof(kDeflatedManifest));
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, compressed, true },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(ReadFile((std::filesystem::path(result.directory) / "manifest.json").wstring()),
              std::string(kManifest));

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(Extensions, APackageWithoutAManifestIsRefused) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_empty");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_empty_package");
    const std::string archive = BuildZip({
        { "background.js", "console.log('hello');", "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_FALSE(result.ok);
    EXPECT_TRUE(result.error.find(L"manifest.json") != std::wstring::npos);
    EXPECT_TRUE(result.directory.empty());

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(Extensions, AnUnknownManifestVersionIsRefused) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_version");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_version_package");
    const std::string manifest =
        "{\"name\": \"Demo\", \"version\": \"1.0\", \"manifest_version\": 1}";
    const std::string archive = BuildZip({
        { "manifest.json", manifest, "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_FALSE(result.ok);
    EXPECT_TRUE(result.error.find(L"manifest version") != std::wstring::npos);

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(Extensions, AnUnsafeEntryIsRefused) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_unsafe");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_unsafe_package");
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, "", false },
        { "../escape.txt", "owned", "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_FALSE(result.ok);
    EXPECT_TRUE(result.error.find(L"unsafe") != std::wstring::npos);

    // Nothing is left behind when a package is refused.
    EXPECT_FALSE(std::filesystem::exists(std::filesystem::path(root) / "IE_Reborn_Demo-1.2.3"));

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(Extensions, AnUpdateReplacesThePreviousVersion) {
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_update");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_update_package");

    const std::string first = BuildZip({
        { "manifest.json", kManifest, "", false },
        { "old.js", "old", "", false },
    });
    WriteFile(package, BuildCrx2(first));
    const ierb::extensions::UnpackResult installed =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_TRUE(installed.ok);
    EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(installed.directory) / "old.js"));

    // The same extension, but a newer version.
    const std::string manifest =
        "{\"name\": \"IE Reborn Demo\", \"version\": \"1.3.0\", \"manifest_version\": 3}";
    const std::string second = BuildZip({
        { "manifest.json", manifest, "", false },
        { "new.js", "new", "", false },
    });
    WriteFile(package, BuildCrx2(second));
    const ierb::extensions::UnpackResult updated =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_TRUE(updated.ok);
    EXPECT_EQ(updated.version, std::wstring(L"1.3.0"));
    EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(updated.directory) / "new.js"));
    EXPECT_FALSE(std::filesystem::exists(std::filesystem::path(updated.directory) / "old.js"));

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}

TEST(App, TheApplicationInstallsAPackage) {
    const std::wstring root = ierb::test::TempPath(L"ierb_app_crx");
    const std::wstring package = ierb::test::TempPath(L"ierb_app_crx_package");
    const std::string archive = BuildZip({
        { "manifest.json", kManifest, "", false },
        { "background.js", "console.log('hello');", "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    ierb::app::Application& application = ierb::app::Application::Instance();
    application.LoadExtensionRecords({});

    std::wstring error;
    EXPECT_TRUE(application.AddCrxExtension(package, root, &error));
    EXPECT_TRUE(error.empty());

    // The unpacked extension is registered, so that the engine can load it.
    EXPECT_EQ(application.Extensions().size(), static_cast<size_t>(1));
    EXPECT_EQ(application.Extensions().EnabledPaths().size(), static_cast<size_t>(1));
    EXPECT_EQ(application.Extensions().All()[0].name, std::wstring(L"IE Reborn Demo"));
    EXPECT_EQ(application.Extensions().All()[0].version, std::wstring(L"1.2.3"));

    // The installation is durable: the records hold the directory.
    const std::vector<std::wstring> records = application.ExtensionRecords();
    EXPECT_EQ(records.size(), static_cast<size_t>(1));
    EXPECT_EQ(records[0], L"1|dir|" + application.Extensions().All()[0].path);

    // A package that is refused does not change the registry.
    const std::wstring broken = ierb::test::TempPath(L"ierb_app_crx_broken");
    WriteFile(broken, std::string("not a package"));
    EXPECT_FALSE(application.AddCrxExtension(broken, root, &error));
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(application.Extensions().size(), static_cast<size_t>(1));

    application.LoadExtensionRecords({});
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
    std::filesystem::remove(std::filesystem::path(broken), ec);
}

TEST(Extensions, TheManifestIsReadWithSpaces) {
    // A manifest that is written by a tool which puts spaces around the
    // values still has to be understood.
    const std::wstring root = ierb::test::TempPath(L"ierb_crx_spaces");
    const std::wstring package = ierb::test::TempPath(L"ierb_crx_spaces_package");
    const std::string manifest =
        "{\n  \"name\" : \"Spaced Demo\" ,\n  \"version\" : \" 2.0 \" ,\n"
        "  \"manifest_version\" : 3 ,\n  \"permissions\" : [ \"tabs\" ]\n}";
    const std::string archive = BuildZip({
        { "manifest.json", manifest, "", false },
    });
    WriteFile(package, BuildCrx2(archive));

    const ierb::extensions::UnpackResult result =
        ierb::extensions::UnpackCrx(package, root);
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(result.name, std::wstring(L"Spaced Demo"));
    EXPECT_EQ(result.version, std::wstring(L"2.0"));

    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(root), ec);
    std::filesystem::remove(std::filesystem::path(package), ec);
}
