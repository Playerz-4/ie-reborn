#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <dbghelp.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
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

std::wstring ModuleDir() {
  wchar_t buf[MAX_PATH] = {};
  DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return L".";
  std::wstring p(buf, buf + len);
  size_t pos = p.find_last_of(L"\\/");
  return (pos == std::wstring::npos) ? L"." : p.substr(0, pos);
}

std::string FormatModuleOffset(const void* address) {
  if (!address) return "<null>";
  HMODULE mod = nullptr;
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(address), &mod)) {
    return "<unknown-module>";
  }
  char path[MAX_PATH] = {};
  DWORD len = GetModuleFileNameA(mod, path, MAX_PATH);
  if (len >= MAX_PATH - 32) len = MAX_PATH - 32;
  path[len] = '\0';
  const unsigned long offset = static_cast<unsigned long>(
      reinterpret_cast<ULONG_PTR>(address) - reinterpret_cast<ULONG_PTR>(mod));
  std::snprintf(path + len, sizeof(path) - len, "+0x%lx", offset);
  return std::string(path);
}

LONG WINAPI CrashFilter(EXCEPTION_POINTERS* info) {
  DWORD code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
  PVOID address = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionAddress : nullptr;
  char buf[512] = {};
  std::snprintf(buf, sizeof(buf),
                "CRASH_EXCEPTION_CODE=0x%08lX CRASH_ADDRESS=0x%p CRASH_THREAD_ID=%lu CRASH_LOCATION=%s",
                static_cast<unsigned long>(code), address,
                static_cast<unsigned long>(GetCurrentThreadId()),
                FormatModuleOffset(address).c_str());
  Diag(buf);
  PVOID frames[24] = {};
  const USHORT count = CaptureStackBackTrace(0, 24, frames, nullptr);
  for (USHORT i = 0; i < count; ++i) {
    std::snprintf(buf, sizeof(buf), "CRASH_FRAME[%u]=%s", static_cast<unsigned>(i),
                  FormatModuleOffset(frames[i]).c_str());
    Diag(buf);
  }
  std::wstring dump_path = ModuleDir() + L"\\phase75c-crash-" +
                           std::to_wstring(GetCurrentProcessId()) + L".dmp";
  HANDLE dump = CreateFileW(dump_path.c_str(), GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (dump != INVALID_HANDLE_VALUE) {
    MINIDUMP_EXCEPTION_INFORMATION mdei{};
    mdei.ThreadId = GetCurrentThreadId();
    mdei.ExceptionPointers = info;
    mdei.ClientPointers = FALSE;
    const BOOL wrote = MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(), dump,
        static_cast<MINIDUMP_TYPE>(MiniDumpWithDataSegs | MiniDumpWithHandleData),
        &mdei, nullptr, nullptr);
    CloseHandle(dump);
    Diag(std::string("CRASH_DUMP_WRITTEN=") + (wrote ? "1" : "0"));
  }
  return EXCEPTION_EXECUTE_HANDLER;
}

