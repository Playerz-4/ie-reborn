#include "host/BrowserHostWindow.h"

namespace phase73e {

BrowserHostWindow::~BrowserHostWindow() {
  Destroy();
}

bool BrowserHostWindow::Create(const std::wstring& title, int width, int height, bool show) {
  if (hwnd_ && IsWindow(hwnd_)) return true;
  HINSTANCE hinst = GetModuleHandleW(nullptr);
  const wchar_t* kClass = L"IERebornPhase73EHostWindowV2";
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = BrowserHostWindow::WndProc;
  wc.hInstance = hinst;
  wc.lpszClassName = kClass;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  RegisterClassExW(&wc); // ignore already-registered

  hwnd_ = CreateWindowExW(
      0, kClass, title.c_str(), WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, CW_USEDEFAULT, width, height,
      nullptr, nullptr, hinst, this);
  if (!hwnd_) return false;
  if (show) {
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
  } else {
    ShowWindow(hwnd_, SW_HIDE);
  }
  return true;
}

void BrowserHostWindow::Destroy() {
  if (hwnd_ && IsWindow(hwnd_)) {
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0);
    DestroyWindow(hwnd_);
  }
  hwnd_ = nullptr;
}

void BrowserHostWindow::Show() {
  if (hwnd_ && IsWindow(hwnd_)) ShowWindow(hwnd_, SW_SHOW);
}

void BrowserHostWindow::Hide() {
  if (hwnd_ && IsWindow(hwnd_)) ShowWindow(hwnd_, SW_HIDE);
}

void BrowserHostWindow::SetBounds(int x, int y, int width, int height) {
  if (!hwnd_ || !IsWindow(hwnd_)) return;
  SetWindowPos(hwnd_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void BrowserHostWindow::Focus() {
  if (!hwnd_ || !IsWindow(hwnd_)) return;
  SetForegroundWindow(hwnd_);
  SetFocus(hwnd_);
}

bool BrowserHostWindow::IsVisible() const {
  return hwnd_ && IsWindow(hwnd_) && IsWindowVisible(hwnd_) != FALSE;
}

RECT BrowserHostWindow::ClientRect() const {
  RECT rc = {0, 0, 0, 0};
  if (hwnd_ && IsWindow(hwnd_)) {
    GetClientRect(hwnd_, &rc);
  }
  return rc;
}

void BrowserHostWindow::SetResizeCallback(ResizeCallback cb) { resize_cb_ = std::move(cb); }
void BrowserHostWindow::SetFocusCallback(FocusCallback cb) { focus_cb_ = std::move(cb); }

LRESULT CALLBACK BrowserHostWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  BrowserHostWindow* self = reinterpret_cast<BrowserHostWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (msg == WM_NCCREATE) {
    auto cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    self = reinterpret_cast<BrowserHostWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    if (self) self->hwnd_ = hwnd;
  }

  switch (msg) {
    case WM_SIZE:
      if (self) self->HandleResize();
      return 0;
    case WM_SETFOCUS:
      if (self) self->HandleFocus();
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      if (self) self->hwnd_ = nullptr;
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

void BrowserHostWindow::HandleResize() {
  if (!resize_cb_) return;
  RECT rc = ClientRect();
  const int w = static_cast<int>(rc.right - rc.left);
  const int h = static_cast<int>(rc.bottom - rc.top);
  resize_cb_(w, h);
}

void BrowserHostWindow::HandleFocus() {
  if (focus_cb_) focus_cb_();
}

}  // namespace phase73e
