# Renderer Extension Compatibility Report (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no fake extension support, no Phase 7.3F started

## 1. Requirement

Future possibility of genuine Chrome-compatible CRX extensions (MV2/MV3, service workers, content scripts, APIs, browser action popups, permissions, storage, themes).

## 2. Reality by baseline

| Capability | CEF 156 | Newer CEF (160/8195 candidate) | Direct Chromium Content API embedder |
|---|---|---|---|
| Native browser embedding/rendering | YES | YES | YES |
| Chrome-style extension runtime (full) | NO / NOT PROVIDED by default CEF embedding; Chrome extension support limited to specific Chrome-style UI contexts and not a general CRX store/runtime solution for this project. VERIFIED as limited. | Same as CEF generally (UNVERIFIED delta). | NOT built-in; requires integrating `//extensions` into custom embedder. |
| Manifest V2 | Not supported as genuine runtime in current C2. | Same. | Possible only with major extension-system integration; MV2 ecosystem deprecation risk. |
| Manifest V3 | Not supported in current C2. | Same. | Possible only with major integration (`//extensions` service worker/content script/API stack). |
| Extension service workers | NO | NO/UNVERIFIED | Requires extension host/services implementation. |
| Content scripts | No genuine extension content-script runtime. | Same. | Requires extension system; not ad hoc injection. |
| Extension APIs | No. | No/UNVERIFIED. | Partial/possible only after large integration. |
| Browser action popups / toolbar UI | No (C2 has no Chrome extension toolbar). | Same. | Must be built by embedder UI. |
| Permissions UI/storage | No genuine extension permissions model. | Same. | Must be built. |
| Theme compatibility | No Chrome theme runtime. | Same. | Not automatic. |

## 3. CEF vs native Chromium note

- CEF exposes browser-control APIs (handlers, contexts, schemes, JS bindings via V8 extensions in CEF terminology) but that is **not** the same as Chrome Web Store CRX/MV3 extension runtime.
- `CefRegisterExtension()` (V8 extension mechanism) is not CRX support. VERIFIED in CEF 156 API pattern from prior Phase 6 inspection.
- Direct Content API gives access to `//extensions` integration point, but it is still a large project. Igalia reports (2026) show active migration enabling `//content + //extensions` for embedders (install flows, DNR/webRequest tests), but not a drop-in finished product for this repo. VERIFIED as WIP direction.

## 4. Engineering required if genuine extensions are needed later

1. Select renderer base with extension integration path (`//extensions`-capable embedder; CEF path uncertain/limited).
2. Implement per-user extension install/load/storage/update policy under `%LOCALAPPDATA%\IE-Reborn`.
3. Implement permissions/prompts/action popup/options UI.
4. Implement MV3 service worker lifecycle/content scripts/API surface.
5. Security review (extension permissions, sandbox, IPC, signed packages, no policy bypass).

## 5. Conclusion

**None of the evaluated baselines currently provide a ready genuine Chrome CRX extension runtime for IE Reborn.** Direct Chromium Content API has the most plausible long-term path (because `//extensions` targets Content API embedders), but it is high-cost and WIP. CEF 156/newer CEF are better for immediate browser embedding, not extensions.
