#include "browser/CefBrowserManager.h"

#include <windows.h>

#include "browser/CefBrowserClient.h"

namespace phase73e {

void CefBrowserManager::SetCefInitialized(bool initialized) {
  std::lock_guard<std::mutex> lock(mu_);
  cef_initialized_ = initialized;
  if (!initialized) {
    cef_shutting_down_ = false;
  }
}

void CefBrowserManager::SetCefShuttingDown(bool shutting_down) {
  std::lock_guard<std::mutex> lock(mu_);
  cef_shutting_down_ = shutting_down;
}

bool CefBrowserManager::IsShuttingDown() const {
  std::lock_guard<std::mutex> lock(mu_);
  return cef_shutting_down_;
}

BrowserManagerResult CefBrowserManager::Fail(const std::string& message, int instance_id) {
  BrowserManagerResult r;
  r.ok = false;
  r.message = message;
  r.instance_id = instance_id;
  return r;
}

BrowserManagerResult CefBrowserManager::CreateBrowser(const BrowserCreateRequest& request) {
  if (request.url.empty()) {
    return Fail("browser create rejected: URL is required");
  }

  int instance_id = 0;
  std::shared_ptr<CefBrowserInstance> instance;
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (!cef_initialized_) {
      return Fail("browser create rejected: CEF not initialized");
    }
    if (cef_shutting_down_) {
      return Fail("browser create rejected: CEF is shutting down");
    }
    if (request.parent_hwnd == nullptr || !IsWindow(request.parent_hwnd)) {
      return Fail("browser create rejected: valid parent HWND is required");
    }
    instance_id = next_instance_id_++;
    if (instances_.count(instance_id) != 0) {
      return Fail("browser create rejected: duplicate instance ID", instance_id);
    }
    instance = std::make_shared<CefBrowserInstance>(instance_id);
    instances_[instance_id] = instance;
  }

  CefWindowInfo window_info;
  RECT rect = request.bounds;
  window_info.SetAsChild(request.parent_hwnd, CefRect(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top));

  CefBrowserSettings settings;
  CefRefPtr<CefBrowserClient> client(new CefBrowserClient(instance));

  const bool ok = CefBrowserHost::CreateBrowser(window_info, client, request.url, settings, nullptr, nullptr);
  if (!ok) {
    instance->MarkError("CefBrowserHost::CreateBrowser failed");
    return Fail("CefBrowserHost::CreateBrowser failed", instance_id);
  }

  BrowserManagerResult r;
  r.ok = true;
  r.message = "browser creation requested";
  r.instance_id = instance_id;
  return r;
}

BrowserManagerResult CefBrowserManager::CloseBrowser(int instance_id) {
  std::shared_ptr<CefBrowserInstance> instance;
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = instances_.find(instance_id);
    if (it == instances_.end()) {
      return Fail("close rejected: unknown browser ID", instance_id);
    }
    instance = it->second;
  }

  auto snap = instance->Snapshot();
  if (snap.state == BrowserInstanceState::kClosed) {
    BrowserManagerResult r;
    r.ok = true;
    r.message = "already closed";
    r.instance_id = instance_id;
    return r;
  }
  if (snap.state == BrowserInstanceState::kClosing) {
    BrowserManagerResult r;
    r.ok = true;
    r.message = "close already in progress";
    r.instance_id = instance_id;
    return r;
  }
  if (snap.state != BrowserInstanceState::kCreated) {
    return Fail("close rejected: invalid lifecycle state " + std::string(BrowserInstanceStateName(snap.state)), instance_id);
  }

  CefRefPtr<CefBrowser> browser = instance->browser();
  if (!browser) {
    instance->MarkError("close failed: no browser object");
    return Fail("close failed: no browser object", instance_id);
  }

  instance->MarkClosing();
  browser->GetHost()->CloseBrowser(true);

  BrowserManagerResult r;
  r.ok = true;
  r.message = "close requested";
  r.instance_id = instance_id;
  return r;
}

BrowserManagerResult CefBrowserManager::CloseAllBrowsers() {
  std::vector<int> ids;
  {
    std::lock_guard<std::mutex> lock(mu_);
    ids.reserve(instances_.size());
    for (const auto& kv : instances_) ids.push_back(kv.first);
  }

  std::string last_error;
  bool ok = true;
  for (int id : ids) {
    auto r = CloseBrowser(id);
    if (!r.ok) {
      // Closing an already-closing/closed instance is not fatal.
      auto snap = GetInstance(id) ? GetInstance(id)->Snapshot() : BrowserInstanceSnapshot{};
      if (snap.state != BrowserInstanceState::kClosed && snap.state != BrowserInstanceState::kClosing) {
        ok = false;
        last_error = r.message;
      }
    }
  }

  BrowserManagerResult r;
  r.ok = ok;
  r.message = ok ? "close-all requested" : last_error;
  return r;
}

std::shared_ptr<CefBrowserInstance> CefBrowserManager::GetInstance(int instance_id) const {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = instances_.find(instance_id);
  return it == instances_.end() ? nullptr : it->second;
}

std::vector<int> CefBrowserManager::InstanceIds() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<int> ids;
  ids.reserve(instances_.size());
  for (const auto& kv : instances_) ids.push_back(kv.first);
  return ids;
}

size_t CefBrowserManager::Count() const {
  std::lock_guard<std::mutex> lock(mu_);
  return instances_.size();
}

bool CefBrowserManager::AllClosed() const {
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& kv : instances_) {
    const auto s = kv.second->Snapshot().state;
    if (s != BrowserInstanceState::kClosed) return false;
  }
  return true;
}

}  // namespace phase73e

