#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include "ipc/IpcServer.h"
#include "router/NavigationRouter.h"

namespace phase75::ipc {

// Host-side IPC handler prepared for the Phase 7.3E CEF infrastructure.
// Performs ticket lookup, browser-instance binding, navigation request handling
// and response delivery. Does NOT launch or render CEF and does NOT own a second
// navigation router: it uses the injected existing NavigationRouter.
class CefHostIpcBridge : public IpcServer::Handler {
 public:
  explicit CefHostIpcBridge(std::shared_ptr<NavigationRouter> router, bool allow_external_ticket_creation = false);

  std::optional<IpcMessage> OnMessage(const IpcMessage& msg,
                                      const ProcessIdentity& client,
                                      uint64_t session_id) override;
  void OnSessionOpened(uint64_t session_id, const ProcessIdentity& client) override;
  void OnSessionClosed(uint64_t session_id, const ProcessIdentity& client) override;

  size_t ActiveBrowsersForTest() const;
  size_t ProcessedRequestsForTest() const;

 private:
  std::shared_ptr<NavigationRouter> router_;
  bool allow_external_ticket_creation_ = false;
  mutable std::mutex mu_;
  std::unordered_map<uint32_t, uint64_t> browser_sessions_;
  std::unordered_map<uint64_t, uint64_t> ticket_sessions_;
  std::unordered_set<uint64_t> seen_tickets_;
  // External mode: dedupe by (session,browser,client_correlation_ticket).
  std::unordered_set<std::string> seen_client_requests_;
  size_t processed_requests_ = 0;
};

} // namespace phase75::ipc


