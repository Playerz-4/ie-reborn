#include "atl/AtlDocObject.h"
#include <fstream>

namespace phase75::atl {

namespace {
const wchar_t kWndClass[] = L"IEReborn.Phase75.DocObject";
void AppendLog(const char* event, const char* detail) {
  try {
    char tmp[MAX_PATH] = {};
    DWORD n = GetTempPathA(MAX_PATH, tmp);
    std::string path = (n > 0 && n < MAX_PATH) ? (std::string(tmp) + "ie_reborn_docobject.log") : std::string("ie_reborn_docobject.log");
    std::ofstream f(path, std::ios::app);
    if (!f) return;
    f << "event=" << (event ? event : "") << " detail=" << (detail ? detail : "")
      << " pid=" << GetCurrentProcessId() << " tid=" << GetCurrentThreadId() << "\r\n";
  } catch (...) {}
}
} // namespace

RebornDocObject::RebornDocObject() = default;
RebornDocObject::~RebornDocObject() { DestroyHostedWindow(); }

void RebornDocObject::LogEvent(const char* event, const char* detail) const { AppendLog(event, detail); }

LRESULT CALLBACK RebornDocObject::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    if (dc) {
      RECT rc{}; GetClientRect(hwnd, &rc);
      FillRect(dc, &rc, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
      const wchar_t* text = L"IE Reborn DocObject (Phase 7.5.3I) - host window active";
      DrawTextW(dc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      EndPaint(hwnd, &ps);
    }
    return 0;
  }
  if (msg == WM_ERASEBKGND) return 1;
  return DefWindowProcW(hwnd, msg, wp, lp);
}

HRESULT RebornDocObject::EnsureWindow(HWND hwndParent, LPCRECT pos) {
  if (hwnd_) {
    if (pos) { SetWindowPos(hwnd_, nullptr, pos->left, pos->top, pos->right - pos->left, pos->bottom - pos->top, SWP_NOZORDER | SWP_NOACTIVATE); }
    return S_OK;
  }
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = RebornDocObject::WndProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kWndClass;
  RegisterClassExW(&wc); // ignore already-registered
  RECT r = pos ? *pos : RECT{0,0,300,200};
  hwnd_ = CreateWindowExW(0, kWndClass, L"IE Reborn DocObject", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                          r.left, r.top, r.right - r.left, r.bottom - r.top, hwndParent, nullptr, wc.hInstance, nullptr);
  if (!hwnd_) return HRESULT_FROM_WIN32(GetLastError());
  LogEvent("DocObject.WindowCreated", "ok");
  return S_OK;
}

void RebornDocObject::DestroyHostedWindow() {
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    LogEvent("DocObject.WindowDestroyed", "ok");
  }
}

STDMETHODIMP RebornDocObject::SetClientSite(IOleClientSite* pClientSite) {
  std::lock_guard<std::mutex> lock(mu_);
  client_site_ = pClientSite;
  in_place_site_.Release();
  if (client_site_) {
    client_site_->QueryInterface(IID_IOleInPlaceSite, reinterpret_cast<void**>(&in_place_site_));
  }
  LogEvent("SetClientSite", pClientSite ? "non-null" : "null");
  return S_OK;
}

STDMETHODIMP RebornDocObject::GetClientSite(IOleClientSite** ppClientSite) {
  if (!ppClientSite) return E_POINTER;
  *ppClientSite = client_site_;
  if (*ppClientSite) (*ppClientSite)->AddRef();
  return *ppClientSite ? S_OK : E_FAIL;
}

STDMETHODIMP RebornDocObject::SetHostNames(LPCOLESTR, LPCOLESTR) { return S_OK; }
STDMETHODIMP RebornDocObject::Close(DWORD) {
  std::lock_guard<std::mutex> lock(mu_);
  LogEvent("Close", "requested");
  if (in_place_active_) {
    in_place_active_ = false;
    ui_active_ = false;
  }
  DestroyHostedWindow();
  in_place_site_.Release();
  client_site_.Release();
  return S_OK;
}
STDMETHODIMP RebornDocObject::SetMoniker(DWORD, IMoniker*) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::GetMoniker(DWORD, DWORD, IMoniker**) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::InitFromData(IDataObject*, BOOL, DWORD) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::GetClipboardData(DWORD, IDataObject**) { return E_NOTIMPL; }

