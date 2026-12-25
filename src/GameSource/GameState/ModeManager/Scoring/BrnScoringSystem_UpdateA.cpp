// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnScoringSystem_UpdateA.cpp
// ============================================================================
// Out-of-line method BODIES for the ScoringSystem "UpdateA" group
// (BrnScoringSystem.h lines 402-419): the road-rules high-score lookup plus the
// part-A per-frame update pass.
//
// SHAPE = DecFIGS DWARF; BODY = X360 pseudocode (overrides DWARF on conflict).
// Members accessed BY NAME against the keystone layout -- no offset casts.
//
// ----------------------------------------------------------------------------
// STATUS: every addressed declare-only method in this range is currently BLOCKED
// by a type/method that has NO committed definition in the source tree (the body
// would not compile, and the dependency RULE forbids ad-hoc-slicing a shared
// keystone). Each blocker is recorded below; the body is omitted (left
// declare-only) so this TU lands clean and the methods can be picked up once
// their blocking keystone is reconstructed.
//
//   GetHighestLobbyRoadRuleScore  (0x8232B280)  [NOW LANDED -- see body below]
//       Reads each CarData's road-rule ChallengeHighScoreEntry table and runs a
//       best-score scan via BrnStreetData::ChallengeData::ContainsData(...) and
//       BrnStreetData::ChallengeData::CompareScores(...). Both methods now resolve
//       under cl /c: ContainsData is the inline ChallengeData predicate
//       (BrnChallengeData.h:89) and CompareScores is its declared three-way
//       comparator (BrnChallengeData.h:107, body in the BrnChallengeData.cpp TU).
//       ChallengeHighScoreEntry::GetScore (inline) and CarData::GetRoadRulesScores
//       (keystone, declare-only) complete the dependency set, so the body lands below.
//
//   UpdateNumberOfCarsInMode      (0x8231F3F0)  [NOW LANDED -- see body below]
//       Body is muCarsInCurrentMode = lpOutput->maCarsInTheRace.GetLength()
//       (with the <=8 assert). The keystone now typedefs
//       BrnGameState::ActiveRaceCarOutputInterface =
//       BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface, whose
//       public maCarsInTheRace (Array<CarsInTheRaceData,8>) is declared in
//       BrnRaceCarEntityModuleOutputInterface.h (included below). The body reaches
//       maCarsInTheRace.GetLength() BY NAME; GetLength() itself owns the -1
//       "Array used before Construct/Clear" sentinel assert (CgsArray.h:62), so the
//       body carries only the X360 "too many global race cars" bound assert.
//
//   UpdateRacePositions           (0x8232A668)  [NOW LANDED -- see body below]
//       Iterates lpActive->maCarsInTheRace, gathers distances from lpAI, queries
//       lpModeManager->GetCheckpointPosition(...) and lpActive->IsRaceCarActive(...),
//       qsorts the positioning scratch and assigns race positions. The three GameState-side
//       interface params + ModeManager RESOLVE: ActiveRaceCarOutputInterface /
//       GlobalRaceCarOutputInterface (typedefs -> RCEntity{Active,Global}RaceCarOutputInterface,
//       BrnRaceCarEntityModuleOutputInterface.h, included below), AICarOutputInterface (typedef
//       -> BrnAI::AIModuleIO::AICarOutputInterface, BrnAICarOutputInterface.h, included below) and
//       ModeManager's GetCheckpointPosition(u32) const (committed minimal slice, BrnModeManager.h:92).
//       No ModeManager method OUTSIDE the committed slice is called.
//       The two CarScoreData slots that previously blocked this body NOW HAVE named accessors in their
//       home (GameStateModuleIO::CarScoreData, BrnGameStateSharedIO.h):
//         * +0x20 mfDistanceToNextCheckpointLive (f32): the per-car LIVE distance-to-NEXT-checkpoint.
//           Get/SetDistanceToNextCheckpointLive (BrnGameStateSharedIO.h:475-476). The X360 sets it
//           from RaceCarPositioningData::mfDistanceToNextCheckpoint for a running car, and to 0.0 for
//           a finished car (asm 0x8232AC1C stfs 0x20 / 0x8232AC28 stfs f29(0.0),0x20). It is the
//           companion of mfDistanceToFinishLive(+0x18): the loop writes +0x18 and +0x20 as a pair.
//         * +0x44 mbRacePositionImproved (bool): a per-frame "race position improved this frame" flag.
//           Get/SetRacePositionImproved (BrnGameStateSharedIO.h:477-478). The loop clears it to 0 each
//           car (asm 0x8232AC34 stb 0,0x44), then sets it to 1 when the car's new race position is
//           better (numerically lower) than its recorded best AND that best was not still the ClearData
//           seed 9 (asm 0x8232AC48 stb 1,0x44 guarded by muHighestPosition != 9). DISTINCT from
//           mbHasFinished(+0x45). Body lands below; the complete store-for-store mapping is preserved
//           in the inline comments on each statement.
//
//   UpdateTeamStats               (0x8231F308)  [NOW LANDED -- see body below]
//       Per car, accumulates the frame delta-time into two CgsSystem::Time slots
//       inside the embedded CarScoreData (X360 +0x6C mTimeInCurrentTeam, +0x74
//       maTimeInTeam[] indexed by the CarData team field @+0x13C). The Foundation
//       phase grew CarScoreData with NAMED accessors for both slots
//       (GetTimeInCurrentTeam @+0x6C, GetTimeInTeam(team) @+0x74), so the
//       body now reaches them BY NAME with no blob arithmetic. Body lands below.
//
//   UpdateTakedowns               (0x8232AC88)  [NOW LANDED -- see body below]
//       Iterates lpQueue (TakedownEvent records) and tallies takedowns/marks onto
//       the aggressor/victim CarData. The queue parameter type now RESOLVES:
//       InputBuffer::TakedownEventQueue is completed in BrnScoringSystemEventQueues.h
//       (empty struct deriving CgsModule::EventQueue<TakedownEvent,8>), carrying the
//       full GetLength/GetEvent surface; TakedownEvent is committed in
//       BrnTakedownManagerTypes.h. Body lands below. The X360 0x8232AC88 carries two
//       extra params (r5 the player's active race-car index, r6 the stunt-challenge flag)
//       the DWARF single-arg signature drops; they gate the trailing
//       StuntModeScoringOnline::DealWithTakedown call (0x8232AE40-0x8232AE7C), which is
//       reconstructed too since 2026-09-23 (FX-GS, crash-parity G10-D8) together with the
//       CarScoreData tallies (takedowns/against +0x4C/+0x50, marked-man events
//       +0x108/+0x10C, traitorous +0x120/+0x124).
//
//   UpdatePaybackTakedowns        (0x82338320)  [NOW LANDED -- see body below]
//       Merges the two DirtyTrickQueue inputs into a local DirtyTrickQueue and tallies
//       payback takedowns onto the aggressor/victim CarData per the DirtyTrickEvent
//       status word. GameStateToNetworkInterface::DirtyTrickQueue now RESOLVES (empty
//       struct deriving CgsModule::EventQueue<DirtyTrickEvent,28> in
//       BrnScoringSystemEventQueues.h -- carries Construct/Append/GetEvent/GetLength);
//       DirtyTrickEvent is committed in BrnNetworkSharedIO.h. Matches the keystone TWO
//       queue-pointer signature. Body lands below.
//
//   UpdateCrashes                 (0x8231F9B8)  [NOW LANDED -- see body below]
//       Iterates lpQueue (RaceCarCrashEvent records); for each primary crash, decodes
//       the crashed car's active-race-car index from the packed crash-event volume
//       instance id and bumps that car's crash tally (CarScoreData +0x54).
//       VehicleManagerOutputInterface::RaceCarCrashEventQueue now RESOLVES (empty struct
//       deriving CgsModule::EventQueue<RaceCarCrashEvent,8> in BrnScoringSystemEventQueues.h);
//       RaceCarCrashEvent is committed in BrnVehicleEvents.h. Body lands below. FLAG: the
//       crashed-car index is a 14-bit field packed in RaceCarCrashEvent::mRaceCarVolumeInstanceID
//       (X360 (highword(muId) >> 10) & 0x3FFF); CgsSceneManager::VolumeInstanceId carries NO
//       committed index accessor, so the X360-proven decode is reproduced in-TU (see helper).
//
// (GetOnlinePlayersChallengeHighScores at header line 403 carries only a ':749'
//  DWARF line and NO X360 0x82 address comment, so it is not a target of this
//  addressed-body pass and has no dossier to reconstruct from.)
// ----------------------------------------------------------------------------
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnScoringSystem.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// ActiveRaceCarOutputInterface resolves (via the keystone typedef) to
// BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface; its public
// maCarsInTheRace (Array<CarsInTheRaceData,8>) is declared here. Needed by
// UpdateNumberOfCarsInMode to dereference the interface BY NAME.
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

