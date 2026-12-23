# ReB0rn Renderer Interface Compatibility (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no source changes

## Interfaces reviewed

- `Development/Phase73/src/vega_host/VegaHost.h`
- `Development/Phase73/src/vega_host/VegaProcess.h` / `VegaProcess.cpp`
- `Development/Phase73/src/vega_host/VegaLifecycle.h`
- `Development/Phase73/src/bridge/BridgeProtocol.h`
- `Development/Phase73/src/activex/HostWindowContract.h`
- `Development/Phase73/CMakeLists.txt`
- `.github/workflows/build-companion.yml`
- `.github/workflows/build-phase73-foundation.yml`
- Phase 7.3D / D.1A / D.1B reports

## Findings

| Interface | CEF 156 | Newer CEF | Direct Chromium Content API embedder |
|---|---|---|---|
| `VegaConfig` (binary/profile/pipe/session/sandbox) | **Compatible.** Maps to CEF subprocess executable/args + cache/profile dir. Sandbox must remain true. | Compatible. | Compatible. |
| `VegaProcess` (launch/poll/shutdown/terminate) | **Compatible with planned implementation.** Current launch is intentionally blocked until verified binary/provenance. C2 already demonstrates external CEF process bootstrap pattern. | Compatible. | Compatible (process launch still needed). |
| `VegaLifecycle` | **Fully compatible.** Renderer-agnostic state machine. | Fully compatible. | Fully compatible. |
| `VegaHost` (start/navigate/back/forward/refresh/stop/poll/shutdown/events) | **Compatible.** Events map to CEF load/title/URL/crash callbacks via bridge. | Compatible. | Compatible. |
| `HostNavigationRequest` (tab_id/url/ticket_id) | **Compatible.** Ticket-gated navigation remains host-side rule. | Compatible. | Compatible. |
| `BridgeProtocol` (typed messages, direction validation) | **Compatible as base contract.** Needs real transport/auth/framing implementation. | Compatible. | Compatible. |
| `HostWindowContract` (parent/child HWND, bounds, detach) | **Compatible in principle.** CEF windowed browser can be hosted as child HWND; focus/accelerators need careful implementation. | Compatible. | Compatible but more manual Win32/Views work. |

## Existing project evidence

- C2 (`Development/companion`) already uses CEF 156 with sandbox bootstrap, external process/windowing, and CI. This is the closest real integration baseline.
- Phase 7.3D host/bridge code is source-only and renderer-neutral.
- CMake currently builds Phase73 COM DLLs, static `reborn_phase73_host`, and `Phase73HostTests`; no renderer binary target.

## Architectural redesign needed?

- **CEF 156:** No architectural redesign. Additive implementation work only (real IPC transport/auth, real launcher, window wiring).
- **Newer CEF:** No architectural redesign; version migration/testing only.
- **Direct Content API:** No ReB0rn architecture redesign, but large internal renderer-embedder implementation effort and new build system.

## Conclusion

All options can fit the existing ReB0rn interfaces without architectural redesign. CEF 156 fits with the least delta because C2 already exercises the same runtime family.
