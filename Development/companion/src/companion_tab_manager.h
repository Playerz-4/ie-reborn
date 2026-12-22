#ifndef IERB_COMPANION_TAB_MANAGER_H_
#define IERB_COMPANION_TAB_MANAGER_H_

#include "companion_handler.h"
#include "companion_window.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include <windows.h>
#include <map>
#include <string>
#include <functional>

namespace companion {

struct TabEntry {
  HWND tab_hwnd = nullptr;      // IE TabWindowClass HWND (identity)
  HWND content_hwnd = nullptr;  // Internet Explorer_Server HWND
  CefRefPtr<CefBrowser> browser;
  CefRefPtr<CompanionHandler> handler;
  std::wstring url;
  std::wstring title;
  bool loading = false;
  bool can_back = false;
  bool can_forward = false;
};

// Manages one CEF browser per IE tab (keyed by TabWindowClass HWND).
class TabManager {
 public:
  TabManager(CompanionWindow* window, const CefBrowserSettings& settings)
      : window_(window), settings_(settings) {}

  TabEntry* EnsureTab(HWND tab_hwnd, const std::wstring& initial_url);
  void SetActiveTab(HWND tab_hwnd);
  void SetContentHwnd(HWND tab_hwnd, HWND content_hwnd);
  void PruneMissing(const std::map<HWND, HWND>& live_tabs); // tab->content
  void NavigateTab(HWND tab_hwnd, const std::wstring& url);
  void NavigateActive(const std::wstring& url);
  void CloseAll();

  TabEntry* active();
  TabEntry* Find(HWND tab_hwnd);
  HWND active_tab_hwnd() const { return active_tab_; }
  size_t count() const { return tabs_.size(); }

  void OnBrowserCreated(HWND tab_hwnd, CefRefPtr<CefBrowser> browser);
  void OnAddress(HWND tab_hwnd, const std::wstring& url);
  void OnTitle(HWND tab_hwnd, const std::wstring& title);
  void OnLoading(HWND tab_hwnd, bool loading, bool can_back, bool can_forward);
  void OnBeforeClose(HWND tab_hwnd, CefRefPtr<CefBrowser> browser);

 private:
  void ShowOnlyActive();

  CompanionWindow* window_ = nullptr;
  CefBrowserSettings settings_;
  std::map<HWND, TabEntry> tabs_;
  HWND active_tab_ = nullptr;
};

}  // namespace companion

#endif
