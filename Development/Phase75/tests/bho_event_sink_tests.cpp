#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <olectl.h>
#include <oleauto.h>
#include <exdisp.h>
#include <oaidl.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "bho/RebornBHO.h"
#include "bho/RebornEventSink.h"
#include "bho/BhoCom.h"
#include "router/NavigationRouter.h"

namespace {

int g_failures = 0;
#define EXPECT_TRUE(cond) do { if (!(cond)) { std::cerr << "FAIL line " << __LINE__ << ": " << #cond << "\n"; ++g_failures; } } while(0)
#define EXPECT_HR(hr, expected) do { HRESULT _h=(hr); HRESULT _e=(expected); if(_h!=_e){ std::cerr<<"FAIL line "<<__LINE__<<": hr=0x"<<std::hex<<_h<<" expected 0x"<<_e<<std::dec<<"\n"; ++g_failures;} } while(0)

class MockConnectionPoint;

// Mock browser implementing IUnknown + IDispatch + IConnectionPointContainer.
// Also answers IID_IWebBrowser2 queries with itself as IUnknown* (no IWebBrowser2 methods called by BHO).
class MockBrowser : public IDispatch, public IConnectionPointContainer {
 public:
  friend class MockConnectionPoint;
  MockBrowser();

  // IUnknown
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;
  // IDispatch (minimal)
  STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override { if(pctinfo)*pctinfo=0; return S_OK; }
  STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo** ppt) override { if(ppt)*ppt=nullptr; return E_NOTIMPL; }
  STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
  STDMETHODIMP Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) override { return E_NOTIMPL; }
  // IConnectionPointContainer
  STDMETHODIMP EnumConnectionPoints(IEnumConnectionPoints**) override { return E_NOTIMPL; }
  STDMETHODIMP FindConnectionPoint(REFIID riid, IConnectionPoint** ppCP) override;

  ULONG RefCount() const { return ref_count_; }
  void SetFindConnectionPointResult(HRESULT hr) { find_cp_hr_ = hr; }
  void SetAdviseResult(HRESULT hr) { advise_hr_ = hr; }
  void SetUnadviseResult(HRESULT hr) { unadvise_hr_ = hr; }
  int AdviseCount() const { return advise_count_; }
  int UnadviseCount() const { return unadvise_count_; }
  DWORD LastCookie() const { return last_cookie_; }
  IUnknown* LastSink() const { return last_sink_; }
  MockConnectionPoint* CP() const { return cp_; }

  HRESULT FireBeforeNavigate2(IDispatch* pDisp, BSTR url, BSTR targetFrame, VARIANT_BOOL* cancel);

 private:
  ~MockBrowser();
  LONG ref_count_;
  MockConnectionPoint* cp_;
  HRESULT find_cp_hr_;
  HRESULT advise_hr_;
  HRESULT unadvise_hr_;
  int advise_count_;
  int unadvise_count_;
  DWORD last_cookie_;
  IUnknown* last_sink_;
};

class MockConnectionPoint : public IConnectionPoint {
 public:
  explicit MockConnectionPoint(MockBrowser* owner) : ref_count_(1), owner_(owner), container_(nullptr) {}

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if(!ppv) return E_POINTER; *ppv=nullptr;
    if(riid==IID_IUnknown || riid==IID_IConnectionPoint){ *ppv=static_cast<IConnectionPoint*>(this); AddRef(); return S_OK; }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&ref_count_); }
  STDMETHODIMP_(ULONG) Release() override { ULONG c=(ULONG)InterlockedDecrement(&ref_count_); if(c==0) delete this; return c; }
  STDMETHODIMP GetConnectionInterface(IID* pIID) override { if(!pIID) return E_POINTER; *pIID=DIID_DWebBrowserEvents2; return S_OK; }
  STDMETHODIMP GetConnectionPointContainer(IConnectionPointContainer** ppCPC) override {
    if(!ppCPC) return E_POINTER; *ppCPC=nullptr; if(!container_) return E_FAIL; *ppCPC=container_; (*ppCPC)->AddRef(); return S_OK;
  }
  STDMETHODIMP Advise(IUnknown* pUnkSink, DWORD* pdwCookie) override;
  STDMETHODIMP Unadvise(DWORD dwCookie) override;
  STDMETHODIMP EnumConnections(IEnumConnections**) override { return E_NOTIMPL; }

  void SetContainer(IConnectionPointContainer* c) { container_ = c; }
  IUnknown* Sink() const { return sink_; }
  DWORD Cookie() const { return cookie_; }
  ULONG RefCount() const { return ref_count_; }

 private:
  ~MockConnectionPoint() { if(sink_) { sink_->Release(); sink_=nullptr; } }
  LONG ref_count_;
  MockBrowser* owner_;
  IConnectionPointContainer* container_;
  IUnknown* sink_ = nullptr;
  DWORD cookie_ = 0;
};

