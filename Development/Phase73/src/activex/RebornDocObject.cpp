#include "RebornDocObject.h"
#include "../common/ComModule.h"

namespace reborn::activex {

RebornDocObject::RebornDocObject() { reborn::com::ModuleAddRef(); }
RebornDocObject::~RebornDocObject() { Close(OLECLOSE_NOSAVE); if (site_) site_->Release(); if (client_site_) client_site_->Release(); reborn::com::ModuleRelease(); }

STDMETHODIMP RebornDocObject::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IOleObject) *ppv = static_cast<IOleObject*>(this);
    else if (riid == IID_IOleWindow || riid == IID_IOleInPlaceObject) *ppv = static_cast<IOleInPlaceObject*>(this);
    else if (riid == IID_IOleInPlaceActiveObject) *ppv = static_cast<IOleInPlaceActiveObject*>(this);
    else if (riid == IID_IOleCommandTarget) *ppv = static_cast<IOleCommandTarget*>(this);
    else if (riid == IID_IObjectWithSite) *ppv = static_cast<IObjectWithSite*>(this);
    else return E_NOINTERFACE;
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) RebornDocObject::AddRef() { return static_cast<ULONG>(InterlockedIncrement(&ref_)); }
STDMETHODIMP_(ULONG) RebornDocObject::Release() { ULONG r = static_cast<ULONG>(InterlockedDecrement(&ref_)); if (!r) delete this; return r; }

STDMETHODIMP RebornDocObject::SetSite(IUnknown* pUnkSite) {
    if (site_) { site_->Release(); site_ = nullptr; }
    site_ = pUnkSite;
    if (site_) site_->AddRef();
    return S_OK;
}
STDMETHODIMP RebornDocObject::GetSite(REFIID riid, void** ppvSite) {
    if (!ppvSite) return E_POINTER; *ppvSite = nullptr; if (!site_) return E_FAIL; return site_->QueryInterface(riid, ppvSite);
}

STDMETHODIMP RebornDocObject::SetClientSite(IOleClientSite* pClientSite) {
    if (inplace_site_) { inplace_site_->Release(); inplace_site_ = nullptr; }
    if (client_site_) { client_site_->Release(); client_site_ = nullptr; }
    client_site_ = pClientSite;
    if (client_site_) {
        client_site_->AddRef();
        client_site_->QueryInterface(IID_IOleInPlaceSite, reinterpret_cast<void**>(&inplace_site_));
    }
    return S_OK;
}
STDMETHODIMP RebornDocObject::GetClientSite(IOleClientSite** pp) { if (!pp) return E_POINTER; *pp = client_site_; if (*pp) (*pp)->AddRef(); return *pp ? S_OK : E_FAIL; }
STDMETHODIMP RebornDocObject::SetHostNames(LPCOLESTR, LPCOLESTR) { return S_OK; }
STDMETHODIMP RebornDocObject::Close(DWORD) {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    if (inplace_site_) { inplace_site_->Release(); inplace_site_ = nullptr; }
    if (client_site_) { client_site_->Release(); client_site_ = nullptr; }
    return S_OK;
}
STDMETHODIMP RebornDocObject::SetMoniker(DWORD, IMoniker*) { return S_OK; }
STDMETHODIMP RebornDocObject::GetMoniker(DWORD, DWORD, IMoniker**) { return E_NOTIMPL; }
STDMETHODIMP RebornDocObject::GetUserClassID(CLSID* pClsid) {
    if (!pClsid) return E_POINTER;
    // TODO: replace with real CLSID when per-user registration is designed/tested.
    *pClsid = GUID_NULL;
    return S_OK;
}

HRESULT RebornDocObject::CreateHostWindow(HWND parent, LPCRECT pos) {
    if (hwnd_ || !parent) return hwnd_ ? S_OK : E_INVALIDARG;
    // Minimal host window; real implementation hosts Vega child surface.
    const int x = pos ? pos->left : 0;
    const int y = pos ? pos->top : 0;
    const int w = pos ? (pos->right - pos->left) : 100;
    const int h = pos ? (pos->bottom - pos->top) : 100;
    hwnd_ = CreateWindowExW(0, L"Static", L"ReB0rn DocObject (prototype)", WS_CHILD | WS_VISIBLE | SS_CENTER,
        x, y, w, h, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    return hwnd_ ? S_OK : E_FAIL;
}

STDMETHODIMP RebornDocObject::DoVerb(LONG iVerb, LPMSG, IOleClientSite* pActiveSite, LONG, HWND hwndParent, LPCRECT lprcPosRect) {
    if (iVerb != OLEIVERB_SHOW && iVerb != OLEIVERB_UIACTIVATE && iVerb != OLEIVERB_INPLACEACTIVATE && iVerb != OLEIVERB_PRIMARY)
        return OLEOBJ_S_INVALIDVERB;
    if (pActiveSite) SetClientSite(pActiveSite);
    HWND parent = hwndParent;
    if (!parent && inplace_site_) {
        inplace_site_->GetWindow(&parent);
        inplace_site_->OnInPlaceActivate();
    }
    HRESULT hr = CreateHostWindow(parent, lprcPosRect);
    if (FAILED(hr)) return hr;
    if (inplace_site_) inplace_site_->OnUIActivate();
    if (hwnd_) ShowWindow(hwnd_, SW_SHOW);
    return S_OK;
}

STDMETHODIMP RebornDocObject::GetWindow(HWND* phwnd) { if (!phwnd) return E_POINTER; *phwnd = hwnd_; return hwnd_ ? S_OK : E_FAIL; }
STDMETHODIMP RebornDocObject::InPlaceDeactivate() { if (hwnd_) ShowWindow(hwnd_, SW_HIDE); return S_OK; }
STDMETHODIMP RebornDocObject::SetObjectRects(LPCRECT lprcPosRect, LPCRECT) {
    if (!hwnd_ || !lprcPosRect) return E_INVALIDARG;
    MoveWindow(hwnd_, lprcPosRect->left, lprcPosRect->top,
        lprcPosRect->right - lprcPosRect->left, lprcPosRect->bottom - lprcPosRect->top, TRUE);
    return S_OK;
}

STDMETHODIMP RebornDocObject::QueryStatus(const GUID*, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT*) {
    if (!prgCmds) return E_POINTER;
    for (ULONG i = 0; i < cCmds; i++) prgCmds[i].cmdf = OLECMDF_SUPPORTED | OLECMDF_ENABLED;
    return S_OK;
}
STDMETHODIMP RebornDocObject::Exec(const GUID*, DWORD nCmdID, DWORD, VARIANT*, VARIANT*) {
    // TODO: map OLECMDID_BROWSE/BACK/FORWARD/REFRESH/STOP to bridge messages.
    (void)nCmdID;
    return OLECMDERR_E_NOTSUPPORTED;
}

} // namespace reborn::activex

