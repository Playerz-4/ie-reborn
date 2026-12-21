#pragma once
#include "ierb_atl.h"
#include <exdisp.h>
#include <exdispid.h>
#include <shlguid.h>
#include <string>
#include "ierb_common.h"
#include "ierb_guids.h"

class ATL_NO_VTABLE CIERebornBHO :
    public CComObjectRootEx<CComSingleThreadModel>,
    public CComCoClass<CIERebornBHO, &CLSID_IERebornBHO>,
    public IObjectWithSiteImpl<CIERebornBHO>,
    public IDispEventImpl<1, CIERebornBHO, &DIID_DWebBrowserEvents2, &LIBID_SHDocVw, 1, 1>
{
public:
    DECLARE_NO_REGISTRY()
    DECLARE_NOT_AGGREGATABLE(CIERebornBHO)
    BEGIN_COM_MAP(CIERebornBHO)
        COM_INTERFACE_ENTRY(IObjectWithSite)
        COM_INTERFACE_ENTRY(IDispatch)
    END_COM_MAP()

    BEGIN_SINK_MAP(CIERebornBHO)
        SINK_ENTRY_EX(1, DIID_DWebBrowserEvents2, DISPID_BEFORENAVIGATE2, BeforeNavigate2)
        SINK_ENTRY_EX(1, DIID_DWebBrowserEvents2, DISPID_NAVIGATECOMPLETE2, NavigateComplete2)
        SINK_ENTRY_EX(1, DIID_DWebBrowserEvents2, DISPID_DOCUMENTCOMPLETE, DocumentComplete)
        SINK_ENTRY_EX(1, DIID_DWebBrowserEvents2, DISPID_ONQUIT, OnQuit)
    END_SINK_MAP()

    DECLARE_PROTECT_FINAL_CONSTRUCT()

    CIERebornBHO();
    ~CIERebornBHO();

    HRESULT FinalConstruct();
    void FinalRelease();

    STDMETHOD(SetSite)(IUnknown* site);

    void __stdcall BeforeNavigate2(IDispatch* pDisp, VARIANT* url, VARIANT* flags,
        VARIANT* target, VARIANT* postData, VARIANT* headers, VARIANT_BOOL* cancel);
    void __stdcall NavigateComplete2(IDispatch* pDisp, VARIANT* url);
    void __stdcall DocumentComplete(IDispatch* pDisp, VARIANT* url);
    void __stdcall OnQuit();

    static void RegisterWindowClass(HINSTANCE hInstance);
    static LRESULT CALLBACK ContainerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    CComPtr<IWebBrowser2> m_browser;
    DWORD m_sinkCookie;
    HWND m_hwndTab;
    HWND m_hwndServer;
    HWND m_hwndContainer;
    HWND m_hwndHostMsg;
    HANDLE m_hostProcess;
    std::wstring m_url;
    bool m_enabled;

    void EnsureOverlay(const std::wstring& url);
    void CreateContainer();
    void DestroyContainer();
    void LaunchHost();
    void NavigateHost(const std::wstring& url);
    void PositionOverlay();
    void OnContainerTimer();
    void HandleHostMessage(COPYDATASTRUCT* cds);
    static HWND FindChildByClass(HWND parent, const wchar_t* className);
};

OBJECT_ENTRY_AUTO(CLSID_IERebornBHO, CIERebornBHO)
