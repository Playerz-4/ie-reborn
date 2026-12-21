#include "ierb_command.h"
#include <vector>

template <int CommandId, const CLSID* CommandClsid>
STDMETHODIMP CIERebornCommandBase<CommandId, CommandClsid>::QueryStatus(
    const GUID*, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT*) {
    if (!prgCmds) return E_POINTER;
    for (ULONG i = 0; i < cCmds; ++i) {
        prgCmds[i].cmdf = OLECMDF_SUPPORTED | OLECMDF_ENABLED;
    }
    return S_OK;
}

template <int CommandId, const CLSID* CommandClsid>
HWND CIERebornCommandBase<CommandId, CommandClsid>::FindContainer(HWND parent) {
    if (!parent) return NULL;
    HWND found = FindWindowExW(parent, NULL, ierb::kContainerClass, NULL);
    if (found) return found;
    HWND child = NULL;
    while ((child = FindWindowExW(parent, child, NULL, NULL)) != NULL) {
        found = FindContainer(child);
        if (found) return found;
    }
    return NULL;
}

template <int CommandId, const CLSID* CommandClsid>
HWND CIERebornCommandBase<CommandId, CommandClsid>::FindActiveContainer() {
    HWND ie = FindWindowW(L"IEFrame", NULL);
    if (!ie) ie = GetForegroundWindow();
    HWND container = FindContainer(ie);
    if (!container) {
        HWND foreground = GetForegroundWindow();
        if (foreground != ie) container = FindContainer(foreground);
    }
    return container;
}

template <int CommandId, const CLSID* CommandClsid>
STDMETHODIMP CIERebornCommandBase<CommandId, CommandClsid>::Exec(
    const GUID*, DWORD, DWORD, VARIANT*, VARIANT*) {
    HWND container = FindActiveContainer();
    if (!container) return S_OK;

    std::wstring command;
    switch (CommandId) {
        case IEREBORN_CMD_DOWNLOADS: command = L"downloads"; break;
        case IEREBORN_CMD_ADDONS:    command = L"addons"; break;
        case IEREBORN_CMD_PROFILE:   command = L"profile"; break;
        case IEREBORN_CMD_THEMES:    command = L"themes"; break;
        default: return S_OK;
    }
    ierb::SendText(container, ierb::IERB_COMMAND, command);
    return S_OK;
}

template class CIERebornCommandBase<IEREBORN_CMD_DOWNLOADS, &CLSID_IERebornDownloadsButton>;
template class CIERebornCommandBase<IEREBORN_CMD_ADDONS,    &CLSID_IERebornAddonsButton>;
template class CIERebornCommandBase<IEREBORN_CMD_PROFILE,   &CLSID_IERebornProfileButton>;
template class CIERebornCommandBase<IEREBORN_CMD_THEMES,    &CLSID_IERebornThemesButton>;
