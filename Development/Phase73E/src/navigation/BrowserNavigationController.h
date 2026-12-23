#pragma once

#include <string>

#include "browser/CefBrowserManager.h"
#include "navigation/NavigationState.h"

namespace phase73e {

struct NavigationResult {
  bool ok = false;
  std::string message;
};

class BrowserNavigationController {
 public:
  explicit BrowserNavigationController(CefBrowserManager* manager);

  NavigationResult Navigate(int instance_id, const std::string& url);
  NavigationResult GoBack(int instance_id);
  NavigationResult GoForward(int instance_id);
  NavigationResult Reload(int instance_id, bool ignore_cache = false);
  NavigationResult Stop(int instance_id);

  NavigationResult GetState(int instance_id, NavigationState* out_state) const;

  static bool IsSupportedUrl(const std::string& url);

 private:
  NavigationResult Fail(const std::string& message) const;
  std::shared_ptr<CefBrowserInstance> GetLiveInstance(int instance_id, NavigationResult* out_error) const;

  CefBrowserManager* manager_ = nullptr; // not owned
};

}  // namespace phase73e