// ChallengeHighScoreEntry (: ChallengeData) -- the concrete per-car road-rule score record
// GetHighestLobbyRoadRuleScore stack-allocates, fills via CarData::GetRoadRulesScores, then
// probes with ChallengeData::ContainsData / GetScore / CompareScores. Pulls in CgsNetwork::PlayerName
// (GetScore's out-param) and the shared ChallengeData home transitively.
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h"

// Completes BrnGameState::AICarOutputInterface (a typedef alias of
// BrnAI::AIModuleIO::AICarOutputInterface): UpdateRacePositions reads each car's distance-to-checkpoint
// via lpAI->GetAICarDistanceToCheckpoint(slot) BY NAME (the accessor owns the X360 in-range assert).
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h"

// ModeManager::GetCheckpointPosition(u32) const -- UpdateRacePositions queries the checkpoint world
// position to recompute a car's distance-to-finish when the AI gave no usable distance.
#include "GameSource/GameState/ModeManager/BrnModeManager.h"

// rw::math::vpu Vector3 vocabulary (operator- / Length), found by ADL on Vector3, used by
// UpdateRacePositions to turn the car->checkpoint offset into a scalar distance.
#include "SharedClasses/Maths/BrnVectorMaths.h"

// CgsDev::PerfMonCpu::Start/StopMonitor(handle) -- UpdateRacePositions brackets its work in the
// miUpdateRacePositionsPM monitor (X360 this+0x5D44).
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

#include <stdlib.h>   // qsort (sorts the maRaceCarPositioningData[8] scratch best-first)
#include <cfloat>

