# Renderer License and Redistribution Comparison (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — not legal advice

## Comparison

| Item | CEF 156 | Newer CEF (160/8195 candidate) | Direct Chromium Content API embedder |
|---|---|---|---|
| Main license | CEF BSD-3-Clause style (Marshall Greenblatt/Google portions). VERIFIED (`LICENSE.txt`). | Same (CEF). ESTIMATE/expected. | Chromium BSD-3-Clause root; ReB0rn embedder code would be project-owned. VERIFIED for Chromium license model. |
| Chromium license | BSD-style 3-clause. VERIFIED. | Same. | Same. |
| Third-party licenses | Extensive; included in `CREDITS.html` in binary distribution. VERIFIED present. | Same; must obtain for selected build. | Must generate from selected Chromium checkout (`about:credits`). |
| GPL-3.0 Jade risk | NONE if no Jade code used. VERIFIED for CEF path. | NONE. | NONE if clean-room. |
| FFmpeg/codecs | CEF/Chromium builds may include codec-related components; proprietary codec patent/licensing depends on build flags and distribution jurisdiction. UNVERIFIED for this exact build's codec patent obligations. | Same. | Same; depends on GN args/build. |
| Widevine | Not included by default in standard CEF binary in a usable licensed way; Widevine requires separate licensing/handling. UNVERIFIED/needs review. | Same. | Same. |
| Required notices | Preserve CEF/Chromium LICENSE and third-party credits; do not remove notices. VERIFIED. | Same. | Same plus any embedder dependencies. |
| Binary redistribution conditions | CEF binary redistribution generally allowed under BSD terms with notices; must respect third-party terms. PARTIALLY VERIFIED. | Same. | Same for Chromium outputs. |
| Build source redistribution | If distributing binaries built from Chromium/CEF, provide required notices; BSD does not impose GPL-style source disclosure but third-party components may have terms. NOT LEGAL ADVICE. | Same. | Same. |

## Candidate-specific risks

- **CEF 156:** lowest unknowns because local packages + CREDITS/LICENSE already present. Still needs codec/Widevine/patent review before product distribution.
- **Newer CEF:** same license class but new artifacts/credits need re-audit.
- **Direct Chromium:** same license class but highest audit burden because we would produce/select the build config ourselves.

## Flags requiring qualified legal review

- Proprietary codec patent exposure (H.264/AAC/etc.) for target jurisdictions.
- Widevine CDM licensing/redistribution if ever considered.
- Final third-party notice packaging for shipped binary.
- Any future combination with GPL-3.0 code/assets (must remain none).
