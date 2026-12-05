#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineRaceMode.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\BurnoutConstants.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"            // BrnGameState::ModeManager (GetScoringSystem / GetGameStateModule / GetCurrentGameMode)
#include "GameSource/GameState/BrnGameStateModule.h"                    // BrnGameState::GameStateModule::GetPlayerActiveRaceCarIndex
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"  // BrnGameState::ScoringSystem / CarData / CarScoreData keystone
#include "GameSource/GameState/BrnGameStateSharedIO.h"                  // GameStateModuleIO::E_GMS_IN_PROGRESS, CarScoreData::GetFinishTime
#include "GameSource/BurnoutConstants.h"                                // EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_*
#include "GameShared/GameClasses/System/Timer/CgsTime.h"                // CgsSystem::Time
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"     // StartGameModeParams / GameModeParams
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h"  // the start events + the round index
#include "GameSource/GameState/BrnGameEvents.h"                               // StartNetworkGameEvent / StartNetworkRoundEvent
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"                 // BrnTraffic::TrafficData (GetHull)
#include "SharedClasses/Traffic/BrnTrafficHull.h"                             // BrnTraffic::Hull
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"                     // BrnTraffic::LightTriggerStartData / LightTriggerId
#include "SharedClasses/Trigger/BrnLandmark.h"                                // Landmark (GetBoxRegion)
#include "SharedClasses/Trigger/BrnRegion.h"                                  // BoxRegion::GetPosition
#include "SharedClasses/Trigger/BrnTriggerData.h"                             // TriggerData::GetLandmarkFromRegionIndex
#include "rw/math/vpu/vector3_operation.h"                                    // Normalize / AngleBetweenVectors / operator-
#include <cfloat>                                                             // FLT_MAX
#define CGS_ARTIST_BRNONLINERACEMODE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnOnlineRaceMode.cpp"
namespace BrnGameState
{
namespace
{
    // Seed for the "earliest finish time" scan: larger than any plausible race finish time, so the
    // first finisher always wins the min(). X360 flt_82020E90 == 7200.0 (two hours), the literal the
    // pseudocode decodes for PreWorldUpdate's initial shortest-time value.
    const f32 KF_NO_WINNER_TIME_SECONDS = 7200.0f;

    // Grace window granted to the field after the winner finishes (PreWorldUpdate) / the maximum the
    // local player may finish behind the winner before the diagnostic assert fires (GetOutroTimeout).
    // X360 flt_82022E34 == 20.0 (the `+ 20.0` literal the pseudocode decodes, reused for the
    // `difference > 20.0` test).
    const f32 KF_OUTRO_GRACE_SECONDS = 20.0f;

    // Original ARTIST XEX: 0x82004FD8, BE 41c80000 = 25.0f. The finished-player
    // hold subtracts the player's finish-time delta from this base (GetOutroTimeout 82330FD0).
    const f32 KF_OUTRO_BASE_SECONDS = 25.0f;

    // Original ARTIST XEX: 0x82020F98, BE 40a00000 = 5.0f.
    const f32 KF_OUTRO_NOT_FINISHED_SECONDS = 5.0f;

    // flt_82021210 == 0.40000001f, the exact single-precision value Start stores.
    const f32 KF_ONLINE_RACE_TRAFFIC_DENSITY = 0.40000001f;

