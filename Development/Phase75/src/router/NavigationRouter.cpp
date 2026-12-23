#include "router/NavigationRouter.h"
#include <algorithm>
#include <cctype>

namespace phase75 {
namespace {
std::string ToLower(std::string s){ for(char& c:s) c=(char)std::tolower((unsigned char)c); return s; }
bool StartsWith(const std::string& s, const std::string& p){ return s.size()>=p.size() && s.compare(0,p.size(),p)==0; }
}

NavigationRouter::NavigationRouter(NavigateFn navigate_fn) : navigate_fn_(std::move(navigate_fn)) {}

bool NavigationRouter::IsAllowedUrl(const std::string& url) const {
  if (url.empty()) return false;
  for (unsigned char c : url) { if (c <= 0x20 || c==0x7f) return false; }
  const std::string l = ToLower(url);
  if (StartsWith(l, "javascript:") || StartsWith(l, "vbscript:") || StartsWith(l, "data:text/html")) return false;
  return StartsWith(l, "http://") || StartsWith(l, "https://") || StartsWith(l, "file://") || StartsWith(l, "about:blank");
}

RouterResult NavigationRouter::CreateAndRoute(uint32_t browser_instance, const std::string& url) {
  RouterResult r;
  if (browser_instance == 0) { r.message = "invalid browser instance"; return r; }
  if (!IsAllowedUrl(url)) { r.message = "url rejected"; return r; }
  NavigationTicket t;
  {
    std::lock_guard<std::mutex> lock(mu_);
    t.id = next_id_++;
    t.browser_instance = browser_instance;
    t.url = url;
    t.state = TicketState::kCreated;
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

RouterResult NavigationRouter::Cancel(uint64_t ticket_id, const std::string& reason) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return {false, "ticket not found", 0};
  if (it->second.state == TicketState::kCompleted || it->second.state == TicketState::kFailed) return {false, "ticket already final", ticket_id};
  it->second.state = TicketState::kCancelled;
  it->second.reason = reason;
  return {true, "cancelled", ticket_id};
}

std::optional<NavigationTicket> NavigationRouter::Get(uint64_t ticket_id) const {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = tickets_.find(ticket_id);
  if (it == tickets_.end()) return std::nullopt;
  return it->second;
}
size_t NavigationRouter::TicketCount() const { std::lock_guard<std::mutex> lock(mu_); return tickets_.size(); }

} // namespace phase75
