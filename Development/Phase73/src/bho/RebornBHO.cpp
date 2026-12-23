#include "RebornBHO.h"
#include "../common/ComModule.h"

#include <OleAuto.h>
#include <shlwapi.h>
#include <sstream>

namespace reborn::bho {

RebornBHO::RebornBHO() { reborn::com::ModuleAddRef(); }
RebornBHO::~RebornBHO() { Disconnect(); if (site_) { site_->Release(); site_ = nullptr; } reborn::com::ModuleRelease(); }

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
    // Tab identity: use browser pointer value as stable-enough in-process id (prototype).
    // Real integration should map to IE TabWindowClass HWND.
    std::wstringstream ss; ss << L"tab-" << std::hex << reinterpret_cast<uintptr_t>(browser_);
    tab_id_ = ss.str();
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

HRESULT RebornBHO::HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* cancel) {
    // Only handle top-level frame.
    if (browser_ && pDisp) {
        IUnknown* top = nullptr; IUnknown* disp = nullptr;
        if (SUCCEEDED(browser_->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&top))) &&
            SUCCEEDED(pDisp->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&disp)))) {
            bool is_top = (top == disp);
            top->Release(); disp->Release();
            if (!is_top) return S_OK;
        } else {
            if (top) top->Release();
            if (disp) disp->Release();
        }
    }

    std::wstring u = VariantToString(url);
    if (u.empty()) return S_OK;
    auto r = router_.route_for_tab(tab_id_.empty() ? L"tab-default" : tab_id_, u);
    if (r.action == reborn::nav::RouteResult::Action::Ignore) return S_OK;

    // Prepare handoff ticket before cancelling Trident navigation.
    try {
        auto ticket = tickets_.issue(tab_id_.empty() ? L"tab-default" : tab_id_, L"renderer-pending", r.url);
        // TODO: send NAVIGATE(ticket, url) to ActiveX DocObject/VegaHost bridge.
        // Only cancel when handoff is prepared.
        (void)ticket;
        if (cancel) {
            VariantClear(cancel);
            cancel->vt = VT_BOOL;
            cancel->boolVal = VARIANT_TRUE;
        }
    } catch (...) {
        // Do not cancel navigation if handoff cannot be prepared.
    }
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

