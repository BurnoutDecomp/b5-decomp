#pragma once

// The namespace-scope constants of BrnAIModule.cpp, for the files this tree splits it into.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS

namespace BrnAI
{
    // DWARF BrnAIModule.cpp:53 / :54 / :64 / :66, slots 0x82CD262C..0x82CD2638, each a speed in mph times the .data 0x82F31928.
    const f32 KF_AI_RESET_ON_TRACK_SPEED       = 120.0f * CgsCore::KF_MPH_TO_MPS;   // 0x82C68500 -> 0x8300D9A4
    const f32 KF_AI_STUCK_RESET_ON_TRACK_SPEED = 60.0f * CgsCore::KF_MPH_TO_MPS;    // 0x82C68520 -> 0x8300DC60
    const f32 KF_RACE_START_NO_FIGHTING_TIME   = 10.0f;                             // DWARF :60, rdata 0x820C4140
    const f32 K_FAST_ENOUGH_TO_ASSUME_STRAIGHT = 30.0f * CgsCore::KF_MPH_TO_MPS;    // 0x82C68540 -> 0x8300D838 (no reader)
    const f32 KF_MIN_SPEED_FOR_AGGRESSION      = 60.0f * CgsCore::KF_MPH_TO_MPS;    // 0x82C68560 -> 0x8300D704
}
