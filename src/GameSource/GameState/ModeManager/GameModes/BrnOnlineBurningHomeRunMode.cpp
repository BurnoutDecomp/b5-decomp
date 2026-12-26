#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineBurningHomeRunMode.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnOnlineBurningHomeRunMode.cpp"
// The file string of the mpGameStateModule tripwire ARTIST inlines from BrnModeManager.cpp:5700 (string at 0x82022AD8).
#define CGS_ARTIST_FILE_BRNMODEMANAGER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/BrnModeManager.cpp"
namespace BrnGameState
{
// X360: BrnGameState::OnlineBurningHomeRunMode::GetName. Trivial virtual override of GameMode::GetName;
// returns the mode's fixed name string. The virtual/trailing-const shape is from the DWARF
// declaration (the Hex-Rays pseudocode renders it as a plain function and drops const).
const char* OnlineBurningHomeRunMode::GetName() const
{
    return "OnlineBurningHomeRun";
}

// X360 vtable slot 24 (vtbl+96): 0x82C296C8 == `li r3,1; blr` at slot 24 of vtable 0x820D0960,
// against the GameMode base's 0x827E2F38 == `li r3,0; blr`. SetupGameMode @0x8234B158 reads it
// twice and HandleLoadingScreenLoaded @0x8234B8A8 once -- an online burning home run DOES put up a loading
// screen, which is what separates it from every offline mode.
bool OnlineBurningHomeRunMode::HasLoadingScreen() const
{
    return true;
}

// X360 vtable slot 26 (vtbl+104): 0x82C296C8 == `li r3,1; blr`. The name is not recovered (BrnOnlineGameMode.h).
bool OnlineBurningHomeRunMode::VirtualSlot26() const
{
    return true;
}
}

// FOLDED FROM BrnOnlineBurningHomeRunMode_wBT_05.cpp
// BrnGameState::OnlineBurningHomeRunMode::SwitchBurningHomeRunRunner -- its one caller is
// ModeManager::HandleBurningHomeRunRunnerSwitch (ProcessGameEvents case 155). The old runner goes to
// the red team with full infinite boost, the new runner to the blue team with none; the HUD gets a
// team-change message for each, a local new runner gets a second of invulnerability, and the
// runner counters restart from the new runner's crash count. A switch arriving less than a second
// after the previous one is ignored.

#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineBurningHomeRunMode.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // gpDebugPrint, gxMessageFilterFlags
#include "GameShared/GameClasses/Development/CgsStrStream.h"           // StrStreamBase::operator<<
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"       // VariableEventQueue::AddEvent
#include "GameSource/GameState/BrnGameStateModule.h"                   // GameStateModule::GetPlayerActiveRaceCarIndex
#include "GameSource/GameState/BrnGameStateModuleIO.h"                 // OutputBuffer::GetGameActionQueue
#include "GameSource/GameState/BrnGameActions.h"                       // SetBoostAction (170), PlayerInvulnerableAction (111)
#include "GameSource/GameState/ModeManager/BrnModeManager.h"           // GetScoringSystem / GetHUDMessageLogic / GetGameStateModule
#include "GameSource/GameState/ModeManager/Hud/BrnHUDMessageLogic.h"   // HUDMessageLogic::OnlineTeamChange
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h" // SetPlayerTeam / GetCarData
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"     // GameModeParams
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h"  // the start events + the round index
#include "GameSource/GameState/BrnGameEvents.h"                               // StartNetworkGameEvent / StartNetworkRoundEvent
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

