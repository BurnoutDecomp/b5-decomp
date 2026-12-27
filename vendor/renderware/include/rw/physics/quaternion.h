#pragma once

#include "types.hpp"             // f32
#include "rw/math/vpu/types.h"   // rw::math::vpu::{Quaternion, Vector3, Matrix33}

namespace rw
{
namespace physics
{

// The Hamilton product a * b, ARTIST 0x82BC55E8..0x82BC568C: the fused cross product, b by the real part of a, a by the real part
// of b, then the real lane. The name is ours.
__forceinline rw::math::vpu::Quaternion Multiply(rw::math::vpu::Quaternion::InParam a, rw::math::vpu::Quaternion::InParam b)
{
    using namespace rw::math::vpu;
    const VectorIntrinsic q0 = a.mV;
    const VectorIntrinsic q1 = b.mV;
    const VectorIntrinsic w0 = __vspltw(q0, 3);
    const VectorIntrinsic w1 = __vspltw(q1, 3);
    VectorIntrinsic cross = Cross(Vector3(q0), Vector3(q1)).mV;
    cross = __vmaddfp(q1, w0, cross);
    cross = __vmaddfp(q0, w1, cross);
    const VectorIntrinsic real = __vsubfp(__vmulfp(w0, w1), __vmsum3fp(q0, q1));
    return rw::math::vpu::Quaternion(__vrlimi(cross, real, 1, 1));
}

// The quaternion the jacobian builders keep on their stack: four floats (0x82BC3ECC..0x82BC3EE4 reads them one by one), sixteen
// byte aligned, copied as two doublewords (0x82BC56B0..0x82BC56CC). ARTIST names the class through UnitQuaternionToMatrix; the
// member names are ours.
class CGS_ALIGN(16) Quaternion
{
public:
    Quaternion() {}
    explicit Quaternion(const rw::math::vpu::Quaternion& q) { *this = reinterpret_cast<const Quaternion&>(q); }

    // @ 0x82BC3EC0: the rotation basis of this (assumed unit) quaternion, right / up / at, each row's w lane 0. The matrix comes
    // back through the hidden pointer in r3, the quaternion is r4 (0x82BC56D4..0x82BC56DC).
    rw::math::vpu::Matrix33 UnitQuaternionToMatrix() const;

    f32 x, y, z, w;
};

// ARTIST 0x82BC3EC0. The nine products are scalar, each triple is doubled in a vector register (one 2.0f per triple, 0x82BC3EF8..
// 0x82BC3F08), and the sums are scalar again. An inline that is not expanded: JointJacobian::Build keeps its floats in f28..f31
// over the calls (0x82BC4494..0x82BC44D4).
inline rw::math::vpu::Matrix33 Quaternion::UnitQuaternionToMatrix() const
{
    using rw::math::vpu::VecFloat;
    using rw::math::vpu::Vector3;

    Vector3 squares = Vector3(x * x, y * y, z * z) * VecFloat(2.0f);
    Vector3 spins   = Vector3(w * x, w * y, w * z) * VecFloat(2.0f);
    Vector3 crosses = Vector3(x * y, y * z, z * x) * VecFloat(2.0f);

    f32 xx = squares.GetX(), yy = squares.GetY(), zz = squares.GetZ();
    f32 xy = crosses.GetX(), yz = crosses.GetY(), zx = crosses.GetZ();
    f32 wx = spins.GetX(), wy = spins.GetY(), wz = spins.GetZ();

    return rw::math::vpu::Matrix33(Vector3(1.0f - (yy + zz), xy + wz, zx - wy),
                                   Vector3(xy - wz, 1.0f - (zz + xx), yz + wx),
                                   Vector3(wy + zx, yz - wx, 1.0f - (yy + xx)));
}

} // namespace physics
} // namespace rw
