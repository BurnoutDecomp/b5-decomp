#pragma once

// BrnVerletConstants.h (DWARF GameSource/Physics/Verlet, global namespace). Grown by need: the gravity vector, which every includer
// fills at start-up, and the normal tolerance.

#include "types.hpp"
#include "rw/math/vpu/types.h"

// DWARF :16. ARTIST 0x82C5B6E0 stores 0.0f, -10.0f, 0.0f and integer 0 in w.
static const rw::math::vpu::Vector3 K_GRAVITY(0.0f, -10.0f, 0.0f);
const f32 KF_VECTOR_NORMALISED_TOLERANCE = 0.01f;   // DWARF BrnVerletConstants.h:21, ARTIST 0x820BA710
