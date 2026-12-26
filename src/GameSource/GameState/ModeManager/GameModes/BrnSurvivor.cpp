#include "GameSource/GameState/ModeManager/GameModes/BrnSurvivor.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/ModeManager/Debug/BrnModeManagerDebugComponent.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnSurvivor.cpp"
namespace BrnGameState
{
const f32 SurvivorMode::KF_OUTRO_TIME_SECONDS            = 0.0f;
const f32 SurvivorMode::KF_RAMP_CHANGED                  = 0.1f;
const f32 SurvivorMode::KF_CLOSE_TO_FINISH_RAMP_DISTANCE = 2000.0f;

// ARTIST 0x823322B8. The live tuning globals at 0x82CDB7BC..C8 have image defaults
// 2, 4, 5.0f, 5.0f and are also registered by ModeManagerDebugComponent::OnActivate.
void SurvivorMode::Start(const StartGameModeParams* lpStartGameModeParams,
                         GameModeParams* lpGameModeParams, ScoringSystem*)
{
    CGS_ASSERT_AT(lpStartGameModeParams->GetEventData(), "lpEventData", CGS_ARTIST_FILE, 67);
    const BrnProgression::ProgressionRankData* lpProgressionRankData = lpStartGameModeParams->GetProgressionRankData();
    CGS_ASSERT_AT(lpProgressionRankData, "lpProgressionRankData", CGS_ARTIST_FILE, 70);
    lpGameModeParams->Construct(lpStartGameModeParams->GetGameModeType());

    // DWARF's call list (_compile BrnGameStateScoringAndModesUnity.cpp:5791..) runs GetProgressionRankAsRatio,
    // rw::math::fpu::Min<int32_t> (operands by reference, so ARTIST reloads the member, 0x823323EC), no locals.
    miMaxOpponentCount = static_cast<s32>(((static_cast<f32>(giMarkedManMaxOpponentCount) + 1.0f)
        - static_cast<f32>(giMarkedManMinOpponentCount)) * lpStartGameModeParams->GetProgressionRankAsRatio()
        + static_cast<f32>(giMarkedManMinOpponentCount));
    miMaxOpponentCount = rw::math::fpu::Min<s32>(miMaxOpponentCount, giMarkedManMaxOpponentCount);
    // PS3 line table BrnSurvivor.cpp:81 event junction (+0x44), :82 junction (+0x48), :83 network player
    // count, :84 rival count (ARTIST 0x82332408..0x82332428).
    lpGameModeParams->muEventJunctionID = lpStartGameModeParams->GetEventJunctionId();
    lpGameModeParams->muJunctionID = lpStartGameModeParams->GetJunctionID();
    lpGameModeParams->miNumNetworkPlayers = 0;
    lpGameModeParams->SetNumRivals(miMaxOpponentCount);

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetTrafficDensitySurvival() :     "
                                  << lpProgressionRankData->GetTrafficDensitySurvival() << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpStartGameModeParams->GetTrafficDensity() :             "
                                  << lpStartGameModeParams->GetTrafficDensity() << "\n";
    lpGameModeParams->SetTrafficDensityScale(lpStartGameModeParams->GetTrafficDensity() * lpProgressionRankData->GetTrafficDensitySurvival());
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetLargeVehicleProbability() :    "
                                  << lpProgressionRankData->GetLargeVehicleProbability() << "\n";
    lpGameModeParams->SetLargeVehicleProbability(lpProgressionRankData->GetLargeVehicleProbability());
    lpGameModeParams->SetProgressionRankAsRatio(lpStartGameModeParams->GetProgressionRankAsRatio());
    lpProgressionRankData->GetOvertakingDifficulty(lpGameModeParams->mfOvertakingDifficulty);
    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    lpGameModeParams->SetDefaultAIRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(6));
    // 0x823325A0..D0: OR 0x00000006E4016823; Hex-Rays corrupts both halves.
    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_SET_CARS_TO_START_GRID
        | GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
        | GameModeParams::KU_FLAG_WRAP_AI_CARS_WHEN_OUT_OF_RANGE
        | GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC
        | GameModeParams::KU_FLAG_HAS_ROUTE
        | GameModeParams::KU_FLAG_AI_DRIVE_BY_START
        | GameModeParams::KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL
        | GameModeParams::KU_FLAG_ROLLING_START
        | GameModeParams::KU_FLAG_USES_NAVIGATION
        | GameModeParams::KU_FLAG_AI_PERSISTENT_DAMAGE
        | GameModeParams::KU_FLAG_AI_RESET_ON_TRACK_BEHIND
        | GameModeParams::KU_FLAG_ENFORCE_SOFT_TAKEDOWNS
        | GameModeParams::KU_FLAG_SET_OPPONENTS_TO_COPS);
    lpGameModeParams->SetStartMechanism(lpStartGameModeParams->GetStartMechanism());
    lpGameModeParams->SetTrafficLightTriggerId(lpStartGameModeParams->GetTrafficLightTriggerId());
    mpModeManager->SetStartingGrid(lpGameModeParams, lpGameModeParams->GetNumRivals() + 1, false);
    lpGameModeParams->SetAISpeedSelectionMethod(static_cast<EAISpeedSelMethod_Stub>(2));
    lpGameModeParams->SetAIAggresiveCarCount(miMaxOpponentCount);
    lpGameModeParams->SetPlayerWreckCount(CalculateMaxPlayerWrecks(lpStartGameModeParams));
    // ARTIST 0x8233263C..0x82332670: splats of the two ramp-time globals and of the params' rank ratio,
    // vsubfp then vmaddfp = rw::math::vpu::Lerp(a, b, t) = a + (b - a) * t (DWARF's call list names Lerp,
    // three VecFloat constructors, Subtract and VecFloat::operator float; scalar_operation_inline.h:69). The f32
    // operands convert implicitly: ARTIST loads min, max, ratio; explicit VecFloat( ) operands load the ratio first.
    // The PS3 line table orders the statements BrnSurvivor.cpp:130 (this one), :131 (ramp timer), :134, :135, :138.
    mfMaxRampTimer = rw::math::vpu::Lerp(gfMarkedManMaxRampTime, gfMarkedManMinRampTime, lpGameModeParams->mfProgressionRankAsRatio);
    mfRampTimer = 0.0f;
    miBroadcastOpponentCount = 0;
    mbInShortcut = false;
    mfTimeInReverse = 0.0f;
}

