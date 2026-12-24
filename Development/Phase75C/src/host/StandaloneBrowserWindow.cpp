#include "host/StandaloneBrowserWindow.h"
#include <commctrl.h>
#include "include/cef_browser.h"

#pragma comment(lib, "comctl32.lib")

namespace phase75c {
namespace {
constexpr int kIdBack = 1001;
constexpr int kIdForward = 1002;
constexpr int kIdRefresh = 1003;
constexpr int kIdStop = 1004;
constexpr int kIdHome = 1005;
constexpr int kIdFavorites = 1006;
constexpr int kIdNewTab = 1007;
constexpr int kIdAddress = 1010;
constexpr int kIdSearch = 1011;
constexpr wchar_t kClassName[] = L"IERebornPhase75CWindow";
}

StandaloneBrowserWindow::~StandaloneBrowserWindow() { Destroy(); }

bool StandaloneBrowserWindow::Create(HINSTANCE instance, int /*nCmdShow*/, const std::wstring& title) {
  instance_ = instance;
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = StandaloneBrowserWindow::WndProc;
  wc.hInstance = instance_;
  wc.lpszClassName = kClassName;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  RegisterClassExW(&wc); // ignore already-registered

  hwnd_ = CreateWindowExW(0, kClassName, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                          CW_USEDEFAULT, CW_USEDEFAULT, 1200, 800, nullptr, nullptr, instance_, this);
  if (!hwnd_) return false;

  auto mkBtn = [&](const wchar_t* text, int id) {
    return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                           0,0,0,0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(static_cast<int>(id))), instance_, nullptr);
  };
  btn_back_ = mkBtn(L"Back", kIdBack);
  btn_forward_ = mkBtn(L"Forward", kIdForward);
  btn_refresh_ = mkBtn(L"Refresh", kIdRefresh);
  btn_stop_ = mkBtn(L"Stop", kIdStop);
  btn_home_ = mkBtn(L"Home", kIdHome);
  btn_favorites_ = mkBtn(L"Favorites", kIdFavorites);
  btn_newtab_ = mkBtn(L"+", kIdNewTab);

  address_label_ = CreateWindowExW(0, L"STATIC", L"Address:", WS_CHILD | WS_VISIBLE,
                                   0,0,0,0, hwnd_, nullptr, instance_, nullptr);
  address_edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"about:blank",
                                  WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                  0,0,0,0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdAddress)), instance_, nullptr);
  search_label_ = CreateWindowExW(0, L"STATIC", L"Search:", WS_CHILD | WS_VISIBLE,
                                  0,0,0,0, hwnd_, nullptr, instance_, nullptr);
  search_edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                 0,0,0,0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdSearch)), instance_, nullptr);
  tab_strip_ = CreateWindowExW(0, WC_TABCONTROLW, L"",
                               WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                               0,0,0,0, hwnd_, nullptr, instance_, nullptr);
  // one default tab
  TCITEMW ti{}; ti.mask = TCIF_TEXT; ti.pszText = const_cast<wchar_t*>(L"Tab 1");
  TabCtrl_InsertItem(tab_strip_, 0, &ti);

  content_host_ = CreateWindowExW(0, L"STATIC", L"",
                                  WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                                  0,0,0,0, hwnd_, nullptr, instance_, nullptr);
  open_ = true;
  Layout();
  return true;
}

void StandaloneBrowserWindow::Show(int nCmdShow) {
  if (hwnd_) ShowWindow(hwnd_, nCmdShow ? nCmdShow : SW_SHOW);
  if (hwnd_) UpdateWindow(hwnd_);
}

void StandaloneBrowserWindow::Destroy() {
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
  open_ = false;
}

void StandaloneBrowserWindow::RequestClose() { open_ = false; }

RECT StandaloneBrowserWindow::ContentRect() const {
  RECT rc{0,0,800,600};
  if (!content_host_) return rc;
  GetClientRect(content_host_, &rc);
  MapWindowPoints(content_host_, hwnd_, reinterpret_cast<POINT*>(&rc), 2);
  return rc;
}

void StandaloneBrowserWindow::SetBrowserManager(phase73e::CefBrowserManager* manager, int browser_id) {
  manager_ = manager;
  browser_id_ = browser_id;
  Layout();
}

