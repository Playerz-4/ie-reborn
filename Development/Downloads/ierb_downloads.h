// IE Reborn - downloads manager.
//
// Keeps the download history, the per-item state machine and the on-disk
// storage format.  The Chromium download callbacks in the browser host drive
// this store; the downloads dialog reads it.
//
// Portable (no Windows headers) so the state machine can be unit tested.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ierb::downloads {

enum class State {
    Pending,      // queued, not started
    InProgress,   // receiving data
    Paused,       // paused by the user
    Completed,    // finished successfully
    Cancelled,    // cancelled by the user
    Interrupted,  // the browser exited while the download was running
    Failed        // the transfer failed
};

// Stable, machine readable name of a state ("in_progress", ...).
const wchar_t* StateName(State state);

// Parses a state name produced by StateName().  Returns false for unknown
// names.
bool ParseState(const std::wstring& name, State* out);

struct Record {
    uint64_t id = 0;
    std::wstring url;
    std::wstring file_name;
    std::wstring full_path;
    std::wstring mime_type;
    int64_t received_bytes = 0;
    int64_t total_bytes = 0;
    State state = State::Pending;
    std::wstring started_at;  // ISO-8601 UTC, empty when unknown
    std::wstring finished_at; // ISO-8601 UTC, empty when unknown
    bool secure = false;      // the download came from an https:// URL
    bool resumable = false;   // the engine can continue this transfer
};

// Percentage of the transfer that is complete, 0..100.  Returns 0 when the
// total size is unknown and 100 for a completed download.
double ProgressPercent(const Record& record);

// Human readable size, for example "1.4 MB".
std::wstring FormatBytes(int64_t bytes);

// True when the download may be paused right now.
bool CanPause(const Record& record);

// True when the download may be resumed right now.
bool CanResume(const Record& record);

// True when the download may be cancelled right now.
bool CanCancel(const Record& record);

// True when the URL uses an encrypted transport.
bool IsSecureUrl(const std::wstring& url);

class Store {
public:
    // All records, newest first.
    std::vector<Record> Records() const;

    // Inserts or replaces a record, keeping the list ordered by descending
    // identifier.
    void Upsert(const Record& record);

    // Removes a single record.  Returns false when the id is unknown.
    bool Remove(uint64_t id);

    // Removes every record.
    void Clear();

    size_t size() const { return records_.size(); }
    bool empty() const { return records_.empty(); }

    // Looks a record up by identifier.
    const Record* Find(uint64_t id) const;

    // Number of records in the given state.
    size_t CountByState(State state) const;

    // Total number of bytes received across all records.
    int64_t TotalReceivedBytes() const;

    // Storage format: one JSON object per line, UTF-8, newline separated.
    bool Save(const std::wstring& path, std::wstring* error) const;
    bool Load(const std::wstring& path, std::wstring* error);

    static std::wstring Serialize(const Record& record);
    static bool Deserialize(const std::wstring& line, Record* out);

private:
    std::vector<Record> records_;
};

} // namespace ierb::downloads
