#include "ierb_frame.h"
#include "ierb_config.h"
#include "ierb_dialogs.h"
#include "ierb_host.h"
#include "ierb_urlpolicy.h"
#include <algorithm>
#include <commctrl.h>
#include <commdlg.h>
#include <cstdio>
#include <shellapi.h>
#include <shlobj.h>
#include <vector>
#include <windowsx.h>

namespace {

const wchar_t kFrameClass[]     = L"IERebornFrameClass";
const wchar_t kTabStripClass[]  = L"IERebornTabStripClass";
const wchar_t kAddressClass[]   = L"IERebornAddressClass";

const int kTabHeight       = 30;
const int kToolbarHeight   = 38;
const int kFavoritesHeight = 28;
const int kStatusHeight    = 24;

const int kIdBack      = 101;
const int kIdForward   = 102;
const int kIdStop      = 103;
const int kIdRefresh   = 104;
const int kIdHome      = 105;
const int kIdAddress   = 110;
const int kIdGo        = 111;
const int kIdTools     = 112;
const int kIdDownloads = 113;
const int kIdAddons    = 114;
const int kIdProfile   = 115;
const int kIdThemes    = 116;
const int kIdFavStart  = 3000;
const int kIdFavMax    = 20;

const int kMenuNewTab      = 2001;
const int kMenuNewWindow   = 2002;
const int kMenuOpen        = 2003;
const int kMenuSaveAs      = 2004;
const int kMenuPrint       = 2005;
const int kMenuCloseTab    = 2006;
const int kMenuExit        = 2007;
const int kMenuCopy        = 2011;
const int kMenuSelectAll   = 2012;
const int kMenuStop        = 2021;
const int kMenuRefresh     = 2022;
const int kMenuZoomIn      = 2023;
const int kMenuZoomOut     = 2024;
const int kMenuZoomReset   = 2025;
const int kMenuFavBar      = 2026;
const int kMenuStatusBar   = 2027;
const int kMenuFullScreen  = 2028;
const int kMenuDownloads   = 2031;
const int kMenuAddons      = 2032;
const int kMenuProfile     = 2033;
const int kMenuThemes      = 2034;
const int kMenuDevTools    = 2035;
const int kMenuOptions     = 2036;
const int kMenuAbout       = 2041;
const int kMenuFavStart    = 2100;
const int kMenuFavMax      = 2200;

struct Tab {
    void* browser = nullptr;
    HWND content = nullptr;
    std::wstring url;
    std::wstring title = L"New Tab";
    bool loading = false;
    bool canBack = false;
    bool canForward = false;
    // True when the current page was loaded over a connection that is not
    // encrypted.  The status bar surfaces this instead of pretending the
    // page is secure.
    bool insecure = false;
};

struct FrameState {
    HWND hwnd = nullptr;
    HWND tabStrip = nullptr;
    HWND address = nullptr;
    HWND favorites = nullptr;
    HWND status = nullptr;
    HMENU menu = nullptr;
    HWND btnBack = nullptr;
    HWND btnForward = nullptr;
    HWND btnStop = nullptr;
    HWND btnRefresh = nullptr;
    HWND btnHome = nullptr;
    HWND btnGo = nullptr;
    HWND btnTools = nullptr;
    HWND btnDownloads = nullptr;
    HWND btnAddons = nullptr;
    HWND btnProfile = nullptr;
    HWND btnThemes = nullptr;
    HFONT fontUi = nullptr;
    HFONT fontSymbol = nullptr;
    HFONT fontTab = nullptr;
    HICON iconSmall = nullptr;
    HICON iconLarge = nullptr;
    std::vector<Tab> tabs;
    size_t active = 0;
    bool showFavorites = true;
    bool showStatus = true;
    bool fullScreen = false;
    int zoomPercent = 100;
    std::wstring statusText = L"Done";
    std::wstring favoritesUrls[kIdFavMax];
    std::wstring favoritesNames[kIdFavMax];
    int favoriteCount = 0;
};

FrameState g_frame;

const COLORREF kTabBg       = RGB(216, 229, 243);
const COLORREF kChromeBg    = RGB(240, 245, 251);
const COLORREF kAccent      = RGB(0, 120, 215);
const COLORREF kTabActive   = RGB(255, 255, 255);
const COLORREF kText        = RGB(32, 44, 60);

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Navigation entry point of the HTTPS-first policy.
//
// Rules (see Documentation/HTTPS_POLICY.md):
//   * a bare host becomes https://
//   * an eligible http:// navigation is upgraded to https://
//   * loopback / private-range hosts keep http:// so that local development
//     servers keep working
//   * hosts pinned by HSTS are always https://
//   * nothing is ever silently accepted without TLS
std::wstring NormalizeUrl(const std::wstring& raw) {
    ierb::urlpolicy::Options options;
    options.hsts = ierb::config::LoadHsts();
    return ierb::urlpolicy::Evaluate(raw, options).url;
}

HICON LoadIconFromFile(const std::wstring& path, int index, bool large) {
    HICON bigIcon = nullptr, smallIcon = nullptr;
    int count = ExtractIconExW(path.c_str(), index, &bigIcon, &smallIcon, 1);
    HICON result = large ? bigIcon : smallIcon;
    if (large && smallIcon) DestroyIcon(smallIcon);
    if (!large && bigIcon) DestroyIcon(bigIcon);
    if (count <= 0) return nullptr;
    return result;
}

HICON LoadToolbarIcon(const std::wstring& name) {
    std::wstring dir = ierb::GetModuleDir(GetModuleHandleW(NULL));
    std::wstring path = dir + L"\\..\\..\\icons\\" + name;
    HICON icon = reinterpret_cast<HICON>(LoadImageW(NULL, path.c_str(), IMAGE_ICON, 16, 16, LR_LOADFROMFILE));
    if (!icon) {
        path = ierb::config::Root() + L"\\icons\\" + name;
        icon = reinterpret_cast<HICON>(LoadImageW(NULL, path.c_str(), IMAGE_ICON, 16, 16, LR_LOADFROMFILE));
    }
    return icon;
}

HWND MakeButton(HWND parent, int id, const std::wstring& text, int x, int y, int w, int h,
                HFONT font, bool symbol = false) {
    HWND hwnd = CreateWindowExW(0, L"BUTTON", text.c_str(),
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<intptr_t>(id)),
        GetModuleHandleW(NULL), NULL);
    if (hwnd && font) SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return hwnd;
}

