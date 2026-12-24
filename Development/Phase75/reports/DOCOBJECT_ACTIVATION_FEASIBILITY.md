# DocObject Activation Feasibility (Phase 7.5.3B)

## Goal
Host ReB0rn/CEF surface inside genuine IE as an ActiveX Document/DocObject while preserving IE chrome.

## Findings
- **Supported mechanism:** COM Active Document server registered with DocObject/ActiveDoc-related CLSID keys and associated protocol/MIME/file binding; IE hosts via OLE document interfaces.
- **Admin-free/no-registry possibility:** None identified. Reg-free COM can activate a class in a process that controls activation context, but IE document binding/discovery still depends on registry/association configuration.
- **HKCU path:** Potentially admin-free but requires registry modifications and explicit authorization; not attempted.
- **HKLM path:** Admin-required; prohibited.

## Integration status
- No DocObject server implemented in Phase75.
- No genuine IE DocObject activation tested.
- No CEF surface hosted inside genuine IE.

## Risks / constraints
- Requires substantial OLE Active Document interfaces and IE hosting contract.
- Bitness must match IE host (x86/x64).
- Sandbox must remain enabled; no `--no-sandbox`.
- Security policy/ASR may block.

## Result
DocObject activation: **BLOCKED** (no supported admin-free no-registry method; no authorized HKCU registration; implementation not present).