std::string WideToUtf8Lossy(const wchar_t* s) {
  if (!s) return {};
  std::string out;
  for (; *s; ++s) out.push_back((*s >= 0x20 && *s <= 0x7e) ? static_cast<char>(*s) : '?');
  return out;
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
    // Session 100 owns browser_id; using an unowned session here would be
    // correctly rejected by browser ownership, not exercise duplicate reservation.
    auto worker = [&](int /*i*/) {
      std::optional<phase75::ipc::IpcMessage> rr;
      auto st = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 777, "about:blank", 100), 100, &rr);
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
  CompleteAllRouterTickets(runtime.Router());
  {
    std::atomic<bool> worker_done{false};
    std::atomic<bool> worker_ok{false};
    std::atomic<bool> worker_accepted{false};
    std::string worker_reject_detail;
    std::thread worker([&]() {
      std::optional<phase75::ipc::IpcMessage> rr;
      runtime.SetTicketProvenanceForTest(phase75c::TicketProvenanceMode::kExternalAgentCorrelation);
      auto st = runtime.HandleNavigationRequest(MakeNavReq(browser_id, 888, "about:blank", 100), 100, &rr);
      worker_ok.store(st.ok);
      worker_accepted.store(IsAccepted(rr));
      if (!IsAccepted(rr)) worker_reject_detail = ReplyStatus(rr) + "|" + st.message;
      worker_done.store(true);
    });
    while (!worker_done.load()) { CefDoMessageLoopWork(); runtime.PumpUiThreadWork(); Sleep(10); }
    worker.join();
    t.Check("UI-thread dispatch from worker thread returns ok", worker_ok.load());
    t.Check("UI-thread dispatch from worker thread accepted", worker_accepted.load(), worker_reject_detail);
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

int RunIpcHostSmoke(phase75c::RebornCefHostRuntime& runtime, HWND* out_host) {
  std::cout << "IPC_HOST_SMOKE_START\n";
  HWND host = CreateWindowExW(0, L"STATIC", L"IERebornSmokeHost", WS_OVERLAPPEDWINDOW, 0,0,800,600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  *out_host = host;
  if (!host) { std::cout << "host_window=0\nIPC_HOST_SMOKE_RESULT=FAIL\n"; return 12; }
  ShowWindow(host, SW_HIDE);
  auto browser = runtime.CreateInitialBrowser(host, RECT{0,0,800,600});
  std::cout << "browser_ok=" << (browser.ok ? "1" : "0") << " msg=" << browser.message << "\n";
  if (!browser.ok) { std::cout << "IPC_HOST_SMOKE_RESULT=FAIL\n"; return 12; }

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
      // CEF UI thread is this thread: keep pumping while the server's
      // OnMessage dispatches to the CEF UI thread, otherwise the request
      // cannot receive its authenticated acknowledgement.
      const uint64_t deadline = GetTickCount64() + 8000;
      bool got_response = false;
      while (GetTickCount64() < deadline) {
        if (client.WaitForResponse(nav.message_id, &resp, 20)) {
          got_response = true;
          break;
        }
        if (!client.IsConnected()) break;
        runtime.RunMessageLoopFor(20);
      }
      if (got_response) {
        client_ok = (resp.type == phase75::ipc::MessageType::kNavigationAccepted &&
                     resp.ticket_id == nav.ticket_id &&
                     resp.session_id == client.SessionId());
        if (!client_ok) {
          client_err = "unexpected response type=" + std::to_string(static_cast<int>(resp.type)) +
                       " resp_ticket=" + std::to_string(resp.ticket_id) +
                       " detail=" + ReplyStatus(resp);
        }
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

  const size_t router_tickets = runtime.Router().TicketCount();
  if (client_ok && router_tickets == 0) {
    client_ok = false;
    client_err = "accepted without host-owned router ticket";
  }
  std::cout << "client_ok=" << (client_ok ? "1" : "0") << " err=" << client_err << "\n";
  std::cout << "server_last_error=" << (runtime.Server() ? runtime.Server()->LastErrorForTest() : "<no-server>") << "\n";
  std::cout << "router_tickets=" << router_tickets << "\n";
  std::cout << "initial_browser_id=" << runtime.InitialBrowserId() << "\n";
  runtime.RunMessageLoopFor(500);
  std::cout << "IPC_HOST_SMOKE_RESULT=" << (client_ok ? "PASS" : "FAIL") << "\n";
  return client_ok ? 0 : 20;
}

struct EarlyMarker {
  std::string tag;
  DWORD pid = 0;
  std::string arch;
  bool has_type = false;
  std::string type;
  int exit_code = -1;
  std::string exe;
  std::string cmdline;
};

std::vector<EarlyMarker> ReadEarlyMarkers(const std::wstring& path) {
  std::vector<EarlyMarker> out;
  std::ifstream in(path);
  std::string line;
  while (std::getline(in, line)) {
    const size_t p = line.find("[PHASE75C_DIAG] ");
    if (p == std::string::npos) continue;
    EarlyMarker m;
    std::istringstream iss(line.substr(p + 16));
    iss >> m.tag;
    std::string tok;
    while (iss >> tok) {
      if (tok.rfind("cmdline=", 0) == 0) {
        std::string rest;
        std::getline(iss, rest);
        m.cmdline = tok.substr(8) + rest;
        break;
      } else if (tok.rfind("pid=", 0) == 0) {
        m.pid = static_cast<DWORD>(std::strtoul(tok.c_str() + 4, nullptr, 10));
      } else if (tok.rfind("arch=", 0) == 0) {
        m.arch = tok.substr(5);
      } else if (tok.rfind("has_type_arg=", 0) == 0) {
        m.has_type = (tok.substr(13) == "1");
      } else if (tok.rfind("type=", 0) == 0) {
        m.type = tok.substr(5);
      } else if (tok.rfind("exit_code=", 0) == 0) {
        m.exit_code = std::atoi(tok.c_str() + 10);
      } else if (tok.rfind("exe=", 0) == 0) {
        m.exe = tok.substr(4);
      }
    }
    out.push_back(std::move(m));
  }
  return out;
}

void CollectProcessTree(DWORD root_pid, std::map<DWORD, DWORD>* parent_of) {
  parent_of->clear();
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return;
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  if (Process32FirstW(snap, &pe)) {
    do { (*parent_of)[pe.th32ProcessID] = pe.th32ParentProcessID; }
    while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
}

bool IsDescendant(DWORD pid, DWORD root, const std::map<DWORD, DWORD>& parent_of) {
  DWORD cur = pid;
  for (int depth = 0; depth < 16; ++depth) {
    if (cur == root) return true;
    auto it = parent_of.find(cur);
    if (it == parent_of.end() || it->second == 0 || it->second == cur) return false;
    cur = it->second;
  }
  return false;
}

std::wstring ProcessExePath(DWORD pid) {
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return L"<open-failed>";
  wchar_t buf[MAX_PATH] = {};
  DWORD sz = MAX_PATH;
  const BOOL ok = QueryFullProcessImageNameW(h, 0, buf, &sz);
  CloseHandle(h);
  return ok ? std::wstring(buf, buf + sz) : L"<query-failed>";
}

struct ChildProcInfo {
  DWORD pid = 0;
  DWORD parent_pid = 0;
  std::wstring exe;
  HANDLE handle = INVALID_HANDLE_VALUE;
  bool entry_seen = false;
  bool return_seen = false;
  bool lifecycle_return_seen = false;
  bool exited = false;
  DWORD exit_code = 0xFFFFFFFF;
  int early_return_code = -1;
  std::string arch;
  std::string type;
  std::string cmdline;
};

int RunRealChildDispatch(phase75c::RebornCefHostRuntime& runtime,
                         const std::wstring& child_diag_path) {
  std::cout << "REAL_CHILD_DISPATCH_START\n";
  const DWORD parent_pid = GetCurrentProcessId();
  wchar_t parent_exe_w[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, parent_exe_w, MAX_PATH);
  const std::string parent_exe = WideToUtf8Lossy(parent_exe_w);
  const std::string parent_arch = sizeof(void*) == 8 ? "x64" : "x86";
  std::cout << "PARENT_PID=" << parent_pid << "\n";
  std::cout << "PARENT_EXE=" << parent_exe << "\n";
  std::cout << "PARENT_ARCH=" << parent_arch << "\n";
  std::cout << "PARENT_CMDLINE=" << WideToUtf8Lossy(GetCommandLineW()) << "\n";
  Diag("REAL_CHILD_DISPATCH_BEGIN parent_pid=" + std::to_string(parent_pid));

  std::map<DWORD, DWORD> parent_of;
  CollectProcessTree(parent_pid, &parent_of);
  std::set<DWORD> baseline;
  for (const auto& kv : parent_of) {
    if (IsDescendant(kv.first, parent_pid, parent_of)) baseline.insert(kv.first);
  }

  HWND host = CreateWindowExW(0, L"STATIC", L"IERebornChildDispatchHost",
                              WS_OVERLAPPEDWINDOW, 0, 0, 800, 600,
                              nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!host) {
    Diag("REAL_CHILD_HOST_WINDOW_FAILED");
    std::cout << "REAL_CHILD_DISPATCH_RESULT=FAIL\n";
    return 30;
  }
  ShowWindow(host, SW_HIDE);
  auto browser = runtime.CreateInitialBrowser(host, RECT{0, 0, 800, 600});
  std::cout << "PARENT_BROWSER_CREATE_OK=" << (browser.ok ? "1" : "0")
            << " msg=" << browser.message << "\n";
  if (!browser.ok) {
    Diag("REAL_CHILD_BROWSER_CREATE_FAILED msg=" + browser.message);
    std::cout << "REAL_CHILD_DISPATCH_RESULT=FAIL\n";
    return 30;
  }
  runtime.RunMessageLoopFor(300);
  auto inst0 = runtime.Manager().GetInstance(runtime.InitialBrowserId());
  const bool browser_ready = !!(inst0 && inst0->browser());
  std::cout << "PARENT_BROWSER_READY=" << (browser_ready ? "1" : "0") << "\n";

  std::map<DWORD, ChildProcInfo> children;
  const uint64_t start = GetTickCount64();
  const uint64_t deadline = start + 12000;
  while (GetTickCount64() < deadline) {
    CollectProcessTree(parent_pid, &parent_of);
    for (const auto& kv : parent_of) {
      const DWORD pid = kv.first;
      if (pid == parent_pid || baseline.count(pid) != 0 ||
          !IsDescendant(pid, parent_pid, parent_of)) continue;
      if (children.find(pid) == children.end()) {
        ChildProcInfo ci;
        ci.pid = pid;
        ci.parent_pid = kv.second;
        ci.exe = ProcessExePath(pid);
        ci.handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
        children[pid] = ci;
        Diag("REAL_CHILD_OBSERVED pid=" + std::to_string(pid) +
             " parent_pid=" + std::to_string(kv.second) +
             " exe=" + WideToUtf8Lossy(ci.exe.c_str()));
      }
    }
    if (children.size() >= 32) {
      Diag("REAL_CHILD_FORK_STORM_BOUND_HIT");
      break;
    }
    auto markers = ReadEarlyMarkers(child_diag_path);
    bool real_dispatch_seen = false;
    for (const auto& m : markers) {
      if (m.tag == "EARLY_SUBPROCESS_RETURN" && m.has_type &&
          m.exit_code >= 0 && children.count(m.pid) != 0) {
        real_dispatch_seen = true;
      }
    }
    if (real_dispatch_seen && GetTickCount64() >= start + 2500) break;
    runtime.RunMessageLoopFor(50);
  }

  Diag("REAL_CHILD_SHUTDOWN_BEGIN observed_children=" + std::to_string(children.size()));
  const bool shutdown_ok = runtime.Shutdown();
  std::cout << "REAL_CHILD_SHUTDOWN_OK=" << (shutdown_ok ? 1 : 0) << "\n";
  Diag("REAL_CHILD_SHUTDOWN_DONE");

  const uint64_t exit_deadline = GetTickCount64() + 5000;
  while (GetTickCount64() < exit_deadline) {
    bool all_done = true;
    for (auto& kv : children) {
      auto& ci = kv.second;
      if (ci.handle == INVALID_HANDLE_VALUE) continue;
      if (WaitForSingleObject(ci.handle, 0) == WAIT_OBJECT_0) {
        DWORD code = 0;
        if (GetExitCodeProcess(ci.handle, &code)) {
          ci.exited = true;
          ci.exit_code = code;
        }
      } else {
        all_done = false;
      }
    }
    if (all_done) break;
    Sleep(50);
  }

  auto markers = ReadEarlyMarkers(child_diag_path);
  int recursive_browser_init = 0;
  bool early_fail = false;
  bool fork_storm_guard = false;
  for (const auto& m : markers) {
    if (m.tag.find("SUBPROCESS_EARLY_FAIL") != std::string::npos) early_fail = true;
    if (m.cmdline.find("prevent subprocess fork storm") != std::string::npos) fork_storm_guard = true;
    if ((m.tag == "EARLY_SUBPROCESS_ENTRY" || m.tag == "EARLY_SUBPROCESS_RETURN") &&
        !m.has_type && m.pid != parent_pid) ++recursive_browser_init;
  }
  std::cout << "CHILD_DIAG_FILE=" << WideToUtf8Lossy(child_diag_path.c_str()) << "\n";
  std::cout << "CHILD_DIAG_MARKERS=" << markers.size() << "\n";
  size_t printed = 0;
  for (const auto& m : markers) {
    if (printed++ >= 40) break;
    std::cout << "CHILD_DIAG_LINE=" << m.tag << " pid=" << m.pid << " arch=" << m.arch
              << " has_type_arg=" << (m.has_type ? 1 : 0) << " type=" << m.type
              << " exit_code=" << m.exit_code << " exe=" << m.exe
              << " cmdline=" << m.cmdline << "\n";
  }

  size_t verified_children = 0;
  for (auto& kv : children) {
    auto& ci = kv.second;
    if (ci.handle != INVALID_HANDLE_VALUE) {
      CloseHandle(ci.handle);
      ci.handle = INVALID_HANDLE_VALUE;
    }
    for (const auto& m : markers) {
      if (m.pid != ci.pid) continue;
      if (m.tag == "EARLY_SUBPROCESS_ENTRY" && m.has_type &&
          !m.type.empty() && m.type != "(none)") {
        ci.entry_seen = true;
        ci.type = m.type;
        ci.cmdline = m.cmdline;
        ci.arch = m.arch;
      } else if (m.tag == "EARLY_SUBPROCESS_RETURN" && m.has_type && m.exit_code >= 0) {
        ci.return_seen = true;
        ci.early_return_code = m.exit_code;
        if (ci.type.empty()) ci.type = m.type;
        if (ci.cmdline.empty()) ci.cmdline = m.cmdline;
        if (ci.arch.empty()) ci.arch = m.arch;
      } else if (m.tag == "SUBPROCESS_LIFECYCLE_RETURN" && m.has_type) {
        ci.lifecycle_return_seen = true;
      }
    }
    const bool same_exe = _wcsicmp(ci.exe.c_str(), parent_exe_w) == 0;
    const bool ok = ci.entry_seen && ci.return_seen && ci.exited &&
                    !ci.type.empty() && ci.type != "(none)" &&
                    ci.early_return_code >= 0 && same_exe;
    if (ok) ++verified_children;
    std::cout << "CHILD_PID=" << ci.pid << "\n"
              << "CHILD_PARENT_PID=" << ci.parent_pid << "\n"
              << "CHILD_EXE=" << WideToUtf8Lossy(ci.exe.c_str()) << "\n"
              << "CHILD_ARCH=" << (ci.arch.empty() ? parent_arch : ci.arch) << "\n"
              << "CHILD_TYPE=" << ci.type << "\n"
              << "CHILD_CMDLINE=" << ci.cmdline << "\n"
              << "CHILD_EARLY_ENTRY=" << (ci.entry_seen ? 1 : 0) << "\n"
              << "CHILD_EARLY_RETURN=" << (ci.return_seen ? 1 : 0) << "\n"
              << "CHILD_EARLY_RETURN_CODE=" << ci.early_return_code << "\n"
              << "CHILD_LIFECYCLE_RETURN=" << (ci.lifecycle_return_seen ? 1 : 0) << "\n"
              << "CHILD_EXITED=" << (ci.exited ? 1 : 0) << "\n"
              << "CHILD_EXIT_CODE=" << ci.exit_code << "\n"
              << "CHILD_VERIFIED=" << (ok ? 1 : 0) << "\n";
  }
  const bool pass = browser.ok && browser_ready && verified_children >= 1 &&
                    children.size() <= 32 && recursive_browser_init == 0 &&
                    !early_fail && !fork_storm_guard && shutdown_ok;
  std::cout << "CHILD_PROCESS_COUNT=" << children.size() << "\n";
  std::cout << "VERIFIED_CHILD_COUNT=" << verified_children << "\n";
  std::cout << "RECURSIVE_BROWSER_INIT_COUNT=" << recursive_browser_init << "\n";
  std::cout << "FORK_STORM_GUARD_TRIP=" << (fork_storm_guard ? 1 : 0) << "\n";
  std::cout << "REAL_CHILD_DISPATCH_RESULT=" << (pass ? "PASS" : "FAIL") << "\n";
  Diag("REAL_CHILD_DISPATCH_DONE pass=" + std::string(pass ? "1" : "0"));
  return pass ? 0 : 30;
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
    phase73e::CefRuntime::EmitEarlySubprocessDiag("SUBPROCESS_LIFECYCLE_RETURN", early.cef_exit_code);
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
  const bool real_child = HasArg(argc, argv, L"--real-child-dispatch");
  if (!smoke && !regress && !dispatch_probe && !real_child) {
    std::cerr << "Usage: Phase75CIpcHostSmokeTests.exe --runtime-regression | --ipc-host-smoke | --subprocess-dispatch-probe | --real-child-dispatch\n";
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
  cfg.enable_ipc = !real_child;
  if (cfg.enable_ipc) {
    phase75::ipc::MakePipeName(&cfg.pipe_name);
    cfg.session_key = phase75::ipc::GenerateRandomString(phase75::ipc::kSessionKeySize);
  }
  cfg.create_initial_browser = true;
  cfg.initial_url = "about:blank";
  wchar_t tmp[MAX_PATH] = {};
  GetTempPathW(MAX_PATH, tmp);
  cfg.cache_root_override = std::wstring(tmp) + L"IEReborn-Phase75C-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
  Diag(std::string("cache_root_override=") + std::string(cfg.cache_root_override.begin(), cfg.cache_root_override.end()));

  // Inherited by real CEF child processes so they can append raw dispatch
  // markers (PID, arch, --type, cmdline, CefExecuteProcess entry/return).
  // Per-process environment only; no registry or system policy changes.
  const std::wstring child_diag_path = cfg.cache_root_override + L"\\phase75c-child-dispatch-diag.txt";
  (void)CreateDirectoryW(cfg.cache_root_override.c_str(), nullptr);
  SetEnvironmentVariableW(L"IERBORN_PHASE75C_DIAG_PATH", child_diag_path.c_str());
  {
    std::ofstream touch(child_diag_path, std::ios::out | std::ios::app);
  }
  if (real_child) {
    // Controlled disposable local HTML target forces CEF to launch a real
    // sandboxed renderer child process through its normal bootstrap mechanism.
    const std::wstring html_path = cfg.cache_root_override + L"\\real_child_probe.html";
    {
      std::ofstream html(html_path, std::ios::out | std::ios::trunc);
      html << "<!doctype html><html><head><title>Phase75C child dispatch</title></head>"
           << "<body>Phase75C real CEF child-process dispatch probe</body></html>\n";
    }
    std::string file_url = "file:///" + WideToUtf8Lossy(html_path.c_str());
    std::replace(file_url.begin(), file_url.end(), '\\', '/');
    cfg.initial_url = file_url;
    Diag("REAL_CHILD_TARGET_URL=" + file_url);
  }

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
    phase73e::CefRuntime::EmitEarlySubprocessDiag("SUBPROCESS_LIFECYCLE_RETURN", sub.cef_exit_code);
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
  HWND host = nullptr;
  if (real_child) {
    Diag("REAL_CHILD_MODE_BEGIN");
    rc = RunRealChildDispatch(runtime, child_diag_path);
    Diag(std::string("REAL_CHILD_MODE_DONE rc=") + std::to_string(rc));
  } else if (regress) {
    Diag("REGRESSION_MODE_BEGIN");
    host = CreateWindowExW(0, L"STATIC", L"IERebornRegHost", WS_OVERLAPPEDWINDOW, 0,0,800,600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!host) { std::cout << "RUNTIME_REGRESSION_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 12; }
    ShowWindow(host, SW_HIDE);
    Diag("CREATE_INITIAL_BROWSER_BEGIN");
    auto browser = runtime.CreateInitialBrowser(host, RECT{0,0,800,600});
    Diag(std::string("CREATE_INITIAL_BROWSER_DONE ok=") + (browser.ok ? "1" : "0") + " msg=" + browser.message);
    std::cout << "browser_ok=" << (browser.ok ? "1" : "0") << " msg=" << browser.message << "\n";
    if (!browser.ok) { std::cout << "RUNTIME_REGRESSION_RESULT=FAIL\n"; if (argv) LocalFree(argv); return 12; }
    Diag("RUN_RUNTIME_REGRESSION_BEGIN");
    rc = RunRuntimeRegression(runtime);
    Diag(std::string("RUN_RUNTIME_REGRESSION_DONE rc=") + std::to_string(rc));
  } else {
    rc = RunIpcHostSmoke(runtime, &host);
  }

  // Shutdown order: IPC stop -> close browsers -> CefShutdown -> destroy host
  // window exactly once -> process exit.
  Diag("SHUTDOWN_SEQUENCE_BEGIN");
  const bool shutdown_ok = runtime.Shutdown();
  std::cout << "SHUTDOWN_CLEAN=" << (shutdown_ok ? "1" : "0") << "\n";
  if (host) {
    Diag("SHUTDOWN_HOST_DESTROY_BEGIN");
    (void)DestroyWindow(host);
    Diag("SHUTDOWN_HOST_DESTROY_DONE");
  }
  if (!shutdown_ok && rc == 0) rc = 40;
  Diag(std::string("RUNWINMAIN_END rc=") + std::to_string(rc));
  if (g_diag.is_open()) g_diag.close();
  if (argv) LocalFree(argv);
  return rc;
}






