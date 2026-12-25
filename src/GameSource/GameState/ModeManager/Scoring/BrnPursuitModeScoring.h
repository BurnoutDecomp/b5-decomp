#pragma once

// DWARF BrnPursuitModeScoring.h. ARTIST keeps no function of this class (the pursuit mode's scorer is not in the build), but every
// unit that includes the scoring system holds the word of KF_OUT_OF_RANGE_TO_LOSE_TIME between the race start threshold
// (BrnGameStateModuleIO.h:60, 0.25) and the pursuit intro time (BrnPursuitMode.h:31, 1.0): 0x82014874, 0x820BA77C, 0x820C4134,
// 0x82029EEC. So the header is parsed there and one of its inlines reads the constant.

#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                      // EGlobalRaceCarIndex
#include "GameShared/GameClasses/System/Timer/CgsTime.h"      // CgsSystem::Time
#include "GameSource/GameState/BrnGameStateSharedIO.h"        // GameStateModuleIO::GameActionQueue
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"   // BrnPhysics::Vehicle::EImpactType

namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityGlobalRaceCarOutputInterface; } }

namespace BrnGameState
{
    class ScoringSystem;

    // DWARF BrnPursuitModeScoring.h:30 (value 20 in every PS3 unit).
    const f32 KF_OUT_OF_RANGE_TO_LOSE_TIME = 20.0f;

    // DWARF BrnPursuitModeScoring.h:48.
    struct PursuitModeScoring
    {
    public:
        void Construct();                                                                                  // :55
        bool Prepare(s32 liRivalCarTotalDamage, EGlobalRaceCarIndex lePursuedCarIndex);                    // :61
        void Update(const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarInterface,
                    f32 lfTimeStep);                                                                       // :67
        bool Release();                                                                                    // :71
        void Destruct();                                                                                   // :75
        void ClearData();                                                                                  // :79
        void OnPlayerDoesATakedown(ScoringSystem* lpScoringSystem, CgsSystem::Time lCurrentTime,
                                   GameStateModuleIO::GameActionQueue* lpOutputActionQueue);               // :86
        void OnPlayerHitsRival(BrnPhysics::Vehicle::EImpactType leImpactType);                             // :91

        // DWARF :115. The body follows from the names of the constant and of the timer.
        bool IsRivalOutOfRange() const { return mfTimeOutOfRange > KF_OUT_OF_RANGE_TO_LOSE_TIME; }

    private:
        EGlobalRaceCarIndex mePursuedCarIndex;             // :131
        f32                 mfSeparationFromRival;         // :133
        f32                 mfTimeOutOfRange;              // :134
        s32                 miRivalCarDamage;              // :136
        bool                mbGameModeActive;              // :137
        bool                mbNeedToDoLosingYouMessage;    // :138
    };
}
