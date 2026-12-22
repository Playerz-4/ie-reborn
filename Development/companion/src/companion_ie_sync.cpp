#include "companion_ie_sync.h"
#include "companion_log.h"

#include <ole2.h>
#include <exdisp.h>
#include <oleauto.h>
#include <cwchar>
#include <sstream>

namespace companion {

namespace {

IESyncController* g_controller = nullptr;

std::string RectStr(const RECT& r) {
  std::ostringstream out;
  out << "[" << r.left << "," << r.top << "," << r.right << "," << r.bottom
      << " " << (r.right - r.left) << "x" << (r.bottom - r.top) << "]";
  return out.str();
}

struct FindContext {
  HWND result = nullptr;
};

BOOL CALLBACK EnumChildProc(HWND hwnd, LPARAM lparam) {
  auto* ctx = reinterpret_cast<FindContext*>(lparam);
  if (!IsWindowVisible(hwnd)) return TRUE;
  wchar_t cls[128] = {};
  GetClassNameW(hwnd, cls, 128);
  if (wcscmp(cls, L"Internet Explorer_Server") == 0) {
    ctx->result = hwnd;
    return FALSE; // stop
  }
  return TRUE;
}

BOOL CALLBACK EnumFrameTabProc(HWND hwnd, LPARAM lparam) {
  auto* ctx = reinterpret_cast<FindContext*>(lparam);
  wchar_t cls[128] = {};
  GetClassNameW(hwnd, cls, 128);
  if (wcscmp(cls, L"Frame Tab") == 0 && IsWindowVisible(hwnd)) {
    // Search inside this visible frame tab.
    FindContext inner;
    EnumChildWindows(hwnd, &EnumChildProc, reinterpret_cast<LPARAM>(&inner));
    if (inner.result) {
      ctx->result = inner.result;
      return FALSE;
    }
  }
  return TRUE;
}

HWND FindIEFrameByPid(DWORD pid) {
  struct Ctx { DWORD pid; HWND hwnd; } ctx{pid, nullptr};
  EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
    auto* c = reinterpret_cast<Ctx*>(lp);
    DWORD wpid = 0;
    GetWindowThreadProcessId(hwnd, &wpid);
    if (wpid != c->pid || !IsWindowVisible(hwnd)) return TRUE;
    wchar_t cls[128] = {};
    GetClassNameW(hwnd, cls, 128);
    if (wcscmp(cls, L"IEFrame") == 0) { c->hwnd = hwnd; return FALSE; }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&ctx));
  return ctx.hwnd;
}

}  // namespace

IESyncController::~IESyncController() {
  Stop();
}

HWND IESyncController::LaunchIE(const std::wstring& url, std::wstring* error_out) {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool need_uninit = SUCCEEDED(hr);
  if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
    if (error_out) *error_out = L"CoInitializeEx failed";
    return nullptr;
  }

  IWebBrowser2* browser = nullptr;
  hr = CoCreateInstance(CLSID_InternetExplorer, nullptr, CLSCTX_LOCAL_SERVER,
                        IID_IWebBrowser2, reinterpret_cast<void**>(&browser));
  if (FAILED(hr) || !browser) {
    if (error_out) {
      wchar_t buf[64]; swprintf_s(buf, L"CoCreateInstance(InternetExplorer) failed hr=0x%08lX", hr);
      *error_out = buf;
    }
    if (need_uninit) CoUninitialize();
    return nullptr;
  }

  browser->put_Visible(VARIANT_TRUE);
  // Navigate to requested URL (or about:blank).
  VARIANT vurl; VariantInit(&vurl); vurl.vt = VT_BSTR;
  vurl.bstrVal = SysAllocString(url.empty() ? L"about:blank" : url.c_str());
  VARIANT empty; VariantInit(&empty);
  browser->Navigate2(&vurl, &empty, &empty, &empty, &empty);
  VariantClear(&vurl);

  SHANDLE_PTR raw_hwnd = 0;
  hr = browser->get_HWND(&raw_hwnd);
  HWND ie_hwnd = reinterpret_cast<HWND>(raw_hwnd);
  browser->Release();
  if (need_uninit) CoUninitialize();

  if (FAILED(hr) || !ie_hwnd || !IsWindow(ie_hwnd)) {
    if (error_out) *error_out = L"InternetExplorer HWND unavailable";
    return nullptr;
  }
  return ie_hwnd;
}

