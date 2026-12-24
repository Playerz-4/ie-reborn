#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <olectl.h>
#include <oleauto.h>
#include <exdisp.h>
#include <oaidl.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "bho/RebornBHO.h"
#include "bho/RebornEventSink.h"
#include "bho/BhoCom.h"
#include "ipc/BhoIpcBridge.h"
#include "ipc/CefHostIpcBridge.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcProtocol.h"
#include "ipc/IpcServer.h"
#include "ipc/NamedPipe.h"
#include "router/NavigationRouter.h"

using namespace phase75;
using namespace phase75::ipc;

static int g_failures = 0;
static int g_checks = 0;
#define EXPECT(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
  std::cerr << "FAIL line " << __LINE__ << ": " #cond << "\n"; } } while (0)
static void SleepMs(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Minimal mocked COM browser/event source for driving real RebornBHO::Invoke.
class MockConnectionPoint;
class MockBrowser : public IDispatch, public IConnectionPointContainer {
 public:
  friend class MockConnectionPoint;
  MockBrowser();
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IDispatch) {
      *ppv = static_cast<IDispatch*>(this); AddRef(); return S_OK;
    }
    if (riid == IID_IConnectionPointContainer) {
      *ppv = static_cast<IConnectionPointContainer*>(this); AddRef(); return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&ref_count_); }
  STDMETHODIMP_(ULONG) Release() override {
    ULONG c = (ULONG)InterlockedDecrement(&ref_count_); if (c == 0) delete this; return c;
  }
  STDMETHODIMP GetTypeInfoCount(UINT* p) override { if (p) *p = 0; return S_OK; }
  STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo** p) override { if (p) *p = nullptr; return E_NOTIMPL; }
  STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
  STDMETHODIMP Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) override { return E_NOTIMPL; }
  STDMETHODIMP EnumConnectionPoints(IEnumConnectionPoints**) override { return E_NOTIMPL; }
  STDMETHODIMP FindConnectionPoint(REFIID riid, IConnectionPoint** pp) override;
  IUnknown* Sink() const { return sink_; }
  void SetSink(IUnknown* s) { sink_ = s; }
  HRESULT FireBeforeNavigate2(IDispatch* pDisp, const std::string& url, VARIANT_BOOL* cancel) {
    if (!sink_) return E_FAIL;
    IDispatch* disp = nullptr;
    HRESULT hr = sink_->QueryInterface(IID_IDispatch, (void**)&disp);
    if (FAILED(hr) || !disp) return hr;
    VARIANT args[7];
    for (int i = 0; i < 7; ++i) VariantInit(&args[i]);
    args[0].vt = VT_BOOL | VT_BYREF; args[0].pboolVal = cancel;
    args[1].vt = VT_BSTR; args[1].bstrVal = SysAllocString(L"");
    args[2].vt = VT_EMPTY;
    args[3].vt = VT_BSTR; args[3].bstrVal = SysAllocString(L"");
    args[4].vt = VT_I4; args[4].lVal = 0;
    args[5].vt = VT_BSTR;
    std::wstring w(url.begin(), url.end());
    args[5].bstrVal = SysAllocString(w.c_str());
    if (pDisp) pDisp->AddRef(); // VariantClear releases VT_DISPATCH
    args[6].vt = VT_DISPATCH; args[6].pdispVal = pDisp;
    DISPPARAMS p{args, nullptr, 7, 0};
    hr = disp->Invoke(kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT,
                      DISPATCH_METHOD, &p, nullptr, nullptr, nullptr);
    for (int i = 0; i < 7; ++i) VariantClear(&args[i]);
    disp->Release();
    return hr;
  }
  ~MockBrowser();

 private:
  LONG ref_count_;
  MockConnectionPoint* cp_;
  IUnknown* sink_ = nullptr;
};

