#include <iostream>
#include <string>
#include "router/NavigationRouter.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)

void TestRouteSuccess() {
  phase75::NavigationRouter r([](uint32_t, const std::string& url, std::string*){ return url.find("example.com")!=std::string::npos; });
  auto res = r.CreateAndRoute(1, "https://example.com/");
  EXPECT_TRUE(res.ok);
  auto t = r.Get(res.ticket_id);
  EXPECT_TRUE(t.has_value());
  EXPECT_TRUE(t->state == phase75::TicketState::kRouted);
}

void TestRejects() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  auto bad = r.CreateAndRoute(0, "https://example.com/");
  EXPECT_TRUE(!bad.ok);
  auto bad2 = r.CreateAndRoute(1, "javascript:alert(1)");
  EXPECT_TRUE(!bad2.ok);
  auto bad3 = r.CreateAndRoute(1, "");
  EXPECT_TRUE(!bad3.ok);
}

void TestFailure() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string* err){ if(err)*err="nav fail"; return false; });
  auto res = r.CreateAndRoute(2, "https://example.com/");
  EXPECT_TRUE(!res.ok);
  auto t = r.Get(res.ticket_id);
  EXPECT_TRUE(t.has_value());
  EXPECT_TRUE(t->state == phase75::TicketState::kFailed);
}

void TestCancel() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  auto res = r.CreateAndRoute(1, "https://example.com/");
  EXPECT_TRUE(res.ok);
  auto c = r.Cancel(res.ticket_id, "user");
  EXPECT_TRUE(c.ok);
  auto t = r.Get(res.ticket_id);
  EXPECT_TRUE(t->state == phase75::TicketState::kCancelled);
}

void TestHandleBeforeNavigate2_Authorized() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  phase75::NavigationEvent ev; ev.browser_instance = 10; ev.url = "https://example.com/a"; ev.is_top_level = true; ev.tick_ms = 100;
  auto d = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  EXPECT_TRUE(d.ticket_id != 0);
  auto t = r.Get(d.ticket_id);
  EXPECT_TRUE(t.has_value() && t->state == phase75::TicketState::kRouted);
}

void TestHandleBeforeNavigate2_RejectInvalid() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  phase75::NavigationEvent ev; ev.browser_instance = 10; ev.url = "javascript:alert(1)"; ev.tick_ms = 100;
  auto d = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d.decision == phase75::RouteDecision::kReject);
  EXPECT_TRUE(r.TicketCount() == 0);
}

void TestHandleBeforeNavigate2_RouterNotAuthorized() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string* err){ if(err)*err="not routed"; return false; });
  phase75::NavigationEvent ev; ev.browser_instance = 10; ev.url = "https://example.com/"; ev.tick_ms = 100;
  auto d = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d.decision == phase75::RouteDecision::kAllowBrowser);
  auto t = r.Get(d.ticket_id);
  EXPECT_TRUE(t.has_value() && t->state == phase75::TicketState::kFailed);
}

void TestDuplicateEvent() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  r.SetDuplicateWindowMs(2000);
  phase75::NavigationEvent ev; ev.browser_instance = 1; ev.url = "https://example.com/"; ev.tick_ms = 1000;
  auto d1 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d1.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  ev.tick_ms = 1500;
  auto d2 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d2.decision == phase75::RouteDecision::kAllowBrowser);
  EXPECT_TRUE(d2.message == "duplicate navigation event");
  EXPECT_TRUE(r.TicketCount() == 1);
}

void TestExpiredTicket() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  r.SetTicketTtlMs(100);
  r.SetDuplicateWindowMs(0);
  phase75::NavigationEvent ev; ev.browser_instance = 1; ev.url = "https://example.com/"; ev.tick_ms = 1000;
  auto d1 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d1.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  // same URL after TTL should be treated as new event (old expired)
  ev.tick_ms = 2000;
  auto d2 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d2.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  EXPECT_TRUE(d2.ticket_id != d1.ticket_id);
  auto old = r.Get(d1.ticket_id);
  EXPECT_TRUE(old.has_value() && old->state == phase75::TicketState::kExpired);
}

