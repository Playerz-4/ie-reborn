#include "host/BrowserHostController.h"

namespace phase73e {

BrowserHostController::BrowserHostController(BrowserHostWindow* host_window, CefBrowserManager* manager)
    : host_window_(host_window), manager_(manager) {
  WireHostCallbacks();
}

BrowserHostController::~BrowserHostController() {
  DetachAndCleanup();
}

void BrowserHostController::WireHostCallbacks() {
  if (!host_window_) return;
  host_window_->SetResizeCallback([this](int w, int h) { ApplyLayout(w, h); });
  host_window_->SetFocusCallback([this]() { FocusBrowser(); });
}

HostControllerResult BrowserHostController::AttachBrowser(const BrowserCreateRequest& request) {
  HostControllerResult out;
  if (!manager_ || !host_window_ || !host_window_->hwnd()) {
    out.ok = false;
    out.message = "attach failed: host window/manager missing";
    return out;
  }
  BrowserCreateRequest req = request;
  req.parent_hwnd = host_window_->hwnd();
  if (req.bounds.right == 0 && req.bounds.bottom == 0) {
    RECT rc = host_window_->ClientRect();
    req.bounds = rc;
  }
  auto r = manager_->CreateBrowser(req);
  if (!r.ok) {
    out.ok = false;
    out.message = r.message;
    return out;
  }
  instance_id_ = r.instance_id;
  out.ok = true;
  out.message = "browser attached";
  return out;
}

CefRefPtr<CefBrowser> BrowserHostController::Browser() const {
  if (!manager_ || instance_id_ == 0) return nullptr;
  auto inst = manager_->GetInstance(instance_id_);
  return inst ? inst->browser() : nullptr;
}

HWND BrowserHostController::browser_hwnd() const {
  auto b = Browser();
  if (!b || !b->GetHost()) return nullptr;
  return b->GetHost()->GetWindowHandle();
}

void BrowserHostController::ApplyLayout() {
  if (!host_window_) return;
  RECT rc = host_window_->ClientRect();
  ApplyLayout(static_cast<int>(rc.right - rc.left), static_cast<int>(rc.bottom - rc.top));
}

void BrowserHostController::ApplyLayout(int width, int height) {
  HWND bh = browser_hwnd();
  if (!bh || !IsWindow(bh)) return;
  HostLayoutRect r = BrowserHostLayout::ComputeBrowserBounds(width, height);
  SetWindowPos(bh, nullptr, r.x, r.y, r.width, r.height, SWP_NOZORDER | SWP_NOACTIVATE);
  auto b = Browser();
  if (b && b->GetHost()) {
    b->GetHost()->WasResized();
  }
}

void BrowserHostController::Show() {
  if (host_window_) host_window_->Show();
  HWND bh = browser_hwnd();
  if (bh && IsWindow(bh)) ShowWindow(bh, SW_SHOW);
  ApplyLayout();
}

void BrowserHostController::Hide() {
  HWND bh = browser_hwnd();
  if (bh && IsWindow(bh)) ShowWindow(bh, SW_HIDE);
  if (host_window_) host_window_->Hide();
}

void BrowserHostController::FocusBrowser() {
  auto b = Browser();
  if (b && b->GetHost()) {
    b->GetHost()->SetFocus(true);
  } else {
    HWND bh = browser_hwnd();
    if (bh && IsWindow(bh)) SetFocus(bh);
  }
}

HostControllerResult BrowserHostController::CloseBrowser() {
  HostControllerResult out;
  if (!manager_ || instance_id_ == 0) {
    out.ok = true;
    out.message = "no browser";
    return out;
  }
  auto r = manager_->CloseBrowser(instance_id_);
  out.ok = r.ok;
  out.message = r.message;
  return out;
}

void BrowserHostController::DetachAndCleanup() {
  if (manager_ && instance_id_ != 0) {
    auto inst = manager_->GetInstance(instance_id_);
    if (inst) {
      auto s = inst->Snapshot();
      if (s.state == BrowserInstanceState::kCreated) {
        manager_->CloseBrowser(instance_id_);
      }
    }
  }
  instance_id_ = 0;
}

}  // namespace phase73e