HRESULT RebornDocObject::ActivateInPlace(HWND hwndParent, LPCRECT pos) {
  if (!in_place_site_) return E_FAIL;
  RECT rc = pos ? *pos : RECT{0,0,300,200};
  RECT clip = rc;
  HRESULT hr = in_place_site_->CanInPlaceActivate();
  if (hr != S_OK) return hr;
  hr = in_place_site_->OnInPlaceActivate();
  if (FAILED(hr)) return hr;
  in_place_active_ = true;
  ATL::CComPtr<IOleInPlaceFrame> frame;
  ATL::CComPtr<IOleInPlaceUIWindow> docWin;
  OLEINPLACEFRAMEINFO frameInfo{};
  frameInfo.cb = sizeof(frameInfo);
  RECT posRect = rc, clipRect = clip;
  hr = in_place_site_->GetWindowContext(&frame, &docWin, &posRect, &clipRect, &frameInfo);
  if (SUCCEEDED(hr)) {
    HWND parent = hwndParent;
    if (!parent && in_place_site_) in_place_site_->GetWindow(&parent);
    if (parent) {
      hr = EnsureWindow(parent, &posRect);
      if (SUCCEEDED(hr)) {
        in_place_site_->OnUIActivate();
        ui_active_ = true;
        ShowWindow(hwnd_, SW_SHOW);
        SetFocus(hwnd_);
      }
    }
  }
  LogEvent("ActivateInPlace", SUCCEEDED(hr) ? "ok" : "failed");
  return hr;
}

STDMETHODIMP RebornDocObject::DoVerb(LONG iVerb, LPMSG, IOleClientSite* pActiveSite, LONG, HWND hwndParent, LPCRECT lprcPosRect) {
  LogEvent("DoVerb", "called");
  if (iVerb != OLEIVERB_SHOW && iVerb != OLEIVERB_UIACTIVATE && iVerb != OLEIVERB_INPLACEACTIVATE &&
      iVerb != OLEIVERB_PRIMARY && iVerb != OLEIVERB_OPEN) {
    return E_NOTIMPL;
  }
  if (pActiveSite) SetClientSite(pActiveSite);
  if (lprcPosRect) pos_ = *lprcPosRect;
  if (!hwndParent && in_place_site_) in_place_site_->GetWindow(&hwndParent);
  HRESULT hr = ActivateInPlace(hwndParent, lprcPosRect ? lprcPosRect : &pos_);
  if (FAILED(hr)) {
    // fallback: create window if we at least have a parent
    if (hwndParent) hr = EnsureWindow(hwndParent, lprcPosRect ? lprcPosRect : &pos_);
  }
  return hr;
}

STDMETHODIMP RebornDocObject::EnumVerbs(IEnumOLEVERB**) { return OLE_S_USEREG; }
STDMETHODIMP RebornDocObject::Update() { if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE); return S_OK; }
STDMETHODIMP RebornDocObject::IsUpToDate() { return S_OK; }
STDMETHODIMP RebornDocObject::GetUserClassID(CLSID* pClsid) { if (!pClsid) return E_POINTER; *pClsid = CLSID_RebornDocObject; return S_OK; }
STDMETHODIMP RebornDocObject::GetUserType(DWORD, LPOLESTR* pszUserType) {
  if (!pszUserType) return E_POINTER;
  const wchar_t* name = L"IE Reborn Document";
  size_t bytes = (wcslen(name) + 1) * sizeof(wchar_t);
  *pszUserType = static_cast<LPOLESTR>(CoTaskMemAlloc(bytes));
  if (!*pszUserType) return E_OUTOFMEMORY;
  memcpy(*pszUserType, name, bytes);
  return S_OK;
}
STDMETHODIMP RebornDocObject::SetExtent(DWORD, SIZEL*) { return S_OK; }
STDMETHODIMP RebornDocObject::GetExtent(DWORD, SIZEL* psizel) {
  if (!psizel) return E_POINTER;
  RECT r = pos_;
  if (hwnd_) GetClientRect(hwnd_, &r);
  psizel->cx = (r.right - r.left);
  psizel->cy = (r.bottom - r.top);
  return S_OK;
}
STDMETHODIMP RebornDocObject::Advise(IAdviseSink*, DWORD*) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::Unadvise(DWORD) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::EnumAdvise(IEnumSTATDATA**) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::GetMiscStatus(DWORD, DWORD* pdwStatus) {
  if (!pdwStatus) return E_POINTER;
  *pdwStatus = OLEMISC_RECOMPOSEONRESIZE | OLEMISC_CANTLINKINSIDE | OLEMISC_INSIDEOUT | OLEMISC_ACTIVATEWHENVISIBLE | OLEMISC_SETCLIENTSITEFIRST;
  return S_OK;
}
STDMETHODIMP RebornDocObject::SetColorScheme(LOGPALETTE*) { return E_NOTIMPL; }

