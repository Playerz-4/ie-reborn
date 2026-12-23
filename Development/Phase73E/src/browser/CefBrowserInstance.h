#pragma once

#include <atomic>
#include <mutex>
#include <string>

#include "include/cef_browser.h"

namespace phase73e {

enum class BrowserInstanceState {
  kCreating,
  kCreated,
  kClosing,
  kClosed,
  kError,
};

const char* BrowserInstanceStateName(BrowserInstanceState state);

struct BrowserInstanceSnapshot {
  int instance_id = 0;
  int browser_id = -1;
  BrowserInstanceState state = BrowserInstanceState::kCreating;
  bool load_started = false;
  bool load_complete = false;
  bool load_failed = false;
  std::string last_url;
  std::string title;
  std::string last_error;
};

class CefBrowserInstance {
 public:
  explicit CefBrowserInstance(int instance_id);

  int instance_id() const { return instance_id_; }

  void MarkCreated(CefRefPtr<CefBrowser> browser);
  void MarkClosing();
  void MarkClosed();
  void MarkError(const std::string& message);
  void OnLoadStart(const std::string& url);
  void OnLoadEnd(const std::string& url, int http_status_code);
  void OnLoadError(const std::string& url, const std::string& error_text);
  void OnTitleChange(const std::string& title);

  BrowserInstanceSnapshot Snapshot() const;
  CefRefPtr<CefBrowser> browser() const;

 private:
  const int instance_id_;
  mutable std::mutex mu_;
  BrowserInstanceState state_ = BrowserInstanceState::kCreating;
  CefRefPtr<CefBrowser> browser_;
  int browser_id_ = -1;
  bool load_started_ = false;
  bool load_complete_ = false;
  bool load_failed_ = false;
  std::string last_url_;
  std::string title_;
  std::string last_error_;
};

}  // namespace phase73e