namespace BrnGameState
{
// DWARF BrnOnlineBurningHomeRunMode.cpp:28. With this value in miMaxCrashesBeforeChange the runner
// role never changes hands and the HUD gets no countdown.
const s32 KI_UNLIMITED_NUMBER_OF_RUNNER_CRASHES = 6;

namespace
{
    // flt_82001DA0 == 0.5f.
    // KF_ONLINE_BURNING_HOME_RUN_TRAFFIC_DENSITY: the literal 0.5f at its uses (no DWARF name)
}

// X360: BrnGameState::OnlineBurningHomeRunMode::Start (0x82339968), DWARF BrnOnlineBurningHomeRunMode.cpp:50.
// Neither lpStartGameModeParams nor lpScoringSystem is read. Unlike the race and road rage this one sets only
// the clear-traffic flag and leaves the two route-finding styles at Construct's value. The inlined block
// under the first-round test is Random::Construct + SetSeed, as in OnlineRaceMode::Start.
void OnlineBurningHomeRunMode::Start(const StartGameModeParams* lpStartGameModeParams,
                                     GameModeParams*            lpGameModeParams,
                                     ScoringSystem*             lpScoringSystem)
{
    (void)lpStartGameModeParams;
    (void)lpScoringSystem;

    const GameStateModuleIO::StartNetworkGameEvent*  lpStartNetworkGameEvent  = mpModeManager->GetNetworkRoundManager()->GetNetworkGameEvent();
    const GameStateModuleIO::StartNetworkRoundEvent* lpStartNetworkRoundEvent = mpModeManager->GetNetworkRoundManager()->GetNetworkRoundEvent();

    const s32 liRoundNumber = mpModeManager->GetNetworkRoundManager()->GetCurrentRound();

    mbIsOnline = true;

    lpGameModeParams->Construct(GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN);

    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC);
    // PS3 DecFIGS BrnOnlineBurningHomeRunMode.cpp:62..:67 (OnlineBurningHomeRunMode::Start 0x1EB8D4): light trigger,
    // start mechanism, mbIsOnline, traffic density, progression ratio, boost strategy.
    lpGameModeParams->SetTrafficLightTriggerId(lpStartNetworkRoundEvent->mLightTriggerID);
    lpGameModeParams->SetStartMechanism(E_GAMEMODESTARTMECHANISM_SPIN_WHEELS_AT_LIGHTS);
    lpGameModeParams->mbIsOnline = true;
    lpGameModeParams->SetTrafficDensityScale(0.5f);
    lpGameModeParams->SetProgressionRankAsRatio(0.0f);
    lpGameModeParams->meOnlineBoostStrategy = static_cast<EBoostType_Stub>(lpStartNetworkGameEvent->GetBoostType());
    lpGameModeParams->SetOnlineTimeLimit(lpStartNetworkGameEvent->GetTimeLimit());

    CGS_ASSERT_AT(lpStartNetworkGameEvent->GetTimeLimit() > 0.0f, "lpStartNetworkGameEvent->GetTimeLimit() > 0.0f", CGS_ARTIST_FILE, 70);

    if (!lpStartNetworkGameEvent->GetTrafficOn())
    {
        lpGameModeParams->SetTrafficDensityScale(0.0f);
    }
    if (!lpStartNetworkGameEvent->IsTrafficCheckingOn())
    {
        lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_TRAFFIC_CHECKING_NOT_ALLOWED);
    }

    if (liRoundNumber == 0)
    {
        mRandom.Construct();
        mRandom.SetSeed(lpStartNetworkGameEvent->muRandomSeedForGame);
    }

    PickRandomRunnerAndSetTeams(lpStartNetworkGameEvent, lpGameModeParams);

    lpGameModeParams->mbInfiniteBoost = lpStartNetworkGameEvent->GetRedTeamInfiniteBoost();

    mpModeManager->SetOnlineLandmarks(lpGameModeParams, lpStartNetworkRoundEvent, liRoundNumber);
    mpModeManager->SetupOnlineStartingGrid(lpGameModeParams, lpStartNetworkGameEvent->miNumRaceCars, &mRandom, false);
    mpModeManager->SetOnlineRaceCars(lpGameModeParams, lpStartNetworkGameEvent);

    miNumCrashesWhenPlayerBecameRunner = 0;
    miNumCrashesAsRunner               = 0;
    miMaxCrashesBeforeChange           = lpStartNetworkGameEvent->GetNumRunnerCrashes();
    mfTimeSinceRunnerSwitch            = 0.0f;
}

