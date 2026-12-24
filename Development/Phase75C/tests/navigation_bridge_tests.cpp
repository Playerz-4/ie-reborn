#include <windows.h>
#include <iostream>
#include <string>
#include "router/NavigationRouter.h"

static int g_fail = 0;
#define CHECK(name, cond) do { if (cond) { std::cout << "PASS: " << name << "\n"; } else { std::cout << "FAIL: " << name << "\n"; ++g_fail; } } while (0)

int main() {
  auto router = std::make_shared<phase75::NavigationRouter>(
      [](uint32_t, const std::string&, std::string*) { return true; },
      [] { return (uint64_t)GetTickCount64(); });

  phase75::NavigationEvent ev;
  ev.browser_instance = 1;
  ev.url = "https://example.com/";
  ev.is_top_level = true;
  auto d = router->HandleBeforeNavigate2(ev);
  CHECK("router creates ticket and routes to CEF", d.decision == phase75::RouteDecision::kCancelAndRouteToCef && d.ticket_id != 0);

  auto t = router->Get(d.ticket_id);
  CHECK("ticket exists and is routed", t.has_value() && t->state == phase75::TicketState::kRouted);
  CHECK("ticket URL matches", t.has_value() && t->url == "https://example.com/");

  CHECK("complete ticket", router->Complete(d.ticket_id).ok);
  auto t2 = router->Get(d.ticket_id);
  CHECK("ticket completed", t2.has_value() && t2->state == phase75::TicketState::kCompleted);

  phase75::NavigationEvent bad = ev;
  bad.url = "javascript:alert(1)";
  auto d2 = router->HandleBeforeNavigate2(bad);
  CHECK("invalid scheme rejected", d2.decision != phase75::RouteDecision::kCancelAndRouteToCef);

  if (g_fail == 0) { std::cout << "ALL PASS\n"; return 0; }
  std::cout << "FAILURES=" << g_fail << "\n";
  return 1;
}