// ARTIST 0x8234D188. Update the threat ramp before publishing it to the HUD.
void SurvivorMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
    const GameStateModuleIO::PreWorldInputBuffer* lpInput,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
    bool lbTakedownCamActive, const ScoringSystem* lpScoringSystem)
{
    const f32 lfTimeStep = lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
    // The ramp test is `bge` past the add: an unordered compare skips it, as `<` does.
    if (GetCurrentState() == GameStateModuleIO::E_GMS_IN_PROGRESS && mfRampTimer < mfMaxRampTimer)
        mfRampTimer += lfTimeStep;
    GameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalCarInterface, lpActiveCarInterface, lbTakedownCamActive, lpScoringSystem);
    if (lpActiveCarInterface->GetPlayerRaceCarState()->mbCrashing)
        mfRampTimer = 0.0f;

    // DWARF _compile BrnGameStateScoringAndModesUnity.cpp:10778: liAllowedOpponentCount (cpp:184), the block's
    // lfTimeOpponentRatio (:188) / lfPlayerDistanceToFinish (:189), lfDistanceToFinishOpponentRatio (:197) and
    // rw::math::vpu::Min<int>, which takes its operands by reference (ARTIST reloads the member, 0x8234D318).
    s32 liAllowedOpponentCount = 0;
    if (!mbInShortcut)
    {
        const f32 lfTimeOpponentRatio = mfRampTimer / mfMaxRampTimer;
        const f32 lfPlayerDistanceToFinish = lpScoringSystem->GetRaceCarDistanceToFinish(lpActiveCarInterface->GetPlayerActiveRaceCarIndex());
        liAllowedOpponentCount = static_cast<s32>(static_cast<f32>(miMaxOpponentCount) * lfTimeOpponentRatio);
        // `bge` past the near-finish term: an unordered distance adds nothing, as `<` does.
        if (lfPlayerDistanceToFinish < KF_CLOSE_TO_FINISH_RAMP_DISTANCE)   // the pool's 0x82004D08
        {
            // The two fctiwz conversions happen BEFORE their integer sum.
            // (count * ratio, the order of the line above: it decides the operand order of the fadds at 0x8234D3D8.)
            const f32 lfDistanceToFinishOpponentRatio = -(lfPlayerDistanceToFinish / KF_CLOSE_TO_FINISH_RAMP_DISTANCE) + 1.0f;   // a sum in PS3 :198; * 0.0005, 0x82029250
            liAllowedOpponentCount += static_cast<s32>(static_cast<f32>(miMaxOpponentCount + 1)
                                                         * lfDistanceToFinishOpponentRatio);
        }
        liAllowedOpponentCount = rw::math::vpu::Min(miMaxOpponentCount, liAllowedOpponentCount);
    }
    mbInShortcut = false;
    if (miBroadcastOpponentCount != liAllowedOpponentCount)
    {
        UpdateOpponents(lpOutput, liAllowedOpponentCount);
        miBroadcastOpponentCount = liAllowedOpponentCount;
    }
    if (lpActiveCarInterface->IsPlayerCarActive() && !lpActiveCarInterface->IsPlayerCarCrashing()
        && lpActiveCarInterface->GetPlayerRaceCarState()->mi8Gear == 0)
        mfTimeInReverse += lfTimeStep;
    else
        mfTimeInReverse = 0.0f;
}

