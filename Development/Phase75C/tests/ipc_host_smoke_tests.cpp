#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "include/cef_sandbox_win.h"
#include "include/cef_app.h"
#include "cef/CefRuntime.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/IpcCrypto.h"
#include "runtime/RebornCefHostRuntime.h"
#include "router/NavigationIpcContract.h"

namespace {

std::ofstream g_diag;
void Diag(const std::string& msg) {
  std::cerr << "[PHASE75C_DIAG] " << msg << std::endl;
  std::cout << "[PHASE75C_DIAG] " << msg << std::endl;
  if (g_diag.is_open()) { g_diag << msg << std::endl; g_diag.flush(); }
}
LONG WINAPI CrashFilter(EXCEPTION_POINTERS* info) {
  DWORD code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
  char buf[128] = {};
  std::snprintf(buf, sizeof(buf), "CRASH_EXCEPTION_CODE=0x%08lX", static_cast<unsigned long>(code));
  Diag(buf);
  return EXCEPTION_EXECUTE_HANDLER;
}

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

struct TestCtx {
  int fail = 0;
  void Check(const char* name, bool cond, const std::string& detail = "") {
    if (cond) {
      std::cout << "PASS: " << name << "\n";
    } else {
      std::cout << "FAIL: " << name;
      if (!detail.empty()) std::cout << " detail=" << detail;
      std::cout << "\n";
      ++fail;
    }
  }
};

phase75::ipc::IpcMessage MakeNavReq(uint32_t browser_id, uint64_t ticket_id, const std::string& url, uint64_t session_id = 1) {
  phase75::ipc::IpcMessage msg;
  msg.type = phase75::ipc::MessageType::kNavigationRequest;
  msg.message_id = phase75::ipc::NewMessageId();
  msg.session_id = session_id;
  msg.ticket_id = ticket_id;
  msg.browser_instance_id = browser_id;
  msg.payload = url;
  return msg;
}

bool IsAccepted(const std::optional<phase75::ipc::IpcMessage>& r) {
  return r.has_value() && r->type == phase75::ipc::MessageType::kNavigationAccepted;
}
bool IsRejected(const std::optional<phase75::ipc::IpcMessage>& r) {
  return r.has_value() && r->type == phase75::ipc::MessageType::kNavigationRejected;
}
std::string ReplyStatus(const std::optional<phase75::ipc::IpcMessage>& r) {
  if (!r.has_value()) return "<none>";
  phase75::NavigationIpcMessage c;
  if (phase75::ipc::DecodeNavigationPayload(r->payload, &c)) return c.status + "|" + c.error;
  return "<bad-payload>";
}

void CompleteAllRouterTickets(phase75::NavigationRouter& router) {
  for (uint64_t id = 1; id < 200000; ++id) {
    auto t = router.Get(id);
    if (!t.has_value()) continue;
    if (t->state == phase75::TicketState::kRouted || t->state == phase75::TicketState::kCreated) {
      (void)router.Complete(id);
    }
  }
}

int RunRuntimeRegression(phase75c::RebornCefHostRuntime& runtime) {
  TestCtx t;
  std::cout << "RUNTIME_REGRESSION_START\n";
  runtime.Router().SetDuplicateWindowMs(0);

  // Ensure initial browser exists and is ready.
  runtime.RunMessageLoopFor(500);
  for (int i = 0; i < 50; ++i) {
    auto inst = runtime.Manager().GetInstance(runtime.InitialBrowserId());
    if (inst && inst->browser()) break;
    runtime.RunMessageLoopFor(100);
  }
  auto inst0 = runtime.Manager().GetInstance(runtime.InitialBrowserId());
  t.Check("initial browser ready", inst0 && inst0->browser());

  const uint32_t browser_id = static_cast<uint32_t>(runtime.InitialBrowserId());

  // --- External provenance: client ticket_id is correlation only, never router-existence provenance ---
  runtime.SetTicketProvenanceForTest(phase75c::TicketProvenanceMode::kExternalAgentCorrelation);
  std::optional<phase75::ipc::IpcMessage> r1;
  auto s1 = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 111, "about:blank", 100), 100, &r1);
  t.Check("external first request accepted", s1.ok && IsAccepted(r1), ReplyStatus(r1));
  size_t tickets_after_first = runtime.Router().TicketCount();
  CompleteAllRouterTickets(runtime.Router());

  // Pass a router-existing ticket id as client correlation id in external mode.
  // It must NOT be treated as existing internal ticket; host creates a new router ticket.
  uint64_t existing_router_ticket = 0;
  // find any existing ticket id
  for (uint64_t cand = 1; cand < 100000; ++cand) { if (runtime.Router().Get(cand).has_value()) { existing_router_ticket = cand; break; } }
  t.Check("router has existing ticket from first request", existing_router_ticket != 0);
  std::optional<phase75::ipc::IpcMessage> r2;
  auto s2 = runtime.HandleNavigationRequest(MakeNavReq(browser_id, existing_router_ticket, "about:blank", 100), 100, &r2);
  t.Check("external mode does not treat router-existing ticket as internal provenance (accepted as correlation)", s2.ok && IsAccepted(r2), ReplyStatus(r2));
  t.Check("external mode created new host router ticket", runtime.Router().TicketCount() >= tickets_after_first + 1);
  t.Check("external ack preserves client correlation ticket id", r2.has_value() && r2->ticket_id == existing_router_ticket);
  CompleteAllRouterTickets(runtime.Router());

  // --- Duplicate reservation (same session/browser/client ticket) ---
  std::optional<phase75::ipc::IpcMessage> dup;
  auto sdup = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 111, "about:blank", 100), 100, &dup);
  t.Check("duplicate correlation rejected", sdup.ok && IsRejected(dup), ReplyStatus(dup));

  // --- Concurrent duplicate reservation ---
  CompleteAllRouterTickets(runtime.Router());
  {
    std::atomic<int> accepted_count{0};
    std::atomic<int> rejected_count{0};
    std::atomic<int> done{0};
    auto worker = [&](int /*i*/) {
      std::optional<phase75::ipc::IpcMessage> rr;
      auto st = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 777, "about:blank", 200), 200, &rr);
      if (st.ok && IsAccepted(rr)) accepted_count++;
      else if (st.ok && IsRejected(rr)) rejected_count++;
      done++;
    };
    std::thread t1(worker, 1);
    std::thread t2(worker, 2);
    while (done.load() < 2) { CefDoMessageLoopWork(); runtime.PumpUiThreadWork(); Sleep(10); }
    t1.join(); t2.join();
    t.Check("concurrent duplicate: exactly one accepted", accepted_count.load() == 1, "accepted=" + std::to_string(accepted_count.load()) + " rejected=" + std::to_string(rejected_count.load()));
    t.Check("concurrent duplicate: one rejected", rejected_count.load() == 1);
  }
  CompleteAllRouterTickets(runtime.Router());

  // --- Mapping isolation / session ownership ---
  std::optional<phase75::ipc::IpcMessage> r_other;
  auto s_other = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 222, "about:blank", 999), 999, &r_other);
  t.Check("browser mapping/session ownership blocks other session", s_other.ok && IsRejected(r_other), ReplyStatus(r_other));

  // --- Session close cleanup (no stale cross-session reuse) ---
  runtime.OnSessionClosed(999, phase75::ipc::ProcessIdentity{});
  std::optional<phase75::ipc::IpcMessage> r_after_close;
  // New session 1000 should not be blocked by stale session 999 state for a different external browser id.
  // Use a fresh external browser id that maps to initial browser (first-map rule may not apply now), so expect either accept or a clean rejection.
  auto s_after_close = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 333, "about:blankfter-close", 1000), 1000, &r_after_close);
  // browser_id was previously bound to session 100 in this runtime; session 1000 should be rejected for same browser (ownership).
  t.Check("session ownership remains explicit after unrelated session close", s_after_close.ok && IsRejected(r_after_close), ReplyStatus(r_after_close));

  // --- Create-readiness / async mapping for NEW external browser id ---
  // Use a different external browser id so runtime creates a new CEF browser (async). The request should be accepted/queued.
  std::optional<phase75::ipc::IpcMessage> r_new;
  const uint32_t new_ext_browser = browser_id + 1000;
  auto s_new = runtime.HandleNavigationRequest(MakeNavReq(new_ext_browser, 444, "about:blank", 100), 100, &r_new);
  t.Check("new external browser mapping request accepted (queued or executed)", s_new.ok && IsAccepted(r_new), ReplyStatus(r_new));
  // Pump to allow async browser creation and pending nav drain.
  runtime.RunMessageLoopFor(1500);
  auto mapped = false;
  {
    // There is no public accessor for mapping; infer from manager count and no crash + ticket exists.
    mapped = runtime.Manager().Count() >= 2;
  }
  t.Check("new CEF browser created for new external browser id", mapped, "manager_count=" + std::to_string(runtime.Manager().Count()));

  // --- Failure case: no host window for creation ---
  {
    // Simulate missing host window by using a new runtime config on same object is unsafe; instead test via direct call path expectation.
    // We create a temporary runtime object without CEF init? Can't. So test invalid URL rejection as failure path.
    std::optional<phase75::ipc::IpcMessage> rbad;
    auto sbad = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 555, "javascript:alert(1)", 100), 100, &rbad);
    t.Check("invalid URL rejected (failure path)", sbad.ok && IsRejected(rbad), ReplyStatus(rbad));
  }

  // --- Internal/BHO compatibility path (explicit provenance by session ownership, not router existence alone) ---
  CompleteAllRouterTickets(runtime.Router());
  runtime.SetTicketProvenanceForTest(phase75c::TicketProvenanceMode::kInternalBho);
  // Create an internal router ticket (as BHO would) and then present it.
  phase75::NavigationEvent ev;
  ev.browser_instance = browser_id;
  ev.url = "about:blank";
  ev.is_top_level = true;
  ev.tick_ms = GetTickCount64();
  auto dec = runtime.Router().HandleBeforeNavigate2(ev);
  t.Check("internal mode setup: router ticket created", dec.decision == phase75::RouteDecision::kCancelAndRouteToCef && dec.ticket_id != 0);
  if (dec.ticket_id != 0) {
    // Present existing ticket from owning session (session 100 owns browser_id).
    std::optional<phase75::ipc::IpcMessage> rint;
    auto sint = runtime.HandleNavigationRequest(MakeNavReq(browser_id, dec.ticket_id, "about:blank", 100), 100, &rint);
    t.Check("internal mode accepts existing router ticket for owning session", sint.ok && IsAccepted(rint), ReplyStatus(rint));

    // Different session cannot hijack same existing ticket id.
    phase75::NavigationEvent ev2 = ev;
    ev2.url = "about:blank";
    auto dec2 = runtime.Router().HandleBeforeNavigate2(ev2);
    t.Check("internal mode setup: second router ticket created", dec2.ticket_id != 0);
    if (dec2.ticket_id != 0) {
      std::optional<phase75::ipc::IpcMessage> rint2;
      // session 2000 does not own browser_id; should be rejected by browser ownership first.
      auto sint2 = runtime.HandleNavigationRequest(MakeNavReq(browser_id, dec2.ticket_id, "about:blank", 2000), 2000, &rint2);
      t.Check("internal mode rejects different-session hijack", sint2.ok && IsRejected(rint2), ReplyStatus(rint2));
    }
  }

  // --- UI-thread dispatch from worker thread ---
  {
    std::atomic<bool> worker_done{false};
    std::atomic<bool> worker_ok{false};
    std::atomic<bool> worker_accepted{false};
    std::thread worker([&]() {
      std::optional<phase75::ipc::IpcMessage> rr;
      runtime.SetTicketProvenanceForTest(phase75c::TicketProvenanceMode::kExternalAgentCorrelation);
      auto st = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 888, "about:blank", 100), 100, &rr);
      worker_ok.store(st.ok);
      worker_accepted.store(IsAccepted(rr));
      worker_done.store(true);
    });
    while (!worker_done.load()) { CefDoMessageLoopWork(); runtime.PumpUiThreadWork(); Sleep(10); }
    worker.join();
    t.Check("UI-thread dispatch from worker thread returns ok", worker_ok.load());
    t.Check("UI-thread dispatch from worker thread accepted", worker_accepted.load());
  }

  // --- Session close cleans reserved/seen for session ---
  {
    runtime.SetTicketProvenanceForTest(phase75c::TicketProvenanceMode::kExternalAgentCorrelation);
    const uint64_t sid = 3000;
    const uint32_t ext = browser_id + 2000;
    std::optional<phase75::ipc::IpcMessage> rr1;
    auto st1 = runtime.HandleNavigationRequest(MakeNavReq(ext, 1, "about:blank", sid), sid, &rr1);
    t.Check("session-close setup accepted", st1.ok && IsAccepted(rr1), ReplyStatus(rr1));
    runtime.OnSessionClosed(sid, phase75::ipc::ProcessIdentity{});
    // After close, mapping should not be reusable by different session as stale owner; different session uses different ext id to avoid old mapping.
    std::optional<phase75::ipc::IpcMessage> rr2;
    auto st2 = runtime.HandleNavigationRequest(MakeNavReq(browser_id + 3000, 2, "about:blank", 3001), 3001, &rr2);
    t.Check("after session close, unrelated new session can proceed (no stale global block)", st2.ok && IsAccepted(rr2), ReplyStatus(rr2));
  }

  std::cout << "RUNTIME_REGRESSION_FAILURES=" << t.fail << "\n";
  std::cout << "RUNTIME_REGRESSION_RESULT=" << (t.fail == 0 ? "PASS" : "FAIL") << "\n";
  return t.fail == 0 ? 0 : 1;
}

