#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask4.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS mask4_operation_inline.h:22/29/36. Preserve every mask bit;
// numeric floating-point operations do not define this interface.
inline Mask4 Not(Mask4::InParam value)
{
    VectorIntrinsic result;
    result = __vnor(value.mV, value.mV);
    return Mask4(result);
}
inline Mask4 And(Mask4::InParam a, Mask4::InParam b)
{
    VectorIntrinsic result;
    result = __vand(a.mV, b.mV);
    return Mask4(result);
}
inline Mask4 Or(Mask4::InParam a, Mask4::InParam b)
{
    VectorIntrinsic result;
    result = __vor(a.mV, b.mV);
    return Mask4(result);
}

// DecFIGS mask4_operation_inline.h:66 CompAnyTrue (locals result :68 and anytrueGatheredBytes :69) and :73
// CompAllTrue (locals result :75 and anytrueGatheredBytes :76). ARTIST keeps no out-of-line copy of either
// always_inline function: they expand in the callers (BrnCrashTriangleCache 0x82284BB8..0x82284BE4,
// CgsGeometric::Frustum::IsSphereInFrustum 0x828AF020 and more). The text is the gather of each lane's most significant
// byte through gGatherMostSignificantBytesV4 (0x8327F110: vperm at 0x82284BB8), a word compare with zero (vcmpequw at
// 0x82284BBC) and, for CompAnyTrue, the complement (vnor, 0x82284BC0).
__forceinline MaskScalar CompAnyTrue(Mask4::InParam a)
{
    VectorIntrinsic result;
    {
        VectorIntrinsic anytrueGatheredBytes = __vperm(a.mV, a.mV, detail::gGatherMostSignificantBytesV4);
        result = __vcmpequw(anytrueGatheredBytes, __vspltisw(0));
        result = __vnor(result, result);
    }
    return MaskScalar(result);
}

// CompAllTrue, DWARF mask4_operation_inline.h:73: always_inline in the SDK, no out-of-line copy in ARTIST (the
// IsSphereInFrustum 0x828AF020 expansion); same gather, compared with all-ones instead of zero.
__forceinline MaskScalar CompAllTrue(Mask4::InParam a)
{
    VectorIntrinsic result;
    {
        VectorIntrinsic anytrueGatheredBytes = __vperm(a.mV, a.mV, detail::gGatherMostSignificantBytesV4);
        result = __vcmpequw(anytrueGatheredBytes, __vspltisw(-1));
    }
    return MaskScalar(result);
}
}}}
