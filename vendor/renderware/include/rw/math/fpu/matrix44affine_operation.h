#pragma once

// rw::math::fpu::Matrix44AffineTemplate's operations (DWARF rw/math/fpu/matrix44affine_operation.h), as far as the custom
// renderers use them: row vectors, so Mult(a, b) applies a first.

#include "rw/math/fpu/matrix44affine.h"
#include "rw/math/fpu/quaternion.h"
#include "rw/math/fpu/vector3_operation.h"

namespace rw
{
namespace math
{
namespace fpu
{
    // :448
    template <class T>
    inline Vector3Template<T> TransformPoint(const Vector3Template<T>& pt, const Matrix44AffineTemplate<T>& matrix)
    {
        return Vector3Template<T>(matrix.xAxis.x * pt.x + matrix.yAxis.x * pt.y + matrix.zAxis.x * pt.z + matrix.wAxis.x,
                                  matrix.xAxis.y * pt.x + matrix.yAxis.y * pt.y + matrix.zAxis.y * pt.z + matrix.wAxis.y,
                                  matrix.xAxis.z * pt.x + matrix.yAxis.z * pt.y + matrix.zAxis.z * pt.z + matrix.wAxis.z);
    }

    // :465, local transformedPoint (:467)
    template <class T>
    inline Vector3Template<T> TransformVector(const Vector3Template<T>& vec, const Matrix44AffineTemplate<T>& matrix)
    {
        Vector3Template<T> transformedPoint = matrix.XAxis() * vec.x;
        transformedPoint += matrix.YAxis() * vec.y;
        transformedPoint += matrix.ZAxis() * vec.z;
        return transformedPoint;
    }

    // :291
    template <class T>
    inline Vector4Template<T> Mult(const Vector4Template<T>& v, const Matrix44AffineTemplate<T>& m)
    {
        // ARTIST sums the four products from the left (fmuls, fmadds, fadds, fadds at 0x82460988..0x824609A0).
        // Rows and lanes are read as members: PS3 0x43F278 holds no line of matrix44affine.h, and DWARF's list of this body names the
        // constructor alone, no X() to W() (the other fpu operations below and quaternion_operation.h likewise).
        return Vector4Template<T>(((v.x * m.xAxis.x + v.y * m.yAxis.x) + v.z * m.zAxis.x) + v.w * m.wAxis.x,
                                  ((v.x * m.xAxis.y + v.y * m.yAxis.y) + v.z * m.zAxis.y) + v.w * m.wAxis.y,
                                  ((v.x * m.xAxis.z + v.y * m.yAxis.z) + v.z * m.zAxis.z) + v.w * m.wAxis.z,
                                  v.w);
    }

    // :60
    template <class T>
    inline Vector4Template<T> operator*(const Vector4Template<T>& v, const Matrix44AffineTemplate<T>& m)
    {
        return Mult(v, m);
    }

    // :302, ARTIST 0x82459E90
    template <class T>
    inline Matrix44AffineTemplate<T> Mult(const Matrix44AffineTemplate<T>& m, const Matrix44AffineTemplate<T>& b)
    {
        return Matrix44AffineTemplate<T>(TransformVector(m.xAxis, b), TransformVector(m.yAxis, b), TransformVector(m.zAxis, b),
                                         TransformPoint(m.wAxis, b));
    }

    // :106
    template <class T>
    inline Matrix44AffineTemplate<T> operator*(const Matrix44AffineTemplate<T>& a, const Matrix44AffineTemplate<T>& b)
    {
        return Mult(a, b);
    }

    // :795, locals :797 / :798
    template <class T>
    inline Matrix44AffineTemplate<T> Matrix44AffineFromTranslation(const Vector3Template<T>& trans)
    {
        const T zero = static_cast<T>(0);
        const T one = static_cast<T>(1);
        return Matrix44AffineTemplate<T>(one, zero, zero, zero, one, zero, zero, zero, one, trans.x, trans.y, trans.z);
    }

    // :983, locals :985..:996. ARTIST 0x82459DB8.
    template <class T>
    inline Matrix44AffineTemplate<T> Matrix44AffineFromQuaternionTranslation(const QuaternionTemplate<T>& q, const Vector3Template<T>& trans)
    {
        const T xx = q.x * q.x;
        const T yy = q.y * q.y;
        const T zz = q.z * q.z;
        const T xy = q.x * q.y;
        const T xz = q.x * q.z;
        const T yz = q.y * q.z;
        const T wx = q.w * q.x;
        const T wy = q.w * q.y;
        const T wz = q.w * q.z;

        const T one = static_cast<T>(1);
        const T two = static_cast<T>(2);

        return Matrix44AffineTemplate<T>(one - two * (yy + zz), two * (xy + wz), two * (xz - wy),
                                         two * (xy - wz), one - two * (xx + zz), two * (yz + wx),
                                         two * (xz + wy), two * (yz - wx), one - two * (xx + yy),
                                         trans.x, trans.y, trans.z);
    }
}
}
}