int RunIpcHostSmoke(phase75c::RebornCefHostRuntime& runtime) {
  std::cout << "IPC_HOST_SMOKE_START\n";
  HWND host = CreateWindowExW(0, L"STATIC", L"IERebornSmokeHost", WS_OVERLAPPEDWINDOW, 0,0,800,600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!host) { std::cout << "host_window=0\nIPC_HOST_SMOKE_RESULT=FAIL\n"; return 12; }
  ShowWindow(host, SW_HIDE);
  auto browser = runtime.CreateInitialBrowser(host, RECT{0,0,800,600});
  std::cout << "browser_ok=" << (browser.ok ? "1" : "0") << " msg=" << browser.message << "\n";
  if (!browser.ok) { DestroyWindow(host); std::cout << "IPC_HOST_SMOKE_RESULT=FAIL\n"; return 12; }

  runtime.RunMessageLoopFor(500);
  for (int i = 0; i < 50; ++i) {
    auto inst = runtime.Manager().GetInstance(runtime.InitialBrowserId());
    if (inst && inst->browser()) break;
    runtime.RunMessageLoopFor(100);
  }
  auto inst_check = runtime.Manager().GetInstance(runtime.InitialBrowserId());
  std::cout << "browser_ready=" << ((inst_check && inst_check->browser()) ? "1" : "0") << "\n";

  bool client_ok = false;
  std::string client_err;
  phase75::ipc::IpcClient client(runtime.PipeName(), 3000, 3000);
  if (client.Connect(runtime.Server()->ProtectedKeyForTest())) {
    std::cout << "client_connected=1 session_id=" << client.SessionId() << "\n";
    phase75::ipc::IpcMessage reg;
    reg.type = phase75::ipc::MessageType::kBrowserInstance;
    reg.message_id = phase75::ipc::NewMessageId();
    reg.session_id = client.SessionId();
    reg.browser_instance_id = static_cast<uint32_t>(runtime.InitialBrowserId());
    reg.payload = "standalone";
    const bool reg_sent = client.SendAsync(reg);
    std::cout << "reg_sent=" << (reg_sent ? "1" : "0") << " connected=" << (client.IsConnected() ? "1" : "0") << "\n";
    phase75::ipc::IpcMessage nav;
    nav.type = phase75::ipc::MessageType::kNavigationRequest;
    nav.message_id = phase75::ipc::NewMessageId();
    nav.session_id = client.SessionId();
    nav.ticket_id = 99001; // non-zero client correlation ticket (required by protocol validation)
    nav.browser_instance_id = static_cast<uint32_t>(runtime.InitialBrowserId());
    nav.payload = "about:blank";
    std::string nav_validate;
    const bool nav_valid = phase75::ipc::ValidateMessage(nav, &nav_validate);
    std::cout << "nav_valid=" << (nav_valid ? "1" : "0") << " nav_validate=" << nav_validate << "\n";
    if (client.SendAsync(nav)) {
      phase75::ipc::IpcMessage resp;
      if (client.WaitForResponse(nav.message_id, &resp, 5000)) {
        client_ok = (resp.type == phase75::ipc::MessageType::kNavigationAccepted);
        if (!client_ok) client_err = "unexpected response type=" + std::to_string(static_cast<int>(resp.type));
      } else {
        client_err = "no response (connected=" + std::string(client.IsConnected() ? "1" : "0") + ")";
      }
    } else {
      client_err = "send failed (connected=" + std::string(client.IsConnected() ? "1" : "0") +
                    " session=" + std::to_string(client.SessionId()) +
                    " msg_session=" + std::to_string(nav.session_id) + ")";
    }
    client.Disconnect();
  } else {
    client_err = "client connect failed: " + client.LastConnectErrorForTest();
  }

  std::cout << "client_ok=" << (client_ok ? "1" : "0") << " err=" << client_err << "\n";
  std::cout << "server_last_error=" << (runtime.Server() ? runtime.Server()->LastErrorForTest() : "<no-server>") << "\n";
  std::cout << "router_tickets=" << runtime.Router().TicketCount() << "\n";
  std::cout << "initial_browser_id=" << runtime.InitialBrowserId() << "\n";
  runtime.RunMessageLoopFor(500);
  if (host) DestroyWindow(host);
  std::cout << "IPC_HOST_SMOKE_RESULT=" << (client_ok ? "PASS" : "FAIL") << "\n";
  return client_ok ? 0 : 20;
}

} // namespace

