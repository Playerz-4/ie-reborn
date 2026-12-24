# Registry Rollback Fix Report (Phase 7.5.3I.1)

## Task
Audit and fix registry snapshot/rollback in `.github/workflows/test-phase753i1-x64-bho-activation.yml` (branch `phase75-ie-integration`). No registry writes performed. No experiment dispatched.

## Original rollback defects
1. **Existence-only snapshot**: recorded only whether 3 top-level keys existed (`preexist.json`), not value types/data.
2. **No value-level backup**: did not capture CLSID default value, InprocServer32 default value, ThreadingModel, or NoExplorer existence/type/data.
3. **Overwrote pre-existing values blindly**: apply used `Set-Item` / `New-ItemProperty -Force` without preserving original values.
4. **Unsafe rollback for pre-existing keys**: if a key pre-existed, rollback skipped it entirely, leaving overwritten values unrestored.
5. **Recursive deletion risk model**: created-key removal used `Remove-Item -Recurse -Force` (safe only by preexist check, but not value-aware and could remove unrelated nested content if logic was wrong).
6. **No partial-failure-safe apply/rollback**: snapshot was written inside apply step; no try/finally in script; no per-key/value error reporting.
7. **False success signal**: rollback ended with `ROLLBACK_DONE=1` even on silent failures.
8. **No tests**.

## Exact files changed
- `.github/workflows/test-phase753i1-x64-bho-activation.yml` (rewritten to use script-based snapshot/apply/rollback; read-only default preserved; exact auth input preserved)
- `Development/Phase753I1/scripts/HkcuBhoExperiment.ps1` (new: registry provider abstraction, snapshot/apply/rollback/assert functions)
- `Development/Phase753I1/scripts/HkcuBhoExperiment.Tests.ps1` (new: 11 in-memory unit tests)
- `Development/Phase753I1/reports/REGISTRY_ROLLBACK_FIX_REPORT.md` (this report)

## Snapshot implementation
- Captures per target key: key existence, default value existence/type/data, each targeted named value existence/type/data, all existing values (name/type/data) for unrelated-value preservation verification, child key names.
- Targets captured independently:
  - `HKCU\Software\Classes\CLSID\{CLSID}`: existence + default value.
  - `...\InprocServer32`: existence + default value + `ThreadingModel`.
  - `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}`: existence + `NoExplorer`.
  - `HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{CLSID}`: existence (key-only; no values targeted).
- Stores snapshot as durable JSON (`registry_snapshot_before.json`) before any write.
- Preserves registry value kinds/data including String/DWord/QWord/Binary/MultiString/ExpandString via .NET registry APIs.
- Flags are not modified.

## Rollback implementation
- Restores each targeted value to original type+data if it existed before.
- Removes targeted value only if it did not exist before.
- Removes keys only if they did not exist before AND are empty (no children, no values). Deepest-first.
- Never recursively deletes pre-existing keys. Never removes unrelated values/subkeys.
- Idempotent: second run reports `value-not-present`/`already-missing`/`pre-existed` skips, still OK.
- Per-key/value errors collected and reported; rollback returns `Ok=false` on any error.
- Workflow rollback step runs with `if: always() && AUTHORIZED == YES`; verifies post-rollback state matches snapshot; exits 1 and reports `ROLLBACK_FAILED`/`ROLLBACK_MISMATCH` on any mismatch.

## Test scenarios and actual results (in-memory provider, no real registry writes)
Command: `powershell -NoProfile -ExecutionPolicy Bypass -File Development/Phase753I1/scripts/HkcuBhoExperiment.Tests.ps1`

| # | Scenario | Result |
|---|---|---|
| 1 | No registry keys existed before registration | PASS |
| 2 | All target keys already existed | PASS |
| 3 | Only the CLSID key existed | PASS |
| 4 | Only the BHO discovery key existed | PASS |
| 5 | Default CLSID value already had different data | PASS |
| 6 | ThreadingModel already existed with different data | PASS |
| 7 | NoExplorer already existed with different data | PASS |
| 8 | Unrelated registry values existed | PASS |
| 9 | Registration failed halfway through | PASS |
| 10 | Rollback was executed twice | PASS |
| 11 | Rollback encountered an error | PASS |

Result: **11 passed, 0 failed**.

## Validation
- PowerShell syntax parse: `HkcuBhoExperiment.ps1` PARSE_ERRORS=0, `HkcuBhoExperiment.Tests.ps1` PARSE_ERRORS=0.
- Static inspection: workflow contains no registry-write cmdlets (`Set-ItemProperty`/`New-ItemProperty`/`reg add`/`reg delete` etc.); only local temp log `Remove-Item` present. Registry writes occur only inside script functions called by the `AUTHORIZED - snapshot + apply...` step (gated by exact auth input) and rollback is gated by `always() && AUTHORIZED == YES`.
- Workflow default remains `NO` (read-only prep). Exact authorization input `YES_AUTHORIZE_PHASE753I1_HKCU_X64` still required.
- No registry writes occurred. No workflow dispatched. No experiment started.

## Commit
- 666d291 on phase75-ie-integration (Phase 7.5.3I.1: harden HKCU registry snapshot/rollback with tests)



