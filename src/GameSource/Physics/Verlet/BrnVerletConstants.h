#pragma once

// BrnVerletConstants.h (DWARF GameSource/Physics/Verlet, global namespace). Grown by need: only the gravity vector, which every
// includer fills at start-up.

#include "types.hpp"
#include "rw/math/vpu/types.h"

// DWARF :16, LegacySrc gives the value. ARTIST 0x82C5B6E0 stores 0.0f, -10.0f, 0.0f and integer 0 in w.
static const rw::math::vpu::Vector3 K_GRAVITY(0.0f, -10.0f, 0.0f);
