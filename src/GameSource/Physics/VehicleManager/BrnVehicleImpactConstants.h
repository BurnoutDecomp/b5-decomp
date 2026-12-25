#pragma once

// The slam and shunt tuning values (DWARF BrnVehicleImpactConstants.h / .cpp). The tables are writable globals in ARTIST's
// .data; their definitions sit in BrnVehicleManager_ImpactHelpers.cpp, beside the functions that read them. The three
// VecFloat limits of the same DWARF header are declared in BrnVehicleManager.h.

#include "types.hpp"

namespace BrnPhysics
{
namespace Vehicle
{
    const f32 KF_SHUNT_SPEED_SCALE = 1.0f;                    // BrnVehicleImpactConstants.h:43, 0x82001C98 (0x825C79BC)

    extern f32 KAF_SLAM_SITUATION_SCALES[4];                  // BrnVehicleImpactConstants.cpp:32, 0x82F2A1A8
    extern f32 KAF_SLAM_RECOVERY_TIMES[4];                    // :41, 0x82F2A1B8
    extern f32 KAF_SLAM_RECOVERY_TIMES_ROAD_RAGE[4];          // :50, 0x82F2A1C8
    extern f32 KAF_SLAM_SITUATION_VULNERABLE_TIMES[4];        // :59, 0x82F2A1D8
    extern f32 KAF_SHUNT_SITUATION_SCALES[4];                 // :68, 0x82F2A1E8
    extern f32 KAF_SHUNT_SITUATION_VULNERABLE_TIMES[4];       // :77, 0x82F2A1F8
    extern f32 KAF_VULNERABILITY_FACTOR[4];                   // :85, 0x82F2A208, by BrnWorld::ERaceCarType
}
}
