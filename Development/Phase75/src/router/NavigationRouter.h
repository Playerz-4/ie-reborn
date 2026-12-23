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

enum class RouteDecision { kAllowBrowser, kCancelAndRouteToCef, kReject };

struct NavigationEvent {
  uint32_t browser_instance = 0;
  std::string url;
  bool is_top_level = true;
  std::wstring target_frame;
  uint64_t tick_ms = 0;
};

struct RouterDecision {
  RouteDecision decision = RouteDecision::kAllowBrowser;
  uint64_t ticket_id = 0;
  std::string message;
};

class NavigationRouter {
 public:
  using NavigateFn = std::function<bool(uint32_t browser_instance, const std::string& url, std::string* error)>;
  using ClockFn = std::function<uint64_t()>;

  explicit NavigationRouter(NavigateFn navigate_fn, ClockFn clock = {});

  RouterResult CreateAndRoute(uint32_t browser_instance, const std::string& url);
  RouterDecision HandleBeforeNavigate2(const NavigationEvent& ev);
  RouterResult Cancel(uint64_t ticket_id, const std::string& reason);
  RouterResult Complete(uint64_t ticket_id);
  RouterResult Fail(uint64_t ticket_id, const std::string& reason);
  std::optional<NavigationTicket> Get(uint64_t ticket_id) const;
  size_t TicketCount() const;
  void SetDuplicateWindowMs(uint64_t ms) { duplicate_window_ms_ = ms; }
  void SetTicketTtlMs(uint64_t ms) { ticket_ttl_ms_ = ms; }

 private:
  bool IsAllowedUrl(const std::string& url) const;
  uint64_t NowMs() const;
  void ExpireLocked(uint64_t now_ms);

  NavigateFn navigate_fn_;
  ClockFn clock_;
  mutable std::mutex mu_;
  uint64_t next_id_ = 1;
  uint64_t duplicate_window_ms_ = 2000;
  uint64_t ticket_ttl_ms_ = 30000;
  std::unordered_map<uint64_t, NavigationTicket> tickets_;
};

} // namespace phase75