void SetStatusBarText(int part, const std::wstring& text) {
    if (g_frame.status) SendMessageW(g_frame.status, SB_SETTEXTW, part, reinterpret_cast<LPARAM>(text.c_str()));
}

void UpdateStatus() {
    if (!g_frame.tabs.empty()) {
        const Tab& t = g_frame.tabs[g_frame.active];
        SetStatusBarText(1, t.loading ? L"Loading..." : g_frame.statusText);
    }
    // The right hand pane states the engine and, when the page was loaded
    // over a plain HTTP connection, that the connection is not encrypted.
    std::wstring zoom = L"Chromium (CEF)  |  " + std::to_wstring(g_frame.zoomPercent) + L"%";
    if (!g_frame.tabs.empty()) {
        const Tab& t = g_frame.tabs[g_frame.active];
        if (t.insecure) zoom += L"  |  Not secure";
    }
    SetStatusBarText(2, zoom);
}

void UpdateTitle() {
    if (!g_frame.hwnd || g_frame.tabs.empty()) return;
    const Tab& t = g_frame.tabs[g_frame.active];
    std::wstring title = t.title.empty() ? L"New Tab" : t.title;
    SetWindowTextW(g_frame.hwnd, (title + L" - IE Reborn (Internet Explorer)").c_str());
    SetWindowTextW(g_frame.address, t.url.c_str());
    EnableWindow(g_frame.btnBack, t.canBack ? TRUE : FALSE);
    EnableWindow(g_frame.btnForward, t.canForward ? TRUE : FALSE);
    EnableWindow(g_frame.btnStop, t.loading ? TRUE : FALSE);
    EnableWindow(g_frame.btnRefresh, t.loading ? FALSE : TRUE);
    UpdateStatus();
    InvalidateRect(g_frame.tabStrip, NULL, TRUE);
}

Tab* ActiveTab() {
    if (g_frame.tabs.empty() || g_frame.active >= g_frame.tabs.size()) return nullptr;
    return &g_frame.tabs[g_frame.active];
}

struct TabGeometry {
    std::vector<RECT> tabs;
    std::vector<RECT> closeButtons;
    RECT newTab;
};

TabGeometry GetTabGeometry(int width) {
    TabGeometry geo;
    size_t count = g_frame.tabs.size();
    int tabWidth = 190;
    if (count > 0) tabWidth = std::min(220, std::max(110, (width - 48) / static_cast<int>(count)));
    int x = 6;
    for (size_t i = 0; i < count; ++i) {
        RECT rc = { x, 2, x + tabWidth, kTabHeight - 2 };
        geo.tabs.push_back(rc);
        RECT close = { rc.right - 22, rc.top + 4, rc.right - 4, rc.bottom - 4 };
        geo.closeButtons.push_back(close);
        x += tabWidth + 2;
    }
    geo.newTab = { x + 4, 3, x + 30, kTabHeight - 3 };
    return geo;
}

void NavigateActive(const std::wstring& raw) {
    Tab* t = ActiveTab();
    if (!t) return;
    ierb::urlpolicy::Options options;
    options.hsts = ierb::config::LoadHsts();
    ierb::urlpolicy::Decision decision = ierb::urlpolicy::Evaluate(raw, options);
    t->url = decision.url;
    t->insecure = decision.insecure;
    if (t->browser) HostNavigate(t->browser, decision.url.c_str());
    UpdateTitle();
    SetFocus(g_frame.address);
}

