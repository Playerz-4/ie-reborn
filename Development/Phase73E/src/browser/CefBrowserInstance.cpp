#include "browser/CefBrowserInstance.h"

namespace phase73e {

const char* BrowserInstanceStateName(BrowserInstanceState state) {
  switch (state) {
    case BrowserInstanceState::kCreating: return "CREATING";
    case BrowserInstanceState::kCreated: return "CREATED";
    case BrowserInstanceState::kClosing: return "CLOSING";
    case BrowserInstanceState::kClosed: return "CLOSED";
    case BrowserInstanceState::kError: return "ERROR";
  }
  return "UNKNOWN";
}

CefBrowserInstance::CefBrowserInstance(int instance_id) : instance_id_(instance_id) {}

void CefBrowserInstance::MarkCreated(CefRefPtr<CefBrowser> browser) {
  std::lock_guard<std::mutex> lock(mu_);
  if (state_ != BrowserInstanceState::kCreating) {
    return;
  }
  browser_ = browser;
  browser_id_ = browser ? browser->GetIdentifier() : -1;
  state_ = BrowserInstanceState::kCreated;
}

void CefBrowserInstance::MarkClosing() {
  std::lock_guard<std::mutex> lock(mu_);
  if (state_ == BrowserInstanceState::kCreated) {
    state_ = BrowserInstanceState::kClosing;
  }
}

void CefBrowserInstance::MarkClosed() {
  std::lock_guard<std::mutex> lock(mu_);
  if (state_ == BrowserInstanceState::kCreated || state_ == BrowserInstanceState::kClosing ||
      state_ == BrowserInstanceState::kCreating) {
    state_ = BrowserInstanceState::kClosed;
  }
  browser_ = nullptr;
  is_loading_ = false;
  can_go_back_ = false;
  can_go_forward_ = false;
}

void CefBrowserInstance::MarkError(const std::string& message) {
  std::lock_guard<std::mutex> lock(mu_);
  state_ = BrowserInstanceState::kError;
  last_error_ = message;
  navigation_error_ = message;
}

void CefBrowserInstance::OnLoadStart(const std::string& url) {
  std::lock_guard<std::mutex> lock(mu_);
  load_started_ = true;
  load_complete_ = false;
  load_failed_ = false;
  is_loading_ = true;
  navigation_error_.clear();
  if (!url.empty()) current_url_ = url;
}

void CefBrowserInstance::OnLoadEnd(const std::string& url, int /*http_status_code*/) {
  std::lock_guard<std::mutex> lock(mu_);
  if (!url.empty()) current_url_ = url;
  load_complete_ = true;
  is_loading_ = false;
}

void CefBrowserInstance::OnLoadError(const std::string& url, const std::string& error_text) {
  std::lock_guard<std::mutex> lock(mu_);
  if (!url.empty()) current_url_ = url;
  load_failed_ = true;
  load_complete_ = false;
  is_loading_ = false;
  last_error_ = error_text;
  navigation_error_ = error_text;
}

void CefBrowserInstance::OnTitleChange(const std::string& title) {
  std::lock_guard<std::mutex> lock(mu_);
  title_ = title;
}

void CefBrowserInstance::OnLoadingStateChange(bool is_loading, bool can_go_back, bool can_go_forward) {
  std::lock_guard<std::mutex> lock(mu_);
  is_loading_ = is_loading;
  can_go_back_ = can_go_back;
  can_go_forward_ = can_go_forward;
  if (is_loading) {
    load_complete_ = false;
  }
}

void CefBrowserInstance::SetNavigationError(const std::string& message) {
  std::lock_guard<std::mutex> lock(mu_);
  navigation_error_ = message;
  last_error_ = message;
}

BrowserInstanceSnapshot CefBrowserInstance::Snapshot() const {
  std::lock_guard<std::mutex> lock(mu_);
  BrowserInstanceSnapshot s;
  s.instance_id = instance_id_;
  s.browser_id = browser_id_;
  s.state = state_;
  s.load_started = load_started_;
  s.load_complete = load_complete_;
  s.load_failed = load_failed_;
  s.is_loading = is_loading_;
  s.can_go_back = can_go_back_;
  s.can_go_forward = can_go_forward_;
  s.current_url = current_url_;
  s.last_url = current_url_;
  s.title = title_;
  s.last_error = last_error_;
  s.navigation_error = navigation_error_;
  return s;
}

CefRefPtr<CefBrowser> CefBrowserInstance::browser() const {
  std::lock_guard<std::mutex> lock(mu_);
  return browser_;
}

}  // namespace phase73e
