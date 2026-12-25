#pragma once

#include "types.hpp"

// The tuning constants at the top of BrnCrashModule.cpp (DWARF :29..:51), shared by the files the x360 tree splits that source into. ARTIST's
// world unit holds them as one run in this order, 0x820CA598..0x820CA5D0.
namespace BrnWorld
{
    const f32 KF_CRASH_TIME_ENDING_THRESHOLD              = 0.25f;   // :29, 0x820CA598
    const f32 KF_STANDARD_CRASH_REMAIN_SECONDS            = 3.5f;    // :30, 0x820CA59C
    const f32 KF_CHECK_CRASH_REMAIN_SECONDS               = 8.0f;    // :31, 0x820CA5A0
    const f32 KF_SPONTANEOUS_CRASH_REMAIN_SECONDS         = 8.0f;    // :32, 0x820CA5A4
    const f32 KF_NETWORK_CRASH_TIMEOUT                    = 20.0f;   // :35, 0x820CA5A8
    const f32 KF_PLAYER_CAR_RESET_SECONDS_NORMAL          = 4.0f;    // :37, 0x820CA5AC
    const f32 KF_PLAYER_CAR_RESET_SECONDS_SHORT           = 3.0f;    // :38, 0x820CA5B0
    const f32 KF_AI_CAR_RESET_SECONDS_NORMAL              = 4.5f;    // :39, 0x820CA5B4
    const f32 KF_AI_CAR_RESET_SECONDS_FAST                = 2.0f;    // :40, 0x820CA5B8
    const f32 KF_MAX_CAR_IDLE_TIME_FOR_CRASH_EXTENSION    = 1.0f;    // :43, 0x820CA5BC
    const f32 KF_MIN_SPEED_FOR_CRASH_TIME_EXTENSION       = 6.5f;    // :44, 0x820CA5C0
    const f32 KF_MIN_ANGULAR_SPEED_TIME_EXTENSION         = 1.5f;    // :45, 0x820CA5C4
    const s32 KI_LIMITED_CRASH_TIME_EXTENSIONS            = 3;       // :46
    const s32 KI_MAX_CRASH_TIME_EXTENSIONS                = 10;      // :47
    const f32 KF_TIME_EXTENSION_SECONDS                   = 1.0f;    // :48, 0x820CA5C8
    const f32 KF_PLAYER_TOTALLED_CRASH_TIME               = 60.0f;   // :49, 0x820CA5CC
    const f32 KF_MIN_TRAFFIC_OFFSCREEN_TIME_FOR_CLEARUP   = 1.0f;    // :51, 0x820CA5D0
}