MockBrowser::MockBrowser()
  : ref_count_(1), cp_(new MockConnectionPoint(this)), find_cp_hr_(S_OK), advise_hr_(S_OK), unadvise_hr_(S_OK),
    advise_count_(0), unadvise_count_(0), last_cookie_(0), last_sink_(nullptr) {
  cp_->SetContainer(this);
}
MockBrowser::~MockBrowser() {
  if (cp_) { cp_->Release(); cp_ = nullptr; }
  if (last_sink_) { last_sink_->Release(); last_sink_ = nullptr; }
}

STDMETHODIMP MockBrowser::QueryInterface(REFIID riid, void** ppv) {
  if(!ppv) return E_POINTER; *ppv=nullptr;
  if(riid==IID_IUnknown || riid==IID_IDispatch) { *ppv=static_cast<IDispatch*>(this); AddRef(); return S_OK; }
  if(riid==IID_IConnectionPointContainer) { *ppv=static_cast<IConnectionPointContainer*>(this); AddRef(); return S_OK; }
  return E_NOINTERFACE;
}
STDMETHODIMP_(ULONG) MockBrowser::AddRef() { return (ULONG)InterlockedIncrement(&ref_count_); }
STDMETHODIMP_(ULONG) MockBrowser::Release() { ULONG c=(ULONG)InterlockedDecrement(&ref_count_); if(c==0) delete this; return c; }

STDMETHODIMP MockBrowser::FindConnectionPoint(REFIID riid, IConnectionPoint** ppCP) {
  if(!ppCP) return E_POINTER; *ppCP=nullptr;
  if(FAILED(find_cp_hr_)) return find_cp_hr_;
  if(riid==DIID_DWebBrowserEvents2) { *ppCP=cp_; (*ppCP)->AddRef(); return S_OK; }
  return CONNECT_E_NOCONNECTION;
}

STDMETHODIMP MockConnectionPoint::Advise(IUnknown* pUnkSink, DWORD* pdwCookie) {
  if(!pdwCookie) return E_POINTER; *pdwCookie=0;
  if(!pUnkSink) return E_POINTER;
  if(owner_->advise_hr_ != S_OK) return owner_->advise_hr_;
  if(sink_) return CONNECT_E_ADVISELIMIT; // simple duplicate guard in mock
  sink_ = pUnkSink; sink_->AddRef();
  cookie_ = 123;
  *pdwCookie = cookie_;
  owner_->advise_count_++;
  owner_->last_cookie_ = cookie_;
  if (owner_->last_sink_) owner_->last_sink_->Release();
  owner_->last_sink_ = pUnkSink; owner_->last_sink_->AddRef();
  return S_OK;
}
STDMETHODIMP MockConnectionPoint::Unadvise(DWORD dwCookie) {
  if(owner_->unadvise_hr_ != S_OK) return owner_->unadvise_hr_;
  if(!sink_ || dwCookie != cookie_) return CONNECT_E_NOCONNECTION;
  sink_->Release(); sink_=nullptr; cookie_=0;
  owner_->unadvise_count_++;
  return S_OK;
}


static void MakeBoolByRefVariant(VARIANT* v, VARIANT_BOOL* b) {
  VariantInit(v); v->vt = VT_BOOL | VT_BYREF; v->pboolVal = b;
}
static void MakeDispatchVariant(VARIANT* v, IDispatch* d) {
  VariantInit(v); v->vt = VT_DISPATCH; v->pdispVal = d; // no AddRef; caller owns lifetime
}

