#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vector3.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // DecFIGS matrix33.h:26/48..71/131..133. Three genuine vector rows;
    // explicit copy/assignment are independent of the vector value convention.
    class Matrix33
    {
    public:
        // A reference on Xenon: the reference header is the PS3 text (`typedef const Matrix33 InParam`, DWARF's
        // `IsValid(Matrix33)`), but ARTIST's Xenon build loads the rows of an InParam matrix at their use (SimpleVehiclePhysics::
        // Prepare 0x8262FD38 / 0x8262FDA4: one lvx128 per row inside each row's IsValid test, not three up front), which the by-value
        // copy never gives. bmcheck --header over all 2,378 dependents: no function lost.
        typedef const Matrix33& InParam;        typedef Matrix33& OutParam;
        typedef Matrix33& InOutParam;

        Matrix33() {}
        Matrix33(const Matrix33& m)
            : xAxis(m.xAxis), yAxis(m.yAxis), zAxis(m.zAxis) {}
        Matrix33(Vector3::InParam row0, Vector3::InParam row1, Vector3::InParam row2)
            : xAxis(row0), yAxis(row1), zAxis(row2) {}
        Matrix33(VectorIntrinsicInParam row0, VectorIntrinsicInParam row1,
                 VectorIntrinsicInParam row2)
            : xAxis(row0), yAxis(row1), zAxis(row2) {}

        Matrix33& operator=(const Matrix33& m)
        {
            xAxis.mV = m.xAxis.mV;
            yAxis.mV = m.yAxis.mV;
            zAxis.mV = m.zAxis.mV;
            return *this;
        }
        void SetZero()
        {
            xAxis.mV = __vspltisw(0);
            yAxis.mV = xAxis.mV;
            zAxis.mV = xAxis.mV;
        }
        // DecFIGS matrix33.h:63 (the reference header's matrix33_type_inline.h): each row is a copy of the SDK's
        // unit-axis constant, as Matrix44::SetIdentity reads them. ARTIST DeformableObject::UpdateWheels
        // 0x82625F00 loads the identity rows of its GetOrthogonalError from 0x82181500 / 0x82181510 / 0x82181520.
        void SetIdentity()
        {
            xAxis.mV = ::rw::math::vpu::detail::gIVector;
            yAxis.mV = ::rw::math::vpu::detail::gJVector;
            zAxis.mV = ::rw::math::vpu::detail::gKVector;
        }
        void Set(Vector3::InParam row0, Vector3::InParam row1, Vector3::InParam row2)
        {
            xAxis.mV = row0.mV;
            yAxis.mV = row1.mV;
            zAxis.mV = row2.mV;
        }

        Vector3& GetX() { return xAxis; }
        Vector3& GetY() { return yAxis; }
        Vector3& GetZ() { return zAxis; }
        const Vector3& GetX() const { return xAxis; }
        const Vector3& GetY() const { return yAxis; }
        const Vector3& GetZ() const { return zAxis; }
        Vector3& XAxis() { return xAxis; }
        Vector3& YAxis() { return yAxis; }
        Vector3& ZAxis() { return zAxis; }
        const Vector3& XAxis() const { return xAxis; }
        const Vector3& YAxis() const { return yAxis; }
        const Vector3& ZAxis() const { return zAxis; }
        Vector3& Right() { return xAxis; }
        Vector3& Up() { return yAxis; }
        Vector3& At() { return zAxis; }
        const Vector3& Right() const { return xAxis; }
        const Vector3& Up() const { return yAxis; }
        const Vector3& At() const { return zAxis; }

        Vector3 xAxis, yAxis, zAxis;
    };
}
}
}
