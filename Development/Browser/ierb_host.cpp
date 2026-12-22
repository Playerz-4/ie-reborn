#include "ierb_host.h"
#include "ierb_config.h"
#include "ierb_urlpolicy.h"
#include "ierb_dialogs.h"
#include "ierb_frame.h"
#include "ierb_app.h"
#include "ierb_cefengine.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <shellapi.h>

CefRefPtr<IERebornClient> g_client;

namespace {

HWND g_container = NULL;
HWND g_messageWindow = NULL;
bool g_hostClassRegistered = false;
std::wstring g_tracePath;

// Appends one line to the engine trace.  The trace is the record of what the
// content engine did, read from outside the browser process.  It is written
// as UTF-8 with a byte order mark, so that every reader shows the text.
void WriteTrace(const std::wstring& message) {
    if (g_tracePath.empty()) return;

    // The first line creates the file and writes the byte order mark.
    bool created = false;
    HANDLE file = CreateFileW(g_tracePath.c_str(), FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        created = true;
    } else {
        file = CreateFileW(g_tracePath.c_str(), FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    if (file == INVALID_HANDLE_VALUE) return;

    SYSTEMTIME now;
    GetLocalTime(&now);
    wchar_t stamp[32];
    swprintf_s(stamp, L"%02d:%02d:%02d.%03d", now.wHour, now.wMinute, now.wSecond,
               now.wMilliseconds);
    const std::wstring line = std::wstring(stamp) + L" " + message + L"\r\n";
    std::string bytes;
    if (created) bytes = "\xEF\xBB\xBF";
    bytes += ierb::ToUtf8(line);
    DWORD written = 0;
    WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, NULL);
    CloseHandle(file);
}

// The identifier of a browser.  It is the handle that the application layer
// and the frame use, because the engine and its callbacks do not agree on
// one address for a browser.
uintptr_t BrowserId(CefRefPtr<CefBrowser> browser) {
    if (!browser) return 0;
    return static_cast<uintptr_t>(browser->GetIdentifier());
}

LRESULT CALLBACK HostMessageWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

HWND CreateHostMessageWindowInternal(HWND container) {
    g_container = container;
    if (!g_hostClassRegistered) {
        WNDCLASSEXW wc = {0};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = HostMessageWndProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = ierb::kHostMsgClass;
        if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) g_hostClassRegistered = true;
    }
    HWND hwnd = CreateWindowExW(0, ierb::kHostMsgClass, L"IE Reborn Host Messages",
                                0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
    if (hwnd) SetTimer(hwnd, 1, 500, NULL);
    return hwnd;
}

void SendStatus(const std::wstring& text) {
    if (g_container) ierb::SendText(g_container, ierb::IERB_LOADSTATE, text);
}

std::wstring SafeFileName(const std::wstring& input) {
    std::wstring name = input;
    for (wchar_t& ch : name) {
        if (ch == L'/' || ch == L'\\' || ch == L':' || ch == L'*' || ch == L'?' ||
            ch == L'"' || ch == L'<' || ch == L'>' || ch == L'|') ch = L'_';
    }
    while (!name.empty() && name.front() == L'.') name.erase(name.begin());
    if (name.empty()) name = L"download";
    return name;
}

std::wstring UniqueDownloadPath(const std::wstring& suggested) {
    std::wstring base = SafeFileName(suggested);
    std::wstring dir = ierb::config::DownloadsDir();
    std::wstring path = dir + L"\\" + base;
    for (int n = 1; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; ++n) {
        size_t dot = base.find_last_of(L'.');
        std::wstring stem = dot == std::wstring::npos ? base : base.substr(0, dot);
        std::wstring ext = dot == std::wstring::npos ? L"" : base.substr(dot);
        wchar_t suffix[32];
        swprintf_s(suffix, L" (%d)", n);
        path = dir + L"\\" + stem + suffix + ext;
    }
    return path;
}

LRESULT CALLBACK HostMessageWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COPYDATA) {
        auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lp);
        if (!cds || !cds->lpData) return 1;
        if (cds->dwData == ierb::IERB_RESIZE && cds->cbData >= sizeof(ierb::CopyDataRect)) {
            auto* data = reinterpret_cast<ierb::CopyDataRect*>(cds->lpData);
            if (g_client) g_client->Resize(data->rect.right, data->rect.bottom);
        } else if (cds->cbData >= sizeof(ierb::CopyDataText)) {
            auto* data = reinterpret_cast<ierb::CopyDataText*>(cds->lpData);
            std::wstring text(data->text);
            if (cds->dwData == ierb::IERB_NAVIGATE) {
                if (g_client) g_client->Navigate(text);
            } else if (cds->dwData == ierb::IERB_SETFOCUS) {
                if (g_client) g_client->SetFocus();
            } else if (cds->dwData == ierb::IERB_COMMAND) {
                if (g_client) g_client->Command(text);
            }
        }
        return 1;
    }
    if (msg == WM_TIMER && wp == 1) {
        if (g_container && !IsWindow(g_container)) {
            KillTimer(hwnd, 1);
            CefQuitMessageLoop();
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

HWND CreateHostMessageWindow(HWND container) {
    return CreateHostMessageWindowInternal(container);
}

void SetEngineTracePath(const std::wstring& path) {
    g_tracePath = path;
    if (!g_tracePath.empty()) DeleteFileW(g_tracePath.c_str());
}

void TraceEngine(const std::wstring& message) {
    WriteTrace(message);
}

void SetHostContainer(HWND container) {
    g_container = container;
}

IERebornApp::IERebornApp() {}

CefRefPtr<CefBrowserProcessHandler> IERebornApp::GetBrowserProcessHandler() {
    return this;
}

void IERebornApp::OnBeforeCommandLineProcessing(const CefString& process_type,
                                                CefRefPtr<CefCommandLine> command_line) {
    if (!process_type.empty() || !command_line) return;
    command_line->AppendSwitch("enable-extensions");
    command_line->AppendSwitch("no-startup-window");

    WriteTrace(L"OnBeforeCommandLineProcessing type=" +
               ierb::ToWString(process_type.ToString()));

    if (ierb::app::Application::Instance().ProofOfConceptMode()) {
        // A build agent has no desktop and no graphics device.  Without these
        // two switches Chromium throttles the renderer - the window is
        // reported as occluded - and the page never finishes loading.  They
        // only affect rendering; the sandbox is not touched.
        command_line->AppendSwitch("disable-gpu");
        command_line->AppendSwitch("disable-features=CalculateNativeWinOcclusion");
    }

    // The extension list is owned by the IE Reborn application layer.  The
    // engine only receives the directories it has to load.
    auto paths = ierb::app::Application::Instance().Extensions().EnabledPaths();
    if (paths.empty()) return;
    std::wstring joined;
    for (size_t i = 0; i < paths.size(); ++i) {
        if (i) joined += L",";
        joined += paths[i];
    }
    std::string value = ierb::ToUtf8(joined);
    command_line->AppendSwitchWithValue("load-extension", value);
    command_line->AppendSwitchWithValue("disable-extensions-except", value);
}

IERebornClient::IERebornClient(HWND container) : m_container(container) {}

void IERebornClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
    WriteTrace(L"OnAfterCreated identifier=" + std::to_wstring(BrowserId(browser)) +
               L" pointer=" +
               std::to_wstring(reinterpret_cast<uintptr_t>(browser.get())));
    m_browsers.push_back(browser);
    m_browser = browser;
    if (m_container) {
        SendStatus(L"Chromium ready");
    } else {
        ierb::frame::OnBrowserCreated(BrowserId(browser), L"New Tab");
    }
}

void IERebornClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    const uintptr_t identifier = BrowserId(browser);
    WriteTrace(L"OnBeforeClose identifier=" + std::to_wstring(identifier));
    m_browsers.erase(std::remove(m_browsers.begin(), m_browsers.end(), browser), m_browsers.end());
    if (m_browser == browser) m_browser = m_browsers.empty() ? nullptr : m_browsers.front();
    if (!m_container) ierb::frame::OnBrowserClosed(identifier);
}

