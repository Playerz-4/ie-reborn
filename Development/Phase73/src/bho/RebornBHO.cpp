#include "RebornBHO.h"

#include <OleAuto.h>
#include <shlwapi.h>

namespace reborn::bho {

RebornBHO::RebornBHO() = default;
RebornBHO::~RebornBHO() { Disconnect(); if (site_) { site_->Release(); site_ = nullptr; } }

STDMETHODIMP RebornBHO::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IObjectWithSite) {
        *ppv = static_cast<IObjectWithSite*>(this);
    } else if (riid == IID_IDispatch) {
        *ppv = static_cast<IDispatch*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) RebornBHO::AddRef() { return static_cast<ULONG>(InterlockedIncrement(&ref_)); }
STDMETHODIMP_(ULONG) RebornBHO::Release() {
    ULONG r = static_cast<ULONG>(InterlockedDecrement(&ref_));
    if (r == 0) delete this;
    return r;
}

STDMETHODIMP RebornBHO::SetSite(IUnknown* pUnkSite) {
    Disconnect();
    if (site_) { site_->Release(); site_ = nullptr; }
    browser_ = nullptr;
    site_ = pUnkSite;
    if (site_) {
        site_->AddRef();
        return Connect();
    }
    return S_OK;
}
STDMETHODIMP RebornBHO::GetSite(REFIID riid, void** ppvSite) {
    if (!ppvSite) return E_POINTER;
    *ppvSite = nullptr;
    if (!site_) return E_FAIL;
    return site_->QueryInterface(riid, ppvSite);
}

HRESULT RebornBHO::Connect() {
    if (!site_) return E_FAIL;
    HRESULT hr = site_->QueryInterface(IID_IWebBrowser2, reinterpret_cast<void**>(&browser_));
    if (FAILED(hr) || !browser_) return hr;
    // TODO: identify tab (HWND/frame name). Per-tab routing uses tab_id_.
    IConnectionPointContainer* cpc = nullptr;
    hr = browser_->QueryInterface(IID_IConnectionPointContainer, reinterpret_cast<void**>(&cpc));
    if (SUCCEEDED(hr) && cpc) {
        hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp_);
        if (SUCCEEDED(hr) && cp_) {
            hr = cp_->Advise(static_cast<IDispatch*>(this), &cookie_);
        }
        cpc->Release();
    }
    return hr;
}

HRESULT RebornBHO::Disconnect() {
    if (cp_ && cookie_) {
        cp_->Unadvise(cookie_);
        cookie_ = 0;
    }
    if (cp_) { cp_->Release(); cp_ = nullptr; }
    if (browser_) { browser_->Release(); browser_ = nullptr; }
    return S_OK;
}

static std::wstring VariantToString(const VARIANT* v) {
    if (!v) return L"";
    if (v->vt == VT_BSTR && v->bstrVal) return std::wstring(v->bstrVal, SysStringLen(v->bstrVal));
    if (v->vt == (VT_BYREF | VT_VARIANT) && v->pvarVal) return VariantToString(v->pvarVal);
    return L"";
}

HRESULT RebornBHO::HandleBeforeNavigate2(IDispatch* /*pDisp*/, VARIANT* url, VARIANT* cancel) {
    std::wstring u = VariantToString(url);
    if (u.empty()) return S_OK;
    // TODO: call NavigationRouter + issue NavigationTicket + forward to ActiveX/Bridge.
    // For supported top-level http/https navigations: cancel Trident and route to Vega host.
    // Source-only prototype: actual routing wiring done in integration milestone.
    // When wired: if (routed) { if (cancel) { VariantClear(cancel); cancel->vt = VT_BOOL; cancel->boolVal = VARIANT_TRUE; } }
    (void)cancel;
    return S_OK;
}

STDMETHODIMP RebornBHO::GetTypeInfoCount(UINT* pctinfo) { if (pctinfo) *pctinfo = 0; return S_OK; }
STDMETHODIMP RebornBHO::GetTypeInfo(UINT, LCID, ITypeInfo**) { return E_NOTIMPL; }
STDMETHODIMP RebornBHO::GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) { return E_NOTIMPL; }
STDMETHODIMP RebornBHO::Invoke(DISPID dispIdMember, REFIID, LCID, WORD, DISPPARAMS* pDispParams, VARIANT*, EXCEPINFO*, UINT*) {
    if (!pDispParams) return E_POINTER;
    if (dispIdMember == DISPID_BEFORENAVIGATE2) {
        // [in] pDisp, [in] URL, [in] Flags, [in] TargetFrameName, [in] PostData, [in] Headers, [in,out] Cancel
        // DISPPARAMS are passed in reverse order.
        VARIANT* cancel = (pDispParams->cArgs >= 1) ? &pDispParams->rgvarg[0] : nullptr;
        VARIANT* url = (pDispParams->cArgs >= 6) ? &pDispParams->rgvarg[5] : nullptr;
        IDispatch* pDisp = nullptr;
        if (pDispParams->cArgs >= 7 && pDispParams->rgvarg[6].vt == VT_DISPATCH) pDisp = pDispParams->rgvarg[6].pdispVal;
        return HandleBeforeNavigate2(pDisp, url, cancel);
    }
    return S_OK;
}

} // namespace reborn::bho
