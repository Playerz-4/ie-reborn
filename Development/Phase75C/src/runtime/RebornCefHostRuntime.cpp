#include "runtime/RebornCefHostRuntime.h"
#include <utility>
#include "include/cef_app.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "router/NavigationIpcContract.h"

namespace phase75c {
using namespace phase75;
using namespace phase75::ipc;

RebornCefHostRuntime::RebornCefHostRuntime()
    : router_(std::make_shared<NavigationRouter>(
          [](uint32_t, const std::string&, std::string*) { return true; },
          [] { return GetTickCount64(); })),
      nav_(std::make_unique<phase73e::BrowserNavigationController>(&manager_)),
      bridge_(std::make_unique<RebornNavigationBridge>(router_, nav_.get(), &manager_)) {}

RebornCefHostRuntime::~RebornCefHostRuntime() { Shutdown(); }

RuntimeStatus RebornCefHostRuntime::Configure(const RuntimeConfig& cfg) {
  config_ = cfg;
  auto lc = phase73e::MakeDefaultLifecycleConfig(cfg.exe_dir);
  std::string err;
  if (!cef_runtime_.Configure(lc, &err)) return {false, "CEF configure failed: " + err};
  return {true, "configured"};
}

RuntimeStatus RebornCefHostRuntime::Initialize(void* sandbox_info) {
  auto r = cef_runtime_.Initialize(sandbox_info);
  if (!r.ok) return {false, r.message};
  manager_.SetCefInitialized(true);
  initialized_ = true;
  return {true, r.message};
}

RuntimeStatus RebornCefHostRuntime::StartIpc() {
  if (!config_.enable_ipc) return {true, "ipc disabled"};
  if (config_.pipe_name.empty() || config_.session_key.size() != kSessionKeySize) {
    return {false, "invalid ipc config"};
  }
  IpcSecurityPolicy policy;
  policy.reject_duplicate_pid = false; // allow controlled local test client in same user session
  server_ = std::make_unique<IpcServer>(config_.pipe_name, config_.session_key, policy);
  if (!server_->Start(this)) return {false, "ipc server start failed"};
  // Publish per-user DPAPI bootstrap for BHO-side discovery (no registry writes).
  bootstrap_path_ = phase75::ipc::DefaultBootstrapPath();
  phase75::ipc::IpcBootstrapData bd;
  bd.pipe_name = server_->PipeName();
  bd.protected_key = server_->ProtectedKeyForTest();
  std::string berr;
  if (!bootstrap_path_.empty() && !phase75::ipc::WriteBootstrapFile(bootstrap_path_, bd, &berr)) {
    server_->Stop();
    server_.reset();
    return {false, "ipc bootstrap publish failed: " + berr};
  }
  return {true, "ipc listening"};
}

RuntimeStatus RebornCefHostRuntime::CreateInitialBrowser(HWND parent, const RECT& bounds) {
  phase73e::BrowserCreateRequest req;
  req.url = config_.initial_url.empty() ? "about:blank" : config_.initial_url;
  req.parent_hwnd = parent;
  req.bounds = bounds;
  auto r = manager_.CreateBrowser(req);
  if (!r.ok) return {false, r.message};
  initial_browser_id_ = r.instance_id;
  return {true, r.message};
}

void RebornCefHostRuntime::RunMessageLoopFor(uint32_t ms) {
  const uint64_t end = GetTickCount64() + ms;
  while (GetTickCount64() < end) {
    CefDoMessageLoopWork();
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    Sleep(10);
  }
}

IpcMessage RebornCefHostRuntime::MakeReply(const IpcMessage& req, MessageType type,
                                           uint64_t session_id, const std::string& status,
                                           const std::string& error) {
  NavigationIpcMessage c;
  c.ticket_id = req.ticket_id;
  c.browser_instance_id = req.browser_instance_id;
  c.url = req.payload;
  c.status = status;
  c.error = error;
  std::string payload;
  (void)EncodeNavigationPayload(c, &payload);
  IpcMessage out;
  out.type = type;
  out.message_id = NewMessageId();
  out.session_id = session_id;
  out.ticket_id = req.ticket_id;
  out.browser_instance_id = req.browser_instance_id;
  out.payload = std::move(payload);
  return out;
}

RuntimeStatus RebornCefHostRuntime::HandleNavigationRequest(const IpcMessage& msg, uint64_t session_id,
                                                            std::optional<IpcMessage>* response) {
  if (!response) return {false, "null response"};
  *response = std::nullopt;
  if (msg.type == MessageType::kBrowserInstance) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = browser_sessions_.find(msg.browser_instance_id);
    if (it != browser_sessions_.end() && it->second != session_id) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    browser_sessions_[msg.browser_instance_id] = session_id;
    return {true, "browser registered"};
  }
  if (msg.type != MessageType::kNavigationRequest) return {true, "ignored"};