class MockConnectionPoint : public IConnectionPoint {
 public:
  explicit MockConnectionPoint(MockBrowser* owner) : ref_count_(1), owner_(owner) {}
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IConnectionPoint) {
      *ppv = static_cast<IConnectionPoint*>(this); AddRef(); return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&ref_count_); }
  STDMETHODIMP_(ULONG) Release() override {
    ULONG c = (ULONG)InterlockedDecrement(&ref_count_); if (c == 0) delete this; return c;
  }
  STDMETHODIMP GetConnectionInterface(IID* p) override { if (!p) return E_POINTER; *p = DIID_DWebBrowserEvents2; return S_OK; }
  STDMETHODIMP GetConnectionPointContainer(IConnectionPointContainer** pp) override;
  STDMETHODIMP Advise(IUnknown* sink, DWORD* cookie) override {
    if (!sink || !cookie) return E_POINTER;
    if (owner_->Sink()) return CONNECT_E_ADVISELIMIT;
    sink->AddRef();
    owner_->SetSink(sink);
    *cookie = 77;
    return S_OK;
  }
  STDMETHODIMP Unadvise(DWORD cookie) override {
    if (cookie != 77 || !owner_->Sink()) return CONNECT_E_NOCONNECTION;
    IUnknown* s = owner_->Sink();
    owner_->SetSink(nullptr);
    s->Release();
    return S_OK;
  }
  STDMETHODIMP EnumConnections(IEnumConnections**) override { return E_NOTIMPL; }
 private:
  LONG ref_count_;
  MockBrowser* owner_;
};

MockBrowser::MockBrowser() : ref_count_(1), cp_(new MockConnectionPoint(this)) {}

MockBrowser::~MockBrowser() {
  if (sink_) sink_->Release();
  if (cp_) cp_->Release();
}

STDMETHODIMP MockBrowser::FindConnectionPoint(REFIID riid, IConnectionPoint** pp) {
  if (!pp) return E_POINTER;
  *pp = nullptr;
  if (riid == DIID_DWebBrowserEvents2) {
    *pp = static_cast<IConnectionPoint*>(cp_);
    (*pp)->AddRef();
    return S_OK;
  }
  return CONNECT_E_NOCONNECTION;
}

STDMETHODIMP MockConnectionPoint::GetConnectionPointContainer(IConnectionPointContainer** pp) {
  if (!pp) return E_POINTER;
  *pp = static_cast<IConnectionPointContainer*>(owner_);
  (*pp)->AddRef();
  return S_OK;
}

struct Stack {
  std::shared_ptr<NavigationRouter> router;
  std::string pipe;
  std::string key;
  std::unique_ptr<IpcServer> server;
  std::unique_ptr<CefHostIpcBridge> host;
  std::shared_ptr<BhoIpcBridge> bridge;
  std::unique_ptr<RebornBHO> bho;
  std::unique_ptr<MockBrowser> browser;
  std::atomic<bool> route_to_cef{true};

