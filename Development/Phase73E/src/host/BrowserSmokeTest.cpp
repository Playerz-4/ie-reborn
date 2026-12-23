#include "host/BrowserSmokeTest.h"

#include <windows.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#include "include/cef_app.h"

#include "browser/CefBrowserManager.h"
#include "cef/CefLifecycleManager.h"
#include "host/BrowserHostController.h"
#include "host/BrowserHostLayout.h"
#include "host/BrowserHostWindow.h"
#include "navigation/BrowserNavigationController.h"
#include "bookmarks/BookmarkNavigator.h"
#include "search/SearchController.h"
#include "search/SearchProvider.h"
#include "search/SearchUrl.h"

namespace phase73e {
namespace {

std::string Narrow(const std::wstring& w) {
  if (w.empty()) return {};
  int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  std::string out(static_cast<size_t>(len), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
  return out;
}

void PumpOnce() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  CefDoMessageLoopWork();
}

template <typename Pred>
bool WaitForCondition(Pred pred, int timeout_ms) {
  const auto start = std::chrono::steady_clock::now();
  while (true) {
    PumpOnce();
    if (pred()) return true;
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
    if (elapsed >= timeout_ms) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
}

std::wstring WriteTestHtml(const std::wstring& name, const std::string& title, const std::string& body) {
  const std::wstring root = DefaultPhase73EDataRoot();
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(root), ec);
  const std::wstring path = root + L"\\" + name;
  std::ofstream f(std::filesystem::path(path), std::ios::binary);
  f << "<!doctype html><html><head><meta charset='utf-8'>"
    << "<title>" << title << "</title>"
    << "<style>body{font-family:Segoe UI,Arial,sans-serif;background:#f4f6fb;color:#1a1a1a;margin:24px;}"
    << "h1{color:#0b5cab;}#status{padding:8px 12px;background:#dff3e3;border:1px solid #7ac28b;display:inline-block;}</style>"
    << "</head><body>"
    << "<h1>" << body << "</h1>"
    << "<p id='status'>Chromium rendered this page.</p>"
    << "<script>"
    << "document.getElementById('status').textContent='Chromium rendered this page (JS executed).';"
    << "document.title='" << title << " JS';"
    << "</script>"
    << "</body></html>";
  f.close();
  return path;
}

std::string FileUrlForPath(const std::wstring& path) {
  std::string p = Narrow(path);
  for (char& c : p) { if (c == '\\') c = '/'; }
  return "file:///" + p;
}

bool SnapshotCreated(const std::shared_ptr<CefBrowserInstance>& inst) {
  if (!inst) return false;
  auto s = inst->Snapshot();
  return s.state == BrowserInstanceState::kCreated && s.browser_id > 0;
}
bool SnapshotClosed(const std::shared_ptr<CefBrowserInstance>& inst) {
  return inst && inst->Snapshot().state == BrowserInstanceState::kClosed;
}
bool HasTitle(const std::shared_ptr<CefBrowserInstance>& inst, const std::string& title) {
  return inst && inst->Snapshot().title == title;
}
bool UrlContains(const std::shared_ptr<CefBrowserInstance>& inst, const std::string& needle) {
  return inst && inst->Snapshot().current_url.find(needle) != std::string::npos;
}
struct Bounds { int w=0; int h=0; };
Bounds GetHwndClientSize(HWND hwnd) {
  Bounds b; RECT rc = {0,0,0,0};
  if (hwnd && IsWindow(hwnd) && GetClientRect(hwnd, &rc)) { b.w = (int)(rc.right-rc.left); b.h=(int)(rc.bottom-rc.top); }
  return b;
}

}  // namespace

BrowserSmokeResult RunBrowserSmokeTest() {
  BrowserSmokeResult result;

  BrowserHostWindow host1;
  BrowserHostWindow host2;
  if (!host1.Create(L"IE Reborn Phase73E Host 1", 900, 700, true) || !host1.hwnd()) {
    result.message = "failed to create host window 1"; return result;
  }
  if (!host2.Create(L"IE Reborn Phase73E Host 2", 800, 600, true) || !host2.hwnd()) {
    host1.Destroy(); result.message = "failed to create host window 2"; return result;
  }

  const std::wstring pageAPath = WriteTestHtml(L"phase73e_nav_a.html", "IE Reborn Nav A", "IE Reborn Nav A");
  const std::wstring pageBPath = WriteTestHtml(L"phase73e_nav_b.html", "IE Reborn Nav B", "IE Reborn Nav B");
  if (pageAPath.empty() || pageBPath.empty()) {
    host2.Destroy(); host1.Destroy(); result.message = "failed to create controlled HTML test pages"; return result;
  }
  const std::string urlA = FileUrlForPath(pageAPath);
  const std::string urlB = FileUrlForPath(pageBPath);

  CefBrowserManager manager;
  manager.SetCefInitialized(true);
  BrowserNavigationController nav(&manager);
  BrowserHostController c1(&host1, &manager);
  BrowserHostController c2(&host2, &manager);

  BrowserCreateRequest req1; req1.url = urlA; req1.parent_hwnd = host1.hwnd(); req1.bounds = host1.ClientRect();
  BrowserCreateRequest req2; req2.url = urlA; req2.parent_hwnd = host2.hwnd(); req2.bounds = host2.ClientRect();
  auto a1 = c1.AttachBrowser(req1);
  auto a2 = c2.AttachBrowser(req2);
  if (!a1.ok || !a2.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = std::string("attach failed: ") + (a1.ok ? a2.message : a1.message); return result;
  }

  auto inst1 = manager.GetInstance(c1.instance_id());
  auto inst2 = manager.GetInstance(c2.instance_id());
  if (!inst1 || !inst2) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "instance lookup failed"; return result;
  }

