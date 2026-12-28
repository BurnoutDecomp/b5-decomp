#include "GameSource/GameState/ModeManager/GameModes/BrnBurningRoute.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnBurningRoute.cpp"
namespace BrnGameState
{
const f32 BurningRouteMode::KF_OUTRO_TIME_SECONDS = 0.0f;

// ARTIST 0x82331A80. Use the authored time limit, or the profile's downloaded target.
void BurningRouteMode::Start(const StartGameModeParams* lpStartGameModeParams,
                             GameModeParams* lpGameModeParams, ScoringSystem*)
{
    const BrnProgression::RaceEventData* lpEventData = lpStartGameModeParams->GetEventData();
    CGS_ASSERT_AT(lpEventData, "lpEventData", CGS_ARTIST_FILE, 67);
    const BrnProgression::ProgressionRankData* lpProgressionRankData = lpStartGameModeParams->GetProgressionRankData();
    CGS_ASSERT_AT(lpProgressionRankData, "lpProgressionRankData", CGS_ARTIST_FILE, 70);
    Vector3 lPlayerPos;   // DWARF :83
    Vector3 lStartDir;    // DWARF :84
    lpGameModeParams->Construct(lpStartGameModeParams->GetGameModeType());
    // PS3 line table BrnBurningRoute.cpp:71 event junction, :72 junction, :73 network players, :74 rivals.
    lpGameModeParams->muEventJunctionID = lpStartGameModeParams->GetEventJunctionId();
    lpGameModeParams->muJunctionID = lpStartGameModeParams->GetJunctionID();
    lpGameModeParams->miNumNetworkPlayers = 0;
    lpGameModeParams->miNumRivals = 0;

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetTrafficDensityBurningRoute() : "
                                  << lpProgressionRankData->GetTrafficDensityBurningRoute() << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpStartGameModeParams->GetTrafficDensity() :             "
                                  << lpStartGameModeParams->GetTrafficDensity() << "\n";
    // Unlike Race/Marked Man, ARTIST does not multiply by the rank's density here.
    lpGameModeParams->mfTrafficDensityScale = lpStartGameModeParams->GetTrafficDensity();
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetLargeVehicleProbability() :    "
                                  << lpProgressionRankData->GetLargeVehicleProbability() << "\n";
    lpGameModeParams->mfLargeVehicleProbability = lpProgressionRankData->GetLargeVehicleProbability();
    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    // OR 0x20C02803 at 0x82331C5C..80; the upper word is preserved.
    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_SET_CARS_TO_START_GRID
        | GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
        | GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC
        | GameModeParams::KU_FLAG_HAS_ROUTE
        | GameModeParams::KU_FLAG_DISABLE_ALL_TDS
        | GameModeParams::KU_FLAG_DISABLE_CRASH_EXTENSIONS
        | GameModeParams::KU_FLAG_USES_NAVIGATION);
    lpGameModeParams->meStartMechanism = lpStartGameModeParams->GetStartMechanism();
    lpGameModeParams->mTrafficLightTriggerId = lpStartGameModeParams->GetTrafficLightTriggerId();
    mpModeManager->SetStartingGrid(lpGameModeParams, lpGameModeParams->miNumRivals + 1, false);
    // ARTIST reloads the mode's ModeManager and its progression manager at every use (0x82331D08, 0x82331D34..40:
    // `lwz 0xA0(r23) ; lwz 0x6D5C`), the profile test is the profile's ADDRESS (`addic. r11,r11,0x170`), and the
    // target event is keyed on the params' event junction id (`lwz r4,0x44(r31)`), not the junction id.
    CGS_ASSERT_AT(mpModeManager, "mpModeManager", CGS_ARTIST_FILE, 106);
    CGS_ASSERT_AT(mpModeManager->GetProgressionManager(), "mpModeManager->GetProgressionManager()", CGS_ARTIST_FILE, 107);
    CGS_ASSERT_AT(mpModeManager->GetProgressionManager()->GetProfile(), "mpModeManager->GetProgressionManager()->GetProfile()", CGS_ARTIST_FILE, 108);
    // This target-event block exists only in the X360 file (the PS3 body of Start ends with plain time-limit stores at
    // BrnBurningRoute.cpp:102..:107 and returns at :108, where ARTIST asserts :106..:108), so DWARF lists no local
    // for it. ARTIST calls GetTargetEvent once (0x82331D44) and both tests and reads the result, so the result is held.
    const GameStateModuleIO::TargetEventScore* lpTarget =
        mpModeManager->GetProgressionManager()->GetProfile()->GetTargetEvent(lpGameModeParams->muEventJunctionID);
    if (lpTarget != 0)
    {
        lpGameModeParams->mfNeedForGold = static_cast<f32>(lpTarget->miScore) * 0.001f;
    }
    else
    {
        lpGameModeParams->mfNeedForGold = lpEventData->GetTimeLimitSlow();
    }
    lpGameModeParams->mfNeedForSilver = lpGameModeParams->mfNeedForGold;
    lpGameModeParams->mfNeedForBronze = lpGameModeParams->mfNeedForGold;
    lpGameModeParams->mfModeTimeLimit = lpGameModeParams->mfNeedForGold;
}

// ARTIST 0x82331D98. All six base-call arguments survive in r4..r9.
void BurningRouteMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
    const GameStateModuleIO::PreWorldInputBuffer* lpInput,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCars,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
    bool lbPaused, const ScoringSystem* lpScoringSystem)
{
    CGS_ASSERT_AT(lpOutput != NULL, "lpOutput != NULL", CGS_ARTIST_FILE, 143);
    CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 144);
    GameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalRaceCars, lpActiveRaceCars, lbPaused, lpScoringSystem);
    CGS_ASSERT_AT(lpGlobalRaceCars, "lpGlobalCarInterface != NULL", CGS_ARTIST_FILE, 155);
    mePlayerActiveIndex = lpGlobalRaceCars->GetActiveRaceCarIndex(lpGlobalRaceCars->GetPlayerGlobalRaceCarIndex());
}

// X360: BrnGameState::BurningRouteMode::GetName.
const char* BurningRouteMode::GetName() const
{
    return "BurningRoute";
}

// X360: BrnGameState::BurningRouteMode::GetOutroTimeout. Returns the fixed constant (0.0). The DWARF
// declaration (virtual / trailing const / f32) is authoritative over the Hex-Rays double.
f32 BurningRouteMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}

// X360 vtable slot 23 (vtbl+92), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 23 of
// BurningRouteMode's vtable 0x820D06B8; the GameMode base is 0x82C296C8 == `li r3,1`.
// SetupGameMode @0x8234B158 gates the WaitForStreaming path on this.
bool BurningRouteMode::RequiresStreaming() const
{
    return false;
}
}

#undef CGS_ARTIST_FILE