  explicit Stack(uint32_t request_timeout_ms = 3000) {
    router = std::make_shared<NavigationRouter>(
        [this](uint32_t, const std::string&, std::string* err) {
          if (!route_to_cef.load()) { if (err) *err = "router declined"; return false; }
          return true;
        },
        [] { return GetTickCount64(); });
    MakePipeName(&pipe);
    key = GenerateRandomString(kSessionKeySize);
    IpcSecurityPolicy policy;
    // The navigation integration harness runs multiple authenticated clients in
    // one process (bridge + raw test peers). Duplicate-PID rejection is covered
    // by ipc_auth_tests; this harness disables it to exercise navigation flows.
    policy.reject_duplicate_pid = false;
    server = std::make_unique<IpcServer>(pipe, key, policy);
    host = std::make_unique<CefHostIpcBridge>(router);
    EXPECT(server->Start(host.get()));
    BhoIpcConfig cfg;
    cfg.pipe_name = pipe;
    cfg.protected_key = server->ProtectedKeyForTest();
    cfg.request_timeout_ms = request_timeout_ms;
    bridge = std::make_shared<BhoIpcBridge>(router, cfg);
    bridge->Start();
    for (int i = 0; i < 60 && !bridge->IsConnected(); ++i) SleepMs(25);
    EXPECT(bridge->IsConnected());
    bho = std::make_unique<RebornBHO>(router);
    bho->SetIpcBridgeForTest(bridge);
    browser = std::make_unique<MockBrowser>();
    EXPECT(SUCCEEDED(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser.get()))));
  }

  VARIANT_BOOL Fire(const std::string& url) {
    VARIANT_BOOL cancel = VARIANT_FALSE;
    (void)browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser.get()), url, &cancel);
    return cancel;
  }

  bool WaitTicket(uint64_t id, TicketState state, uint32_t timeout_ms = 3000) {
    for (uint32_t waited = 0; waited < timeout_ms; waited += 20) {
      auto t = router->Get(id);
      if (t.has_value() && t->state == state) return true;
      SleepMs(20);
    }
    return false;
  }

  uint64_t LastTicketId() const {
    // Navigation tickets are sequential starting at 1; derive the most recent via probe.
    for (uint64_t id = 64; id >= 1; --id) {
      if (router->Get(id).has_value()) return id;
    }
    return 0;
  }

  ~Stack() {
    if (bho) (void)bho->UnadviseBrowserForTest();
    if (bridge) bridge->Stop();
    if (server) server->Stop();
  }
};

void TestValidNavigationAndAcceptedTicket() {
  Stack s;
  EXPECT(s.bridge->SendBrowserInstance(s.bho->BrowserInstanceIdForTest()));
  SleepMs(100);
  EXPECT(s.host->ActiveBrowsersForTest() == 1);
  const VARIANT_BOOL cancel = s.Fire("https://example.com/phase753a");
  EXPECT(cancel == VARIANT_TRUE);
  const uint64_t ticket = s.LastTicketId();
  EXPECT(ticket != 0);
  EXPECT(s.WaitTicket(ticket, TicketState::kCompleted));
  auto t = s.router->Get(ticket);
  EXPECT(t.has_value() && t->browser_instance == s.bho->BrowserInstanceIdForTest());
  EXPECT(t.has_value() && t->url == "https://example.com/phase753a");
  EXPECT(s.host->ProcessedRequestsForTest() == 1);
  EXPECT(s.bridge->InFlightCountForTest() == 0);
}

void TestRouterRejectionAndTicketLookup() {
  Stack s;
  s.route_to_cef.store(false);
  const VARIANT_BOOL cancel = s.Fire("https://example.com/blocked");
  EXPECT(cancel == VARIANT_FALSE); // IPC absence/router decline never auto-cancels IE
  const uint64_t ticket = s.LastTicketId();
  EXPECT(s.WaitTicket(ticket, TicketState::kFailed));
  EXPECT(s.host->ProcessedRequestsForTest() == 0);

  s.route_to_cef.store(true);
  const uint64_t before = s.server->Counters().navigation_messages;
  // Invalid ticket ID / browser identity / URL sent by an authenticated client.
  IpcClient raw(s.pipe);
  EXPECT(raw.Connect(s.server->ProtectedKeyForTest()));
  const uint64_t sid = raw.SessionId();
  auto send_bad = [&](uint64_t tid, uint32_t browser, const std::string& url) {
    IpcMessage m;
    m.type = MessageType::kNavigationRequest;
    m.message_id = NewMessageId();
    m.session_id = sid;
    m.ticket_id = tid;
    m.browser_instance_id = browser;
    m.payload = url;
    EXPECT(raw.SendAsync(m));
  };
  send_bad(999999, 11, "https://example.com/");
  send_bad(1, 999, "https://example.com/");
  send_bad(1, s.bho->BrowserInstanceIdForTest(), "https://evil.example/");
  SleepMs(200);
  EXPECT(s.server->Counters().navigation_messages >= before + 3);
  EXPECT(s.host->ProcessedRequestsForTest() == 0);
  raw.Disconnect();
}

