// IE Reborn - small portable text helpers.
//
// The application layer must not depend on Windows or on Chromium, so the few
// conversions it needs live here.  The browser build also links the Windows
// flavoured helpers from ierb_common.h; both produce the same result.

#pragma once

#include <string>
#include <vector>

namespace ierb::text {

// Converts UTF-8 bytes to UTF-16.  Invalid sequences are replaced with U+FFFD
// so that a malformed byte never truncates the string.
std::wstring Utf8ToWide(const std::string& bytes);

// Converts UTF-16 to UTF-8.  Unpaired surrogates are replaced with U+FFFD.
std::string WideToUtf8(const std::wstring& text);

// Removes leading and trailing whitespace.
std::wstring Trim(const std::wstring& text);

// Lowercases ASCII letters.
std::wstring AsciiLower(const std::wstring& text);

// Splits `text` at every occurrence of `separator`.  Empty fields are kept.
std::vector<std::wstring> Split(const std::wstring& text, wchar_t separator);

// True when `text` starts with `prefix`.
bool StartsWith(const std::wstring& text, const std::wstring& prefix);

// True when `text` ends with `suffix`.
bool EndsWith(const std::wstring& text, const std::wstring& suffix);

} // namespace ierb::text