void AddTab(const std::wstring& url, bool select = true) {
    if (g_frame.tabs.size() >= 16) return;
    Tab t;
    ierb::urlpolicy::Options options;
    options.hsts = ierb::config::LoadHsts();
    ierb::urlpolicy::Decision decision = ierb::urlpolicy::Evaluate(url, options);
    t.url = decision.url;
    t.insecure = decision.insecure;
    t.title = L"New Tab";
    g_frame.tabs.push_back(t);
    size_t index = g_frame.tabs.size() - 1;
    Tab& ref = g_frame.tabs[index];
    RECT rc = {0, 0, 800, 600};
    if (g_frame.hwnd) {
        RECT cr = {0};
        GetClientRect(g_frame.hwnd, &cr);
        int contentTop = (g_frame.showFavorites ? kFavoritesHeight : 0) +
                         (g_frame.showStatus ? kStatusHeight : 0);
        rc.right = std::max<LONG>(800, cr.right);
        rc.bottom = std::max<LONG>(600, cr.bottom - contentTop);
    }
    ref.content = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD | WS_CLIPCHILDREN,
        0, 0, rc.right, rc.bottom, g_frame.hwnd, NULL, GetModuleHandleW(NULL), NULL);
    ref.browser = HostCreateBrowser(ref.content, ref.url.c_str());
    if (ref.browser) ierb::frame::OnBrowserCreated(ref.browser, L"New Tab");
    if (select) {
        g_frame.active = index;
        if (ref.browser) HostSetActiveBrowser(ref.browser);
        ShowWindow(ref.content, SW_SHOW);
        UpdateTitle();
    } else {
        ShowWindow(ref.content, SW_HIDE);
    }
}

void SelectTab(size_t index) {
    if (index >= g_frame.tabs.size()) return;
    if (g_frame.active < g_frame.tabs.size())
        ShowWindow(g_frame.tabs[g_frame.active].content, SW_HIDE);
    g_frame.active = index;
    ShowWindow(g_frame.tabs[index].content, SW_SHOW);
    if (g_frame.tabs[index].browser) HostSetActiveBrowser(g_frame.tabs[index].browser);
    UpdateTitle();
}

