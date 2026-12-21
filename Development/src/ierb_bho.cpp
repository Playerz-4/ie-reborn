#include "ierb_bho.h"
#include <atlwin.h>
#include <vector>
#include <cstdio>

using namespace ierb;

static HINSTANCE g_hInstance = NULL;

CIERebornBHO::CIERebornBHO()
    : m_sinkCookie(0), m_hwndTab(NULL), m_hwndServer(NULL), m_hwndContainer(NULL),
      m_hwndHostMsg(NULL), m_hostProcess(NULL), m_enabled(false) {
}

CIERebornBHO::~CIERebornBHO() {
}

HRESULT CIERebornBHO::FinalConstruct() {
    m_enabled = true;
    return S_OK;
}

void CIERebornBHO::FinalRelease() {
    SetSite(NULL);
}

STDMETHODIMP CIERebornBHO::SetSite(IUnknown* site) {
    if (site) {
        m_browser = CComQIPtr<IWebBrowser2>(site);
        if (m_browser) {
            HRESULT hr = DispEventAdvise(m_browser);
            if (SUCCEEDED(hr)) m_sinkCookie = 1;
        }

        HWND top = NULL;
        m_browser->get_HWND((SHANDLE_PTR*)&top);
        m_hwndTab = top;
        CComQIPtr<IServiceProvider> sp(m_browser);
        if (sp) {
            CComPtr<IOleWindow> oleWindow;
            if (SUCCEEDED(sp->QueryService(SID_SShellBrowser, IID_IOleWindow, (void**)&oleWindow)) && oleWindow) {
                HWND tab = NULL;
                if (SUCCEEDED(oleWindow->GetWindow(&tab)) && tab) m_hwndTab = tab;
            }
        }
    } else {
        if (m_browser && m_sinkCookie) {
            DispEventUnadvise(m_browser);
            m_sinkCookie = 0;
        }
        DestroyContainer();
        if (m_hostProcess) { CloseHandle(m_hostProcess); m_hostProcess = NULL; }
        m_browser.Release();
    }
    return IObjectWithSiteImpl<CIERebornBHO>::SetSite(site);
}

void __stdcall CIERebornBHO::BeforeNavigate2(IDispatch*, VARIANT* url, VARIANT*, VARIANT*,
                                              VARIANT*, VARIANT*, VARIANT_BOOL*) {
    if (!url || V_VT(url) != VT_BSTR) return;
    m_url = V_BSTR(url) ? V_BSTR(url) : L"";
    EnsureOverlay(m_url);
}

void __stdcall CIERebornBHO::NavigateComplete2(IDispatch*, VARIANT* url) {
    if (url && V_VT(url) == VT_BSTR) {
        m_url = V_BSTR(url) ? V_BSTR(url) : L"";
        EnsureOverlay(m_url);
    }
}

void __stdcall CIERebornBHO::DocumentComplete(IDispatch*, VARIANT* url) {
    if (url && V_VT(url) == VT_BSTR) {
        m_url = V_BSTR(url) ? V_BSTR(url) : L"";
        EnsureOverlay(m_url);
    } else EnsureOverlay(m_url);
}

void __stdcall CIERebornBHO::OnQuit() {
    DestroyContainer();
}

void CIERebornBHO::RegisterWindowClass(HINSTANCE hInstance) {
    g_hInstance = hInstance;
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = ContainerWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = kContainerClass;
    RegisterClassExW(&wc);
}

