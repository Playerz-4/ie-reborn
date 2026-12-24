# BHO DocObject Integration Report
- BHO and DocObject are separate classes/CLSIDs in same ATL DLL target (`Phase75AtlIeIntegration`).
- Navigation authority remains existing NavigationRouter/NavigationTicket.
- BHO can route accepted top-level navigation via existing authenticated BhoIpcBridge.
- DocObject<->BHO runtime association/ticket binding: DESIGN ONLY, not runtime-proven.
- No second navigation system added.
