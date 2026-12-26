#pragma once
#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <exdisp.h>
#include <exdispid.h>
#include <oaidl.h>
#include <string>
#include <atomic>
#include <functional>

namespace ie_reborn::i94 {

struct SinkCallbacks {
  std::function<void(const std::wstring& event, IDispatch* pDisp, DISPPARAMS* params)> on_event;
};

class BrowserEventSink : public IDispatch {
 public:
  explicit BrowserEventSink(SinkCallbacks cb) : cb_(std::move(cb)) {}
  // IUnknown
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IDispatch || riid == DIID_DWebBrowserEvents2) {
      *ppv = static_cast<IDispatch*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++ref_; }
  STDMETHODIMP_(ULONG) Release() override {
    ULONG r = --ref_;
    if (r == 0) delete this;
    return r;
  }
  // IDispatch
  STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override { if (pctinfo) *pctinfo = 0; return S_OK; }
  STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo** pptinfo) override { if (pptinfo) *pptinfo = nullptr; return E_NOTIMPL; }
  STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
  STDMETHODIMP Invoke(DISPID dispIdMember, REFIID, LCID, WORD, DISPPARAMS* pDispParams,
                      VARIANT* /*pVarResult*/, EXCEPINFO* /*pExcepInfo*/, UINT* /*puArgErr*/) override {
    const wchar_t* name = nullptr;
    switch (dispIdMember) {
      case DISPID_BEFORENAVIGATE2: name = L"BeforeNavigate2"; break;
      case DISPID_NAVIGATECOMPLETE2: name = L"NavigateComplete2"; break;
      case DISPID_DOCUMENTCOMPLETE: name = L"DocumentComplete"; break;
      case DISPID_NEWWINDOW3: name = L"NewWindow3"; break;
      case DISPID_ONQUIT: name = L"OnQuit"; break;
      case DISPID_NAVIGATEERROR: name = L"NavigateError"; break;
      default: return S_OK; // observe-only; ignore others
    }
    if (cb_.on_event) cb_.on_event(name, nullptr, pDispParams);
    return S_OK;
  }

 private:
  std::atomic<ULONG> ref_{1};
  SinkCallbacks cb_;
};

} // namespace ie_reborn::i94

