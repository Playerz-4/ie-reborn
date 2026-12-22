#include "ierb_frame.h"
#include "ierb_app.h"
#include "ierb_config.h"
#include "ierb_dialogs.h"
#include "ierb_host.h"
#include <algorithm>
#include <commctrl.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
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
const int kIdAutoClose = 4000;
const int kIdCommandPoll = 4001;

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
    bool showFavorites = true;
    bool showStatus = true;
    bool fullScreen = false;
    int zoomPercent = 100;
    std::wstring statusText = L"Done";
};

FrameState g_frame;

// The automation channel is off by default.  The proof of concept turns it
// on so that a test can drive the browser from outside the process.
bool g_automation = false;
std::wstring g_commandFile;
uint64_t g_lastCommand = 0;

// The application layer owns the tab model, the navigation rules, the
// favourites, the themes and the observable session state.  The frame is the
// native Win32 view on top of it; it never talks to Chromium directly.
ierb::app::Application& g_app = ierb::app::Application::Instance();

// Converts an RGB triple of the active theme into a Win32 colour.
COLORREF ThemeColor(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

const ierb::app::Tab* ActiveTab() {
    return g_app.Active();
}

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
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
    const ierb::app::Tab* t = ActiveTab();
    if (t) {
        SetStatusBarText(1, t->loading ? L"Loading..." : g_frame.statusText);
    }
    // The right hand pane states the engine and, when the page was loaded
    // over a plain HTTP connection, that the connection is not encrypted.
    std::wstring zoom = L"Chromium (Blink/V8)  |  " +
                        std::to_wstring(g_frame.zoomPercent) + L"%";
    if (t && t->insecure) zoom += L"  |  Not secure";
    SetStatusBarText(2, zoom);
}

void UpdateTitle() {
    if (!g_frame.hwnd) return;
    const ierb::app::Tab* t = ActiveTab();
    std::wstring title = (t && !t->title.empty()) ? t->title : L"New Tab";
    SetWindowTextW(g_frame.hwnd, (title + L" - IE Reborn (Internet Explorer)").c_str());
    // The address bar is only refreshed while the user is not typing in it.
    if (g_frame.address && GetFocus() != g_frame.address) {
        SetWindowTextW(g_frame.address, t ? t->url.c_str() : L"");
    }
    EnableWindow(g_frame.btnBack, (t && t->can_go_back) ? TRUE : FALSE);
    EnableWindow(g_frame.btnForward, (t && t->can_go_forward) ? TRUE : FALSE);
    EnableWindow(g_frame.btnStop, (t && t->loading) ? TRUE : FALSE);
    EnableWindow(g_frame.btnRefresh, (t && t->loading) ? FALSE : TRUE);
    UpdateStatus();
    InvalidateRect(g_frame.tabStrip, NULL, TRUE);
    // Publish the observable state so that a test can verify what the
    // browser really did.
    g_app.PublishSession(nullptr);
}

struct TabGeometry {
    std::vector<RECT> tabs;
    std::vector<RECT> closeButtons;
    RECT newTab;
};

TabGeometry GetTabGeometry(int width) {
    TabGeometry geo;
    size_t count = g_app.Tabs().size();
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
    if (!ActiveTab()) return;
    g_app.NavigateActive(raw);
    UpdateTitle();
    SetFocus(g_frame.address);
}

void AddTab(const std::wstring& url, bool select = true) {
    if (g_app.Tabs().size() >= 16) return;
    RECT rc = {0, 0, 800, 600};
    if (g_frame.hwnd) {
        RECT cr = {0};
        GetClientRect(g_frame.hwnd, &cr);
        int contentTop = (g_frame.showFavorites ? kFavoritesHeight : 0) +
                         (g_frame.showStatus ? kStatusHeight : 0);
        rc.right = std::max<LONG>(800, cr.right);
        rc.bottom = std::max<LONG>(600, cr.bottom - contentTop);
    }
    HWND view = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD | WS_CLIPCHILDREN,
        0, 0, rc.right, rc.bottom, g_frame.hwnd, NULL, GetModuleHandleW(NULL), NULL);
    if (!view) return;

    // The application layer creates the engine tab and owns the tab state.
    const int id = g_app.AddTab(url, reinterpret_cast<uintptr_t>(view), select);
    if (id < 0) {
        DestroyWindow(view);
        return;
    }
    ierb::app::Tab* tab = g_app.Find(id);
    if (tab && tab->handle) {
        ierb::frame::OnBrowserCreated(tab->handle, L"New Tab");
    }
    if (select) {
        if (tab && tab->handle) HostSetActiveBrowser(tab->handle);
        ShowWindow(view, SW_SHOW);
        UpdateTitle();
    } else {
        ShowWindow(view, SW_HIDE);
    }
}

