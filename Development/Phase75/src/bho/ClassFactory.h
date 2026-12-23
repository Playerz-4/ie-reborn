#pragma once
#include <unknwn.h>

namespace phase75 {

class RebornClassFactory : public IClassFactory {
 public:
  RebornClassFactory();
  virtual ~RebornClassFactory();

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;
  STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override;
  STDMETHODIMP LockServer(BOOL fLock) override;

  ULONG RefCountForTest() const { return ref_count_; }

 private:
  volatile LONG ref_count_;
};

} // namespace phase75
