#pragma once
#include <windows.h>
#include <exdisp.h>
#include <exdispid.h>
#include <ocidl.h>
#include <string>
#include "../navigation/NavigationRouter.h"
#include "../tickets/TicketStore.h"

namespace reborn::bho {

// Source-only BHO prototype. NOT registered. NOT installed.
class RebornBHO : public IObjectWithSite, public IDispatch {
public:
    RebornBHO();
    virtual ~RebornBHO();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // IObjectWithSite
    STDMETHODIMP SetSite(IUnknown* pUnkSite) override;
    STDMETHODIMP GetSite(REFIID riid, void** ppvSite) override;

    // IDispatch (minimal sink surface)
    STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override;
    STDMETHODIMP GetTypeInfo(UINT iTInfo, LCID lcid, ITypeInfo** ppTInfo) override;
    STDMETHODIMP GetIDsOfNames(REFIID riid, LPOLESTR* rgszNames, UINT cNames, LCID lcid, DISPID* rgDispId) override;
    STDMETHODIMP Invoke(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags,
                        DISPPARAMS* pDispParams, VARIANT* pVarResult, EXCEPINFO* pExcepInfo, UINT* puArgErr) override;

private:
    HRESULT Connect();
    HRESULT Disconnect();
    HRESULT HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* cancel);

    LONG ref_ = 1;
    IUnknown* site_ = nullptr;
    IWebBrowser2* browser_ = nullptr;
    IConnectionPoint* cp_ = nullptr;
    DWORD cookie_ = 0;
    std::wstring tab_id_;
    reborn::nav::NavigationRouter router_;
    reborn::tickets::TicketStore tickets_;
};

} // namespace reborn::bho