void IERebornClient::OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool isLoading,
                                          bool canGoBack, bool canGoForward) {
    if (m_container) {
        SendStatus(isLoading ? L"Loading..." : L"Done");
        return;
    }

    WriteTrace(std::wstring(L"OnLoadingStateChange identifier=") +
               std::to_wstring(BrowserId(browser)) + L" loading=" +
               (isLoading ? L"1" : L"0") + L" back=" + (canGoBack ? L"1" : L"0") +
               L" forward=" + (canGoForward ? L"1" : L"0"));
    ierb::app::Application::Instance().OnLoadStateChanged(
        BrowserId(browser), isLoading, canGoBack, canGoForward);
    ierb::frame::OnLoadStateChanged(BrowserId(browser), isLoading, canGoBack, canGoForward);

    // The load has finished: the document of the tab is complete.  This is
    // the point at which the Blink/V8 probe is injected.  It runs inside the
    // rendered document, so it can only succeed when the content area really
    // is a Blink document with a working V8 runtime.
    if (isLoading || !browser) return;
    CefRefPtr<CefFrame> frame = browser->GetMainFrame();
    if (!frame) return;

    ierb::frame::OnLoadEnd(BrowserId(browser), ierb::ToWString(frame->GetURL().ToString()));

    if (!ierb::browser::EngineProbeEnabled()) return;
    frame->ExecuteJavaScript(ierb::app::Application::ProbeScript().c_str(),
                             frame->GetURL(), 0);
}

