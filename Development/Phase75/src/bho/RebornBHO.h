#pragma once
#include <windows.h>
#include <ocidl.h>
#include <exdisp.h>
#include <string>

namespace phase75 {

// Minimal BHO skeleton (NOT REGISTERED / NOT ACTIVATED). 
// Compile/test target only. No registry writes.
class RebornBHO : public IObjectWithSite, public IOleCommandTarget {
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

  // IOleCommandTarget
  STDMETHODIMP QueryStatus(const GUID* pguidCmdGroup, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT* pCmdText) override;
  STDMETHODIMP Exec(const GUID* pguidCmdGroup, DWORD nCmdID, DWORD nCmdexecopt, VARIANT* pvaIn, VARIANT* pvaOut) override;

  ULONG RefCountForTest() const { return ref_count_; }
  bool HasSite() const { return site_ != nullptr; }

 private:
  void Detach();

  volatile LONG ref_count_;
  IUnknown* site_;
  IWebBrowser2* web_browser_;
  DWORD advise_cookie_;
  bool advised_;
};

} // namespace phase75
