# BHO Feasibility Report (Phase 7.3 Audit)

**Status:** Audit updated (owner authorized Jade-style architecture; **per-user only**). No BHO implemented/registered/built.

## Decision context
- Architecture change to BHO+Router+Tickets+DocObject+Vega is **authorized by project owner**.
- Installation remains **PER-USER ONLY**: no HKLM, no admin, no machine-wide changes.

## What ReB0rn BHO must do
- Connect to genuine IE via COM (`IObjectWithSite`).
- Sink `DWebBrowserEvents2` (`BeforeNavigate2`, completion/error, new window/tab events).
- Intercept eligible top-level navigations, cancel Trident rendering for supported URLs, forward to Navigation Router.
- Identify IE tab/instance, create/resolve Navigation Tickets.
- Handle redirects/popups/errors; avoid duplicate navigation; clean COM refs.

## Per-user feasibility
| Item | HKCU/per-user | Status |
|---|---|---|
| COM server registration (CLSID) | `HKCU\Software\Classes` possible | UNVERIFIED in IE |
| BHO key | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}` | **UNVERIFIED / high risk** (historically HKLM) |
| 32/64-bit | `HKCU\Software\Classes\Wow6432Node` for 32-bit | UNVERIFIED |
| Protected Mode | no bypass allowed | Possible blocker |
| Admin required | must be none | Compatible only if HKCU works |

## Blockers
- **BHO load path under HKCU not proven.** If IE ignores HKCU BHO registration, BHO cannot be installed per-user.
- Group policy may disable BHOs.
- Windows 11 standalone IE unavailable (major compatibility blocker).

## Allowed next step
Build a source-only BHO prototype project (no registration) and a separate manual HKCU registration test plan; do not register on this machine without explicit per-test authorization.
