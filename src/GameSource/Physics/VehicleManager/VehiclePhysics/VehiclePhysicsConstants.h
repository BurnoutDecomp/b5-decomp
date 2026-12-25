#pragma once

// File-scope scalars of ARTIST's VehiclePhysics.cpp (DWARF VehiclePhysics.cpp:86..:100, 0x8208FAD8..0x8208FAE8). They stand in
// a header because RaceCarPhysics.cpp, which follows VehiclePhysics.cpp in the unity, reads the force offset and also compiles alone.

#include "types.hpp"

namespace BrnPhysics
{
namespace Vehicle
{
    const f32 KF_MINIMUM_SLAM_OR_RAM_FORCE = 0.1f;              // :86  0x8208FAD8
    const f32 KF_WALL_CONTACT_TIME_SECONDS = 0.4f;              // :91  0x8208FADC
    const f32 KF_FORCE_APPLICATION_OFFSET = 4.0f;               // :94  0x8208FAE0
    const f32 KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_Z = -0.1f;   // :99  0x8208FAE4
    const f32 KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_VEL = 1.0f;  // :100 0x8208FAE8
}
}
