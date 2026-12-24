#include "bho/RebornBHO.h"
#include "bho/BhoCom.h"
#include "bho/RebornEventSink.h"
#include "ipc/BhoIpcBridge.h"
#include "ipc/IpcBootstrap.h"
#include <shlwapi.h>
#include <oleauto.h>
#include <new>

namespace phase75 {

RebornBHO::RebornBHO()
    : ref_count_(1), site_(nullptr), browser_(nullptr), connection_point_(nullptr), sink_(nullptr),
      advise_cookie_(0), advised_(false), browser_instance_id_(0) {
  InterlockedIncrement(&g_server_objects);
}

RebornBHO::RebornBHO(std::shared_ptr<NavigationRouter> router)
    : ref_count_(1), site_(nullptr), browser_(nullptr), connection_point_(nullptr), sink_(nullptr),
      advise_cookie_(0), advised_(false), browser_instance_id_(0), router_(std::move(router)) {
  InterlockedIncrement(&g_server_objects);
}

RebornBHO::~RebornBHO() {
  Detach();
  if (ipc_bridge_) { ipc_bridge_->Stop(); ipc_bridge_.reset(); }
  InterlockedDecrement(&g_server_objects);
}

STDMETHODIMP RebornBHO::QueryInterface(REFIID riid, void** ppv) {
  if (!ppv) return E_POINTER;
  *ppv = nullptr;
  if (riid == IID_IUnknown || riid == IID_IObjectWithSite) {
    *ppv = static_cast<IObjectWithSite*>(this);
  } else if (riid == IID_IOleCommandTarget) {
    *ppv = static_cast<IOleCommandTarget*>(this);
  } else if (riid == IID_IDispatch || riid == DIID_DWebBrowserEvents2) {
    *ppv = static_cast<IDispatch*>(this);
  } else {
    return E_NOINTERFACE;
  }
  AddRef();
  return S_OK;
}

STDMETHODIMP_(ULONG) RebornBHO::AddRef() {
  return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
}

STDMETHODIMP_(ULONG) RebornBHO::Release() {
  ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
  if (c == 0) delete this;
  return c;
}

STDMETHODIMP RebornBHO::SetSite(IUnknown* pUnkSite) {
  std::lock_guard<std::mutex> lock(state_mu_);
  Detach();
  if (!pUnkSite) {
    if (ipc_bridge_) { ipc_bridge_->Stop(); ipc_bridge_.reset(); }
    return S_OK;
  }
  site_ = pUnkSite;
  site_->AddRef();
  // Prefer IWebBrowser2, but accept any site that exposes IConnectionPointContainer for connection-point tests.
  IWebBrowser2* wb = nullptr;
  HRESULT hr = site_->QueryInterface(IID_IWebBrowser2, reinterpret_cast<void**>(&wb));
  if (SUCCEEDED(hr) && wb) {
    browser_ = wb; // QI AddRef'd (IUnknown base)
  } else {
    IConnectionPointContainer* cpc = nullptr;
    hr = site_->QueryInterface(IID_IConnectionPointContainer, reinterpret_cast<void**>(&cpc));
    if (SUCCEEDED(hr) && cpc) {
      browser_ = cpc; // store as IUnknown base for sink connection
    }
  }
  if (browser_) {
    const uint64_t raw = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(browser_));
    browser_instance_id_ = static_cast<uint32_t>((raw ^ (raw >> 32)) & 0x7fffffffU);
    if (browser_instance_id_ == 0) browser_instance_id_ = 1;
    // Attempt connection-point subscription. Failure is non-fatal to SetSite (no activation claim).
    (void)ConnectSink();
    // NOTE: Auto-connect from bootstrap is available via EnsureIpcBridgeLocked() but not invoked
    // automatically here to preserve existing test lifecycle; genuine IE activation remains blocked.
  }
  return S_OK;
}

STDMETHODIMP RebornBHO::GetSite(REFIID riid, void** ppvSite) {
  if (!ppvSite) return E_POINTER;
  *ppvSite = nullptr;
  std::lock_guard<std::mutex> lock(state_mu_);
  if (!site_) return E_FAIL;
  return site_->QueryInterface(riid, ppvSite);
}

