# BHO Activation Feasibility (Phase 7.5.3B)

## Current implementation (preserved)
- `RebornBHO` (`IObjectWithSite`, `IOleCommandTarget`, `IDispatch` event sink path), class factory, DLL exports/def.
- `RebornEventSink` + `DWebBrowserEvents2`/`BeforeNavigate2` wiring.
- `NavigationRouter` / `NavigationTicket` / `BhoIpcBridge` / authenticated IPC.

## Activation feasibility
| Method | Admin-free | Registry write | IE BHO discovery | Status |
|---|---:|---:|---:|---|
| HKCU BHO + COM registration | Yes | Yes (HKCU) | Plausible/standard | BLOCKED (no auth; no registry writes this phase) |
| HKLM BHO + COM registration | No | Yes (HKLM) | Standard | BLOCKED (admin + prohibited) |
| Registration-free COM manifest (client activation context) | Yes | No | No (IE enumerates registry BHO list) | NOT VIABLE for IE BHO |
| App manifest on iexplore.exe | No (system file) | No | N/A | NOT VIABLE |

## Genuine IE evidence
- Genuine IE process activation: **NOT TESTED** (no supported no-registry method available).
- DWebBrowserEvents2 subscription: **PASS in mocked COM tests**; **NOT TESTED** in genuine IE.
- BeforeNavigate2 delivery: **PASS in mocked COM tests**; **NOT TESTED** in genuine IE.
- Existing CI (Phase 7.5.3A baseline): x86/x64 pass.

## Conclusion
BHO activation in genuine IE is **BLOCKED** without an authorized HKCU registration step. Reg-free COM cannot substitute for IE BHO discovery.
