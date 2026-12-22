#include "ierb_dialogs.h"
#include "ierb_app.h"
#include "ierb_config.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <shlobj.h>
#include <shellapi.h>
#include <commdlg.h>

namespace ierb::dialogs {
namespace {

enum class Kind { Downloads, Addons, Profile, Themes };
constexpr int kList = 100;
constexpr int kButtonBase = 201;
constexpr int kMaxButtons = 8;

struct State {
    Kind kind;
    HWND hwnd;
    HWND list;
    HWND buttons[kMaxButtons];
    int buttonCount;
    std::vector<std::wstring> values;
    std::vector<unsigned int> ids;
    bool done;
};

DownloadController g_controller = nullptr;
bool g_classRegistered = false;

std::wstring JsonField(const std::wstring& line, const wchar_t* name) {
    std::wstring needle = L"\"" + std::wstring(name) + L"\":\"";
    size_t pos = line.find(needle);
    if (pos == std::wstring::npos) return L"";
    pos += needle.size();
    std::wstring out;
    while (pos < line.size() && line[pos] != L'"') {
        if (line[pos] == L'\\' && pos + 1 < line.size()) {
            ++pos;
            wchar_t ch = line[pos];
            if (ch == L'n') out += L'\n';
            else if (ch == L'r') out += L'\r';
            else if (ch == L't') out += L'\t';
            else out += ch;
        } else out += line[pos];
        ++pos;
    }
    return out;
}

unsigned int JsonId(const std::wstring& line) {
    size_t pos = line.find(L"\"id\":");
    if (pos == std::wstring::npos) return 0;
    pos += 5;
    return (unsigned int)wcstoul(line.c_str() + pos, nullptr, 10);
}

std::wstring ButtonCaption(Kind kind, int index) {
    switch (kind) {
        case Kind::Downloads:
            switch (index) {
                case 0: return L"Refresh";
                case 1: return L"Open file";
                case 2: return L"Show in folder";
                case 3: return L"Pause";
                case 4: return L"Resume";
                case 5: return L"Cancel";
                case 6: return L"Clear list";
                default: return L"Close";
            }
        case Kind::Addons:
            switch (index) {
                case 0: return L"Add folder...";
                case 1: return L"Add package...";
                case 2: return L"Remove";
                case 3: return L"Enable";
                case 4: return L"Open folder";
                default: return L"Close";
            }
        case Kind::Profile:
            return index == 0 ? L"Open profile folder" : L"Close";
        case Kind::Themes:
            switch (index) {
                case 0: return L"Classic IE11";
                case 1: return L"Light";
                case 2: return L"Dark";
                case 3: return L"Custom color";
                default: return L"Close";
            }
    }
    return L"Close";
}

int ButtonCount(Kind kind) {
    switch (kind) {
        case Kind::Downloads: return 8;
        case Kind::Addons: return 6;
        case Kind::Profile: return 2;
        case Kind::Themes: return 5;
    }
    return 1;
}

std::wstring WindowTitle(Kind kind) {
    switch (kind) {
        case Kind::Downloads: return L"Internet Explorer - Downloads";
        case Kind::Addons: return L"Internet Explorer - Manage Add-ons";
        case Kind::Profile: return L"Internet Explorer - Profile";
        case Kind::Themes: return L"Internet Explorer - Themes";
    }
    return L"Internet Explorer";
}

std::wstring SelectFolder(HWND owner) {
    OleInitialize(nullptr);
    wchar_t display[MAX_PATH] = {0};
    BROWSEINFOW bi = {0};
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Select an unpacked extension folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.pszDisplayName = display;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    std::wstring result;
    if (pidl) {
        wchar_t path[MAX_PATH] = {0};
        if (SHGetPathFromIDListW(pidl, path)) result = path;
        CoTaskMemFree(pidl);
    }
    OleUninitialize();
    return result;
}

// Lets the user pick a CRX package.
std::wstring SelectPackage(HWND owner) {
    wchar_t file[MAX_PATH] = {0};
    OPENFILENAMEW ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Extension packages (*.crx)\0*.crx\0All files (*.*)\0*.*\0\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select an extension package";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return L"";
    return file;
}

// Shows a message to the user.
void Report(HWND owner, const std::wstring& text, const wchar_t* title) {
    MessageBoxW(owner, text.c_str(), title, MB_OK | MB_ICONERROR);
}

void ReloadList(State* state) {
    if (!state || !state->list) return;
    SendMessageW(state->list, LB_RESETCONTENT, 0, 0);
    state->values.clear();
    state->ids.clear();

    if (state->kind == Kind::Downloads) {
        for (const auto& line : config::DownloadRecords()) {
            std::wstring name = JsonField(line, L"name");
            std::wstring stateText = JsonField(line, L"state");
            std::wstring path = JsonField(line, L"path");
            std::wstring percent = JsonField(line, L"percent");
            if (name.empty()) name = path;
            std::wstring text = name + L"  [" + stateText + L"]";
            if (!percent.empty()) text += L"  " + percent + L"%";
            SendMessageW(state->list, LB_ADDSTRING, 0, (LPARAM)text.c_str());
            state->values.push_back(path);
            state->ids.push_back(JsonId(line));
        }
    } else if (state->kind == Kind::Addons) {
        for (const auto& entry : app::Application::Instance().Extensions().All()) {
            std::wstring text = entry.name;
            if (!entry.version.empty()) {
                text += L" ";
                text += entry.version;
            }
            text += L"   ";
            text += entry.path;
            text += entry.enabled ? L"  [enabled]" : L"  [disabled]";
            SendMessageW(state->list, LB_ADDSTRING, 0, (LPARAM)text.c_str());
            state->values.push_back(entry.path);
        }
    } else if (state->kind == Kind::Profile) {
        wchar_t user[256] = {0};
        DWORD size = _countof(user);
        if (!GetUserNameW(user, &size)) wcscpy_s(user, L"(unknown)");
        std::wstring root = config::Root();
        std::wstring lines[] = {
            L"Browser profile: " + config::ReadValue(L"profile", L"Default"),
            L"Windows account: " + std::wstring(user),
            L"Profile data: " + root + L"\\Profiles",
            L"Microsoft account sign-in: not used by IE Reborn"
        };
        for (const auto& line : lines) {
            SendMessageW(state->list, LB_ADDSTRING, 0, (LPARAM)line.c_str());
            state->values.push_back(root);
        }
    } else if (state->kind == Kind::Themes) {
        const wchar_t* names[] = {L"Classic IE11 (default)", L"Light", L"Dark", L"Custom accent color"};
        const wchar_t* keys[] = {L"classic", L"light", L"dark", L"custom"};
        std::wstring active = config::ReadValue(L"theme", L"classic");
        for (int i = 0; i < 4; ++i) {
            std::wstring text = names[i];
            if (active == keys[i]) text += L"  (active)";
            SendMessageW(state->list, LB_ADDSTRING, 0, (LPARAM)text.c_str());
            state->values.push_back(keys[i]);
        }
    }
}

int SelectedIndex(State* state) {
    return (int)SendMessageW(state->list, LB_GETCURSEL, 0, 0);
}

// The caption of the button that enables or disables the selected
// extension.  It follows the selection, because the button toggles the
// extension that is selected.
void UpdateToggleCaption(State* state) {
    if (!state || state->kind != Kind::Addons || state->buttonCount < 4) return;
    const int selected = SelectedIndex(state);
    bool enabled = false;
    if (selected >= 0 && selected < (int)state->values.size()) {
        for (const auto& entry : app::Application::Instance().Extensions().All()) {
            if (entry.path == state->values[selected]) { enabled = entry.enabled; break; }
        }
    }
    const std::wstring caption = enabled ? L"Disable" : L"Enable";
    SetWindowTextW(state->buttons[3], caption.c_str());
}

void HandleButton(State* state, int index) {
    if (!state) return;
    int selected = SelectedIndex(state);
    std::wstring value = selected >= 0 && selected < (int)state->values.size()
        ? state->values[selected] : L"";
    unsigned int id = selected >= 0 && selected < (int)state->ids.size()
        ? state->ids[selected] : 0;

    if (state->kind == Kind::Downloads) {
        if (index == 0) { /* Refresh */ }
        else if (index == 1 && !value.empty()) ShellExecuteW(state->hwnd, L"open", value.c_str(), NULL, NULL, SW_SHOWNORMAL);
        else if (index == 2 && !value.empty()) ShellExecuteW(state->hwnd, L"open", L"explorer.exe", (L"/select,\"" + value + L"\"").c_str(), NULL, SW_SHOWNORMAL);
        else if (index >= 3 && index <= 5 && id && g_controller) {
            const wchar_t* action = index == 3 ? L"pause" : index == 4 ? L"resume" : L"cancel";
            g_controller(id, action);
        }
        else if (index == 6) config::ClearDownloadRecords();
        else if (index == 7) { DestroyWindow(state->hwnd); return; }
    } else if (state->kind == Kind::Addons) {
        if (index == 0) {
            // An unpacked extension: the folder is added as it is.
            std::wstring folder = SelectFolder(state->hwnd);
            if (!folder.empty() && app::Application::Instance().AddExtension(folder)) {
                config::SaveExtensionRecords(app::Application::Instance().ExtensionRecords());
            }
        } else if (index == 1) {
            // A package: it is unpacked first, so that the engine can load
            // the extension.
            std::wstring package = SelectPackage(state->hwnd);
            if (package.empty()) return;
            std::wstring error;
            if (!app::Application::Instance().AddCrxExtension(
                    package, config::Root() + L"\\Extensions", &error)) {
                Report(state->hwnd, error.empty() ? L"The package could not be installed."
                                                 : error,
                       L"Internet Explorer - Manage Add-ons");
                return;
            }
            config::SaveExtensionRecords(app::Application::Instance().ExtensionRecords());
        } else if (index == 2 && !value.empty()) {
            app::Application::Instance().RemoveExtension(value);
            config::SaveExtensionRecords(app::Application::Instance().ExtensionRecords());
        } else if (index == 3 && !value.empty()) {
            // The button toggles the extension: an enabled extension is
            // disabled and a disabled one is enabled.
            bool enabled = false;
            for (const auto& entry : app::Application::Instance().Extensions().All()) {
                if (entry.path == value) { enabled = entry.enabled; break; }
            }
            app::Application::Instance().SetExtensionEnabled(value, !enabled);
            config::SaveExtensionRecords(app::Application::Instance().ExtensionRecords());
        } else if (index == 4 && !value.empty()) {
            // The extension is opened in the file manager.
            std::wstring target = value;
            if (target.size() > 4) {
                const wchar_t tail = target[target.size() - 1];
                if (tail == L'\\' || tail == L'/') target.erase(target.size() - 1);
            }
            ShellExecuteW(state->hwnd, L"open", target.c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (index == 5) {
            DestroyWindow(state->hwnd);
            return;
        }
    } else if (state->kind == Kind::Profile) {
        if (index == 0) ShellExecuteW(state->hwnd, L"open", (config::Root() + L"\\Profiles").c_str(), NULL, NULL, SW_SHOWNORMAL);
        else { DestroyWindow(state->hwnd); return; }
    } else if (state->kind == Kind::Themes) {
        if (index == 4) { DestroyWindow(state->hwnd); return; }
        std::wstring key = index == 0 ? L"classic" : index == 1 ? L"light" : index == 2 ? L"dark" : L"custom";
        if (index == 3) {
            CHOOSECOLORW cc = {0};
            cc.lStructSize = sizeof(cc);
            cc.hwndOwner = state->hwnd;
            static COLORREF customColors[16] = {0};
            cc.lpCustColors = customColors;
            cc.Flags = CC_FULLOPEN | CC_RGBINIT;
            if (!ChooseColorW(&cc)) return;
            wchar_t accent[16];
            swprintf_s(accent, L"%02X%02X%02X", GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
            config::WriteValue(L"accent", accent);
        }
        config::WriteValue(L"theme", key);
    }
    ReloadList(state);
    UpdateToggleCaption(state);
}

LRESULT CALLBACK DialogWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    State* state = reinterpret_cast<State*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    if (msg == WM_CREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCT*>(lp);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return 0;
    }
    if (!state) return DefWindowProcW(hwnd, msg, wp, lp);

    if (msg == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id == kList && HIWORD(wp) == LBN_DBLCLK) {
            HandleButton(state, state->kind == Kind::Downloads ? 1 : state->kind == Kind::Addons ? 4 : 0);
            return 0;
        }
        if (id == kList && HIWORD(wp) == LBN_SELCHANGE) {
            UpdateToggleCaption(state);
            return 0;
        }
        if (id >= kButtonBase && id < kButtonBase + state->buttonCount) {
            HandleButton(state, id - kButtonBase);
            return 0;
        }
    } else if (msg == WM_DESTROY) {
        state->done = true;
    } else if (msg == WM_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Show(Kind kind, HWND owner) {
    if (!g_classRegistered) {
        WNDCLASSEXW wc = {0};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = DialogWndProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"IERebornClassicDialog";
        if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) g_classRegistered = true;
    }

    config::EnsureDirectories();
    State state;
    state.kind = kind;
    state.buttonCount = ButtonCount(kind);
    state.done = false;

    RECT ownerRect = {0, 0, 0, 0};
    if (owner && IsWindow(owner)) GetWindowRect(owner, &ownerRect);
    // The add-on manager is taller, because it explains that the changes
    // are loaded with the next start.
    int width = 520, height = kind == Kind::Addons ? 360 : 330;
    int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
    int y = ownerRect.top + (ownerRect.top == 0 ? 80 : (ownerRect.bottom - ownerRect.top - height) / 2);
    if (x < 0) x = 0;
    if (y < 0) y = 0;

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"IERebornClassicDialog",
        WindowTitle(kind).c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
        x, y, width, height, NULL, NULL, GetModuleHandleW(NULL), &state);
    if (!hwnd) return;
    state.hwnd = hwnd;

    state.list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL,
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        12, 12, width - 36, 220, hwnd, (HMENU)(intptr_t)kList, GetModuleHandleW(NULL), NULL);

    int buttonWidth = 78;
    int gap = 8;
    for (int i = 0; i < state.buttonCount; ++i) {
        int row = i < 4 ? 0 : 1;
        int col = i < 4 ? i : i - 4;
        int perRow = i < 4 ? std::min(4, state.buttonCount) : state.buttonCount - 4;
        int rowTotal = perRow * buttonWidth + (perRow - 1) * gap;
        int rowStart = (width - rowTotal) / 2;
        state.buttons[i] = CreateWindowExW(0, L"BUTTON", ButtonCaption(kind, i).c_str(),
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            rowStart + col * (buttonWidth + gap), 245 + row * 34, buttonWidth, 26,
            hwnd, (HMENU)(intptr_t)(kButtonBase + i), GetModuleHandleW(NULL), NULL);
    }

    ReloadList(&state);
    if (kind == Kind::Addons) {
        CreateWindowExW(0, L"STATIC",
            L"The extensions are loaded the next time IE Reborn starts.",
            WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 318, width - 36, 18,
            hwnd, NULL, GetModuleHandleW(NULL), NULL);
        UpdateToggleCaption(&state);
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    bool ownerEnabled = owner && IsWindow(owner) && IsWindowEnabled(owner);
    if (ownerEnabled) EnableWindow(owner, FALSE);

    MSG msg = {0};
    while (!state.done && GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (ownerEnabled && IsWindow(owner)) EnableWindow(owner, TRUE);
}

} // namespace

void SetDownloadController(DownloadController controller) { g_controller = controller; }
void ShowDownloadsDialog(HWND owner) { Show(Kind::Downloads, owner); }
void ShowAddonsDialog(HWND owner) { Show(Kind::Addons, owner); }
void ShowProfileDialog(HWND owner) { Show(Kind::Profile, owner); }
void ShowThemesDialog(HWND owner) { Show(Kind::Themes, owner); }

} // namespace ierb::dialogs