STDMETHODIMP RebornBHO::QueryStatus(const GUID* /*pguidCmdGroup*/, ULONG /*cCmds*/, OLECMD[] /*prgCmds*/, OLECMDTEXT* /*pCmdText*/) {
  return E_NOTIMPL;
}
STDMETHODIMP RebornBHO::Exec(const GUID* /*pguidCmdGroup*/, DWORD /*nCmdID*/, DWORD /*nCmdexecopt*/, VARIANT* /*pvaIn*/, VARIANT* /*pvaOut*/) {
  return E_NOTIMPL;
}

STDMETHODIMP RebornBHO::GetTypeInfoCount(UINT* pctinfo) {
  if (!pctinfo) return E_POINTER;
  *pctinfo = 0;
  return S_OK;
}
STDMETHODIMP RebornBHO::GetTypeInfo(UINT /*iTInfo*/, LCID /*lcid*/, ITypeInfo** ppTInfo) {
  if (ppTInfo) *ppTInfo = nullptr;
  return E_NOTIMPL;
}
STDMETHODIMP RebornBHO::GetIDsOfNames(REFIID /*riid*/, LPOLESTR* /*rgszNames*/, UINT /*cNames*/, LCID /*lcid*/, DISPID* rgDispId) {
  if (!rgDispId) return E_POINTER;
  // We do not expose named members; sink is invoked by known DISPIDs.
  return DISP_E_UNKNOWNNAME;
}
STDMETHODIMP RebornBHO::Invoke(DISPID dispIdMember, REFIID /*riid*/, LCID /*lcid*/, WORD /*wFlags*/,
                                DISPPARAMS* pDispParams, VARIANT* /*pVarResult*/,
                                EXCEPINFO* /*pExcepInfo*/, UINT* puArgErr) {
  if (puArgErr) *puArgErr = 0;
  if (dispIdMember != kDispIdBeforeNavigate2) {
    return S_OK; // Ignore unrelated events.
  }
  if (!pDispParams || !pDispParams->rgvarg) {
    return S_OK; // malformed; do not break caller
  }
  // BeforeNavigate2(pDisp, URL, Flags, TargetFrameName, PostData, Headers, Cancel)
  // DISPPARAMS are passed in reverse order.
  if (pDispParams->cArgs < 7) return S_OK;
  VARIANT* cancel = &pDispParams->rgvarg[0];
  VARIANT* headers = &pDispParams->rgvarg[1];
  VARIANT* post_data = &pDispParams->rgvarg[2];
  VARIANT* target_frame = &pDispParams->rgvarg[3];
  VARIANT* flags = &pDispParams->rgvarg[4];
  VARIANT* url = &pDispParams->rgvarg[5];
  VARIANT* pdisp = &pDispParams->rgvarg[6];
  (void)headers; (void)post_data; (void)flags;

  IDispatch* frame_disp = nullptr;
  if (pdisp->vt == VT_DISPATCH) {
    frame_disp = pdisp->pdispVal;
  } else if (pdisp->vt == (VT_DISPATCH | VT_BYREF) && pdisp->ppdispVal) {
    frame_disp = *pdisp->ppdispVal;
  } else {
    // unsupported; ignore safely
    return S_OK;
  }

  HandleBeforeNavigate2(frame_disp, url, flags, target_frame, post_data, headers,
                        (cancel->vt == (VT_BOOL | VT_BYREF)) ? cancel->pboolVal : nullptr);
  return S_OK;
}

bool RebornBHO::VariantToString(const VARIANT& v, std::wstring* out) {
  if (!out) return false;
  out->clear();
  if (v.vt == VT_BSTR) {
    if (!v.bstrVal) return false;
    out->assign(v.bstrVal, SysStringLen(v.bstrVal));
    return true;
  }
  if (v.vt == (VT_BSTR | VT_BYREF)) {
    if (!v.pbstrVal || !*v.pbstrVal) return false;
    out->assign(*v.pbstrVal, SysStringLen(*v.pbstrVal));
    return true;
  }
  if (v.vt == (VT_VARIANT | VT_BYREF) && v.pvarVal) {
    return VariantToString(*v.pvarVal, out);
  }
  return false;
}

