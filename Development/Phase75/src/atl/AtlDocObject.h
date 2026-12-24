#pragma once
#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include <oleidl.h>
#include <ocidl.h>
#include <objsafe.h>
#include <string>
#include <mutex>
#include "atl/AtlIds.h"

namespace phase75::atl {

class ATL_NO_VTABLE RebornDocObject :
    public CComObjectRootEx<CComSingleThreadModel>,
    public CComCoClass<RebornDocObject, &CLSID_RebornDocObject>,
    public IOleObject,
    public IOleInPlaceObjectWindowless,
    public IOleInPlaceActiveObject,
    public IOleCommandTarget,
    public IObjectWithSiteImpl<RebornDocObject>,
    public IObjectSafety,
    public IPersistStreamInit {
 public:
  RebornDocObject();
  ~RebornDocObject() override;

  DECLARE_NOT_AGGREGATABLE(RebornDocObject)
  DECLARE_NO_REGISTRY()

  BEGIN_COM_MAP(RebornDocObject)
    COM_INTERFACE_ENTRY(IOleObject)
    COM_INTERFACE_ENTRY(IOleWindow)
    COM_INTERFACE_ENTRY(IOleInPlaceObject)
    COM_INTERFACE_ENTRY(IOleInPlaceObjectWindowless)
    COM_INTERFACE_ENTRY(IOleInPlaceActiveObject)
    COM_INTERFACE_ENTRY(IOleCommandTarget)
    COM_INTERFACE_ENTRY(IObjectWithSite)
    COM_INTERFACE_ENTRY(IObjectSafety)
    COM_INTERFACE_ENTRY(IPersist)
    COM_INTERFACE_ENTRY(IPersistStreamInit)
  END_COM_MAP()

  // IOleObject
  STDMETHOD(SetClientSite)(IOleClientSite* pClientSite) override;
  STDMETHOD(GetClientSite)(IOleClientSite** ppClientSite) override;
  STDMETHOD(SetHostNames)(LPCOLESTR, LPCOLESTR) override;
  STDMETHOD(Close)(DWORD dwSaveOption) override;
  STDMETHOD(SetMoniker)(DWORD, IMoniker*) override;
  STDMETHOD(GetMoniker)(DWORD, DWORD, IMoniker**) override;
  STDMETHOD(InitFromData)(IDataObject*, BOOL, DWORD) override;
  STDMETHOD(GetClipboardData)(DWORD, IDataObject**) override;
  STDMETHOD(DoVerb)(LONG iVerb, LPMSG, IOleClientSite* pActiveSite, LONG, HWND hwndParent, LPCRECT lprcPosRect) override;
  STDMETHOD(EnumVerbs)(IEnumOLEVERB**) override;
  STDMETHOD(Update)() override;
  STDMETHOD(IsUpToDate)() override;
  STDMETHOD(GetUserClassID)(CLSID* pClsid) override;
  STDMETHOD(GetUserType)(DWORD, LPOLESTR* pszUserType) override;
  STDMETHOD(SetExtent)(DWORD, SIZEL* psizel) override;
  STDMETHOD(GetExtent)(DWORD, SIZEL* psizel) override;
  STDMETHOD(Advise)(IAdviseSink*, DWORD*) override;
  STDMETHOD(Unadvise)(DWORD) override;
  STDMETHOD(EnumAdvise)(IEnumSTATDATA**) override;
  STDMETHOD(GetMiscStatus)(DWORD, DWORD* pdwStatus) override;
  STDMETHOD(SetColorScheme)(LOGPALETTE*) override;

  // IOleWindow / IOleInPlaceObject
  STDMETHOD(GetWindow)(HWND* phwnd) override;
  STDMETHOD(ContextSensitiveHelp)(BOOL) override;
  STDMETHOD(InPlaceDeactivate)() override;
  STDMETHOD(UIDeactivate)() override;
  STDMETHOD(SetObjectRects)(LPCRECT lprcPosRect, LPCRECT lprcClipRect) override;
  STDMETHOD(ReactivateAndUndo)() override;

  // IOleInPlaceObjectWindowless
  STDMETHOD(OnWindowMessage)(UINT, WPARAM, LPARAM, LRESULT*) override;
  STDMETHOD(GetDropTarget)(IDropTarget**) override;

  // IOleInPlaceActiveObject
  STDMETHOD(TranslateAccelerator)(LPMSG) override;
  STDMETHOD(OnFrameWindowActivate)(BOOL) override;
  STDMETHOD(OnDocWindowActivate)(BOOL) override;
  STDMETHOD(ResizeBorder)(LPCRECT, IOleInPlaceUIWindow*, BOOL) override;
  STDMETHOD(EnableModeless)(BOOL) override;

  // IOleCommandTarget
  STDMETHOD(QueryStatus)(const GUID* pguidCmdGroup, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT* pCmdText) override;
  STDMETHOD(Exec)(const GUID* pguidCmdGroup, DWORD nCmdID, DWORD nCmdexecopt, VARIANT* pvaIn, VARIANT* pvaOut) override;

  // IObjectSafety
  STDMETHOD(GetInterfaceSafetyOptions)(REFIID riid, DWORD* pdwSupportedOptions, DWORD* pdwEnabledOptions) override;
  STDMETHOD(SetInterfaceSafetyOptions)(REFIID riid, DWORD dwOptionSetMask, DWORD dwEnabledOptions) override;

  // IPersist / IPersistStreamInit
  STDMETHOD(GetClassID)(CLSID* pClassID) override;
  STDMETHOD(IsDirty)() override;
  STDMETHOD(Load)(IStream*) override;
  STDMETHOD(Save)(IStream*, BOOL) override;
  STDMETHOD(GetSizeMax)(ULARGE_INTEGER*) override;
  STDMETHOD(InitNew)() override;

  HWND WindowForTest() const { return hwnd_; }
  bool IsInPlaceActiveForTest() const { return in_place_active_; }

 private:
  HRESULT EnsureWindow(HWND hwndParent, LPCRECT pos);
  HRESULT ActivateInPlace(HWND hwndParent, LPCRECT pos);
  void DestroyHostedWindow();
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  void LogEvent(const char* event, const char* detail = "") const;

  CComPtr<IOleClientSite> client_site_;
  CComPtr<IOleInPlaceSite> in_place_site_;
  HWND hwnd_ = nullptr;
  RECT pos_ = {0,0,0,0};
  bool in_place_active_ = false;
  bool ui_active_ = false;
  DWORD safety_ = 0;
  std::mutex mu_;
};

} // namespace phase75::atl