// ARTIST 0x823451F8. Slot zero is the player, hence count + 1.
void SurvivorMode::UpdateOpponents(GameStateModuleIO::OutputBuffer* lpOutput, s32 liOpponentCount)
{
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "<AI> Allowed in Marked man :";
    // DWARF locals leActiveRaceCarIndex (cpp:273) and lAllowToJoin (cpp:279), AddGameAction<
    // AllowCarToJoinRoadRageAction>; ARTIST tests the bool first and the message filter in each arm
    // (0x82345298..0x823452B0), the shape of one filtered debug print per arm.
    for (::EActiveRaceCarIndex leActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        GameStateModuleIO::AllowCarToJoinRoadRageAction lAllowToJoin;
        lAllowToJoin.mActiveRaceCarIndex = leActiveRaceCarIndex;
        lAllowToJoin.mbAllowedInRoadRage = leActiveRaceCarIndex < liOpponentCount + 1;
        if (lAllowToJoin.mbAllowedInRoadRage)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Yes,";
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "No,";
        }
        lpOutput->GetGameActionQueue()->AddGameAction(lAllowToJoin);
    }
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "\n";
}

// ARTIST 0x82316318: preserve the ordered comparisons in the original exit ladder.
bool SurvivorMode::ShouldExit(const ScoringSystem* lpScoringSystem) const
{
    // ARTIST reads the two times from the scoring system at each use (`lfs 0x5CF0(r4)` again at 0x8231632C /
    // 0x82316364 / 0x8231637C): no locals, the accessors are evaluated in place.
    // 3.0f is 0x82020F90, the unity's shared literal (0x82316320).
    if (!(lpScoringSystem->GetPlayerNoInputTime() < 3.0f) && !(lpScoringSystem->GetPlayerStationaryTime() < 3.0f))
        return true;
    // 7.0f is 0x820054D0.
    if (mfTimeInReverse > 7.0f)
        return true;
    // Both tests are `ble` to the false return, so an unordered time also answers false.
    // 4.0f is 0x820211D4, the second 3.0f is 0x82020F90.
    if (lpScoringSystem->GetPlayerNoInputTime() > 4.0f
        // 0x82020F90
        && lpScoringSystem->GetPlayerStationaryTime() > 3.0f)
    {
        // 10.0f is 0x82004A20.
        if (!mbVisibleCars || lpScoringSystem->GetPlayerStationaryTime() > 10.0f)
            return true;
    }
    return false;
}

// ARTIST 0x82316398 / 0x827E2580.
void SurvivorMode::OnPlayerInShortCut() { mbInShortcut = true; }
void SurvivorMode::OnPlayerUsesPaintShop() { mfRampTimer = 0.0f; }

// ARTIST 0x823163A8: r4 is scoring, r5 is the result action (not r3/r4).
void SurvivorMode::FillInGameModeSpecificResults(const ScoringSystem* lpScoringSystem,
                                                GameStateModuleIO::FinishedModeAction* lpAction)
{
    // ARTIST 0x823163B0..B8 branches (li 2 ; bne ; li 1): an if/else, not arithmetic.
    if (lpScoringSystem->IsPlayerTotalled())
    {
        lpAction->miFinishPosition = 2;
    }
    else
    {
        lpAction->miFinishPosition = 1;
    }
}

// X360: BrnGameState::SurvivorMode::GetName.
const char* SurvivorMode::GetName() const
{
    return "Survivor";
}

// X360: BrnGameState::SurvivorMode::GetOutroTimeout. Returns the fixed constant (0.0). The DWARF
// declaration (virtual / trailing const / f32) is authoritative over the Hex-Rays double.
f32 SurvivorMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}
}

#undef CGS_ARTIST_FILE
