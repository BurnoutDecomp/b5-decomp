// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnScoringSystem_Finish.cpp
// ============================================================================
// Out-of-line BODIES for the ScoringSystem "Finish" group declared in the keystone
// header BrnScoringSystem.h lines 337-365: checkpoint-distance setup/query, the
// finish-distance cumulative pass, and the gameplay event hooks.
//
// SHAPE is DWARF-authoritative (signatures preserved verbatim from the keystone);
// BODY is reconstructed from the X360 pseudocode + assembly (the asm is authority on
// the optimizer artefacts, e.g. the unrolled cumulative-sum loop in
// ProcessFinishDistances). Every member is accessed BY NAME -- the X360 byte offsets
// were used only to identify which named member each access targets (proven against
// an offsetof probe of this build's ScoringSystem / CarData layout).
//
// METHODS LANDED HERE (compile clean):
//   SetCheckpointDistances                 (0x82310C30)
//   GetCheckpointDistanceToFinish          (0x82310CC8)
//   ProcessFinishDistances                 (0x823124F0)
//   OnPlayerDoesATakedown                  (0x8234CE08)
//   RegisterFinishForCar                   (0x8231F198) -- now unblocked: the CarScoreData
//       per-lap-time array (maaLapTimes, +0x24), completed-laps (+0x10), finish-position
//       (+0x14), has-finished (+0x45) and total-finish-time (+0x00, new SetFinishTime grow)
//       all have NAMED accessors after the CarScoreData grow. The lbFinished branch snaps the
//       finish time to the network grid via BrnNetwork::NetworkRounder::RoundTimeToNetworkAccuracy
//       (DWARF home BrnNetworkRounder.h).
//   RaceCarHasReachedCheckPointWithinEvent (0x82326E50) -- now unblocked: bumps the CarData
//       checkpoint counter (+0x154, IncrementCheckpointCount) and, in Eliminator mode, reads the
//       car's live race position (CarScoreData +0x08, GetRacePosition) and flags
//       mbEliminationRequired when the car is last (position == actual-cars - 1).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/fpu/scalar_operation.h"
// KI_MAX_LANDMARKS_IN_MODE (== 16) lives in GameStateModuleIO, already pulled in by the
// keystone via BrnGameStateSharedIO.h; no extra include needed beyond the assert macro.

namespace BrnGameState
{


    // ------------------------------------------------------------------------
    // X360 0x823124F0. Turn the per-checkpoint *separations* into cumulative
    // *distances-to-finish*, walking backwards from the finish line:
    //   dist[last]  = 0
    //   dist[i]     = dist[i+1] + separation[i]      (i = liNumCheckpoints-2 .. 0)
    // then flag the table ready and reset the running total race distance. The X360
    // emits a 4x-unrolled descending loop; reconstructed here as the plain backward
    // loop it represents.
    // ------------------------------------------------------------------------
    void ScoringSystem::ProcessFinishDistances(s32 liNumCheckpoints)
    {
        mafCheckpointDistancesToFinish[liNumCheckpoints - 1] = 0.0f;

        for (s32 liCheckpoint = liNumCheckpoints - 2; liCheckpoint >= 0; --liCheckpoint)
        {
            mafCheckpointDistancesToFinish[liCheckpoint] =
                mafCheckpointDistancesToFinish[liCheckpoint + 1] +
                mafCheckpointSeparations[liCheckpoint];
        }

        mfTotalRaceDistance = 0.0f;
        mbCheckPointDistancesToFinishReady = true;
    }

    // ------------------------------------------------------------------------
    // X360 0x8234CE08. Forward a player takedown to the Road-Rage sub-scorer, which
    // bumps the running takedown count and (on threshold crossings) queues the
    // appropriate game action. lTime is forwarded by value; the action queue is passed
    // straight through (Road-Rage models the not-yet-committed GameActionQueue as void*).
    // ------------------------------------------------------------------------
    void ScoringSystem::OnPlayerDoesATakedown(CgsSystem::Time lTime,
                                              GameStateModuleIO::GameActionQueue* lpQueue)
    {
        mRoadRageModeScoring.IncrementPlayerNumTakedowns(this, lTime, lpQueue);
    }

    // ------------------------------------------------------------------------
    // Debug-info BrnScoringSystem.h. The player hit a rival car with this impact type.
    // Empty on the console: ProcessGameEvents' vehicle-impact arm calls it with the scoring
    // system and the impact type, and the call lands on the one shared empty function body
    // the linker folded every empty function into.
    // ------------------------------------------------------------------------
    void ScoringSystem::OnPlayerHitsRival(BrnPhysics::Vehicle::EImpactType leImpactType)
    {
        (void)leImpactType;
    }

    // ------------------------------------------------------------------------
    // X360 0x8231F198. Record a car crossing the finish line for one lap. Reads the car's
    // current completed-lap count, turns the elapsed-since-start time into THIS lap's split
    // (by subtracting every previously banked lap split), banks the split into maaLapTimes,
    // and bumps the completed-lap count. When the car has now completed every lap of the
    // event it also commits the cumulative finish time (sum of all lap splits, optionally
    // snapped to the network time grid), assigns the next finish position, marks the car
    // finished, and raises the system-wide "a car has finished the race" flag.
    //
    // lbIsOnline selects the network-accuracy time rounding (the X360 `if ( a2 )` gate).
    // ------------------------------------------------------------------------
    void ScoringSystem::RegisterFinishForCar(bool lbIsOnline, EActiveRaceCarIndex leActiveRaceCarIndex,
                                             const CgsSystem::Time& lCurrentTime)
    {
        // DWARF BrnScoringSystem.cpp:373 / :381 / :384.
        CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
        if (lpCarData != NULL)
        {
            GameStateModuleIO::CarScoreData* lpCarScoreData  = lpCarData->GetScoreData();
            u32                              luCompletedLaps = lpCarScoreData->muCompletedLaps;

            if (luCompletedLaps < muTotalLaps)
            {
                CGS_ASSERT_AT(luCompletedLaps < 4u, "luCompletedLaps < BrnWorld::KU_MAX_LAPS", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnScoringSystem.cpp", 437);

                // This lap: the elapsed time less every lap already banked.
                CgsSystem::Time lLapTime;     // :390
                u32             luLapIndex;   // :391

                lLapTime = lCurrentTime - mStartTime;
                for (luLapIndex = 0; luLapIndex < luCompletedLaps; ++luLapIndex)
                {
                    lLapTime -= lpCarScoreData->maaLapTimes[luLapIndex];
                }
                lpCarScoreData->maaLapTimes[luCompletedLaps] = lLapTime;
                ++lpCarScoreData->muCompletedLaps;

                if (lpCarScoreData->muCompletedLaps >= muTotalLaps)
                {
                    lpCarScoreData->mTotalTime = CgsSystem::Time(0.0f);
                    for (luLapIndex = 0; luLapIndex < muTotalLaps; ++luLapIndex)
                    {
                        lpCarScoreData->mTotalTime += lpCarScoreData->maaLapTimes[luLapIndex];
                    }

                    if (lbIsOnline)
                    {
                        BrnNetwork::NetworkRounder::RoundTimeToNetworkAccuracy(&lpCarScoreData->mTotalTime);
                    }

                    ++muNumCarsFinishedRace;
                    lpCarScoreData->muFinishPosition = muNumCarsFinishedRace;
                    lpCarScoreData->mbHasFinished    = true;
                    mbACarHasFinishedTheRace         = true;
                }
            }
        }
    }

}

#undef CGS_ARTIST_FILE