void TestMultipleBrowserInstances() {
  int calls = 0;
  phase75::NavigationRouter r([&](uint32_t, const std::string&, std::string*){ calls++; return true; });
  phase75::NavigationEvent a; a.browser_instance = 1; a.url = "https://a.example/"; a.tick_ms = 100;
  phase75::NavigationEvent b; b.browser_instance = 2; b.url = "https://b.example/"; b.tick_ms = 100;
  auto da = r.HandleBeforeNavigate2(a);
  auto db = r.HandleBeforeNavigate2(b);
  EXPECT_TRUE(da.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  EXPECT_TRUE(db.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  EXPECT_TRUE(da.ticket_id != db.ticket_id);
  EXPECT_TRUE(calls == 2);
  auto ta = r.Get(da.ticket_id); auto tb = r.Get(db.ticket_id);
  EXPECT_TRUE(ta.has_value() && ta->browser_instance == 1);
  EXPECT_TRUE(tb.has_value() && tb->browser_instance == 2);
}

void TestRedirectDifferentUrl() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  r.SetDuplicateWindowMs(5000);
  phase75::NavigationEvent ev; ev.browser_instance = 1; ev.url = "https://example.com/start"; ev.tick_ms = 100;
  auto d1 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d1.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  ev.url = "https://example.com/redirected"; ev.tick_ms = 200;
  auto d2 = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(d2.decision == phase75::RouteDecision::kCancelAndRouteToCef);
  EXPECT_TRUE(d2.ticket_id != d1.ticket_id);
}

void TestCancellationAndMissingTicket() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  auto missing = r.Cancel(9999, "nope");
  EXPECT_TRUE(!missing.ok);
  phase75::NavigationEvent ev; ev.browser_instance = 1; ev.url = "https://example.com/"; ev.tick_ms = 100;
  auto d = r.HandleBeforeNavigate2(ev);
  auto c = r.Cancel(d.ticket_id, "user cancelled");
  EXPECT_TRUE(c.ok);
  auto t = r.Get(d.ticket_id);
  EXPECT_TRUE(t.has_value() && t->state == phase75::TicketState::kCancelled);
}

void TestCompleteAndFail() {
  phase75::NavigationRouter r([](uint32_t, const std::string&, std::string*){ return true; });
  phase75::NavigationEvent ev; ev.browser_instance = 1; ev.url = "https://example.com/ok"; ev.tick_ms = 100;
  auto d = r.HandleBeforeNavigate2(ev);
  EXPECT_TRUE(r.Complete(d.ticket_id).ok);
  auto t = r.Get(d.ticket_id);
  EXPECT_TRUE(t.has_value() && t->state == phase75::TicketState::kCompleted);
  // cannot complete missing
  EXPECT_TRUE(!r.Complete(9999).ok);
  // fail path
  phase75::NavigationEvent ev2; ev2.browser_instance = 1; ev2.url = "https://example.com/fail"; ev2.tick_ms = 200;
  auto d2 = r.HandleBeforeNavigate2(ev2);
  EXPECT_TRUE(r.Fail(d2.ticket_id, "boom").ok);
  auto t2 = r.Get(d2.ticket_id);
  EXPECT_TRUE(t2.has_value() && t2->state == phase75::TicketState::kFailed);
}

}
int main(){
  TestRouteSuccess(); TestRejects(); TestFailure(); TestCancel();
  TestHandleBeforeNavigate2_Authorized();
  TestHandleBeforeNavigate2_RejectInvalid();
  TestHandleBeforeNavigate2_RouterNotAuthorized();
  TestDuplicateEvent();
  TestExpiredTicket();
  TestMultipleBrowserInstances();
  TestRedirectDifferentUrl();
  TestCancellationAndMissingTicket();
  TestCompleteAndFail();
  if(g_failures){ std::cerr<<"navigation_router_tests: "<<g_failures<<" failure(s)\n"; return 1;}
  std::cout<<"navigation_router_tests: PASS\n"; return 0;
}