LRESULT CALLBACK CIERebornBHO::ContainerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    CIERebornBHO* self = reinterpret_cast<CIERebornBHO*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    if (msg == WM_CREATE) {
        CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return 0;
    }
    if (self) {
        if (msg == WM_COPYDATA) { self->HandleHostMessage(reinterpret_cast<COPYDATASTRUCT*>(lParam)); return 1; }
        if (msg == WM_TIMER) { self->OnContainerTimer(); return 0; }
        if (msg == WM_SIZE) { self->PositionOverlay(); return 0; }
        if (msg == WM_KEYDOWN && self->m_hwndHostMsg) {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wParam == VK_F12 || (ctrl && shift && wParam == L'I')) {
                SendText(self->m_hwndHostMsg, IERB_COMMAND, L"devtools");
                return 0;
            }
        }
        if (msg == WM_SETFOCUS && self->m_hwndHostMsg) {
            SendText(self->m_hwndHostMsg, IERB_SETFOCUS, L"");
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND CIERebornBHO::FindChildByClass(HWND parent, const wchar_t* className) {
    if (!parent) return NULL;
    struct FindContext { const wchar_t* cls; HWND found; } ctx = {className, NULL};
    EnumChildWindows(parent, [](HWND hwnd, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<FindContext*>(lp);
        wchar_t cls[96] = {0};
        if (GetClassNameW(hwnd, cls, _countof(cls)) && wcscmp(cls, c->cls) == 0) {
            c->found = hwnd;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

void CIERebornBHO::EnsureOverlay(const std::wstring& url) {
    if (!m_enabled || IsOverlayUrl(url)) return;
    m_url = url;
    CreateContainer();
    if (m_hwndContainer && m_hwndHostMsg) NavigateHost(m_url);
}

void CIERebornBHO::CreateContainer() {
    if (m_hwndContainer && IsWindow(m_hwndContainer)) return;
    m_hwndServer = FindChildByClass(m_hwndTab, L"Internet Explorer_Server");
    if (!m_hwndServer) return;
    HWND parent = GetParent(m_hwndServer);
    if (!parent) parent = m_hwndTab;

    RECT rc = {0};
    GetWindowRect(m_hwndServer, &rc);
    ScreenToClient(parent, reinterpret_cast<POINT*>(&rc.left));
    ScreenToClient(parent, reinterpret_cast<POINT*>(&rc.right));

    m_hwndContainer = CreateWindowExW(0, kContainerClass, L"IE Reborn Chromium content",
        WS_CHILD | WS_CLIPSIBLINGS | WS_VISIBLE,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
        parent, NULL, g_hInstance ? g_hInstance : _AtlBaseModule.GetModuleInstance(), this);
    if (!m_hwndContainer) return;
    SetWindowPos(m_hwndContainer, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetTimer(m_hwndContainer, 1, 300, NULL);
    LaunchHost();
}

void CIERebornBHO::DestroyContainer() {
    if (m_hwndContainer && IsWindow(m_hwndContainer)) {
        KillTimer(m_hwndContainer, 1);
        DestroyWindow(m_hwndContainer);
    }
    m_hwndContainer = NULL;
    m_hwndHostMsg = NULL;
}

void CIERebornBHO::LaunchHost() {
    if (m_hostProcess) return;
    std::wstring dir = GetModuleDir(_AtlBaseModule.GetModuleInstance());
    std::wstring host = dir + L"\\IERebornBrowser.exe";
    wchar_t containerHex[32], tabHex[32];
    swprintf_s(containerHex, L"%p", (void*)m_hwndContainer);
    swprintf_s(tabHex, L"%p", (void*)m_hwndTab);
    std::wstring cmd = L"\"" + host + L"\" --container=" + containerHex +
        L" --tab=" + tabHex + L" --url=\"" + m_url + L"\"";
    std::vector<wchar_t> buffer(cmd.begin(), cmd.end());
    buffer.push_back(L'\0');

    STARTUPINFOW si = {0}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};
    BOOL ok = CreateProcessW(host.c_str(), buffer.data(), NULL, NULL, FALSE,
        CREATE_NO_WINDOW, NULL, dir.c_str(), &si, &pi);
    if (ok) {
        m_hostProcess = pi.hProcess;
        CloseHandle(pi.hThread);
    }
}

void CIERebornBHO::NavigateHost(const std::wstring& url) {
    SendText(m_hwndHostMsg, IERB_NAVIGATE, url);
}

void CIERebornBHO::PositionOverlay() {
    if (!m_hwndContainer || !IsWindow(m_hwndContainer)) return;
    HWND parent = GetParent(m_hwndContainer);
    if (!m_hwndServer || !IsWindow(m_hwndServer) || !IsWindowVisible(m_hwndServer)) {
        ShowWindow(m_hwndContainer, SW_HIDE);
        return;
    }
    ShowWindow(m_hwndContainer, SW_SHOW);

    RECT screen = {0};
    GetWindowRect(m_hwndServer, &screen);
    RECT rc = screen;
    ScreenToClient(parent, reinterpret_cast<POINT*>(&rc.left));
    ScreenToClient(parent, reinterpret_cast<POINT*>(&rc.right));
    SetWindowPos(m_hwndContainer, HWND_TOP, rc.left, rc.top,
        rc.right - rc.left, rc.bottom - rc.top, SWP_NOACTIVATE);

    RECT client = {0, 0, rc.right - rc.left, rc.bottom - rc.top};
    SendRect(m_hwndHostMsg, IERB_RESIZE, client);
}

void CIERebornBHO::OnContainerTimer() {
    PositionOverlay();
}

void CIERebornBHO::HandleHostMessage(COPYDATASTRUCT* cds) {
    if (!cds || !cds->lpData || cds->cbData < sizeof(CopyDataText)) return;
    auto* text = reinterpret_cast<CopyDataText*>(cds->lpData);
    if (cds->dwData == IERB_HOST_READY) {
        std::wstring value(text->text);
        HWND msg = reinterpret_cast<HWND>(wcstoll(value.c_str(), NULL, 16));
        if (IsWindow(msg)) {
            m_hwndHostMsg = msg;
            SetPropW(m_hwndContainer, L"IERebornHostMsg", reinterpret_cast<HANDLE>(msg));
            NavigateHost(m_url);
            PositionOverlay();
        }
        return;
    }
    if (cds->dwData == IERB_COMMAND) {
        SendText(m_hwndHostMsg, IERB_COMMAND, text->text);
        return;
    }
    if (cds->dwData < IERB_TITLE) return;
    if (m_browser) {
        CComBSTR status(text->text);
        m_browser->put_StatusText(status);
    }
}