HRESULT MockBrowser::FireBeforeNavigate2(IDispatch* pDisp, BSTR url, BSTR targetFrame, VARIANT_BOOL* cancel) {
  if(!cp_ || !cp_->Sink()) return E_FAIL;
  IDispatch* sinkDisp = nullptr;
  HRESULT hr = cp_->Sink()->QueryInterface(IID_IDispatch, (void**)&sinkDisp);
  if(FAILED(hr) || !sinkDisp) return hr;
  VARIANT args[7];
  for(int i=0;i<7;i++) VariantInit(&args[i]);
  // reverse order: Cancel, Headers, PostData, TargetFrameName, Flags, URL, pDisp
  MakeBoolByRefVariant(&args[0], cancel);
  args[1].vt = VT_BSTR; args[1].bstrVal = SysAllocString(L""); // Headers
  args[2].vt = VT_EMPTY; // PostData
  args[3].vt = VT_BSTR; args[3].bstrVal = SysAllocString(targetFrame ? targetFrame : L"");
  args[4].vt = VT_I4; args[4].lVal = 0; // Flags
  args[5].vt = VT_BSTR; args[5].bstrVal = SysAllocString(url ? url : L"");
  MakeDispatchVariant(&args[6], pDisp);
  DISPPARAMS params; params.rgvarg = args; params.rgdispidNamedArgs = nullptr; params.cArgs = 7; params.cNamedArgs = 0;
  hr = sinkDisp->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &params, nullptr, nullptr, nullptr);
  for(int i=0;i<7;i++) VariantClear(&args[i]);
  sinkDisp->Release();
  return hr;
}

// ---- tests ----

void TestSinkQueryInterfaceAndRefCount() {
  auto* bho = new phase75::RebornBHO();
  IDispatch* disp = nullptr;
  HRESULT hr = bho->QueryInterface(IID_IDispatch, (void**)&disp);
  EXPECT_TRUE(SUCCEEDED(hr) && disp != nullptr);
  if (disp) disp->Release();
  // DIID_DWebBrowserEvents2
  IDispatch* disp2 = nullptr;
  hr = bho->QueryInterface(DIID_DWebBrowserEvents2, (void**)&disp2);
  EXPECT_TRUE(SUCCEEDED(hr) && disp2 != nullptr);
  if (disp2) disp2->Release();
  // refcount back to 1
  EXPECT_TRUE(bho->RefCountForTest() == 1);
  bho->Release();
}

void TestDispatchBasics() {
  auto* bho = new phase75::RebornBHO();
  UINT count = 99;
  EXPECT_HR(bho->GetTypeInfoCount(&count), S_OK);
  EXPECT_TRUE(count == 0);
  EXPECT_HR(bho->GetTypeInfo(0, LOCALE_USER_DEFAULT, nullptr), E_NOTIMPL);
  DISPID dispid = 0;
  EXPECT_TRUE(bho->GetIDsOfNames(IID_NULL, nullptr, 0, LOCALE_USER_DEFAULT, &dispid) == DISP_E_UNKNOWNNAME);
  // unknown dispid should be ignored safely
  DISPPARAMS p{}; 
  EXPECT_HR(bho->Invoke(9999, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &p, nullptr, nullptr, nullptr), S_OK);
  bho->Release();
}

void TestConnectionPointAdviseUnadvise() {
  MockBrowser* browser = new MockBrowser();
  auto* bho = new phase75::RebornBHO();
  HRESULT hr = bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser));
  EXPECT_HR(hr, S_OK);
  EXPECT_TRUE(bho->IsAdvised());
  EXPECT_TRUE(browser->AdviseCount() == 1);
  EXPECT_TRUE(bho->AdviseCookieForTest() == 123);
  // duplicate advise should not re-advise
  hr = bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser));
  EXPECT_HR(hr, S_OK);
  EXPECT_TRUE(browser->AdviseCount() == 1);
  hr = bho->UnadviseBrowserForTest();
  EXPECT_HR(hr, S_OK);
  EXPECT_TRUE(!bho->IsAdvised());
  EXPECT_TRUE(browser->UnadviseCount() == 1);
  // repeated unadvise is safe
  hr = bho->UnadviseBrowserForTest();
  EXPECT_HR(hr, S_OK);
  bho->Release();
  browser->Release();
}

void TestFailedSubscription() {
  MockBrowser* browser = new MockBrowser();
  browser->SetFindConnectionPointResult(CONNECT_E_NOCONNECTION);
  auto* bho = new phase75::RebornBHO();
  HRESULT hr = bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser));
  EXPECT_TRUE(FAILED(hr));
  EXPECT_TRUE(!bho->IsAdvised());
  bho->Release();
  browser->Release();
}