void IERebornClient::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                                 ErrorCode, const CefString& errorText, const CefString& failedUrl) {
    std::wstring text = L"Error loading " + ierb::ToWString(failedUrl.ToString()) + L": " +
                        ierb::ToWString(errorText.ToString());
    WriteTrace(L"OnLoadError " + text);
    SendStatus(text);
    if (!m_container && browser) {
        ierb::app::Application::Instance().OnLoadError(BrowserId(browser), text);
    }
}

void IERebornClient::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) {
    std::wstring t = ierb::ToWString(title.ToString());
    WriteTrace(L"OnTitleChange title=" + t);
    if (m_container) {
        ierb::SendText(m_container, ierb::IERB_TITLE, t);
        return;
    }
    // The application layer owns the tab state.  It also recognises the
    // document title that the Blink/V8 probe borrows and turns it into an
    // observable proof that the content area is a real Blink document.
    const std::wstring probePrefix = ierb::app::Application::ProbePrefix();
    ierb::app::Application::Instance().OnTitleChanged(BrowserId(browser), t);
    if (t.compare(0, probePrefix.size(), probePrefix) == 0) {
        // Give the page its own title back.
        CefRefPtr<CefFrame> frame = browser ? browser->GetMainFrame() : nullptr;
        if (frame) {
            frame->ExecuteJavaScript(
                L"try{document.title=window.__ierbOriginalTitle||'';}catch(e){}",
                frame->GetURL(), 0);
        }
        return;
    }
    ierb::frame::OnTitleChanged(BrowserId(browser), t);
}

bool IERebornClient::OnBeforeDownload(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem> item,
                                      const CefString& suggested_name,
                                      CefRefPtr<CefBeforeDownloadCallback> callback) {
    if (!callback || !item) return false;
    std::wstring path = UniqueDownloadPath(ierb::ToWString(suggested_name.ToString()));
    WriteDownloadRecord(item, L"starting");
    callback->Continue(path, false);
    return true;
}

void IERebornClient::OnDownloadUpdated(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem> item,
                                       CefRefPtr<CefDownloadItemCallback> callback) {
    if (!item) return;
    uint32_t id = item->GetId();
    std::wstring state = item->IsComplete() ? L"completed" :
                         item->IsCanceled() ? L"canceled" :
                         item->IsPaused() ? L"paused" : L"active";
    if (callback && !item->IsComplete() && !item->IsCanceled()) m_downloads[id] = callback;
    else m_downloads.erase(id);
    WriteDownloadRecord(item, state);
}

bool IERebornClient::OnPreKeyEvent(CefRefPtr<CefBrowser>, const CefKeyEvent& event,
                                   CefEventHandle, bool*) {
    bool down = event.type == KEYEVENT_RAWKEYDOWN || event.type == KEYEVENT_KEYDOWN;
    if (!down) return false;
    if (event.windows_key_code == VK_F12) {
        ShowDevTools();
        return true;
    }
    bool ctrl = (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0;
    bool shift = (event.modifiers & EVENTFLAG_SHIFT_DOWN) != 0;
    if (ctrl && shift && event.windows_key_code == L'I') {
        ShowDevTools();
        return true;
    }
    return false;
}

bool IERebornClient::OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                                    CefRefPtr<CefRequest> request, bool, bool) {
    if (!frame || !request) return false;

    const std::string url = request->GetURL().ToString();
    if (url.empty()) return false;

    ierb::urlpolicy::Options options;
    options.hsts = ierb::config::LoadHsts();

    const ierb::urlpolicy::Decision decision =
        ierb::urlpolicy::Evaluate(ierb::ToWString(url), options);

    // Only an upgrade is applied here.  A downgrade is never performed and a
    // certificate problem is never bypassed.
    const std::wstring target = ierb::ToWString(url);
    if (!decision.upgraded || decision.url == target) return false;

    frame->LoadURL(decision.url);
    return true;  // cancel the original plain HTTP request
}