void CloseTab(size_t index) {
    if (index >= g_frame.tabs.size()) return;
    void* browser = g_frame.tabs[index].browser;
    if (browser) {
        // The browser's close notification removes the tab and its content window.
        HostCloseBrowser(browser);
        return;
    }
    if (g_frame.tabs[index].content) DestroyWindow(g_frame.tabs[index].content);
    g_frame.tabs.erase(g_frame.tabs.begin() + static_cast<ptrdiff_t>(index));
    if (g_frame.tabs.empty()) {
        if (g_frame.hwnd) PostMessageW(g_frame.hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (g_frame.active >= g_frame.tabs.size()) g_frame.active = g_frame.tabs.size() - 1;
    for (size_t i = 0; i < g_frame.tabs.size(); ++i)
        ShowWindow(g_frame.tabs[i].content, i == g_frame.active ? SW_SHOW : SW_HIDE);
    if (g_frame.tabs[g_frame.active].browser)
        HostSetActiveBrowser(g_frame.tabs[g_frame.active].browser);
    UpdateTitle();
}

void LoadFavorites() {
    wchar_t profile[MAX_PATH] = {0};
    if (!SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, profile))) return;
    std::wstring root = std::wstring(profile) + L"\\Favorites";
    WIN32_FIND_DATAW fd = {0};
    HANDLE h = FindFirstFileW((root + L"\\*.url").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (g_frame.favoriteCount >= kIdFavMax) break;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring file = root + L"\\" + fd.cFileName;
        std::wstring name = fd.cFileName;
        size_t dot = name.find_last_of(L'.');
        if (dot != std::wstring::npos) name = name.substr(0, dot);
        std::wstring url;
        FILE* fp = _wfopen(file.c_str(), L"r");
        if (fp) {
            wchar_t line[1024];
            while (fgetws(line, 1024, fp)) {
                if (_wcsnicmp(line, L"URL=", 4) == 0) {
                    url = Trim(line + 4);
                    break;
                }
            }
            fclose(fp);
        }
        if (!url.empty()) {
            g_frame.favoritesUrls[g_frame.favoriteCount] = url;
            g_frame.favoritesNames[g_frame.favoriteCount] = name;
            ++g_frame.favoriteCount;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void Layout() {
    if (!g_frame.hwnd) return;
    RECT cr = {0};
    GetClientRect(g_frame.hwnd, &cr);
    int width = cr.right;
    int height = cr.bottom;

    int y = 0;
    MoveWindow(g_frame.tabStrip, 0, y, width, kTabHeight, TRUE);
    InvalidateRect(g_frame.tabStrip, NULL, TRUE);
    y += kTabHeight;

    MoveWindow(g_frame.btnBack, 6, y + 5, 34, 28, TRUE);
    MoveWindow(g_frame.btnForward, 42, y + 5, 34, 28, TRUE);
    MoveWindow(g_frame.btnStop, 78, y + 5, 32, 28, TRUE);
    MoveWindow(g_frame.btnRefresh, 112, y + 5, 34, 28, TRUE);
    MoveWindow(g_frame.btnHome, 148, y + 5, 34, 28, TRUE);

    int addrX = 188;
    int rightControls = 400;
    int addrW = std::max(120, width - addrX - rightControls);
    MoveWindow(g_frame.address, addrX, y + 5, addrW, 28, TRUE);
    MoveWindow(g_frame.btnGo, addrX + addrW + 4, y + 5, 36, 28, TRUE);

    int bx = addrX + addrW + 46;
    MoveWindow(g_frame.btnDownloads, bx, y + 5, 82, 28, TRUE); bx += 84;
    MoveWindow(g_frame.btnAddons, bx, y + 5, 70, 28, TRUE); bx += 72;
    MoveWindow(g_frame.btnProfile, bx, y + 5, 70, 28, TRUE); bx += 72;
    MoveWindow(g_frame.btnThemes, bx, y + 5, 64, 28, TRUE); bx += 66;
    MoveWindow(g_frame.btnTools, bx, y + 5, 52, 28, TRUE);
    y += kToolbarHeight;

    if (g_frame.showFavorites) {
        ShowWindow(g_frame.favorites, SW_SHOW);
        MoveWindow(g_frame.favorites, 0, y, width, kFavoritesHeight, TRUE);
        int fx = 8;
        for (int i = 0; i < g_frame.favoriteCount; ++i) {
            HWND b = GetDlgItem(g_frame.hwnd, kIdFavStart + i);
            if (b) {
                ShowWindow(b, SW_SHOW);
                MoveWindow(b, fx, y + 3, 110, 22, TRUE);
                fx += 114;
            }
        }
        y += kFavoritesHeight;
    } else {
        ShowWindow(g_frame.favorites, SW_HIDE);
        for (int i = 0; i < g_frame.favoriteCount; ++i) {
            HWND b = GetDlgItem(g_frame.hwnd, kIdFavStart + i);
            if (b) ShowWindow(b, SW_HIDE);
        }
    }

    int statusH = g_frame.showStatus ? kStatusHeight : 0;
    if (g_frame.status) {
        ShowWindow(g_frame.status, g_frame.showStatus ? SW_SHOW : SW_HIDE);
        if (g_frame.showStatus) MoveWindow(g_frame.status, 0, height - statusH, width, statusH, TRUE);
    }

    int contentH = std::max(1, height - y - statusH);
    for (const Tab& t : g_frame.tabs) {
        if (t.content) MoveWindow(t.content, 0, y, width, contentH, TRUE);
        if (t.browser) HostResize(t.browser, width, contentH);
    }
}

void CreateMenuBar(HWND hwnd) {
    HMENU menu = CreateMenu();
    HMENU file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, kMenuNewTab, L"New Tab\tCtrl+T");
    AppendMenuW(file, MF_STRING, kMenuNewWindow, L"New Window\tCtrl+N");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, kMenuOpen, L"Open...\tCtrl+O");
    AppendMenuW(file, MF_STRING, kMenuSaveAs, L"Save As...\tCtrl+S");
    AppendMenuW(file, MF_STRING, kMenuPrint, L"Print...\tCtrl+P");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, kMenuCloseTab, L"Close Tab\tCtrl+W");
    AppendMenuW(file, MF_STRING, kMenuExit, L"Exit");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"File");

    HMENU edit = CreatePopupMenu();
    AppendMenuW(edit, MF_STRING, kMenuCopy, L"Copy\tCtrl+C");
    AppendMenuW(edit, MF_STRING, kMenuSelectAll, L"Select All\tCtrl+A");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), L"Edit");

    HMENU view = CreatePopupMenu();
    AppendMenuW(view, MF_STRING, kMenuStop, L"Stop\tEsc");
    AppendMenuW(view, MF_STRING, kMenuRefresh, L"Refresh\tF5");
    AppendMenuW(view, MF_SEPARATOR, 0, NULL);
    AppendMenuW(view, MF_STRING, kMenuZoomIn, L"Zoom In\tCtrl++");
    AppendMenuW(view, MF_STRING, kMenuZoomOut, L"Zoom Out\tCtrl+-");
    AppendMenuW(view, MF_STRING, kMenuZoomReset, L"Zoom Reset\tCtrl+0");
    AppendMenuW(view, MF_SEPARATOR, 0, NULL);
    AppendMenuW(view, MF_CHECKED | MF_STRING, kMenuFavBar, L"Favorites Bar");
    AppendMenuW(view, MF_CHECKED | MF_STRING, kMenuStatusBar, L"Status Bar");
    AppendMenuW(view, MF_STRING, kMenuFullScreen, L"Full Screen\tF11");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(view), L"View");

    HMENU fav = CreatePopupMenu();
    AppendMenuW(fav, MF_STRING, kMenuOptions, L"Organize Favorites...");
    AppendMenuW(fav, MF_SEPARATOR, 0, NULL);
    for (int i = 0; i < g_frame.favoriteCount && kMenuFavStart + i < kMenuFavMax; ++i)
        AppendMenuW(fav, MF_STRING, kMenuFavStart + i, g_frame.favoritesNames[i].c_str());
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fav), L"Favorites");

    HMENU tools = CreatePopupMenu();
    AppendMenuW(tools, MF_STRING, kMenuDownloads, L"Downloads\tCtrl+J");
    AppendMenuW(tools, MF_STRING, kMenuAddons, L"Manage add-ons");
    AppendMenuW(tools, MF_STRING, kMenuProfile, L"Profile");
    AppendMenuW(tools, MF_STRING, kMenuThemes, L"Themes");
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    AppendMenuW(tools, MF_STRING, kMenuDevTools, L"F12 Developer Tools\tF12");
    AppendMenuW(tools, MF_STRING, kMenuOptions, L"Internet Options");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(tools), L"Tools");

    HMENU help = CreatePopupMenu();
    AppendMenuW(help, MF_STRING, kMenuAbout, L"About IE Reborn");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help), L"Help");

    g_frame.menu = menu;
    SetMenu(hwnd, menu);
}