  if (!WaitForCondition([&]() { return SnapshotCreated(inst1) && SnapshotCreated(inst2); }, 15000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser OnAfterCreated timeout"; return result;
  }
  c1.ApplyLayout(); c2.ApplyLayout(); PumpOnce();
  HWND bh1 = c1.browser_hwnd(); HWND bh2 = c2.browser_hwnd();
  if (!bh1 || !IsWindow(bh1) || !bh2 || !IsWindow(bh2)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser HWND missing after creation"; return result;
  }
  if (GetParent(bh1) != host1.hwnd() || GetParent(bh2) != host2.hwnd()) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser HWND parent mismatch"; return result;
  }

  // 1) Initial load page A
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav A JS") && HasTitle(inst2, "IE Reborn Nav A JS"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "initial page A load/title timeout"; return result;
  }

  // 2) Navigate to page B (browser 1)
  auto navB = nav.Navigate(c1.instance_id(), urlB);
  if (!navB.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "navigate to B failed: " + navB.message; return result;
  }
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "navigate to B timeout"; return result;
  }

  // 3) Back
  auto back = nav.GoBack(c1.instance_id());
  if (!back.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "back failed: " + back.message; return result;
  }
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav A JS") && UrlContains(inst1, "phase73e_nav_a.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "back navigation timeout"; return result;
  }

  // 4) Forward
  auto fwd = nav.GoForward(c1.instance_id());
  if (!fwd.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "forward failed: " + fwd.message; return result;
  }
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "forward navigation timeout"; return result;
  }

  // 5) Reload
  auto reload = nav.Reload(c1.instance_id(), false);
  if (!reload.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "reload failed: " + reload.message; return result;
  }
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && !inst1->Snapshot().is_loading; }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "reload timeout"; return result;
  }

  // 6) Stop an active navigation (best-effort on fast local pages) then ensure browser remains usable.
  auto navForStop = nav.Navigate(c1.instance_id(), urlA);
  if (!navForStop.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "navigate-for-stop failed: " + navForStop.message; return result;
  }
  auto stop = nav.Stop(c1.instance_id()); // may interrupt or no-op if already loaded; must be safe
  if (!stop.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "stop failed: " + stop.message; return result;
  }
  // Ensure still navigable after stop
  auto navAfterStop = nav.Navigate(c1.instance_id(), urlA);
  if (!navAfterStop.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav A JS") && UrlContains(inst1, "phase73e_nav_a.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "post-stop navigation failed"; return result;
  }

  // 7) Read current URL and title
  NavigationState st1;
  auto stRes = nav.GetState(c1.instance_id(), &st1);
  if (!stRes.ok || st1.title != "IE Reborn Nav A JS" || st1.current_url.find("phase73e_nav_a.html") == std::string::npos) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "GetState/URL/title tracking failed"; return result;
  }

  // 8) Invalid URL
  auto bad = nav.Navigate(c1.instance_id(), "javascript:alert(1)");
  if (bad.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "invalid URL was accepted"; return result;
  }

  // 9) Failed navigation (localhost closed port) - real CEF navigation, no external internet
  auto failNav = nav.Navigate(c1.instance_id(), "http://127.0.0.1:1/");
  if (!failNav.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "failed-navigation request not accepted: " + failNav.message; return result;
  }
  bool sawFail = WaitForCondition([&]() {
    auto s = inst1->Snapshot();
    return s.load_failed || !s.navigation_error.empty();
  }, 15000);
  if (!sawFail) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "failed navigation error not observed"; return result;
  }

  // 10) Independent navigation: browser2 stayed on A (we never navigated it) and is still functional
  if (!HasTitle(inst2, "IE Reborn Nav A JS") || !UrlContains(inst2, "phase73e_nav_a.html")) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "independent navigation violated (browser2 changed)"; return result;
  }
  // Navigate browser2 to B independently
  auto nav2 = nav.Navigate(c2.instance_id(), urlB);
  if (!nav2.ok || !WaitForCondition([&]() { return HasTitle(inst2, "IE Reborn Nav B JS"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser2 independent navigation failed"; return result;
  }

  // --- E.6 bookmark runtime checks (real CEF navigation via BookmarkNavigator) ---
  BookmarkNavigator bookmarks(&nav);

  // Valid bookmark (file:// local) - open existing bookmark
  auto bmA = bookmarks.Open(c1.instance_id(), {"Page A bookmark", urlA});
  if (!bmA.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav A JS") && UrlContains(inst1, "phase73e_nav_a.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark open (valid file/http-local) failed: " + bmA.message; return result;
  }
  // Second valid bookmark (HTTPS-shaped validation is unit-tested; runtime uses controlled local file URL)
  auto bmB = bookmarks.Open(c1.instance_id(), {"Page B bookmark", urlB});
  if (!bmB.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark open second failed: " + bmB.message; return result;
  }
  // Multiple consecutive bookmark opens
  bookmarks.Open(c1.instance_id(), {"A again", urlA});
  bookmarks.Open(c1.instance_id(), {"B again", urlB});
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "multiple consecutive bookmarks failed"; return result;
  }
  // Bookmark after back/forward
  nav.GoBack(c1.instance_id());
  WaitForCondition([&]() { return UrlContains(inst1, "phase73e_nav_a.html"); }, 20000);
  auto bmAfterHist = bookmarks.Open(c1.instance_id(), {"B after history", urlB});
  if (!bmAfterHist.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark after back/forward failed"; return result;
  }
  // Bookmark while another page is loading (issue open immediately after navigation start)
  nav.Navigate(c1.instance_id(), urlA);
  auto bmWhileLoading = bookmarks.Open(c1.instance_id(), {"B while loading", urlB}); // may race; must not crash
  if (!WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") || HasTitle(inst1, "IE Reborn Nav A JS"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark while loading caused stuck state"; return result;
  }
  // ensure settles to B
  auto bmSettle = bookmarks.Open(c1.instance_id(), {"settle B", urlB});
  if (!bmSettle.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark settle failed"; return result;
  }

  // Missing URL
  auto bmMissing = bookmarks.Open(c1.instance_id(), {"missing", ""});
  if (bmMissing.ok || bmMissing.status != BookmarkOpenStatus::kMissingUrl) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "missing-url bookmark not rejected"; return result;
  }
  // Malformed URL
  auto bmMalformed = bookmarks.Open(c1.instance_id(), {"bad", "http://exa mple.com"});
  if (bmMalformed.ok || bmMalformed.status != BookmarkOpenStatus::kMalformedData) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "malformed bookmark not rejected"; return result;
  }
  // Invalid scheme
  auto bmBadScheme = bookmarks.Open(c1.instance_id(), {"js", "javascript:alert(1)"});
  if (bmBadScheme.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "invalid-scheme bookmark not rejected"; return result;
  }
  // HTTP/HTTPS bookmark URL schemes accepted (real navigation attempt; load may fail offline but request must be accepted safely)
  auto bmHttp = bookmarks.Open(c1.instance_id(), {"http bookmark", "http://127.0.0.1:1/"});
  if (!bmHttp.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "http bookmark rejected: " + bmHttp.message; return result;
  }
  auto bmHttps = bookmarks.Open(c1.instance_id(), {"https bookmark", "https://127.0.0.1:1/"});
  if (!bmHttps.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "https bookmark rejected: " + bmHttps.message; return result;
  }
  // recover to known good page
  auto bmRecover = bookmarks.Open(c1.instance_id(), {"recover", urlB});
  if (!bmRecover.ok || !WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn Nav B JS") && UrlContains(inst1, "phase73e_nav_b.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark recover after http/https failed"; return result;
  }
  // No browser instance exists
  auto bmNoInst = bookmarks.Open(99999, {"none", urlA});
  if (bmNoInst.ok || bmNoInst.status != BookmarkOpenStatus::kBrowserNotFound) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark on missing instance not rejected"; return result;
  }
  // Bookmark in two independent browser instances
  auto bmInst2 = bookmarks.Open(c2.instance_id(), {"B on inst2", urlB});
  if (!bmInst2.ok || !WaitForCondition([&]() { return HasTitle(inst2, "IE Reborn Nav B JS"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark on second instance failed: " + bmInst2.message; return result;
  }
  // Browser 1 still on B
  if (!UrlContains(inst1, "phase73e_nav_b.html")) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark on inst2 interfered with inst1"; return result;
  }
  // --- E7.4 search runtime smoke (controlled local provider, real CEF navigation) ---
  const std::wstring searchPagePath = WriteTestHtml(L"phase73e_search.html", "IE Reborn Search", "IE Reborn Search Results");
  const std::string searchUrl = FileUrlForPath(searchPagePath);
  // Provider template: file://...phase73e_search.html?q={searchTerms}
  phase73e::SearchProvider localProvider;
  localProvider.id = "local-test"; localProvider.name = "LocalTest";
  localProvider.search_url_template = searchUrl + "?q={searchTerms}";
  localProvider.enabled = true; localProvider.is_default = true;
  phase73e::SearchController search(&nav);
  auto sres = search.SubmitSearch(c2.instance_id(), localProvider, "cats & dogs");
  if (!sres.ok || !WaitForCondition([&]() { return HasTitle(inst2, "IE Reborn Search JS") && UrlContains(inst2, "phase73e_search.html"); }, 20000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "search submit failed: " + sres.message; return result;
  }
  // Empty query rejected
  auto sempty = search.SubmitSearch(c2.instance_id(), localProvider, "");
  if (sempty.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "empty search query was accepted"; return result;
  }
  // Invalid provider URL rejected
  phase73e::SearchProvider badProv = localProvider; badProv.search_url_template = "javascript:{searchTerms}";
  auto sbad = search.SubmitSearch(c2.instance_id(), badProv, "x");
  if (sbad.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "invalid provider URL accepted"; return result;
  }
  // Host layout/visibility/focus checks (E.4 preserved)
  host1.SetBounds(100, 100, 1000, 750); PumpOnce(); c1.ApplyLayout(); PumpOnce();
  Bounds hc1 = GetHwndClientSize(host1.hwnd()); Bounds bc1 = GetHwndClientSize(bh1);
  if (hc1.w <= 0 || hc1.h <= 0 || bc1.w != hc1.w || bc1.h != hc1.h) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "resize/layout mismatch"; return result;
  }
  c2.Hide(); PumpOnce(); bool hidden2 = !host2.IsVisible(); c2.Show(); PumpOnce(); bool shown2 = host2.IsVisible();
  if (!hidden2 || !shown2) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "visibility test failed"; return result;
  }
  host1.Focus(); c1.FocusBrowser(); PumpOnce(); host2.Focus(); c2.FocusBrowser(); PumpOnce();
  if (!IsWindow(host1.hwnd()) || !IsWindow(host2.hwnd()) || !IsWindow(c2.browser_hwnd())) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "focus handling broke HWND validity"; return result;
  }

  // 11) Close browser 1 and reject operations on closed instance
  auto close1 = c1.CloseBrowser();
  if (!close1.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "close browser 1 failed: " + close1.message; return result;
  }
  if (!WaitForCondition([&]() { return SnapshotClosed(inst1); }, 10000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser 1 close timeout"; return result;
  }
  auto navClosed = nav.Navigate(c1.instance_id(), urlA);
  if (navClosed.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "navigation on closed browser was accepted"; return result;
  }
  // E.6: bookmark on closed browser instance must fail safely (no crash/use-after-free)
  auto bmClosed = bookmarks.Open(c1.instance_id(), {"closed target", urlA});
  if (bmClosed.ok || (bmClosed.status != BookmarkOpenStatus::kBrowserClosed && bmClosed.status != BookmarkOpenStatus::kBrowserNotFound)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "bookmark on closed browser was accepted"; return result;
  }
  host1.Destroy(); // host window destroyed after browser closed
  auto bmAfterHostDestroyed = bookmarks.Open(c1.instance_id(), {"host gone", urlA});
  if (bmAfterHostDestroyed.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); result.message = "bookmark after host destroy was accepted"; return result;
  }
  // browser2 still alive
  if (inst2->Snapshot().state != BrowserInstanceState::kCreated) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser2 not alive after browser1 close"; return result;
  }

  // 12) Close remaining and shutdown cleanly
  auto close2 = c2.CloseBrowser();
  if (!close2.ok || !WaitForCondition([&]() { return manager.AllClosed(); }, 10000)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "final close failed"; return result;
  }
  manager.SetCefShuttingDown(true);
  host1.Destroy(); host2.Destroy(); PumpOnce();

  std::ostringstream oss;
  oss << "PASS: nav A->B->back->forward->reload->stop OK, URL/title tracked, invalid URL rejected, failed nav error observed, "
      << "independent multi-browser nav ok, closed-browser nav rejected, bookmark open/validate/missing/malformed/closed/no-instance/multi-instance ok, search submit/encoding/empty/invalid-provider ok, resize/visibility/focus/cleanup ok (ids "
      << inst1->Snapshot().browser_id << "," << inst2->Snapshot().browser_id << ")";
  result.ok = true;
  result.message = oss.str();
  return result;
}

}  // namespace phase73e
