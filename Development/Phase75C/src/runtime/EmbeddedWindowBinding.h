#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <algorithm>
#include <cctype>

namespace phase75c {

struct EmbeddedWindowBindingInput {
  HWND hwnd = nullptr;
  DWORD expected_pid = 0;
  // Defense-in-depth: require owner process image to end with this name (case-insensitive).
  // Default is iexplore.exe. Tests may override with the current test exe name.
  std::wstring required_process_name = L"iexplore.exe";
};

struct EmbeddedWindowBindingResult {
  bool ok = false;
  std::string reason;
  DWORD actual_pid = 0;
};

// Validates that hwnd is a live window owned by expected_pid. Used before
// creating/resizing an embedded CEF child inside a genuine IE content HWND.
inline EmbeddedWindowBindingResult ValidateEmbeddedContentHwnd(const EmbeddedWindowBindingInput& in) {
  EmbeddedWindowBindingResult r;
  if (!in.hwnd) { r.reason = "null_hwnd"; return r; }
  if (!IsWindow(in.hwnd)) { r.reason = "not_a_window"; return r; }
  DWORD pid = 0;
  if (!GetWindowThreadProcessId(in.hwnd, &pid) || pid == 0) { r.reason = "pid_unavailable"; return r; }
  r.actual_pid = pid;
  if (in.expected_pid == 0) { r.reason = "expected_pid_missing"; return r; }
  if (pid != in.expected_pid) { r.reason = "pid_mismatch"; return r; }
  RECT rc{};
  if (!GetWindowRect(in.hwnd, &rc)) { r.reason = "rect_unavailable"; return r; }
  if (rc.right <= rc.left || rc.bottom <= rc.top) { r.reason = "empty_rect"; return r; }
  // Basic process-name sanity check (defense in depth; full Authenticode is agent-side).
  if (!in.required_process_name.empty()) {
    wchar_t pathBuf[MAX_PATH] = {};
    DWORD pathLen = MAX_PATH;
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc) {
      BOOL got = QueryFullProcessImageNameW(hProc, 0, pathBuf, &pathLen);
      CloseHandle(hProc);
      if (got && pathLen > 0) {
        std::wstring pstr(pathBuf, pathBuf + pathLen);
        std::wstring lower = pstr;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c){ return (wchar_t)towlower(c); });
        std::wstring req = in.required_process_name;
        std::transform(req.begin(), req.end(), req.begin(), [](wchar_t c){ return (wchar_t)towlower(c); });
        std::wstring needle = L"\\" + req;
        bool okName = (lower.size() >= needle.size() && lower.compare(lower.size()-needle.size(), needle.size(), needle) == 0);
        if (!okName) {
          // also allow exact name match
          okName = (lower == req);
        }
        if (!okName) {
          r.reason = "owner_process_name_mismatch";
          return r;
        }
      } else {
        r.reason = "owner_process_path_unavailable";
        return r;
      }
    } else {
      r.reason = "owner_process_open_failed";
      return r;
    }
  }
  r.ok = true;
  r.reason = "ok";
  return r;
}

} // namespace phase75c
