// Tests for the downloads manager (Development/Downloads/ierb_downloads.*).

#include "ierb_test.h"
#include "ierb_downloads.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

ierb::downloads::Record MakeRecord(uint64_t id, ierb::downloads::State state) {
    ierb::downloads::Record record;
    record.id = id;
    record.url = L"https://example.com/file.zip";
    record.file_name = L"file.zip";
    record.full_path = L"C:\\Users\\test\\Downloads\\file.zip";
    record.mime_type = L"application/zip";
    record.received_bytes = 512;
    record.total_bytes = 1024;
    record.state = state;
    record.started_at = L"2026-12-22T10:00:00Z";
    return record;
}

} // namespace

TEST(Downloads, StatesRoundTrip) {
    using ierb::downloads::ParseState;
    using ierb::downloads::State;
    State state = State::Pending;
    EXPECT_TRUE(ParseState(L"completed", &state));
    EXPECT_TRUE(state == State::Completed);
    EXPECT_TRUE(ParseState(L"in_progress", &state));
    EXPECT_TRUE(state == State::InProgress);
    EXPECT_TRUE(ParseState(L"paused", &state));
    EXPECT_TRUE(state == State::Paused);
    EXPECT_TRUE(ParseState(L"cancelled", &state));
    EXPECT_TRUE(state == State::Cancelled);
    EXPECT_TRUE(ParseState(L"interrupted", &state));
    EXPECT_TRUE(state == State::Interrupted);
    EXPECT_TRUE(ParseState(L"failed", &state));
    EXPECT_TRUE(state == State::Failed);
    EXPECT_TRUE(ParseState(L"not_a_state", &state) == false);
}

TEST(Downloads, ComputesProgress) {
    using ierb::downloads::ProgressPercent;
    ierb::downloads::Record record = MakeRecord(1, ierb::downloads::State::InProgress);
    EXPECT_TRUE(ProgressPercent(record) > 49.9 && ProgressPercent(record) < 50.1);

    // Nothing received yet is 0 percent, not an error.
    record.received_bytes = 0;
    EXPECT_TRUE(ProgressPercent(record) == 0.0);

    record.received_bytes = 1024;
    EXPECT_TRUE(ProgressPercent(record) > 99.9);

    // Unknown total size: 0 percent until it is known.
    record.total_bytes = 0;
    record.state = ierb::downloads::State::InProgress;
    EXPECT_TRUE(ProgressPercent(record) == 0.0);

    // A completed download is always 100 percent.
    record.state = ierb::downloads::State::Completed;
    EXPECT_TRUE(ProgressPercent(record) == 100.0);
}

TEST(Downloads, FormatsByteCounts) {
    using ierb::downloads::FormatBytes;
    EXPECT_EQ(FormatBytes(0), std::wstring(L"0 B"));
    EXPECT_EQ(FormatBytes(512), std::wstring(L"512 B"));
    EXPECT_EQ(FormatBytes(1024), std::wstring(L"1.0 KB"));
    EXPECT_EQ(FormatBytes(1536), std::wstring(L"1.5 KB"));
    EXPECT_EQ(FormatBytes(1024 * 1024), std::wstring(L"1.0 MB"));
}

TEST(Downloads, StateMachineAllowsTheRightActions) {
    using ierb::downloads::CanCancel;
    using ierb::downloads::CanPause;
    using ierb::downloads::CanResume;
    using ierb::downloads::State;

    ierb::downloads::Record record = MakeRecord(1, State::InProgress);
    EXPECT_TRUE(CanPause(record));
    EXPECT_FALSE(CanResume(record));
    EXPECT_TRUE(CanCancel(record));

    record.state = State::Paused;
    EXPECT_FALSE(CanPause(record));
    EXPECT_TRUE(CanResume(record));
    EXPECT_TRUE(CanCancel(record));

    record.state = State::Completed;
    EXPECT_FALSE(CanPause(record));
    EXPECT_FALSE(CanResume(record));
    EXPECT_FALSE(CanCancel(record));

    record.state = State::Cancelled;
    EXPECT_FALSE(CanCancel(record));

    record.state = State::Interrupted;
    EXPECT_TRUE(CanResume(record));
}

TEST(Downloads, DetectsSecureTransports) {
    using ierb::downloads::IsSecureUrl;
    EXPECT_TRUE(IsSecureUrl(L"https://example.com/a.zip"));
    EXPECT_TRUE(IsSecureUrl(L"HTTPS://example.com/a.zip"));
    EXPECT_FALSE(IsSecureUrl(L"http://example.com/a.zip"));
    EXPECT_FALSE(IsSecureUrl(L"ftp://example.com/a.zip"));
}

