#include <windows.h>
#include <shellapi.h>
#include <iostream>
#include <string>
#include "include/cef_sandbox_win.h"
#include "include/cef_app.h"
#include "cef/CefRuntime.h"
#include "runtime/RebornCefHostRuntime.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcCrypto.h"
#include "host/StandaloneBrowserWindow.h"
#include "runtime/Level2Evidence.h"

namespace {
std::wstring ModuleDir() {
  wchar_t buf[MAX_PATH] = {};
  DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return L".";
  std::wstring p(buf, buf + len);
  size_t pos = p.find_last_of(L"\\/");
  return (pos == std::wstring::npos) ? L"." : p.substr(0, pos);
}
bool HasArg(int argc, wchar_t** argv, const wchar_t* name) {
  for (int i = 1; i < argc; ++i) if (argv[i] && std::wcscmp(argv[i], name) == 0) return true;
  return false;
}
std::wstring ArgValue(int argc, wchar_t** argv, const wchar_t* name) {
  for (int i = 1; i + 1 < argc; ++i) {
    if (argv[i] && std::wcscmp(argv[i], name) == 0 && argv[i + 1]) return argv[i + 1];
  }
  return L"";
}
}

extern "C" CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE hInstance,
                                               LPTSTR /*lpCmdLine*/,
                                               int nCmdShow,
                                               void* sandbox_info,
                                               cef_version_info_t* /*version_info*/) {
  // CEF bootstrap contract: subprocess dispatch must happen before any other
  // application logic.
  if (!sandbox_info) {
    return 2;
  }
  phase73e::LifecycleResult early = phase73e::CefRuntime::EarlyExecuteSubprocessIfNeeded(sandbox_info);
  if (!early.ok) {
    std::cerr << "SUBPROCESS_FAIL: " << early.message << "\n";
    return 4;
  }
  if (early.cef_exit_code >= 0) {
    phase73e::CefRuntime::EmitEarlySubprocessDiag("SUBPROCESS_LIFECYCLE_RETURN", early.cef_exit_code);
    return early.cef_exit_code;
  }

  // Browser process only below.
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  phase75c::RebornCefHostRuntime runtime;
  phase75c::RuntimeConfig cfg;
  cfg.exe_dir = ModuleDir();
  cfg.enable_ipc = true;
  (void)phase75::ipc::MakePipeName(&cfg.pipe_name);
  cfg.session_key = phase75::ipc::GenerateRandomString(phase75::ipc::kSessionKeySize);
  cfg.embedded_host_mode = HasArg(argc, argv, L"--embedded-host");
  cfg.create_initial_browser = !cfg.embedded_host_mode;
  cfg.initial_url = "about:blank";

  auto configured = runtime.Configure(cfg);
  if (!configured.ok) { std::cerr << "CONFIG_FAIL: " << configured.message << "\n"; if (argv) LocalFree(argv); return 3; }

  // Record subprocess-check state on the runtime instance (no second CefExecuteProcess).
  phase73e::LifecycleResult sub = runtime.ExecuteSubprocessIfNeeded(sandbox_info);
  if (!sub.ok) { std::cerr << "SUBPROCESS_FAIL: " << sub.message << "\n"; if (argv) LocalFree(argv); return 4; }
  if (sub.cef_exit_code >= 0) { if (argv) LocalFree(argv); return sub.cef_exit_code; }

  if (HasArg(argc, argv, L"--print-config")) {
    std::cout << "pipe=" << cfg.pipe_name << "\n";
    std::cout << "sandbox=1\n";
    if (argv) LocalFree(argv);
    return 0;
  }

  auto init = runtime.Initialize(sandbox_info);
  if (!init.ok) { std::cerr << "INIT_FAIL: " << init.message << "\n"; if (argv) LocalFree(argv); return 10; }
  auto ipc = runtime.StartIpc();
  if (!ipc.ok) { std::cerr << "IPC_FAIL: " << ipc.message << "\n"; runtime.Shutdown(); if (argv) LocalFree(argv); return 11; }

  const bool embeddedHost = HasArg(argc, argv, L"--embedded-host");

  phase75c::StandaloneBrowserWindow window;
  if (!embeddedHost) {
    if (!window.Create(hInstance, nCmdShow, L"IE Reborn (Phase 7.5.3C)")) {
      runtime.Shutdown();
      if (argv) LocalFree(argv);
      return 12;
    }
    RECT rc = window.ContentRect();
    auto browser = runtime.CreateInitialBrowser(window.Hwnd(), rc);
    if (!browser.ok) { std::cerr << "BROWSER_FAIL: " << browser.message << "\n"; window.Destroy(); runtime.Shutdown(); if (argv) LocalFree(argv); return 13; }
    window.SetBrowserManager(&runtime.Manager(), runtime.InitialBrowserId());
    window.Show(nCmdShow);
  }

  std::cerr << "[PHASE75C_DIAG] HOST_READY pid=" << GetCurrentProcessId()
            << " initial_manager_instance_id=" << runtime.InitialBrowserId()
            << " sandbox=1 ipc=1 embedded=" << (embeddedHost ? 1 : 0) << std::endl;
  {
    phase75c::level2_evidence::Level2Correlation c;
    c.manager_instance_id = runtime.InitialBrowserId();
    phase75c::level2_evidence::EmitHostEvent("HOST_READY", c, std::string("sandbox=1 ipc=1 embedded=") + (embeddedHost ? "1" : "0"));
  }

  HANDLE shutdownEvent = nullptr;
  std::wstring shutdownEventName = ArgValue(argc, argv, L"--shutdown-event");
  if (!shutdownEventName.empty()) {
    shutdownEvent = OpenEventW(SYNCHRONIZE, FALSE, shutdownEventName.c_str());
    if (!shutdownEvent) {
      shutdownEvent = CreateEventW(nullptr, TRUE, FALSE, shutdownEventName.c_str());
    }
  }

  // Message loop: pump CEF work + Win32 messages.
  MSG msg;
  bool running = true;
  while (running) {
    CefDoMessageLoopWork();
    runtime.PumpUiThreadWork();
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) { running = false; break; }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    if (!embeddedHost && !window.IsOpen()) running = false;
    if (shutdownEvent && WaitForSingleObject(shutdownEvent, 0) == WAIT_OBJECT_0) {
      running = false;
    }
    Sleep(10);
  }

  if (shutdownEvent) CloseHandle(shutdownEvent);
  if (!embeddedHost) window.Destroy();
  runtime.Shutdown();
  if (argv) LocalFree(argv);
  return 0;
}