void TestFailedAdvise() {
  MockBrowser* browser = new MockBrowser();
  browser->SetAdviseResult(E_ACCESSDENIED);
  auto* bho = new phase75::RebornBHO();
  HRESULT hr = bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser));
  EXPECT_TRUE(FAILED(hr));
  EXPECT_TRUE(!bho->IsAdvised());
  bho->Release();
  browser->Release();
}

void TestBeforeNavigate2RoutesAndCancels() {
  MockBrowser* browser = new MockBrowser();
  int navCalls = 0;
  auto router = std::make_shared<phase75::NavigationRouter>([&](uint32_t, const std::string& url, std::string*) {
    navCalls++; return url == "https://example.com/";
  });
  auto* bho = new phase75::RebornBHO(router);
  HRESULT hr = bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser));
  EXPECT_HR(hr, S_OK);

  VARIANT_BOOL cancel = VARIANT_FALSE;
  BSTR url = SysAllocString(L"https://example.com/");
  BSTR frame = SysAllocString(L"");
  hr = browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), url, frame, &cancel);
  EXPECT_HR(hr, S_OK);
  EXPECT_TRUE(cancel == VARIANT_TRUE); // router authorized route to CEF
  EXPECT_TRUE(navCalls == 1);
  EXPECT_TRUE(router->TicketCount() == 1);

  SysFreeString(url); SysFreeString(frame);
  bho->Release();
  browser->Release();
}

void TestBeforeNavigate2InvalidUrlDoesNotCancel() {
  MockBrowser* browser = new MockBrowser();
  int navCalls = 0;
  auto router = std::make_shared<phase75::NavigationRouter>([&](uint32_t, const std::string&, std::string*) { navCalls++; return true; });
  auto* bho = new phase75::RebornBHO(router);
  EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);
  VARIANT_BOOL cancel = VARIANT_FALSE;
  BSTR url = SysAllocString(L"javascript:alert(1)");
  BSTR frame = SysAllocString(L"");
  EXPECT_HR(browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), url, frame, &cancel), S_OK);
  EXPECT_TRUE(cancel == VARIANT_FALSE);
  EXPECT_TRUE(navCalls == 0);
  SysFreeString(url); SysFreeString(frame);
  bho->Release(); browser->Release();
}

void TestDuplicateEventNoReroute() {
  MockBrowser* browser = new MockBrowser();
  int navCalls = 0;
  auto router = std::make_shared<phase75::NavigationRouter>([&](uint32_t, const std::string&, std::string*) { navCalls++; return true; });
  router->SetDuplicateWindowMs(5000);
  auto* bho = new phase75::RebornBHO(router);
  EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);

  for (int i=0;i<2;i++) {
    VARIANT_BOOL cancel = VARIANT_FALSE;
    BSTR url = SysAllocString(L"https://example.com/");
    BSTR frame = SysAllocString(L"");
    EXPECT_HR(browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), url, frame, &cancel), S_OK);
    if (i == 0) EXPECT_TRUE(cancel == VARIANT_TRUE);
    if (i == 1) EXPECT_TRUE(cancel == VARIANT_FALSE); // duplicate: no reroute/cancel loop
    SysFreeString(url); SysFreeString(frame);
  }
  EXPECT_TRUE(navCalls == 1);
  EXPECT_TRUE(router->TicketCount() == 1);
  bho->Release(); browser->Release();
}

void TestRouterFailureDoesNotCancel() {
  MockBrowser* browser = new MockBrowser();
  auto router = std::make_shared<phase75::NavigationRouter>([](uint32_t, const std::string&, std::string* err) { if(err)*err="no cef"; return false; });
  auto* bho = new phase75::RebornBHO(router);
  EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);
  VARIANT_BOOL cancel = VARIANT_FALSE;
  BSTR url = SysAllocString(L"https://example.com/");
  BSTR frame = SysAllocString(L"");
  EXPECT_HR(browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), url, frame, &cancel), S_OK);
  EXPECT_TRUE(cancel == VARIANT_FALSE); // router did not authorize
  SysFreeString(url); SysFreeString(frame);
  bho->Release(); browser->Release();
}

