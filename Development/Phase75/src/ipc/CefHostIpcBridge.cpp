#include "ipc/CefHostIpcBridge.h"
#include <iterator>

namespace phase75::ipc {

CefHostIpcBridge::CefHostIpcBridge(std::shared_ptr<NavigationRouter> router)
    : router_(std::move(router)) {}

std::optional<IpcMessage> CefHostIpcBridge::OnMessage(const IpcMessage& msg,
                                                      const ProcessIdentity& /*client*/,
                                                      uint64_t session_id) {
  auto reply = [&](MessageType type, const std::string& status, const std::string& error) {
    NavigationIpcMessage c;
    c.ticket_id = msg.ticket_id;
    c.browser_instance_id = msg.browser_instance_id;
    c.url = (type == MessageType::kNavigationRequest) ? msg.payload : "";
    c.status = status;
    c.error = error;
    std::string payload;
    if (!EncodeNavigationPayload(c, &payload)) payload = error.substr(0, 256);
    IpcMessage out;
    out.type = type;
    out.message_id = NewMessageId();
    out.session_id = session_id;
    out.ticket_id = msg.ticket_id;
    out.browser_instance_id = msg.browser_instance_id;
    out.payload = std::move(payload);
    return out;
  };

  if (msg.type == MessageType::kBrowserInstance) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = browser_sessions_.find(msg.browser_instance_id);
    if (it != browser_sessions_.end() && it->second != session_id) {
      return reply(MessageType::kNavigationRejected, "rejected", "browser owned by another session");
    }
    browser_sessions_[msg.browser_instance_id] = session_id;
    return std::nullopt;
  }

  if (msg.type == MessageType::kNavigationRequest) {
    if (!router_) return reply(MessageType::kNavigationRejected, "rejected", "router unavailable");
    NavigationIpcMessage contract;
    if (!DecodeNavigationPayload(msg.payload, &contract) ||
        contract.url != msg.payload || contract.ticket_id != msg.ticket_id ||
        contract.browser_instance_id != msg.browser_instance_id) {
      return reply(MessageType::kNavigationRejected, "rejected", "invalid navigation payload");
    }
    const auto ticket = router_->Get(msg.ticket_id);
    if (!ticket.has_value()) {
      return reply(MessageType::kNavigationRejected, "rejected", "ticket not found");
    }
    if (ticket->browser_instance != msg.browser_instance_id || ticket->url != msg.payload) {
      return reply(MessageType::kNavigationRejected, "rejected", "ticket identity mismatch");
    }
    if (ticket->state != TicketState::kCreated && ticket->state != TicketState::kRouted) {
      return reply(MessageType::kNavigationRejected, "rejected", "ticket not active");
    }
    {
      std::lock_guard<std::mutex> l(mu_);
      auto it = browser_sessions_.find(msg.browser_instance_id);
      if (it != browser_sessions_.end() && it->second != session_id) {
        return reply(MessageType::kNavigationRejected, "rejected", "browser owned by another session");
      }
      if (seen_tickets_.count(msg.ticket_id) != 0 || ticket_sessions_.count(msg.ticket_id) != 0) {
        return reply(MessageType::kNavigationRejected, "rejected", "duplicate navigation request");
      }
      if (seen_tickets_.size() >= 4096) {
        return reply(MessageType::kNavigationRejected, "rejected", "ticket cache full");
      }
      seen_tickets_.insert(msg.ticket_id);
      ticket_sessions_[msg.ticket_id] = session_id;
      browser_sessions_[msg.browser_instance_id] = session_id;
      processed_requests_++;
    }
    return reply(MessageType::kNavigationAccepted, "accepted", "");
  }

  if (msg.type == MessageType::kNavigationCompleted) {
    if (router_) (void)router_->Complete(msg.ticket_id);
    return std::nullopt;
  }
  if (msg.type == MessageType::kNavigationFailed) {
    NavigationIpcMessage c;
    const std::string reason = DecodeNavigationPayload(msg.payload, &c) && !c.error.empty()
                                   ? c.error : msg.payload;
    if (router_) (void)router_->Fail(msg.ticket_id, reason);
    return std::nullopt;
  }
  return std::nullopt;
}

void CefHostIpcBridge::OnSessionOpened(uint64_t /*session_id*/,
                                       const ProcessIdentity& /*client*/) {}

void CefHostIpcBridge::OnSessionClosed(uint64_t session_id, const ProcessIdentity& /*client*/) {
  std::lock_guard<std::mutex> l(mu_);
  for (auto it = browser_sessions_.begin(); it != browser_sessions_.end();) {
    it = (it->second == session_id) ? browser_sessions_.erase(it) : std::next(it);
  }
  for (auto it = ticket_sessions_.begin(); it != ticket_sessions_.end();) {
    if (it->second == session_id) {
      seen_tickets_.erase(it->first);
      it = ticket_sessions_.erase(it);
    } else {
      ++it;
    }
  }
}

size_t CefHostIpcBridge::ActiveBrowsersForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  return browser_sessions_.size();
}

size_t CefHostIpcBridge::ProcessedRequestsForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  return processed_requests_;
}

} // namespace phase75::ipc
