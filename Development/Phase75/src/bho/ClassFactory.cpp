#include "bho/ClassFactory.h"
#include "bho/BhoCom.h"
#include "bho/RebornBHO.h"
#include <new>

namespace phase75 {

volatile LONG g_server_locks = 0;
volatile LONG g_server_objects = 0;

RebornClassFactory::RebornClassFactory() : ref_count_(1) {}
RebornClassFactory::~RebornClassFactory() {}

STDMETHODIMP RebornClassFactory::QueryInterface(REFIID riid, void** ppv) {
  if (!ppv) return E_POINTER;
  *ppv = nullptr;
  if (riid == IID_IUnknown || riid == IID_IClassFactory) {
    *ppv = static_cast<IClassFactory*>(this);
    AddRef();
    return S_OK;
  }
  return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) RebornClassFactory::AddRef() {
  return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
}
STDMETHODIMP_(ULONG) RebornClassFactory::Release() {
  ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
  if (c == 0) delete this;
  return c;
}

STDMETHODIMP RebornClassFactory::CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) {
  if (!ppv) return E_POINTER;
  *ppv = nullptr;
  if (pUnkOuter) return CLASS_E_NOAGGREGATION;
  auto* obj = new (std::nothrow) RebornBHO();
  if (!obj) return E_OUTOFMEMORY;
  HRESULT hr = obj->QueryInterface(riid, ppv);
  obj->Release(); // QI AddRef'd on success; this releases initial ref (dtor decrements server objects)
  return hr;
}

STDMETHODIMP RebornClassFactory::LockServer(BOOL fLock) {
  if (fLock) InterlockedIncrement(&g_server_locks);
  else InterlockedDecrement(&g_server_locks);
  return S_OK;
}

} // namespace phase75
