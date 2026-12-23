# Chromium Extension Runtime Feasibility (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no extension runtime implemented, no fake extension support

## 1. Question

Could a future IE Reborn renderer support genuine Chrome-compatible CRX extensions (MV2/MV3/service workers/content scripts/storage/toolbar actions/permissions/popups/themes)?

## 2. Baseline facts (VERIFIED)

- **Content Shell:** Chromium's `content_shell` is a minimal Content API test embedder. It does not include Chrome's extension UI/runtime. Evidence: `content/shell/browser/shell_content_browser_client.cc` has no `//chrome/browser/extensions` integration; it is a reference shell.
- **CEF 156 (current C2 baseline):** CEF extension API is limited. `CefRegisterExtension()` in local CEF 156 headers is a V8 JS extension mechanism (not CRX) and guarded by `CEF_API_REMOVED(15400)`; CEF docs/issues indicate Chrome extensions require Chrome-style windows/UI and full CRX/Web Store/update support is not a general CEF API (Phase 6 decision §6.2). Existing `Install-Crx.ps1` only unpacks CRX to `--load-extension` dir — not genuine managed CRX runtime.
- **Jade/Vega:** No CRX/Chrome extension subsystem found in targeted inspection (`args.gn`/patch search: no `enable_extensions`, no `ExtensionService`, no `CRX` subsystem). Extension-like behavior is built-in adblock and HKCU Userscripts only.
- **Chromium `//extensions` migration (VERIFIED public evidence):** Igalia blog posts (Jan 2026, Apr 2026, Sep 2026) describe ongoing work to support extensions for embedders on `//content + //extensions` (without `//chrome`), including CRX/ZIP/unpacked install migration and `declarativeNetRequest`/`webRequest` testing in an extension shell. This is active upstream-adjacent work, **not a shipped turnkey API in stable Chromium for arbitrary embedders**.

## 3. Capability assessment

| Capability | Content Shell today | Clean-room embedder on Content API | Jade/Vega | Notes |
|---|---|---|---|---|
| Genuine CRX install/update from Web Store | NO | POSSIBLE LONG-TERM (requires `//extensions` integration + UI + updater + policies) | NO | Web Store/update requires service/UI/policy plumbing |
| Manifest V2 | NO | TECHNICALLY COMPLEX / time-limited by Chromium deprecation trajectory | NO | MV2 deprecation in Chrome ecosystem is external risk |
| Manifest V3 | NO | POSSIBLE LONG-TERM with substantial work | NO | Requires service worker hosting, extension event dispatch, permissions model |
| Extension service workers | NO | Requires extension worker lifecycle support | NO | Non-trivial in Content embedder |
| Content scripts | NO | Feasible only with extensions system integration | NO (Userscripts != extension content scripts runtime) | Must not fake with ad hoc injection |
| Extension storage | NO | Requires extension storage/services | NO |  |
| Toolbar actions / popup UI | NO | Requires embedder-owned UI surfaces | NO | Content Shell has no browser action UI |
| Permissions UI/prompts | NO | Requires embedder UI + extension permission bookkeeping | NO |  |
| Themes | NO (browser UI themes not applicable) | Limited; depends on embedder UI | NO |  |

## 4. What "genuine extension runtime" would require (ESTIMATE)

1. Integrate Chromium `//extensions` (and required `//components` dependencies) with a Content API embedder.
2. Implement extension BrowserContext/keyed services, install/unpack/CRX verification, prefs/state storage (per-user).
3. Implement permission prompts, install UI, toolbar/action/popup surfaces, options pages.
4. Implement WebRequest/declarativeNetRequest plumbing, content script injection, extension service worker lifecycle.
5. Handle MV3 constraints and ongoing upstream API churn.
6. Security review: extension permissions, sandbox boundaries, IPC, updates, code signing/policy.

This is a **major multi-phase project** (high risk), not a small add-on.

## 5. Constraints impact

- Per-user only: extension profiles/state must live under `%LOCALAPPDATA%\IE-Reborn` — feasible.
- No HKLM/admin/policy bypass: cannot force-install extensions machine-wide or bypass enterprise controls.
- Sandbox must remain enabled: extension processes/renderers must respect Chromium sandbox model.
- No fake extension support: do not present unpacked script injection/UserScripts as CRX/MV3 support.

## 6. Conclusion

**No evaluated renderer currently provides genuine Chrome-compatible CRX extension runtime for IE Reborn.** Official Content Shell and Jade/Vega do not provide it. A clean-room embedder could theoretically integrate `//extensions` in the future, but this is a large, unresolved, upstream-moving effort. Phase 7.3F must not begin until a renderer base, licensing, Win11 hosting path, and extension architecture are explicitly approved.
