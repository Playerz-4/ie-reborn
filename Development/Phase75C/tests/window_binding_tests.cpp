#include <windows.h>
#include <iostream>
#include <string>
#include "runtime/EmbeddedWindowBinding.h"

static int g_fail = 0;
#define CHECK(name, cond) do { if (cond) { std::cout << "PASS: " << name << "\n"; } else { std::cout << "FAIL: " << name << "\n"; ++g_fail; } } while(0)

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  return DefWindowProcW(hwnd, msg, wp, lp);
}

static HWND CreateTestWindow() {
  HINSTANCE inst = GetModuleHandleW(nullptr);
  WNDCLASSW wc{};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.lpszClassName = L"IERebornBindingTestWindow";
  RegisterClassW(&wc); // ok if already exists
  HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"test", WS_OVERLAPPEDWINDOW,
                              0, 0, 200, 100, nullptr, nullptr, inst, nullptr);
  if (hwnd) {
    ShowWindow(hwnd, SW_HIDE);
    UpdateWindow(hwnd);
  }
  return hwnd;
}

static std::wstring CurrentExeName() {
  wchar_t buf[MAX_PATH] = {};
  DWORD len = MAX_PATH;
  if (QueryFullProcessImageNameW(GetCurrentProcess(), 0, buf, &len) && len > 0) {
    std::wstring p(buf, buf + len);
    size_t pos = p.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? p : p.substr(pos + 1);
  }
  return L"";
}

int main() {
  const DWORD selfPid = GetCurrentProcessId();
  const std::wstring selfExe = CurrentExeName();
  HWND hwnd = CreateTestWindow();
  CHECK("test window created", hwnd != nullptr && IsWindow(hwnd));

  // Valid binding (same-process window, real HWND)
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("valid hwnd+pid accepted", r.ok && r.actual_pid == selfPid && r.reason == "ok");
  }

  // Null HWND
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = nullptr;
    in.expected_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("null hwnd rejected", !r.ok && r.reason == "null_hwnd");
  }

  // PID mismatch (real HWND but wrong expected PID)
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid + 999999; // not this process
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("pid mismatch rejected", !r.ok && r.reason == "pid_mismatch" && r.actual_pid == selfPid);
  }

  // Missing expected PID
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = 0;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("missing expected pid rejected", !r.ok && r.reason == "expected_pid_missing");
  }

  // Destroyed HWND
  {
    HWND doomed = CreateTestWindow();
    CHECK("doomed window created", doomed != nullptr);
    DestroyWindow(doomed);
    // DestroyWindow for same-thread window should make IsWindow false.
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = doomed;
    in.expected_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("destroyed hwnd rejected", !r.ok && (r.reason == "not_a_window" || r.reason == "pid_unavailable" || r.reason == "pid_mismatch"));
  }

  // Bogus non-window handle value
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(0xDEADBEEF));
    in.expected_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("bogus hwnd rejected", !r.ok);
  }

  // TOCTOU: valid then destroyed before use => revalidation must fail.
  {
    HWND transient = CreateTestWindow();
    CHECK("transient window created", transient != nullptr);
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = transient;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    auto r1 = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("transient initially valid", r1.ok);
    DestroyWindow(transient);
    auto r2 = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("transient revalidation after destroy rejected", !r2.ok);
  }

  // Owner PID of a real window is current process (sanity for mismatch test meaning).
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("owner pid reported", r.actual_pid == selfPid);
  }

  // Wrong process name rejected (simulates non-IE owner process).
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = L"iexplore.exe";
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("wrong process name rejected", !r.ok && r.reason == "owner_process_name_mismatch");
  }

  // Empty required_process_name allows any process (test-only mode).
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = L"";
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("empty process name allows (test mode)", r.ok);
  }

  // Frame/content association: valid child content inside frame root (same process, test mode).
  {
    HWND frame = CreateTestWindow();
    HWND content = CreateWindowExW(0, L"IERebornBindingTestWindow", L"child", WS_CHILD | WS_VISIBLE,
                                   0, 0, 100, 50, frame, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK("frame/content windows created", frame != nullptr && content != nullptr && IsWindow(frame) && IsWindow(content));
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = content;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = frame;
    in.frame_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame/content same-process association accepted", r.ok && r.actual_pid == selfPid && r.actual_frame_pid == selfPid);
    // Stale frame association: destroy frame, revalidate content.
    DestroyWindow(frame); // destroys child too
    auto r2 = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("stale frame/content association rejected after destroy", !r2.ok);
  }

  // Frame HWND missing but frame PID provided.
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = nullptr;
    in.frame_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame hwnd missing rejected", !r.ok && r.reason == "frame_hwnd_missing");
  }

  // Frame PID missing but frame HWND provided.
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = hwnd;
    in.frame_pid = 0;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame pid missing rejected", !r.ok && r.reason == "frame_pid_missing");
  }

  // Frame PID mismatch.
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = hwnd;
    in.frame_pid = selfPid + 999999;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame pid mismatch rejected", !r.ok && r.reason == "frame_pid_mismatch");
  }

  // Frame owner process name mismatch.
  {
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = hwnd;
    in.frame_pid = selfPid;
    auto ok = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame same-process precondition ok", ok.ok);
    in.required_process_name = L"iexplore.exe";
    auto bad = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("frame owner process name mismatch rejected", !bad.ok && (bad.reason == "owner_process_name_mismatch" || bad.reason == "frame_owner_process_name_mismatch"));
  }

  // Content not in frame hierarchy (unrelated top-level windows).
  {
    HWND frameA = CreateTestWindow();
    HWND frameB = CreateTestWindow();
    CHECK("unrelated frame windows created", frameA && frameB);
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = frameB; // content points at different top-level window
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = frameA;
    in.frame_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("content not in frame hierarchy rejected", !r.ok && (r.reason == "frame_content_root_mismatch" || r.reason == "content_not_in_frame_hierarchy"));
    DestroyWindow(frameA);
    DestroyWindow(frameB);
  }

  // Destroyed frame HWND rejected.
  {
    HWND frame = CreateTestWindow();
    DestroyWindow(frame);
    phase75c::EmbeddedWindowBindingInput in;
    in.hwnd = hwnd;
    in.expected_pid = selfPid;
    in.required_process_name = selfExe;
    in.frame_hwnd = frame;
    in.frame_pid = selfPid;
    auto r = phase75c::ValidateEmbeddedContentHwnd(in);
    CHECK("destroyed frame hwnd rejected", !r.ok && r.reason == "frame_not_a_window");
  }

  if (hwnd) DestroyWindow(hwnd);
  if (g_fail == 0) { std::cout << "ALL PASS\n"; return 0; }
  std::cout << "FAILURES=" << g_fail << "\n";
  return 1;
}
