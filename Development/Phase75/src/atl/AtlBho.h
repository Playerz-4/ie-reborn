#pragma once
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include <exdisp.h>
#include <exdispid.h>
#include <ocidl.h>
#include <memory>
#include <mutex>
#include <string>
#include "atl/AtlIds.h"
#include "router/NavigationRouter.h"

namespace phase75 { namespace ipc { class BhoIpcBridge; } }

namespace phase75::atl {

class ATL_NO_VTABLE RebornAtlBho :
    public CComObjectRootEx<CComSingleThreadModel>,
    public CComCoClass<RebornAtlBho, &CLSID_RebornBhoAtl>,
    public IObjectWithSiteImpl<RebornAtlBho>,
    public IDispatchImpl<IDispatch, &IID_IDispatch, &LIBID_STDole, 1, 0> {
 public:
  RebornAtlBho();
  ~RebornAtlBho() override;

  DECLARE_NOT_AGGREGATABLE(RebornAtlBho)
  DECLARE_NO_REGISTRY()

  BEGIN_COM_MAP(RebornAtlBho)
    COM_INTERFACE_ENTRY(IObjectWithSite)
    COM_INTERFACE_ENTRY(IDispatch)
    COM_INTERFACE_ENTRY_IID(DIID_DWebBrowserEvents2, IDispatch)
  END_COM_MAP()

  STDMETHOD(SetSite)(IUnknown* pUnkSite) override;

  // IDispatch (DWebBrowserEvents2 sink)
  STDMETHOD(GetTypeInfoCount)(UINT* pctinfo) override;
  STDMETHOD(GetTypeInfo)(UINT iTInfo, LCID lcid, ITypeInfo** ppTInfo) override;
  STDMETHOD(GetIDsOfNames)(REFIID riid, LPOLESTR* rgszNames, UINT cNames, LCID lcid, DISPID* rgDispId) override;
  STDMETHOD(Invoke)(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags,
                    DISPPARAMS* pDispParams, VARIANT* pVarResult,
                    EXCEPINFO* pExcepInfo, UINT* puArgErr) override;

  // Test/diagnostic helpers
  bool IsAdvisedForTest() const { return advised_; }
  DWORD CookieForTest() const { return cookie_; }
  IWebBrowser2* BrowserForTest() const { return browser_; }

  void SetRouterForTest(std::shared_ptr<NavigationRouter> r) { router_ = std::move(r); }
  void SetIpcBridgeForTest(std::shared_ptr<ipc::BhoIpcBridge> b) { ipc_bridge_ = std::move(b); }

 private:
  void Detach();
  HRESULT ConnectSink();
  HRESULT DisconnectSink();
  void LogEvent(const char* event, const char* detail = "") const;
  static bool VariantToUrlString(const VARIANT& v, std::string* out);
  static bool IsTopLevelFrame(IUnknown* browser, IDispatch* frame_disp);
  void HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* target_frame, VARIANT_BOOL* cancel);
  void HandleNavigateComplete2(IDispatch* pDisp, VARIANT* url);
  void HandleDocumentComplete(IDispatch* pDisp, VARIANT* url);
  void HandleNavigateError(IDispatch* pDisp, VARIANT* url, VARIANT* status_code);
  void HandleOnQuit();

  CComPtr<IUnknown> site_;
  CComPtr<IWebBrowser2> browser_;
  CComPtr<IConnectionPoint> connection_point_;
  DWORD cookie_ = 0;
  bool advised_ = false;
  uint32_t browser_instance_id_ = 0;
  std::shared_ptr<NavigationRouter> router_;
  std::shared_ptr<ipc::BhoIpcBridge> ipc_bridge_;
  mutable std::mutex mu_;
};

} // namespace phase75::atl

