#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/quaternion_operation_inline.h: the Quaternion operation bodies that name rwmath
// constants, plus the four-lane arithmetic they stand on. DecFIGS lists Negate :28, Mult(Quaternion, VecFloat) :35,
// Add :97, Dot :111, Normalize :153, NLerp :205 and IsValid :838 of this header; the remaining bodies follow
// LegacySrc rwmath 1.02.00 vpu/detail/quaternion_operation_inline.h (Dot, MagnitudeSquared, the scalar operators :845 /
// :852, operator+ :1164, QuaternionGetMatrix44AffineRowX / Y / Z :490 / :506 / :522, IsUnit :803).
// The vector forms are the Xenon bodies of the same-named Vector4 operations (detail/vector4_operation_inline.h):
// Dot is the four-lane sum, products are vmaddfp against the zero register.
//
// What each body gives a unit that includes it: IsUnit names SMALL_FLOAT, and the three row accessors name SQRT_2 (they
// scale the quaternion by VecFloat(SQRT_2) so that each product below is already twice the true one); both belong to
// the 13-word run ARTIST holds at the start of every unit's .rdata (0x820DE388). The functions the tree already holds
// for Quaternion in vendor/renderware/include/rw/math/vpu/vector4_operation.h (IsValid, IsSimilar, Normalize) stay there.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // quaternion_operation_inline.h:28 (DWARF)
    __forceinline Quaternion Negate(Quaternion::InParam q)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic signMask;
            signMask = __vspltisw(-1);
            signMask = __vslw(signMask, signMask);
            ret = __vxor(q.mV, signMask);
        }
        return Quaternion(ret);
    }

    // quaternion_operation_inline.h:35 (DWARF)
    __forceinline Quaternion Mult(Quaternion::InParam q, VecFloat::InParam s)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VectorIntrinsic ret;
        ret = __vmaddfp(q.mV, s.mV, __vspltisw(0));
        return Quaternion(ret);
    }

    // quaternion_operation_inline.h:97 (DWARF)
    __forceinline Quaternion Add(Quaternion::InParam a, Quaternion::InParam b)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VectorIntrinsic ret;
        ret = __vaddfp(a.mV, b.mV);
        return Quaternion(ret);
    }

    // quaternion_operation_inline.h:111 (DWARF): the four-lane sum of products, splat to every lane.
    __forceinline VecFloat Dot(Quaternion::InParam a, Quaternion::InParam b)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        return Dot(Vector4(a.mV), Vector4(b.mV));
    }

    __forceinline VecFloat MagnitudeSquared(Quaternion::InParam q)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        return Dot(q, q);
    }

    // quaternion_operation_inline.h:845 / :852 / :1164
    __forceinline Quaternion operator * (Quaternion::InParam v, VecFloat::InParam s)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VectorIntrinsic ret;
        ret = __vmaddfp(v.mV, s.mV, __vspltisw(0));
        return Quaternion(ret);
    }

    __forceinline Quaternion operator * (VecFloat::InParam s, Quaternion::InParam v)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VectorIntrinsic ret;
        ret = __vmaddfp(s.mV, v.mV, __vspltisw(0));
        return Quaternion(ret);
    }

    __forceinline Quaternion operator + (Quaternion::InParam a, Quaternion::InParam b)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        return Add(a, b);
    }

    // quaternion_operation_inline.h:490 / :506 / :522: the matrix rows of a unit quaternion. The quaternion is scaled by
    // sqrt(2) first, so each product of two lanes is already 2 * the true product.
    __forceinline Vector3 QuaternionGetMatrix44AffineRowX(Quaternion::InParam quat)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        Quaternion quatTemp = quat * VecFloat(::rw::math::fpu::SQRT_2);
        VecFloat twoXY = quatTemp.X() * quatTemp.Y();
        VecFloat twoXZ = quatTemp.X() * quatTemp.Z();
        VecFloat twoYY = quatTemp.Y() * quatTemp.Y();
        VecFloat twoZZ = quatTemp.Z() * quatTemp.Z();
        VecFloat twoWY = quatTemp.W() * quatTemp.Y();
        VecFloat twoWZ = quatTemp.W() * quatTemp.Z();
        return Vector3(
            GetVecFloat_One() - twoYY - twoZZ,
            twoXY + twoWZ,
            twoXZ - twoWY
            );
    }

    __forceinline Vector3 QuaternionGetMatrix44AffineRowY(Quaternion::InParam quat)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        Quaternion quatTemp = quat * VecFloat(::rw::math::fpu::SQRT_2);
        VecFloat twoXX = quatTemp.X() * quatTemp.X();
        VecFloat twoXY = quatTemp.X() * quatTemp.Y();
        VecFloat twoYZ = quatTemp.Y() * quatTemp.Z();
        VecFloat twoZZ = quatTemp.Z() * quatTemp.Z();
        VecFloat twoWX = quatTemp.W() * quatTemp.X();
        VecFloat twoWZ = quatTemp.W() * quatTemp.Z();
        return Vector3(
            twoXY - twoWZ,
            GetVecFloat_One() - twoXX - twoZZ,
            twoYZ + twoWX
            );
    }

    __forceinline Vector3 QuaternionGetMatrix44AffineRowZ(Quaternion::InParam quat)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        Quaternion quatTemp = quat * VecFloat(::rw::math::fpu::SQRT_2);
        VecFloat twoXX = quatTemp.X() * quatTemp.X();
        VecFloat twoXZ = quatTemp.X() * quatTemp.Z();
        VecFloat twoYY = quatTemp.Y() * quatTemp.Y();
        VecFloat twoYZ = quatTemp.Y() * quatTemp.Z();
        VecFloat twoWX = quatTemp.W() * quatTemp.X();
        VecFloat twoWY = quatTemp.W() * quatTemp.Y();
        return Vector3(
            twoXZ + twoWY,
            twoYZ - twoWX,
            GetVecFloat_One() - twoXX - twoYY
            );
    }

    // quaternion_operation_inline.h:803
    __forceinline bool IsUnit(Quaternion::InParam q)   // always_inline in the SDK (LegacySrc quaternion_operation_inline.h: `inline __attribute__ ((always_inline))`)
    {
        return IsSimilar(MagnitudeSquared(q), GetVecFloat_One(), VecFloat(::rw::math::fpu::SMALL_FLOAT));
    }
}
}
}
