#pragma once

#include "types.hpp"

namespace CgsSystem
{
    class Time;
}

namespace BrnNetwork
{
    // BrnNetworkRounder.h:30 / :31 (DWARF): the network time / distance accuracy every message includer sees. Values from the
    // BrnNetworkMessageUnity compile unit's constant list ([58,218,116,14] = 1/600, [59,163,215,10] = 0.005) and ARTIST's
    // .rdata words 0x8208550C / 0x82085510 (the finish-time and distance resolutions PlayerFinishedRoundMessage passes).
    const f32 KF_NETWORK_TIME_ACCURACY     = 1.0f / 600.0f;
    const f32 KF_NETWORK_DISTANCE_ACCURACY = 0.005f;

    struct NetworkRounder
    {
        static void RoundFloatToAccuracy(f32* lpfFloat, f32 lfAccuracy);
        static void RoundDistanceToNetworkAccuracy(f32* lpfDistance);
        static void RoundTimeToNetworkAccuracy(CgsSystem::Time* lpTime);
    };
}