// X360: BrnGameState::OnlineBurningHomeRunMode::PickRandomRunnerAndSetTeams (0x82316158), DWARF
// BrnOnlineBurningHomeRunMode.cpp:125 (locals :127 liRunnerIndex, :128 liGridIndex, :129 liNumberOfRaceCars).
// The draw is CgsRandom.h's RandomInt inlined (its "liMax >= liMin" / "luMod > 0" asserts, and the seed's
// old high word modulo the car count, are at 0x823161D8..0x82316260).
void OnlineBurningHomeRunMode::PickRandomRunnerAndSetTeams(const GameStateModuleIO::StartNetworkGameEvent* lpStartGameEvent,
                                                           GameModeParams* lpGameModeParams)
{
    s32 liRunnerIndex;
    s32 liGridIndex;
    const s32 liNumberOfRaceCars = lpStartGameEvent->miNumRaceCars;

    for (liGridIndex = 0; liGridIndex < lpStartGameEvent->miNumRaceCars; ++liGridIndex)
    {
        lpGameModeParams->maePlayerTeam[liGridIndex] = static_cast<EPlayerTeam_Stub>(GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM);
    }
    for (; liGridIndex < GameStateModuleIO::KI_MAX_RACE_CARS; ++liGridIndex)
    {
        lpGameModeParams->maePlayerTeam[liGridIndex] = static_cast<EPlayerTeam_Stub>(GameStateModuleIO::E_PLAYER_TEAM_NONE);
    }

    liRunnerIndex = mRandom.RandomInt(0, liNumberOfRaceCars - 1);
    CGS_ASSERT_AT(liRunnerIndex < liNumberOfRaceCars, "liRunnerIndex < liNumberOfRaceCars", CGS_ARTIST_FILE, 149);

    lpGameModeParams->maePlayerTeam[liRunnerIndex] = static_cast<EPlayerTeam_Stub>(GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM);
}

// X360: BrnGameState::OnlineBurningHomeRunMode::PreWorldUpdate (0x8234CFD0), DWARF BrnOnlineBurningHomeRunMode.cpp:165
// (locals :171 leRunnerRaceCarIndex, :172 lpCarData, :187 liNumberOfCrashesAsRunner).
//
// The clock adds `lfs f13, 4(TimerStatusInterface)` (0x8234D03C): the GAME timer's BASE step (the sim status
// starts at +24, the multiplier is +8), so it is the unscaled game step. SwitchBurningHomeRunRunner tests
// this clock against its one-second gate.
void OnlineBurningHomeRunMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                              const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                              const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
                                              const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                                              bool lbTakedownCamActive,
                                              const ScoringSystem* lpScoringSystem)
{
    GameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalCarInterface, lpActiveCarInterface, lbTakedownCamActive, lpScoringSystem);

    CGS_ASSERT_AT(lpScoringSystem, "lpScoringSystem", CGS_ARTIST_FILE, 180);

    mfTimeSinceRunnerSwitch += lpInput->GetTimerStatusInterface()->GetGameTimerStatus()->GetBaseTimeStep();

    const ::EActiveRaceCarIndex leRunnerRaceCarIndex =
        lpScoringSystem->GetNextTeamMember(::E_ACTIVE_RACE_CAR_INDEX_INVALID, GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM);
    if (leRunnerRaceCarIndex == ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        return;
    }

    const CarData* lpCarData = lpScoringSystem->GetCarData(leRunnerRaceCarIndex);
    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 197);
    CGS_ASSERT_AT(lpCarData->GetScoreData(), "lpCarData->GetScoreData()", CGS_ARTIST_FILE, 198);

    const s32 liNumberOfCrashesAsRunner = lpCarData->GetScoreData()->GetMarkedManTakedownsFor() - miNumCrashesWhenPlayerBecameRunner;
    if (liNumberOfCrashesAsRunner == miNumCrashesAsRunner)
    {
        return;
    }

    if (liNumberOfCrashesAsRunner >= miMaxCrashesBeforeChange && miMaxCrashesBeforeChange != KI_UNLIMITED_NUMBER_OF_RUNNER_CRASHES)
    {
        PickNewBurningHomeRunRunner(lpActiveCarInterface, lpOutput->GetGameActionQueue());
        return;
    }

    // Held back until the runner's crash has finished, so the HUD counts it once.
    if (!lpActiveCarInterface->GetRaceCarState(leRunnerRaceCarIndex)->mbCrashing)
    {
        CGS_ASSERT_AT(mpModeManager, "mpModeManager", CGS_ARTIST_FILE, 214);
        CGS_ASSERT_AT(mpModeManager->GetHUDMessageLogic(), "mpModeManager->GetHUDMessageLogic()", CGS_ARTIST_FILE, 215);

        if (miMaxCrashesBeforeChange != KI_UNLIMITED_NUMBER_OF_RUNNER_CRASHES)
        {
            mpModeManager->GetHUDMessageLogic()->BurningHomeRunRunnerCrashes(miMaxCrashesBeforeChange - liNumberOfCrashesAsRunner,
                                                                              leRunnerRaceCarIndex);
        }

        miNumCrashesAsRunner = liNumberOfCrashesAsRunner;
    }
}