bool IESyncController::Attach(HWND ie_frame, CompanionWindow* window) {
  if (!ie_frame || !IsWindow(ie_frame) || !window) {
    LogLine("SYNC attach failed: invalid ie_frame/window");
    return false;
  }
  wchar_t cls[128] = {};
  GetClassNameW(ie_frame, cls, 128);
  if (wcscmp(cls, L"IEFrame") != 0) {
    LogLineW(std::wstring(L"SYNC attach warning: window class is not IEFrame: ") + cls);
    // continue anyway if it belongs to iexplore? we'll verify by process name below
  }
  DWORD pid = 0;
  GetWindowThreadProcessId(ie_frame, &pid);
  wchar_t procPath[MAX_PATH] = {};
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  bool is_iexplore = false;
  if (h) {
    DWORD sz = MAX_PATH;
    if (QueryFullProcessImageNameW(h, 0, procPath, &sz)) {
      std::wstring p(procPath);
      for (auto& c : p) c = (wchar_t)towlower(c);
      is_iexplore = p.find(L"\\iexplore.exe") != std::wstring::npos;
    }
    CloseHandle(h);
  }
  if (!is_iexplore) {
    LogLine("SYNC attach failed: target window is not owned by iexplore.exe");
    return false;
  }

  ie_frame_ = ie_frame;
  window_ = window;
  last_ie_pid_ = pid;
  g_controller = this;
  // Make overlay owned by IE frame so z-order tracks IE naturally.
  if (window_->overlay_mode() && window_->hwnd()) {
    SetWindowLongPtrW(window_->hwnd(), GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(ie_frame_));
  }
  {
    std::ostringstream out;
    out << "SYNC attached ie_frame=" << ie_frame_ << " pid=" << pid;
    LogLine(out.str());
  }
  LogLineW(std::wstring(L"SYNC ie class=") + cls);
  LogState("attach");
  return true;
}

void IESyncController::Start(UINT interval_ms) {
  if (!window_ || !ie_frame_) return;
  if (timer_id_) return;
  timer_id_ = SetTimer(window_->hwnd(), 0x4953 /*'IS'*/, interval_ms, &IESyncController::TimerProc);
  LogLine("SYNC timer started");
  Tick();
}

void IESyncController::Stop() {
  if (timer_id_ && window_ && window_->hwnd()) {
    KillTimer(window_->hwnd(), timer_id_);
  }
  timer_id_ = 0;
  if (g_controller == this) g_controller = nullptr;
}

void CALLBACK IESyncController::TimerProc(HWND, UINT, UINT_PTR, DWORD) {
  if (g_controller) g_controller->Tick();
}

bool IESyncController::IsOwnProcessWindow(HWND hwnd) {
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  return pid == GetCurrentProcessId();
}

std::map<HWND, HWND> IESyncController::EnumerateTabs(HWND ie_frame) {
  struct TabCtx {
    std::map<HWND, HWND>* tabs;
  } ctx{};

  std::map<HWND, HWND> tabs;
  ctx.tabs = &tabs;

  // Enumerate direct/descendant Frame Tab windows.
  struct FrameCtx { std::map<HWND, HWND>* tabs; } fctx{&tabs};
  EnumChildWindows(ie_frame, [](HWND hwnd, LPARAM lp) -> BOOL {
    auto* c = reinterpret_cast<FrameCtx*>(lp);
    wchar_t cls[128] = {};
    GetClassNameW(hwnd, cls, 128);
    if (wcscmp(cls, L"Frame Tab") != 0) return TRUE;

    // Find TabWindowClass inside this Frame Tab.
    struct Inner { HWND tab = nullptr; HWND content = nullptr; } inner;
    EnumChildWindows(hwnd, [](HWND child, LPARAM lp2) -> BOOL {
      auto* in = reinterpret_cast<Inner*>(lp2);
      wchar_t c2[128] = {};
      GetClassNameW(child, c2, 128);
      if (!in->tab && wcscmp(c2, L"TabWindowClass") == 0) {
        in->tab = child;
      }
      if (!in->content && wcscmp(c2, L"Internet Explorer_Server") == 0) {
        in->content = child;
      }
      return !(in->tab && in->content);
    }, reinterpret_cast<LPARAM>(&inner));

    if (inner.tab) {
      (*c->tabs)[inner.tab] = inner.content;
    }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&fctx));

  return tabs;
}

HWND IESyncController::FindActiveTab(HWND ie_frame) {
  HWND active = nullptr;
  EnumChildWindows(ie_frame, [](HWND hwnd, LPARAM lp) -> BOOL {
    auto* out = reinterpret_cast<HWND*>(lp);
    wchar_t cls[128] = {};
    GetClassNameW(hwnd, cls, 128);
    if (wcscmp(cls, L"TabWindowClass") != 0) return TRUE;
    if (IsWindowVisible(hwnd)) {
      *out = hwnd;
      return FALSE;
    }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&active));
  return active;
}

HWND IESyncController::FindVisibleIEFrame(DWORD preferred_pid) {
  struct Ctx { DWORD preferred_pid; HWND best; HWND any; } ctx{preferred_pid, nullptr, nullptr};
  EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
    auto* c = reinterpret_cast<Ctx*>(lp);
    if (!IsWindowVisible(hwnd)) return TRUE;
    wchar_t cls[128] = {};
    GetClassNameW(hwnd, cls, 128);
    if (wcscmp(cls, L"IEFrame") != 0) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    wchar_t procPath[MAX_PATH] = {};
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    bool is_ie = false;
    if (h) {
      DWORD sz = MAX_PATH;
      if (QueryFullProcessImageNameW(h, 0, procPath, &sz)) {
        std::wstring p(procPath);
        for (auto& ch : p) ch = (wchar_t)towlower(ch);
        is_ie = p.find(L"\\iexplore.exe") != std::wstring::npos;
      }
      CloseHandle(h);
    }
    if (!is_ie) return TRUE;
    if (!c->any) c->any = hwnd;
    if (c->preferred_pid != 0 && pid == c->preferred_pid) { c->best = hwnd; return FALSE; }
    if (c->preferred_pid == 0) { c->best = hwnd; return FALSE; }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&ctx));
  return ctx.best ? ctx.best : ctx.any;
}

