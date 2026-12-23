# Chromium Content API Baseline Report (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no Chromium source download/build/launch

## 1. What this option means

Build a ReB0rn-owned embedder directly on Chromium's Content API (`//content` + embedder app), similar in role to `content_shell` but custom for ReB0rn. No Jade GPL code. No CEF dependency.

## 2. Required components (ESTIMATE based on Chromium architecture)

| Component | Purpose |
|---|---|
| `content::ContentMain` / `ContentMainRunner` | process entry / browser subprocess dispatch |
| `ContentMainDelegate`, `ContentClient` | embedder bootstrap |
| `ContentBrowserClient` | navigation/policy/download/permissions/IPC hooks |
| `BrowserMainParts` | browser process startup/shutdown |
| `BrowserContext` | profile/storage isolation (`%LOCALAPPDATA%` path) |
| `WebContents` / `WebContentsView` | rendering surface and navigation |
| Sandbox bootstrap (`sandbox::SandboxInterfaceInfo`, `--type=` subprocesses) | keep Chromium sandbox enabled |
| Build targets (GN/Ninja) for embedder + `content_shell`-like deps | produce binaries |

## 3. Windows toolchain / build requirements (VERIFIED from Chromium docs)

- Windows 10+; VS 2026 (>=18.0.0) + Desktop C++ + MFC/ATL components; Windows 11 SDK 10.0.28000.2270; Debugging Tools >=10.0.26100.3323.
- `depot_tools`, `git`, Python; GN + Siso/Ninja; ~100GB NTFS; 8GB+ RAM (16GB+ recommended).
- `fetch chromium` / `gclient sync` full source checkout.
- Build output via `autoninja -C out\Default <target>`.

## 4. Sandbox / process architecture (VERIFIED general Chromium)

- Chromium multi-process: browser, renderer, GPU, network, utility; sandboxed child processes on Windows (user-mode sandbox, no admin).
- Content API embedder must pass sandbox info correctly; never `--no-sandbox`.
- More integration responsibility than CEF because embedder owns bootstrap/wiring.

## 5. Embedding / ReB0rn interface fit (ESTIMATE)

- Can host `WebContents` native view in a parent HWND (fits `HostWindowContract` conceptually) but requires careful Win32/Views integration.
- Navigation/title/load events can be mapped to `BridgeProtocol`/`RendererEvents`.
- Process model can be external-process renderer host, but Chromium's own multi-process model already exists inside; ReB0rn would still need an external control channel (named pipe).
- Higher code surface than CEF: we own more browser policy/glue.

## 6. Build / CI / maintenance burden (HIGH)

| Factor | Assessment |
|---|---|
| Source size | Very large Chromium checkout (~tens of GB) |
| Build time | Very high (hours on strong machine); impractical on normal GitHub-hosted runners without custom infra |
| Toolchain | Exact VS/SDK/Depot tools versions; Windows environment sensitive |
| Updates | Must track Chromium security updates/DEPS/patches ourselves |
| SBOM/licensing | Must generate Chromium credits/notices for chosen revision/config |
| CI feasibility in current repo | LOW — current CI only builds small CMake projects (Phase73/companion) with prebuilt CEF |

## 7. Security / deployment

- Sandbox: feasible if implemented correctly. HIGH implementation risk.
- Per-user deployment: feasible if packaged as user-owned files; but patching/updating full Chromium build artifacts is heavy.
- No HKLM/admin required by Chromium runtime itself.

## 8. Extension compatibility

- Content Shell does not include Chrome extension runtime. `//extensions` can be layered on Content API (Igalia migration work, active/WIP) but requires significant integration (install/UI/services/policy/Web Store flow). Not turnkey. VERIFIED direction, UNRESOLVED completeness.

## 9. Verdict

Direct Chromium Content API embedding is **technically possible but disproportionate** for IE Reborn's current resources. It gives maximum control but the highest build/maintenance/security-integration cost. CEF already packages Chromium embedding with stable APIs, binary distributions, and sandbox bootstrap patterns that match C2.
