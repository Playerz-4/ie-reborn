# Jade Architecture Research (Phase 7.5.3H)

## Scope / method
- Clean-room architectural study only. No Jade source copied into ReB0rn.
- Sources inspected (public): `host/README.md`, `host/Bho.cpp`, `host/Bho.rgs`, `host/Frame.h`, `host/Module.cpp`, `host/PreApproved.rgs`, `installer/Registration.py` from https://github.com/arkmage2/Jade (GPL-3.0).

## Observed architecture (behavioral)

### 1) Two COM roles
- **BHO (FrameBho / JadeBrowserHelper)**: in-process IE add-on (Browser Helper Object). Registered CLSID `{E33D5D5E-4474-4D47-91DD-D1CE11EE55C9}` in code; implements `IObjectWithSite` and `IDispatch` (DWebBrowserEvents2 sink) via ATL (`CComObjectRootEx<CComSingleThreadModel>`, `IObjectWithSiteImpl`, `CWindowImpl` message-only window). Also exposed as `IDeleteBrowsingHistory` for IE integration in Module.cpp mapping.
- **DocObject/ActiveX control (FrameControl, separate CLSID `{C3A5449C-8E88-4FCD-AC41-AB8B492474F1}`)**: separate COM class for document hosting/ActiveX activation. Implements document/ole/in-place interfaces (IOleObject, IOleDocument, IOleDocumentView, IOleInPlaceObject/ActiveObject, IOleCommandTarget, IServiceProvider, IObjectSafety, IPersist* including IPersistMoniker, view interfaces, etc. per Frame.h). Hosts the actual embedded content.

### 2) BHO lifecycle (SetSite)
- On non-null site: verifies supported IE host, obtains `IWebBrowser2` from site, creates message-only window, stores browser, calls `AtlAdvise(browser, this, DIID_DWebBrowserEvents2, &advice_)`, tracks advised state.
- On null site / detach: closes shell for site, unadvises (`AtlUnadvise`), releases browser/site, invalidates state, destroys message window, removes from global site list.
- Uses per-thread/global state with critical section; handles tab/process identity carefully.

### 3) Event handling
- BHO handles DWebBrowserEvents2 via `IDispatch::Invoke` (DISPID_BEFORENAVIGATE2, DISPID_DOCUMENTCOMPLETE, DISPID_NAVIGATECOMPLETE2, DISPID_NAVIGATEERROR, DISPID_ONQUIT).
- BeforeNavigate2: filters top-level/frame context, skips POST/unsupported cases, handles `trident:`/`modernie:`/download/ticket URLs, cancels IE navigation (`*cancel = VARIANT_TRUE`) only when replacement path is queued/accepted, then queues async navigation (message-posted) to avoid re-entrancy hazards.
- Uses connection-point Advise/Unadvise with cookie.

### 4) Registration model
- **COM**: HKCR/CLSID entries (InprocServer32, ThreadingModel=Apartment) for BHO/control/options/history; typelib/progID/misc status for DocObject.
- **BHO discovery**: `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{BHO_CLSID}` with `NoExplorer=1`.
- **Implemented category**: BHO CLSID has category `{31CAF6E4-D6AA-4090-A050-A5AC8972E9EF}` (registered in Bho.rgs/Registration.py). (Meaning to be validated before ReB0rn adoption; see security/registration reports.)
- **PreApproved**: HKLM `...\Ext\PreApproved\{CLSID}` for BHO/control/filter/protocol (PreApproved.rgs/installer).
- **Add-on Flags**: registration clears HKCU `...\Ext\Settings\{CLSID}\Flags` for its own BHO/control CLSIDs only (Module.cpp `ClearAddOnFlags`).
- **Low Rights ElevationPolicy**: HKLM elevation policy entries for its own broker/shell executables (per-arch GUIDs). Not a policy bypass; explicit IE low-rights launch policy for own executables.
- **AppContainer/EPM category**: optional CATID_AppContainerCompatible registration gated by explicit local validation (`EpmValidated` + registry marker + supported OS build checks). Not blindly enabled.
- **x86/x64**: installer registers both views; separate DLLs/paths/policies for 32/64-bit.

### 5) Security/compat posture
- Does not disable Protected Mode/EPM globally.
- Uses low-rights elevation policy for its own components.
- Uses named pipe protocol with process checks (per README). 
- Avoids policy/security bypass claims; EPM compatibility is gated.

## Relevance to ReB0rn (clean-room)
- ReB0rn should mirror the *roles* and *registration completeness* (ATL BHO + separate DocObject + complete registration) but keep ReB0rn's existing NavigationRouter/NavigationTicket + authenticated named-pipe IPC + sandboxed CEF 156 host.
- ReB0rn must not copy Jade code and must not adopt Jade-specific categories/policies without meaning/security validation.
