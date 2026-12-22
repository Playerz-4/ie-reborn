#ifndef IERB_COMPANION_HANDLER_H_
#define IERB_COMPANION_HANDLER_H_

#include "companion_window.h"
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"

#include <windows.h>
#include <string>

namespace companion {
class TabManager;

class CompanionHandler : public CefClient,
                         public CefDisplayHandler,
                         public CefLoadHandler,
                         public CefLifeSpanHandler {
 public:
  explicit CompanionHandler(CompanionWindow* window);
  CompanionHandler(CompanionWindow* window, TabManager* tabs, HWND tab_key);

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }

  // CefDisplayHandler
  void OnAddressChange(CefRefPtr<CefBrowser> browser,
                       CefRefPtr<CefFrame> frame,
                       const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser,
                     const CefString& title) override;

  // CefLoadHandler
  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                            bool isLoading,
                            bool canGoBack,
                            bool canGoForward) override;
  void OnLoadStart(CefRefPtr<CefBrowser> browser,
                   CefRefPtr<CefFrame> frame,
                   TransitionType transition_type) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser,
                 CefRefPtr<CefFrame> frame,
                 int httpStatusCode) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser,
                   CefRefPtr<CefFrame> frame,
                   ErrorCode errorCode,
                   const CefString& errorText,
                   const CefString& failedUrl) override;

  // CefLifeSpanHandler
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  CefRefPtr<CefBrowser> browser() const { return browser_; }
  int load_end_count() const { return load_end_count_; }
  bool is_loading() const { return is_loading_; }
  const std::wstring& last_url() const { return last_url_; }
  const std::wstring& last_title() const { return last_title_; }
  bool had_error() const { return had_error_; }
  HWND tab_key() const { return tab_key_; }

 private:
  CompanionWindow* window_;
  TabManager* tab_manager_ = nullptr;
  HWND tab_key_ = nullptr;
  CefRefPtr<CefBrowser> browser_;
  int load_end_count_ = 0;
  bool is_loading_ = false;
  bool had_error_ = false;
  std::wstring last_url_;
  std::wstring last_title_;

  IMPLEMENT_REFCOUNTING(CompanionHandler);
  DISALLOW_COPY_AND_ASSIGN(CompanionHandler);
};

}  // namespace companion

#endif  // IERB_COMPANION_HANDLER_H_
