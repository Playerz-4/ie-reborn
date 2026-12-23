#include "bho/RebornBHO.h"
#include "bho/BhoCom.h"
#include <shlwapi.h>

namespace phase75 {

RebornBHO::RebornBHO() : ref_count_(1), site_(nullptr), web_browser_(nullptr), advise_cookie_(0), advised_(false) { InterlockedIncrement(&g_server_objects); }

RebornBHO::~RebornBHO() { Detach(); InterlockedDecrement(&g_server_objects); }

STDMETHODIMP RebornBHO::QueryInterface(REFIID riid, void** ppv) {
  if (!ppv) return E_POINTER;
  *ppv = nullptr;
  if (riid == IID_IUnknown || riid == IID_IObjectWithSite) {
    *ppv = static_cast<IObjectWithSite*>(this);
  } else if (riid == IID_IOleCommandTarget) {
    *ppv = static_cast<IOleCommandTarget*>(this);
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
  Detach();
  if (!pUnkSite) return S_OK;
  site_ = pUnkSite;
  site_->AddRef();
  // Query IWebBrowser2 for lifecycle/navigation hooks (actual wiring deferred/not activated).
  site_->QueryInterface(IID_IWebBrowser2, reinterpret_cast<void**>(&web_browser_));
  return S_OK;
}

STDMETHODIMP RebornBHO::GetSite(REFIID riid, void** ppvSite) {
  if (!ppvSite) return E_POINTER;
  *ppvSite = nullptr;
  if (!site_) return E_FAIL;
  return site_->QueryInterface(riid, ppvSite);
}

STDMETHODIMP RebornBHO::QueryStatus(const GUID* /*pguidCmdGroup*/, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT* /*pCmdText*/) {
  if (!prgCmds) return E_POINTER;
  for (ULONG i = 0; i < cCmds; ++i) prgCmds[i].cmdf = OLECMDF_ENABLED;
  return S_OK;
}

STDMETHODIMP RebornBHO::Exec(const GUID* /*pguidCmdGroup*/, DWORD /*nCmdID*/, DWORD /*nCmdexecopt*/, VARIANT* /*pvaIn*/, VARIANT* /*pvaOut*/) {
  return E_NOTIMPL;
}

void RebornBHO::Detach() {
  if (web_browser_) { web_browser_->Release(); web_browser_ = nullptr; }
  if (site_) { site_->Release(); site_ = nullptr; }
  advised_ = false;
  advise_cookie_ = 0;
}

} // namespace phase75
