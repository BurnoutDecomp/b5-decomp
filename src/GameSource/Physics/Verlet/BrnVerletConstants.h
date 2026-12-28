#pragma once

// BrnVerletConstants.h (DWARF GameSource/Physics/Verlet, global namespace). Grown by need: the gravity vector, which every includer
// fills at start-up, and the normal tolerance.

#include "types.hpp"
#include "rw/math/vpu/types.h"

// DWARF :16. ARTIST 0x82C5B6E0 stores 0.0f, -10.0f, 0.0f and integer 0 in w.
static const rw::math::vpu::Vector3 K_GRAVITY(0.0f, -10.0f, 0.0f);
const f32 KF_VECTOR_NORMALISED_TOLERANCE = 0.01f;   // DWARF BrnVerletConstants.h:21, ARTIST 0x820BA710
// PLACEHOLDER, not original code. ARTIST keeps this constant at 0x820147CC (and 0x820350DC, 0x8205A954, 0x8206F504,
// 0x8208C5C4, 0x8208F9BC, 0x820BA710, 0x820C3FD4, 0x820C8F04, 0x820CA404, 0x820CDA4C, 0x820F7838) although nothing in it reads
// it through this header; a function of this header must have named it, and no build shows which. This one only keeps the word
// in place and is never called.
inline f32 PlaceholderReader_KF_VECTOR_NORMALISED_TOLERANCE() { return KF_VECTOR_NORMALISED_TOLERANCE; }
