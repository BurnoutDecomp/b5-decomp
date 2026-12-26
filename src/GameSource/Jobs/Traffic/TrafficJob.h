#pragma once

// GameSource/Jobs/Traffic/TrafficJob.h -- BrnTraffic::TrafficJob, the per-worker job object.
// ARTIST's Traffic.cpp and TrafficJob.cpp both start with the two constants of BrnWorldSharedConstants.h, the vehicle constant
// and the three of BrnTrafficConstants.h (CRT slots 0x82CD3A98..0x82CD3AAC and 0x82CD3AB0..0x82CD3AC4), and nothing else.

#include "types.hpp"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/Jobs/Traffic/TrafficCommon.h"        // BrnTraffic::JobParams
#include "GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.h" // BrnTraffic::UpdateVehiclesJob (embedded by value)

namespace BrnTraffic {

// GameSource/Jobs/Traffic/TrafficJob.cpp -- the per-worker job object. TrafficJobEntry picks
// one out of a fixed table by worker id and calls Execute on it. Layout from the X360:
// mpData at +0 (`stw r30, 0(r28)` @0x8291752C) and the embedded UpdateVehiclesJob at +0x80
// (`addi r3, r29, 0x80` @0x829174A0); the console record is 1280 bytes (TrafficJobEntry
// strides the table by 1280 @0x829172E0). ExecuteUpdateVehicles passes the
// workspace at +0x300 even though the current ARTIST worker does not read it.
struct CGS_ALIGN(128) TrafficJob
{
    void Execute(JobParams* lpData);                  // @0x829174B0 (TrafficJob.cpp:51/:69)
    void ExecuteUpdateVehicles(JobParams* lpParams);  // @0x82917420 (TrafficJob.cpp:89)

    JobParams* mpData;                                  // +0x000
    CGS_ALIGN(128) UpdateVehiclesJob mUpdateVehiclesJob; // +0x080
    CGS_ALIGN(128) u8 mau8Workspace[0x200];              // +0x300
};

} // namespace BrnTraffic
