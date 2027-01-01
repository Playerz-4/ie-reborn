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
  // Optional LCIE frame association evidence from the agent. When provided,
  // host validates frame exists, frame owner is iexplore.exe, and content HWND
  // belongs to the same top-level frame hierarchy.
  HWND frame_hwnd = nullptr;
  DWORD frame_pid = 0;
};

struct EmbeddedWindowBindingResult {
  bool ok = false;
  std::string reason;
  DWORD actual_pid = 0;
  DWORD actual_frame_pid = 0;
};

inline bool ProcessImageNameMatchesPid(DWORD pid, const std::wstring& required_process_name, std::string* reason_out) {
  if (required_process_name.empty()) return true;
  wchar_t pathBuf[MAX_PATH] = {};
  DWORD pathLen = MAX_PATH;
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!hProc) { if (reason_out) *reason_out = "owner_process_open_failed"; return false; }
  BOOL got = QueryFullProcessImageNameW(hProc, 0, pathBuf, &pathLen);
  CloseHandle(hProc);
  if (!got || pathLen == 0) { if (reason_out) *reason_out = "owner_process_path_unavailable"; return false; }
  std::wstring lower(pathBuf, pathBuf + pathLen);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
  std::wstring req = required_process_name;
  std::transform(req.begin(), req.end(), req.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
  std::wstring needle = L"\\" + req;
  const bool okName = (lower.size() >= needle.size() && lower.compare(lower.size() - needle.size(), needle.size(), needle) == 0) || (lower == req);
  if (!okName) { if (reason_out) *reason_out = "owner_process_name_mismatch"; return false; }
  return true;
}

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
  std::string nameReason;
  if (!ProcessImageNameMatchesPid(pid, in.required_process_name, &nameReason)) {
    r.reason = nameReason;
    return r;
  }

  // Optional but recommended LCIE frame/content association validation.
  if (in.frame_hwnd || in.frame_pid != 0) {
    if (!in.frame_hwnd) { r.reason = "frame_hwnd_missing"; return r; }
    if (!IsWindow(in.frame_hwnd)) { r.reason = "frame_not_a_window"; return r; }
    DWORD framePid = 0;
    if (!GetWindowThreadProcessId(in.frame_hwnd, &framePid) || framePid == 0) { r.reason = "frame_pid_unavailable"; return r; }
    r.actual_frame_pid = framePid;
    if (in.frame_pid == 0) { r.reason = "frame_pid_missing"; return r; }
    if (framePid != in.frame_pid) { r.reason = "frame_pid_mismatch"; return r; }
    std::string frameNameReason;
    if (!ProcessImageNameMatchesPid(framePid, in.required_process_name, &frameNameReason)) {
      r.reason = (frameNameReason == "owner_process_name_mismatch") ? "frame_owner_process_name_mismatch" : ("frame_" + frameNameReason);
      return r;
    }
    HWND contentRoot = GetAncestor(in.hwnd, GA_ROOT);
    HWND frameRoot = GetAncestor(in.frame_hwnd, GA_ROOT);
    if (!contentRoot || !frameRoot) { r.reason = "frame_root_unavailable"; return r; }
    if (contentRoot != frameRoot) { r.reason = "frame_content_root_mismatch"; return r; }
    DWORD rootPid = 0;
    if (!GetWindowThreadProcessId(frameRoot, &rootPid) || rootPid != framePid) {
      r.reason = "frame_root_owner_mismatch";
      return r;
    }
    // Content HWND must be the frame root itself or a descendant within that frame hierarchy.
    if (in.hwnd != frameRoot && !IsChild(frameRoot, in.hwnd)) {
      r.reason = "content_not_in_frame_hierarchy";
      return r;
    }
  }

  r.ok = true;
  r.reason = "ok";
  return r;
}

} // namespace phase75c