    // `li r27,1` / `stw r27,0x840` and `stw r27,0x844` @0x82338F18. The console value only; the
    // member is still the ERouteFindingStyle_Stub placeholder, so the enumerator has no name here.
    const s32 KI_ONLINE_RACE_ROUTE_FINDING_STYLE = 1;

}

// X360: BrnGameState::OnlineRaceMode::GetName (already owned by the GetName-only sibling TU).
const char* OnlineRaceMode::GetName() const
{
    return "OnlineRace";
}

// ===========================================================================
// X360: BrnGameState::OnlineRaceMode::PreWorldUpdate (0x82330EB0).
//
// Runs the base per-frame tick, then -- while the current game mode is mid-race
// (E_GMS_IN_PROGRESS) -- recomputes the online race's post-finish time limit: once the
// winner has crossed the line, the remaining racers are given the winner's finish time
// plus a fixed grace window to complete.
//
// SIGNATURE WIDENED 2026-08-26 (wave-B fix round): this overrides GameMode vtable slot 2, which
// the console dispatches with SIX arguments (UpdateCurrentMode @0x82350EC8:
// `(*(**(a1+3480)+8))(mode, a2, a3, a8, a28, a30, a1+3504)`). The previous declaration was no-arg,
// matching the then-committed base; once the base was corrected to the console shape, a no-arg
// override would have silently minted a NEW vtable slot instead of binding to slot 2.
//
// The body is unchanged: the ScoringSystem it needs is still reached through the owning
// ModeManager (ModeManager::GetScoringSystem -- the X360 reaches the SAME embedded object as
// *(mpModeManager+0xDB0)), because the base's 6th parameter is `const ScoringSystem*` while the
// winner-time leg calls the non-const SetTimeLimitSeconds. That is the console's own object, not
// a stand-in.
//
// The X360 pseudocode renders this as `float* PreWorldUpdate(...)`; that return value is the
// inherited sret/this artifact of the chained calls and carries no result -- the override is void.
// ===========================================================================
void OnlineRaceMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                    const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                    const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCars,
                                    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                    bool lbPaused,
                                    const ScoringSystem* lpScoringSystem)
{
    // Base per-frame tick (rival-visibility scan + drive the current state's Update()) -- the
    // console forwards its own arguments straight through.
    GameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalRaceCars, lpActiveRaceCars,
                             lbPaused, lpScoringSystem);

    // Only recompute the time limit while the race is actually in progress. The X360 reads the
    // current mode's state off the ModeManager's current game mode (*(mpModeManager+0xD98), its
    // meCurrentState @+0x28); de-inlined to the named ModeManager / GameMode accessors.
    const GameMode* lpCurrentGameMode = GetModeManager()->GetCurrentGameMode();
    if (lpCurrentGameMode != NULL &&
        lpCurrentGameMode->GetCurrentState() == GameStateModuleIO::E_GMS_IN_PROGRESS)
    {
        // Named apart from the (const) 6th parameter above so nothing shadows: the base signature
        // hands us `const ScoringSystem*`, and the winner-time leg needs the mutable object.
        // Console reaches the same embedded ScoringSystem either way (*(mpModeManager+0xDB0)).
        ScoringSystem* lpMutableScoringSystem = GetModeManager()->GetScoringSystem();

        // Find the earliest (smallest positive) finish time across all active-race-car slots: the
        // race winner's time. Slots that have not finished report a zero finish time and are skipped.
        // Seed at 7200.0 s (two hours) -- larger than any plausible finish time.
        f32 lfWinnersTime = KF_NO_WINNER_TIME_SECONDS;
        for (s32 leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leEnumIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             ++leEnumIndex)
        {
            const f32 lfFinishTime =
                lpMutableScoringSystem->GetFinishTime(static_cast<EActiveRaceCarIndex>(leEnumIndex)).GetFloatVal();
            if (lfFinishTime > 0.0f && lfFinishTime < lfWinnersTime)
            {
                lfWinnersTime = lfFinishTime;
            }

            CGS_ASSERT_AT(leEnumIndex + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 39);
        }

        // A winner exists -> cap the remaining racers' clock at the winner's time + the grace window.
        if (lfWinnersTime < KF_NO_WINNER_TIME_SECONDS)
        {
            lpMutableScoringSystem->SetTimeLimitSeconds(lfWinnersTime + KF_OUTRO_GRACE_SECONDS);
        }
    }
}

