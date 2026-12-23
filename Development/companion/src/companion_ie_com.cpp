#include "companion_ie_com.h"
#include "companion_log.h"

#include <ole2.h>
#include <oleauto.h>
#include <oleacc.h>
#include <exdispid.h>
#include <shlguid.h>
#include <sstream>
#include <vector>

#pragma comment(lib, "Oleacc.lib")

namespace companion {

namespace {
IEComController* g_com = nullptr;

std::wstring BstrToW(BSTR b) {
  if (!b) return L"";
  return std::wstring(b, SysStringLen(b));
}
bool IsNavigableUrl(const std::wstring& url) {
  if (url.empty()) return false;
  if (url == L"about:blank") return false;
  if (url.rfind(L"about:", 0) == 0) return false;
  if (url.rfind(L"javascript:", 0) == 0) return false;
  if (url.rfind(L"res://", 0) == 0) return false;
  // Allow http/https/file and other normal navigations.
  return true;
}

void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild,
                           DWORD /*dwEventThread*/, DWORD /*dwmsEventTime*/) {
  if (event != EVENT_OBJECT_INVOKED) return;
  if (!g_com) return;
  if (!hwnd) return;
  HWND root = GetAncestor(hwnd, GA_ROOT);
  if (root != g_com->ie_frame()) return;

  IAccessible* acc = nullptr;
  VARIANT child; VariantInit(&child);
  HRESULT hr = AccessibleObjectFromEvent(hwnd, idObject, idChild, &acc, &child);
  if (FAILED(hr) || !acc) return;

  BSTR name = nullptr;
  acc->get_accName(child, &name);
  std::wstring n = BstrToW(name);
  if (name) SysFreeString(name);
  acc->Release();

  if (n.empty()) return;
  // Best-effort name matching (IE English UI; may vary by locale).
  auto starts = [&](const wchar_t* prefix) {
    return n.rfind(prefix, 0) == 0;
  };
  if (starts(L"Back")) g_com->HandleCommand(IEComController::Command::Back);
  else if (starts(L"Forward")) g_com->HandleCommand(IEComController::Command::Forward);
  else if (starts(L"Refresh")) g_com->HandleCommand(IEComController::Command::Refresh);
  else if (starts(L"Stop")) g_com->HandleCommand(IEComController::Command::Stop);
}
}  // namespace

class IEComSink : public IDispatch {
 public:
  explicit IEComSink(IEComController* owner) : owner_(owner) {}
  void DetachOwner() { owner_ = nullptr; }

  // IUnknown
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    if (riid == IID_IUnknown || riid == IID_IDispatch || riid == DIID_DWebBrowserEvents2) {
      *ppv = static_cast<IDispatch*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
  ULONG STDMETHODCALLTYPE Release() override {
    ULONG r = InterlockedDecrement(&ref_);
    if (r == 0) delete this;
    return r;
  }

  // IDispatch
  HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* pctinfo) override { if (pctinfo) *pctinfo = 0; return S_OK; }
  HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo**) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE Invoke(DISPID dispIdMember, REFIID, LCID, WORD, DISPPARAMS* pDispParams,
                                   VARIANT* pVarResult, EXCEPINFO*, UINT*) override {
    if (dispIdMember == DISPID_BEFORENAVIGATE2 && pDispParams && pDispParams->cArgs >= 6) {
      // Args are in reverse order: Cancel, Headers, PostData, Flags, TargetFrameName, URL, pDisp
      VARIANT* vUrl = &pDispParams->rgvarg[pDispParams->cArgs - 2]; // URL
      VARIANT* vCancel = &pDispParams->rgvarg[0]; // Cancel
      std::wstring url;
      if (vUrl) {
        if (vUrl->vt == (VT_BYREF | VT_VARIANT) && vUrl->pvarVal) {
          if (vUrl->pvarVal->vt == VT_BSTR) url = BstrToW(vUrl->pvarVal->bstrVal);
        } else if (vUrl->vt == VT_BSTR) {
          url = BstrToW(vUrl->bstrVal);
        } else if (vUrl->vt == (VT_BYREF | VT_BSTR) && vUrl->pbstrVal) {
          url = BstrToW(*vUrl->pbstrVal);
        }
      }
      bool cancel = false;
      if (owner_ && !url.empty()) {
        owner_->HandleBeforeNavigate2(url, &cancel);
      }
      if (cancel && vCancel) {
        if (vCancel->vt == (VT_BYREF | VT_BOOL) && vCancel->pboolVal) {
          *vCancel->pboolVal = VARIANT_TRUE;
        } else if (vCancel->vt == (VT_BYREF | VT_VARIANT) && vCancel->pvarVal) {
          VariantClear(vCancel->pvarVal);
          vCancel->pvarVal->vt = VT_BOOL;
          vCancel->pvarVal->boolVal = VARIANT_TRUE;
        } else if (vCancel->vt == VT_BOOL) {
          vCancel->boolVal = VARIANT_TRUE;
        }
      }
    }
    if (pVarResult) { VariantInit(pVarResult); }
    return S_OK;
  }

 private:
  volatile LONG ref_ = 1;
  IEComController* owner_ = nullptr;
};

