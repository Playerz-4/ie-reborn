#pragma once
#include <guiddef.h>

namespace phase75::atl {

// Existing BHO CLSID (preserved). Do not reuse for DocObject.
inline const CLSID CLSID_RebornBhoAtl = {0xd7a4b8c1, 0x6d31, 0x4f2a, {0x9e, 0x55, 0x10, 0x0, 0x0, 0x0, 0x0, 0x1}};
// New ReB0rn ActiveX DocObject CLSID (separate component; verified no repo collision).
inline const CLSID CLSID_RebornDocObject = {0xd7a4b8c1, 0x6d31, 0x4f2a, {0x9e, 0x55, 0x10, 0x0, 0x0, 0x0, 0x0, 0x2}};

} // namespace phase75::atl
