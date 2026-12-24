#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask3.h"

namespace rw { namespace math { namespace vpu {
// The bit-wise mask operations, the Mask4 set (mask4_operation_inline.h:22 / :29 / :36; DecFIGS's
// mask3_operation_inline.h places CompAllTrue at :73, the same slot as Mask4's, so the file has the same
// layout). Preserve every mask bit; numeric floating-point operations do not define this interface.
inline Mask3 Not(Mask3::InParam value)
{ return Mask3(__vnor(value.mV, value.mV)); }
inline Mask3 And(Mask3::InParam a, Mask3::InParam b)
{ return Mask3(__vand(a.mV, b.mV)); }
inline Mask3 Or(Mask3::InParam a, Mask3::InParam b)
{ return Mask3(__vor(a.mV, b.mV)); }

// CompAllTrue, DWARF mask3_operation_inline.h:73: the Mask4 text (mask4_operation_inline.h:73) with the three-lane
// gather control: ARTIST Camera::ValidateTransformWithDebugInfo 0x8220AB7C / 0x8220AB80 (vperm through 0x8327F0E0,
// then vcmpequw against all-ones).
__forceinline MaskScalar CompAllTrue(Mask3::InParam a)
{
    VectorIntrinsic result;
    {
        VectorIntrinsic anytrueGatheredBytes = __vperm(a.mV, a.mV, detail::gGatherMostSignificantBytesV3);
        result = __vcmpequw(anytrueGatheredBytes, __vspltisw(-1));
    }
    return MaskScalar(result);
}
}}}