HWND IESyncController::FindContentWindow(HWND ie_frame) {
  // Prefer the visible Internet Explorer_Server inside the visible Frame Tab.
  FindContext ctx;
  EnumChildWindows(ie_frame, &EnumFrameTabProc, reinterpret_cast<LPARAM>(&ctx));
  if (ctx.result) return ctx.result;
  // Fallback: any visible Internet Explorer_Server under the frame.
  ctx.result = nullptr;
  EnumChildWindows(ie_frame, &EnumChildProc, reinterpret_cast<LPARAM>(&ctx));
  return ctx.result;
}

bool IESyncController::UpdateContentRect() {
  active_tab_hwnd_ = FindActiveTab(ie_frame_);
  content_hwnd_ = FindContentWindow(ie_frame_);
  if (!content_hwnd_ || !IsWindow(content_hwnd_)) return false;
  return true;
}

void IESyncController::ApplyVisibilityAndPosition() {
  if (!window_ || !window_->hwnd()) return;
  if (!ie_frame_ || !IsWindow(ie_frame_)) {
    LogLine("SYNC IE window gone; closing companion");
    window_->Close();
    Stop();
    return;
  }

  if (IsIconic(ie_frame_)) {
    if (last_visible_) {
      ShowWindow(window_->hwnd(), SW_HIDE);
      last_visible_ = false;
      LogLine("SYNC hidden (IE minimized)");
    }
    return;
  }

  if (!UpdateContentRect()) {
    if (last_visible_) {
      ShowWindow(window_->hwnd(), SW_HIDE);
      last_visible_ = false;
      LogLine("SYNC hidden (content window not found)");
    }
    return;
  }

  RECT r = {};
  if (!GetWindowRect(content_hwnd_, &r)) return;
  // Clamp to non-negative size.
  if (r.right <= r.left || r.bottom <= r.top) return;

  // Overlay is owned by IE frame (GWLP_HWNDPARENT set on attach), so it stays
  // in IE's z-order band and won't float above unrelated apps. Show whenever
  // IE is visible and not minimized.
  bool shouldShow = IsWindowVisible(ie_frame_) && !IsIconic(ie_frame_);

  // Hide when another app is foreground AND IE is not foreground, to satisfy
  // "must not remain floating above unrelated applications" even in cases where
  // owner z-order is insufficient. But do not hide when IE itself is foreground.
  HWND fg = GetForegroundWindow();
  DWORD fgPid = 0;
  if (fg) GetWindowThreadProcessId(fg, &fgPid);
  DWORD iePid = 0; GetWindowThreadProcessId(ie_frame_, &iePid);
  bool ieForeground = (fg == ie_frame_) || (fgPid == iePid);
  bool selfForeground = (fg == window_->hwnd()) || (fgPid == GetCurrentProcessId());
  if (!ieForeground && !selfForeground) {
    shouldShow = false;
  }

  bool rectChanged = memcmp(&r, &last_rect_, sizeof(RECT)) != 0;
  if (!last_visible_ && shouldShow) {
    ShowWindow(window_->hwnd(), SW_SHOWNOACTIVATE);
    last_visible_ = true;
    LogState("show");
  } else if (last_visible_ && !shouldShow) {
    ShowWindow(window_->hwnd(), SW_HIDE);
    last_visible_ = false;
    LogState("hide-not-foreground");
    last_rect_ = r;
    return;
  }

  if (shouldShow && (rectChanged || !last_visible_)) {
    SetWindowPos(window_->hwnd(), HWND_TOP,
                 r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    window_->SetOverlayBounds(r.right - r.left, r.bottom - r.top);
    last_rect_ = r;
    std::ostringstream out;
    out << "SYNC moved " << RectStr(r);
    LogLine(out.str());
  }
}

void IESyncController::Tick() {
  if (!ie_frame_) return;
  ApplyVisibilityAndPosition();
}

void IESyncController::LogState(const char* reason) {
  std::ostringstream out;
  out << "SYNC state reason=" << reason
      << " ie_frame=" << ie_frame_
      << " content=" << content_hwnd_
      << " visible=" << (last_visible_ ? 1 : 0);
  if (content_hwnd_ && IsWindow(content_hwnd_)) {
    RECT r = {}; GetWindowRect(content_hwnd_, &r);
    out << " rect=" << RectStr(r);
  }
  LogLine(out.str());
}

}  // namespace companion
