#include "router/NavigationRouter.h"
#include <algorithm>
#include <cctype>

namespace phase75 {
namespace {
std::string ToLower(std::string s){ for(char& c:s) c=(char)std::tolower((unsigned char)c); return s; }
bool StartsWith(const std::string& s, const std::string& p){ return s.size()>=p.size() && s.compare(0,p.size(),p)==0; }
}

NavigationRouter::NavigationRouter(NavigateFn navigate_fn, ClockFn clock)
    : navigate_fn_(std::move(navigate_fn)), clock_(std::move(clock)) {}

uint64_t NavigationRouter::NowMs() const {
  if (clock_) return clock_();
  return 0; // 0 means clock not provided; expiry/duplicate windows only enforced when ticks are known.
}

bool NavigationRouter::IsAllowedUrl(const std::string& url) const {
  if (url.empty()) return false;
  for (unsigned char c : url) { if (c <= 0x20 || c==0x7f) return false; }
  const std::string l = ToLower(url);
  if (StartsWith(l, "javascript:") || StartsWith(l, "vbscript:") || StartsWith(l, "data:text/html")) return false;
  return StartsWith(l, "http://") || StartsWith(l, "https://") || StartsWith(l, "file://") || StartsWith(l, "about:blank");
}

void NavigationRouter::ExpireLocked(uint64_t now_ms) {
  if (now_ms == 0 || ticket_ttl_ms_ == 0) return;
  for (auto& kv : tickets_) {
    auto& t = kv.second;
    if ((t.state == TicketState::kCreated || t.state == TicketState::kRouted) && t.created_tick_ms != 0) {
      if (now_ms >= t.created_tick_ms && (now_ms - t.created_tick_ms) > ticket_ttl_ms_) {
        t.state = TicketState::kExpired;
        t.reason = "expired";
      }
    }
  }
}

RouterResult NavigationRouter::CreateAndRoute(uint32_t browser_instance, const std::string& url) {
  RouterResult r;
  if (browser_instance == 0) { r.message = "invalid browser instance"; return r; }
  if (!IsAllowedUrl(url)) { r.message = "url rejected"; return r; }
  NavigationTicket t;
  {
    std::lock_guard<std::mutex> lock(mu_);
    const uint64_t now = NowMs();
    ExpireLocked(now);
    t.id = next_id_++;
    t.browser_instance = browser_instance;
    t.url = url;
    t.state = TicketState::kCreated;
    t.created_tick_ms = now;
    t.last_seen_tick_ms = now;
    tickets_[t.id] = t;
  }
  std::string err;
  bool navOk = navigate_fn_ ? navigate_fn_(browser_instance, url, &err) : false;
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(t.id);
  if (it == tickets_.end()) { r.message = "ticket lost"; return r; }
  if (!navOk) {
    it->second.state = TicketState::kFailed;
    it->second.reason = err.empty() ? "navigation failed" : err;
    r.message = it->second.reason; r.ticket_id = t.id; return r;
  }
  it->second.state = TicketState::kRouted;
  r.ok = true; r.message = "routed"; r.ticket_id = t.id; return r;
}

RouterDecision NavigationRouter::HandleBeforeNavigate2(const NavigationEvent& ev) {
  RouterDecision d;
  if (ev.browser_instance == 0) { d.decision = RouteDecision::kReject; d.message = "invalid browser instance"; return d; }
  if (!IsAllowedUrl(ev.url)) { d.decision = RouteDecision::kReject; d.message = "url rejected"; return d; }

  std::lock_guard<std::mutex> lock(mu_);
  const uint64_t now = ev.tick_ms != 0 ? ev.tick_ms : NowMs();
  ExpireLocked(now);

  // Duplicate/loop detection: same browser + same URL + active ticket within window.
  for (auto& kv : tickets_) {
    auto& t = kv.second;
    if (t.browser_instance != ev.browser_instance || t.url != ev.url) continue;
    if (t.state == TicketState::kCompleted || t.state == TicketState::kFailed ||
        t.state == TicketState::kCancelled || t.state == TicketState::kExpired) continue;
    if (duplicate_window_ms_ != 0 && t.last_seen_tick_ms != 0 && now != 0 && now >= t.last_seen_tick_ms &&
        (now - t.last_seen_tick_ms) <= duplicate_window_ms_) {
      t.last_seen_tick_ms = now;
      d.decision = RouteDecision::kAllowBrowser; // no re-route/cancel loop
      d.ticket_id = t.id;
      d.message = "duplicate navigation event";
      return d;
    }
    // Active ticket outside duplicate window (redirect/repeat): refresh timestamp, do not re-route.
    t.last_seen_tick_ms = now;
    d.decision = RouteDecision::kAllowBrowser;
    d.ticket_id = t.id;
    d.message = "existing active ticket";
    return d;
  }

  // New navigation event: create ticket and consult router callback.
  NavigationTicket t;
  t.id = next_id_++;
  t.browser_instance = ev.browser_instance;
  t.url = ev.url;
  t.state = TicketState::kCreated;
  t.is_top_level = ev.is_top_level;
  t.target_frame = ev.target_frame;
  t.created_tick_ms = now;
  t.last_seen_tick_ms = now;
  tickets_[t.id] = t;

  std::string err;
  bool navOk = navigate_fn_ ? navigate_fn_(ev.browser_instance, ev.url, &err) : false;
  auto it = tickets_.find(t.id);
  if (it == tickets_.end()) { d.decision = RouteDecision::kReject; d.message = "ticket lost"; return d; }
  if (!navOk) {
    // Router did not authorize routing (or route failed). Do NOT cancel browser navigation.
    it->second.state = TicketState::kFailed;
    it->second.reason = err.empty() ? "navigation not routed" : err;
    d.decision = RouteDecision::kAllowBrowser;
    d.ticket_id = t.id;
    d.message = it->second.reason;
    return d;
  }

  it->second.state = TicketState::kRouted;
  d.decision = RouteDecision::kCancelAndRouteToCef;
  d.ticket_id = t.id;
  d.message = "routed to cef";
  return d;
}

RouterResult NavigationRouter::Cancel(uint64_t ticket_id, const std::string& reason) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return {false, "ticket not found", 0};
  if (it->second.state == TicketState::kCompleted || it->second.state == TicketState::kFailed || it->second.state == TicketState::kExpired) return {false, "ticket already final", ticket_id};
  it->second.state = TicketState::kCancelled;
  it->second.reason = reason;
  return {true, "cancelled", ticket_id};
}

RouterResult NavigationRouter::Complete(uint64_t ticket_id) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return {false, "ticket not found", 0};
  if (it->second.state == TicketState::kCancelled || it->second.state == TicketState::kFailed || it->second.state == TicketState::kExpired) return {false, "ticket not completable", ticket_id};
  it->second.state = TicketState::kCompleted;
  return {true, "completed", ticket_id};
}

RouterResult NavigationRouter::Fail(uint64_t ticket_id, const std::string& reason) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return {false, "ticket not found", 0};
  if (it->second.state == TicketState::kCompleted) return {false, "ticket already final", ticket_id};
  it->second.state = TicketState::kFailed;
  it->second.reason = reason;
  return {true, "failed", ticket_id};
}

std::optional<NavigationTicket> NavigationRouter::Get(uint64_t ticket_id) const {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return std::nullopt;
  return it->second;
}
size_t NavigationRouter::TicketCount() const { std::lock_guard<std::mutex> lock(mu_); return tickets_.size(); }

} // namespace phase75