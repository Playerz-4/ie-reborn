#include "atl/AtlBho.h"
#include "ipc/BhoIpcBridge.h"
#include <shlwapi.h>
#include <oleauto.h>
#include <fstream>

namespace phase75::atl {

namespace {
void AppendLog(const char* event, const char* detail) {
  try {
    char tmp[MAX_PATH] = {};
    DWORD n = GetTempPathA(MAX_PATH, tmp);
    std::string path = (n > 0 && n < MAX_PATH) ? (std::string(tmp) + "ie_reborn_bho_atl.log") : std::string("ie_reborn_bho_atl.log");
    std::ofstream f(path, std::ios::app);
    if (!f) return;
    f << "event=" << (event ? event : "") << " detail=" << (detail ? detail : "")
      << " pid=" << GetCurrentProcessId() << " tid=" << GetCurrentThreadId() << "\r\n";
  } catch (...) {}
}
} // namespace

RebornAtlBho::RebornAtlBho() = default;
RebornAtlBho::~RebornAtlBho() { Detach(); }

void RebornAtlBho::LogEvent(const char* event, const char* detail) const { AppendLog(event, detail); }

STDMETHODIMP RebornAtlBho::SetSite(IUnknown* pUnkSite) {
  LogEvent("SetSite", pUnkSite ? "non-null" : "null");
  std::lock_guard<std::mutex> lock(mu_);
  Detach();
  if (!pUnkSite) {
    site_.Release();
    return IObjectWithSiteImpl<RebornAtlBho>::SetSite(nullptr);
  }
  site_ = pUnkSite;
  CComQIPtr<IWebBrowser2> wb(pUnkSite);
  if (wb) {
    browser_ = wb;
    SHANDLE_PTR hwnd = 0;
    if (SUCCEEDED(browser_->get_HWND(&hwnd))) {
      browser_instance_id_ = static_cast<uint32_t>(static_cast<uintptr_t>(hwnd));
    }
  }
  const HRESULT baseHr = IObjectWithSiteImpl<RebornAtlBho>::SetSite(pUnkSite);
  if (FAILED(baseHr)) {
    LogEvent("SetSite.BaseFailed", "IObjectWithSiteImpl");
    Detach();
    return baseHr;
  }
  const HRESULT sinkHr = ConnectSink();
  if (FAILED(sinkHr)) {
    LogEvent("ConnectSinkFailed", "hr!=S_OK");
    // Do not fail SetSite; BHO remains attached but cannot receive events.
  } else {
    LogEvent("ConnectSinkOk", "advised");
  }
  return S_OK;
}

HRESULT RebornAtlBho::ConnectSink() {
  if (advised_ || !browser_) return S_OK;
  CComPtr<IConnectionPointContainer> cpc;
  HRESULT hr = browser_->QueryInterface(IID_IConnectionPointContainer, reinterpret_cast<void**>(&cpc));
  if (FAILED(hr) || !cpc) return FAILED(hr) ? hr : E_NOINTERFACE;
  CComPtr<IConnectionPoint> cp;
  hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
  if (FAILED(hr) || !cp) return FAILED(hr) ? hr : E_NOINTERFACE;
  DWORD cookie = 0;
  hr = cp->Advise(static_cast<IDispatch*>(this), &cookie);
  if (FAILED(hr)) return hr;
  connection_point_ = cp;
  cookie_ = cookie;
  advised_ = true;
  return S_OK;
}

HRESULT RebornAtlBho::DisconnectSink() {
  if (!advised_) return S_OK;
  const DWORD cookie = cookie_;
  CComPtr<IConnectionPoint> cp = connection_point_;
  advised_ = false;
  cookie_ = 0;
  connection_point_.Release();
  if (cp) {
    const HRESULT hr = cp->Unadvise(cookie);
    if (FAILED(hr)) return hr;
  }
  return S_OK;
}

void RebornAtlBho::Detach() {
  DisconnectSink();
  browser_.Release();
  // site_ released by caller path / destructor; keep safe.
}

STDMETHODIMP RebornAtlBho::GetTypeInfoCount(UINT* pctinfo) {
  if (!pctinfo) return E_POINTER;
  *pctinfo = 0;
  return S_OK;
}
STDMETHODIMP RebornAtlBho::GetTypeInfo(UINT, LCID, ITypeInfo** ppTInfo) {
  if (ppTInfo) *ppTInfo = nullptr;
  return E_NOTIMPL;
}
STDMETHODIMP RebornAtlBho::GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) { return E_NOTIMPL; }