void IERebornClient::CreateBrowser(HWND parent, const std::wstring& url) {
    RECT rc = {0, 0, 800, 600};
    if (parent && IsWindow(parent)) GetClientRect(parent, &rc);
    CefWindowInfo info;
    info.SetAsChild(parent, CefRect(0, 0, rc.right, rc.bottom));
    info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    CefBrowserSettings settings;
    CefBrowserHost::CreateBrowser(info, this, ierb::ToUtf8(url), settings, nullptr, nullptr);
}

namespace {

// Finds the browser with the given identifier.  The engine publishes a
// unique identifier for every browser, and it is the same in the callbacks
// and in the lookup, so it is the only reliable way to address a browser.
CefRefPtr<CefBrowser> FindOwnedBrowser(uintptr_t identifier) {
    if (!g_client || !identifier) return nullptr;
    for (const auto& b : g_client->GetBrowsers()) {
        if (b && static_cast<uintptr_t>(b->GetIdentifier()) == identifier) return b;
    }
    return CefBrowserHost::GetBrowserByIdentifier(static_cast<int>(identifier));
}

} // namespace

void IERebornClient::Navigate(const std::wstring& url) {
    if (!m_browser || url.empty()) return;

    ierb::urlpolicy::Options options;
    options.hsts = ierb::config::LoadHsts();
    const ierb::urlpolicy::Decision decision = ierb::urlpolicy::Evaluate(url, options);
    const std::wstring target = decision.url;

    if (m_currentUrl == target) return;
    m_currentUrl = target;
    CefRefPtr<CefFrame> frame = m_browser->GetMainFrame();
    if (frame) frame->LoadURL(ierb::ToUtf8(target));
}

void IERebornClient::Resize(int width, int height) {
    if (!m_browser || width <= 0 || height <= 0) return;
    CefWindowHandle hwnd = m_browser->GetHost()->GetWindowHandle();
    if (hwnd) SetWindowPos(hwnd, NULL, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    m_browser->GetHost()->WasResized();
}

void IERebornClient::SetFocus() {
    if (m_browser) m_browser->GetHost()->SetFocus(true);
}

void IERebornClient::Command(const std::wstring& command) {
    if (command == L"devtools") {
        ShowDevTools();
    } else if (command == L"downloads") {
        ierb::dialogs::ShowDownloadsDialog(m_container);
    } else if (command == L"addons") {
        ierb::dialogs::ShowAddonsDialog(m_container);
    } else if (command == L"profile") {
        ierb::dialogs::ShowProfileDialog(m_container);
    } else if (command == L"themes") {
        ierb::dialogs::ShowThemesDialog(m_container);
    }
}

void IERebornClient::ControlDownload(uint32_t id, const std::wstring& action) {
    auto it = m_downloads.find(id);
    if (it == m_downloads.end() || !it->second) {
        SendStatus(L"Download is no longer active");
        return;
    }
    if (action == L"pause") it->second->Pause();
    else if (action == L"resume") it->second->Resume();
    else if (action == L"cancel") {
        it->second->Cancel();
        m_downloads.erase(it);
    }
}

void IERebornClient::Close() {
    // Every browser has to be closed before CefShutdown() is called, so that
    // no renderer is left behind.  The list is copied first, because closing
    // a browser removes it from the list.
    const std::vector<CefRefPtr<CefBrowser>> browsers = m_browsers;
    for (const CefRefPtr<CefBrowser>& browser : browsers) {
        if (browser) browser->GetHost()->TryCloseBrowser();
    }
}

void IERebornClient::WriteDownloadRecord(CefRefPtr<CefDownloadItem> item, const std::wstring& state) {
    if (!item) return;
    std::wstring name = ierb::ToWString(item->GetSuggestedFileName().ToString());
    std::wstring path = ierb::ToWString(item->GetFullPath().ToString());
    std::wstring url = ierb::ToWString(item->GetURL().ToString());
    std::wstring json = L"{";
    json += L"\"id\":" + std::to_wstring(item->GetId()) + L",";
    json += L"\"state\":\"" + ierb::config::EscapeJson(state) + L"\",";
    json += L"\"name\":\"" + ierb::config::EscapeJson(name) + L"\",";
    json += L"\"path\":\"" + ierb::config::EscapeJson(path) + L"\",";
    json += L"\"url\":\"" + ierb::config::EscapeJson(url) + L"\",";
    json += L"\"percent\":\"" + std::to_wstring(item->GetPercentComplete()) + L"\",";
    json += L"\"received\":\"" + std::to_wstring(item->GetReceivedBytes()) + L"\",";
    json += L"\"total\":\"" + std::to_wstring(item->GetTotalBytes()) + L"\"";
    json += L"}";
    ierb::config::AppendDownloadRecord(json);
    if (m_container) ierb::SendText(m_container, ierb::IERB_DOWNLOAD, json);
}

void IERebornClient::ShowDevTools() {
    ShowDevToolsFor(m_browser, m_container);
}

void IERebornClient::ShowDevToolsFor(CefRefPtr<CefBrowser> browser, HWND parent) {
    if (!browser) return;
    CefWindowInfo info;
    info.SetAsPopup(parent ? parent : m_container, L"IE Reborn - Developer Tools");
    CefBrowserSettings settings;
    browser->GetHost()->ShowDevTools(info, this, settings, CefPoint());
}

uintptr_t HostCreateBrowser(HWND parent, const wchar_t* url) {
    if (!g_client || !parent) return 0;
    RECT rc = {0};
    GetClientRect(parent, &rc);
    CefWindowInfo info;
    info.SetAsChild(parent, CefRect(0, 0, std::max(1, (int)rc.right), std::max(1, (int)rc.bottom)));
    info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    CefBrowserSettings settings;
    WriteTrace(L"HostCreateBrowser parent=" +
               std::to_wstring(reinterpret_cast<uintptr_t>(parent)) + L" url=" +
               std::wstring(url ? url : L"about:blank"));
    CefRefPtr<CefBrowser> browser = CefBrowserHost::CreateBrowserSync(
        info, g_client, ierb::ToUtf8(url ? url : L"about:blank"), settings, nullptr, nullptr);
    if (!browser) {
        WriteTrace(L"HostCreateBrowser failed");
        return 0;
    }
    const int identifier = browser->GetIdentifier();
    WriteTrace(L"HostCreateBrowser done identifier=" + std::to_wstring(identifier) +
               L" pointer=" +
               std::to_wstring(reinterpret_cast<uintptr_t>(browser.get())));
    return static_cast<uintptr_t>(identifier);
}

void HostNavigate(uintptr_t raw, const wchar_t* url) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    WriteTrace(std::wstring(L"HostNavigate browser=") + std::to_wstring(raw) +
               L" url=" + std::wstring(url ? url : L""));
    if (b && url && b->GetMainFrame()) b->GetMainFrame()->LoadURL(ierb::ToUtf8(url));
}