// ===========================================================================
// X360: BrnGameState::OnlineRaceMode::GetOutroTimeout (0x82330FD0).
//
// The post-race outro hold time for an online race, in seconds. The X360 body:
//   - asserts the ModeManager has a GameStateModule, then reads the local player's active-race-car
//     slot (GameStateModule::GetPlayerActiveRaceCarIndex), asserting it is valid;
//   - scans every active-race-car slot for the race winner's finish time (the smallest positive
//     finish time -- empty slots report a zero time);
//   - reads the local player's own finish time;
//   - when the local player has finished (non-zero time), asserts the player did not finish before
//     the winner and that they finished within the grace window, then returns
//     (KF_OUTRO_BASE_SECONDS - (localPlayersTime - winnersTime)) -- i.e. the closer the player
//     finished to the winner, the longer the outro hold;
//   - when the local player has not finished, returns the fixed not-finished outro
//     (KF_OUTRO_NOT_FINISHED_SECONDS).
//
// The X360 pseudocode renders the return as `float*` (the sret/this artifact threaded through the
// chained Time / assert calls); the actual result is the f32 timeout.
// ===========================================================================
f32 OnlineRaceMode::GetOutroTimeout() const
{
    GameStateModule* lpGameStateModule = GetModeManager()->GetGameStateModule();
    CGS_ASSERT_AT(lpGameStateModule, "mpGameStateModule", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/BrnModeManager.cpp", 5700);

    const EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex =
        lpGameStateModule->GetPlayerActiveRaceCarIndex();
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
               "leLocalPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNONLINERACEMODE_FILE, 268);

    ScoringSystem* lpScoringSystem = GetModeManager()->GetScoringSystem();

    // Find the race winner's finish time (the smallest positive finish time across all slots). Empty
    // slots have a NULL CarData and report a zero finish time. The winner is seeded by the first
    // positive time seen (lfWinnersTime == 0.0 means "none seen yet").
    f32 lfWinnersTime = 0.0f;
    for (s32 leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         ++leActiveRaceCarIndex)
    {
        CGS_ASSERT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
                   (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)");

        const CarData* lpCarData =
            lpScoringSystem->GetCarData(static_cast<EActiveRaceCarIndex>(leActiveRaceCarIndex));
        const CgsSystem::Time lFinishTime =
            (lpCarData != NULL) ? lpCarData->GetScoreData()->GetFinishTime()
                                : CgsSystem::Time(0.0f);
        const f32 lfFinishTime = lFinishTime.GetFloatVal();

        if (lfWinnersTime == 0.0f || (lfFinishTime > 0.0f && lfFinishTime < lfWinnersTime))
        {
            lfWinnersTime = lfFinishTime;
        }

        CGS_ASSERT_AT(leActiveRaceCarIndex + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 39);
    }

    // The local player's own finish time.
    CGS_ASSERT((leLocalPlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
               (leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
               "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)");

    const CarData* lpLocalPlayerCarData = lpScoringSystem->GetCarData(leLocalPlayerActiveRaceCarIndex);
    const CgsSystem::Time lLocalPlayerFinishTime =
        (lpLocalPlayerCarData != NULL) ? lpLocalPlayerCarData->GetScoreData()->GetFinishTime()
                                       : CgsSystem::Time(0.0f);
    const f32 lfLocalPlayersTime = lLocalPlayerFinishTime.GetFloatVal();

    // If the local player has finished, the outro hold scales with how close they finished to the
    // winner. If they have not finished, return the fixed not-finished outro.
    if (lfLocalPlayersTime != 0.0f)
    {
        CGS_ASSERT_AT(lfLocalPlayersTime >= lfWinnersTime, "lfLocalPlayersTime >= lfWinnersTime", CGS_ARTIST_BRNONLINERACEMODE_FILE, 298);

        const f32 lfTimeBehindWinner = lfLocalPlayersTime - lfWinnersTime;
        if (lfTimeBehindWinner > KF_OUTRO_GRACE_SECONDS)
        {
            // Diagnostic assert (X360 builds the message inline from the three times before firing).
            CGS_ASSERT(lfTimeBehindWinner <= KF_OUTRO_GRACE_SECONDS,
                       "lfLocalPlayersTime - lfWinnersTime <= KF_OUTRO_GRACE_SECONDS");
        }

        return KF_OUTRO_BASE_SECONDS - lfTimeBehindWinner;
    }

    return KF_OUTRO_NOT_FINISHED_SECONDS;
}

// X360 vtable slot 24 (vtbl+96): 0x82C296C8 == `li r3,1; blr` at slot 24 of vtable 0x820D07F0,
// against the GameMode base's 0x827E2F38 == `li r3,0; blr`. SetupGameMode @0x8234B158 reads it
// twice and HandleLoadingScreenLoaded @0x8234B8A8 once -- an online race DOES put up a loading
// screen, which is what separates it from every offline mode.
bool OnlineRaceMode::HasLoadingScreen() const
{
    return true;
}

// ===========================================================================
// X360: BrnGameState::OnlineRaceMode::Start (0x82338EB8), DWARF BrnOnlineRaceMode.cpp:53 (locals :55
// lpStartNetworkRaceEvent, :56 lpStartNetworkRoundEvent, :57 liCurrentRound, :58 lbIsFirstRound, :59
// lpFirstCheckpoint).
//
// lpStartGameModeParams only goes on to GetBestStartGridID, and lpScoringSystem is never read. The mode
// type is the literal `li r4,0xA`, not the start params' own. The grid goes on the junction light that
// faces the round's first landmark most directly. The inlined block under the first-round test is
// Random::Construct followed by Random::SetSeed(muRandomSeedForGame); later rounds keep the generator
// where the last round left it.
// ===========================================================================
void OnlineRaceMode::Start(const StartGameModeParams* lpStartGameModeParams,
                           GameModeParams*            lpGameModeParams,
                           ScoringSystem*             lpScoringSystem)
{
    (void)lpScoringSystem;

    const NetworkRoundManager* lpNetworkRoundManager = GetModeManager()->GetNetworkRoundManager();
    const GameStateModuleIO::StartNetworkGameEvent*  lpStartNetworkRaceEvent  = lpNetworkRoundManager->GetNetworkGameEvent();
    const GameStateModuleIO::StartNetworkRoundEvent* lpStartNetworkRoundEvent = lpNetworkRoundManager->GetNetworkRoundEvent();
    const s32  liCurrentRound = lpNetworkRoundManager->GetCurrentRound();
    const bool lbIsFirstRound = (liCurrentRound == 0);

    mbIsOnline = true;

    lpGameModeParams->Construct(GameStateModuleIO::E_MODE_ONLINE_RACE);

    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(KI_ONLINE_RACE_ROUTE_FINDING_STYLE));
    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_USES_NAVIGATION);
    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_HAS_ROUTE | GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC);   // `oris 0x2000 / ori 0x2800`
    lpGameModeParams->SetDefaultAIRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(KI_ONLINE_RACE_ROUTE_FINDING_STYLE));
    lpGameModeParams->mbIsOnline = true;
    lpGameModeParams->SetTrafficDensityScale(KF_ONLINE_RACE_TRAFFIC_DENSITY);
    lpGameModeParams->mbInfiniteBoost = false;
    lpGameModeParams->SetProgressionRankAsRatio(0.0f);
    lpGameModeParams->SetStartMechanism(E_GAMEMODESTARTMECHANISM_SPIN_WHEELS_AT_LIGHTS);
    lpGameModeParams->meOnlineBoostStrategy = static_cast<EBoostType_Stub>(lpStartNetworkRaceEvent->GetBoostType());

    CGS_ASSERT_AT(lpStartNetworkRoundEvent->miNumLandmarksInRound > 0,
                  "lpStartNetworkRoundEvent->miNumLandmarksInRound > 0", CGS_ARTIST_BRNONLINERACEMODE_FILE, 85);

    const BrnTrigger::Landmark* lpFirstCheckpoint = GetModeManager()->GetTriggerData()->GetLandmarkFromRegionIndex(
        lpStartNetworkRoundEvent->maLandmarks[0]);

    lpGameModeParams->SetTrafficLightTriggerId(GetBestStartGridID(lpStartNetworkRoundEvent->mLightTriggerID,
                                                                  lpStartGameModeParams,
                                                                  lpFirstCheckpoint->GetBoxRegion()->GetPosition()));

    if (!lpStartNetworkRaceEvent->GetTrafficOn())
    {
        lpGameModeParams->SetTrafficDensityScale(0.0f);
    }
    if (!lpStartNetworkRaceEvent->IsTrafficCheckingOn())
    {
        lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_TRAFFIC_CHECKING_NOT_ALLOWED);
    }

    if (lbIsFirstRound)
    {
        mRandom.Construct();
        mRandom.SetSeed(lpStartNetworkRaceEvent->muRandomSeedForGame);
    }

    for (s32 liPlayer = 0; liPlayer < GameStateModuleIO::KI_MAX_RACE_CARS; ++liPlayer)
    {
        lpGameModeParams->maePlayerTeam[liPlayer] = static_cast<EPlayerTeam_Stub>(lpStartNetworkRaceEvent->maePlayerTeam[liPlayer]);
    }

    GetModeManager()->SetOnlineLandmarks(lpGameModeParams, lpStartNetworkRoundEvent, liCurrentRound);

    // The first round shuffles the grid; later rounds line up by the standings so far
    // (`cntlzw r11, r27 / extrwi r7, r11, 1,26` == first-round flag negated).
    GetModeManager()->SetupOnlineStartingGrid(lpGameModeParams, lpStartNetworkRaceEvent->miNumRaceCars,
                                              &mRandom, !lbIsFirstRound);
    GetModeManager()->SetOnlineRaceCars(lpGameModeParams, lpStartNetworkRaceEvent);
}