IEComController::~IEComController() { Detach(); }

bool IEComController::AttachToFrame(HWND ie_frame) {
  Detach();
  if (!ie_frame || !IsWindow(ie_frame)) return false;
  ie_frame_ = ie_frame;

  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  (void)hr; // may be S_FALSE/RPC_E_CHANGED_MODE

  IShellWindows* shell = nullptr;
  hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows, (void**)&shell);
  if (FAILED(hr) || !shell) {
    LogLine("COM ShellWindows unavailable");
    return false;
  }
  long count = 0;
  shell->get_Count(&count);
  int advised = 0;
  for (long i = 0; i < count; ++i) {
    VARIANT idx; VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
    IDispatch* disp = nullptr;
    hr = shell->Item(idx, &disp);
    if (FAILED(hr) || !disp) continue;
    IWebBrowser2* wb = nullptr;
    hr = disp->QueryInterface(IID_IWebBrowser2, (void**)&wb);
    disp->Release();
    if (FAILED(hr) || !wb) continue;
    SHANDLE_PTR hwnd = 0;
    wb->get_HWND(&hwnd);
    if (reinterpret_cast<HWND>(hwnd) != ie_frame) { wb->Release(); continue; }

    // Match: advise this browser object (one per tab).
    browsers_.push_back(wb);
    if (!browser_) browser_ = wb; // non-owning alias to first

    // Capture initial URL so we don't re-route it.
    BSTR loc = nullptr;
    if (SUCCEEDED(wb->get_LocationURL(&loc)) && loc) {
      last_seen_url_[wb] = BstrToW(loc);
      SysFreeString(loc);
    }

    IConnectionPointContainer* cpc = nullptr;
    hr = wb->QueryInterface(IID_IConnectionPointContainer, (void**)&cpc);
    if (SUCCEEDED(hr) && cpc) {
      IConnectionPoint* cp = nullptr;
      hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
      if (SUCCEEDED(hr) && cp) {
        IEComSink* sink = new IEComSink(this);
        DWORD cookie = 0;
        hr = cp->Advise(sink, &cookie);
        if (SUCCEEDED(hr)) {
          cps_.push_back(cp);
          cookies_.push_back(cookie);
          sinks_.push_back(sink);
          advised++;
        } else {
          sink->Release();
          cp->Release();
        }
      }
      cpc->Release();
    }
  }
  shell->Release();
  if (advised == 0) {
    LogLine("COM no DWebBrowserEvents2 sinks advised for frame");
    return browser_ != nullptr;
  }
  { std::ostringstream out; out << "COM DWebBrowserEvents2 advised count=" << advised; LogLine(out.str()); }

  g_com = this;
  if (!win_event_hook_) {
    DWORD pid = 0; GetWindowThreadProcessId(ie_frame_, &pid);
    win_event_hook_ = SetWinEventHook(EVENT_OBJECT_INVOKED, EVENT_OBJECT_INVOKED, nullptr,
                                      &WinEventProc, pid, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    if (win_event_hook_) LogLine("COM WinEventHook installed");
    else LogLine("COM WinEventHook failed");
  }
  return true;
}

