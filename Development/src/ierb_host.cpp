#include "ierb_host.h"
#include "ierb_config.h"
#include "ierb_dialogs.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <shellapi.h>

CefRefPtr<IERebornClient> g_client;

namespace {

HWND g_container = NULL;
HWND g_messageWindow = NULL;
bool g_hostClassRegistered = false;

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
    auto paths = ierb::config::ExtensionPaths();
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
    m_browser = browser;
    SendStatus(L"Chromium ready");
}

void IERebornClient::OnBeforeClose(CefRefPtr<CefBrowser>) {
    m_browser = nullptr;
}

void IERebornClient::OnLoadingStateChange(CefRefPtr<CefBrowser>, bool isLoading, bool, bool) {
    SendStatus(isLoading ? L"Loading..." : L"Done");
}

void IERebornClient::OnLoadError(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
                                 ErrorCode, const CefString& errorText, const CefString& failedUrl) {
    std::wstring text = L"Error loading " + ierb::ToWString(failedUrl.ToString()) + L": " +
                        ierb::ToWString(errorText.ToString());
    SendStatus(text);
}

void IERebornClient::OnTitleChange(CefRefPtr<CefBrowser>, const CefString& title) {
    if (m_container) ierb::SendText(m_container, ierb::IERB_TITLE, ierb::ToWString(title.ToString()));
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

void IERebornClient::CreateBrowser(HWND parent, const std::wstring& url) {
    RECT rc = {0, 0, 800, 600};
    if (parent && IsWindow(parent)) GetClientRect(parent, &rc);
    CefWindowInfo info;
    info.SetAsChild(parent, CefRect(0, 0, rc.right, rc.bottom));
    CefBrowserSettings settings;
    CefBrowserHost::CreateBrowser(info, this, ierb::ToUtf8(url), settings, nullptr, nullptr);
}

void IERebornClient::Navigate(const std::wstring& url) {
    if (!m_browser || url.empty()) return;
    if (m_currentUrl == url) return;
    m_currentUrl = url;
    CefRefPtr<CefFrame> frame = m_browser->GetMainFrame();
    if (frame) frame->LoadURL(ierb::ToUtf8(url));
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
    if (m_browser) m_browser->GetHost()->TryCloseBrowser();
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
    if (!m_browser) return;
    CefWindowInfo info;
    info.SetAsPopup(m_container, L"IE Reborn - Developer Tools");
    CefBrowserSettings settings;
    m_browser->GetHost()->ShowDevTools(info, this, settings, CefPoint());
}