void SelectTab(size_t index) {
    if (index >= g_app.Tabs().size()) return;
    const int id = g_app.IdAt(index);
    const ierb::app::Tab* previous = ActiveTab();
    if (previous && previous->view) {
        ShowWindow(reinterpret_cast<HWND>(previous->view), SW_HIDE);
    }
    g_app.SelectTab(id);
    const ierb::app::Tab* tab = g_app.Find(id);
    if (!tab) return;
    if (tab->view) ShowWindow(reinterpret_cast<HWND>(tab->view), SW_SHOW);
    if (tab->handle) HostSetActiveBrowser(tab->handle);
    UpdateTitle();
}

void CloseTab(size_t index) {
    if (index >= g_app.Tabs().size()) return;
    const int id = g_app.IdAt(index);
    // The application layer asks the engine to close the tab.  The tab and
    // its native view disappear when the engine confirms the close.
    g_app.CloseTab(id);
    UpdateTitle();
}

// The navigation commands.  The tool bar buttons and the automation channel
// run exactly the same code, so a test that drives the commands verifies the
// buttons as well.
void DoBack() {
    const ierb::app::Tab* t = ActiveTab();
    if (t && t->handle) HostGoBack(t->handle);
}

void DoForward() {
    const ierb::app::Tab* t = ActiveTab();
    if (t && t->handle) HostGoForward(t->handle);
}

void DoStop() {
    const ierb::app::Tab* t = ActiveTab();
    if (t && t->handle) HostStop(t->handle);
}

// Runs one automation command.  The proof of concept drives the browser
// through this function, no matter which channel the command arrived on.
void ExecuteAutomationCommand(const std::wstring& command, const std::wstring& argument);

