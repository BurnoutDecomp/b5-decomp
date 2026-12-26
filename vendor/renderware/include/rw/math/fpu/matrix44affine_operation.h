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
        return Vector3Template<T>(pt.X() * matrix.XAxis().X() + pt.Y() * matrix.YAxis().X() + pt.Z() * matrix.ZAxis().X() + matrix.WAxis().X(),
                                  pt.X() * matrix.XAxis().Y() + pt.Y() * matrix.YAxis().Y() + pt.Z() * matrix.ZAxis().Y() + matrix.WAxis().Y(),
                                  pt.X() * matrix.XAxis().Z() + pt.Y() * matrix.YAxis().Z() + pt.Z() * matrix.ZAxis().Z() + matrix.WAxis().Z());
    }

    // :465, local transformedPoint (:467)
    template <class T>
    inline Vector3Template<T> TransformVector(const Vector3Template<T>& vec, const Matrix44AffineTemplate<T>& matrix)
    {
        Vector3Template<T> transformedPoint = vec.X() * matrix.XAxis();
        transformedPoint += vec.Y() * matrix.YAxis();
        transformedPoint += vec.Z() * matrix.ZAxis();
        return transformedPoint;
    }

    // :291
    template <class T>
    inline Vector4Template<T> Mult(const Vector4Template<T>& v, const Matrix44AffineTemplate<T>& m)
    {
        // ARTIST sums the four products from the left (fmuls, fmadds, fadds, fadds at 0x82460988..0x824609A0).
        return Vector4Template<T>(((v.X() * m.XAxis().X() + v.Y() * m.YAxis().X()) + v.Z() * m.ZAxis().X()) + v.W() * m.WAxis().X(),
                                  ((v.X() * m.XAxis().Y() + v.Y() * m.YAxis().Y()) + v.Z() * m.ZAxis().Y()) + v.W() * m.WAxis().Y(),
                                  ((v.X() * m.XAxis().Z() + v.Y() * m.YAxis().Z()) + v.Z() * m.ZAxis().Z()) + v.W() * m.WAxis().Z(),
                                  v.W());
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
        return Matrix44AffineTemplate<T>(TransformVector(m.XAxis(), b), TransformVector(m.YAxis(), b), TransformVector(m.ZAxis(), b),
                                         TransformPoint(m.WAxis(), b));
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
        return Matrix44AffineTemplate<T>(one, zero, zero, zero, one, zero, zero, zero, one, trans.X(), trans.Y(), trans.Z());
    }

    // :983, locals :985..:996. ARTIST 0x82459DB8.
    template <class T>
    inline Matrix44AffineTemplate<T> Matrix44AffineFromQuaternionTranslation(const QuaternionTemplate<T>& q, const Vector3Template<T>& trans)
    {
        const T xx = q.X() * q.X();
        const T yy = q.Y() * q.Y();
        const T zz = q.Z() * q.Z();
        const T xy = q.X() * q.Y();
        const T xz = q.X() * q.Z();
        const T yz = q.Y() * q.Z();
        const T wx = q.W() * q.X();
        const T wy = q.W() * q.Y();
        const T wz = q.W() * q.Z();

        const T one = static_cast<T>(1);
        const T two = static_cast<T>(2);

        return Matrix44AffineTemplate<T>(one - two * (yy + zz), two * (xy + wz), two * (xz - wy),
                                         two * (xy - wz), one - two * (xx + zz), two * (yz + wx),
                                         two * (xz + wy), two * (yz - wx), one - two * (xx + yy),
                                         trans.X(), trans.Y(), trans.Z());
    }
}
}
}