bool RebornBHO::VariantToUrlString(const VARIANT& v, std::string* out) {
  if (!out) return false;
  out->clear();
  std::wstring ws;
  if (!VariantToString(v, &ws)) return false;
  if (ws.empty()) return false;
  int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
  if (len <= 0) return false;
  std::string s(static_cast<size_t>(len), '\0');
  int written = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), s.data(), len, nullptr, nullptr);
  if (written != len) return false;
  *out = std::move(s);
  return true;
}

bool RebornBHO::IsTopLevelFrame(IUnknown* browser, IDispatch* frame_disp) {
  if (!browser || !frame_disp) return false;
  IUnknown* browser_unk = nullptr;
  HRESULT hr = browser->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&browser_unk));
  if (FAILED(hr) || !browser_unk) return false;
  IUnknown* frame_unk = nullptr;
  hr = frame_disp->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&frame_unk));
  if (FAILED(hr) || !frame_unk) { browser_unk->Release(); return false; }
  const bool same = (browser_unk == frame_unk);
  frame_unk->Release();
  browser_unk->Release();
  return same;
}

void RebornBHO::HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* /*flags*/,
                                      VARIANT* target_frame, VARIANT* /*post_data*/,
                                      VARIANT* /*headers*/, VARIANT_BOOL* cancel) {
  // Never cancel unless the router explicitly authorizes routing to CEF.
  if (!cancel) return; // cannot signal cancel safely
  std::shared_ptr<NavigationRouter> router;
  std::shared_ptr<ipc::BhoIpcBridge> bridge;
  IUnknown* browser = nullptr;
  uint32_t browser_instance = 0;
  {
    std::lock_guard<std::mutex> lock(state_mu_);
    router = router_;
    bridge = ipc_bridge_;
    browser = browser_;
    browser_instance = browser_instance_id_;
  }
  if (!router || !browser || browser_instance == 0) return;

  if (!url) return;
  std::string url_utf8;
  if (!VariantToUrlString(*url, &url_utf8)) return;

  std::wstring frame_name;
  if (target_frame) (void)VariantToString(*target_frame, &frame_name);

  const bool top_level = IsTopLevelFrame(browser, pDisp);
  // Only top-level navigations are routed for now; frame navigations are left to browser.
  if (!top_level) return;

  NavigationEvent ev;
  ev.browser_instance = browser_instance;
  ev.url = url_utf8;
  ev.is_top_level = top_level;
  ev.target_frame = frame_name;
  ev.tick_ms = GetTickCount64();

  const RouterDecision decision = router->HandleBeforeNavigate2(ev);
  if (decision.decision == RouteDecision::kCancelAndRouteToCef) {
    // Router explicitly authorized routing to CEF host: send the existing ticket
    // asynchronously through authenticated IPC (never blocks the browser UI thread).
    // When a bridge is configured, it fails the ticket if IPC is unavailable.
    // When no bridge is configured (legacy 7.5.2 mode), preserve the existing
    // behavior: cancel IE per router decision and leave ticket state to router.
    if (bridge) {
      (void)bridge->SendNavigationRequest(decision.ticket_id, browser_instance, url_utf8);
    }
    *cancel = VARIANT_TRUE;
  }
  // Otherwise leave Cancel unchanged.
}

HRESULT RebornBHO::ConnectSink() {
  if (advised_) return S_OK; // prevent duplicate subscriptions
  if (!browser_) return E_POINTER;
  IConnectionPointContainer* cpc = nullptr;
  HRESULT hr = browser_->QueryInterface(IID_IConnectionPointContainer, reinterpret_cast<void**>(&cpc));
  if (FAILED(hr) || !cpc) return FAILED(hr) ? hr : E_NOINTERFACE;
  IConnectionPoint* cp = nullptr;
  hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
  cpc->Release();
  cpc = nullptr;
  if (FAILED(hr) || !cp) return FAILED(hr) ? hr : E_NOINTERFACE;
  auto* sink = new (std::nothrow) RebornEventSink(this);
  if (!sink) {
    cp->Release();
    return E_OUTOFMEMORY;
  }
  DWORD cookie = 0;
  hr = cp->Advise(static_cast<IDispatch*>(sink), &cookie);
  if (FAILED(hr)) {
    sink->DetachOwner();
    sink->Release();
    cp->Release();
    return hr;
  }
  connection_point_ = cp; // keep ref
  sink_ = sink;           // BHO owns one ref; CP holds its own ref; sink holds raw owner
  advise_cookie_ = cookie;
  advised_ = true;
  return S_OK;
}