// Reads the command file and runs the command it carries.
//
// The file holds three lines: a sequence number, the command and its
// argument.  The sequence number makes sure that a command is run exactly
// once, even when the file is read while it is being written.
//
// The file is the second automation channel.  The window message needs the
// data of the sender to be copied into the receiver, which only works
// between processes of the same session; the file works everywhere.
void PollCommandFile() {
    if (g_commandFile.empty()) return;

    HANDLE file = CreateFileW(g_commandFile.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;

    char buffer[8192];
    DWORD read = 0;
    const BOOL ok = ReadFile(file, buffer, sizeof(buffer) - 1, &read, NULL);
    CloseHandle(file);
    if (!ok || read == 0) return;

    std::string text(buffer, read);
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    if (lines.size() < 2) return;

    const std::string sequenceText = lines[0];
    if (sequenceText.empty() ||
        sequenceText.find_first_not_of("0123456789") != std::string::npos) {
        return;
    }
    const uint64_t sequence = std::strtoull(sequenceText.c_str(), nullptr, 10);
    if (sequence <= g_lastCommand) return;

    const std::string command = lines[1];
    // The file may be read while it is being written.  A command without a
    // name is not a command, and it must not consume the sequence number.
    if (command.empty()) return;
    g_lastCommand = sequence;

    std::string argument = lines.size() > 2 ? lines[2] : std::string();
    while (!argument.empty() && (argument.back() == '\r' || argument.back() == '\n')) {
        argument.pop_back();
    }
    TraceEngine(L"command file command=" + ierb::ToWString(command) +
                L" argument=" + ierb::ToWString(argument));
    ExecuteAutomationCommand(ierb::ToWString(command), ierb::ToWString(argument));
}

void DoReload() {
    const ierb::app::Tab* t = ActiveTab();
    if (t && t->handle) HostReload(t->handle);
}

void ExecuteAutomationCommand(const std::wstring& command, const std::wstring& argument) {
    if (command == L"navigate") {
        NavigateActive(argument);
    } else if (command == L"newtab") {
        AddTab(argument, true);
    } else if (command == L"back") {
        DoBack();
    } else if (command == L"forward") {
        DoForward();
    } else if (command == L"stop") {
        DoStop();
    } else if (command == L"reload") {
        DoReload();
    } else if (command.compare(0, 6, L"select") == 0) {
        const int index = static_cast<int>(wcstol(argument.c_str(), nullptr, 10));
        if (index >= 0) SelectTab(static_cast<size_t>(index));
    } else if (command == L"devtools") {
        const ierb::app::Tab* t = ActiveTab();
        if (t && t->handle) HostShowDevTools(t->handle, g_frame.hwnd);
    }
}

void LoadFavorites() {
    g_app.ClearFavorites();
    wchar_t profile[MAX_PATH] = {0};
    if (!SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, profile))) return;
    std::wstring root = std::wstring(profile) + L"\\Favorites";
    WIN32_FIND_DATAW fd = {0};
    HANDLE h = FindFirstFileW((root + L"\\*.url").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (g_app.Favorites().size() >= static_cast<size_t>(kIdFavMax)) break;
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
            g_app.AddFavorite(name, url);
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
        for (size_t i = 0; i < g_app.Favorites().size(); ++i) {
            HWND b = GetDlgItem(g_frame.hwnd, kIdFavStart + static_cast<int>(i));
            if (b) {
                ShowWindow(b, SW_SHOW);
                MoveWindow(b, fx, y + 3, 110, 22, TRUE);
                fx += 114;
            }
        }
        y += kFavoritesHeight;
    } else {
        ShowWindow(g_frame.favorites, SW_HIDE);
        for (size_t i = 0; i < g_app.Favorites().size(); ++i) {
            HWND b = GetDlgItem(g_frame.hwnd, kIdFavStart + static_cast<int>(i));
            if (b) ShowWindow(b, SW_HIDE);
        }
    }

    int statusH = g_frame.showStatus ? kStatusHeight : 0;
    if (g_frame.status) {
        ShowWindow(g_frame.status, g_frame.showStatus ? SW_SHOW : SW_HIDE);
        if (g_frame.showStatus) MoveWindow(g_frame.status, 0, height - statusH, width, statusH, TRUE);
    }

    int contentH = std::max(1, height - y - statusH);
    for (const ierb::app::Tab& t : g_app.Tabs()) {
        if (t.view) MoveWindow(reinterpret_cast<HWND>(t.view), 0, y, width, contentH, TRUE);
        if (t.handle) HostResize(t.handle, width, contentH);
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
    for (size_t i = 0; i < g_app.Favorites().size() &&
                       kMenuFavStart + static_cast<int>(i) < kMenuFavMax; ++i) {
        AppendMenuW(fav, MF_STRING, kMenuFavStart + static_cast<int>(i),
                    g_app.Favorites()[i].name.c_str());
    }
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
    const ierb::app::Tab* t = ActiveTab();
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
            if (t && t->handle) HostCommand(t->handle, id == kMenuSaveAs ? L"saveas" : L"print");
            break;
        case kMenuCloseTab:
            if (!g_app.Tabs().empty()) CloseTab(static_cast<size_t>(g_app.ActiveIndex()));
            break;
        case kMenuExit:
            PostMessageW(g_frame.hwnd, WM_CLOSE, 0, 0);
            break;
        case kMenuCopy:
            if (t && t->handle) HostCommand(t->handle, L"copy");
            break;
        case kMenuSelectAll:
            if (t && t->handle) HostCommand(t->handle, L"selectall");
            break;
        case kMenuStop:
            if (t && t->handle) HostStop(t->handle);
            break;
        case kMenuRefresh:
            if (t && t->handle) HostReload(t->handle);
            break;
        case kMenuZoomIn:
            if (t && t->handle) { HostZoom(t->handle, +1); g_frame.zoomPercent += 10; UpdateStatus(); }
            break;
        case kMenuZoomOut:
            if (t && t->handle) { HostZoom(t->handle, -1); g_frame.zoomPercent -= 10; UpdateStatus(); }
            break;
        case kMenuZoomReset:
            if (t && t->handle) { HostZoom(t->handle, 0); g_frame.zoomPercent = 100; UpdateStatus(); }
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
            if (t && t->handle) HostShowDevTools(t->handle, g_frame.hwnd);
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
            if (id >= kMenuFavStart &&
                id < kMenuFavStart + static_cast<int>(g_app.Favorites().size())) {
                NavigateActive(g_app.Favorites()[static_cast<size_t>(id - kMenuFavStart)].url);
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
        const ierb::theme::Theme& theme = g_app.Theme();
        HBRUSH bgBr = CreateSolidBrush(ThemeColor(theme.tab_background));
        FillRect(dc, &cr, bgBr);
        DeleteObject(bgBr);
        TabGeometry geo = GetTabGeometry(cr.right);
        for (size_t i = 0; i < geo.tabs.size(); ++i) {
            const RECT& r = geo.tabs[i];
            bool active = (static_cast<int>(i) == g_app.ActiveIndex());
            HBRUSH br = CreateSolidBrush(active ? ThemeColor(theme.tab_active_background)
                                                : ThemeColor(theme.tab_background));
            FillRect(dc, &r, br);
            DeleteObject(br);
            if (active) {
                HPEN pen = CreatePen(PS_SOLID, 2, ThemeColor(theme.accent));
                HPEN old = reinterpret_cast<HPEN>(SelectObject(dc, pen));
                MoveToEx(dc, r.left + 1, r.top + 1, NULL);
                LineTo(dc, r.right - 1, r.top + 1);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            std::wstring title = i < g_app.Tabs().size() ? g_app.Tabs()[i].title : L"New Tab";
            if (title.size() > 22) title = title.substr(0, 21) + L"\u2026";
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, ThemeColor(theme.text));
            RECT textRect = { r.left + 8, r.top + 4, geo.closeButtons[i].left - 4, r.bottom - 2 };
            DrawTextW(dc, title.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            DrawTextW(dc, L"\u00d7", 1, &geo.closeButtons[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        HBRUSH plusBr = CreateSolidBrush(RGB(226, 237, 248));
        FillRect(dc, &geo.newTab, plusBr);
        DeleteObject(plusBr);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, ThemeColor(theme.accent));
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
            for (size_t i = 0; i < g_app.Favorites().size(); ++i) {
                const std::wstring& label = g_app.Favorites()[i].name;
                HWND b = MakeButton(hwnd, kIdFavStart + static_cast<int>(i),
                    label.substr(0, 16), 0, 0, 110, 22, g_frame.fontUi);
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
        case WM_COPYDATA: {
            // The automation channel.  It is only open when the proof of
            // concept mode asked for it.
            if (!g_automation) return 0;
            auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lp);
            // The native structure is { ULONG_PTR dwData; DWORD cbData;
            // PVOID lpData; }.  The command id is a pointer sized value,
            // so the field has to be read as one.
            const uint64_t id = cds ? static_cast<uint64_t>(cds->dwData) : 0;
            const uint32_t size = cds ? cds->cbData : 0;
            TraceEngine(std::wstring(L"WM_COPYDATA dwData=") + std::to_wstring(id) +
                        L" cbData=" + std::to_wstring(size) +
                        L" automation=1");
            if (!cds || !cds->lpData || size == 0 || size > 4096) return 1;
            // The payload is UTF-8 text with a terminating zero.
            char buffer[4097] = {0};
            memcpy(buffer, cds->lpData, size);
            const std::wstring text = ierb::ToWString(std::string(buffer));
            TraceEngine(L"WM_COPYDATA text=" + text);
            if (id == static_cast<uint64_t>(ierb::IERB_NAVIGATE)) {
                ExecuteAutomationCommand(L"navigate", text);
            } else if (id == static_cast<uint64_t>(ierb::IERB_NEWTAB)) {
                ExecuteAutomationCommand(L"newtab", text);
            } else if (id == static_cast<uint64_t>(ierb::IERB_COMMAND)) {
                if (text.compare(0, 7, L"select:") == 0) {
                    ExecuteAutomationCommand(L"select", text.substr(7));
                } else {
                    ExecuteAutomationCommand(text, L"");
                }
            }
            return 1;
        }
        case WM_SIZE:
            Layout();
            return 0;
        case WM_TIMER:
            if (wp == kIdAutoClose) {
                KillTimer(hwnd, kIdAutoClose);
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            if (wp == kIdCommandPoll) {
                PollCommandFile();
                return 0;
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT cr = {0};
            GetClientRect(hwnd, &cr);
            HBRUSH bgBr = CreateSolidBrush(ThemeColor(g_app.Theme().chrome_background));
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
            if (id >= kIdFavStart &&
                id < kIdFavStart + static_cast<int>(g_app.Favorites().size()) &&
                code == BN_CLICKED) {
                NavigateActive(g_app.Favorites()[static_cast<size_t>(id - kIdFavStart)].url);
                return 0;
            }
            switch (id) {
                case kIdBack:
                    DoBack();
                    return 0;
                case kIdForward:
                    DoForward();
                    return 0;
                case kIdStop:
                    DoStop();
                    return 0;
                case kIdRefresh:
                    DoReload();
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
                if (ActiveTab() && ActiveTab()->handle) HostShowDevTools(ActiveTab()->handle, hwnd);
                return 0;
            }
            if (wp == VK_F5) {
                DoReload();
                return 0;
            }
            if (wp == VK_F11) { HandleMenu(kMenuFullScreen); return 0; }
            if (wp == VK_ESCAPE) {
                DoStop();
                return 0;
            }
            if (ctrl) {
                if (wp == 'T') { AddTab(L"about:blank"); return 0; }
                if (wp == 'W') {
                    if (!g_app.Tabs().empty()) CloseTab(static_cast<size_t>(g_app.ActiveIndex()));
                    return 0;
                }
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

void EnableAutomation(bool enabled) {
    g_automation = enabled;
}

// Sets the file the automation commands are read from.  The frame polls the
// file, so a test can drive the browser without sending a window message.
void SetCommandFile(const std::wstring& path) {
    g_commandFile = path;
}

HWND CreateFrame(int nCmdShow, const std::wstring& initialUrl, int autoCloseSeconds) {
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

    // Publish the window handle so that a test can find the IE11-style
    // frame without guessing its class or its title.
    g_app.SetFrameHandle(reinterpret_cast<uintptr_t>(hwnd));

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    AddTab(initialUrl, true);

    // Publish the initial state so that a reader of the session file always
    // finds a valid document, even before the first navigation finished.
    g_app.PublishSession(nullptr);

    if (autoCloseSeconds > 0) {
        SetTimer(hwnd, kIdAutoClose, static_cast<UINT>(autoCloseSeconds) * 1000, NULL);
    }
    if (!g_commandFile.empty()) {
        SetTimer(hwnd, kIdCommandPoll, 200, NULL);
    }
    if (g_automation) {
        // The automation channel carries data between processes.  Windows
        // blocks such messages from a process of a lower integrity level, so
        // the frame allows them explicitly.  Without this the message is
        // refused before it reaches the window procedure.
        if (!ChangeWindowMessageFilterEx(hwnd, WM_COPYDATA, MSGFLT_ALLOW, NULL)) {
            TraceEngine(L"the window message filter could not be opened");
        }
    }
    return hwnd;
}

void OnBrowserCreated(uintptr_t browser, const std::wstring& title) {
    if (!g_frame.hwnd) return;
    ierb::app::Application::Instance().OnBrowserCreated(browser, title);
    UpdateTitle();
}

void OnTitleChanged(uintptr_t browser, const std::wstring& title) {
    if (!g_frame.hwnd) return;
    ierb::app::Application::Instance().OnTitleChanged(browser, title);
    UpdateTitle();
}

void OnLoadStateChanged(uintptr_t browser, bool isLoading, bool canGoBack, bool canGoForward) {
    if (!g_frame.hwnd) return;
    ierb::app::Application::Instance().OnLoadStateChanged(
        browser, isLoading, canGoBack, canGoForward);
    UpdateTitle();
}

void OnLoadEnd(uintptr_t browser, const std::wstring& url) {
    if (!g_frame.hwnd) return;
    ierb::app::Application::Instance().OnLoadEnd(browser, url);
    UpdateTitle();
}

void OnBrowserClosed(uintptr_t browser) {
    if (!g_frame.hwnd) return;
    // The application layer owns the tab; the frame owns the native view.
    ierb::app::Tab* tab = g_app.FindByHandle(browser);
    if (tab && tab->view) {
        DestroyWindow(reinterpret_cast<HWND>(tab->view));
    }
    g_app.RemoveByHandle(browser);
    if (g_app.Tabs().empty()) {
        PostMessageW(g_frame.hwnd, WM_CLOSE, 0, 0);
        return;
    }
    for (size_t i = 0; i < g_app.Tabs().size(); ++i) {
        const ierb::app::Tab& t = g_app.Tabs()[i];
        if (t.view) {
            ShowWindow(reinterpret_cast<HWND>(t.view),
                       static_cast<int>(i) == g_app.ActiveIndex() ? SW_SHOW : SW_HIDE);
        }
    }
    const ierb::app::Tab* active = g_app.Active();
    if (active && active->handle) HostSetActiveBrowser(active->handle);
    UpdateTitle();
}

void OnFrameClosed() {
    // The state is published one last time, so that a reader can tell a
    // browser that stopped from a browser that never started.
    g_app.Close();
    CefQuitMessageLoop();
}

} // namespace ierb::frame