// The shortest time between two switches. A named constant: ARTIST loads 1.0f again after the calls (0x82344A70, 0x82344B80),
// a literal would stay in its register. PROVISIONAL NAME: the function is X360-only.
static const f32 KF_MIN_TIME_BETWEEN_RUNNER_SWITCHES = 1.0f;

void OnlineBurningHomeRunMode::SwitchBurningHomeRunRunner(::EActiveRaceCarIndex            leOldRunnerRaceCarIndex,
                                                          ::EActiveRaceCarIndex            leNewRunnerRaceCarIndex,
                                                          GameStateModuleIO::OutputBuffer* lpOutputBuffer)
{
    CGS_ASSERT_AT(leOldRunnerRaceCarIndex >= ::E_ACTIVE_RACE_CAR_INDEX_0,
               "leOldRunnerRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 242);
    CGS_ASSERT_AT(leOldRunnerRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leOldRunnerRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 243);
    CGS_ASSERT_AT(leNewRunnerRaceCarIndex >= ::E_ACTIVE_RACE_CAR_INDEX_0,
               "leNewRunnerRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 245);
    CGS_ASSERT_AT(leNewRunnerRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leNewRunnerRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 246);

    CGS_ASSERT_AT(mpModeManager != NULL, "mpModeManager", CGS_ARTIST_FILE, 248);
    CGS_ASSERT_AT(mpModeManager->GetScoringSystem() != NULL, "mpModeManager->GetScoringSystem()", CGS_ARTIST_FILE, 249);
    CGS_ASSERT_AT(mpModeManager->GetHUDMessageLogic() != NULL, "mpModeManager->GetHUDMessageLogic()", CGS_ARTIST_FILE, 250);

    if (mfTimeSinceRunnerSwitch >= KF_MIN_TIME_BETWEEN_RUNNER_SWITCHES)   // flt_82001C98: the minimum time between two runner switches (ARTIST 0x82344A70)
    {
        mpModeManager->GetScoringSystem()->SetPlayerTeam(leOldRunnerRaceCarIndex, GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM);
        mpModeManager->GetScoringSystem()->SetPlayerTeam(leNewRunnerRaceCarIndex, GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM);
        mpModeManager->GetHUDMessageLogic()->OnlineTeamChange(leOldRunnerRaceCarIndex);
        mpModeManager->GetHUDMessageLogic()->OnlineTeamChange(leNewRunnerRaceCarIndex);

        GameStateModuleIO::SetBoostAction lSetBoostAction;
        lSetBoostAction.meRaceCarIndex  = leOldRunnerRaceCarIndex;
        lSetBoostAction.mxFlags         = GameStateModuleIO::SetBoostAction::KX_SET_INFINITE_BOOST_FLAG |
                                          GameStateModuleIO::SetBoostAction::KX_SET_BOOST_AMOUNT |
                                          GameStateModuleIO::SetBoostAction::KX_SET_BOOST_SEGMENTS;
        lSetBoostAction.mbInfiniteBoost = true;
        lSetBoostAction.mfBoostAmount   = 100.0f;   // flt_820049E0 (ARTIST 0x82344AD8)
        lSetBoostAction.miBoostSegments = 5;   // ARTIST 0x82344ADC li r11,5
        lpOutputBuffer->GetGameActionQueue()->AddGameAction(lSetBoostAction);   // DWARF call list: AddGameAction<SetBoostAction>

        lSetBoostAction.meRaceCarIndex  = leNewRunnerRaceCarIndex;
        lSetBoostAction.mxFlags         = GameStateModuleIO::SetBoostAction::KX_SET_INFINITE_BOOST_FLAG |
                                          GameStateModuleIO::SetBoostAction::KX_SET_BOOST_AMOUNT |
                                          GameStateModuleIO::SetBoostAction::KX_SET_BOOST_SEGMENTS;
        lSetBoostAction.mbInfiniteBoost = false;
        lSetBoostAction.mfBoostAmount   = 0.0f;   // flt_82001CC0 (ARTIST 0x82344B1C)
        lSetBoostAction.miBoostSegments = 1;   // ARTIST 0x82344B18 stw r30(=1),0x6c
        lpOutputBuffer->GetGameActionQueue()->AddGameAction(lSetBoostAction);   // DWARF call list: AddGameAction<SetBoostAction>

        // ARTIST 0x82344B3C..0x82344B68: the player-index read carries BrnModeManager.cpp:5700's null tripwire.
        if (leNewRunnerRaceCarIndex == mpModeManager->GetLocalPlayerActiveRaceCarIndex())
        {
            GameStateModuleIO::PlayerInvulnerableAction lInvulnerableAction;
            lInvulnerableAction.mfInvulnerableTime = 1.0f;   // flt_82001C98 (ARTIST 0x82344B80)
            lpOutputBuffer->GetGameActionQueue()->AddGameAction(lInvulnerableAction);
        }

        const CarData* lpCarData = mpModeManager->GetScoringSystem()->GetCarData(leNewRunnerRaceCarIndex);
        CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 312);
        CGS_ASSERT_AT(lpCarData->GetScoreData(), "lpCarData->GetScoreData()", CGS_ARTIST_FILE, 313);

        miNumCrashesWhenPlayerBecameRunner = lpCarData->GetScoreData()->GetMarkedManTakedownsFor();
        miNumCrashesAsRunner               = 0;
        mfTimeSinceRunnerSwitch            = 0.0f;
    }
    else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "INFO: Ignored switch runner event\n";
    }
}

}

