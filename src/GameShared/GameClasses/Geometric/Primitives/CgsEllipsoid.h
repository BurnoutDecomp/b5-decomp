#pragma once

// CgsEllipsoid.h (DWARF GameShared/GameClasses/Geometric/Primitives). The Ellipsoid class itself waits for a user outside
// BrnVehicleCollisionPredictor.cpp, where ARTIST inlines it.

#include "types.hpp"
#include "rw/math/vpu/types.h"

namespace CgsGeometric
{
    // DWARF :88. ARTIST 0x82C5B628 splats 0.0001f.
    const rw::math::vpu::VecFloat KVF_MIN_DIST(0.0001f);

    // DWARF CgsEllipsoid.h:38: a transform, and the half extents along its axes.
    class Ellipsoid
    {
    public:
        void Set(rw::math::vpu::Matrix44Affine lTransform, rw::math::vpu::Vector3 lHalfExtents)   // :44
        {
            mTransform   = lTransform;
            mHalfExtents = lHalfExtents;
        }

        const rw::math::vpu::Matrix44Affine GetTransform() const { return mTransform; }     // :47
        const rw::math::vpu::Vector3        GetHalfExtents() const { return mHalfExtents; } // :50

    private:
        rw::math::vpu::Matrix44Affine mTransform;     // :54
        rw::math::vpu::Vector3        mHalfExtents;   // :55
    };

    typedef const Ellipsoid& EllipsoidArg;            // :58
}