void IEComController::Refresh() {
  if (!ie_frame_ || !IsWindow(ie_frame_)) return;
  IShellWindows* shell = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows, (void**)&shell);
  if (FAILED(hr) || !shell) return;
  long count = 0;
  shell->get_Count(&count);
  int added = 0;
  for (long i = 0; i < count; ++i) {
    VARIANT idx; VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
    IDispatch* disp = nullptr;
    hr = shell->Item(idx, &disp);
    if (FAILED(hr) || !disp) continue;
    IWebBrowser2* wb = nullptr;
    hr = disp->QueryInterface(IID_IWebBrowser2, (void**)&wb);
    disp->Release();
    if (FAILED(hr) || !wb) continue;
    SHANDLE_PTR hwnd = 0;
    wb->get_HWND(&hwnd);
    if (reinterpret_cast<HWND>(hwnd) != ie_frame_) { wb->Release(); continue; }

    // Skip if already advised (identity via IUnknown).
    IUnknown* unkNew = nullptr;
    wb->QueryInterface(IID_IUnknown, (void**)&unkNew);
    bool known = false;
    for (auto* existing : browsers_) {
      IUnknown* unkOld = nullptr;
      existing->QueryInterface(IID_IUnknown, (void**)&unkOld);
      if (unkOld && unkNew && unkOld == unkNew) known = true;
      if (unkOld) unkOld->Release();
      if (known) break;
    }
    if (unkNew) unkNew->Release();
    if (known) { wb->Release(); continue; }

    browsers_.push_back(wb);
    if (!browser_) browser_ = wb;
    BSTR loc = nullptr;
    if (SUCCEEDED(wb->get_LocationURL(&loc)) && loc) {
      last_seen_url_[wb] = BstrToW(loc);
      SysFreeString(loc);
    }
    IConnectionPointContainer* cpc = nullptr;
    hr = wb->QueryInterface(IID_IConnectionPointContainer, (void**)&cpc);
    if (SUCCEEDED(hr) && cpc) {
      IConnectionPoint* cp = nullptr;
      hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
      if (SUCCEEDED(hr) && cp) {
        IEComSink* sink = new IEComSink(this);
        DWORD cookie = 0;
        hr = cp->Advise(sink, &cookie);
        if (SUCCEEDED(hr)) {
          cps_.push_back(cp);
          cookies_.push_back(cookie);
          sinks_.push_back(sink);
          added++;
        } else {
          sink->Release();
          cp->Release();
        }
      }
      cpc->Release();
    }
  }
  shell->Release();
  if (added > 0) { std::ostringstream out; out << "COM advised new count=" << added << " total=" << browsers_.size(); LogLine(out.str()); }
}

void IEComController::PollLocationChanges() {
  // Fallback: if a browser navigated to a URL we didn't route via BeforeNavigate2
  // (e.g. missed event / favorites path), detect it and route to Chromium.
  if (!on_navigate_ || !ie_frame_ || !IsWindow(ie_frame_)) return;
  for (auto* wb : browsers_) {
    if (!wb) continue;
    BSTR loc = nullptr;
    if (FAILED(wb->get_LocationURL(&loc)) || !loc) continue;
    std::wstring url = BstrToW(loc);
    SysFreeString(loc);
    auto it = last_seen_url_.find(wb);
    std::wstring prev = (it == last_seen_url_.end()) ? L"" : it->second;
    if (url == prev) continue;
    last_seen_url_[wb] = url;
    if (!IsNavigableUrl(url)) continue;
    if (url == last_routed_url_) continue;
    // Avoid re-routing our own bing normalization churn: only route when IE actually moved.
    LogLineW(L"COM PollLocationChange url=" + url);
    last_routed_url_ = url;
    // Stop Trident from continuing and route to Chromium.
    wb->Stop();
    on_navigate_(url);
  }
}

