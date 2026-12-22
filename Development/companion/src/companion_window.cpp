#include "companion_window.h"
#include "companion_log.h"

#include "include/cef_app.h"

#include <commctrl.h>
#include <string>
#include <windowsx.h>

namespace companion {

namespace {

const wchar_t kWindowClass[] = L"IERebornCompanionWindowClass";

const int kToolbarHeight = 40;
const int kStatusHeight = 28;
const int kButtonWidth = 66;
const int kGoWidth = 54;
const int kMargin = 6;

const int kIdBack = 1001;
const int kIdForward = 1002;
const int kIdRefresh = 1003;
const int kIdStop = 1004;
const int kIdAddress = 1005;
const int kIdGo = 1006;
const int kIdTitle = 1007;
const int kIdStatus = 1008;

HINSTANCE g_instance = nullptr;

}  // namespace

bool CompanionWindow::Register() {
  g_instance = GetModuleHandleW(nullptr);

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &CompanionWindow::WndProc;
  wc.hInstance = g_instance;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&wc)) {
    LogLine("WINDOW RegisterClassExW failed");
    return false;
  }

  InitCommonControls();
  return true;
}

bool CompanionWindow::Create(int nCmdShow, const std::wstring& initial_url) {
  HWND hwnd = CreateWindowExW(
      0, kWindowClass, L"IE Reborn Companion - Chromium 156",
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
      1024, 720, nullptr, nullptr, g_instance, this);
  if (!hwnd) {
    DWORD err = GetLastError();
    LogLine("WINDOW CreateWindowExW failed err=" + std::to_string(err));
    return false;
  }
  hwnd_ = hwnd;

  int y = kMargin;
  back_button_ = CreateWindowExW(0, L"BUTTON", L"Back",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, kMargin, y, kButtonWidth, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdBack)), g_instance, nullptr);
  forward_button_ = CreateWindowExW(0, L"BUTTON", L"Forward",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, kMargin + kButtonWidth + 4, y, kButtonWidth, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdForward)), g_instance, nullptr);
  refresh_button_ = CreateWindowExW(0, L"BUTTON", L"Refresh",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, kMargin + 2 * (kButtonWidth + 4), y, kButtonWidth, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdRefresh)), g_instance, nullptr);
  stop_button_ = CreateWindowExW(0, L"BUTTON", L"Stop",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, kMargin + 3 * (kButtonWidth + 4), y, kButtonWidth, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdStop)), g_instance, nullptr);

  int addr_x = kMargin + 4 * (kButtonWidth + 4) + 4;
  address_edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", initial_url.c_str(),
      WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, addr_x, y, 400, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdAddress)), g_instance, nullptr);
  if (address_edit_) {
    LONG_PTR orig = GetWindowLongPtrW(address_edit_, GWLP_WNDPROC);
    address_original_proc_ = reinterpret_cast<HWND>(orig);
    SetWindowLongPtrW(address_edit_, GWLP_WNDPROC,
                      reinterpret_cast<LONG_PTR>(&CompanionWindow::AddressProc));
    SendMessageW(address_edit_, WM_SETFONT,
                 reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
  }

  go_button_ = CreateWindowExW(0, L"BUTTON", L"Go",
      WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, addr_x + 404, y, kGoWidth, 26,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdGo)), g_instance, nullptr);

  title_static_ = CreateWindowExW(0, L"STATIC", L"",
      WS_CHILD | WS_VISIBLE | SS_LEFT, kMargin, kToolbarHeight + 2, 400, 20,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdTitle)), g_instance, nullptr);
  status_static_ = CreateWindowExW(0, L"STATIC", L"Ready",
      WS_CHILD | WS_VISIBLE | SS_LEFT, kMargin + 410, kToolbarHeight + 2, 400, 20,
      hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdStatus)), g_instance, nullptr);

  UpdateButtonStates();
  Layout();
  ShowWindow(hwnd_, nCmdShow > 0 ? nCmdShow : SW_SHOW);
  UpdateWindow(hwnd_);
  LogLine("WINDOW created");
  return true;
}

bool CompanionWindow::CreateOverlay(const std::wstring& initial_url) {
  overlay_mode_ = true;
  (void)initial_url;
  HWND hwnd = CreateWindowExW(
      WS_EX_TOOLWINDOW, kWindowClass, L"IE Reborn Companion Overlay",
      WS_POPUP | WS_CLIPCHILDREN, 0, 0, 100, 100, nullptr, nullptr, g_instance, this);
  if (!hwnd) {
    DWORD err = GetLastError();
    LogLine("OVERLAY CreateWindowExW failed err=" + std::to_string(err));
    return false;
  }
  hwnd_ = hwnd;
  // Hidden until sync positions it.
  ShowWindow(hwnd_, SW_HIDE);
  LogLine("WINDOW overlay created");
  return true;
}

