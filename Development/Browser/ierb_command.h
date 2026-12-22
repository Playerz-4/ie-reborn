#pragma once
#include "ierb_atl.h"
#include <exdisp.h>
#include <shlguid.h>
#include <oleidl.h>
#include <string>
#include "ierb_common.h"
#include "ierb_guids.h"

// IE toolbar/menu button command objects. Each button has its own CLSID because
// IE calls IOleCommandTarget::Exec with the same command id for every button.
template <int CommandId, const CLSID* CommandClsid>
class ATL_NO_VTABLE CIERebornCommandBase :
    public CComObjectRootEx<CComSingleThreadModel>,
    public CComCoClass<CIERebornCommandBase<CommandId, CommandClsid>, CommandClsid>,
    public IObjectWithSiteImpl<CIERebornCommandBase<CommandId, CommandClsid>>,
    public IOleCommandTarget
{
public:
    DECLARE_NO_REGISTRY()
    DECLARE_NOT_AGGREGATABLE(CIERebornCommandBase)

    BEGIN_COM_MAP(CIERebornCommandBase)
        COM_INTERFACE_ENTRY(IObjectWithSite)
        COM_INTERFACE_ENTRY(IOleCommandTarget)
    END_COM_MAP()

    STDMETHOD(QueryStatus)(const GUID*, ULONG cCmds, OLECMD prgCmds[], OLECMDTEXT*);
    STDMETHOD(Exec)(const GUID*, DWORD, DWORD, VARIANT*, VARIANT*);

private:
    static HWND FindContainer(HWND parent);
    static HWND FindActiveContainer();
};

using CDownloadsCommand = CIERebornCommandBase<IEREBORN_CMD_DOWNLOADS, &CLSID_IERebornDownloadsButton>;
using CAddonsCommand    = CIERebornCommandBase<IEREBORN_CMD_ADDONS,    &CLSID_IERebornAddonsButton>;
using CProfileCommand   = CIERebornCommandBase<IEREBORN_CMD_PROFILE,   &CLSID_IERebornProfileButton>;
using CThemesCommand    = CIERebornCommandBase<IEREBORN_CMD_THEMES,    &CLSID_IERebornThemesButton>;

OBJECT_ENTRY_AUTO(CLSID_IERebornDownloadsButton, CDownloadsCommand)
OBJECT_ENTRY_AUTO(CLSID_IERebornAddonsButton,    CAddonsCommand)
OBJECT_ENTRY_AUTO(CLSID_IERebornProfileButton,   CProfileCommand)
OBJECT_ENTRY_AUTO(CLSID_IERebornThemesButton,    CThemesCommand)