void IEComController::Detach() {
  if (win_event_hook_) { UnhookWinEvent(win_event_hook_); win_event_hook_ = nullptr; }
  if (g_com == this) g_com = nullptr;
  for (auto* s : sinks_) { if (s) s->DetachOwner(); }
  for (size_t i = 0; i < cps_.size(); ++i) {
    if (cps_[i] && i < cookies_.size() && cookies_[i]) {
      cps_[i]->Unadvise(cookies_[i]);
    }
  }
  for (auto* s : sinks_) { if (s) s->Release(); }
  for (auto* cp : cps_) { if (cp) cp->Release(); }
  for (auto* wb : browsers_) { if (wb) wb->Release(); }
  sinks_.clear();
  cps_.clear();
  cookies_.clear();
  browsers_.clear();
  last_seen_url_.clear();
  browser_ = nullptr;
  ie_frame_ = nullptr;
}

void IEComController::HandleBeforeNavigate2(const std::wstring& url, bool* cancel) {
  if (!cancel) return;
  *cancel = false;
  if (!IsNavigableUrl(url)) return;
  LogLineW(L"COM BeforeNavigate2 url=" + url);
  if (on_navigate_) {
    last_routed_url_ = url;
    *cancel = true;
    on_navigate_(url);
    LogLine("COM canceled Trident navigation and routed to Chromium");
  }
}

void IEComController::HandleCommand(Command cmd) {
  if (!on_command_) return;
  const char* name = "unknown";
  switch (cmd) { case Command::Back: name="Back"; break; case Command::Forward: name="Forward"; break; case Command::Refresh: name="Refresh"; break; case Command::Stop: name="Stop"; break; }
  LogLine(std::string("COM command ") + name);
  on_command_(cmd);
}

bool IEComController::SetAddressBarText(const std::wstring& url) {
  // Best-effort: find Address Band Root/Edit and set text. Does not press Enter.
  struct Ctx { HWND edit = nullptr; } ctx;
  EnumChildWindows(ie_frame_, [](HWND hwnd, LPARAM lp) -> BOOL {
    auto* c = reinterpret_cast<Ctx*>(lp);
    wchar_t cls[128] = {}; GetClassNameW(hwnd, cls, 128);
    if (wcscmp(cls, L"Edit") != 0) return TRUE;
    HWND parent = GetParent(hwnd);
    wchar_t pcls[128] = {}; wchar_t ptitle[256] = {};
    if (parent) { GetClassNameW(parent, pcls, 128); GetWindowTextW(parent, ptitle, 256); }
    HWND gp = parent ? GetParent(parent) : nullptr;
    wchar_t gpcls[128] = {}; wchar_t gptitle[256] = {};
    if (gp) { GetClassNameW(gp, gpcls, 128); GetWindowTextW(gp, gptitle, 256); }
    std::wstring pt(ptitle), gpt(gptitle);
    bool isSearch = (pt.find(L"Search") != std::wstring::npos) || (gpt.find(L"Search") != std::wstring::npos);
    if (isSearch) return TRUE;
    c->edit = hwnd;
    return FALSE;
  }, reinterpret_cast<LPARAM>(&ctx));
  if (!ctx.edit) return false;
  // Do not overwrite while the user is typing.
  HWND focus = GetFocus();
  if (focus == ctx.edit || IsChild(ctx.edit, focus)) return false;
  // Avoid unnecessary updates.
  int len = GetWindowTextLengthW(ctx.edit);
  std::wstring current(static_cast<size_t>(len), L'\0');
  if (len > 0) GetWindowTextW(ctx.edit, &current[0], len + 1);
  // GetWindowTextW writes null terminator; trim it.
  if (!current.empty() && current.back() == L'\0') current.pop_back();
  if (current == url) return true;
  SendMessageW(ctx.edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(url.c_str()));
  return true;
}

bool IEComController::SetFrameTitle(const std::wstring& title) {
  if (!ie_frame_ || !IsWindow(ie_frame_)) return false;
  std::wstring caption = title.empty() ? L"Internet Explorer" : (title + L" - Internet Explorer");
  SetWindowTextW(ie_frame_, caption.c_str());
  return true;
}

}  // namespace companion
