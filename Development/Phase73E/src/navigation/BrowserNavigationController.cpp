#include "navigation/BrowserNavigationController.h"

#include <algorithm>
#include <cctype>

namespace phase73e {
namespace {

std::string ToLowerAscii(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

bool StartsWith(const std::string& s, const std::string& prefix) {
  return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

}  // namespace

BrowserNavigationController::BrowserNavigationController(CefBrowserManager* manager) : manager_(manager) {}

bool BrowserNavigationController::IsSupportedUrl(const std::string& url) {
  if (url.empty()) return false;
  // Disallow control chars/spaces that indicate malformed input.
  for (unsigned char c : url) {
    if (c <= 0x20 || c == 0x7f) return false;
  }
  const std::string lower = ToLowerAscii(url);
  if (lower == "about:blank") return true;
  if (!(StartsWith(lower, "http://") || StartsWith(lower, "https://") || StartsWith(lower, "file://"))) {
    return false;
  }
  // Minimal malformed check: must have something after scheme.
  const auto pos = lower.find("://");
  if (pos == std::string::npos) return false;
  if (lower.size() <= pos + 3) return false;
  return true;
}

NavigationResult BrowserNavigationController::Fail(const std::string& message) const {
  NavigationResult r;
  r.ok = false;
  r.message = message;
  return r;
}

std::shared_ptr<CefBrowserInstance> BrowserNavigationController::GetLiveInstance(int instance_id, NavigationResult* out_error) const {
  if (!manager_) {
    if (out_error) *out_error = Fail("navigation rejected: manager missing");
    return nullptr;
  }
  if (manager_->IsShuttingDown()) {
    if (out_error) *out_error = Fail("navigation rejected: CEF is shutting down");
    return nullptr;
  }
  auto inst = manager_->GetInstance(instance_id);
  if (!inst) {
    if (out_error) *out_error = Fail("navigation rejected: unknown browser ID");
    return nullptr;
  }
  auto snap = inst->Snapshot();
  if (snap.state == BrowserInstanceState::kClosed || snap.state == BrowserInstanceState::kClosing ||
      snap.state == BrowserInstanceState::kError) {
    if (out_error) *out_error = Fail("navigation rejected: browser not active");
    return nullptr;
  }
  if (!inst->browser()) {
    if (out_error) *out_error = Fail("navigation rejected: browser object missing");
    return nullptr;
  }
  return inst;
}

NavigationResult BrowserNavigationController::Navigate(int instance_id, const std::string& url) {
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  if (!IsSupportedUrl(url)) {
    inst->SetNavigationError("invalid URL");
    return Fail("navigation rejected: invalid URL");
  }
  auto browser = inst->browser();
  auto frame = browser ? browser->GetMainFrame() : nullptr;
  if (!frame) return Fail("navigation failed: main frame unavailable");
  frame->LoadURL(url);
  NavigationResult ok; ok.ok = true; ok.message = "navigation started"; return ok;
}

NavigationResult BrowserNavigationController::GoBack(int instance_id) {
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  auto browser = inst->browser();
  if (!browser->CanGoBack()) return Fail("back rejected: no back history");
  browser->GoBack();
  NavigationResult ok; ok.ok = true; ok.message = "back started"; return ok;
}

NavigationResult BrowserNavigationController::GoForward(int instance_id) {
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  auto browser = inst->browser();
  if (!browser->CanGoForward()) return Fail("forward rejected: no forward history");
  browser->GoForward();
  NavigationResult ok; ok.ok = true; ok.message = "forward started"; return ok;
}

NavigationResult BrowserNavigationController::Reload(int instance_id, bool ignore_cache) {
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  auto browser = inst->browser();
  if (ignore_cache) browser->ReloadIgnoreCache();
  else browser->Reload();
  NavigationResult ok; ok.ok = true; ok.message = ignore_cache ? "reload (ignore cache) started" : "reload started"; return ok;
}

NavigationResult BrowserNavigationController::Stop(int instance_id) {
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  auto browser = inst->browser();
  browser->StopLoad();
  NavigationResult ok; ok.ok = true; ok.message = "stop requested"; return ok;
}

NavigationResult BrowserNavigationController::GetState(int instance_id, NavigationState* out_state) const {
  if (!out_state) return Fail("state request rejected: output is null");
  NavigationResult err;
  auto inst = GetLiveInstance(instance_id, &err);
  if (!inst) return err;
  auto snap = inst->Snapshot();
  out_state->instance_id = snap.instance_id;
  out_state->current_url = snap.current_url;
  out_state->title = snap.title;
  out_state->is_loading = snap.is_loading;
  out_state->can_go_back = snap.can_go_back;
  out_state->can_go_forward = snap.can_go_forward;
  out_state->last_error = snap.navigation_error;
  NavigationResult ok; ok.ok = true; ok.message = "ok"; return ok;
}

}  // namespace phase73e