HRESULT RebornBHO::DisconnectSink() {
  HRESULT hr = S_OK;
  if (connection_point_) {
    if (advised_) hr = connection_point_->Unadvise(advise_cookie_);
    connection_point_->Release();
    connection_point_ = nullptr;
  }
  if (sink_) {
    sink_->DetachOwner(); // prevent late-notify callbacks into a destroyed BHO
    sink_->Release();
    sink_ = nullptr;
  }
  advise_cookie_ = 0;
  advised_ = false;
  return hr;
}

void RebornBHO::Detach() {
  // Assumes state_mu_ held by callers that need synchronization (SetSite); destructor also calls without lock.
  (void)DisconnectSink();
  if (ipc_bridge_ && browser_instance_id_ != 0) {
    ipc_bridge_->OnBrowserShutdown(browser_instance_id_);
  }
  // Do not stop/reset ipc_bridge_ here: tests set bridge then call AdviseBrowserForTest(),
  // and real BHO may reconnect on next SetSite. Bridge is stopped on explicit release paths.
  if (browser_) {
    browser_->Release();
    browser_ = nullptr;
  }
  browser_instance_id_ = 0;
  if (site_) {
    site_->Release();
    site_ = nullptr;
  }
}

void RebornBHO::EnsureIpcBridgeLocked() {
  if (ipc_bridge_ || !browser_) return;
  if (!router_) {
    router_ = std::make_shared<NavigationRouter>(
        [](uint32_t, const std::string&, std::string*) { return true; },
        [] { return static_cast<uint64_t>(GetTickCount64()); });
  }
  phase75::ipc::IpcBootstrapData bd;
  std::string err;
  const std::wstring path = phase75::ipc::DefaultBootstrapPath();
  if (path.empty() || !phase75::ipc::ReadBootstrapFile(path, &bd, &err)) return;
  phase75::ipc::BhoIpcConfig cfg;
  cfg.pipe_name = bd.pipe_name;
  cfg.protected_key = bd.protected_key;
  cfg.connect_timeout_ms = 3000;
  cfg.io_timeout_ms = 5000;
  cfg.request_timeout_ms = 5000;
  auto bridge = std::make_shared<phase75::ipc::BhoIpcBridge>(router_, cfg);
  bridge->Start();
  ipc_bridge_ = bridge;
}

void RebornBHO::SetNavigationRouterForTest(std::shared_ptr<NavigationRouter> router) {
  std::lock_guard<std::mutex> lock(state_mu_);
  router_ = std::move(router);
}

void RebornBHO::SetIpcBridgeForTest(std::shared_ptr<ipc::BhoIpcBridge> bridge) {
  std::lock_guard<std::mutex> lock(state_mu_);
  ipc_bridge_ = std::move(bridge);
}

std::shared_ptr<ipc::BhoIpcBridge> RebornBHO::IpcBridgeForTest() const {
  std::lock_guard<std::mutex> lock(state_mu_);
  return ipc_bridge_;
}

HRESULT RebornBHO::AdviseBrowserForTest(IUnknown* browser) {
  std::lock_guard<std::mutex> lock(state_mu_);
  if (!browser) return E_POINTER;
  if (advised_) return S_OK; // prevent duplicate subscription
  // Detach any existing state first.
  Detach();
  // Keep browser as IUnknown; must support IConnectionPointContainer for this test helper.
  browser_ = browser;
  browser_->AddRef();
  const uint64_t raw = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(browser_));
  browser_instance_id_ = static_cast<uint32_t>((raw ^ (raw >> 32)) & 0x7fffffffU);
  if (browser_instance_id_ == 0) browser_instance_id_ = 1;
  return ConnectSink();
}

HRESULT RebornBHO::UnadviseBrowserForTest() {
  std::lock_guard<std::mutex> lock(state_mu_);
  return DisconnectSink();
}

} // namespace phase75