STDMETHODIMP RebornDocObject::GetWindow(HWND* phwnd) { if (!phwnd) return E_POINTER; *phwnd = hwnd_; return hwnd_ ? S_OK : E_FAIL; }
STDMETHODIMP RebornDocObject::ContextSensitiveHelp(BOOL) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::InPlaceDeactivate() {
  LogEvent("InPlaceDeactivate", "called");
  std::lock_guard<std::mutex> lock(mu_);
  if (ui_active_ && in_place_site_) in_place_site_->OnUIDeactivate(FALSE);
  ui_active_ = false;
  in_place_active_ = false;
  DestroyHostedWindow();
  if (in_place_site_) in_place_site_->OnInPlaceDeactivate();
  return S_OK;
}
STDMETHODIMP RebornDocObject::UIDeactivate() {
  if (ui_active_ && in_place_site_) in_place_site_->OnUIDeactivate(FALSE);
  ui_active_ = false;
  return S_OK;
}
STDMETHODIMP RebornDocObject::SetObjectRects(LPCRECT lprcPosRect, LPCRECT) {
  if (!lprcPosRect) return E_POINTER;
  pos_ = *lprcPosRect;
  if (hwnd_) {
    SetWindowPos(hwnd_, nullptr, pos_.left, pos_.top, pos_.right - pos_.left, pos_.bottom - pos_.top, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  return S_OK;
}
STDMETHODIMP RebornDocObject::ReactivateAndUndo() { return E_NOTIMPL; }

STDMETHODIMP RebornDocObject::OnWindowMessage(UINT, WPARAM, LPARAM, LRESULT*) { return S_FALSE; }
STDMETHODIMP RebornDocObject::GetDropTarget(IDropTarget**) { return E_NOTIMPL; }

STDMETHODIMP RebornDocObject::TranslateAccelerator(LPMSG) { return S_FALSE; }
STDMETHODIMP RebornDocObject::OnFrameWindowActivate(BOOL) { return S_OK; }
STDMETHODIMP RebornDocObject::OnDocWindowActivate(BOOL fActivate) {
  if (fActivate && hwnd_) SetFocus(hwnd_);
  return S_OK;
}
STDMETHODIMP RebornDocObject::ResizeBorder(LPCRECT, IOleInPlaceUIWindow*, BOOL) { return S_OK; }
STDMETHODIMP RebornDocObject::EnableModeless(BOOL) { return S_OK; }

STDMETHODIMP RebornDocObject::QueryStatus(const GUID*, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT*) {
  if (!prgCmds) return E_POINTER;
  for (ULONG i = 0; i < cCmds; ++i) prgCmds[i].cmdf = OLECMDF_SUPPORTED | OLECMDF_ENABLED;
  return S_OK;
}
STDMETHODIMP RebornDocObject::Exec(const GUID*, DWORD, DWORD, VARIANT*, VARIANT*) { return S_OK; }

STDMETHODIMP RebornDocObject::GetInterfaceSafetyOptions(REFIID, DWORD* pdwSupportedOptions, DWORD* pdwEnabledOptions) {
  if (!pdwSupportedOptions || !pdwEnabledOptions) return E_POINTER;
  *pdwSupportedOptions = INTERFACESAFE_FOR_UNTRUSTED_CALLER | INTERFACESAFE_FOR_UNTRUSTED_DATA;
  *pdwEnabledOptions = safety_ & *pdwSupportedOptions;
  return S_OK;
}
STDMETHODIMP RebornDocObject::SetInterfaceSafetyOptions(REFIID, DWORD dwOptionSetMask, DWORD dwEnabledOptions) {
  const DWORD supported = INTERFACESAFE_FOR_UNTRUSTED_CALLER | INTERFACESAFE_FOR_UNTRUSTED_DATA;
  if (dwOptionSetMask & ~supported) return E_FAIL;
  safety_ = (safety_ & ~dwOptionSetMask) | (dwEnabledOptions & dwOptionSetMask);
  return S_OK;
}

STDMETHODIMP RebornDocObject::GetClassID(CLSID* pClassID) { if (!pClassID) return E_POINTER; *pClassID = CLSID_RebornDocObject; return S_OK; }
STDMETHODIMP RebornDocObject::IsDirty() { return S_FALSE; }
STDMETHODIMP RebornDocObject::Load(IStream*) { return S_OK; }
STDMETHODIMP RebornDocObject::Save(IStream*, BOOL) { return S_OK; }
STDMETHODIMP RebornDocObject::GetSizeMax(ULARGE_INTEGER* p) { if (!p) return E_POINTER; p->QuadPart = 0; return S_OK; }
STDMETHODIMP RebornDocObject::InitNew() { return S_OK; }

} // namespace phase75::atl

