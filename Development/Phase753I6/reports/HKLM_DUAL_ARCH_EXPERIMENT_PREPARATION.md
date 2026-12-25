# Phase 7.5.3I.6 HKLM Dual-Architecture BHO Activation Experiment Preparation

## Status
**PREPARATION COMPLETE (no registry writes, no registration, no activation experiment executed).**

## 1. Source/build verification
- Branch: phase75-ie-integration (HEAD includes 1a9a178 ATL object-map fix).
- Confirmed: OBJECT_ENTRY_AUTO used for both classes (Development/Phase75/src/atl/AtlModule.cpp).
- CLSID preserved: BHO {D7A4B8C1-6D31-4F2A-9E55-100000000001} (CLSID_RebornBhoAtl); DocObject {...0002} remains out of scope.
- Exports unchanged (DEF): DllGetClassObject, DllCanUnloadNow, DllRegisterServer, DllUnregisterServer.
- Build (read-only CI): GitHub Actions run 51814779273 (SUCCESS), ref phase75-ie-integration.

| Arch | DLL | SHA256 | Machine | Exports |
|---|---|---|---|---|
| x64 | Phase75AtlIeIntegration.dll | 8B2A75F0DE4F3228EB2246DEC0833DDEFE23BCA29415D1C2B87C23DBEF78B727 | 0x8664 | OK (per build workflow) |
| x86 | Phase75AtlIeIntegration.dll | AE23685816B9CA6B3EC9FDE52BC010317CADC65F96AE9AB9250076F9357A8E1A | 0x014C | OK (per build workflow) |

## 2. Proposed temporary HKLM dual-arch registration plan (NOT EXECUTED)
Target CLSID only: {D7A4B8C1-6D31-4F2A-9E55-100000000001}. No DocObject. No policies. No Flags. No PreApproved. No PM/EPM changes.

### 64-bit view (HKLM)
- HKLM\Software\Classes\CLSID\{CLSID} (Default, REG_SZ) = IE Reborn BHO (Phase 7.5 ATL)
- HKLM\Software\Classes\CLSID\{CLSID}\InprocServer32 (Default, REG_SZ) = absolute x64 DLL path
- HKLM\Software\Classes\CLSID\{CLSID}\InprocServer32 ThreadingModel (REG_SZ) = Apartment
- HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID} key exists
- ...\Browser Helper Objects\{CLSID} NoExplorer (REG_DWORD) = 1

### 32-bit WOW6432Node view (HKLM)
- HKLM\Software\WOW6432Node\Classes\CLSID\{CLSID} (Default, REG_SZ) = IE Reborn BHO (Phase 7.5 ATL)
- HKLM\Software\WOW6432Node\Classes\CLSID\{CLSID}\InprocServer32 (Default, REG_SZ) = absolute x86 DLL path
- ...\InprocServer32 ThreadingModel (REG_SZ) = Apartment
- HKLM\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID} key exists
- ...\Browser Helper Objects\{CLSID} NoExplorer (REG_DWORD) = 1

### Explicit non-targets (must not be modified)
- Existing MS BHO CLSIDs/keys (incl. {1FD49718-...}, {3a32fd34-...})
- Policies\Ext*, Ext\Settings, Ext\PreApproved (except none planned), Flags
- Protected Mode / Enhanced Protected Mode / zone settings
- Any HKCU keys

## 3. Safety infrastructure
- Helper: Development/Phase753I6/scripts/HklmBhoExperiment.ps1
  - Plan builder with scope guard (rejects any path outside the 6 target HKLM/HKLM WOW6432Node CLSID/BHO key paths for the target CLSID).
  - Pre-write snapshot captures per-key existence, default value, all existing values (name/type/data), and targeted value states.
  - Apply records created keys/values and changed values.
  - Rollback restores pre-existing values (type+data), removes only experiment-created values, removes created keys only when empty/deepest-first, never removes pre-existing keys recursively, reports per-item errors, idempotent.
  - Post-rollback snapshot comparison fails loudly on mismatch.
- Tests (in-memory, no real registry writes): Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1
  - 8/8 PASS (clean dual-arch; all-existed; preexisting different defaults/threading models both arches restored; unrelated values preserved; partial apply failure then rollback; idempotent rollback; rollback error reported; scope guard rejects out-of-scope path).

## 4. Workflow readiness
- Workflow: .github/workflows/test-phase753i6-hklm-dualarch-bho.yml
- Default: read-only prep (NO). No registry writes unless exact input YES_AUTHORIZE_PHASE753I6_HKLM_DUAL_ARCH.
- Builds x64+x86, verifies hash/arch/exports, runs in-memory tests, inspects HKLM both views read-only, prints planned values.
- Authorized path (only when explicitly authorized): snapshot -> apply HKLM dual-arch -> verify -> (IE/COM diagnostics to be run in that authorized execution) -> always rollback + post-rollback comparison + fail-loud.
- Evidence uploaded always.
- **NOT dispatched.**

## 5. Genuine IE verification diagnostics (prepared for future authorized run)
Must distinguish (all evidence required before claiming): COM activation; genuine IE BHO DLL module load; SetSite invocation; DWebBrowserEvents2 Advise; BeforeNavigate2 delivery; IE-originated authenticated IPC; actual CEF webpage rendering. Diagnostics must cover x64 and x86 IE processes. Current prep includes module/log correlation points from existing BHO log; future authorized run must capture both process architectures.

## 6. Remaining risks
- HKLM write requires admin (GitHub windows-2022 runner is admin, but experiment must be explicitly authorized). No local machine writes.
- Policy/Ext allow-list behavior remains ambiguous (RestrictToList absent but CLSID list exists); registration may still be ignored.
- EPM/Protected Mode/tab-process bitness may still prevent load.
- NoExplorer/PreApproved semantics vary in known-good samples; not used as bypass.
- Previous HKLM test was old (broken-class-factory-era) skeleton; corrected ATL DLL + HKLM dual-arch is untested.

## 7. Exact actions requiring separate explicit authorization
- Run .github/workflows/test-phase753i6-hklm-dualarch-bho.yml with uthorize_phase753i6_hklm_dual_arch=YES_AUTHORIZE_PHASE753I6_HKLM_DUAL_ARCH on disposable windows-2022 only.
- This would write temporary HKLM CLSID+InprocServer32+ThreadingModel+BHO NoExplorer keys/values for target CLSID in both 64-bit and WOW6432Node views, then run genuine IE test, then rollback+verify.
- No other scope is authorized. No local laptop. No policy/Defender/ASR/UAC/PM/EPM changes.

## Technical readiness
**Technically ready for a separate explicit authorization decision** (builds verified, plan scoped, snapshot/rollback tested in-memory, workflow prepared read-only). Not executed.