void TestMalformedInvokeParams() {
  auto* bho = new phase75::RebornBHO();
  // null params
  EXPECT_HR(bho->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, nullptr, nullptr, nullptr, nullptr), S_OK);
  // too few args
  DISPPARAMS p{}; p.cArgs = 1; VARIANT v; VariantInit(&v); p.rgvarg=&v;
  EXPECT_HR(bho->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &p, nullptr, nullptr, nullptr), S_OK);
  // bad cancel variant type (not BYREF BOOL) - should not crash
  VARIANT args[7]; for(int i=0;i<7;i++) VariantInit(&args[i]);
  args[0].vt = VT_BOOL; args[0].boolVal = VARIANT_FALSE; // not BYREF
  args[5].vt = VT_BSTR; args[5].bstrVal = SysAllocString(L"https://example.com/");
  args[6].vt = VT_DISPATCH; args[6].pdispVal = nullptr;
  DISPPARAMS p2{}; p2.cArgs=7; p2.rgvarg=args;
  EXPECT_HR(bho->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &p2, nullptr, nullptr, nullptr), S_OK);
  for(int i=0;i<7;i++) VariantClear(&args[i]);
  bho->Release();
}

void TestSetSiteRepeatedAndNull() {
  MockBrowser* browser = new MockBrowser();
  auto* bho = new phase75::RebornBHO();
  EXPECT_HR(bho->SetSite(static_cast<IDispatch*>(browser)), S_OK);
  EXPECT_TRUE(bho->HasSite());
  EXPECT_TRUE(bho->IsAdvised());
  // repeated SetSite with same browser
  EXPECT_HR(bho->SetSite(static_cast<IDispatch*>(browser)), S_OK);
  EXPECT_TRUE(bho->HasSite());
  // null site detaches
  EXPECT_HR(bho->SetSite(nullptr), S_OK);
  EXPECT_TRUE(!bho->HasSite());
  EXPECT_TRUE(!bho->IsAdvised());
  bho->Release();
  browser->Release();
}

void TestMultipleBrowserInstances() {
  MockBrowser* b1 = new MockBrowser();
  MockBrowser* b2 = new MockBrowser();
  int navCalls = 0;
  auto router = std::make_shared<phase75::NavigationRouter>([&](uint32_t, const std::string&, std::string*) { navCalls++; return true; });
  auto* bho1 = new phase75::RebornBHO(router);
  auto* bho2 = new phase75::RebornBHO(router);
  EXPECT_HR(bho1->AdviseBrowserForTest(static_cast<IDispatch*>(b1)), S_OK);
  EXPECT_HR(bho2->AdviseBrowserForTest(static_cast<IDispatch*>(b2)), S_OK);
  EXPECT_TRUE(bho1->BrowserInstanceIdForTest() != bho2->BrowserInstanceIdForTest());
  VARIANT_BOOL c1 = VARIANT_FALSE; VARIANT_BOOL c2 = VARIANT_FALSE;
  BSTR u1 = SysAllocString(L"https://one.example/"); BSTR u2 = SysAllocString(L"https://two.example/");
  BSTR f = SysAllocString(L"");
  EXPECT_HR(b1->FireBeforeNavigate2(static_cast<IDispatch*>(b1), u1, f, &c1), S_OK);
  EXPECT_HR(b2->FireBeforeNavigate2(static_cast<IDispatch*>(b2), u2, f, &c2), S_OK);
  EXPECT_TRUE(c1 == VARIANT_TRUE);
  EXPECT_TRUE(c2 == VARIANT_TRUE);
  EXPECT_TRUE(navCalls == 2);
  EXPECT_TRUE(router->TicketCount() == 2);
  SysFreeString(u1); SysFreeString(u2); SysFreeString(f);
  bho1->Release(); bho2->Release(); b1->Release(); b2->Release();
}

void TestRedirectDifferentUrlSameBrowser() {
  MockBrowser* browser = new MockBrowser();
  int navCalls = 0;
  auto router = std::make_shared<phase75::NavigationRouter>([&](uint32_t, const std::string&, std::string*) { navCalls++; return true; });
  auto* bho = new phase75::RebornBHO(router);
  EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);
  VARIANT_BOOL c = VARIANT_FALSE;
  BSTR u1 = SysAllocString(L"https://example.com/start");
  BSTR u2 = SysAllocString(L"https://example.com/redirect");
  BSTR f = SysAllocString(L"");
  EXPECT_HR(browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), u1, f, &c), S_OK);
  EXPECT_TRUE(c == VARIANT_TRUE);
  c = VARIANT_FALSE;
  EXPECT_HR(browser->FireBeforeNavigate2(static_cast<IDispatch*>(browser), u2, f, &c), S_OK);
  EXPECT_TRUE(c == VARIANT_TRUE); // redirect to different URL is a new navigation
  EXPECT_TRUE(navCalls == 2);
  SysFreeString(u1); SysFreeString(u2); SysFreeString(f);
  bho->Release(); browser->Release();
}