void ShowToolsMenu(HWND hwnd) {
    RECT rc = {0};
    GetWindowRect(g_frame.btnTools, &rc);
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, kMenuDownloads, L"Downloads");
    AppendMenuW(m, MF_STRING, kMenuAddons, L"Manage add-ons");
    AppendMenuW(m, MF_STRING, kMenuProfile, L"Profile");
    AppendMenuW(m, MF_STRING, kMenuThemes, L"Themes");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, kMenuDevTools, L"F12 Developer Tools");
    AppendMenuW(m, MF_STRING, kMenuOptions, L"Internet Options");
    TrackPopupMenu(m, TPM_LEFTALIGN | TPM_RIGHTBUTTON, rc.left, rc.bottom, 0, hwnd, NULL);
    DestroyMenu(m);
}

void HandleMenu(int id) {
    Tab* t = ActiveTab();
    switch (id) {
        case kMenuNewTab: AddTab(L"about:blank"); break;
        case kMenuNewWindow: {
            wchar_t exe[MAX_PATH] = {0};
            GetModuleFileNameW(NULL, exe, MAX_PATH);
            std::wstring cmd = L"\"" + std::wstring(exe) + L"\" about:blank";
            STARTUPINFOW si = {0}; si.cb = sizeof(si);
            PROCESS_INFORMATION pi = {0};
            CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
            if (pi.hThread) CloseHandle(pi.hThread);
            if (pi.hProcess) CloseHandle(pi.hProcess);
            break;
        }
        case kMenuOpen: {
            OPENFILENAMEW of = {0};
            wchar_t file[MAX_PATH] = {0};
            of.lStructSize = sizeof(of);
            of.hwndOwner = g_frame.hwnd;
            of.lpstrFilter = L"HTML Files (*.html;*.htm)\0*.html;*.htm\0All Files (*.*)\0*.*\0";
            of.lpstrFile = file;
            of.nMaxFile = MAX_PATH;
            of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameW(&of)) NavigateActive(std::wstring(L"file:///") + file);
            break;
        }
        case kMenuSaveAs:
        case kMenuPrint:
            if (t && t->browser) HostCommand(t->browser, id == kMenuSaveAs ? L"saveas" : L"print");
            break;
        case kMenuCloseTab:
            if (!g_frame.tabs.empty()) CloseTab(g_frame.active);
            break;
        case kMenuExit:
            PostMessageW(g_frame.hwnd, WM_CLOSE, 0, 0);
            break;
        case kMenuCopy:
            if (t && t->content) SendMessageW(t->content, WM_COPY, 0, 0);
            break;
        case kMenuSelectAll:
            if (t && t->browser) HostCommand(t->browser, L"selectall");
            break;
        case kMenuStop:
            if (t && t->browser) HostStop(t->browser);
            break;
        case kMenuRefresh:
            if (t && t->browser) HostReload(t->browser);
            break;
        case kMenuZoomIn:
            if (t && t->browser) { HostZoom(t->browser, +1); g_frame.zoomPercent += 10; UpdateStatus(); }
            break;
        case kMenuZoomOut:
            if (t && t->browser) { HostZoom(t->browser, -1); g_frame.zoomPercent -= 10; UpdateStatus(); }
            break;
        case kMenuZoomReset:
            if (t && t->browser) { HostZoom(t->browser, 0); g_frame.zoomPercent = 100; UpdateStatus(); }
            break;
        case kMenuFavBar:
            g_frame.showFavorites = !g_frame.showFavorites;
            CheckMenuItem(GetMenu(g_frame.hwnd), kMenuFavBar,
                g_frame.showFavorites ? MF_CHECKED : MF_UNCHECKED);
            Layout();
            break;
        case kMenuStatusBar:
            g_frame.showStatus = !g_frame.showStatus;
            CheckMenuItem(GetMenu(g_frame.hwnd), kMenuStatusBar,
                g_frame.showStatus ? MF_CHECKED : MF_UNCHECKED);
            Layout();
            break;
        case kMenuFullScreen:
            g_frame.fullScreen = !g_frame.fullScreen;
            SetWindowLongPtr(g_frame.hwnd, GWL_STYLE,
                (GetWindowLongPtr(g_frame.hwnd, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW) |
                (g_frame.fullScreen ? WS_POPUP : WS_OVERLAPPEDWINDOW));
            SetMenu(g_frame.hwnd, g_frame.fullScreen ? NULL : g_frame.menu);
            ShowWindow(g_frame.hwnd, SW_SHOWMAXIMIZED);
            break;
        case kMenuDownloads: ierb::dialogs::ShowDownloadsDialog(g_frame.hwnd); break;
        case kMenuAddons: ierb::dialogs::ShowAddonsDialog(g_frame.hwnd); break;
        case kMenuProfile: ierb::dialogs::ShowProfileDialog(g_frame.hwnd); break;
        case kMenuThemes: ierb::dialogs::ShowThemesDialog(g_frame.hwnd); break;
        case kMenuDevTools:
            if (t && t->browser) HostShowDevTools(t->browser, g_frame.hwnd);
            break;
        case kMenuOptions:
            MessageBoxW(g_frame.hwnd,
                L"IE Reborn settings are stored per-user in %LOCALAPPDATA%\\IE-Reborn.\n\n"
                L"Themes, extensions (CRX), profile and downloads are managed from the toolbar buttons.",
                L"Internet Options", MB_OK | MB_ICONINFORMATION);
            break;
        case kMenuAbout:
            MessageBoxW(g_frame.hwnd,
                L"IE Reborn\n\n"
                L"Authentic Internet Explorer-style frame with a sandboxed Chromium (CEF) engine.\n"
                L"Trident is not used to render web pages.",
                L"About IE Reborn", MB_OK | MB_ICONINFORMATION);
            break;
        default:
            if (id >= kMenuFavStart && id < kMenuFavStart + g_frame.favoriteCount) {
                NavigateActive(g_frame.favoritesUrls[id - kMenuFavStart]);
            }
            break;
    }
}

