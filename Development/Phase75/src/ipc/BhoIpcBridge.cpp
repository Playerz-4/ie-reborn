#include "ipc/BhoIpcBridge.h"
#include <vector>

namespace phase75::ipc {

BhoIpcBridge::BhoIpcBridge(std::shared_ptr<NavigationRouter> router, const BhoIpcConfig& config)
    : router_(std::move(router)),
      client_(std::make_shared<IpcClient>(config.pipe_name, config.connect_timeout_ms,
                                         config.io_timeout_ms)),
      protected_key_(config.protected_key), request_timeout_ms_(config.request_timeout_ms) {}

BhoIpcBridge::BhoIpcBridge(std::shared_ptr<NavigationRouter> router,
                           std::shared_ptr<IpcClient> client,
                           uint32_t request_timeout_ms)
    : router_(std::move(router)), client_(std::move(client)),
      request_timeout_ms_(request_timeout_ms) {}

BhoIpcBridge::~BhoIpcBridge() { Stop(); }

void BhoIpcBridge::Start() {
  if (running_.exchange(true)) return;
  try {
    connect_thread_ = std::thread(&BhoIpcBridge::ConnectThread, this, protected_key_);
    monitor_thread_ = std::thread(&BhoIpcBridge::MonitorLoop, this);
  } catch (...) {
    Stop();
  }
}

void BhoIpcBridge::Stop() {
  running_.store(false);
  monitor_cv_.notify_all();
  if (client_) client_->Disconnect();
  if (connect_thread_.joinable() && connect_thread_.get_id() != std::this_thread::get_id()) {
    connect_thread_.join();
  }
  if (monitor_thread_.joinable() && monitor_thread_.get_id() != std::this_thread::get_id()) {
    monitor_thread_.join();
  }
  {
    std::lock_guard<std::mutex> l(mu_);
    FailInFlightLocked("ipc stopped", 0);
  }
}

void BhoIpcBridge::ConnectThread(const std::string& protected_key) {
  if (!client_ || protected_key.empty()) return;
  // Bounded retries only while running; never blocks the browser UI thread.
  for (int attempt = 0; attempt < 3 && running_.load() && !client_->IsConnected(); ++attempt) {
    if (client_->Connect(protected_key,
                         [this](const IpcMessage& m) { OnResponse(m); },
                         [this](const std::string& r) { OnDisconnect(r); })) {
      return;
    }
    if (!running_.load()) break;
    Sleep(50);
  }
}

void BhoIpcBridge::MonitorLoop() {
  while (running_.load()) {
    {
      std::unique_lock<std::mutex> l(mu_);
      monitor_cv_.wait_for(l, std::chrono::milliseconds(50), [&] { return !running_.load(); });
      if (!running_.load()) break;
      const uint64_t now = GetTickCount64();
      std::vector<uint64_t> expired;
      for (const auto& kv : in_flight_) {
        if (now >= kv.second.deadline_ms) expired.push_back(kv.first);
      }
      for (uint64_t ticket : expired) {
        in_flight_.erase(ticket);
        if (router_) (void)router_->Fail(ticket, "ipc request timeout");
      }
    }
  }
}

void BhoIpcBridge::FailInFlightLocked(const std::string& reason, uint32_t browser_instance_filter) {
  std::vector<uint64_t> ids;
  for (const auto& kv : in_flight_) {
    if (browser_instance_filter == 0 || kv.second.browser_instance == browser_instance_filter) {
      ids.push_back(kv.first);
    }
  }
  for (uint64_t id : ids) {
    in_flight_.erase(id);
    if (router_) (void)router_->Fail(id, reason);
  }
}

void BhoIpcBridge::OnDisconnect(const std::string& reason) {
  std::lock_guard<std::mutex> l(mu_);
  FailInFlightLocked("ipc disconnected: " + reason, 0);
}

void BhoIpcBridge::OnResponse(const IpcMessage& msg) {
  std::lock_guard<std::mutex> l(mu_);
  auto it = in_flight_.find(msg.ticket_id);
  if (it == in_flight_.end()) return;
  const uint64_t ticket_id = msg.ticket_id;
  in_flight_.erase(it);
  if (!router_) return;
  if (msg.type == MessageType::kNavigationAccepted || msg.type == MessageType::kNavigationCompleted) {
    (void)router_->Complete(ticket_id);
  } else if (msg.type == MessageType::kNavigationRejected || msg.type == MessageType::kNavigationFailed) {
    NavigationIpcMessage contract;
    std::string error = msg.payload;
    if (DecodeNavigationPayload(msg.payload, &contract) && !contract.error.empty()) {
      error = contract.error;
    }
    (void)router_->Fail(ticket_id, error.empty() ? "navigation rejected" : error);
  }
}

bool BhoIpcBridge::SendNavigationRequest(uint64_t ticket_id, uint32_t browser_instance_id,
                                         const std::string& url) {
  if (ticket_id == 0 || browser_instance_id == 0 || !IsValidNavigationUrl(url)) return false;
  if (!client_ || !client_->IsConnected()) {
    if (router_) (void)router_->Fail(ticket_id, "ipc unavailable");
    return false;
  }
  const uint64_t session_id = client_->SessionId();
  if (session_id == 0) {
    if (router_) (void)router_->Fail(ticket_id, "ipc unavailable");
    return false;
  }
  {
    std::lock_guard<std::mutex> l(mu_);
    if (in_flight_.count(ticket_id) != 0) return false; // duplicate request suppression
    if (seen_tickets_.count(ticket_id) != 0) return false; // already sent/completed/failed
  }
  if (router_) {
    const auto ticket = router_->Get(ticket_id);
    if (!ticket.has_value()) return false;
    if (ticket->state != TicketState::kCreated && ticket->state != TicketState::kRouted) {
      return false;
    }
  }
  IpcMessage msg;
  msg.type = MessageType::kNavigationRequest;
  msg.message_id = NewMessageId();
  msg.session_id = session_id;
  msg.ticket_id = ticket_id;
  msg.browser_instance_id = browser_instance_id;
  msg.payload = url; // protocol payload for navigation request is the URL
  {
    std::lock_guard<std::mutex> l(mu_);
    if (in_flight_.count(ticket_id) != 0 || seen_tickets_.count(ticket_id) != 0) return false;
    if (!client_->SendAsync(msg)) {
      FailInFlightLocked("ipc unavailable", 0);
      if (router_) (void)router_->Fail(ticket_id, "ipc unavailable");
      return false;
    }
    seen_tickets_.insert(ticket_id);
    InFlight rec;
    rec.browser_instance = browser_instance_id;
    rec.message_id = msg.message_id;
    rec.deadline_ms = GetTickCount64() + request_timeout_ms_;
    in_flight_[ticket_id] = rec;
  }
  return true;
}

bool BhoIpcBridge::ReportCompleted(uint64_t ticket_id, uint32_t browser_instance_id) {
  if (!client_ || !client_->IsConnected() || ticket_id == 0 || browser_instance_id == 0) return false;
  NavigationIpcMessage c{ticket_id, browser_instance_id, "", "completed", ""};
  std::string payload;
  if (!EncodeNavigationPayload(c, &payload)) return false;
  IpcMessage msg;
  msg.type = MessageType::kNavigationCompleted;
  msg.message_id = NewMessageId();
  msg.session_id = client_->SessionId();
  msg.ticket_id = ticket_id;
  msg.browser_instance_id = browser_instance_id;
  msg.payload = std::move(payload);
  return client_->SendAsync(msg);
}

bool BhoIpcBridge::ReportFailed(uint64_t ticket_id, uint32_t browser_instance_id,
                                const std::string& error) {
  if (!client_ || !client_->IsConnected() || ticket_id == 0 || browser_instance_id == 0) return false;
  NavigationIpcMessage c{ticket_id, browser_instance_id, "", "failed", error};
  std::string payload;
  if (!EncodeNavigationPayload(c, &payload)) return false;
  IpcMessage msg;
  msg.type = MessageType::kNavigationFailed;
  msg.message_id = NewMessageId();
  msg.session_id = client_->SessionId();
  msg.ticket_id = ticket_id;
  msg.browser_instance_id = browser_instance_id;
  msg.payload = std::move(payload);
  return client_->SendAsync(msg);
}

bool BhoIpcBridge::SendBrowserInstance(uint32_t browser_instance_id) {
  if (!client_ || !client_->IsConnected() || browser_instance_id == 0) return false;
  IpcMessage msg;
  msg.type = MessageType::kBrowserInstance;
  msg.message_id = NewMessageId();
  msg.session_id = client_->SessionId();
  msg.browser_instance_id = browser_instance_id;
  msg.payload = "bho";
  return client_->SendAsync(msg);
}

void BhoIpcBridge::OnBrowserShutdown(uint32_t browser_instance_id) {
  if (browser_instance_id == 0) return;
  {
    std::lock_guard<std::mutex> l(mu_);
    FailInFlightLocked("browser shutdown", browser_instance_id);
  }
  SendBrowserInstance(browser_instance_id);
}

size_t BhoIpcBridge::InFlightCountForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  return in_flight_.size();
}

void BhoIpcBridge::SetRequestTimeoutMsForTest(uint32_t ms) {
  std::lock_guard<std::mutex> l(mu_);
  request_timeout_ms_ = ms;
}

} // namespace phase75::ipc