RECT CompanionWindow::WebBounds() const {
  RECT client = {};
  GetClientRect(hwnd_, &client);
  if (overlay_mode_) {
    return client;
  }
  RECT bounds = {0, kToolbarHeight + kStatusHeight,
                 client.right, client.bottom};
  if (bounds.bottom < bounds.top) bounds.bottom = bounds.top;
  return bounds;
}

void CompanionWindow::Layout() {
  if (!hwnd_) return;
  RECT client = {};
  GetClientRect(hwnd_, &client);
  int width = client.right;
  int height = client.bottom;
  if (width <= 0 || height <= 0) return;

  if (!overlay_mode_) {
    if (!address_edit_) return;
    int addr_x = kMargin + 4 * (kButtonWidth + 4) + 4;
    int addr_w = width - addr_x - kGoWidth - 2 * kMargin;
    if (addr_w < 120) addr_w = 120;
    MoveWindow(address_edit_, addr_x, kMargin, addr_w, 26, TRUE);
    MoveWindow(go_button_, addr_x + addr_w + 4, kMargin, kGoWidth, 26, TRUE);

    int bar_y = height - kStatusHeight;
    MoveWindow(title_static_, kMargin, bar_y + 4, width / 2 - 2 * kMargin, 20, TRUE);
    MoveWindow(status_static_, width / 2 + kMargin, bar_y + 4, width / 2 - 2 * kMargin, 20, TRUE);
  }

  RECT web = WebBounds();
  if (browser_) {
    HWND browser_hwnd = browser_->GetHost()->GetWindowHandle();
    if (browser_hwnd) {
      browser_->GetHost()->NotifyMoveOrResizeStarted();
      SetWindowPos(browser_hwnd, nullptr, web.left, web.top,
                   web.right - web.left, web.bottom - web.top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }
}

void CompanionWindow::SetOverlayBounds(int width, int height) {
  if (!overlay_mode_ || !hwnd_) return;
  if (width < 1) width = 1;
  if (height < 1) height = 1;
  // Size the child browser to fill the overlay client.
  if (browser_) {
    HWND browser_hwnd = browser_->GetHost()->GetWindowHandle();
    if (browser_hwnd) {
      browser_->GetHost()->NotifyMoveOrResizeStarted();
      SetWindowPos(browser_hwnd, nullptr, 0, 0, width, height,
                   SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }
}

void CompanionWindow::AttachBrowser(CefRefPtr<CefBrowser> browser) {
  SetActiveBrowser(browser);
  LogLine("WINDOW browser attached");
}

void CompanionWindow::SetActiveBrowser(CefRefPtr<CefBrowser> browser) {
  browser_ = browser;
  Layout();
  HWND browser_hwnd = browser ? browser->GetHost()->GetWindowHandle() : nullptr;
  if (browser_hwnd) {
    ShowWindow(browser_hwnd, SW_SHOW);
    // Ensure browser fills overlay client area immediately.
    RECT client = {};
    GetClientRect(hwnd_, &client);
    int w = client.right - client.left;
    int h = client.bottom - client.top;
    if (w > 0 && h > 0) {
      browser->GetHost()->NotifyMoveOrResizeStarted();
      SetWindowPos(browser_hwnd, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }
}

void CompanionWindow::OnBrowserClosed() {
  browser_ = nullptr;
  if (hwnd_ && !closing_) {
    closing_ = true;
    DestroyWindow(hwnd_);
  }
}

void CompanionWindow::Navigate(const std::wstring& url) {
  SetAddressText(url);
  if (!browser_) return;
  CefRefPtr<CefFrame> frame = browser_->GetMainFrame();
  if (frame) {
    frame->LoadURL(CefString(url.c_str()));
  }
}

void CompanionWindow::GoBack() {
  if (browser_ && browser_->CanGoBack()) browser_->GoBack();
}

void CompanionWindow::GoForward() {
  if (browser_ && browser_->CanGoForward()) browser_->GoForward();
}

void CompanionWindow::Reload() {
  if (browser_) browser_->Reload();
}

void CompanionWindow::StopLoad() {
  if (browser_) browser_->StopLoad();
}

void CompanionWindow::SetAddressText(const std::wstring& url) {
  if (address_edit_) SetWindowTextW(address_edit_, url.c_str());
}

void CompanionWindow::SetTitleText(const std::wstring& title) {
  if (title_static_) SetWindowTextW(title_static_, title.c_str());
  std::wstring caption = title.empty()
      ? std::wstring(L"IE Reborn Companion - Chromium 156")
      : title + L" - IE Reborn Companion";
  if (hwnd_) SetWindowTextW(hwnd_, caption.c_str());
}

void CompanionWindow::SetStatusText(const std::wstring& status) {
  if (status_static_) SetWindowTextW(status_static_, status.c_str());
}

void CompanionWindow::SetNavigationState(bool can_go_back, bool can_go_forward) {
  can_go_back_ = can_go_back;
  can_go_forward_ = can_go_forward;
  UpdateButtonStates();
}

void CompanionWindow::UpdateButtonStates() {
  if (back_button_) EnableWindow(back_button_, can_go_back_ ? TRUE : FALSE);
  if (forward_button_) EnableWindow(forward_button_, can_go_forward_ ? TRUE : FALSE);
}

std::wstring CompanionWindow::address_text() const {
  if (!address_edit_) return L"";
  int len = GetWindowTextLengthW(address_edit_);
  std::wstring value(static_cast<size_t>(len), L'\0');
  if (len > 0) GetWindowTextW(address_edit_, &value[0], len + 1);
  return value;
}

std::wstring CompanionWindow::title_text() const {
  if (!title_static_) return L"";
  int len = GetWindowTextLengthW(title_static_);
  std::wstring value(static_cast<size_t>(len), L'\0');
  if (len > 0) GetWindowTextW(title_static_, &value[0], len + 1);
  return value;
}

void CompanionWindow::Close() {
  if (closing_) return;
  closing_ = true;
  if (browser_) {
    browser_->GetHost()->CloseBrowser(true);
  } else if (hwnd_) {
    DestroyWindow(hwnd_);
  }
}

LRESULT CALLBACK CompanionWindow::WndProc(
    HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  CompanionWindow* self = nullptr;
  if (message == WM_NCCREATE) {
    CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    self = static_cast<CompanionWindow*>(cs->lpCreateParams);
    if (self) self->hwnd_ = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<CompanionWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
  return self->HandleMessage(hwnd, message, wparam, lparam);
}

LRESULT CompanionWindow::HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_SIZE:
      Layout();
      return 0;

    case WM_COMMAND: {
      int id = LOWORD(wparam);
      int code = HIWORD(wparam);
      if (id == kIdAddress && code == EN_CHANGE) {
        // Address text is maintained by the handler; no action on typing.
        return 0;
      }
      if (code == BN_CLICKED || (id == kIdAddress && code == 0)) {
        switch (id) {
          case kIdBack:
            LogLine("UI Back clicked");
            GoBack();
            return 0;
          case kIdForward:
            LogLine("UI Forward clicked");
            GoForward();
            return 0;
          case kIdRefresh:
            LogLine("UI Refresh clicked");
            Reload();
            return 0;
          case kIdStop:
            LogLine("UI Stop clicked");
            StopLoad();
            return 0;
          case kIdGo: {
            std::wstring url = address_text();
            LogLineW(L"UI Go clicked url=" + url);
            Navigate(url);
            return 0;
          }
        }
      }
      return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    case WM_CLOSE:
      LogLine("WINDOW WM_CLOSE");
      Close();
      return 0;

    case WM_DESTROY:
      LogLine("WINDOW WM_DESTROY");
      if (closing_) {
        // Ensure CEF loop exits (multi-browser path; single-browser also calls
        // CefQuitMessageLoop from OnBeforeClose which is harmless if repeated).
        CefQuitMessageLoop();
      }
      return 0;

    default:
      return DefWindowProcW(hwnd, message, wparam, lparam);
  }
}

LRESULT CALLBACK CompanionWindow::AddressProc(
    HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  CompanionWindow* parent = reinterpret_cast<CompanionWindow*>(
      GetWindowLongPtrW(GetParent(hwnd), GWLP_USERDATA));
  WNDPROC orig = parent ? reinterpret_cast<WNDPROC>(parent->address_original_proc_) : nullptr;
  if (message == WM_KEYDOWN && wparam == VK_RETURN) {
    if (parent) {
      SendMessageW(GetParent(hwnd), WM_COMMAND,
                   MAKEWPARAM(kIdGo, BN_CLICKED), reinterpret_cast<LPARAM>(hwnd));
    }
    return 0;
  }
  if (orig) return CallWindowProcW(orig, hwnd, message, wparam, lparam);
  return DefWindowProcW(hwnd, message, wparam, lparam);
}

}  // namespace companion
