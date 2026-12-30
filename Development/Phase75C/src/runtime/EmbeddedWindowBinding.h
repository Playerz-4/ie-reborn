#pragma once
#include <windows.h>
#include <cstdint>
#include <string>

namespace phase75c {

struct EmbeddedWindowBindingInput {
  HWND hwnd = nullptr;
  DWORD expected_pid = 0;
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
  r.ok = true;
  r.reason = "ok";
  return r;
}

} // namespace phase75c