namespace BrnGameState
{
#ifndef BRN_GAMESTATE_SCORING_AND_MODES_UNITY
// The original BrnScoringSystem.cpp is split in this tree: in the unity this is the copy of BrnScoringSystem_UpdateB.cpp (the
// first piece); this member compiled alone needs its own.
static const f32 KF_DIST_TO_FINISH_FUDGE_FACTOR = 1.35f;   // DWARF BrnScoringSystem.cpp:49, 0x82020F7C
#endif
    namespace
    {
        // "No valid distance yet" sentinel (X360 flt_82CDB7D0). RaceCarPositioningData::Construct() /
        // ClearData seed the scratch distances with it; UpdateRacePositions seeds the same value here and
        // tests equality against it (AI-distance-missing / already-set guard). The magnitude is recovered
        // from the PS3 DecFIGS ScoringSystem::ClearData (0x1E364C, same source): flt_82CDB7D0 == FLT_MAX
        // (3.4028235e38). The X360 0x8232A4A8 stores the same flt_82CDB7D0 along this path. The sibling
        // BrnScoringSystem_Lookup.cpp uses the identical literal so the seed/equality test is consistent.
        // KF_INVALID_RACE_DISTANCE: BrnWorld::KF_INVALID_DISTANCE (BrnWorldSharedConstants.h:39) at its uses

    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdateTeamStats  (X360 0x8231F308)
    // ------------------------------------------------------------------------
    // Accumulate frame time both for the car's team and for its current time in that team.
    void ScoringSystem::UpdateTeamStats(f32 lfDeltaTime)
    {
        CGS_ASSERT_AT(GetNumberOfActiveCars() <= static_cast<u32>(E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "muCarsInCurrentMode <= uint32_t(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)", CGS_ARTIST_FILE, 576);

        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0;
             leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            CarData* lpCar = GetCarData(leCar);
            if (lpCar != NULL)
            {
                GameStateModuleIO::CarScoreData* lpScore = lpCar->GetScoreData();
                const CgsSystem::Time lTeamTime(lfDeltaTime);
                lpScore->GetTimeInTeam(lpCar->GetTeam()) += lTeamTime;
                const CgsSystem::Time lCurrentTeamTime(lfDeltaTime);
                lpScore->GetTimeInCurrentTeam() += lCurrentTeamTime;
            }
        }
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdateNumberOfCarsInMode  (X360 0x8231F3F0)
    // ------------------------------------------------------------------------
    // Snapshot the live race-car count from the active output interface into this
    // ScoringSystem's muCarsInCurrentMode, then assert it fits the active-race-car
    // slot budget.
    //
    // X360 detail (asm at 0x8231F3F0): reads *(a2 + 512) -- the count field of
    // lpOutput->maCarsInTheRace -- through Array<>::GetLength (which fires the
    // "Array used before Construct/Clear was called" assert on the -1/KI_UNCONSTRUCTED
    // sentinel; reproduced here by simply calling GetLength()). It stores that count
    // into v3[5050] (== muCarsInCurrentMode) UNCONDITIONALLY, then -- if the stored
    // count exceeds 8 -- fires "Too many global race cars think they are in the current
    // mode" (BrnScoringSystem.cpp:601). The bound 8 == E_ACTIVE_RACE_CAR_INDEX_COUNT
    // (BurnoutConstants.h). The store-before-assert order is preserved verbatim.
    void ScoringSystem::UpdateNumberOfCarsInMode(const ActiveRaceCarOutputInterface* lpOutput)
    {
        muCarsInCurrentMode = lpOutput->maCarsInTheRace.GetLength();

        CGS_ASSERT_AT(muCarsInCurrentMode <= static_cast<u32>(E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "Too many global race cars think they are in the current mode", CGS_ARTIST_FILE, 601);
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::GetHighestLobbyRoadRuleScore  (X360 0x8232B280)
    // ------------------------------------------------------------------------
    // Scan every in-scoring-system car's road-rule high-score table for the single best
    // recorded score for one challenge (lChallenge) under one score type (leScoreType),
    // returning that best score (*lpiScore) and the race-car index that owns it
    // (*lpeActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_INVALID if no car holds a score).
    //
    // X360 detail (asm at 0x8232B280):
    //   * Three leading debug guards: lpiScore != NULL (line 1431), lpeActiveRaceCarIndex
    //     != NULL (1432), and lChallenge in [0, KI_MAX_CHALLENGES) (1433). The challenge
    //     bound BrnGameState::KI_MAX_CHALLENGES (== 64) is homed in the not-yet-reconstructed
    //     BrnGameStateStreetManager.h; rather than fork that constant's home, the bound is
    //     written numerically with the X360 assert string preserved verbatim.
    //   * Best-score seed depends on the score-type's ranking direction: for the CRASH-style
    //     type (leScoreType != 0) higher is better, so the running best starts at 0; for the
    //     TIME-style type (leScoreType == 0) lower is better, so it starts at INT_MAX. This
    //     mirrors `v10 = a3 ? 0 : 0x7FFFFFFF`.
    //   * The walk steps the private maCarData[] record array directly (X360 v13 = this+5137
    //     dwords, stride 86 dwords == sizeof(CarData)), reading each record's meRaceCarIndex.
    //     A record is live when that index is neither E_ACTIVE_RACE_CAR_INDEX_COUNT (8, the
    //     empty-slot sentinel) nor E_ACTIVE_RACE_CAR_INDEX_INVALID (-1). For each live car the
    //     body fills a ChallengeHighScoreEntry from CarData::GetRoadRulesScores, and -- only if
    //     that entry actually carries this score type (ContainsData) -- reads the entry's score
    //     and three-way-compares it against the running best (CompareScores < 0 == the entry is
    //     the better score), updating the best score + owning car index on a win.
    //   * The optimizer's per-iteration `leEnumIndex <= E_PLAYER_SCORING_INDEX_COUNT` re-assert
    //     is the post-increment bounds artifact of the EPlayerScoringIndex counter; the clean
    //     `< E_ACTIVE_RACE_CAR_INDEX_COUNT` loop subsumes it (same pattern as the sibling TUs).
    void ScoringSystem::GetHighestLobbyRoadRuleScore(BrnNetwork::Road::ChallengeIndex lChallenge,
                                                     BrnStreetData::ScoreType leScoreType,
                                                     s32* lpiScore,
                                                     EActiveRaceCarIndex* lpeRaceCarIndex)
    {
        CGS_ASSERT_AT(lpiScore != NULL, "lpiScore", CGS_ARTIST_FILE, 1431);
        CGS_ASSERT_AT(lpeRaceCarIndex != NULL, "lpeActiveRaceCarIndex", CGS_ARTIST_FILE, 1432);
        // BrnGameState::KI_MAX_CHALLENGES == 64 (BrnGameStateStreetManager.h, not yet homed).
        CGS_ASSERT_AT(lChallenge < 64 && lChallenge >= 0,
                   "liIndex < BrnGameState::KI_MAX_CHALLENGES && liIndex >= 0", CGS_ARTIST_FILE, 1433);

        // Best-score seed: higher-is-better types start at 0, lower-is-better (TIME) at INT_MAX.
        s32 liBestScore = (leScoreType == BrnStreetData::E_SCORE_TYPE_TIME) ? 0x7FFFFFFF : 0;
        EActiveRaceCarIndex leBestRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

        // The slot counter is the scoring-slot iterator: its inlined postfix ++ carries the
        // `leEnumIndex <= E_PLAYER_SCORING_INDEX_COUNT` check (BrnGameStateSharedEnums.h:155) that
        // ARTIST's loop tail fires at 0x8232B3D4 (`li r5,0x9b`), after the increment.
        for (GameStateModuleIO::EPlayerScoringIndex leIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leIndex++)
        {
            // ARTIST reloads the record's index word where the best car is stored (0x8232B3BC:
            // `lwz r27,0(r30)`), so no local holds it.
            if (maCarData[leIndex].GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT &&
                maCarData[leIndex].GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                BrnStreetData::ChallengeHighScoreEntry lEntry;
                maCarData[leIndex].GetRoadRulesScores(lChallenge, &lEntry);

                if (lEntry.ContainsData(leScoreType))
                {
                    s32 liCandidateScore;
                    CgsNetwork::PlayerName lPlayerName;
                    lEntry.GetScore(leScoreType, &liCandidateScore, &lPlayerName);

                    // CompareScores(type, score0, score1) < 0 => score0 (the candidate) is better.
                    if (lEntry.CompareScores(leScoreType, liCandidateScore, liBestScore) < 0)
                    {
                        leBestRaceCarIndex = maCarData[leIndex].GetActiveRaceCarIndex();
                        liBestScore = liCandidateScore;
                    }
                }
            }
        }

        *lpiScore = liBestScore;
        *lpeRaceCarIndex = leBestRaceCarIndex;
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdateRacePositions  (X360 0x8232A668)
    // ------------------------------------------------------------------------
    // Per-frame race-ordering pass: build a distance-to-finish scratch row for every car in the
    // race, qsort it (CompareRaceCarDistances), then walk the sorted scratch handing out 1-based
    // race positions, tracking the new leader / last-place car, and folding each car's live
    // distances + best-position-so-far back onto its CarScoreData.
    //
    // Reconstructed store-for-store against the 0x8232A668 ASM, members named against the keystone
    // layout. The two CarScoreData slots that previously blocked this body now have named accessors:
    //   +0x20 mfDistanceToNextCheckpointLive (Get/SetDistanceToNextCheckpointLive)
    //   +0x44 mbRacePositionImproved        (Get/SetRacePositionImproved)
    //
    // BrnWorld::KF_INVALID_DISTANCE == flt_82CDB7D0 == FLT_MAX (3.4028235e38, recovered from the PS3
    // DecFIGS ScoringSystem::ClearData 0x1E364C), the "no valid distance yet" sentinel that
    // RaceCarPositioningData::Construct() / ClearData seed the scratch distances with. The sibling
    // reset BrnScoringSystem_Lookup.cpp uses the identical literal so the equality test against the
    // seed is consistent across the two TUs.
    // The 1.35f checkpoint-distance fudge factor is flt_82020F7C (X360-proven).
    void ScoringSystem::UpdateRacePositions(const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                            const GlobalRaceCarOutputInterface* lpGlobalRaceCarInterface,
                                            const AICarOutputInterface* lpAICarOutputInterface,
                                            ModeManager* lpModeManager)
    {
        // DWARF BrnScoringSystem.cpp:647 / :648 / :719 / :724.
        u8       luCarIndex;
        CarData* lpCarData;
        u32      liCurrentCarInMode;
        s32      liActualCarsLeftInMode;

        (void)lpGlobalRaceCarInterface;

        CgsDev::PerfMonCpu::StartMonitor(miUpdateRacePositionsPM);   // +0x5D44

        // The index is a byte (`clrlwi r28, r31, 24`, 0x8232A754) and the length is read again for every row.
        for (luCarIndex = 0; luCarIndex < lpActiveRaceCarInterface->maCarsInTheRace.GetLength(); ++luCarIndex)
        {
            const EActiveRaceCarIndex leActiveRaceCarIndex =
                lpActiveRaceCarInterface->maCarsInTheRace[luCarIndex].meActiveRaceCarIndex;
            RaceCarPositioningData* lpRaceCarPositioningData = &maRaceCarPositioningData[luCarIndex];   // +0x59C0, stride 24

            lpRaceCarPositioningData->Construct();

            lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData == NULL)
            {
                lpRaceCarPositioningData->meActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // 0x8232A7BC
                continue;
            }

            // Indexed by the row, not by the race car (0x8232A7F8).
            f32 lfDistanceToNextCheckpoint   = lpAICarOutputInterface->GetAICarDistanceToCheckpoint(luCarIndex);
            f32 lfCheckpointDistanceToFinish = mafCheckpointDistancesToFinish[lpCarData->GetCurrentCheckPoint()];

            CGS_ASSERT_AT(rw::math::fpu::IsValid(lfDistanceToNextCheckpoint),
                          "RwMathFPU::IsValid( lfDistanceToNextCheckpoint )", CGS_ARTIST_FILE, 649);
            CGS_ASSERT_AT(rw::math::fpu::IsValid(lfCheckpointDistanceToFinish),
                          "RwMathFPU::IsValid( lfCheckpointDistanceToFinish )", CGS_ARTIST_FILE, 650);

            lpRaceCarPositioningData->meActiveRaceCarIndex       = leActiveRaceCarIndex;
            lpRaceCarPositioningData->miFinishPosition           = lpCarData->GetScoreData()->GetFinishPosition();
            lpRaceCarPositioningData->miCurrentCheckpoint        = lpCarData->GetCurrentCheckPoint();
            lpRaceCarPositioningData->mfDistanceToNextCheckpoint = lfDistanceToNextCheckpoint;
            lpRaceCarPositioningData->mbDisconnected             = lpCarData->GetScoreData()->GetDisconnected();

            if (lfDistanceToNextCheckpoint != BrnWorld::KF_INVALID_DISTANCE)
            {
                lpRaceCarPositioningData->mfDistanceToFinish = lfCheckpointDistanceToFinish + lfDistanceToNextCheckpoint;
            }
            else if (lpRaceCarPositioningData->mfDistanceToFinish == BrnWorld::KF_INVALID_DISTANCE)
            {
                f32 lfGuessDistToCheckpoint = 0.0f;   // DWARF :687
                if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
                {
                    lfGuessDistToCheckpoint =
                        static_cast<f32>(rw::math::vpu::Magnitude(
                            lpModeManager->GetCheckpointPosition(lpRaceCarPositioningData->miCurrentCheckpoint)
                            - lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mTransform.Pos()))
                        * KF_DIST_TO_FINISH_FUDGE_FACTOR;
                }
                lpRaceCarPositioningData->mfDistanceToFinish = lfGuessDistToCheckpoint + lfCheckpointDistanceToFinish;
            }

            CGS_ASSERT_STREAM_AT(lpRaceCarPositioningData->mfDistanceToNextCheckpoint >= 0.0f,
                                 "Distance: " << lpRaceCarPositioningData->mfDistanceToNextCheckpoint, CGS_ARTIST_FILE, 689);
            CGS_ASSERT_STREAM_AT(lpRaceCarPositioningData->mfDistanceToFinish >= 0.0f,
                                 "Distance: " << lpRaceCarPositioningData->mfDistanceToFinish, CGS_ARTIST_FILE, 690);
        }

        CGS_ASSERT_AT(lpActiveRaceCarInterface->maCarsInTheRace.GetLength() == muCarsInCurrentMode,
                      "lpActiveRaceCarInterface->maCarsInTheRace.GetLength() == muCarsInCurrentMode", CGS_ARTIST_FILE, 693);

        qsort(maRaceCarPositioningData, 8, sizeof(RaceCarPositioningData), &ScoringSystem::CompareRaceCarDistances);

        mbNewLeader    = false;
        mbNewLastPlace = false;
        muActualNumberOfCarsInCurrentMode = 0;
        liActualCarsLeftInMode = 0;

        for (liCurrentCarInMode = 0; liCurrentCarInMode < muCarsInCurrentMode; ++liCurrentCarInMode)
        {
            const EActiveRaceCarIndex leActiveRaceCarIndex = maRaceCarPositioningData[liCurrentCarInMode].meActiveRaceCarIndex;   // DWARF :730

            if (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                lpCarData = GetCarData(leActiveRaceCarIndex);
                if (lpCarData != NULL && !maEliminatedActiveRaceCarIndexs.Contains(leActiveRaceCarIndex))
                {
                    ++liActualCarsLeftInMode;

                    CGS_ASSERT_AT(leActiveRaceCarIndex >= 0, "leActiveRaceCarIndex >= 0", CGS_ARTIST_FILE, 732);
                    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                                  "leActiveRaceCarIndex < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_FILE, 733);

                    // The two positions are unsigned in the record (DWARF uint32_t muRacePosition; cmplwi at 0x8232ABB8).
                    if (lpCarData->GetScoreData()->muRacePosition != 1 && liCurrentCarInMode == 0)
                    {
                        meLeadRaceCarIndex = leActiveRaceCarIndex;
                        mbNewLeader        = true;
                    }
                    if (lpCarData->GetScoreData()->muRacePosition != muCarsInCurrentMode &&
                        muCarsInCurrentMode - 1 == liCurrentCarInMode)
                    {
                        meLastRaceCarIndex = leActiveRaceCarIndex;
                        mbNewLastPlace     = true;
                    }

                    if (!lpCarData->GetScoreData()->GetHasFinished())
                    {
                        lpCarData->GetScoreData()->SetRacePosition(liActualCarsLeftInMode);
                        lpCarData->GetScoreData()->SetDistanceToFinishLive(maRaceCarPositioningData[liCurrentCarInMode].mfDistanceToFinish);
                        lpCarData->GetScoreData()->SetDistanceToNextCheckpointLive(maRaceCarPositioningData[liCurrentCarInMode].mfDistanceToNextCheckpoint);
                    }
                    else
                    {
                        lpCarData->GetScoreData()->SetDistanceToFinishLive(0.0f);
                        lpCarData->GetScoreData()->SetDistanceToNextCheckpointLive(0.0f);
                    }

                    lpCarData->GetScoreData()->SetRacePositionImproved(false);
                    if (lpCarData->GetScoreData()->muRacePosition < lpCarData->GetScoreData()->muHighestPosition)
                    {
                        // 9 is the "no position yet" seed (0x8232AC40).
                        if (lpCarData->GetScoreData()->muHighestPosition != 9)
                        {
                            lpCarData->GetScoreData()->SetRacePositionImproved(true);
                        }
                        lpCarData->GetScoreData()->SetHighestRacePosition(lpCarData->GetScoreData()->GetRacePosition());
                    }
                }
            }
        }

        muActualNumberOfCarsInCurrentMode = liActualCarsLeftInMode;
        CgsDev::PerfMonCpu::StopMonitor(miUpdateRacePositionsPM);
    }
}

// ============================================================================
// Event-queue update group (UpdateTakedowns / UpdateCrashes / UpdatePaybackTakedowns).
// ============================================================================
// Pulled in BELOW the first BrnGameState block: it completes the three event-queue parameter types
// (empty structs deriving CgsModule::EventQueue<T,N>; full GetLength/GetEvent/Construct/Append
// surface) and the three committed element-type homes:
//   TakedownEvent      (BrnTakedownManagerTypes.h)
//   RaceCarCrashEvent  (BrnVehicleEvents.h)
//   DirtyTrickEvent    (BrnNetworkSharedIO.h)
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystemEventQueues.h"

namespace BrnGameState
{
    namespace
    {
        // Decode the crashed car's active-race-car index out of a packed
        // CgsSceneManager::VolumeInstanceId. X360 UpdateCrashes (0x8231F9B8) reads the 64-bit
        // muId, takes its high 32-bit word and extracts a 14-bit field at bit 10 (asm:
        // ld 0(event) / srdi 32 / extrwi r4, hi, 14, 8 == (hi >> 10) & 0x3FFF). VolumeInstanceId
        // is a minimal-recon u64 with NO committed index accessor and the dependency RULE forbids
        // growing that home from this TU, so the X360-proven bit math lives here. FLAG: when
        // VolumeInstanceId grows a named race-car-index/instance accessor, route this through it.
        // Returns the GLOBAL ::EActiveRaceCarIndex (the type GetCarData expects).
        ::EActiveRaceCarIndex DecodeCrashedRaceCarIndex(const CgsSceneManager::VolumeInstanceId& lVolumeId)
        {
            const u32 luHighWord = static_cast<u32>(lVolumeId.muId >> 32);
            return static_cast< ::EActiveRaceCarIndex>((luHighWord >> 10) & 0x3FFF);
        }
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdateTakedowns  (X360 0x8232AC88)
    // ------------------------------------------------------------------------
    // Walk the per-frame takedown event queue and credit each event to the relevant
    // cars' CarScoreData records:
    //   * aggressor.miTakedowns        (+0x4C)  += 1   (every event)
    //   * victim.miTakedownsAgainst    (+0x50)  += 1   (every event)
    //   * if the event is a marked-man takedown (TakedownEvent::mbMarkedManTakeDown):
    //       aggressor.miMarkedManTakedownEventsFor     (+0x108) += 1
    //       victim.miMarkedManTakedownEventsAgainst    (+0x10C) += 1
    //   * if both cars are on the same (non-NONE) team -- a "traitorous" takedown:
    //       aggressor.miTraitorousTakedownsFor         (+0x120) += 1
    //       aggressor.miTraitorousTakedownsAgainst     (+0x124) += 1
    //
    // X360 detail (asm at 0x8232AC88): asserts lpTakedownQueue != NULL (cpp:987), loops
    // i in [0, GetLength()) (*(queue+8)). Each iteration copies the 40-byte TakedownEvent
    // out of GetEvent(i) (the 5-qword `do` loop), reads its first two words as the
    // aggressor / victim race-car indices, and bounds-asserts each in [0,8) (cpp:997/1001).
    // GetCarData(idx) (sub_8231DCD0) maps an index to its CarData* (NULL on no match); when
    // BOTH cars resolve it bumps +0x4C(aggressor)/+0x50(victim), then -- gated on
    // mbMarkedManTakeDown (event +0x24) -- +0x108(aggressor)/+0x10C(victim), then -- gated
    // on GetPlayerTeam(aggressor) != NONE && GetPlayerTeam(aggressor) == GetPlayerTeam(victim)
    // -- +0x120/+0x124 (both on the aggressor). Then, still inside the both-CarData block (the
    // null branches at 0x8232AD9C/0x8232ADA4 skip it), the trailing online-stunt arm
    // 0x8232AE40..0x8232AE7C:
    //     cmpw r21(player), r29(aggressor) ; bne -> test r20
    //     GetPlayerTeam(victim) @0x8232AE50 ; GetPlayerTeam(aggressor) @0x8232AE60 ; bne -> call
    //     clrlwi r11, r20, 24 ; beq -> next      (r20 == lbStuntChallengeActive)
    //     addi r3, r27, 0x2620 ; bl StuntModeScoringOnline::DealWithTakedown @0x82321890
    // i.e. a player takedown of a car on ANOTHER team, or any takedown during a stunt challenge,
    // is a takedown stunt for the online stunt scorer (which then gates on its own
    // mbStuntModeActive -- only the online modes Activate it). [FX-GS 2026-09-23, crash-parity
    // G10-D8] the arm and the two arguments it reads were dropped.
    void ScoringSystem::UpdateTakedowns(const InputBuffer::TakedownEventQueue* lpTakedownQueue,
                                        ::EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                        bool lbStuntChallengeActive)
    {
        CGS_ASSERT_AT(lpTakedownQueue != NULL, "lpTakedownQueue != NULL", CGS_ARTIST_FILE, 987);

        for (s32 liTakedownQueueIndex = 0; liTakedownQueueIndex < lpTakedownQueue->GetLength(); ++liTakedownQueueIndex)
        {
            // ARTIST 0x8232AD00..0x8232AD1C copies the whole 40-byte event to the stack (five `ld/std`
            // pairs, the record at 0x50(r1)) and reads both indexes from the copy; the marked-man
            // flag below is read through a second GetEvent call (0x8232ADC8). DWARF lists the copy
            // as lAggressorTakedownEvent (BrnScoringSystem.cpp:1011), the two indexes at :1013 /
            // :1017 and the two car records at :1021 / :1022, and no other local.
            const TakedownEvent lAggressorTakedownEvent = lpTakedownQueue->GetEvent(liTakedownQueueIndex);

            const ::EActiveRaceCarIndex leAggressorRaceCarIndex = lAggressorTakedownEvent.meAggressorIndex;
            const ::EActiveRaceCarIndex leVictimRaceCarIndex    = lAggressorTakedownEvent.meVictimIndex;

            CGS_ASSERT_AT((leAggressorRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leAggressorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leAggressorRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leAggressorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 997);
            CGS_ASSERT_AT((leVictimRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leVictimRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leVictimRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leVictimRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 1001);

            CarData* lpAggressorCarData = GetCarData(leAggressorRaceCarIndex);
            CarData* lpVictimCarData    = GetCarData(leVictimRaceCarIndex);
            if (lpAggressorCarData != NULL && lpVictimCarData != NULL)
            {
                // +0x4C aggressor takedowns / +0x50 victim takedowns-against.
                lpAggressorCarData->GetScoreData()->SetTakedowns(lpAggressorCarData->GetScoreData()->GetTakedowns() + 1);
                lpVictimCarData->GetScoreData()->SetTakedownsAgainst(lpVictimCarData->GetScoreData()->GetTakedownsAgainst() + 1);

                // Marked-man takedown event: +0x108 aggressor / +0x10C victim.
                if (lpTakedownQueue->GetEvent(liTakedownQueueIndex).mbMarkedManTakeDown)
                {
                    lpAggressorCarData->GetScoreData()->SetMarkedManTakedownEventsFor(
                        lpAggressorCarData->GetScoreData()->GetMarkedManTakedownEventsFor() + 1);
                    lpVictimCarData->GetScoreData()->SetMarkedManTakedownEventsAgainst(
                        lpVictimCarData->GetScoreData()->GetMarkedManTakedownEventsAgainst() + 1);
                }

                // Traitorous takedown: aggressor on a real team AND same team as the victim.
                if (GetPlayerTeam(leAggressorRaceCarIndex) != GameStateModuleIO::E_PLAYER_TEAM_NONE &&
                    GetPlayerTeam(leAggressorRaceCarIndex) == GetPlayerTeam(leVictimRaceCarIndex))
                {
                    // X360 bumps BOTH traitorous slots on the aggressor record (+0x120/+0x124).
                    lpAggressorCarData->GetScoreData()->miTraitorousTakedownsFor++;
                    lpAggressorCarData->GetScoreData()->miTraitorousTakedownsAgainst++;
                }

                // The online-stunt takedown arm (0x8232AE40..0x8232AE7C). The victim's team is
                // queried first, then the aggressor's; a different team goes straight to the call.
                if ((lePlayerActiveRaceCarIndex == leAggressorRaceCarIndex &&
                     GetPlayerTeam(leAggressorRaceCarIndex) != GetPlayerTeam(leVictimRaceCarIndex)) ||
                    lbStuntChallengeActive)
                {
                    mOnlineStuntModeScoring.DealWithTakedown();   // ss+0x2620
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdateCrashes  (X360 0x8231F9B8)
    // ------------------------------------------------------------------------
    // Walk the per-frame race-car-crash event queue; for every PRIMARY crash, decode the
    // crashed car's active-race-car index and bump that car's crash tally (+0x54).
    //
    // X360 detail (asm at 0x8231F9B8): asserts lpRaceCarCrashQueue != NULL (cpp:1107),
    // loops i in [0, GetLength()). GetEvent(i) yields a const RaceCarCrashEvent* asserted
    // non-NULL (cpp:1117). Only events with mbIsPrimaryCrash set (event +0x38, lbz 0x38)
    // are counted: the crashed car's index is decoded from mRaceCarVolumeInstanceID (the
    // (highword >> 10) & 0x3FFF bitfield, see DecodeCrashedRaceCarIndex), GetCarData maps
    // it to a CarData* (skip on NULL), and that car's +0x54 slot is incremented
    // (lwz/stw 0x54). NOTE: +0x54 is the committed miMarkedManTakedownsFor field; the file
    // header records the standing FLAG that UpdateCrashes uses this slot as the per-car
    // crash tally (the "marked-man" label on +0x54 predates this work and may be a misnomer);
    // left UNCHANGED -- the byte offset is X360-proven and the home is grow-only.
    void ScoringSystem::UpdateCrashes(const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpQueue)
    {
        CGS_ASSERT_AT(lpQueue != NULL, "lpRaceCarCrashQueue != NULL", CGS_ARTIST_FILE, 1107);

        for (s32 liEvent = 0; liEvent < lpQueue->GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::RaceCarCrashEvent* lpCrashEvent = &lpQueue->GetEvent(liEvent);
            // X360 asserts the per-event pointer non-NULL (cpp:1117). GetEvent returns a
            // reference into the inline buffer, so the address is non-NULL by construction;
            // the assert is preserved verbatim as a tripwire.
            CGS_ASSERT_AT(lpCrashEvent != NULL, "lpCrashEvent != NULL", CGS_ARTIST_FILE, 1117);

            if (lpCrashEvent->mbIsPrimaryCrash)   // event +0x38
            {
                const ::EActiveRaceCarIndex leCrashedIndex =
                    DecodeCrashedRaceCarIndex(lpCrashEvent->mRaceCarVolumeInstanceID);

                CarData* lpCarData = GetCarData(leCrashedIndex);
                if (lpCarData != NULL)
                {
                    GameStateModuleIO::CarScoreData* lpScore = lpCarData->GetScoreData();
                    // +0x54 crash tally (committed slot miMarkedManTakedownsFor -- see FLAG above).
                    lpScore->SetMarkedManTakedownsFor(lpScore->GetMarkedManTakedownsFor() + 1);
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // ScoringSystem::UpdatePaybackTakedowns  (X360 0x82338320)
    // ------------------------------------------------------------------------
    // Merge the two per-frame dirty-trick (payback) event queues into one local queue, then
    // tally each event onto the aggressor/victim CarScoreData by the event's status word
    // (DirtyTrickEvent::meDirtyTrickStatus, the 4th event word):
    //   status == 4 (succeeded):
    //       aggressor.miTakedowns                (+0x4C)  += 1
    //       victim.miTakedownsAgainst            (+0x50)  += 1
    //       aggressor.miPaybackTakedownsType4For (+0x118) += 1
    //       victim.miPaybackTakedownsType4Against(+0x11C) += 1
    //   status == 2 (used):
    //       aggressor.miPaybackTakedownsType2For (+0x110) += 1
    //       victim.miPaybackTakedownsType2Against(+0x114) += 1
    //
    // X360 detail (asm at 0x82338320): DirtyTrickQueue::Construct(local) then Append(local, A)
    // and Append(local, B) merge both inputs (the local's length field is also explicitly
    // zeroed before the appends). Loop i in [0, local.GetLength()): GetEvent(i) supplies the
    // aggressor index (word0), victim index (word1) and status (word3). For status 4 it maps
    // both indices via GetCarData (sub_8231DCD0), asserts each non-NULL ("lpAggressorCarData"
    // cpp:1072 / "lpVictimCarData" cpp:1073), and bumps +0x4C/+0x50/+0x118/+0x11C; for status 2
    // it does the same map + asserts (cpp:1087/1088) and bumps +0x110/+0x114. Matches the
    // keystone TWO queue-pointer signature.
    void ScoringSystem::UpdatePaybackTakedowns(const GameStateToNetworkInterface::DirtyTrickQueue* lpQueueA,
                                               const GameStateToNetworkInterface::DirtyTrickQueue* lpQueueB)
    {
        CarData* lpAggressorCarData;
        CarData* lpVictimCarData;
        GameStateToNetworkInterface::DirtyTrickQueue lPaybackEventQueue;
        lPaybackEventQueue.Construct();
        lPaybackEventQueue.Clear();
        lPaybackEventQueue.Append(*lpQueueA);
        lPaybackEventQueue.Append(*lpQueueB);

        for (s32 liPaybackQueueIndex = 0; liPaybackQueueIndex < lPaybackEventQueue.GetLength(); ++liPaybackQueueIndex)
        {
            const BrnNetwork::BrnNetworkModuleIO::DirtyTrickEvent lEvent =
                lPaybackEventQueue.GetEvent(liPaybackQueueIndex);

            const ::EActiveRaceCarIndex leAggressor =
                static_cast< ::EActiveRaceCarIndex>(static_cast<s32>(lEvent.meAggressorActiveRaceCarIndex)); // word0
            const ::EActiveRaceCarIndex leVictim =
                static_cast< ::EActiveRaceCarIndex>(static_cast<s32>(lEvent.meVictimActiveRaceCarIndex));    // word1
            const s32 liStatus = static_cast<s32>(lEvent.meDirtyTrickStatus);                                // word3

            if (liStatus == 4)
            {
                lpAggressorCarData = GetCarData(leAggressor);
                lpVictimCarData    = GetCarData(leVictim);
                CGS_ASSERT_AT(lpAggressorCarData != NULL, "lpAggressorCarData", CGS_ARTIST_FILE, 1072);
                CGS_ASSERT_AT(lpVictimCarData    != NULL, "lpVictimCarData", CGS_ARTIST_FILE, 1073);

                GameStateModuleIO::CarScoreData* lpAggressorScore = lpAggressorCarData->GetScoreData();
                GameStateModuleIO::CarScoreData* lpVictimScore    = lpVictimCarData->GetScoreData();

                lpAggressorScore->SetTakedowns(lpAggressorScore->GetTakedowns() + 1);                  // +0x4C
                lpVictimScore->SetTakedownsAgainst(lpVictimScore->GetTakedownsAgainst() + 1);          // +0x50
                lpAggressorScore->SetPaybackTakedownsType4For(
                    lpAggressorScore->GetPaybackTakedownsType4For() + 1);                              // +0x118
                lpVictimScore->SetPaybackTakedownsType4Against(
                    lpVictimScore->GetPaybackTakedownsType4Against() + 1);                             // +0x11C
            }
            else if (liStatus == 2)
            {
                lpAggressorCarData = GetCarData(leAggressor);
                lpVictimCarData    = GetCarData(leVictim);
                CGS_ASSERT_AT(lpAggressorCarData != NULL, "lpAggressorCarData", CGS_ARTIST_FILE, 1087);
                CGS_ASSERT_AT(lpVictimCarData    != NULL, "lpVictimCarData", CGS_ARTIST_FILE, 1088);

                GameStateModuleIO::CarScoreData* lpAggressorScore = lpAggressorCarData->GetScoreData();
                GameStateModuleIO::CarScoreData* lpVictimScore    = lpVictimCarData->GetScoreData();

                lpAggressorScore->SetPaybackTakedownsType2For(
                    lpAggressorScore->GetPaybackTakedownsType2For() + 1);                              // +0x110
                lpVictimScore->SetPaybackTakedownsType2Against(
                    lpVictimScore->GetPaybackTakedownsType2Against() + 1);                             // +0x114
            }
        }
    }
}

#undef CGS_ARTIST_FILE
