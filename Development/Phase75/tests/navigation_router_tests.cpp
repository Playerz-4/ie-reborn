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
}
int main(){ TestRouteSuccess(); TestRejects(); TestFailure(); TestCancel(); if(g_failures){ std::cerr<<"navigation_router_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"navigation_router_tests: PASS\n"; return 0; }