bool RebornAtlBho::VariantToUrlString(const VARIANT& v, std::string* out) {
  if (!out) return false;
  out->clear();
  const VARIANT* src = &v;
  if (v.vt == (VT_BYREF | VT_VARIANT) && v.pvarVal) src = v.pvarVal;
  if (src->vt == VT_BSTR && src->bstrVal) {
    const int len = SysStringLen(src->bstrVal);
    int bytes = WideCharToMultiByte(CP_UTF8, 0, src->bstrVal, len, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return false;
    std::string s(static_cast<size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, src->bstrVal, len, s.data(), bytes, nullptr, nullptr);
    *out = std::move(s);
    return true;
  }
  return false;
}

bool RebornAtlBho::IsTopLevelFrame(IUnknown* browser, IDispatch* frame_disp) {
  if (!browser) return false;
  if (!frame_disp) return true; // defensive: treat unknown frame as top-level only when absent
  CComQIPtr<IUnknown> frame_unk(frame_disp);
  CComQIPtr<IUnknown> browser_unk(browser);
  return frame_unk && browser_unk && frame_unk.p == browser_unk.p;
}

void RebornAtlBho::HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* target_frame, VARIANT_BOOL* cancel) {
  LogEvent("BeforeNavigate2", "received");
  if (!cancel) return;
  std::string url_utf8;
  if (!url || !VariantToUrlString(*url, &url_utf8)) return;

  std::lock_guard<std::mutex> lock(mu_);
  if (!IsTopLevelFrame(browser_, pDisp)) {
    LogEvent("BeforeNavigate2.Ignored", "not-top-level");
    return;
  }
  (void)target_frame; // top-level check above is authoritative for this phase.

  if (!router_) {
    router_ = std::make_shared<NavigationRouter>([](uint32_t, const std::string&, std::string*) { return false; });
  }
  NavigationEvent ev;
  ev.browser_instance = browser_instance_id_;
  ev.url = url_utf8;
  ev.is_top_level = true;
  const RouterDecision d = router_->HandleBeforeNavigate2(ev);
  if (d.decision != RouteDecision::kCancelAndRouteToCef) {
    LogEvent("BeforeNavigate2.Allowed", "browser");
    return;
  }

  if (ipc_bridge_) {
    const auto send = ipc_bridge_->SendNavigationRequest(d.ticket_id, browser_instance_id_, url_utf8);
    if (!send.ok) {
      LogEvent("BeforeNavigate2.IpcSendFailed", send.message.c_str());
      // Safety: do not cancel IE navigation unless replacement handoff accepted.
      return;
    }
  } else {
    LogEvent("BeforeNavigate2.NoIpcBridge", "dry-run");
    // No IPC bridge attached: do not cancel real IE navigation.
    return;
  }

  *cancel = VARIANT_TRUE;
  LogEvent("BeforeNavigate2.CancelledForCef", url_utf8.c_str());
}

void RebornAtlBho::HandleNavigateComplete2(IDispatch* pDisp, VARIANT* url) {
  std::string u; if (url) VariantToUrlString(*url, &u);
  if (IsTopLevelFrame(browser_, pDisp)) LogEvent("NavigateComplete2", u.c_str());
}
void RebornAtlBho::HandleDocumentComplete(IDispatch* pDisp, VARIANT* url) {
  std::string u; if (url) VariantToUrlString(*url, &u);
  if (IsTopLevelFrame(browser_, pDisp)) LogEvent("DocumentComplete", u.c_str());
}
void RebornAtlBho::HandleNavigateError(IDispatch* pDisp, VARIANT* url, VARIANT*) {
  std::string u; if (url) VariantToUrlString(*url, &u);
  if (IsTopLevelFrame(browser_, pDisp)) LogEvent("NavigateError", u.c_str());
}
void RebornAtlBho::HandleOnQuit() { LogEvent("OnQuit", ""); Detach(); }

STDMETHODIMP RebornAtlBho::Invoke(DISPID dispIdMember, REFIID, LCID, WORD, DISPPARAMS* pDispParams,
                                  VARIANT*, EXCEPINFO*, UINT*) {
  if (!pDispParams) return E_POINTER;
  switch (dispIdMember) {
    case DISPID_BEFORENAVIGATE2:
      if (pDispParams->cArgs >= 7) {
        // [cancel, headers, postData, targetFrameName, flags, url, pDisp] (reverse order)
        HandleBeforeNavigate2(pDispParams->rgvarg[6].pdispVal,
                              &pDispParams->rgvarg[5],
                              &pDispParams->rgvarg[3],
                              pDispParams->rgvarg[0].pboolVal);
      }
      return S_OK;
    case DISPID_NAVIGATECOMPLETE2:
      if (pDispParams->cArgs >= 2) HandleNavigateComplete2(pDispParams->rgvarg[1].pdispVal, &pDispParams->rgvarg[0]);
      return S_OK;
    case DISPID_DOCUMENTCOMPLETE:
      if (pDispParams->cArgs >= 2) HandleDocumentComplete(pDispParams->rgvarg[1].pdispVal, &pDispParams->rgvarg[0]);
      return S_OK;
    case DISPID_NAVIGATEERROR:
      if (pDispParams->cArgs >= 5) HandleNavigateError(pDispParams->rgvarg[4].pdispVal, &pDispParams->rgvarg[3], &pDispParams->rgvarg[1]);
      return S_OK;
    case DISPID_ONQUIT:
      HandleOnQuit();
      return S_OK;
    default:
      return S_OK;
  }
}

} // namespace phase75::atl
