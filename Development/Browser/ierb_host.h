#pragma once
#include <windows.h>
#include <map>
#include <cstdint>
#include <string>
#include <vector>
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_keyboard_handler.h"
#include "include/cef_request_handler.h"
#include "ierb_common.h"

HWND CreateHostMessageWindow(HWND container);
void SetHostContainer(HWND container);

// The engine trace.  When a path is set, every engine event is appended to
// that file as one line, so that the behaviour of the content engine can be
// read from outside the process.  The proof of concept uses it to report
// what Chromium actually did.
void SetEngineTracePath(const std::wstring& path);
void TraceEngine(const std::wstring& message);

// The engine trace.  When a path is set, every engine event is appended to
// that file as one line, so that the behaviour of the content engine can be
// read from outside the process.  The proof of concept uses it to report
// what Chromium actually did.
void SetEngineTracePath(const std::wstring& path);
void TraceEngine(const std::wstring& message);

// Host API used by the standalone IE11-style frame.
//
// A browser is addressed by the identifier that the engine publishes for it,
// not by the address of an object.  The engine and its callbacks do not
// agree on one address for a browser, so an address would be a handle that
// the application layer cannot match against the callbacks it receives.
uintptr_t HostCreateBrowser(HWND parent, const wchar_t* url);
void HostNavigate(uintptr_t browser, const wchar_t* url);
void HostGoBack(uintptr_t browser);
void HostGoForward(uintptr_t browser);
void HostStop(uintptr_t browser);
void HostReload(uintptr_t browser);
void HostResize(uintptr_t browser, int width, int height);
void HostSetActiveBrowser(uintptr_t browser);
void HostShowDevTools(uintptr_t browser, HWND parent);
void HostZoom(uintptr_t browser, int step);
// Sets an absolute zoom level (1.0 == 100%).
void HostSetZoom(uintptr_t browser, double level);
// Gives the rendering surface the keyboard focus.
void HostFocus(uintptr_t browser);
void HostCommand(uintptr_t browser, const wchar_t* command);
void HostCloseBrowser(uintptr_t browser);

class IERebornApp : public CefApp, public CefBrowserProcessHandler {
public:
    IERebornApp();

    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override;
    void OnBeforeCommandLineProcessing(const CefString& process_type,
                                       CefRefPtr<CefCommandLine> command_line) override;

private:
    IMPLEMENT_REFCOUNTING(IERebornApp);
};

class IERebornClient :
    public CefClient,
    public CefLifeSpanHandler,
    public CefLoadHandler,
    public CefDisplayHandler,
    public CefDownloadHandler,
    public CefKeyboardHandler,
    public CefRequestHandler
{
public:
    explicit IERebornClient(HWND container);

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
    CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }

    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

    void OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool isLoading,
                              bool canGoBack, bool canGoForward) override;
    void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                     ErrorCode errorCode, const CefString& errorText,
                     const CefString& failedUrl) override;

    void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override;

    bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefDownloadItem> download_item,
                          const CefString& suggested_name,
                          CefRefPtr<CefBeforeDownloadCallback> callback) override;
    void OnDownloadUpdated(CefRefPtr<CefBrowser> browser,
                           CefRefPtr<CefDownloadItem> download_item,
                           CefRefPtr<CefDownloadItemCallback> callback) override;

    bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event,
                       CefEventHandle os_event, bool* is_keyboard_shortcut) override;

    // Upgrades eligible plain HTTP navigations to HTTPS before the request
    // leaves the browser.
    bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefRequest> request, bool user_gesture,
                        bool is_redirect) override;

    void CreateBrowser(HWND parent, const std::wstring& url);
    void Navigate(const std::wstring& url);
    void Resize(int width, int height);
    void SetFocus();
    void Command(const std::wstring& command);
    void ControlDownload(uint32_t id, const std::wstring& action);
    void Close();
    const std::vector<CefRefPtr<CefBrowser>>& GetBrowsers() const { return m_browsers; }
    void SetActiveBrowser(CefRefPtr<CefBrowser> browser) { m_browser = browser; }
    void ShowDevToolsFor(CefRefPtr<CefBrowser> browser, HWND parent);

private:
    void WriteDownloadRecord(CefRefPtr<CefDownloadItem> item, const std::wstring& state);
    void ShowDevTools();

    HWND m_container;
    CefRefPtr<CefBrowser> m_browser;
    std::vector<CefRefPtr<CefBrowser>> m_browsers;
    std::wstring m_currentUrl;
    std::map<uint32_t, CefRefPtr<CefDownloadItemCallback>> m_downloads;

    IMPLEMENT_REFCOUNTING(IERebornClient);
};
