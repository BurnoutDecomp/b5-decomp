#include "BrnCommonTypes.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "rw/math/vpu/vector4_operation.h"

namespace CgsGraphics
{
    // DecFIGS CgsDispatcherCommands.cpp:1223-1250, ARTIST 0x827EE478.
    bool FrustumTest(const rw::math::vpu::Matrix44& lBoxToClipSpace)
    {
        using rw::math::vpu::GetVector4_One;
        using rw::math::vpu::GetVector4_Zero;
        using rw::math::vpu::Mask4;
        using rw::math::vpu::VecFloat;
        using rw::math::vpu::Vector4;

        const Vector4 I = lBoxToClipSpace.xAxis;
        const Vector4 J = lBoxToClipSpace.yAxis;
        const Vector4 K = lBoxToClipSpace.zAxis;
        const Vector4 T = lBoxToClipSpace.wAxis;
        const VecFloat IW = I.GetW();
        const VecFloat JW = J.GetW();
        const VecFloat KW = K.GetW();
        const VecFloat TW = T.GetW();
        const Vector4 lOffsetForMinimum = Abs(I + IW) + Abs(J + JW) + Abs(K + KW);
        const Vector4 lOffsetForMaximum = Abs(I - IW) + Abs(J - JW) + Abs(K - KW);
        // ARTIST 0x827EE524-0x827EE534 uses unordered rejection on the positive side.
        // The corresponding Vector4 comparison and Mask4 select overloads await SDK recovery.
        const Mask4 lvIsOutsidePositive = Not(Mask4(__vcmpgefp((T + TW).GetVector(), (-lOffsetForMinimum).GetVector())));
        const Mask4 lvIsOutsideNegative(__vcmpgtfp((T - TW).GetVector(), lOffsetForMaximum.GetVector()));
        const Mask4 lvIsOutsideAny = Or(lvIsOutsideNegative, lvIsOutsidePositive);
        const Vector4 lvNewResult(__vsel(GetVector4_Zero().GetVector(), GetVector4_One().GetVector(), lvIsOutsideAny.mV));
        return lvNewResult != GetVector4_Zero();
    }
}