void HostGoBack(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (b) b->GoBack();
}

void HostGoForward(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (b) b->GoForward();
}

void HostStop(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (b) b->StopLoad();
}

void HostReload(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (b) b->Reload();
}

void HostResize(uintptr_t raw, int width, int height) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (!b || width <= 0 || height <= 0) return;
    CefWindowHandle hwnd = b->GetHost()->GetWindowHandle();
    if (hwnd) SetWindowPos(hwnd, NULL, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    b->GetHost()->WasResized();
}

void HostSetActiveBrowser(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (g_client && b) g_client->SetActiveBrowser(b);
}

void HostShowDevTools(uintptr_t raw, HWND parent) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (g_client && b) g_client->ShowDevToolsFor(b, parent);
}

void HostZoom(uintptr_t raw, int step) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (!b) return;
    if (step == 0) { b->GetHost()->SetZoomLevel(0.0); return; }
    b->GetHost()->SetZoomLevel(b->GetHost()->GetZoomLevel() + step * 0.5);
}

void HostSetZoom(uintptr_t raw, double level) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (!b) return;
    b->GetHost()->SetZoomLevel(level);
}

void HostFocus(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (!b) return;
    b->GetHost()->SetFocus(true);
}

void HostCommand(uintptr_t raw, const wchar_t* command) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (!b || !command) return;
    std::wstring cmd(command);
    CefRefPtr<CefFrame> frame = b->GetMainFrame();
    if (cmd == L"selectall" && frame) {
        frame->ExecuteJavaScript(L"document.execCommand('selectAll');", frame->GetURL(), 0);
    } else if (cmd == L"saveas" && frame) {
        frame->ExecuteJavaScript(L"window.print();", frame->GetURL(), 0);
    } else if (cmd == L"print" && b) {
        b->GetHost()->Print();
    } else if (g_client) {
        g_client->Command(cmd);
    }
}

void HostCloseBrowser(uintptr_t raw) {
    CefRefPtr<CefBrowser> b = FindOwnedBrowser(raw);
    if (b) b->GetHost()->TryCloseBrowser();
}
