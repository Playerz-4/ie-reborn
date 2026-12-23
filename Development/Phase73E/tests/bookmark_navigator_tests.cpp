#include <iostream>
#include <string>

#include "bookmarks/BookmarkNavigator.h"
#include "browser/CefBrowserManager.h"
#include "navigation/BrowserNavigationController.h"

namespace {
int g_failures = 0;
#define EXPECT_TRUE(cond) do { if (!(cond)) { std::cerr << "FAIL: " << __LINE__ << " " << #cond << "\n"; ++g_failures; } } while(0)

void TestValidation() {
  phase73e::CefBrowserManager mgr; mgr.SetCefInitialized(true);
  phase73e::BrowserNavigationController nav(&mgr);
  phase73e::BookmarkNavigator bm(&nav);

  auto ok = bm.Validate({"t","https://example.com"});
  EXPECT_TRUE(ok.ok);
  auto miss = bm.Validate({"t",""});
  EXPECT_TRUE(!miss.ok && miss.status == phase73e::BookmarkOpenStatus::kMissingUrl);
  auto bad = bm.Validate({"t","javascript:alert(1)"});
  EXPECT_TRUE(!bad.ok && (bad.status == phase73e::BookmarkOpenStatus::kInvalidUrl));
  auto malformed = bm.Validate({"t","http://exa mple.com"});
  EXPECT_TRUE(!malformed.ok && malformed.status == phase73e::BookmarkOpenStatus::kMalformedData);
}

void TestUnknownAndClosed() {
  phase73e::CefBrowserManager mgr; mgr.SetCefInitialized(true);
  phase73e::BrowserNavigationController nav(&mgr);
  phase73e::BookmarkNavigator bm(&nav);

  auto r = bm.Open(999, {"t","https://example.com"});
  EXPECT_TRUE(!r.ok && r.status == phase73e::BookmarkOpenStatus::kBrowserNotFound);

  // simulate closed instance by registering then marking closed
  // (cannot create real browser without CEF; use manager state only via public API limitation)
  // shutdown case:
  mgr.SetCefShuttingDown(true);
  auto r2 = bm.Open(1, {"t","https://example.com"});
  EXPECT_TRUE(!r2.ok && r2.status == phase73e::BookmarkOpenStatus::kShuttingDown);
}

void TestEmptyController() {
  phase73e::BookmarkNavigator bm(nullptr);
  auto r = bm.Open(1, {"t","https://example.com"});
  EXPECT_TRUE(!r.ok);
}
}

int main() {
  TestValidation();
  TestUnknownAndClosed();
  TestEmptyController();
  if (g_failures) { std::cerr << "bookmark_navigator_tests: " << g_failures << " failure(s)\n"; return 1; }
  std::cout << "bookmark_navigator_tests: PASS\n";
  return 0;
}