TEST(Downloads, SerializesAndParsesRecords) {
    using ierb::downloads::Store;
    ierb::downloads::Record record = MakeRecord(7, ierb::downloads::State::Paused);
    record.secure = true;

    const std::wstring line = Store::Serialize(record);
    ierb::downloads::Record parsed;
    EXPECT_TRUE(Store::Deserialize(line, &parsed));
    EXPECT_EQ(parsed.id, static_cast<uint64_t>(7));
    EXPECT_EQ(parsed.url, record.url);
    EXPECT_EQ(parsed.file_name, record.file_name);
    EXPECT_EQ(parsed.full_path, record.full_path);
    EXPECT_EQ(parsed.mime_type, record.mime_type);
    EXPECT_EQ(parsed.received_bytes, record.received_bytes);
    EXPECT_EQ(parsed.total_bytes, record.total_bytes);
    EXPECT_TRUE(parsed.state == ierb::downloads::State::Paused);
    EXPECT_EQ(parsed.started_at, record.started_at);
    EXPECT_TRUE(parsed.secure);
}

TEST(Downloads, RejectsMalformedRecords) {
    using ierb::downloads::Store;
    ierb::downloads::Record parsed;
    EXPECT_FALSE(Store::Deserialize(L"", &parsed));
    EXPECT_FALSE(Store::Deserialize(L"not json", &parsed));
    EXPECT_FALSE(Store::Deserialize(L"{\"url\":\"https://x/\"}", &parsed));
}

TEST(Downloads, StoresRecordsNewestFirst) {
    ierb::downloads::Store store;
    store.Upsert(MakeRecord(1, ierb::downloads::State::Completed));
    store.Upsert(MakeRecord(3, ierb::downloads::State::InProgress));
    store.Upsert(MakeRecord(2, ierb::downloads::State::Paused));

    EXPECT_EQ(store.size(), static_cast<size_t>(3));
    EXPECT_EQ(store.Records()[0].id, static_cast<uint64_t>(3));
    EXPECT_EQ(store.Records()[2].id, static_cast<uint64_t>(1));
}

TEST(Downloads, UpsertReplacesExistingRecords) {
    ierb::downloads::Store store;
    store.Upsert(MakeRecord(5, ierb::downloads::State::InProgress));
    ierb::downloads::Record updated = MakeRecord(5, ierb::downloads::State::Completed);
    updated.received_bytes = 1024;
    store.Upsert(updated);

    EXPECT_EQ(store.size(), static_cast<size_t>(1));
    const ierb::downloads::Record* found = store.Find(5);
    EXPECT_TRUE(found != nullptr);
    if (found) {
        EXPECT_TRUE(found->state == ierb::downloads::State::Completed);
        EXPECT_EQ(found->received_bytes, static_cast<int64_t>(1024));
    }
}

TEST(Downloads, RemovesAndClearsRecords) {
    ierb::downloads::Store store;
    store.Upsert(MakeRecord(1, ierb::downloads::State::Completed));
    store.Upsert(MakeRecord(2, ierb::downloads::State::Completed));

    EXPECT_TRUE(store.Remove(1));
    EXPECT_FALSE(store.Remove(1));
    EXPECT_EQ(store.size(), static_cast<size_t>(1));

    store.Clear();
    EXPECT_TRUE(store.empty());
}

TEST(Downloads, CountsByStateAndTotalsBytes) {
    ierb::downloads::Store store;
    store.Upsert(MakeRecord(1, ierb::downloads::State::Completed));
    store.Upsert(MakeRecord(2, ierb::downloads::State::Completed));
    store.Upsert(MakeRecord(3, ierb::downloads::State::Paused));

    EXPECT_EQ(store.CountByState(ierb::downloads::State::Completed), static_cast<size_t>(2));
    EXPECT_EQ(store.CountByState(ierb::downloads::State::Paused), static_cast<size_t>(1));
    EXPECT_EQ(store.TotalReceivedBytes(), static_cast<int64_t>(1536));
}

TEST(Downloads, PersistsHistoryToDisk) {
    const fs::path dir = fs::temp_directory_path() / ierb::test::TempPath(L"ierb_dl");
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / "downloads.jsonl";

    ierb::downloads::Store store;
    store.Upsert(MakeRecord(1, ierb::downloads::State::Completed));
    store.Upsert(MakeRecord(2, ierb::downloads::State::InProgress));

    std::wstring error;
    EXPECT_TRUE(store.Save(file.wstring(), &error));
    EXPECT_TRUE(error.empty());

    ierb::downloads::Store loaded;
    EXPECT_TRUE(loaded.Load(file.wstring(), &error));
    EXPECT_EQ(loaded.size(), static_cast<size_t>(2));
    EXPECT_EQ(loaded.Records()[0].id, static_cast<uint64_t>(2));

    fs::remove_all(dir, ec);
}
