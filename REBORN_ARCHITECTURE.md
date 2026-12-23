# ReB0rn Architecture (Phase 7.3 Audit Update)

**Date:** 2026-12-23  
**Owner decision:** Jade-style architecture approved. **Per-user install only** (no HKLM, no admin).

## Approved target architecture

```text
GENUINE INTERNET EXPLORER
  -> ReB0rn BHO
  -> Navigation Router
  -> Navigation Tickets
  -> ReB0rn ActiveX DocObject
  -> ReB0rn Vega Host
  -> Vega (Chromium renderer)
  -> Web
```

## Current real implementation (preserved)

C2 CEF companion (external overlay, sandboxed, built) remains intact:
- IERebornCompanion.exe (CEF 156, bootstrap/sandbox ON)
- IESyncController / TabManager / IEComController (out-of-process COM hook)

## Status matrix

| Component | Status |
|---|---|
| C2 CEF overlay path | IMPLEMENTED/BUILT (GUI verification incomplete) |
| ReB0rn BHO | UNIMPLEMENTED (feasibility audit only; HKCU BHO load unverified) |
| Navigation Router | PARTIALLY IMPLEMENTED in C2; Jade-style UNIMPLEMENTED |
| Navigation Tickets | PARTIALLY IMPLEMENTED (in-memory guards); durable cross-process UNIMPLEMENTED |
| ReB0rn ActiveX DocObject | UNIMPLEMENTED (feasibility audit only) |
| ReB0rn Vega Host / Bridge | UNIMPLEMENTED |
| Vega integration | UNIMPLEMENTED (provenance/build blocked) |
| Per-user packaging/install | UNIMPLEMENTED (audit only) |

## Mandatory constraints
- Never modify `IE-Reborn/Original/`.
- Never overwrite/delete C2.
- Preserve C2 and C3.
- No HKLM/machine-wide registration. No admin.
- No sandbox disable. No Protected Mode bypass.
- No GPL-3.0 Jade code copy without licensing decision.