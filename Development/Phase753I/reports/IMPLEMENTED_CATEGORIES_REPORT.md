# Implemented Categories Report
- Jade-observed category `{31CAF6E4-D6AA-4090-A050-A5AC8972E9EF}` registered under BHO CLSID.
- Purpose: COM component category used by IE/BHO-related registration patterns; exact runtime necessity for IE11 on WS2022 not fully proven by Microsoft doc in this pass.
- ReB0rn implementation: registration script can create category subkey for BHO CLSID (investigated/jade-parity). Not added blindly to DocObject.
- No claim that category alone enables loading; actual effect requires runtime evidence.
