#include <iostream>
#include <string>

#include "browser/CefBrowserManager.h"
#include "navigation/BrowserNavigationController.h"

namespace {
int g_failures = 0;
#define EXPECT_TRUE(cond) do { if (!(cond)) { std::cerr << "FAIL: " << __LINE__ << " " << #cond << "\n"; ++g_failures; } } while(0)

void TestUrlValidation() {
  EXPECT_TRUE(phase73e::BrowserNavigationController::IsSupportedUrl("https://example.com"));
  EXPECT_TRUE(phase73e::BrowserNavigationController::IsSupportedUrl("http://example.com/path?q=1"));
  EXPECT_TRUE(phase73e::BrowserNavigationController::IsSupportedUrl("file:///C:/tmp/test.html"));
  EXPECT_TRUE(!phase73e::BrowserNavigationController::IsSupportedUrl(""));
  EXPECT_TRUE(!phase73e::BrowserNavigationController::IsSupportedUrl("javascript:alert(1)"));
  EXPECT_TRUE(!phase73e::BrowserNavigationController::IsSupportedUrl("ftp://example.com"));
  EXPECT_TRUE(!phase73e::BrowserNavigationController::IsSupportedUrl("http://"));
  EXPECT_TRUE(!phase73e::BrowserNavigationController::IsSupportedUrl("https://exa mple.com"));
}

void TestUnknownIdRejected() {
  phase73e::CefBrowserManager mgr;
  mgr.SetCefInitialized(true);
  phase73e::BrowserNavigationController nav(&mgr);
  auto r = nav.Navigate(123, "https://example.com");
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("unknown browser ID") != std::string::npos);
}

void TestShutdownRejected() {
  phase73e::CefBrowserManager mgr;
  mgr.SetCefInitialized(true);
  mgr.SetCefShuttingDown(true);
  phase73e::BrowserNavigationController nav(&mgr);
  auto r = nav.Navigate(1, "https://example.com");
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("shutting down") != std::string::npos);
}

void TestGetStateRejectsNull() {
  phase73e::CefBrowserManager mgr;
  phase73e::BrowserNavigationController nav(&mgr);
  auto r = nav.GetState(1, nullptr);
  EXPECT_TRUE(!r.ok);
}

}

int main() {
  TestUrlValidation();
  TestUnknownIdRejected();
  TestShutdownRejected();
  TestGetStateRejectsNull();
  if (g_failures) { std::cerr << "navigation_controller_tests: " << g_failures << " failure(s)\n"; return 1; }
  std::cout << "navigation_controller_tests: PASS\n";
  return 0;
}