void StandaloneBrowserWindow::Layout() {
  if (!hwnd_) return;
  RECT rc; GetClientRect(hwnd_, &rc);
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  const int pad = 4;
  const int btnW = 72;
  const int btnH = 28;
  int x = pad;
  int y = pad;
  MoveWindow(btn_back_, x, y, btnW, btnH, TRUE); x += btnW + pad;
  MoveWindow(btn_forward_, x, y, btnW, btnH, TRUE); x += btnW + pad;
  MoveWindow(btn_refresh_, x, y, btnW, btnH, TRUE); x += btnW + pad;
  MoveWindow(btn_stop_, x, y, btnW, btnH, TRUE); x += btnW + pad;
  MoveWindow(btn_home_, x, y, btnW, btnH, TRUE); x += btnW + pad;
  MoveWindow(btn_favorites_, x, y, 80, btnH, TRUE); x += 80 + pad;
  MoveWindow(btn_newtab_, x, y, 32, btnH, TRUE);

  y += btnH + pad;
  const int labelW = 60;
  const int searchW = 240;
  MoveWindow(address_label_, pad, y + 4, labelW, 20, TRUE);
  MoveWindow(address_edit_, pad + labelW, y, w - pad*4 - labelW - searchW - labelW, 24, TRUE);
  const int searchX = w - pad - searchW;
  MoveWindow(search_label_, searchX - labelW, y + 4, labelW, 20, TRUE);
  MoveWindow(search_edit_, searchX, y, searchW, 24, TRUE);

  y += 28 + pad;
  const int tabH = 24;
  MoveWindow(tab_strip_, pad, y, w - pad*2, tabH, TRUE);
  y += tabH + pad;
  MoveWindow(content_host_, pad, y, w - pad*2, h - y - pad, TRUE);

  if (manager_ && browser_id_ != 0) {
    auto inst = manager_->GetInstance(browser_id_);
    if (inst && inst->browser() && inst->browser()->GetHost()) {
      HWND cef = inst->browser()->GetHost()->GetWindowHandle();
      if (cef) {
        RECT cr; GetClientRect(content_host_, &cr);
        SetWindowPos(cef, nullptr, 0, 0, cr.right - cr.left, cr.bottom - cr.top, SWP_NOZORDER);
      }
    }
  }
}

void StandaloneBrowserWindow::OnCommand(WPARAM wp) {
  const int id = LOWORD(wp);
  auto inst = (manager_ && browser_id_ != 0) ? manager_->GetInstance(browser_id_) : nullptr;
  CefRefPtr<CefBrowser> b = inst ? inst->browser() : nullptr;
  switch (id) {
    case kIdBack: if (b && b->CanGoBack()) b->GoBack(); break;
    case kIdForward: if (b && b->CanGoForward()) b->GoForward(); break;
    case kIdRefresh: if (b) b->Reload(); break;
    case kIdStop: if (b) b->StopLoad(); break;
    case kIdHome:
      if (b) b->GetMainFrame()->LoadURL("about:blank");
      SetWindowTextW(address_edit_, L"about:blank");
      break;
    case kIdFavorites:
      MessageBoxW(hwnd_, L"Favorites UI is a placeholder in Phase 7.5.3C.", L"IE Reborn", MB_OK | MB_ICONINFORMATION);
      break;
    case kIdNewTab:
      MessageBoxW(hwnd_, L"Multi-tab UI foundation only; additional tab creation not wired in this slice.", L"IE Reborn", MB_OK | MB_ICONINFORMATION);
      break;
    case kIdAddress:
      if (HIWORD(wp) == EN_KILLFOCUS) { /* no-op */ }
      break;
    default:
      break;
  }
}

LRESULT CALLBACK StandaloneBrowserWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  StandaloneBrowserWindow* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    self = reinterpret_cast<StandaloneBrowserWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  } else {
    self = reinterpret_cast<StandaloneBrowserWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (self) return self->HandleMessage(msg, wp, lp);
  return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT StandaloneBrowserWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_SIZE:
      Layout();
      return 0;
    case WM_COMMAND:
      OnCommand(wp);
      return 0;
    case WM_CLOSE:
      open_ = false;
      DestroyWindow(hwnd_);
      hwnd_ = nullptr;
      return 0;
    case WM_DESTROY:
      open_ = false;
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(hwnd_, msg, wp, lp);
  }
}

} // namespace phase75c

