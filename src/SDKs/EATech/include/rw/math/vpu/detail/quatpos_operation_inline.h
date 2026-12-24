#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/quatpos_operation_inline.h: the two matrix conversions DecFIGS DWARF lists
// (:68 QuatPosFromMatrix44Affine, :76 Matrix44AffineFromQuatPos; both in the call list of OrthonormalMatrix::Write / Read).

#include "rw/math/vpu/matrix44affine_operation.h"            // Matrix44AffineFromQuaternion
#include "vendor/renderware/physics/JointFrames.hpp"         // QuaternionFromMatrix44Affine (its current home)

namespace rw
{
namespace math
{
namespace vpu
{
    // ARTIST TrafficEntitySerialiser::WriteAsQuatPos 0x82658B60..0x82658D40: the quaternion is built and stored, then the
    // matrix's fourth row is copied whole.
    __forceinline QuatPos QuatPosFromMatrix44Affine(Matrix44Affine::InParam mat)
    {
        return QuatPos(QuaternionFromMatrix44Affine(mat), mat.wAxis);
    }

    // ARTIST SoundSerialiser::ReadAsQuatPos 0x82653534..0x826535F0: the three rows of the quaternion, the position as the fourth.
    __forceinline Matrix44Affine Matrix44AffineFromQuatPos(QuatPos::InParam qp)
    {
        Matrix44Affine result = Matrix44AffineFromQuaternion(qp.quat);
        result.wAxis = qp.pos;
        return result;
    }
}
}
}