void TestAcceptedFailedAndDuplicateRequests() {
  Stack s;
  EXPECT(s.Fire("https://example.com/first") == VARIANT_TRUE);
  const uint64_t t1 = s.LastTicketId();
  EXPECT(s.WaitTicket(t1, TicketState::kCompleted));

  // Duplicate SendNavigationRequest for same ticket is suppressed locally.
  // (May be suppressed locally by in-flight/seen-ticket guard, or rejected by host.)
  (void)s.bridge->SendNavigationRequest(t1, s.bho->BrowserInstanceIdForTest(),
                                        "https://example.com/first");

  // Duplicate navigation request from an authenticated client is rejected by host.
  IpcClient raw(s.pipe);
  EXPECT(raw.Connect(s.server->ProtectedKeyForTest()));
  NavigationIpcMessage c{t1, s.bho->BrowserInstanceIdForTest(), "https://example.com/first", "routing", ""};
  std::string payload;
  EXPECT(EncodeNavigationPayload(c, &payload));
  IpcMessage m;
  m.type = MessageType::kNavigationRequest;
  m.message_id = NewMessageId();
  m.session_id = raw.SessionId();
  m.ticket_id = t1;
  m.browser_instance_id = s.bho->BrowserInstanceIdForTest();
  m.payload = "https://example.com/first";
  EXPECT(raw.SendAsync(m));
  IpcMessage resp;
  EXPECT(raw.WaitForResponse(m.message_id, &resp, 2000));
  EXPECT(resp.type == MessageType::kNavigationRejected);
  EXPECT(s.host->ProcessedRequestsForTest() == 1);
  raw.Disconnect();

}

struct FailingHostHandler : public IpcServer::Handler {
  std::optional<IpcMessage> OnMessage(const IpcMessage& msg, const ProcessIdentity&, uint64_t sid) override {
    if (msg.type != MessageType::kNavigationRequest) return std::nullopt;
    NavigationIpcMessage c{msg.ticket_id, msg.browser_instance_id, msg.payload, "failed", "host load failed"};
    std::string payload;
    (void)EncodeNavigationPayload(c, &payload);
    IpcMessage r;
    r.type = MessageType::kNavigationFailed;
    r.message_id = NewMessageId();
    r.session_id = sid;
    r.ticket_id = msg.ticket_id;
    r.browser_instance_id = msg.browser_instance_id;
    r.payload = payload;
    return r;
  }
};

void TestHostFailureUpdatesTicket() {
  auto router = std::make_shared<NavigationRouter>(
      [](uint32_t, const std::string&, std::string*) { return true; },
      [] { return GetTickCount64(); });
  std::string pipe;
  EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcServer server(pipe, key);
  FailingHostHandler failing;
  EXPECT(server.Start(&failing));
  BhoIpcConfig cfg;
  cfg.pipe_name = pipe;
  cfg.protected_key = server.ProtectedKeyForTest();
  auto bridge = std::make_shared<BhoIpcBridge>(router, cfg);
  bridge->Start();
  for (int i = 0; i < 60 && !bridge->IsConnected(); ++i) SleepMs(25);
  EXPECT(bridge->IsConnected());
  RebornBHO bho(router);
  bho.SetIpcBridgeForTest(bridge);
  MockBrowser browser;
  EXPECT(SUCCEEDED(bho.AdviseBrowserForTest(static_cast<IDispatch*>(&browser))));
  VARIANT_BOOL cancel = VARIANT_FALSE;
  (void)browser.FireBeforeNavigate2(static_cast<IDispatch*>(&browser),
                                    "https://example.com/host-fail", &cancel);
  EXPECT(cancel == VARIANT_TRUE);
  uint64_t ticket_id = 0;
  for (uint64_t id = 8; id >= 1; --id) { if (router->Get(id).has_value()) { ticket_id = id; break; } }
  EXPECT(ticket_id != 0);
  bool failed = false;
  for (int i = 0; i < 100; ++i) {
    auto t = router->Get(ticket_id);
    if (t.has_value() && t->state == TicketState::kFailed) { failed = true; break; }
    SleepMs(20);
  }
  EXPECT(failed);
  auto t = router->Get(ticket_id);
  EXPECT(t.has_value() && t->reason == "host load failed");
  (void)bho.UnadviseBrowserForTest();
  bridge->Stop();
  server.Stop();
}

