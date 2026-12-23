#include <windows.h>

#include <iostream>
#include <string>

#include "browser/CefBrowserManager.h"

namespace {

int g_failures = 0;

#define EXPECT_TRUE(cond) do { \
  if (!(cond)) { \
    std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
    ++g_failures; \
  } \
} while (0)

void TestCreateRejectedBeforeInit() {
  phase73e::CefBrowserManager mgr;
  phase73e::BrowserCreateRequest req;
  req.url = "about:blank";
  req.parent_hwnd = reinterpret_cast<HWND>(static_cast<intptr_t>(1)); // won't be used; init check comes first
  auto r = mgr.CreateBrowser(req);
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("CEF not initialized") != std::string::npos);
  EXPECT_TRUE(mgr.Count() == 0);
}

void TestCreateRejectedWhenShuttingDown() {
  phase73e::CefBrowserManager mgr;
  mgr.SetCefInitialized(true);
  mgr.SetCefShuttingDown(true);
  phase73e::BrowserCreateRequest req;
  req.url = "about:blank";
  req.parent_hwnd = reinterpret_cast<HWND>(static_cast<intptr_t>(1));
  auto r = mgr.CreateBrowser(req);
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("shutting down") != std::string::npos);
}

void TestCreateRejectedEmptyUrl() {
  phase73e::CefBrowserManager mgr;
  mgr.SetCefInitialized(true);
  phase73e::BrowserCreateRequest req;
  req.url = "";
  req.parent_hwnd = reinterpret_cast<HWND>(static_cast<intptr_t>(1));
  auto r = mgr.CreateBrowser(req);
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("URL is required") != std::string::npos);
}

void TestCloseUnknownIdRejected() {
  phase73e::CefBrowserManager mgr;
  auto r = mgr.CloseBrowser(999);
  EXPECT_TRUE(!r.ok);
  EXPECT_TRUE(r.message.find("unknown browser ID") != std::string::npos);
}

void TestInstanceStateBasics() {
  phase73e::CefBrowserInstance inst(42);
  auto s = inst.Snapshot();
  EXPECT_TRUE(s.instance_id == 42);
  EXPECT_TRUE(s.state == phase73e::BrowserInstanceState::kCreating);
  inst.OnTitleChange("hello");
  inst.OnLoadStart("file:///x.html");
  inst.OnLoadEnd("file:///x.html", 200);
  auto s2 = inst.Snapshot();
  EXPECT_TRUE(s2.title == "hello");
  EXPECT_TRUE(s2.load_started);
  EXPECT_TRUE(s2.load_complete);
  EXPECT_TRUE(s2.last_url == "file:///x.html");
}

}  // namespace

int main() {
  TestCreateRejectedBeforeInit();
  TestCreateRejectedWhenShuttingDown();
  TestCreateRejectedEmptyUrl();
  TestCloseUnknownIdRejected();
  TestInstanceStateBasics();

  if (g_failures != 0) {
    std::cerr << "browser_manager_tests: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "browser_manager_tests: PASS\n";
  return 0;
}
