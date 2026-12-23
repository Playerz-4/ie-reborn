#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_client.h"

#include "browser/CefBrowserInstance.h"

namespace phase73e {

struct BrowserCreateRequest {
  std::string url;
  HWND parent_hwnd = nullptr;
  RECT bounds = {0, 0, 800, 600};
};

struct BrowserManagerResult {
  bool ok = false;
  std::string message;
  int instance_id = 0;
};

class CefBrowserManager {
 public:
  CefBrowserManager() = default;

  void SetCefInitialized(bool initialized);
  void SetCefShuttingDown(bool shutting_down);
  bool IsShuttingDown() const;

  BrowserManagerResult CreateBrowser(const BrowserCreateRequest& request);
  BrowserManagerResult CloseBrowser(int instance_id);
  BrowserManagerResult CloseAllBrowsers();

  std::shared_ptr<CefBrowserInstance> GetInstance(int instance_id) const;
  std::vector<int> InstanceIds() const;
  size_t Count() const;
  bool AllClosed() const;

 private:
  BrowserManagerResult Fail(const std::string& message, int instance_id = 0);

  mutable std::mutex mu_;
  bool cef_initialized_ = false;
  bool cef_shutting_down_ = false;
  int next_instance_id_ = 1;
  std::unordered_map<int, std::shared_ptr<CefBrowserInstance>> instances_;
};

}  // namespace phase73e