// FOLDED FROM BrnOnlineBurningHomeRunMode_wN3_01.cpp
// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/GameModes/BrnOnlineBurningHomeRunMode_wN3_01.cpp
// ============================================================================
// Partfile of the BrnGameState::OnlineBurningHomeRunMode TU.
// OnlineBurningHomeRunMode::PickNewBurningHomeRunRunner. Callers:
// ModeManager::SetPlayerDisconnected, ModeManager::HandleNewHostEvent and the mode's own
// PreWorldUpdate (not reconstructed).
// ============================================================================

#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineBurningHomeRunMode.h"

#include "rw/math/fpu/constants.h"   // rw::math::fpu::MAX_FLOAT

#include "GameSource/GameState/ModeManager/BrnModeManager.h"        // ModeManager::GetScoringSystem
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/BrnGameActions.h"                    // SwitchBurningHomeRunRunnerAction
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"                          // Dot / operator- over Vector3

namespace BrnGameState
{

// The runner is the one blue-team car. Of the connected red-team cars, the one nearest the
// runner's current position (squared distance, strictly nearer wins, first found on a tie)
// becomes the new runner, announced by network player id as action 167. Nothing is posted when
// no red-team car qualifies.
void OnlineBurningHomeRunMode::PickNewBurningHomeRunRunner(
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
        GameStateModuleIO::GameActionQueue* lpActionQueue)
{
    // DWARF locals (BrnOnlineBurningHomeRunMode.cpp:301..:304, :326, :333/:334, :354/:355): leActiveRaceCarIndex,
    // lfShortestDistance, leClosestRaceCarIndex, lOldRunnerPosition, lpPotentialRunnerCarData,
    // lPotentialRunnerToOldRunner, lfDistanceToRunner, lBurningHomeRunRunner, lpCarData; the call list has
    // operator-= and MagnitudeSquared for the distance and AddGameAction<SwitchBurningHomeRunRunnerAction> for the
    // post. ARTIST reaches the ScoringSystem through the mode manager at every use (0x82344D80, 0x82344DD8,
    // 0x82344E74: `lwz 0xA0(this) ; addi 0xDB0`), so no local holds it.
    CGS_ASSERT_AT(lpActionQueue != NULL, "lpActionQueue", CGS_ARTIST_FILE, 344);
    CGS_ASSERT_AT(mpModeManager != NULL, "mpModeManager", CGS_ARTIST_FILE, 345);
    CGS_ASSERT_AT(mpModeManager->GetScoringSystem(), "mpModeManager->GetScoringSystem()", CGS_ARTIST_FILE, 346);

    // The runner is the first (only) blue-team car: GetNextTeamMember from before slot 0. ARTIST inlines that walk
    // here (0x82344CFC: the const GetCarData 0x8231DC18 under one `this` held across the loop, the postfix tripwire)
    // and calls the out-of-line copy (0x82320270) for the uniqueness assert below.
    ::EActiveRaceCarIndex leActiveRaceCarIndex =
        mpModeManager->GetScoringSystem()->GetNextTeamMember(::E_ACTIVE_RACE_CAR_INDEX_INVALID,
                                                             GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM);
    CGS_ASSERT_AT(leActiveRaceCarIndex != ::E_ACTIVE_RACE_CAR_INDEX_INVALID,
               "leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 350);

    Vector3 lOldRunnerPosition =
        lpActiveCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mTransform.Pos();

    CGS_ASSERT_AT(mpModeManager->GetScoringSystem()->GetNextTeamMember(leActiveRaceCarIndex,
                                                                       GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM) ==
                      ::E_ACTIVE_RACE_CAR_INDEX_INVALID,
                  "mpModeManager->GetScoringSystem()->GetNextTeamMember( leActiveRaceCarIndex, "
                  "GsmIO::E_PLAYER_TEAM_BLUE_TEAM ) == E_ACTIVE_RACE_CAR_INDEX_INVALID",
                  CGS_ARTIST_FILE, 354);

    // The candidate scan: the nearest connected red-team car (squared distance, strictly nearer wins, first found
    // on a tie) becomes the new runner.
    f32                   lfShortestDistance    = rw::math::fpu::MAX_FLOAT;   // 0x82020AFC
    ::EActiveRaceCarIndex leClosestRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    for (leActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        const CarData* lpPotentialRunnerCarData = mpModeManager->GetScoringSystem()->GetCarData(leActiveRaceCarIndex);
        if (lpPotentialRunnerCarData != NULL &&
            !lpPotentialRunnerCarData->GetScoreData()->GetDisconnected() &&
            lpPotentialRunnerCarData->GetTeam() == GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM)
        {
            Vector3 lPotentialRunnerToOldRunner =
                lpActiveCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mTransform.Pos();
            lPotentialRunnerToOldRunner -= lOldRunnerPosition;
            const f32 lfDistanceToRunner = rw::math::vpu::MagnitudeSquared(lPotentialRunnerToOldRunner);
            if (lfDistanceToRunner < lfShortestDistance)
            {
                lfShortestDistance    = lfDistanceToRunner;
                leClosestRaceCarIndex = leActiveRaceCarIndex;
            }
        }
    }

    if (leClosestRaceCarIndex != ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        CarData* lpCarData = mpModeManager->GetScoringSystem()->GetCarData(leClosestRaceCarIndex);
        CGS_ASSERT_AT(lpCarData != NULL, "lpCarData", CGS_ARTIST_FILE, 400);

        GameStateModuleIO::SwitchBurningHomeRunRunnerAction lBurningHomeRunRunner;
        lBurningHomeRunRunner.mNewRunnerPlayerID = lpCarData->GetNetworkPlayerID();
        lpActionQueue->AddGameAction(lBurningHomeRunRunner);
    }
}

}  // namespace BrnGameState

#undef CGS_ARTIST_FILE_BRNMODEMANAGER_CPP
#undef CGS_ARTIST_FILE
