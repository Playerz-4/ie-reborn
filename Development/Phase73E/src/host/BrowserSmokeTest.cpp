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

namespace phase73e {
namespace {

std::wstring Widen(const std::string& s) {
  if (s.empty()) return {};
  int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(len), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
  return out;
}

std::string Narrow(const std::wstring& w) {
  if (w.empty()) return {};
  int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  std::string out(static_cast<size_t>(len), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
  return out;
}

LRESULT CALLBACK HostWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_CLOSE) {
    DestroyWindow(hwnd);
    return 0;
  }
  if (msg == WM_DESTROY) {
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND CreateHostWindow(const std::wstring& title) {
  HINSTANCE hinst = GetModuleHandleW(nullptr);
  const wchar_t* kClass = L"IERebornPhase73EHostWindow";
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = HostWndProc;
  wc.hInstance = hinst;
  wc.lpszClassName = kClass;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  RegisterClassExW(&wc); // ok if already exists

  HWND hwnd = CreateWindowExW(
      0, kClass, title.c_str(), WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, CW_USEDEFAULT, 1024, 768,
      nullptr, nullptr, hinst, nullptr);
  if (hwnd) {
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
  }
  return hwnd;
}

void PumpOnce() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  CefDoMessageLoopWork();
}

bool WaitFor(bool (*/*unused*/)(void*), void* /*ctx*/, int /*timeout_ms*/) { return false; }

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
  // Simple file:/// URL. CEF accepts file URLs with forward slashes.
  std::string p = Narrow(path);
  for (char& c : p) { if (c == '\\') c = '/'; }
  return "file:///" + p;
}

bool SnapshotHasTitle(const std::shared_ptr<CefBrowserInstance>& inst, const std::string& title) {
  return inst && inst->Snapshot().title == title;
}

bool SnapshotCreated(const std::shared_ptr<CefBrowserInstance>& inst) {
  if (!inst) return false;
  auto s = inst->Snapshot();
  return s.state == BrowserInstanceState::kCreated && s.browser_id > 0;
}

bool SnapshotClosed(const std::shared_ptr<CefBrowserInstance>& inst) {
  return inst && inst->Snapshot().state == BrowserInstanceState::kClosed;
}

}  // namespace

BrowserSmokeResult RunBrowserSmokeTest() {
  BrowserSmokeResult result;

  HWND host = CreateHostWindow(L"IE Reborn Phase 7.3E.3 Browser Smoke Host");
  if (!host || !IsWindow(host)) {
    result.ok = false;
    result.message = "failed to create real host HWND";
    return result;
  }

  const std::wstring html_path = CreateTestHtml();
  if (html_path.empty() || !std::filesystem::exists(std::filesystem::path(html_path))) {
    DestroyWindow(host);
    result.ok = false;
    result.message = "failed to create controlled HTML test page";
    return result;
  }
  const std::string url = FileUrlForPath(html_path);

  CefBrowserManager manager;
  manager.SetCefInitialized(true);

  BrowserCreateRequest req1;
  req1.url = url;
  req1.parent_hwnd = host;
  req1.bounds = RECT{0, 0, 1000, 700};

  auto c1 = manager.CreateBrowser(req1);
  if (!c1.ok) {
    DestroyWindow(host);
    result.ok = false;
    result.message = "create browser 1 failed: " + c1.message;
    return result;
  }

  BrowserCreateRequest req2 = req1;
  req2.bounds = RECT{0, 0, 1000, 700}; // same host window area for smoke; independent instance
  auto c2 = manager.CreateBrowser(req2);
  if (!c2.ok) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "create browser 2 failed: " + c2.message;
    return result;
  }

  auto inst1 = manager.GetInstance(c1.instance_id);
  auto inst2 = manager.GetInstance(c2.instance_id);
  if (!inst1 || !inst2) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "instance lookup failed";
    return result;
  }

  const bool created = WaitForCondition([&]() { return SnapshotCreated(inst1) && SnapshotCreated(inst2); }, 15000);
  if (!created) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "browser OnAfterCreated timeout";
    return result;
  }

  const auto s1created = inst1->Snapshot();
  const auto s2created = inst2->Snapshot();
  if (s1created.browser_id <= 0 || s2created.browser_id <= 0 || s1created.browser_id == s2created.browser_id) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "invalid or duplicate browser IDs";
    return result;
  }

  const bool loaded = WaitForCondition([&]() {
    return SnapshotHasTitle(inst1, "IE Reborn JS OK") && SnapshotHasTitle(inst2, "IE Reborn JS OK");
  }, 20000);
  if (!loaded) {
    auto a = inst1->Snapshot();
    auto b = inst2->Snapshot();
    std::ostringstream oss;
    oss << "page load/title timeout; b1 title='" << a.title << "' loaded=" << a.load_complete
        << " err='" << a.last_error << "'; b2 title='" << b.title << "' loaded=" << b.load_complete
        << " err='" << b.last_error << "'";
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = oss.str();
    return result;
  }

  // Close browser 1 first, ensure browser 2 remains alive.
  auto close1 = manager.CloseBrowser(c1.instance_id);
  if (!close1.ok) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "close browser 1 failed: " + close1.message;
    return result;
  }

  const bool closed1 = WaitForCondition([&]() { return SnapshotClosed(inst1); }, 10000);
  const auto s2after = inst2->Snapshot();
  if (!closed1 || s2after.state != BrowserInstanceState::kCreated) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "independent close verification failed";
    return result;
  }

  auto close2 = manager.CloseBrowser(c2.instance_id);
  if (!close2.ok) {
    manager.CloseAllBrowsers();
    WaitForCondition([&]() { return manager.AllClosed(); }, 5000);
    DestroyWindow(host);
    result.ok = false;
    result.message = "close browser 2 failed: " + close2.message;
    return result;
  }

  const bool closed2 = WaitForCondition([&]() { return manager.AllClosed(); }, 10000);
  manager.SetCefShuttingDown(true);
  DestroyWindow(host);
  PumpOnce();

  if (!closed2) {
    result.ok = false;
    result.message = "browser close timeout";
    return result;
  }

  std::ostringstream oss;
  oss << "PASS: 2 browsers created (ids " << s1created.browser_id << "," << s2created.browser_id
      << "), controlled page loaded, JS title observed, independent close verified, host HWND used";
  result.ok = true;
  result.message = oss.str();
  return result;
}

}  // namespace phase73e
