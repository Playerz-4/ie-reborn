#include "runtime/RebornNavigationBridge.h"

namespace phase75c {

RebornNavigationBridge::RebornNavigationBridge(std::shared_ptr<phase75::NavigationRouter> router,
                                               phase73e::BrowserNavigationController* nav,
                                               phase73e::CefBrowserManager* manager)
    : router_(std::move(router)), nav_(nav), manager_(manager) {}

bool RebornNavigationBridge::ExecuteOnCef(uint32_t browser_instance_id, const std::string& url, std::string* error) {
  if (!nav_ || !manager_) { if (error) *error = "CEF navigation unavailable"; return false; }
  if (browser_instance_id == 0) { if (error) *error = "invalid browser instance"; return false; }
  const int id = static_cast<int>(browser_instance_id);
  auto inst = manager_->GetInstance(id);
  if (!inst) { if (error) *error = "browser instance not found"; return false; }
  phase73e::NavigationResult r = nav_->Navigate(id, url);
  if (!r.ok) { if (error) *error = r.message.empty() ? "CEF navigation failed" : r.message; return false; }
  return true;
}

bool RebornNavigationBridge::ValidateTicketForExecution(uint64_t ticket_id, uint32_t browser_instance_id,
                                                        const std::string& url, std::string* error) const {
  if (!router_) { if (error) *error = "router unavailable"; return false; }
  auto t = router_->Get(ticket_id);
  if (!t.has_value()) { if (error) *error = "ticket not found"; return false; }
  if (t->browser_instance != browser_instance_id) { if (error) *error = "ticket browser mismatch"; return false; }
  if (t->url != url) { if (error) *error = "ticket URL mismatch"; return false; }
  if (t->state != phase75::TicketState::kCreated && t->state != phase75::TicketState::kRouted) {
    if (error) *error = "ticket not active";
    return false;
  }
  return true;
}

uint64_t RebornNavigationBridge::NavigateNewTicket(uint32_t browser_instance_id, const std::string& url, std::string* error) {
  if (!router_) { if (error) *error = "router unavailable"; return 0; }
  phase75::NavigationEvent ev;
  ev.browser_instance = browser_instance_id;
  ev.url = url;
  ev.is_top_level = true;
  ev.tick_ms = GetTickCount64();
  const auto decision = router_->HandleBeforeNavigate2(ev);
  if (decision.decision != phase75::RouteDecision::kCancelAndRouteToCef || decision.ticket_id == 0) {
    if (error) *error = decision.message.empty() ? "router rejected navigation" : decision.message;
    return 0;
  }
  std::string nav_err;
  if (!ExecuteOnCef(browser_instance_id, url, &nav_err)) {
    (void)router_->Fail(decision.ticket_id, nav_err);
    if (error) *error = nav_err;
    return 0;
  }
  return decision.ticket_id;
}

bool RebornNavigationBridge::NavigateExistingTicket(uint64_t ticket_id, uint32_t browser_instance_id,
                                                    const std::string& url, std::string* error) {
  std::string v_err;
  if (!ValidateTicketForExecution(ticket_id, browser_instance_id, url, &v_err)) {
    if (error) *error = v_err;
    return false;
  }
  std::string nav_err;
  if (!ExecuteOnCef(browser_instance_id, url, &nav_err)) {
    if (router_) (void)router_->Fail(ticket_id, nav_err);
    if (error) *error = nav_err;
    return false;
  }
  return true;
}

bool RebornNavigationBridge::CompleteTicket(uint64_t ticket_id) {
  if (!router_) return false;
  return router_->Complete(ticket_id).ok;
}

bool RebornNavigationBridge::FailTicket(uint64_t ticket_id, const std::string& reason) {
  if (!router_) return false;
  return router_->Fail(ticket_id, reason).ok;
}

} // namespace phase75c

