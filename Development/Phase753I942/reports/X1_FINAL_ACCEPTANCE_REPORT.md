# Phase 7.5.3I.9.4.2 — X1 Final Acceptance Report (Stage 1 prepared)

## Status
**STAGE 1 PREPARED. Runtime NOT EXECUTED (no separate authorization received).**

Required separate authorization: `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE` (not received; prompt text does not count).

## 1. Executive summary
- Verified source contains the I.9.4.1 fixes: timer dispatch uses returned timer ID; periodic scan/heartbeat/message loop present; BeforeNavigate2 parsing corrected to `URL=rgvarg[5]`, `Flags=rgvarg[4]`, `TargetFrameName=rgvarg[3]`, `cArgs>=7`.
- Prior rerun (51947392482) proved core external COM integration on genuine IE (x64): agent alive before IE, IE discovered, IWebBrowser2 acquired, DWebBrowserEvents2 Advise succeeded, real BeforeNavigate2/NavigateComplete2/DocumentComplete received; IE-before-agent also worked. But executed build had BeforeNavigate2 URL parsing bug and standard-user/x86 runtime were not proven.
- Prepared new gated workflow for final acceptance (x86+x64 build/hash, Case A/B, multi-window/lifecycle, read-only EPM/identity evidence). Standard-user verification marked NOT AVAILABLE on admin GH runner (no account changes allowed).

## 2. Authorization record
- None received. Stage 1 only.

## 3. Tested source commit
- Current branch: `phase75-ie-integration`, HEAD `cfb7f89` (before this Stage 1 commit). Working tree dirty only with untracked I942 preparation files at report time.

## 4. x86 build and hash
- Not built in this session. Prior I.9.4.1 rerun build: SHA256 `F80F34FA2A4233467F27040D5C920CE8E145CC302A7F415109FA9C48A6FA8BF8` (73728 bytes, built from commit before parsing fix? no - that build was from 51947392482 which included timer fix but not the post-rerun parsing fix; final-acceptance must rebuild from fixed source).

## 5. x64 build and hash
- Not built in this session. Prior I.9.4.1 rerun build: SHA256 `6CECEE6B70A1A92E74F19810B4EE7301FF0136122C334247A0CF8F994CCB0FFE` (87552 bytes, pre-parsing-fix build). Must rebuild.

## 6-13. Runtime results
- NOT EXECUTED.

## 14. x86 runtime results
- NOT EXECUTED (prior: built only).

## 15. x64 runtime results
- Prior partial proof from 51947392482 (core COM integration yes; URL parsing bug in executed binary).

## 16. Multiple-window results
- NOT COMPLETED (prior: second window attached + BeforeNavigate2 seen).

## 17. Lifecycle results
- NOT COMPLETED.

## 18. Standard-user verification
- `STANDARD_USER_VERIFICATION_NOT_AVAILABLE` expected on GH Actions admin runner. No account creation/policy changes allowed. Separate externally provisioned standard-user disposable VM needed for real proof.

## 19. EPM/security observations
- Prior run captured read-only settings; no changes. Rerun will capture again.

## 20. Remaining limitations
- Corrected BeforeNavigate2 URL parsing not runtime-proven.
- x86 runtime not proven.
- Multi-window/lifecycle/restart not fully proven.
- Standard-user not proven.

## 21. Final acceptance classification
**Outcome E — Inconclusive (Stage 1 only; runtime not authorized/executed).** Core COM integration remains evidenced by prior run (Outcome C), but final acceptance criteria not met.

## Runtime plan (awaiting separate authorization)
- Workflow: `Development/Phase753I942/workflows/phase753i942-x1-final-acceptance.yml` (exact gate `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE`).
- Build x86+x64 from fixed source; record hashes.
- x64 Case A/B + multi-window + close/restart; x86 Case A/B.
- Capture logs, ShellWindows comparisons, IE process maps, loopback served, identity/groups, read-only EPM settings.
- No registry/security/account changes. Workspace cleanup only.
