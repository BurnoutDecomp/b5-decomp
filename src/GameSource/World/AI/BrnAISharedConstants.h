#pragma once

// BrnAI shared constants/enumerations. Enumerator names/values recovered from the
// DecFIGS DWARF (BrnAISharedConstants.h). This home currently provides the enums the
// reconstructed AI-module IO request/result types reference; sibling AI enums/constants
// are added additively by their own consumers.

#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS

namespace BrnAI
{
    // DWARF :33, ARTIST 0x8208F87C.
    const f32 KF_AI_MAX_SPEED_MULTIPLIER = 1.2f;
    // DWARF :34, ARTIST 0x820C3D90 and 0x8208F880.
    const f32 KF_AI_MAX_BOOST_SPEED_MULTIPLIER = 1.1f;
    // DWARF :36, ARTIST 0x820C3D94. The race balancing's two graph tests name it; the compiler loads the pooled 80.0 (0x82004A18) for them
    // and keeps this word in the unit's constants without a reader.
    const f32 KF_IN_FRONT_OF_PLAYER_DISTANCE = 80.0f;
    // DWARF BrnAISharedConstants.h:38. ARTIST 0x82C4C458 multiplies 80.0f (0x82004A18) by KF_MPH_TO_MPS (0x82F31928).
    const f32 KF_RAM_SLOW_PLAYER_WHEN_AGGRESSIVE = 80.0f * CgsCore::KF_MPH_TO_MPS;

    // DWARF BrnAISharedConstants.h:40 -- how an AI car should be reset back onto the track.
    enum EResetType
    {
        E_RESET_TYPE_INVALID                  = 0,
        E_RESET_TYPE_STANDARD                 = 1,
        E_RESET_TYPE_BEHIND_PLAYER            = 2,
        E_RESET_TYPE_BEHIND_PLAYER_ROAD_RAGE  = 3,
        E_RESET_TYPE_AHEAD_PLAYER_ON_COMING   = 4,
        E_RESET_TYPE_FROM_TURNINGS_ROAD_RAGE  = 5,
        E_RESET_TYPE_BEHIND_PLAYER_RACE_START = 6,
        E_RESET_TYPE_AWAY_FROM_PLAYER         = 7,
        E_RESET_TYPE_COUNT                    = 8,
    };

    // DWARF BrnAISharedConstants.h:100 -- the route-finding/game-mode discriminator an AI car
    // runs under. AICar stores this at AICar+0x14C0; the aggression state machine reads it to
    // decide RACE vs ROAD_RAGE vs PURSUIT vs MARKED_MAN behaviour (BrnAIAggression bodies
    // compare it to 1/2/3/6).
    enum ERouteFindingStyle
    {
        E_ROUTE_FINDING_FREE_ROAM       = 0,
        E_ROUTE_FINDING_RACE            = 1,
        E_ROUTE_FINDING_ROAD_RAGE       = 2,
        E_ROUTE_FINDING_PURSUIT         = 3,
        E_ROUTE_FINDING_AVOID_PLAYER    = 4,
        E_ROUTE_FINDING_ALWAYS_STRAIGHT = 5,
        E_ROUTE_FINDING_MARKED_MAN      = 6,
        E_ROUTE_FINDING_COUNT           = 7,
    };

    // DWARF BrnAISharedConstants.h:112 -- the per-frame behaviour an AI car is running. Stored
    // at AICar+0x14B4 (the previous one at +0x14B8); AICar::SetBehaviour asserts the new value is
    // in [0, E_AI_BEHAVIOUR_COUNT). Enumerator names/values are the DecFIGS DWARF.
    enum EAIBehaviour
    {
        E_AI_BEHAVIOUR_STOP            = 0,
        E_AI_BEHAVIOUR_ROLLING_START   = 1,
        E_AI_BEHAVIOUR_DRIVE_THRU      = 2,
        E_AI_BEHAVIOUR_CRUISING        = 3,
        E_AI_BEHAVIOUR_FIGHTING        = 4,
        E_AI_BEHAVIOUR_QUICK_TURN      = 5,
        E_AI_BEHAVIOUR_SLOW_TURN       = 6,
        E_AI_BEHAVIOUR_CRASHING        = 7,
        E_AI_BEHAVIOUR_DONUT           = 8,
        E_AI_BEHAVIOUR_POST_RACE_WIN   = 9,
        E_AI_BEHAVIOUR_POST_RACE_LOSE  = 10,
        E_AI_BEHAVIOUR_COUNT           = 11,
    };

    // DWARF BrnAISharedConstants.h:92 -- whether an AI car is currently active and in range of
    // the player. Stored at AICar+0x14C8; the aggression machine treats any non-IN_RANGE state
    // as "not suitable for aggression".
    enum EAICarState
    {
        E_AI_CAR_STATE_IN_RANGE     = 0,
        E_AI_CAR_STATE_OUT_OF_RANGE = 1,
        E_AI_CAR_STATE_INACTIVE     = 2,
        E_AI_CAR_STATE_COUNT        = 3,
    };

    // DWARF BrnAISharedConstants.h:128 -- how an AI car picks its per-frame desired speed
    // (AICar::CalcDesiredSpeed's switch discriminant, stored at AICar+0x14BC). Enumerator
    // names/values are the DecFIGS DWARF. Added by the AICar::Update wave (2026-09-03).
    enum EAISpeedSelectionMethod
    {
        E_AI_SPEED_SELECTION_METHOD_FREE_ROAM    = 0,
        E_AI_SPEED_SELECTION_METHOD_RACE         = 1,
        E_AI_SPEED_SELECTION_METHOD_MATCH_PLAYER = 2,
        E_AI_SPEED_SELECTION_METHOD_PERSONALITY  = 3,
        E_AI_SPEED_SELECTION_METHOD_POST_RACE    = 4,
        E_AI_SPEED_SELECTION_METHOD_COUNT        = 5,
    };

    // DWARF BrnAISharedConstants.h:116 -- the AI car's personality (AICar+0x14CC; AICar::Reset
    // indexes the per-personality base-aggression table with it). Enumerator names/values are
    // the DecFIGS DWARF. Added by the AICar::Update wave (2026-09-03).
    enum EPersonalityType
    {
        E_PERSONALITY_TYPE_RACING     = 0,
        E_PERSONALITY_TYPE_AGGRESSION = 1,
        E_PERSONALITY_TYPE_COUNT      = 2,
    };

    // DWARF BrnAISharedConstants.h:84 -- which of the AI driver's round-robin work lists a
    // RoundRobinDrivers pass services (AIModule::meCurrentRoundRobin[E_ROUND_ROBIN_COUNT] keeps
    // one cursor per type; AIDriver::DoRoundRobinWork takes the type). ADDITIVE (aiwave lane A1,
    // 2026-09-03): AIModule::DoRoundRobins @0x82798540 passes the literals 1 then 0.
    enum ERoundRobinType
    {
        E_ROUND_ROBIN_FIRST = 0,
        E_ROUND_ROBIN_FAN   = 0,
        E_ROUND_ROBIN_HNG   = 1,
        E_ROUND_ROBIN_COUNT = 2,
    };

    // DWARF BrnAISharedConstants.h:145 -- what a NearbyVehicle (AIDriver avoidance list) is.
    enum ENearbyType
    {
        E_NEARBY_TRAFFIC = 0,
        E_NEARBY_AI      = 1,
        E_NEARBY_PLAYER  = 2,
    };
}