void TestBrowserShutdownDuringNavigationCleanup() {
  MockBrowser* browser = new MockBrowser();
  auto router = std::make_shared<phase75::NavigationRouter>([](uint32_t, const std::string&, std::string*) { return true; });
  auto* bho = new phase75::RebornBHO(router);
  EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);
  EXPECT_TRUE(bho->IsAdvised());
  // Simulate browser shutdown: SetSite(nullptr) / detach
  EXPECT_HR(bho->SetSite(nullptr), S_OK);
  EXPECT_TRUE(!bho->IsAdvised());
  EXPECT_TRUE(!bho->HasSite());
  // After detach, invoke should not crash and should not cancel.
  VARIANT args[7]; for(int i=0;i<7;i++) VariantInit(&args[i]);
  VARIANT_BOOL cancel = VARIANT_FALSE;
  args[0].vt = VT_BOOL | VT_BYREF; args[0].pboolVal = &cancel;
  args[5].vt = VT_BSTR; args[5].bstrVal = SysAllocString(L"https://example.com/");
  args[6].vt = VT_DISPATCH; args[6].pdispVal = static_cast<IDispatch*>(browser);
  DISPPARAMS p{}; p.cArgs=7; p.rgvarg=args;
  EXPECT_HR(bho->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &p, nullptr, nullptr, nullptr), S_OK);
  EXPECT_TRUE(cancel == VARIANT_FALSE);
  for(int i=0;i<7;i++) VariantClear(&args[i]);
  bho->Release(); browser->Release();
}

void TestDedicatedEventSinkInterface() {
  auto* bho = new phase75::RebornBHO();
  phase75::RebornEventSink sink(bho);
  EXPECT_TRUE(sink.RefCountForTest() == 1);
  IDispatch* disp = nullptr;
  EXPECT_HR(sink.QueryInterface(IID_IDispatch, (void**)&disp), S_OK);
  EXPECT_TRUE(disp != nullptr && sink.RefCountForTest() == 2);
  EXPECT_HR(sink.AddRef(), 3);
  EXPECT_HR(sink.Release(), 2);
  IDispatch* disp2 = nullptr;
  EXPECT_HR(sink.QueryInterface(DIID_DWebBrowserEvents2, (void**)&disp2), S_OK);
  EXPECT_TRUE(disp2 != nullptr && sink.RefCountForTest() == 3);
  // detach owner: Invoke becomes a no-op, no crash
  sink.DetachOwner();
  DISPPARAMS p{};
  EXPECT_HR(disp->Invoke(phase75::kDispIdBeforeNavigate2, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &p, nullptr, nullptr, nullptr), S_OK);
  if (disp) disp->Release();
  if (disp2) disp2->Release();
  EXPECT_TRUE(sink.RefCountForTest() == 1);
  bho->Release();
}

void TestReferenceReleaseOnDestroy() {
  MockBrowser* browser = new MockBrowser();
  ULONG before = browser->RefCount();
  {
    auto* bho = new phase75::RebornBHO();
    EXPECT_HR(bho->AdviseBrowserForTest(static_cast<IDispatch*>(browser)), S_OK);
    // browser ref held by bho
    EXPECT_TRUE(browser->RefCount() > before);
    bho->Release(); // Detach + destroy
  }
  // browser ref released by BHO detach
  EXPECT_TRUE(browser->RefCount() == before);
  browser->Release();
}

} // namespace

int main() {
  TestSinkQueryInterfaceAndRefCount();
  TestDispatchBasics();
  TestConnectionPointAdviseUnadvise();
  TestFailedSubscription();
  TestFailedAdvise();
  TestBeforeNavigate2RoutesAndCancels();
  TestBeforeNavigate2InvalidUrlDoesNotCancel();
  TestDuplicateEventNoReroute();
  TestRouterFailureDoesNotCancel();
  TestMalformedInvokeParams();
  TestSetSiteRepeatedAndNull();
  TestMultipleBrowserInstances();
  TestRedirectDifferentUrlSameBrowser();
  TestBrowserShutdownDuringNavigationCleanup();
  TestDedicatedEventSinkInterface();
  TestReferenceReleaseOnDestroy();

  if (g_failures != 0) {
    std::cerr << "bho_event_sink_tests: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "bho_event_sink_tests: PASS (" << 16 << " tests)\n";
  return 0;
}