#pragma once
#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <olectl.h>
#include <exdisp.h>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include "router/NavigationRouter.h"

namespace phase75 {

class RebornEventSink;
namespace ipc { class BhoIpcBridge; }

// Minimal BHO skeleton (NOT REGISTERED / NOT ACTIVATED).
// Compile/test target only. No registry writes.
// Implements DWebBrowserEvents2 sink (IDispatch) and connection-point subscription.
class RebornBHO : public IObjectWithSite, public IOleCommandTarget, public IDispatch {
 public:
  RebornBHO();
  explicit RebornBHO(std::shared_ptr<NavigationRouter> router);
  virtual ~RebornBHO();

  // IUnknown
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;

  // IObjectWithSite
  STDMETHODIMP SetSite(IUnknown* pUnkSite) override;
  STDMETHODIMP GetSite(REFIID riid, void** ppvSite) override;

  // IOleCommandTarget
  STDMETHODIMP QueryStatus(const GUID* pguidCmdGroup, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT* pCmdText) override;
  STDMETHODIMP Exec(const GUID* pguidCmdGroup, DWORD nCmdID, DWORD nCmdexecopt, VARIANT* pvaIn, VARIANT* pvaOut) override;

  // IDispatch (DWebBrowserEvents2 sink)
  STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override;
  STDMETHODIMP GetTypeInfo(UINT iTInfo, LCID lcid, ITypeInfo** ppTInfo) override;
  STDMETHODIMP GetIDsOfNames(REFIID riid, LPOLESTR* rgszNames, UINT cNames, LCID lcid, DISPID* rgDispId) override;
  STDMETHODIMP Invoke(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags,
                      DISPPARAMS* pDispParams, VARIANT* pVarResult,
                      EXCEPINFO* pExcepInfo, UINT* puArgErr) override;

  // Test/inspection helpers (no registry/IE activation side effects).
  ULONG RefCountForTest() const { return static_cast<ULONG>(ref_count_); }
  bool HasSite() const { return site_ != nullptr; }
  bool IsAdvised() const { return advised_; }
  DWORD AdviseCookieForTest() const { return advise_cookie_; }
  uint32_t BrowserInstanceIdForTest() const { return browser_instance_id_; }
  void SetNavigationRouterForTest(std::shared_ptr<NavigationRouter> router);
  void SetIpcBridgeForTest(std::shared_ptr<ipc::BhoIpcBridge> bridge);
  std::shared_ptr<ipc::BhoIpcBridge> IpcBridgeForTest() const;
  void SetBrowserInstanceIdForTest(uint32_t id) { browser_instance_id_ = id; }

  // Internal connection helpers exposed for mocked unit tests.
  HRESULT AdviseBrowserForTest(IUnknown* browser);
  HRESULT UnadviseBrowserForTest();

 private:
  void Detach();
  HRESULT ConnectSink();
  HRESULT DisconnectSink();
  void EnsureIpcBridgeLocked();
  static bool VariantToString(const VARIANT& v, std::wstring* out);
  static bool VariantToUrlString(const VARIANT& v, std::string* out);
  static bool IsTopLevelFrame(IUnknown* browser, IDispatch* frame_disp);
  void HandleBeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* /*flags*/,
                             VARIANT* target_frame, VARIANT* /*post_data*/,
                             VARIANT* /*headers*/, VARIANT_BOOL* cancel);

  mutable LONG ref_count_;
  IUnknown* site_;
  IUnknown* browser_; // IWebBrowser2 when available; kept as IUnknown for connection-point/lifecycle
  IConnectionPoint* connection_point_;
  RebornEventSink* sink_; // dedicated non-cyclic event sink
  DWORD advise_cookie_;
  bool advised_;
  uint32_t browser_instance_id_;
  std::shared_ptr<NavigationRouter> router_;
  std::shared_ptr<ipc::BhoIpcBridge> ipc_bridge_;
  mutable std::mutex state_mu_;
};

} // namespace phase75
