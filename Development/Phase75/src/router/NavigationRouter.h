#pragma once
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include "router/NavigationTicket.h"

namespace phase75 {

struct RouterResult { bool ok=false; std::string message; uint64_t ticket_id=0; };

class NavigationRouter {
 public:
  using NavigateFn = std::function<bool(uint32_t browser_instance, const std::string& url, std::string* error)>;

  explicit NavigationRouter(NavigateFn navigate_fn);

  RouterResult CreateAndRoute(uint32_t browser_instance, const std::string& url);
  RouterResult Cancel(uint64_t ticket_id, const std::string& reason);
  std::optional<NavigationTicket> Get(uint64_t ticket_id) const;
  size_t TicketCount() const;

 private:
  bool IsAllowedUrl(const std::string& url) const;

  NavigateFn navigate_fn_;
  mutable std::mutex mu_;
  uint64_t next_id_ = 1;
  std::unordered_map<uint64_t, NavigationTicket> tickets_;
};

} // namespace phase75
