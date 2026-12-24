#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/matrix44affine_operation_inline.h: the comparisons of two affine transforms. DecFIGS DWARF
// declares :203 IsSimilar(Matrix44Affine, Matrix44Affine, VecFloat); it has no operator== of two affines, whose only user is X360 code. The header's other bodies are in
// vendor/renderware/include/rw/math/vpu/matrix44affine_operation.h.

#include "rw/math/vpu/types.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_inline.h"             // operator==(Vector3)
#include "SDKs/EATech/include/rw/math/vpu/detail/vector_intrinsic_operation_inline.h"    // _asmIsSimilarV3, four rows

namespace rw
{
namespace math
{
namespace vpu
{
    // The four row comparisons are all evaluated and joined: ARTIST TrafficEntitySerialiser::WritePhysicsInfo 0x8265B088..0x8265B138
    // (vcmpeqfp. x4, then the four CR6 bits through `and`).
    __forceinline bool operator ==(Matrix44Affine::InParam a, Matrix44Affine::InParam b)
    {
        return (a.xAxis == b.xAxis) & (a.yAxis == b.yAxis) & (a.zAxis == b.zAxis) & (a.wAxis == b.wAxis);
    }

    // The tolerance defaults to SMALL_FLOAT, as the Vector3 form's does (0x8209D7B0 in the replay unit's constant run).
    __forceinline bool IsSimilar(Matrix44Affine::InParam a, Matrix44Affine::InParam b,
                                 VecFloat::InParam epsilon = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return _asmIsSimilarV3(a.xAxis.mV, a.yAxis.mV, a.zAxis.mV, a.wAxis.mV,
                               b.xAxis.mV, b.yAxis.mV, b.zAxis.mV, b.wAxis.mV, epsilon.mV);
    }
}
}
}
