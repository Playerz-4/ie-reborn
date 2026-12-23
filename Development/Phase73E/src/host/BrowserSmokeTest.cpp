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

std::wstring CreateTestHtml() {
  const std::wstring root = DefaultPhase73EDataRoot();
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(root), ec);
  const std::wstring path = root + L"\\phase73e_browser_test.html";

  std::ofstream f(std::filesystem::path(path), std::ios::binary);
  f << "<!doctype html><html><head><meta charset='utf-8'>"
    << "<title>IE Reborn Loading</title>"
    << "<style>body{font-family:Segoe UI,Arial,sans-serif;background:#f4f6fb;color:#1a1a1a;margin:24px;}"
    << "h1{color:#0b5cab;}#status{padding:8px 12px;background:#dff3e3;border:1px solid #7ac28b;display:inline-block;}</style>"
    << "</head><body>"
    << "<h1>IE Reborn CEF Browser Test</h1>"
    << "<p id='status'>Chromium rendered this page.</p>"
    << "<script>"
    << "document.getElementById('status').textContent='Chromium rendered this page (JS executed).';"
    << "document.title='IE Reborn JS OK';"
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

struct Bounds { int w=0; int h=0; };

Bounds GetHwndClientSize(HWND hwnd) {
  Bounds b;
  RECT rc = {0,0,0,0};
  if (hwnd && IsWindow(hwnd) && GetClientRect(hwnd, &rc)) {
    b.w = static_cast<int>(rc.right - rc.left);
    b.h = static_cast<int>(rc.bottom - rc.top);
  }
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

  const std::wstring html_path = CreateTestHtml();
  if (html_path.empty() || !std::filesystem::exists(std::filesystem::path(html_path))) {
    host2.Destroy(); host1.Destroy(); result.message = "failed to create controlled HTML test page"; return result;
  }
  const std::string url = FileUrlForPath(html_path);

  CefBrowserManager manager;
  manager.SetCefInitialized(true);

  BrowserHostController c1(&host1, &manager);
  BrowserHostController c2(&host2, &manager);

  BrowserCreateRequest req1; req1.url = url; req1.parent_hwnd = host1.hwnd(); req1.bounds = host1.ClientRect();
  BrowserCreateRequest req2; req2.url = url; req2.parent_hwnd = host2.hwnd(); req2.bounds = host2.ClientRect();

  auto a1 = c1.AttachBrowser(req1);
  auto a2 = c2.AttachBrowser(req2);
  if (!a1.ok || !a2.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy();
    result.message = std::string("attach failed: ") + (a1.ok ? a2.message : a1.message);
    return result;
  }

  auto inst1 = manager.GetInstance(c1.instance_id());
  auto inst2 = manager.GetInstance(c2.instance_id());
  if (!inst1 || !inst2) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "instance lookup failed"; return result;
  }

  const bool created = WaitForCondition([&]() { return SnapshotCreated(inst1) && SnapshotCreated(inst2); }, 15000);
  if (!created) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser OnAfterCreated timeout"; return result;
  }

  // Initial layout application
  c1.ApplyLayout();
  c2.ApplyLayout();
  PumpOnce();

  const HWND bh1 = c1.browser_hwnd();
  const HWND bh2 = c2.browser_hwnd();
  if (!bh1 || !IsWindow(bh1) || !bh2 || !IsWindow(bh2)) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser HWND missing after creation"; return result;
  }
  if (GetParent(bh1) != host1.hwnd() || GetParent(bh2) != host2.hwnd()) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "browser HWND parent mismatch"; return result;
  }

  const bool loaded = WaitForCondition([&]() { return HasTitle(inst1, "IE Reborn JS OK") && HasTitle(inst2, "IE Reborn JS OK"); }, 20000);
  if (!loaded) {
    auto s1 = inst1->Snapshot(); auto s2 = inst2->Snapshot();
    std::ostringstream oss; oss << "page load/title timeout; b1 title='" << s1.title << "' err='" << s1.last_error << "'; b2 title='" << s2.title << "' err='" << s2.last_error << "'";
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = oss.str(); return result;
  }

  // Resize host 1 and verify browser HWND follows.
  host1.SetBounds(100, 100, 1000, 750);
  PumpOnce();
  c1.ApplyLayout();
  PumpOnce();
  Bounds hc1 = GetHwndClientSize(host1.hwnd());
  Bounds bc1 = GetHwndClientSize(bh1);
  if (hc1.w <= 0 || hc1.h <= 0 || bc1.w != hc1.w || bc1.h != hc1.h) {
    std::ostringstream oss; oss << "resize/layout mismatch host1=" << hc1.w << "x" << hc1.h << " browser1=" << bc1.w << "x" << bc1.h;
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = oss.str(); return result;
  }

  // Visibility independent.
  c2.Hide();
  PumpOnce();
  const bool hidden2 = !host2.IsVisible();
  c2.Show();
  PumpOnce();
  const bool shown2 = host2.IsVisible();
  if (!hidden2 || !shown2) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "visibility test failed"; return result;
  }

  // Focus best-effort (CI may restrict foreground focus). Verify calls don't break HWNDs.
  host1.Focus(); c1.FocusBrowser(); PumpOnce();
  host2.Focus(); c2.FocusBrowser(); PumpOnce();
  if (!IsWindow(host1.hwnd()) || !IsWindow(host2.hwnd()) || !IsWindow(bh1) || !IsWindow(c2.browser_hwnd())) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "focus handling broke HWND validity"; return result;
  }

  // Independent close/cleanup: close host1 browser, host2 remains.
  auto close1 = c1.CloseBrowser();
  if (!close1.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "close browser 1 failed: " + close1.message; return result;
  }
  const bool closed1 = WaitForCondition([&]() { return SnapshotClosed(inst1); }, 10000);
  const auto s2after = inst2->Snapshot();
  if (!closed1 || s2after.state != BrowserInstanceState::kCreated) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); host1.Destroy(); result.message = "independent host/browser close failed"; return result;
  }
  host1.Destroy();

  auto close2 = c2.CloseBrowser();
  if (!close2.ok) {
    manager.CloseAllBrowsers(); WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    host2.Destroy(); result.message = "close browser 2 failed: " + close2.message; return result;
  }
  const bool closed2 = WaitForCondition([&]() { return manager.AllClosed(); }, 10000);
  host2.Destroy();
  PumpOnce();
  if (!closed2) { result.message = "browser close timeout"; return result; }

  std::ostringstream oss;
  oss << "PASS: 2 host HWNDs, 2 CEF browsers (ids " << inst1->Snapshot().browser_id << "," << inst2->Snapshot().browser_id
      << "), parent-child HWND verified, resize verified (" << hc1.w << "x" << hc1.h << "), visibility toggled, focus calls ok, independent close/cleanup verified, JS title observed";
  result.ok = true;
  result.message = oss.str();
  return result;
}

}  // namespace phase73e