LRESULT CALLBACK AddressWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        wchar_t buf[4096] = {0};
        GetWindowTextW(hwnd, buf, 4096);
        NavigateActive(buf);
        return 0;
    }
    return CallWindowProcW(reinterpret_cast<WNDPROC>(GetWindowLongPtr(hwnd, GWLP_USERDATA)), hwnd, msg, wp, lp);
}

LRESULT CALLBACK TabStripWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT cr = {0};
        GetClientRect(hwnd, &cr);
        HBRUSH bgBr = CreateSolidBrush(kTabBg);
        FillRect(dc, &cr, bgBr);
        DeleteObject(bgBr);
        TabGeometry geo = GetTabGeometry(cr.right);
        for (size_t i = 0; i < geo.tabs.size(); ++i) {
            const RECT& r = geo.tabs[i];
            bool active = (i == g_frame.active);
            HBRUSH br = CreateSolidBrush(active ? kTabActive : RGB(228, 238, 249));
            FillRect(dc, &r, br);
            DeleteObject(br);
            if (active) {
                HPEN pen = CreatePen(PS_SOLID, 2, kAccent);
                HPEN old = reinterpret_cast<HPEN>(SelectObject(dc, pen));
                MoveToEx(dc, r.left + 1, r.top + 1, NULL);
                LineTo(dc, r.right - 1, r.top + 1);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            std::wstring title = i < g_frame.tabs.size() ? g_frame.tabs[i].title : L"New Tab";
            if (title.size() > 22) title = title.substr(0, 21) + L"\u2026";
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kText);
            RECT textRect = { r.left + 8, r.top + 4, geo.closeButtons[i].left - 4, r.bottom - 2 };
            DrawTextW(dc, title.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            DrawTextW(dc, L"\u00d7", 1, &geo.closeButtons[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        HBRUSH plusBr = CreateSolidBrush(RGB(226, 237, 248));
        FillRect(dc, &geo.newTab, plusBr);
        DeleteObject(plusBr);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, kAccent);
        DrawTextW(dc, L"+", 1, &geo.newTab, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        RECT cr = {0};
        GetClientRect(hwnd, &cr);
        TabGeometry geo = GetTabGeometry(cr.right);
        for (size_t i = 0; i < geo.closeButtons.size(); ++i) {
            if (PtInRect(&geo.closeButtons[i], pt)) { CloseTab(i); return 0; }
        }
        for (size_t i = 0; i < geo.tabs.size(); ++i) {
            if (PtInRect(&geo.tabs[i], pt)) { SelectTab(i); return 0; }
        }
        if (PtInRect(&geo.newTab, pt)) { AddTab(L"about:blank"); return 0; }
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK FrameWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_frame.hwnd = hwnd;
            g_frame.fontUi = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI");
            g_frame.fontSymbol = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI Symbol");
            g_frame.fontTab = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI");

            wchar_t ie[MAX_PATH] = {0};
            ExpandEnvironmentStringsW(L"%ProgramFiles%\\Internet Explorer\\iexplore.exe", ie, MAX_PATH);
            g_frame.iconLarge = LoadIconFromFile(ie, 0, true);
            g_frame.iconSmall = LoadIconFromFile(ie, 0, false);
            if (g_frame.iconLarge) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_frame.iconLarge));
            if (g_frame.iconSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_frame.iconSmall));

            InitCommonControls();
            LoadFavorites();
            CreateMenuBar(hwnd);

            g_frame.tabStrip = CreateWindowExW(0, kTabStripClass, NULL,
                WS_CHILD | WS_VISIBLE, 0, 0, 100, kTabHeight, hwnd, NULL, GetModuleHandleW(NULL), NULL);
            int ty = kTabHeight + 5;
            g_frame.btnBack = MakeButton(hwnd, kIdBack, L"\u2190", 6, ty, 34, 28, g_frame.fontSymbol);
            g_frame.btnForward = MakeButton(hwnd, kIdForward, L"\u2192", 42, ty, 34, 28, g_frame.fontSymbol);
            g_frame.btnStop = MakeButton(hwnd, kIdStop, L"\u00d7", 78, ty, 32, 28, g_frame.fontSymbol);
            g_frame.btnRefresh = MakeButton(hwnd, kIdRefresh, L"\u21bb", 112, ty, 34, 28, g_frame.fontSymbol);
            g_frame.btnHome = MakeButton(hwnd, kIdHome, L"\u2302", 148, ty, 34, 28, g_frame.fontSymbol);
            g_frame.address = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 188, ty, 300, 28, hwnd,
                reinterpret_cast<HMENU>(static_cast<intptr_t>(kIdAddress)), GetModuleHandleW(NULL), NULL);
            SendMessageW(g_frame.address, WM_SETFONT, reinterpret_cast<WPARAM>(g_frame.fontUi), TRUE);
            // Keep the original window procedure in GWLP_USERDATA and install
            // our own.  The macro form of SetWindowLongPtr is used because it
            // resolves to the architecture appropriate function.
            SetWindowLongPtr(g_frame.address, GWLP_USERDATA,
                GetWindowLongPtr(g_frame.address, GWLP_WNDPROC));
            SetWindowLongPtr(g_frame.address, GWLP_WNDPROC,
                reinterpret_cast<LONG_PTR>(AddressWndProc));
            g_frame.btnGo = MakeButton(hwnd, kIdGo, L"Go", 500, ty, 36, 28, g_frame.fontUi);

            g_frame.btnDownloads = MakeButton(hwnd, kIdDownloads, L"Downloads", 0, ty, 82, 28, g_frame.fontUi);
            g_frame.btnAddons = MakeButton(hwnd, kIdAddons, L"Add-ons", 0, ty, 70, 28, g_frame.fontUi);
            g_frame.btnProfile = MakeButton(hwnd, kIdProfile, L"Profile", 0, ty, 70, 28, g_frame.fontUi);
            g_frame.btnThemes = MakeButton(hwnd, kIdThemes, L"Themes", 0, ty, 64, 28, g_frame.fontUi);
            g_frame.btnTools = MakeButton(hwnd, kIdTools, L"Tools", 0, ty, 52, 28, g_frame.fontUi);

            HICON ico = LoadToolbarIcon(L"downloads.ico");
            if (ico) SendMessageW(g_frame.btnDownloads, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(ico));
            ico = LoadToolbarIcon(L"addons.ico");
            if (ico) SendMessageW(g_frame.btnAddons, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(ico));
            ico = LoadToolbarIcon(L"profile.ico");
            if (ico) SendMessageW(g_frame.btnProfile, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(ico));
            ico = LoadToolbarIcon(L"themes.ico");
            if (ico) SendMessageW(g_frame.btnThemes, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(ico));

            g_frame.favorites = CreateWindowExW(0, L"STATIC", L" Favorites",
                WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP, 0, 0, 100, kFavoritesHeight,
                hwnd, NULL, GetModuleHandleW(NULL), NULL);
            SendMessageW(g_frame.favorites, WM_SETFONT, reinterpret_cast<WPARAM>(g_frame.fontUi), TRUE);
            for (int i = 0; i < g_frame.favoriteCount; ++i) {
                HWND b = MakeButton(hwnd, kIdFavStart + i, g_frame.favoritesNames[i].substr(0, 16),
                    0, 0, 110, 22, g_frame.fontUi);
                ShowWindow(b, SW_HIDE);
            }

            g_frame.status = CreateWindowExW(0, STATUSCLASSNAME, NULL,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 100, kStatusHeight,
                hwnd, NULL, GetModuleHandleW(NULL), NULL);
            int parts[3] = { 230, 600, -1 };
            SendMessageW(g_frame.status, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));
            SetStatusBarText(0, L"Internet  |  Protected Mode: On");
            UpdateStatus();
            return 0;
        }
        case WM_SIZE:
            Layout();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT cr = {0};
            GetClientRect(hwnd, &cr);
            HBRUSH bgBr = CreateSolidBrush(kChromeBg);
            FillRect(dc, &cr, bgBr);
            DeleteObject(bgBr);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id >= kIdFavStart && id < kIdFavStart + g_frame.favoriteCount && code == BN_CLICKED) {
                NavigateActive(g_frame.favoritesUrls[id - kIdFavStart]);
                return 0;
            }
            switch (id) {
                case kIdBack:
                    if (ActiveTab() && ActiveTab()->browser) HostGoBack(ActiveTab()->browser);
                    return 0;
                case kIdForward:
                    if (ActiveTab() && ActiveTab()->browser) HostGoForward(ActiveTab()->browser);
                    return 0;
                case kIdStop:
                    if (ActiveTab() && ActiveTab()->browser) HostStop(ActiveTab()->browser);
                    return 0;
                case kIdRefresh:
                    if (ActiveTab() && ActiveTab()->browser) HostReload(ActiveTab()->browser);
                    return 0;
                case kIdHome:
                    NavigateActive(L"https://www.msn.com/");
                    return 0;
                case kIdGo: {
                    wchar_t buf[4096] = {0};
                    GetWindowTextW(g_frame.address, buf, 4096);
                    NavigateActive(buf);
                    return 0;
                }
                case kIdTools: ShowToolsMenu(hwnd); return 0;
                case kIdDownloads: ierb::dialogs::ShowDownloadsDialog(hwnd); return 0;
                case kIdAddons: ierb::dialogs::ShowAddonsDialog(hwnd); return 0;
                case kIdProfile: ierb::dialogs::ShowProfileDialog(hwnd); return 0;
                case kIdThemes: ierb::dialogs::ShowThemesDialog(hwnd); return 0;
                default:
                    if (code == 0 || code == BN_CLICKED) HandleMenu(id);
                    return 0;
            }
        }
        case WM_KEYDOWN: {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wp == VK_F12 || (ctrl && shift && wp == 'I')) {
                if (ActiveTab() && ActiveTab()->browser) HostShowDevTools(ActiveTab()->browser, hwnd);
                return 0;
            }
            if (wp == VK_F5) {
                if (ActiveTab() && ActiveTab()->browser) HostReload(ActiveTab()->browser);
                return 0;
            }
            if (wp == VK_F11) { HandleMenu(kMenuFullScreen); return 0; }
            if (wp == VK_ESCAPE) {
                if (ActiveTab() && ActiveTab()->browser) HostStop(ActiveTab()->browser);
                return 0;
            }
            if (ctrl) {
                if (wp == 'T') { AddTab(L"about:blank"); return 0; }
                if (wp == 'W') { if (!g_frame.tabs.empty()) CloseTab(g_frame.active); return 0; }
                if (wp == 'N') { HandleMenu(kMenuNewWindow); return 0; }
                if (wp == 'O') { HandleMenu(kMenuOpen); return 0; }
                if (wp == 'J') { ierb::dialogs::ShowDownloadsDialog(hwnd); return 0; }
                if (wp == 'L' || wp == 'D') { SetFocus(g_frame.address); return 0; }
                if (wp == VK_OEM_PLUS || wp == VK_ADD) { HandleMenu(kMenuZoomIn); return 0; }
                if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) { HandleMenu(kMenuZoomOut); return 0; }
                if (wp == '0') { HandleMenu(kMenuZoomReset); return 0; }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        case WM_CLOSE:
            ierb::frame::OnFrameClosed();
            return 0;
        case WM_DESTROY:
            g_frame.hwnd = nullptr;
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

} // namespace

