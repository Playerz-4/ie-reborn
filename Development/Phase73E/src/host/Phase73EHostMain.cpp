#include <windows.h>
#include <shellapi.h>

#include <iostream>
#include <string>
#include <vector>

#include "include/cef_app.h"
#include "include/cef_version.h"
#include "include/cef_sandbox_win.h"

#include "cef/CefLifecycleManager.h"
#include "cef/CefRuntime.h"
#include "host/BrowserSmokeTest.h"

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
  for (int i = 1; i < argc; ++i) {
    if (argv[i] && std::wcscmp(argv[i], name) == 0) return true;
  }
  return false;
}

void PrintUsage() {
  std::cout << "Phase73EHost (Phase 7.3E lifecycle/browser host)\n";
  std::cout << "  --lifecycle-smoke   Configure+Initialize+Shutdown CEF (no browser, no navigation)\n";
  std::cout << "  --browser-smoke     Real browser creation smoke test (host HWND, controlled page, no external nav)\n";
  std::cout << "  --print-config      Print default lifecycle config and exit\n";
  std::cout << "  --help              Show this help\n";
}

void PrintConfig(const phase73e::LifecycleConfig& cfg) {
  auto w2u = [](const std::wstring& w) -> std::string {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
    return out;
  };
  std::cout << "subprocess_path=" << w2u(cfg.subprocess_path) << "\n";
  std::cout << "cache_path=" << w2u(cfg.cache_path) << "\n";
  std::cout << "root_cache_path=" << w2u(cfg.root_cache_path) << "\n";
  std::cout << "log_file=" << w2u(cfg.log_file) << "\n";
  std::cout << "locales_dir_path=" << w2u(cfg.locales_dir_path) << "\n";
  std::cout << "resources_dir_path=" << w2u(cfg.resources_dir_path) << "\n";
  std::cout << "enable_logging=" << (cfg.enable_logging ? "1" : "0") << "\n";
  std::cout << "sandbox_enabled=" << (cfg.sandbox_enabled ? "1" : "0") << "\n";
}

}  // namespace

// Bootstrap DLL entry point (CEF_USE_BOOTSTRAP model, like C2).
// sandbox_info is provided by bootstrap.exe; do NOT disable sandbox.
extern "C" CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE /*hInstance*/,
                                               LPTSTR /*lpCmdLine*/,
                                               int /*nCmdShow*/,
                                               void* sandbox_info,
                                               cef_version_info_t* /*version_info*/) {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  if (!sandbox_info) {
    std::cerr << "ERROR: sandbox_info is null (sandbox required)\n";
    if (argv) LocalFree(argv);
    return 2;
  }

  phase73e::CefRuntime runtime;
  phase73e::LifecycleConfig config = phase73e::MakeDefaultLifecycleConfig(ModuleDir());

  std::string err;
  if (!runtime.Configure(config, &err)) {
    std::cerr << "ERROR: configure failed: " << err << "\n";
    if (argv) LocalFree(argv);
    return 3;
  }

  phase73e::LifecycleResult sub = runtime.ExecuteSubprocessIfNeeded(sandbox_info);
  if (!sub.ok) {
    std::cerr << "ERROR: subprocess check failed: " << sub.message << "\n";
    if (argv) LocalFree(argv);
    return 4;
  }
  if (sub.cef_exit_code >= 0) {
    // This is a CEF subprocess. Exit with CEF's code.
    if (argv) LocalFree(argv);
    return sub.cef_exit_code;
  }

  if (HasArg(argc, argv, L"--help")) {
    PrintUsage();
    if (argv) LocalFree(argv);
    return 0;
  }

  if (HasArg(argc, argv, L"--print-config")) {
    PrintConfig(config);
    std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";
    if (argv) LocalFree(argv);
    return 0;
  }

  const bool lifecycle_smoke = HasArg(argc, argv, L"--lifecycle-smoke");
  const bool browser_smoke = HasArg(argc, argv, L"--browser-smoke");
  if (!lifecycle_smoke && !browser_smoke) {
    std::cout << "Phase73EHost: no-op. Use --lifecycle-smoke or --browser-smoke.\n";
    std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";
    if (argv) LocalFree(argv);
    return 0;
  }

  std::cout << (browser_smoke ? "BROWSER_SMOKE_START\n" : "LIFECYCLE_SMOKE_START\n");
  std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";

  phase73e::LifecycleResult init = runtime.Initialize(sandbox_info);
  std::cout << "init_ok=" << (init.ok ? "1" : "0") << "\n";
  std::cout << "init_message=" << init.message << "\n";
  std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";
  if (!init.ok) {
    std::cout << (browser_smoke ? "BROWSER_SMOKE_RESULT=FAIL\n" : "LIFECYCLE_SMOKE_RESULT=FAIL\n");
    if (argv) LocalFree(argv);
    return 10;
  }

  if (browser_smoke) {
    phase73e::BrowserSmokeResult smoke = phase73e::RunBrowserSmokeTest();
    std::cout << "browser_smoke_ok=" << (smoke.ok ? "1" : "0") << "\n";
    std::cout << "browser_smoke_message=" << smoke.message << "\n";
    if (!smoke.ok) {
      // Best-effort shutdown after failure (no browser should remain; manager closes on failure paths).
      phase73e::LifecycleResult shutdown = runtime.Shutdown();
      std::cout << "shutdown_ok=" << (shutdown.ok ? "1" : "0") << "\n";
      std::cout << "shutdown_message=" << shutdown.message << "\n";
      std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";
      std::cout << "BROWSER_SMOKE_RESULT=FAIL\n";
      if (argv) LocalFree(argv);
      return 12;
    }
  }

  phase73e::LifecycleResult shutdown = runtime.Shutdown();
  std::cout << "shutdown_ok=" << (shutdown.ok ? "1" : "0") << "\n";
  std::cout << "shutdown_message=" << shutdown.message << "\n";
  std::cout << "state=" << phase73e::LifecycleStateName(runtime.state()) << "\n";
  if (!shutdown.ok) {
    std::cout << (browser_smoke ? "BROWSER_SMOKE_RESULT=FAIL\n" : "LIFECYCLE_SMOKE_RESULT=FAIL\n");
    if (argv) LocalFree(argv);
    return 11;
  }

  std::cout << (browser_smoke ? "BROWSER_SMOKE_RESULT=PASS\n" : "LIFECYCLE_SMOKE_RESULT=PASS\n");
  if (argv) LocalFree(argv);
  return 0;
}
