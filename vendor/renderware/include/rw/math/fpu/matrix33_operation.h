#pragma once

// rw::math::fpu 3x3 matrix operations (DWARF SDKs/EATech/include/rw/math/fpu/matrix33_operation.h). The matrix product Mult and its
// operator stand with the class in RwMathVectorTemplates.h.

#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // Vector3Template, Matrix33Template
#include "rw/math/fpu/trig.h"                                              // SinCos

namespace rw
{
namespace math
{
namespace fpu
{
    // matrix33_operation.h:803 (ARTIST 0x823FF3F8): the rotation about +Y for row vectors.
    template <class T>
    inline Matrix33Template<T> Matrix33FromYRotationAngle(T angle)
    {
        T s, c;                                  // :805
        SinCos(angle, s, c);
        const T zero = static_cast<T>(0);        // :807
        const T one = static_cast<T>(1);         // :808
        return Matrix33Template<T>(c, zero, -s,
                                   zero, one, zero,
                                   s, zero, c);
    }

    // matrix33_operation.h:1241 (DWARF) -- the row vector times the matrix. CrashNavIconRenderer::RotatateRect 0x8245DD28 turns
    // each corner with it (0x8245DDB0..0x8245DDEC).
    template <class T>
    inline Vector3Template<T> operator*(const Vector3Template<T>& v, const Matrix33Template<T>& m)
    {
        return Vector3Template<T>(v.X() * m.GetX().X() + v.Y() * m.GetY().X() + v.Z() * m.GetZ().X(),
                                  v.X() * m.GetX().Y() + v.Y() * m.GetY().Y() + v.Z() * m.GetZ().Y(),
                                  v.X() * m.GetX().Z() + v.Y() * m.GetY().Z() + v.Z() * m.GetZ().Z());
    }
}
}
}
