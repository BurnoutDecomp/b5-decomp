#pragma once

#include "types.hpp"
#include "rw/math/vpu/types.h"   // Vector2 (K_WORLD_ORIGIN)

// SharedClasses/BrnSharedConstants.h - cross-system shared constants + the BrnUpdateSet
// bitmask type. Recovered from the DecFIGS DWARF (SharedClasses/BrnSharedConstants.h);
// populated incrementally (the full constant set is added as the systems that use them are
// reconstructed).

// BrnUpdateSet - a u16 bitmask selecting which simulation sub-systems run this frame
// (built by BrnGameModule::ConstructUpdateSet / ConstructUpdateSetFromFsm).
typedef u16 BrnUpdateSet;

// DWARF BrnSharedConstants.h:60/:61: the world rectangle the district and ambience maps cover (x/z). Internal linkage:
// each unity fills its own copy at start-up (ARTIST 0x82C4B3D8 / 0x82C4B418 for the entity unity's).
const rw::math::vpu::Vector2 K_WORLD_ORIGIN(-4208.0f, -3846.0f);   // 0x8200D4EC, 0x8200D4E8
const rw::math::vpu::Vector2 K_WORLD_SIZE(8270.0f, 6101.0f);       // 0x8200D4F4, 0x8200D4F0
