#pragma once

// PhysicsConstants.h (DWARF GameSource/PhysicsConstants.h, global namespace). Grown by need: the scalar gravity.

#include "types.hpp"

// DWARF :78 (0x411CF5C3). Two units of ARTIST hold this word beside BrnPhysics::Vehicle::KF_GRAVITY, whose start-up reader takes the
// other one: BrnTrafficUnity (0x820BA3FC, 0x820BA4A0; reader 0x82C660A0), where 0x8271F3FC loads -0.5f * KF_GRAVITY (0x820BD6C0), and
// BrnPhysicsUnity (0x8208C310, 0x8208C33C; reader 0x82C59D78), where 0x825ADCD4 loads -KF_GRAVITY (0x82013AB8).
const f32 KF_GRAVITY = 9.81000042f;