  if (!IsValidNavigationUrl(msg.payload)) {
    *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "invalid navigation url");
    return {true, "invalid"};
  }

  // Ticket ownership/duplicate checks (same rules as Phase 7.5.3A host bridge).
  {
    std::lock_guard<std::mutex> l(mu_);
    auto it = browser_sessions_.find(msg.browser_instance_id);
    if (it != browser_sessions_.end() && it->second != session_id) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    if (seen_tickets_.count(msg.ticket_id) != 0 || ticket_sessions_.count(msg.ticket_id) != 0) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "duplicate navigation request");
      return {true, "duplicate"};
    }
  }

  std::string nav_error;
  bool ok = false;
  uint64_t ticket_id = msg.ticket_id;
  if (ticket_id != 0) {
    ok = bridge_->NavigateExistingTicket(ticket_id, msg.browser_instance_id, msg.payload, &nav_error);
  } else {
    // Standalone/runtime mode: create ticket through authoritative router, then navigate.
    ticket_id = bridge_->NavigateNewTicket(msg.browser_instance_id, msg.payload, &nav_error);
    ok = (ticket_id != 0);
  }
  IpcMessage req = msg;
  req.ticket_id = ticket_id;

  if (!ok) {
    *response = MakeReply(req, MessageType::kNavigationRejected, session_id, "rejected", nav_error.empty() ? "navigation failed" : nav_error);
    return {true, "rejected"};
  }

  {
    std::lock_guard<std::mutex> l(mu_);
    seen_tickets_.insert(ticket_id);
    ticket_sessions_[ticket_id] = session_id;
    browser_sessions_[req.browser_instance_id] = session_id;
    processed_requests_++;
  }
  *response = MakeReply(req, MessageType::kNavigationAccepted, session_id, "accepted", "");
  return {true, "accepted"};
}

std::optional<IpcMessage> RebornCefHostRuntime::OnMessage(const IpcMessage& msg,
                                                          const ProcessIdentity& /*client*/,
                                                          uint64_t session_id) {
  std::optional<IpcMessage> response;
  (void)HandleNavigationRequest(msg, session_id, &response);
  if (response.has_value()) {
    // Correlation is set by server; keep message_id 0 here.
  }
  // Complete/fail messages update router state.
  if (msg.type == MessageType::kNavigationCompleted) {
    bridge_->CompleteTicket(msg.ticket_id);
  } else if (msg.type == MessageType::kNavigationFailed) {
    NavigationIpcMessage c;
    std::string reason = DecodeNavigationPayload(msg.payload, &c) && !c.error.empty() ? c.error : msg.payload;
    bridge_->FailTicket(msg.ticket_id, reason);
  }
  return response;
}

void RebornCefHostRuntime::OnSessionOpened(uint64_t, const ProcessIdentity&) {}
void RebornCefHostRuntime::OnSessionClosed(uint64_t session_id, const ProcessIdentity&) {
  std::lock_guard<std::mutex> l(mu_);
  for (auto it = browser_sessions_.begin(); it != browser_sessions_.end();) {
    it = (it->second == session_id) ? browser_sessions_.erase(it) : std::next(it);
  }
  for (auto it = ticket_sessions_.begin(); it != ticket_sessions_.end();) {
    if (it->second == session_id) { seen_tickets_.erase(it->first); it = ticket_sessions_.erase(it); }
    else ++it;
  }
}

std::string RebornCefHostRuntime::PipeName() const {
  return server_ ? server_->PipeName() : config_.pipe_name;
}

void RebornCefHostRuntime::Shutdown() {
  if (server_) { server_->Stop(); server_.reset(); }
  if (!bootstrap_path_.empty()) { phase75::ipc::DeleteBootstrapFile(bootstrap_path_); bootstrap_path_.clear(); }
  if (initialized_) {
    manager_.SetCefShuttingDown(true);
    (void)manager_.CloseAllBrowsers();
    // Allow close callbacks to process.
    for (int i = 0; i < 50 && !manager_.AllClosed(); ++i) {
      CefDoMessageLoopWork();
      Sleep(10);
    }
    (void)cef_runtime_.Shutdown();
    initialized_ = false;
  }
}

} // namespace phase75c