namespace ierb::frame {

HWND CreateFrame(int nCmdShow, const std::wstring& initialUrl) {
    WNDCLASSEXW tabClass = {0};
    tabClass.cbSize = sizeof(tabClass);
    tabClass.lpfnWndProc = TabStripWndProc;
    tabClass.hInstance = GetModuleHandleW(NULL);
    tabClass.lpszClassName = kTabStripClass;
    tabClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassExW(&tabClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL;

    WNDCLASSEXW frameClass = {0};
    frameClass.cbSize = sizeof(frameClass);
    frameClass.lpfnWndProc = FrameWndProc;
    frameClass.hInstance = GetModuleHandleW(NULL);
    frameClass.lpszClassName = kFrameClass;
    frameClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    frameClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassExW(&frameClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL;

    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, kFrameClass,
        L"IE Reborn (Internet Explorer)",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1100, 720,
        NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!hwnd) return NULL;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    AddTab(initialUrl, true);
    return hwnd;
}

void OnBrowserCreated(void* browser, const std::wstring& title) {
    if (!g_frame.hwnd) return;
    for (Tab& t : g_frame.tabs) {
        if (t.browser == browser) {
            t.title = title;
            break;
        }
    }
    UpdateTitle();
}

void OnTitleChanged(void* browser, const std::wstring& title) {
    if (!g_frame.hwnd) return;
    for (Tab& t : g_frame.tabs) {
        if (t.browser == browser) { t.title = title; break; }
    }
    UpdateTitle();
}

void OnLoadStateChanged(void* browser, bool isLoading, bool canGoBack, bool canGoForward) {
    if (!g_frame.hwnd) return;
    for (Tab& t : g_frame.tabs) {
        if (t.browser == browser) {
            t.loading = isLoading;
            t.canBack = canGoBack;
            t.canForward = canGoForward;
            break;
        }
    }
    UpdateTitle();
}

void OnBrowserClosed(void* browser) {
    if (!g_frame.hwnd) return;
    for (size_t i = 0; i < g_frame.tabs.size(); ++i) {
        if (g_frame.tabs[i].browser == browser) {
            if (g_frame.tabs[i].content) DestroyWindow(g_frame.tabs[i].content);
            g_frame.tabs.erase(g_frame.tabs.begin() + static_cast<ptrdiff_t>(i));
            break;
        }
    }
    if (g_frame.tabs.empty()) {
        PostMessageW(g_frame.hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (g_frame.active >= g_frame.tabs.size()) g_frame.active = g_frame.tabs.size() - 1;
    for (size_t i = 0; i < g_frame.tabs.size(); ++i)
        ShowWindow(g_frame.tabs[i].content, i == g_frame.active ? SW_SHOW : SW_HIDE);
    if (g_frame.tabs[g_frame.active].browser)
        HostSetActiveBrowser(g_frame.tabs[g_frame.active].browser);
    UpdateTitle();
}

void OnFrameClosed() {
    CefQuitMessageLoop();
}

} // namespace ierb::frame
