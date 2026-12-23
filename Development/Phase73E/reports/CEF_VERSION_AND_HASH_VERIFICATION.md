# CEF Version and Hash Verification (Phase 7.3E.1)

**Date:** 2026-12-23

## Archive hash verification (local)

| Archive | SHA256 | Matches C2 approved pin | Result |
|---|---|---:|---|
| `Development/cef/cef32-full.tar.xz` | `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C` | YES (x86 pin) | PASS |
| `Development/cef/cef64-full.tar.xz` | `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` | YES (x64 pin) | PASS |
| `Development/cef/cef32.tar.xz` | `249BCD63ED10ECCDCC42C5835B4AFE045362A9BE54454E529D60E87313B826C3` | NO | NOT USED |
| `Development/cef/cef64.tar.xz` | `8200840094B78D1E661AAEEB7F56F5157F9DDC50E28303C71F411F5A64980622` | NO | NOT USED |

The matching full archives are the approved standard distributions used by C2 workflow pins.

## Version verification (from extracted package headers / metadata)

Source: `Development/cef/full64/cef_binary_156.0.35+gee5e2fa+chromium-156.0.8078.149_windows64/include/cef_version.h`

| Macro | Value | Expected | Result |
|---|---:|---:|---|
| `CEF_VERSION_MAJOR` | 156 | 156 | PASS |
| `CEF_VERSION_MINOR` | 0 | 0 | PASS |
| `CEF_VERSION_PATCH` | 35 | 35 | PASS |
| `CHROME_VERSION_BUILD` | 8078 | 8078 | PASS |
| `CHROME_VERSION_PATCH` | 149 | 149 | PASS |

`cef_version.json` (x64 local runtime dir): `{"version":"156.0.35","version_full":"156.0.35+gee5e2fa+chromium-156.0.8078.149","platform":"windows64", ...}`

`README.txt`: CEF `156.0.35+gee5e2fa+chromium-156.0.8078.149`, CEF commit `ee5e2fa6b9f1e76853dbb0e88f866bbbca58ee78`, Chromium `156.0.8078.149` @ `9f3bdf990179fe1c34dbeb23fef51d8b854c6410`.

## Conclusion

Approved CEF 156 x86 and x64 full packages are present locally and match the pinned SHA256 hashes and expected version macros. No substitute version was used.