// ===========================================================================
// X360: BrnGameState::OnlineRaceMode::GetBestStartGridID (0x82330B88), DWARF BrnOnlineRaceMode.cpp:132.
//
// Collects every light of lLightTriggerID's junction (the hull's junction lookup maps a light to its
// junction), then picks the one whose start direction makes the smallest angle with the direction from its
// start position to the round's first checkpoint. lpStartGameModeParams arrives in r6 and is never read.
// ===========================================================================
LightTriggerId OnlineRaceMode::GetBestStartGridID(LightTriggerId             lLightTriggerID,
                                                  const StartGameModeParams* lpStartGameModeParams,
                                                  const Vector3              lFirstCheckpointPosition)
{
    (void)lpStartGameModeParams;

    LightTriggerId lLightIDs[KI_MAX_LIGHTS_IN_ONE_JUNCTION];
    Vector3        laLightDirections[KI_MAX_LIGHTS_IN_ONE_JUNCTION];
    Vector3        laLightPositions[KI_MAX_LIGHTS_IN_ONE_JUNCTION];

    s32 liNumLightsFound;
    s32 liLightIndex;
    u8  luLookupIndex;

    s32 liBestLightIndex = -1;
    f32 lfMinAngleFound  = FLT_MAX;

    const BrnTraffic::TrafficData* lpTrafficData = GetModeManager()->GetTrafficData();
    const BrnTraffic::Hull* lpHull = lpTrafficData->GetHull(lLightTriggerID.GetHull());
    const u8 luJunctionIndex = lpHull->mpaLightTriggerJunctionLookup[lLightTriggerID.GetLightTriggerIndex()];

    CGS_ASSERT_AT(lpHull->muNumLightTriggers == lpHull->muNumLightTriggersStartData,
                  "lpHull->muNumLightTriggers == lpHull->muNumLightTriggersStartData", CGS_ARTIST_BRNONLINERACEMODE_FILE, 159);

    liNumLightsFound = 0;
    for (luLookupIndex = 0; luLookupIndex < lpHull->muNumLightTriggers; ++luLookupIndex)
    {
        if (luJunctionIndex == lpHull->mpaLightTriggerJunctionLookup[luLookupIndex])
        {
            const BrnTraffic::LightTriggerStartData* lpStartData = &lpHull->mpaLightTriggerStartData[luLookupIndex];

            CGS_ASSERT_AT(liNumLightsFound < KI_MAX_LIGHTS_IN_ONE_JUNCTION,
                          "liNumLightsFound < KI_MAX_LIGHTS_IN_ONE_JUNCTION", CGS_ARTIST_BRNONLINERACEMODE_FILE, 169);

            lLightIDs[liNumLightsFound].Set(lLightTriggerID.GetHull(), luLookupIndex);
            laLightDirections[liNumLightsFound] = lpStartData->GetStartDirection(0);
            laLightPositions[liNumLightsFound]  = lpStartData->GetStartPosition(0);
            ++liNumLightsFound;
        }
    }

    CGS_ASSERT_AT(liNumLightsFound > 0, "liNumLightsFound > 0", CGS_ARTIST_BRNONLINERACEMODE_FILE, 179);

    for (liLightIndex = 0; liLightIndex < liNumLightsFound; ++liLightIndex)
    {
        const Vector3 lStartToTarget    = rw::math::vpu::Normalize(lFirstCheckpointPosition - laLightPositions[liLightIndex]);
        const f32     lfCurrentAngle    = rw::math::vpu::AngleBetweenVectors(lStartToTarget, laLightDirections[liLightIndex]);

        if (lfCurrentAngle < lfMinAngleFound)
        {
            liBestLightIndex = liLightIndex;
            lfMinAngleFound  = lfCurrentAngle;
        }
    }

    CGS_ASSERT_AT(liBestLightIndex >= 0, "liBestLightIndex >= 0", CGS_ARTIST_BRNONLINERACEMODE_FILE, 198);

    return lLightIDs[liBestLightIndex];
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNONLINERACEMODE_FILE
