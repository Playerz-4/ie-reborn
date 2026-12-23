# Per-User Renderer Feasibility Report (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY

## 1. Mandatory project constraints (non-negotiable)

- HKCU-only registration where required.
- User-owned app/profile directories (`%LOCALAPPDATA%\IE-Reborn`).
- No HKLM, no admin elevation, no machine-wide services/install, no security policy modifications.
- Chromium sandbox enabled.
- No Protected Mode bypass.

## 2. Feasibility by approach

| Requirement | Official Content Shell | Clean-room ReB0rn embedder | Jade/Vega (upstream) |
|---|---|---|---|
| HKCU-only registration | FEASIBLE (no COM registration needed for renderer process itself; BHO/DocObject remain separate HKCU concern) | FEASIBLE (same) | **INCOMPATIBLE**: Jade installer registers HKLM COM/MIME/PreApproved/Elevation Policy |
| User-owned app directory | FEASIBLE (copy-deploy under `%LOCALAPPDATA%\IE-Reborn\bin`) | FEASIBLE | INCOMPATIBLE with MSI machine install pattern |
| User-owned profile directory | FEASIBLE (`--user-data-dir` / path config) | FEASIBLE (`VegaConfig.profile_root`) | Possible technically, but upstream installer/policy model is incompatible |
| No HKLM | FEASIBLE | FEASIBLE | **NO** |
| No admin elevation | FEASIBLE | FEASIBLE | **NO** (MSI/admin install, Root CA/TrustedPublisher) |
| No machine-wide services | FEASIBLE | FEASIBLE | FEASIBLE if repackaged, but not upstream |
| No machine-wide browser install | FEASIBLE | FEASIBLE | **NO** as shipped |
| No security policy modifications | FEASIBLE | FEASIBLE | **NO** (Root CA install, Low Rights Elevation Policy) |
| Sandbox preserved | FEASIBLE | REQUIRED/FEASIBLE | Partially evidenced (switch stripping) but overall package untrusted for this project |
| Existing IE Protected Mode configs | No bypass possible; Low IL may affect IPC/windowing | No bypass possible; must design for UIPI/Low IL realities | Upstream includes Elevation Policy — incompatible |

## 3. Practical per-user packaging model (ESTIMATE)

For a compliant renderer (Options A/B only):

```
%LOCALAPPDATA%\IE-Reborn\
  bin\x86\... renderer binaries ...
  bin\x64\...
  Profiles\profile-<tab-or-session>\
  Logs\
  (no services, no HKLM, no drivers)
```

- Install = copy/unpack files into user profile; uninstall = delete owned files.
- COM registration, if ever separately authorized, remains HKCU-only and uses exact user-owned DLL paths.
- Named pipes use per-user/session/tab names (`\\.\pipe\reborn-<session>-<tab>`) and must use per-user ACL/SDDL (implementation TODO; policy helper exists).

## 4. Blockers / unresolved

- Building official Chromium/Content Shell requires heavy toolchain; producing a per-user redistributable package also requires third-party license notices/SBOM.
- Defender ASR blocked Phase73RegTest.exe execution in this environment — a per-user install can still be policy-blocked by IT controls; project must not bypass.
- Genuine IE DocObject/BHO activation under HKCU is unproven on this Win11 machine.

## 5. Conclusion

Per-user, no-admin, HKCU-only, sandbox-preserving renderer deployment is **feasible** for Official Content Shell / clean-room embedder approaches when ReB0rn controls packaging. It is **incompatible** with Jade/Vega's upstream installer/registration model.
