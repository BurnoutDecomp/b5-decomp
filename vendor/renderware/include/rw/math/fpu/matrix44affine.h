#pragma once

// rwmath 1.02.00 rw/math/fpu/matrix44affine.h: the scalar affine transform. DecFIGS DWARF
// (dwarfdump/SDKs/EATech/include/rw/math/fpu/matrix44affine.h) gives the four public rows (:342..:345, twelve floats, 0x30 bytes)
// and the members below with their lines.

#include "rw/math/vpu/types.h"
#include "rw/math/fpu/vector3_operation.h"   // Vector3Template

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T>
    class Matrix44AffineTemplate
    {
    public:
        void Set(T m0, T m1, T m2, T m3, T m4, T m5, T m6, T m7, T m8, T m9, T m10, T m11)   // :50
        {
            xAxis.Set(m0, m1, m2);
            yAxis.Set(m3, m4, m5);
            zAxis.Set(m6, m7, m8);
            wAxis.Set(m9, m10, m11);
        }

        // :108. ARTIST reads the twelve lanes, then stores them (TrafficEntitySerialiser::WritePhysicsInfo 0x8265B648..0x8265B6AC).
        explicit Matrix44AffineTemplate(const vpu::Matrix44Affine& m)
        {
            xAxis = Vector3Template<T>(m.xAxis.GetX(), m.xAxis.GetY(), m.xAxis.GetZ());
            yAxis = Vector3Template<T>(m.yAxis.GetX(), m.yAxis.GetY(), m.yAxis.GetZ());
            zAxis = Vector3Template<T>(m.zAxis.GetX(), m.zAxis.GetY(), m.zAxis.GetZ());
            wAxis = Vector3Template<T>(m.wAxis.GetX(), m.wAxis.GetY(), m.wAxis.GetZ());
        }
        Matrix44AffineTemplate() {}                                                            // :110
        Matrix44AffineTemplate(const Vector3Template<T>& row0, const Vector3Template<T>& row1, const Vector3Template<T>& row2,
                               const Vector3Template<T>& row3)                                  // :113
            : xAxis(row0), yAxis(row1), zAxis(row2), wAxis(row3) {}
        Matrix44AffineTemplate(T m0, T m1, T m2, T m3, T m4, T m5, T m6, T m7, T m8, T m9, T m10, T m11)   // :123
        {
            xAxis.Set(m0, m1, m2);
            yAxis.Set(m3, m4, m5);
            zAxis.Set(m6, m7, m8);
            wAxis.Set(m9, m10, m11);
        }

        Vector3Template<T>& XAxis() { return xAxis; }                                          // :239..:242
        Vector3Template<T>& YAxis() { return yAxis; }
        Vector3Template<T>& ZAxis() { return zAxis; }
        Vector3Template<T>& WAxis() { return wAxis; }
        const Vector3Template<T>& XAxis() const { return xAxis; }                              // :244..:247
        const Vector3Template<T>& YAxis() const { return yAxis; }
        const Vector3Template<T>& ZAxis() const { return zAxis; }
        const Vector3Template<T>& WAxis() const { return wAxis; }

        Vector3Template<T> xAxis;   // :342
        Vector3Template<T> yAxis;   // :343
        Vector3Template<T> zAxis;   // :344
        Vector3Template<T> wAxis;   // :345
    };

    typedef Matrix44AffineTemplate<float> Matrix44Affine;
}
}
}
