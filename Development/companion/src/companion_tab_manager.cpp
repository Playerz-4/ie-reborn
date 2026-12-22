#include "companion_tab_manager.h"
#include "companion_log.h"

#include "include/base/cef_callback.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/cef_app.h"

#include <sstream>
#include <vector>

namespace companion {

TabEntry* TabManager::Find(HWND tab_hwnd) {
  auto it = tabs_.find(tab_hwnd);
  if (it == tabs_.end()) return nullptr;
  return &it->second;
}

TabEntry* TabManager::active() { return active_tab_ ? Find(active_tab_) : nullptr; }

TabEntry* TabManager::EnsureTab(HWND tab_hwnd, const std::wstring& initial_url) {
  if (!tab_hwnd) return nullptr;
  auto it = tabs_.find(tab_hwnd);
  if (it != tabs_.end()) return &it->second;

  TabEntry entry;
  entry.tab_hwnd = tab_hwnd;
  entry.url = initial_url;
  entry.handler = new CompanionHandler(window_, this, tab_hwnd);
  tabs_[tab_hwnd] = entry;

  std::ostringstream out;
  out << "TAB create tab_hwnd=" << tab_hwnd << " url=" << std::string(initial_url.begin(), initial_url.end());
  LogLine(out.str());

  CefWindowInfo window_info;
  CefRect rect(0, 0, 100, 100);
  window_info.SetAsChild(window_->hwnd(), rect);

  CefBrowserHost::CreateBrowser(window_info, entry.handler, CefString(initial_url), settings_, nullptr, nullptr);
  // Browser will be stored in OnBrowserCreated.
  return &tabs_[tab_hwnd];
}

void TabManager::SetContentHwnd(HWND tab_hwnd, HWND content_hwnd) {
  TabEntry* e = Find(tab_hwnd);
  if (e) e->content_hwnd = content_hwnd;
}

void TabManager::SetActiveTab(HWND tab_hwnd) {
  if (active_tab_ == tab_hwnd) {
    ShowOnlyActive();
    return;
  }
  active_tab_ = tab_hwnd;
  ShowOnlyActive();
  TabEntry* e = active();
  if (e && window_) {
    window_->SetActiveBrowser(e->browser);
    window_->SetAddressText(e->url);
    window_->SetTitleText(e->title);
    window_->SetNavigationState(e->can_back, e->can_forward);
    window_->SetStatusText(e->loading ? L"Loading..." : L"Ready");
  }
  std::ostringstream out;
  out << "TAB active tab_hwnd=" << tab_hwnd;
  LogLine(out.str());
}

void TabManager::ShowOnlyActive() {
  for (auto& kv : tabs_) {
    TabEntry& e = kv.second;
    if (!e.browser) continue;
    HWND hwnd = e.browser->GetHost()->GetWindowHandle();
    if (!hwnd) continue;
    bool isActive = (kv.first == active_tab_);
    ShowWindow(hwnd, isActive ? SW_SHOW : SW_HIDE);
    if (isActive) {
      e.browser->GetHost()->WasHidden(false);
    } else {
      e.browser->GetHost()->WasHidden(true);
    }
  }
}

void TabManager::NavigateTab(HWND tab_hwnd, const std::wstring& url) {
  TabEntry* e = Find(tab_hwnd);
  if (!e) return;
  e->url = url;
  if (e->browser) {
    CefRefPtr<CefFrame> frame = e->browser->GetMainFrame();
    if (frame) frame->LoadURL(CefString(url));
  }
  if (tab_hwnd == active_tab_ && window_) {
    window_->SetAddressText(url);
  }
}

void TabManager::NavigateActive(const std::wstring& url) {
  if (!active_tab_) return;
  NavigateTab(active_tab_, url);
}

void TabManager::PruneMissing(const std::map<HWND, HWND>& live_tabs) {
  // Close tabs that no longer exist.
  std::vector<HWND> dead;
  for (auto& kv : tabs_) {
    if (live_tabs.find(kv.first) == live_tabs.end()) dead.push_back(kv.first);
  }
  for (HWND hwnd : dead) {
    auto it = tabs_.find(hwnd);
    if (it == tabs_.end()) continue;
    LogLine("TAB prune closing tab");
    if (it->second.browser) {
      it->second.browser->GetHost()->CloseBrowser(true);
    }
    bool wasActive = (active_tab_ == hwnd);
    tabs_.erase(it);
    if (wasActive) active_tab_ = nullptr;
  }
}

void TabManager::CloseAll() {
  for (auto& kv : tabs_) {
    if (kv.second.browser) {
      kv.second.browser->GetHost()->CloseBrowser(true);
    }
  }
  tabs_.clear();
  active_tab_ = nullptr;
}

void TabManager::OnBrowserCreated(HWND tab_hwnd, CefRefPtr<CefBrowser> browser) {
  TabEntry* e = Find(tab_hwnd);
  if (!e) return;
  e->browser = browser;
  HWND hwnd = browser->GetHost()->GetWindowHandle();
  if (hwnd) {
    ShowWindow(hwnd, (tab_hwnd == active_tab_) ? SW_SHOW : SW_HIDE);
  }
  if (tab_hwnd == active_tab_ && window_) {
    window_->SetActiveBrowser(browser);
    window_->SetAddressText(e->url);
    window_->SetTitleText(e->title);
  }
}

void TabManager::OnAddress(HWND tab_hwnd, const std::wstring& url) {
  TabEntry* e = Find(tab_hwnd);
  if (!e) return;
  e->url = url;
  if (tab_hwnd == active_tab_ && window_) window_->SetAddressText(url);
}

void TabManager::OnTitle(HWND tab_hwnd, const std::wstring& title) {
  TabEntry* e = Find(tab_hwnd);
  if (!e) return;
  e->title = title;
  if (tab_hwnd == active_tab_ && window_) window_->SetTitleText(title);
}

void TabManager::OnLoading(HWND tab_hwnd, bool loading, bool can_back, bool can_forward) {
  TabEntry* e = Find(tab_hwnd);
  if (!e) return;
  e->loading = loading;
  e->can_back = can_back;
  e->can_forward = can_forward;
  if (tab_hwnd == active_tab_ && window_) {
    window_->SetNavigationState(can_back, can_forward);
    window_->SetStatusText(loading ? L"Loading..." : L"Ready");
  }
}

void TabManager::OnBeforeClose(HWND tab_hwnd, CefRefPtr<CefBrowser> browser) {
  (void)browser;
  auto it = tabs_.find(tab_hwnd);
  if (it != tabs_.end()) {
    it->second.browser = nullptr;
  }
  // If no tabs remain and we're not in an explicit shutdown, don't quit loop here;
  // main/sync controls lifecycle.
}

}  // namespace companion