extern "C" CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE /*hInstance*/,
                                               LPTSTR /*lpCmdLine*/,
                                               int /*nCmdShow*/,
                                               void* sandbox_info,
                                               cef_version_info_t* /*version_info*/) {
  // CEF bootstrap contract: subprocess dispatch must happen before any other
  // application logic. Sandboxed subprocesses may crash if pre-dispatch work
  // (crypto/RNG/IPC config/object graphs) runs before CefExecuteProcess.
  if (!sandbox_info) {
    return 2;
  }
  phase73e::LifecycleResult early = phase73e::CefRuntime::EarlyExecuteSubprocessIfNeeded(sandbox_info);
  if (!early.ok) {
    std::cerr << "[PHASE75C_DIAG] SUBPROCESS_EARLY_FAIL msg=" << early.message << std::endl;
    return 4;
  }
  if (early.cef_exit_code >= 0) {
    return early.cef_exit_code;
  }

  // Browser process only below.
  SetUnhandledExceptionFilter(CrashFilter);
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::wstring diag_path = ModuleDir() + L"\\phase75c-runtime-diag.txt";
  g_diag.open(diag_path, std::ios::out | std::ios::app);
  Diag("RUNWINMAIN_START arch=" + std::string(sizeof(void*) == 8 ? "x64" : "x86"));
  Diag(std::string("sandbox_info=") + (sandbox_info ? "present" : "null"));

  const bool smoke = HasArg(argc, argv, L"--ipc-host-smoke");
  const bool regress = HasArg(argc, argv, L"--runtime-regression");
  const bool dispatch_probe = HasArg(argc, argv, L"--subprocess-dispatch-probe");
  if (!smoke && !regress && !dispatch_probe) {
    std::cerr << "Usage: Phase75CIpcHostSmokeTests.exe --runtime-regression | --ipc-host-smoke | --subprocess-dispatch-probe\n";
    if (argv) LocalFree(argv);
    return 2;
  }
  if (dispatch_probe) {
    // EarlyExecuteSubprocessIfNeeded() already ran above and returned browser-process.
    // This probe confirms browser-process dispatch path through real bootstrap DLL entry.
    std::cout << "SUBPROCESS_DISPATCH_PROBE=browser_process" << std::endl;
    std::cout << "SUBPROCESS_DISPATCH_RESULT=PASS" << std::endl;
    Diag("SUBPROCESS_DISPATCH_PROBE browser_process ok");
    if (g_diag.is_open()) g_diag.close();
    if (argv) LocalFree(argv);
    return 0;
  }

  phase75c::RebornCefHostRuntime runtime;
  phase75c::RuntimeConfig cfg;
  cfg.exe_dir = ModuleDir();
  cfg.enable_ipc = true;
  phase75::ipc::MakePipeName(&cfg.pipe_name);
  cfg.session_key = phase75::ipc::GenerateRandomString(phase75::ipc::kSessionKeySize);
  cfg.create_initial_browser = true;
  cfg.initial_url = "about:blank";
  wchar_t tmp[MAX_PATH] = {};
  GetTempPathW(MAX_PATH, tmp);
  cfg.cache_root_override = std::wstring(tmp) + L"IEReborn-Phase75C-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
  Diag(std::string("cache_root_override=") + std::string(cfg.cache_root_override.begin(), cfg.cache_root_override.end()));

  Diag("CONFIGURE_BEGIN");
  auto configured = runtime.Configure(cfg);
  Diag(std::string("CONFIGURE_DONE ok=") + (configured.ok ? "1" : "0") + " msg=" + configured.message);
  if (!configured.ok) {
    std::cerr << "CONFIG_FAIL: " << configured.message << "\n";
    if (argv) LocalFree(argv);
    return 3;
  }
  // Subprocess dispatch already handled by EarlyExecuteSubprocessIfNeeded() above.
  // Mark the runtime instance as having passed the subprocess check for this
  // browser process so Initialize() can proceed.
  phase73e::LifecycleResult sub = runtime.ExecuteSubprocessIfNeeded(sandbox_info);
  Diag(std::string("SUBPROCESS_CHECK_DONE ok=") + (sub.ok ? "1" : "0") + " exit_code=" + std::to_string(sub.cef_exit_code) + " msg=" + sub.message);
  if (!sub.ok) {
    std::cerr << "SUBPROCESS_FAIL: " << sub.message << "\n";
    if (argv) LocalFree(argv);
    return 4;
  }
  if (sub.cef_exit_code >= 0) {
    Diag("SUBPROCESS_EXIT");
    if (argv) LocalFree(argv);
    return sub.cef_exit_code;
  }

  Diag("INITIALIZE_BEGIN");
  auto init = runtime.Initialize(sandbox_info);
  Diag(std::string("INITIALIZE_DONE ok=") + (init.ok ? "1" : "0") + " msg=" + init.message);
  std::cout << "init_ok=" << (init.ok ? "1" : "0") << " msg=" << init.message << "\n";
  if (!init.ok) { std::cout << (smoke ? "IPC_HOST_SMOKE_RESULT=FAIL\n" : "RUNTIME_REGRESSION_RESULT=FAIL\n"); if (argv) LocalFree(argv); return 10; }

  Diag("IPC_START_BEGIN");
  auto ipc = runtime.StartIpc();
  Diag(std::string("IPC_START_DONE ok=") + (ipc.ok ? "1" : "0") + " msg=" + ipc.message);
  std::cout << "ipc_ok=" << (ipc.ok ? "1" : "0") << " msg=" << ipc.message << "\n";
  if (!ipc.ok) { runtime.Shutdown(); std::cout << (smoke ? "IPC_HOST_SMOKE_RESULT=FAIL\n" : "RUNTIME_REGRESSION_RESULT=FAIL\n"); if (argv) LocalFree(argv); return 11; }

  int rc = 0;
  if (regress) {
    Diag("REGRESSION_MODE_BEGIN");
    HWND host = CreateWindowExW(0, L"STATIC", L"IERebornRegHost", WS_OVERLAPPEDWINDOW, 0,0,800,600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!host) { std::cout << "RUNTIME_REGRESSION_RESULT=FAIL\n"; runtime.Shutdown(); if (argv) LocalFree(argv); return 12; }
    ShowWindow(host, SW_HIDE);
    Diag("CREATE_INITIAL_BROWSER_BEGIN");
    auto browser = runtime.CreateInitialBrowser(host, RECT{0,0,800,600});
    Diag(std::string("CREATE_INITIAL_BROWSER_DONE ok=") + (browser.ok ? "1" : "0") + " msg=" + browser.message);
    std::cout << "browser_ok=" << (browser.ok ? "1" : "0") << " msg=" << browser.message << "\n";
    if (!browser.ok) { DestroyWindow(host); runtime.Shutdown(); std::cout << "RUNTIME_REGRESSION_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 12; }
    Diag("RUN_RUNTIME_REGRESSION_BEGIN");
    rc = RunRuntimeRegression(runtime);
    Diag(std::string("RUN_RUNTIME_REGRESSION_DONE rc=") + std::to_string(rc));
    // Shutdown runtime (closes CEF browsers and calls CefShutdown). Do not
    // DestroyWindow(host) after CEF owns child browser windows; process exit
    // will release the hidden host window.
    runtime.Shutdown();
  } else {
    rc = RunIpcHostSmoke(runtime);
    runtime.Shutdown();
  }

  Diag(std::string("RUNWINMAIN_END rc=") + std::to_string(rc));
  if (g_diag.is_open()) g_diag.close();
  if (argv) LocalFree(argv);
  return rc;
}






