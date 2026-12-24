#include "GameSource/GameState/ModeManager/GameModes/BrnRaceMode.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnRaceMode.cpp"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/World/BrnWorldSharedConstants.h"        // BrnWorld::KF_INVALID_DISTANCE
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // CgsDev::Log::gpDebugPrint / CgsDev::Message::gxMessageFilterFlags

namespace BrnGameState
{
// BrnRaceMode.cpp:27 (DWARF). The X360 GetOutroTimeout body returns 0.0, so the race mode's
// outro timeout constant is 0.0 seconds for this build.
const f32 RaceMode::KF_OUTRO_TIME_SECONDS = 0.0f;

// X360: BrnGameState::RaceMode::GetName (0x827E2488).
const char* RaceMode::GetName() const
{
    return "Race";
}

// X360: BrnGameState::RaceMode::GetOutroTimeout (0x827E2498). Returns the fixed constant
// (0.0); the literal 0.0 in the pseudocode is that constant.
f32 RaceMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}

// X360: BrnGameState::RaceMode::Start (0x82330018).
//
// Builds the mutable GameModeParams the race will run with from the immutable
// StartGameModeParams (lpStartGameModeParams) plus its attached event-data and rank-data
// records, then places the cars on the starting grid and caches the rival count / nearest-
// finish distance on the mode.
//
// The Hex-Rays output accesses everything through raw byte offsets and renders the param
// classes' accessors/mutators as inlined field pokes; this reconstruction restores the named
// accessors (DWARF: BrnGameModeParams.h / BrnProgressionRankData.h / BrnRaceEventData.h) per
// the AGENTS.md no-raw-offset rule. The third DWARF parameter (ScoringSystem*) is unused by
// the body (Hex-Rays drops it as an unused trailing __fastcall arg) and is left untouched.
void RaceMode::Start(const StartGameModeParams* lpStartGameModeParams,
                     GameModeParams* lpGameModeParams,
                     ScoringSystem* /*lpScoringSystem*/)
{
    const BrnProgression::RaceEventData*       lpEventData           = lpStartGameModeParams->GetEventData();
    const BrnProgression::ProgressionRankData* lpProgressionRankData = lpStartGameModeParams->GetProgressionRankData();

    CGS_ASSERT_AT(lpEventData != NULL, "lpEventData != NULL", CGS_ARTIST_FILE, 87);
    CGS_ASSERT_AT(lpGameModeParams != NULL, "lpGameModeParams != NULL", CGS_ARTIST_FILE, 88);
    CGS_ASSERT_AT(lpProgressionRankData != NULL, "lpProgressionRankData != NULL", CGS_ARTIST_FILE, 91);

    lpGameModeParams->Construct(lpStartGameModeParams->GetGameModeType());
    lpGameModeParams->muJunctionID        = lpStartGameModeParams->GetJunctionID();
    lpGameModeParams->miNumNetworkPlayers = 0;
    lpGameModeParams->muEventJunctionID   = lpStartGameModeParams->GetEventJunctionId();

    // Six messages (PS3 :109..:114), each behind its own filter test.
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetTrafficDensityRace() : " << lpProgressionRankData->GetTrafficDensityRace() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetLargeVehicleProbability() : " << lpProgressionRankData->GetLargeVehicleProbability() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpStartGameModeParams->GetTrafficDensity() : " << lpStartGameModeParams->GetTrafficDensity() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetRaceRivalsNumber() : " << lpProgressionRankData->GetRaceRivalsNumber() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpStartGameModeParams->GetProgressionRankAsRatio() : " << lpStartGameModeParams->GetProgressionRankAsRatio() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "**********************************************************************************************\n";
    }

    lpGameModeParams->SetTrafficDensityScale(
        lpStartGameModeParams->GetTrafficDensity() * lpProgressionRankData->GetTrafficDensityRace());
    lpGameModeParams->SetLargeVehicleProbability(lpProgressionRankData->GetLargeVehicleProbability());

    // The event's start-rival count, clamped to the rank's race-rival number (an unsigned compare, 0x82330334).
    if (static_cast<u32>(lpEventData->GetStartRivalCount()) < lpProgressionRankData->GetRaceRivalsNumber())
    {
        lpGameModeParams->SetNumRivals(lpEventData->GetStartRivalCount());
    }
    else
    {
        lpGameModeParams->SetNumRivals(lpProgressionRankData->GetRaceRivalsNumber());
    }

    lpGameModeParams->SetProgressionRankAsRatio(lpStartGameModeParams->GetProgressionRankAsRatio());
    lpProgressionRankData->GetOvertakingDifficulty(lpGameModeParams->mfOvertakingDifficulty);

    // 0x823303B0 / 0x823303B8: the word is 0x000000082080E803 with bit 35 set through `li r12,8 ; sldi`.
    lpGameModeParams->SetFlag(
        GameModeParams::KU_FLAG_SET_CARS_TO_START_GRID
      | GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
      | GameModeParams::KU_FLAG_HAS_ROUTE
      | GameModeParams::KU_FLAG_AI_DRIVE_BY_START
      | GameModeParams::KU_FLAG_USE_RACE_BALANCING
      | GameModeParams::KU_FLAG_USES_NAVIGATION
      | GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC
      | GameModeParams::KU_FLAG_DISABLE_CRASH_EXTENSIONS
      | GameModeParams::KU_FLAG_ALLOW_REVENGE_TAKEDOWNS);
    lpGameModeParams->SetAISpeedSelectionMethod(static_cast<EAISpeedSelMethod_Stub>(1));
    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    lpGameModeParams->SetDefaultAIRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    lpGameModeParams->SetAIAggresiveCarCount(2);
    lpGameModeParams->SetStartMechanism(lpStartGameModeParams->GetStartMechanism());
    lpGameModeParams->SetTrafficLightTriggerId(lpStartGameModeParams->GetTrafficLightTriggerId());

    mpModeManager->SetStartingGrid(lpGameModeParams, lpGameModeParams->GetNumRivals() + 1, false);

    // DWARF :143 / :144; the call list has GetStartDirection alone, whose array access is the one at 0x82330410.
    Vector3 lPlayerPos;
    Vector3 lStartDir;
    lStartDir = lpGameModeParams->GetStartDirection(0);
    (void)lPlayerPos;
    (void)lStartDir;

    miNumRivalsInRace           = lpEventData->GetStartRivalCount() + lpEventData->GetAddRivalCount();
    mfNearestPlayerDistToFinish = BrnWorld::KF_INVALID_DISTANCE;   // 0x82CDB7D0
}
}

#undef CGS_ARTIST_FILE
