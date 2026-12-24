#pragma once

// CgsHermiteSpline.h (DWARF GameShared/GameClasses/Geometric/Primitives). ARTIST keeps nothing of the class but the
// start-up initializers of its two basis matrices: no function of it survives the link.

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"

namespace CgsGeometric
{
    struct HermiteSpline
    {
    private:
        static const rw::math::vpu::Matrix44 kBasis;          // DWARF :68
        static const rw::math::vpu::Matrix44 kTangentBasis;   // DWARF :69

        rw::math::vpu::Matrix44 mMatrix;          // DWARF :71
        rw::math::vpu::Matrix44 mTangentMatrix;   // DWARF :72
    };
}
