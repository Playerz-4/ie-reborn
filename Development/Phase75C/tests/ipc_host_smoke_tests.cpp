#include <windows.h>
#include <shellapi.h>
#include <iostream>
#include <string>
#include <thread>

#include "include/cef_sandbox_win.h"
#include "cef/CefRuntime.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/IpcCrypto.h"
#include "runtime/RebornCefHostRuntime.h"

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

} // namespace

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

  phase75c::RebornCefHostRuntime runtime;
  phase75c::RuntimeConfig cfg;
  cfg.exe_dir = ModuleDir();
  cfg.enable_ipc = true;
  phase75::ipc::MakePipeName(&cfg.pipe_name);
  cfg.session_key = phase75::ipc::GenerateRandomString(phase75::ipc::kSessionKeySize);
  cfg.create_initial_browser = true;
  cfg.initial_url = "about:blank";

  auto configured = runtime.Configure(cfg);
  if (!configured.ok) {
    std::cerr << "CONFIG_FAIL: " << configured.message << "\n";
    if (argv) LocalFree(argv);
    return 3;
  }

  // CEF subprocess check must happen before real work.
  phase73e::CefRuntime subprocess_runtime;
  auto lc = phase73e::MakeDefaultLifecycleConfig(cfg.exe_dir);
  std::string err;
  (void)subprocess_runtime.Configure(lc, &err);
  phase73e::LifecycleResult sub = subprocess_runtime.ExecuteSubprocessIfNeeded(sandbox_info);
  if (!sub.ok) {
    std::cerr << "SUBPROCESS_FAIL: " << sub.message << "\n";
    if (argv) LocalFree(argv);
    return 4;
  }
  if (sub.cef_exit_code >= 0) {
    if (argv) LocalFree(argv);
    return sub.cef_exit_code;
  }

  const bool smoke = HasArg(argc, argv, L"--ipc-host-smoke");
  if (!smoke) {
    std::cout << "Phase75CIpcHostSmokeTests: no-op (use --ipc-host-smoke)\n";
    if (argv) LocalFree(argv);
    return 0;
  }

  std::cout << "IPC_HOST_SMOKE_START\n";
  auto init = runtime.Initialize(sandbox_info);
  std::cout << "init_ok=" << (init.ok ? "1" : "0") << " msg=" << init.message << "\n";
  if (!init.ok) { std::cout << "IPC_HOST_SMOKE_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 10; }

  auto ipc = runtime.StartIpc();
  std::cout << "ipc_ok=" << (ipc.ok ? "1" : "0") << " msg=" << ipc.message << "\n";
  if (!ipc.ok) { runtime.Shutdown(); std::cout << "IPC_HOST_SMOKE_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 11; }

  HWND host = CreateWindowExW(0, L"STATIC", L"IERebornSmokeHost", WS_OVERLAPPEDWINDOW, 0,0,800,600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!host) { std::cout << "host_window=0\\nIPC_HOST_SMOKE_RESULT=FAIL\\n"; runtime.Shutdown(); if (argv) LocalFree(argv); return 12; }
  ShowWindow(host, SW_HIDE);
  auto browser = runtime.CreateInitialBrowser(host, RECT{0,0,800,600});
  std::cout << "browser_ok=" << (browser.ok ? "1" : "0") << " msg=" << browser.message << "\n";
  if (!browser.ok) { runtime.Shutdown(); std::cout << "IPC_HOST_SMOKE_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 12; }

  // Pump to allow browser creation.
  runtime.RunMessageLoopFor(500);
  for (int i = 0; i < 50; ++i) {
    auto inst = runtime.Manager().GetInstance(runtime.InitialBrowserId());
    if (inst && inst->browser()) break;
    runtime.RunMessageLoopFor(100);
  }
  auto inst_check = runtime.Manager().GetInstance(runtime.InitialBrowserId());
  std::cout << "browser_ready=" << ((inst_check && inst_check->browser()) ? "1" : "0") << "\\n";

  // Controlled test client (NOT genuine IE). Authenticates over named pipe and sends navigation.
  bool client_ok = false;
  std::string client_err;
  phase75::ipc::IpcClient client(runtime.PipeName(), 3000, 3000);
  if (client.Connect(runtime.Server()->ProtectedKeyForTest())) {
    // register browser instance
    phase75::ipc::IpcMessage reg;
    reg.type = phase75::ipc::MessageType::kBrowserInstance;
    reg.message_id = phase75::ipc::NewMessageId();
    reg.session_id = client.SessionId();
    reg.browser_instance_id = static_cast<uint32_t>(runtime.InitialBrowserId());
    reg.payload = "standalone";
    client.SendAsync(reg);
    // navigation request (standalone mode: ticket_id 0 => host creates ticket via router)
    phase75::ipc::IpcMessage nav;
    nav.type = phase75::ipc::MessageType::kNavigationRequest;
    nav.message_id = phase75::ipc::NewMessageId();
    nav.session_id = client.SessionId();
    nav.ticket_id = 0;
    nav.browser_instance_id = static_cast<uint32_t>(runtime.InitialBrowserId());
    nav.payload = "about:blank";
    if (client.SendAsync(nav)) {
      phase75::ipc::IpcMessage resp;
      if (client.WaitForResponse(nav.message_id, &resp, 5000)) {
        client_ok = (resp.type == phase75::ipc::MessageType::kNavigationAccepted);
        if (!client_ok) client_err = "unexpected response type";
      } else {
        client_err = "no response";
      }
    } else {
      client_err = "send failed";
    }
    client.Disconnect();
  } else {
    client_err = "client connect failed: " + client.LastConnectErrorForTest();
  }

  std::cout << "client_ok=" << (client_ok ? "1" : "0") << " err=" << client_err << "\n";
  std::cout << "router_tickets=" << runtime.Router().TicketCount() << "\n";
  std::cout << "initial_browser_id=" << runtime.InitialBrowserId() << "\n";

  runtime.RunMessageLoopFor(500);
  runtime.Shutdown();
  if (host) DestroyWindow(host);
  std::cout << "shutdown=1\n";
  std::cout << "IPC_HOST_SMOKE_RESULT=" << (client_ok ? "PASS" : "FAIL") << "\n";
  if (argv) LocalFree(argv);
  return client_ok ? 0 : 20;
}



