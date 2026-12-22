#include "companion_handler.h"
#include "companion_tab_manager.h"
#include "companion_log.h"

#include "include/cef_app.h"
#include "include/wrapper/cef_helpers.h"

#include <sstream>

namespace companion {

namespace {

std::wstring ToW(const CefString& value) {
  return value.ToWString();
}

}  // namespace

CompanionHandler::CompanionHandler(CompanionWindow* window) : window_(window) {}
CompanionHandler::CompanionHandler(CompanionWindow* window, TabManager* tabs, HWND tab_key)
    : window_(window), tab_manager_(tabs), tab_key_(tab_key) {}

void CompanionHandler::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                       CefRefPtr<CefFrame> frame,
                                       const CefString& url) {
  if (!frame || !frame->IsMain()) return;
  last_url_ = ToW(url);
  if (tab_manager_) {
    tab_manager_->OnAddress(tab_key_, last_url_);
  } else if (window_) {
    window_->SetAddressText(last_url_);
  }
}

void CompanionHandler::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                     const CefString& title) {
  last_title_ = ToW(title);
  if (tab_manager_) {
    tab_manager_->OnTitle(tab_key_, last_title_);
  } else if (window_) {
    window_->SetTitleText(last_title_);
  }
  LogLineW(L"TITLE " + last_title_);
}

void CompanionHandler::OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                                            bool isLoading,
                                            bool canGoBack,
                                            bool canGoForward) {
  is_loading_ = isLoading;
  if (tab_manager_) {
    tab_manager_->OnLoading(tab_key_, isLoading, canGoBack, canGoForward);
  } else if (window_) {
    window_->SetNavigationState(canGoBack, canGoForward);
    window_->SetStatusText(isLoading ? L"Loading..." : L"Ready");
  }
  std::ostringstream out;
  out << "LOADING isLoading=" << (isLoading ? 1 : 0)
      << " canGoBack=" << (canGoBack ? 1 : 0)
      << " canGoForward=" << (canGoForward ? 1 : 0);
  LogLine(out.str());
}

void CompanionHandler::OnLoadStart(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   TransitionType transition_type) {
  if (frame && frame->IsMain()) {
    LogLineW(L"LOAD_START " + ToW(frame->GetURL()));
  }
}

void CompanionHandler::OnLoadEnd(CefRefPtr<CefBrowser> browser,
                                 CefRefPtr<CefFrame> frame,
                                 int httpStatusCode) {
  if (!frame || !frame->IsMain()) return;
  ++load_end_count_;
  last_url_ = ToW(frame->GetURL());
  LogLineW(L"LOAD_END http=" + std::to_wstring(httpStatusCode) +
           L" count=" + std::to_wstring(load_end_count_) +
           L" url=" + last_url_);
}

void CompanionHandler::OnLoadError(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   ErrorCode errorCode,
                                   const CefString& errorText,
                                   const CefString& failedUrl) {
  had_error_ = true;
  LogLineW(L"LOAD_ERROR code=" + std::to_wstring(static_cast<int>(errorCode)) +
           L" text=" + ToW(errorText) + L" url=" + ToW(failedUrl));
}

void CompanionHandler::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  browser_ = browser;
  if (tab_manager_) {
    tab_manager_->OnBrowserCreated(tab_key_, browser);
  } else if (window_) {
    window_->AttachBrowser(browser);
  }
  LogLine("LIFESPAN OnAfterCreated browser_id=" + std::to_string(browser->GetIdentifier()));
}

void CompanionHandler::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  LogLine("LIFESPAN OnBeforeClose browser_id=" + std::to_string(browser->GetIdentifier()));
  if (tab_manager_) {
    tab_manager_->OnBeforeClose(tab_key_, browser);
  } else {
    if (window_) window_->OnBrowserClosed();
    browser_ = nullptr;
    CefQuitMessageLoop();
    return;
  }
  browser_ = nullptr;
}

}  // namespace companion
