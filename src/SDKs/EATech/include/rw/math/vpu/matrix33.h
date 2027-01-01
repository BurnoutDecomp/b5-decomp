#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vector3.h"

namespace rw
{
namespace math
{
namespace fpu { template <typename T> class Matrix33Template; }
namespace vpu
{
    // DecFIGS matrix33.h:26/48..71/131..133. Three genuine vector rows;
    // explicit copy/assignment are independent of the vector value convention.
    class Matrix33
    {
    public:
        // A reference on Xenon, not `typedef const Matrix33 InParam` (DWARF's `IsValid(Matrix33)`): ARTIST's Xenon build loads the
        // rows of an InParam matrix at their use (SimpleVehiclePhysics:: Prepare 0x8262FD38 / 0x8262FDA4: one lvx128 per row inside
        // each row's IsValid test, not three up front), which the by-value copy never gives. bmcheck --header over all 2,378
        // dependents: no function lost.
        typedef const Matrix33& InParam;        typedef Matrix33& OutParam;
        typedef Matrix33& InOutParam;

        // matrix33_type_inline.h:340 (DWARF), no body; always_inline as the file's other members. ARTIST needs it: a matrix built by a plain
        // inline constructor counts as known to other code, and its rows go through memory. IsOrthogonal3x3's matrix product stays in
        // registers (VehicleDriver::UpdateVehicle 0x825D7290, DetachedPartManager::MakePartPhysical 0x82626E30).
        __forceinline Matrix33() {}
        // DWARF matrix33_type_inline.h:345 (PS3 lines :349..:351): the rows are assigned in the body.
        Matrix33(const Matrix33& m)
        {
            xAxis = m.xAxis;
            yAxis = m.yAxis;
            zAxis = m.zAxis;
        }
        Matrix33(Vector3::InParam row0, Vector3::InParam row1, Vector3::InParam row2)
            : xAxis(row0), yAxis(row1), zAxis(row2) {}
        Matrix33(VectorIntrinsicInParam row0, VectorIntrinsicInParam row1,
                 VectorIntrinsicInParam row2)
            : xAxis(row0), yAxis(row1), zAxis(row2) {}
        // DecFIGS matrix33.h:54: the nine-element constructor, row by row (the SDK's Matrix33FromAxisRotationAngle and
        // the X / Y / Z rotation builders pass VecFloat expressions to it, which convert to the const float& parameters).
        Matrix33(const float& m00, const float& m01, const float& m02,
                 const float& m10, const float& m11, const float& m12,
                 const float& m20, const float& m21, const float& m22)
        {
            // One assignment per row: ARTIST FastMatrix33FromEulerXYZ stores the finished second row before it loads the first (0x8227E964).
            xAxis = Vector3(m00, m01, m02);
            yAxis = Vector3(m10, m11, m12);
            zAxis = Vector3(m20, m21, m22);
        }

        // DWARF detail/matrix33_type_inline.h:82 (PS3 lines :23..:25): the scalar matrix, row by row.
        template <typename T>
        Matrix33(const rw::math::fpu::Matrix33Template<T>& m)
            : xAxis(m.GetX()), yAxis(m.GetY()), zAxis(m.GetZ()) {}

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
        // DecFIGS matrix33.h:63: each row is a copy of the SDK's unit-axis constant, as Matrix44::SetIdentity
        // reads them. ARTIST DeformableObject::UpdateWheels 0x82625F00 loads the identity rows of its
        // GetOrthogonalError from 0x82181500 / 0x82181510 / 0x82181520.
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
