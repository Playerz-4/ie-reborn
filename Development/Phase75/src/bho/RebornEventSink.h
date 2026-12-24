#pragma once
#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <olectl.h>

namespace phase75 {

class RebornBHO;

// Dedicated DWebBrowserEvents2 COM event sink.
// Holds a NON-OWNING raw pointer to the BHO; BHO clears it via DetachOwner() before
// releasing the sink, so the connection point (which AddRefs the sink) never creates
// a reference-counting cycle with the BHO.
class RebornEventSink : public IDispatch {
 public:
  explicit RebornEventSink(RebornBHO* owner);
  ~RebornEventSink();

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;

  STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override;
  STDMETHODIMP GetTypeInfo(UINT iTInfo, LCID lcid, ITypeInfo** ppTInfo) override;
  STDMETHODIMP GetIDsOfNames(REFIID riid, LPOLESTR* rgszNames, UINT cNames, LCID lcid, DISPID* rgDispId) override;
  STDMETHODIMP Invoke(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags,
                      DISPPARAMS* pDispParams, VARIANT* pVarResult,
                      EXCEPINFO* pExcepInfo, UINT* puArgErr) override;

  void DetachOwner() { owner_ = nullptr; }
  ULONG RefCountForTest() const { return static_cast<ULONG>(ref_count_); }

 private:
  ~RebornEventSink();

  volatile LONG ref_count_;
  RebornBHO* owner_;
};

} // namespace phase75