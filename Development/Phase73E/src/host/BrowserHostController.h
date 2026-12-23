#pragma once

#include <windows.h>

#include <memory>
#include <string>

#include "browser/CefBrowserManager.h"
#include "host/BrowserHostLayout.h"
#include "host/BrowserHostWindow.h"

namespace phase73e {

struct HostControllerResult {
  bool ok = false;
  std::string message;
};

class BrowserHostController {
 public:
  BrowserHostController(BrowserHostWindow* host_window, CefBrowserManager* manager);
  ~BrowserHostController();

  BrowserHostController(const BrowserHostController&) = delete;
  BrowserHostController& operator=(const BrowserHostController&) = delete;

  HostControllerResult AttachBrowser(const BrowserCreateRequest& request);
  void ApplyLayout();
  void ApplyLayout(int width, int height);
  void Show();
  void Hide();
  void FocusBrowser();
  HostControllerResult CloseBrowser();
  void DetachAndCleanup();

  int instance_id() const { return instance_id_; }
  HWND host_hwnd() const { return host_window_ ? host_window_->hwnd() : nullptr; }
  HWND browser_hwnd() const;

 private:
  void WireHostCallbacks();
  CefRefPtr<CefBrowser> Browser() const;

  BrowserHostWindow* host_window_ = nullptr;  // not owned
  CefBrowserManager* manager_ = nullptr;       // not owned
  int instance_id_ = 0;
};

}  // namespace phase73e
