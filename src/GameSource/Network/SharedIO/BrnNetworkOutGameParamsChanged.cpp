// ============================================================================
// b5-decomp/src/GameSource/Network/SharedIO/BrnNetworkOutGameParamsChanged.cpp
// ============================================================================
// BrnNetwork::BrnNetworkModuleIO::NetworkOutGameParamsChanged::Construct.
//
// The console inlines the default construction of the ten round events (three stores each:
// the trigger id = the light-trigger format tag, the landmark count 0 and the event id 0;
// Event::Construct with no landmarks stores exactly those three words), then stamps the
// scalar defaults.

#include "GameSource/Network/SharedIO/BrnNetworkOutGameParamsChanged.h"

namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{
    void NetworkOutGameParamsChanged::Construct()
    {
        // The default handle ARTIST stores (`lis 0x3900`): hull 0, light trigger 0, LightTriggerId::Set(0, 0) folded.
        BrnTraffic::LightTriggerId lTriggerID;
        lTriggerID.Set(0, 0);
        for (s32 liEvent = 0; liEvent < KI_NUM_EVENTS; ++liEvent)
        {
            maEvents[liEvent].Construct(0, lTriggerID, 0, 0);
        }

        // Statement order of the PS3 line table (OutputGameParameters' inlined copy, header lines
        // :1273..:1287): ranked, game mode, previous game mode, security, rounds, vehicle class, runner
        // crashes, boost type, vehicle choice, the three flags, time limit.
        mbRanked            = true;
        meGameMode          = 10;
        mePreviousGameMode  = 18;
        meSecurity          = 0;
        miNumRounds         = 3;
        miVehicleClass      = 9;
        miNumRunnerCrashes  = 3;
        meBoostType         = 0;
        meVehicleChoice     = 0;
        mbInfiniteBoost     = true;
        mbTrafficOn         = true;
        mbTrafficCheckingOn = true;
        miTimeLimit         = 0;
    }
}
}
