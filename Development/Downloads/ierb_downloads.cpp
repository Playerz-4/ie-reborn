#include "ierb_downloads.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cwchar>
#include <iterator>
#include <cwctype>

namespace ierb::downloads {
namespace {

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::wstring ToLower(const std::wstring& s) {
    std::wstring out(s);
    for (wchar_t& c : out) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    return out;
}

std::wstring JsonEscape(const std::wstring& value) {
    std::wstring out;
    out.reserve(value.size() + 8);
    for (wchar_t c : value) {
        switch (c) {
            case L'"': out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20) {
                    wchar_t buf[8];
                    std::swprintf(buf, std::size(buf), L"\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(c);
                }
        }
    }
    return out;
}

// Minimal JSON string reader: returns the value of the "key" field.
bool JsonField(const std::wstring& line, const wchar_t* key, std::wstring* out) {
    std::wstring needle = L"\"";
    needle += key;
    needle += L"\"";
    size_t pos = line.find(needle);
    if (pos == std::wstring::npos) return false;
    pos = line.find(L':', pos + needle.size());
    if (pos == std::wstring::npos) return false;
    ++pos;
    while (pos < line.size() && (line[pos] == L' ' || line[pos] == L'\t')) ++pos;
    if (pos >= line.size()) return false;

    if (line[pos] == L'"') {
        ++pos;
        std::wstring value;
        while (pos < line.size() && line[pos] != L'"') {
            if (line[pos] == L'\\' && pos + 1 < line.size()) {
                ++pos;
                switch (line[pos]) {
                    case L'n': value.push_back(L'\n'); break;
                    case L'r': value.push_back(L'\r'); break;
                    case L't': value.push_back(L'\t'); break;
                    default: value.push_back(line[pos]);
                }
            } else {
                value.push_back(line[pos]);
            }
            ++pos;
        }
        *out = value;
        return true;
    }

    // Non string value (number, true, false, null).
    size_t end = pos;
    while (end < line.size() && line[end] != L',' && line[end] != L'}' &&
           line[end] != L' ') {
        ++end;
    }
    *out = line.substr(pos, end - pos);
    return true;
}

bool JsonBool(const std::wstring& line, const wchar_t* key, bool fallback) {
    std::wstring raw;
    if (!JsonField(line, key, &raw)) return fallback;
    raw = ToLower(Trim(raw));
    if (raw == L"true") return true;
    if (raw == L"false") return false;
    return fallback;
}

int64_t JsonInt(const std::wstring& line, const wchar_t* key, int64_t fallback) {
    std::wstring raw;
    if (!JsonField(line, key, &raw)) return fallback;
    raw = Trim(raw);
    if (raw.empty()) return fallback;
    wchar_t* end = nullptr;
    long long value = std::wcstoll(raw.c_str(), &end, 10);
    if (end == raw.c_str()) return fallback;
    return static_cast<int64_t>(value);
}

uint64_t JsonUint(const std::wstring& line, const wchar_t* key, uint64_t fallback) {
    int64_t value = JsonInt(line, key, static_cast<int64_t>(fallback));
    if (value < 0) return fallback;
    return static_cast<uint64_t>(value);
}

std::wstring Utf8ToWide(const std::string& bytes) {
    std::wstring out;
    size_t i = 0;
    while (i < bytes.size()) {
        unsigned char c = static_cast<unsigned char>(bytes[i]);
        unsigned int code = 0;
        size_t extra = 0;
        if (c < 0x80) {
            code = c;
        } else if ((c & 0xE0) == 0xC0) {
            code = c & 0x1Fu;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            code = c & 0x0Fu;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            code = c & 0x07u;
            extra = 3;
        } else {
            ++i;
            continue;
        }
        if (i + extra >= bytes.size()) break;
        bool valid = true;
        for (size_t k = 1; k <= extra; ++k) {
            unsigned char cc = static_cast<unsigned char>(bytes[i + k]);
            if ((cc & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            code = (code << 6) | (cc & 0x3Fu);
        }
        if (!valid) {
            ++i;
            continue;
        }
        i += extra + 1;
        if (code <= 0xFFFF) {
            out.push_back(static_cast<wchar_t>(code));
        } else {
            code -= 0x10000;
            out.push_back(static_cast<wchar_t>(0xD800 + (code >> 10)));
            out.push_back(static_cast<wchar_t>(0xDC00 + (code & 0x3FF)));
        }
    }
    return out;
}

std::string WideToUtf8(const std::wstring& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned int code = static_cast<unsigned int>(text[i]);
        if (code >= 0xD800 && code <= 0xDBFF && i + 1 < text.size()) {
            unsigned int low = static_cast<unsigned int>(text[i + 1]);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }
        if (code < 0x80) {
            out.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (code >> 6)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else if (code < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (code >> 12)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (code >> 18)));
            out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
    }
    return out;
}

} // namespace

const wchar_t* StateName(State state) {
    switch (state) {
        case State::Pending: return L"pending";
        case State::InProgress: return L"in_progress";
        case State::Paused: return L"paused";
        case State::Completed: return L"completed";
        case State::Cancelled: return L"cancelled";
        case State::Interrupted: return L"interrupted";
        case State::Failed: return L"failed";
        default: return L"pending";
    }
}

bool ParseState(const std::wstring& name, State* out) {
    if (!out) return false;
    const std::wstring key = ToLower(Trim(name));
    if (key == L"pending") { *out = State::Pending; return true; }
    if (key == L"in_progress") { *out = State::InProgress; return true; }
    if (key == L"paused") { *out = State::Paused; return true; }
    if (key == L"completed") { *out = State::Completed; return true; }
    if (key == L"cancelled") { *out = State::Cancelled; return true; }
    if (key == L"interrupted") { *out = State::Interrupted; return true; }
    if (key == L"failed") { *out = State::Failed; return true; }
    return false;
}

double ProgressPercent(const Record& record) {
    if (record.state == State::Completed) return 100.0;
    if (record.total_bytes <= 0) return 0.0;
    double ratio = static_cast<double>(record.received_bytes) /
                   static_cast<double>(record.total_bytes);
    if (ratio < 0.0) ratio = 0.0;
    if (ratio > 1.0) ratio = 1.0;
    return ratio * 100.0;
}

std::wstring FormatBytes(int64_t bytes) {
    if (bytes < 0) bytes = 0;
    if (bytes < 1024) {
        wchar_t buf[32];
        std::swprintf(buf, std::size(buf), L"%lld B", static_cast<long long>(bytes));
        return buf;
    }
    static const wchar_t* units[] = {L"KB", L"MB", L"GB", L"TB"};
    double value = static_cast<double>(bytes) / 1024.0;
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }
    wchar_t buf[48];
    std::swprintf(buf, std::size(buf), L"%.1f %ls", value, units[unit]);
    return buf;
}

bool CanPause(const Record& record) {
    return record.state == State::InProgress || record.state == State::Pending;
}

bool CanResume(const Record& record) {
    return record.state == State::Paused || record.state == State::Interrupted;
}

bool CanCancel(const Record& record) {
    return record.state != State::Completed && record.state != State::Cancelled &&
           record.state != State::Failed;
}

bool IsSecureUrl(const std::wstring& url) {
    return ToLower(Trim(url)).compare(0, 8, L"https://") == 0;
}

void Store::Upsert(const Record& record) {
    for (Record& existing : records_) {
        if (existing.id == record.id) {
            existing = record;
            return;
        }
    }
    records_.push_back(record);
    std::sort(records_.begin(), records_.end(),
              [](const Record& a, const Record& b) { return a.id > b.id; });
}

bool Store::Remove(uint64_t id) {
    for (size_t i = 0; i < records_.size(); ++i) {
        if (records_[i].id == id) {
            records_.erase(records_.begin() + static_cast<long>(i));
            return true;
        }
    }
    return false;
}

void Store::Clear() { records_.clear(); }

const Record* Store::Find(uint64_t id) const {
    for (const Record& record : records_) {
        if (record.id == id) return &record;
    }
    return nullptr;
}

size_t Store::CountByState(State state) const {
    size_t count = 0;
    for (const Record& record : records_) {
        if (record.state == state) ++count;
    }
    return count;
}

int64_t Store::TotalReceivedBytes() const {
    int64_t total = 0;
    for (const Record& record : records_) total += record.received_bytes;
    return total;
}

std::vector<Record> Store::Records() const { return records_; }

std::wstring Store::Serialize(const Record& record) {
    std::wstring out;
    out += L"{\"id\":" + std::to_wstring(record.id);
    out += L",\"url\":\"" + JsonEscape(record.url) + L"\"";
    out += L",\"file_name\":\"" + JsonEscape(record.file_name) + L"\"";
    out += L",\"full_path\":\"" + JsonEscape(record.full_path) + L"\"";
    out += L",\"mime_type\":\"" + JsonEscape(record.mime_type) + L"\"";
    out += L",\"received_bytes\":" + std::to_wstring(record.received_bytes);
    out += L",\"total_bytes\":" + std::to_wstring(record.total_bytes);
    out += L",\"state\":\"" + std::wstring(StateName(record.state)) + L"\"";
    out += L",\"started_at\":\"" + JsonEscape(record.started_at) + L"\"";
    out += L",\"finished_at\":\"" + JsonEscape(record.finished_at) + L"\"";
    out += L",\"secure\":" + std::wstring(record.secure ? L"true" : L"false");
    out += L",\"resumable\":" + std::wstring(record.resumable ? L"true" : L"false");
    out += L"}";
    return out;
}

bool Store::Deserialize(const std::wstring& line, Record* out) {
    if (!out) return false;
    const std::wstring trimmed = Trim(line);
    if (trimmed.empty() || trimmed.front() != L'{') return false;

    Record record;
    record.id = JsonUint(trimmed, L"id", 0);
    if (record.id == 0) return false;
    JsonField(trimmed, L"url", &record.url);
    JsonField(trimmed, L"file_name", &record.file_name);
    JsonField(trimmed, L"full_path", &record.full_path);
    JsonField(trimmed, L"mime_type", &record.mime_type);
    record.received_bytes = JsonInt(trimmed, L"received_bytes", 0);
    record.total_bytes = JsonInt(trimmed, L"total_bytes", 0);
    std::wstring state;
    if (JsonField(trimmed, L"state", &state)) {
        if (!ParseState(state, &record.state)) record.state = State::Pending;
    }
    JsonField(trimmed, L"started_at", &record.started_at);
    JsonField(trimmed, L"finished_at", &record.finished_at);
    record.secure = JsonBool(trimmed, L"secure", false);
    record.resumable = JsonBool(trimmed, L"resumable", false);
    if (!record.secure) record.secure = IsSecureUrl(record.url);
    *out = record;
    return true;
}

bool Store::Save(const std::wstring& path, std::wstring* error) const {
    std::ofstream out(std::filesystem::path(path), std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = L"Could not open the download history file for writing.";
        return false;
    }
    for (const Record& record : records_) {
        const std::string bytes = WideToUtf8(Serialize(record));
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.put('\n');
    }
    if (!out) {
        if (error) *error = L"Could not write the download history file.";
        return false;
    }
    return true;
}

bool Store::Load(const std::wstring& path, std::wstring* error) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) {
        if (error) *error = L"Could not open the download history file.";
        return false;
    }
    records_.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        Record record;
        if (Deserialize(Utf8ToWide(line), &record)) {
            records_.push_back(record);
        }
    }
    std::sort(records_.begin(), records_.end(),
              [](const Record& a, const Record& b) { return a.id > b.id; });
    return true;
}

} // namespace ierb::downloads
