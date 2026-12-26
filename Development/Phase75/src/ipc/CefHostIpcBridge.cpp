#include "ipc/CefHostIpcBridge.h"
#include <iterator>

namespace phase75::ipc {

CefHostIpcBridge::CefHostIpcBridge(std::shared_ptr<NavigationRouter> router, bool allow_external_ticket_creation)
    : router_(std::move(router)), allow_external_ticket_creation_(allow_external_ticket_creation) {}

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
    // Navigation request payload is the validated URL; ticket and browser IDs
    // are carried in the 40-byte wire header.
    if (!IsValidNavigationUrl(msg.payload)) {
      return reply(MessageType::kNavigationRejected, "rejected", "invalid navigation url");
    }
    const std::string client_corr_key = std::to_string(session_id) + ":" +
        std::to_string(msg.browser_instance_id) + ":" + std::to_string(msg.ticket_id);
    std::optional<NavigationTicket> ticket;
    uint64_t effective_ticket = msg.ticket_id;
    if (allow_external_ticket_creation_) {
      // External agent mode: host owns ticket creation. Client ticket_id is a
      // correlation id only; never reuse it as a router ticket key.
      {
        std::lock_guard<std::mutex> l(mu_);
        if (seen_client_requests_.count(client_corr_key) != 0) {
          return reply(MessageType::kNavigationRejected, "rejected", "duplicate navigation request");
        }
      }
      RouterResult created = router_->CreateAndRoute(msg.browser_instance_id, msg.payload);
      if (!created.ok && created.ticket_id == 0) {
        return reply(MessageType::kNavigationRejected, "rejected", created.message.empty() ? "router rejected" : created.message);
      }
      effective_ticket = created.ticket_id;
      ticket = router_->Get(effective_ticket);
      if (!ticket.has_value()) {
        return reply(MessageType::kNavigationRejected, "rejected", "created ticket missing");
      }
    } else {
      ticket = router_->Get(msg.ticket_id);
      if (!ticket.has_value()) {
        return reply(MessageType::kNavigationRejected, "rejected", "ticket not found");
      }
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
      if (seen_tickets_.count(effective_ticket) != 0 || ticket_sessions_.count(effective_ticket) != 0) {
        return reply(MessageType::kNavigationRejected, "rejected", "duplicate navigation request");
      }
      if (allow_external_ticket_creation_) {
        if (seen_client_requests_.count(client_corr_key) != 0) {
          return reply(MessageType::kNavigationRejected, "rejected", "duplicate navigation request");
        }
        if (seen_client_requests_.size() >= 4096) {
          return reply(MessageType::kNavigationRejected, "rejected", "request cache full");
        }
        seen_client_requests_.insert(client_corr_key);
      }
      if (seen_tickets_.size() >= 4096) {
        return reply(MessageType::kNavigationRejected, "rejected", "ticket cache full");
      }
      seen_tickets_.insert(effective_ticket);
      ticket_sessions_[effective_ticket] = session_id;
      browser_sessions_[msg.browser_instance_id] = session_id;
      processed_requests_++;
    }
    // Reply: keep client correlation ticket_id in ack for client-side matching;
    // host-owned router ticket is tracked internally.
    NavigationIpcMessage c;
    c.ticket_id = msg.ticket_id;
    c.browser_instance_id = msg.browser_instance_id;
    c.url = "";
    c.status = "accepted";
    c.error = "";
    std::string payload;
    (void)EncodeNavigationPayload(c, &payload);
    IpcMessage out;
    out.type = MessageType::kNavigationAccepted;
    out.message_id = NewMessageId();
    out.session_id = session_id;
    out.ticket_id = msg.ticket_id; // client correlation id
    out.browser_instance_id = msg.browser_instance_id;
    out.payload = std::move(payload);
    return out;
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
  const std::string prefix = std::to_string(session_id) + ":";
  for (auto it = seen_client_requests_.begin(); it != seen_client_requests_.end();) {
    if (it->rfind(prefix, 0) == 0) it = seen_client_requests_.erase(it);
    else ++it;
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




