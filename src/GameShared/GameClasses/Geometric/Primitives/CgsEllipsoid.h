#pragma once

// CgsEllipsoid.h (DWARF GameShared/GameClasses/Geometric/Primitives). The Ellipsoid class itself waits for a user outside
// BrnVehicleCollisionPredictor.cpp, where ARTIST inlines it.

#include "types.hpp"
#include "rw/math/vpu/types.h"

namespace CgsGeometric
{
    // DWARF :88. ARTIST 0x82C5B628 splats 0.0001f.
    const rw::math::vpu::VecFloat KVF_MIN_DIST(0.0001f);
}
