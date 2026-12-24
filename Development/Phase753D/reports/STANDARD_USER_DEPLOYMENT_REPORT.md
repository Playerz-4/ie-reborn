# Standard User Deployment Report (Phase 7.5.3D)

## Status: NOT TESTED / PARTIAL

- Phase75C host publishes per-user bootstrap under `%LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin` (design/implemented). No HKLM/machine-wide install, no registry writes.
- Actual standard-user desktop startup/deployment of CEF runtime and genuine IE+BHO flow: **NOT TESTED**.
- School restrictions/ASR were not bypassed.

## Needed for verification
- Authorized per-user BHO registration (HKCU, registry write) + approved ASR handling.
- Standard-user machine test with CEF runtime files deployed under `%LOCALAPPDATA%\IE-Reborn\`.
