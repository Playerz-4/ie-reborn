#include <iostream>
#include <windows.h>
#include <ocidl.h>
#include "bho/RebornBHO.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)

class FakeSite : public IUnknown {
 public:
  FakeSite():refs_(1) {}
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if(!ppv) return E_POINTER;
    *ppv=nullptr;
    if(riid==IID_IUnknown){ *ppv=static_cast<IUnknown*>(this); AddRef(); return S_OK; }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&refs_); }
  STDMETHODIMP_(ULONG) Release() override { ULONG c=(ULONG)InterlockedDecrement(&refs_); if(c==0) delete this; return c; }
  ULONG refs() const { return (ULONG)refs_; }
 private:
  volatile LONG refs_;
};

void TestRefCountAndSite() {
  auto* bho = new phase75::RebornBHO();
  EXPECT_TRUE(bho->RefCountForTest() == 1);
  FakeSite* site = new FakeSite();
  EXPECT_TRUE(site->refs() == 1);
  HRESULT hr = bho->SetSite(site);
  EXPECT_TRUE(SUCCEEDED(hr));
  EXPECT_TRUE(bho->HasSite());
  EXPECT_TRUE(site->refs() == 2); // BHO AddRef'd
  hr = bho->SetSite(nullptr);
  EXPECT_TRUE(SUCCEEDED(hr));
  EXPECT_TRUE(!bho->HasSite());
  EXPECT_TRUE(site->refs() == 1);
  site->Release();
  bho->Release();
}

void TestQueryInterface() {
  auto* bho = new phase75::RebornBHO();
  IObjectWithSite* os=nullptr;
  HRESULT hr = bho->QueryInterface(IID_IObjectWithSite, (void**)&os);
  EXPECT_TRUE(SUCCEEDED(hr) && os!=nullptr);
  if(os) os->Release();
  IOleCommandTarget* ct=nullptr;
  hr = bho->QueryInterface(IID_IOleCommandTarget, (void**)&ct);
  EXPECT_TRUE(SUCCEEDED(hr) && ct!=nullptr);
  if(ct) ct->Release();
  bho->Release();
}
}
int main(){ TestRefCountAndSite(); TestQueryInterface(); if(g_failures){ std::cerr<<"bho_skeleton_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"bho_skeleton_tests: PASS\n"; return 0; }