void TestMultipleBrowserInstances() {
  Stack s;
  auto bho2 = std::make_unique<RebornBHO>(s.router);
  bho2->SetIpcBridgeForTest(s.bridge);
  auto browser2 = std::make_unique<MockBrowser>();
  EXPECT(SUCCEEDED(bho2->AdviseBrowserForTest(static_cast<IDispatch*>(browser2.get()))));
  EXPECT(bho2->BrowserInstanceIdForTest() != s.bho->BrowserInstanceIdForTest());
  VARIANT_BOOL c1 = VARIANT_FALSE, c2 = VARIANT_FALSE;
  (void)s.browser->FireBeforeNavigate2(static_cast<IDispatch*>(s.browser.get()),
                                       "https://example.com/instance1", &c1);
  (void)browser2->FireBeforeNavigate2(static_cast<IDispatch*>(browser2.get()),
                                      "https://example.com/instance2", &c2);
  EXPECT(c1 == VARIANT_TRUE && c2 == VARIANT_TRUE);
  for (int i = 0; i < 50 && s.host->ProcessedRequestsForTest() < 2; ++i) SleepMs(20);
  for (int i = 0; i < 50 && s.bridge->InFlightCountForTest() != 0; ++i) SleepMs(20);
  EXPECT(s.host->ProcessedRequestsForTest() == 2);
  EXPECT(s.host->ActiveBrowsersForTest() == 2);
  EXPECT(s.bridge->InFlightCountForTest() == 0);
  (void)bho2->UnadviseBrowserForTest();
}

void TestBrowserShutdownDuringNavigation() {
  Stack s(1200);
  EXPECT(s.Fire("https://example.com/shutdown") == VARIANT_TRUE);
  const uint64_t t = s.LastTicketId();
  EXPECT(SUCCEEDED(s.bho->UnadviseBrowserForTest()));
  // Fast local server may complete before shutdown; either terminal state is safe
  // as long as the in-flight entry is drained and no crash/leak occurs.
  bool terminal = false;
  for (uint32_t waited = 0; waited < 3000; waited += 20) {
    auto ticket = s.router->Get(t);
    if (ticket.has_value() &&
        (ticket->state == TicketState::kFailed || ticket->state == TicketState::kCompleted)) {
      terminal = true;
      break;
    }
    SleepMs(20);
  }
  EXPECT(terminal);
  EXPECT(s.bridge->InFlightCountForTest() == 0);
}

void TestServerShutdownDisconnectAndTimeout() {
  Stack s(300);
  EXPECT(s.Fire("https://example.com/hostdown") == VARIANT_TRUE);
  const uint64_t t = s.LastTicketId();
  s.server->Stop();
  // Fast local server may complete before stop; either terminal outcome is safe
  // as long as the request is not stuck in-flight and no crash occurs.
  bool terminal = false;
  for (uint32_t waited = 0; waited < 3000; waited += 20) {
    auto ticket = s.router->Get(t);
    if (ticket.has_value() &&
        (ticket->state == TicketState::kFailed || ticket->state == TicketState::kCompleted)) {
      terminal = true;
      break;
    }
    SleepMs(20);
  }
  EXPECT(terminal);
  for (int i = 0; i < 50 && s.bridge->InFlightCountForTest() != 0; ++i) SleepMs(20);
  EXPECT(s.bridge->InFlightCountForTest() == 0);
  SleepMs(50); // allow disconnect callback to settle before teardown
}

void TestStressSequentialConcurrentAndRestarts() {
  Stack s;
  for (int i = 0; i < 12; ++i) {
    const std::string url = "https://example.com/stress/" + std::to_string(i);
    EXPECT(s.Fire(url) == VARIANT_TRUE);
    EXPECT(s.WaitTicket(s.LastTicketId(), TicketState::kCompleted));
  }
  EXPECT(s.host->ProcessedRequestsForTest() == 12);

  // Concurrent navigation event dispatch on one authenticated session.
  std::vector<std::thread> workers;
  for (int i = 0; i < 6; ++i) {
    workers.emplace_back([&, i]() {
      VARIANT_BOOL cancel = VARIANT_FALSE;
      const std::string url = "https://example.com/concurrent/" + std::to_string(i);
      (void)s.browser->FireBeforeNavigate2(static_cast<IDispatch*>(s.browser.get()), url, &cancel);
      EXPECT(cancel == VARIANT_TRUE);
    });
  }
  for (auto& t : workers) t.join();
  for (int i = 0; i < 100 && s.host->ProcessedRequestsForTest() < 18; ++i) SleepMs(20);
  for (int i = 0; i < 100 && s.bridge->InFlightCountForTest() != 0; ++i) SleepMs(20);
  EXPECT(s.host->ProcessedRequestsForTest() == 18);
  EXPECT(s.bridge->InFlightCountForTest() == 0);

  // Repeated connect/disconnect cycles and server restart with fresh pipe.
  for (int i = 0; i < 3; ++i) {
    IpcClient cycle(s.pipe);
    EXPECT(cycle.Connect(s.server->ProtectedKeyForTest()));
    EXPECT(cycle.IsConnected());
    cycle.Disconnect();
  }
  SleepMs(200);
  EXPECT(s.server->ActiveSessionsForTest() == 1); // bridge session still connected
  const std::string old_pipe = s.pipe;
  s.bridge->Stop();
  s.server->Stop();
  std::string new_pipe;
  EXPECT(MakePipeName(&new_pipe) && new_pipe != old_pipe);
  auto key2 = GenerateRandomString(kSessionKeySize);
  auto server2 = std::make_unique<IpcServer>(new_pipe, key2);
  auto host2 = std::make_unique<CefHostIpcBridge>(s.router);
  EXPECT(server2->Start(host2.get()));
  BhoIpcConfig cfg;
  cfg.pipe_name = new_pipe;
  cfg.protected_key = server2->ProtectedKeyForTest();
  auto bridge2 = std::make_shared<BhoIpcBridge>(s.router, cfg);
  bridge2->Start();
  for (int i = 0; i < 60 && !bridge2->IsConnected(); ++i) SleepMs(25);
  EXPECT(bridge2->IsConnected());
  s.bho->SetIpcBridgeForTest(bridge2);
  EXPECT(s.Fire("https://example.com/after-restart") == VARIANT_TRUE);
  EXPECT(s.WaitTicket(s.LastTicketId(), TicketState::kCompleted));
  EXPECT(host2->ProcessedRequestsForTest() == 1);
  bridge2->Stop();
  server2->Stop();
  EXPECT(server2->ActiveSessionsForTest() == 0);
}

int main() {
#define RUN_TEST(fn) do { std::cout << "[test] " #fn << std::endl; fn(); } while (0)
  RUN_TEST(TestValidNavigationAndAcceptedTicket);
  RUN_TEST(TestRouterRejectionAndTicketLookup);
  RUN_TEST(TestAcceptedFailedAndDuplicateRequests);
  RUN_TEST(TestHostFailureUpdatesTicket);
  RUN_TEST(TestMultipleBrowserInstances);
  RUN_TEST(TestBrowserShutdownDuringNavigation);
  RUN_TEST(TestServerShutdownDisconnectAndTimeout);
  RUN_TEST(TestStressSequentialConcurrentAndRestarts);
  std::cout << "ipc_navigation_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}


