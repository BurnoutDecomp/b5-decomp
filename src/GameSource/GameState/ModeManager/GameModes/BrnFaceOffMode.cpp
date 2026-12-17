#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnFaceOffMode.cpp"
#include "GameSource/GameState/ModeManager/GameModes/BrnFaceOffMode.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                     // CgsNumeric::Random::RandomUInt
#include "GameSource/GameState/BrnGameStateSharedIO.h"                    // GameStateModuleIO::EGameModeType
#include "GameSource/GameState/ModeManager/BrnModeManager.h"              // ModeManager::GetTriggerData / GetRandom
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h" // GameModeParams / StartGameModeParams
#include "SharedClasses/Trigger/BrnTriggerData.h"                         // TriggerData (SelectRandomDestinations' argument)

namespace BrnGameState
{
// DWARF BrnFaceOffMode.cpp:58.
const s32 KI_NUM_RIVALS_IN_FACE_OFF = 1;

namespace
{
    // 0x82330484 / 0x82330498 `oris 1 / ori 0x2002` on the 64-bit word at params+0x860.
    // KU_FACE_OFF_MODE_FLAGS: the flag expression written out at its use (no DWARF name)

    // 0x823304AC..0x823304BC: `li r11,1` stored to +0x848 / +0x840 / +0x844 / +0x84C. The console values only;
    // the members are still the Stub placeholder types, so the enumerators have no names here.
    // KI_FACE_OFF_PLAYER_ROUTE_FINDING_STYLE: the literal 1 at its uses (no DWARF name)
    // KI_FACE_OFF_AI_ROUTE_FINDING_STYLE: the literal 1 at its uses (no DWARF name)
    // KI_FACE_OFF_AI_SPEED_SELECTION_METHOD: the literal 1 at its uses (no DWARF name)
    // KI_FACE_OFF_AI_AGGRESSIVE_CAR_COUNT: the literal 1 at its uses (no DWARF name)

    // SelectRandomDestinations' distance bands are literals at the two call sites (f1 min, f2 max):
    //   first  call: 0x8233051C f1 = flt_820266C4 (1500.0), 0x823304F0 f2 = flt_82020FA4 (1000.0)
    //   second call: 0x8233055C f1 = flt_8200A034 ( 500.0), 0x82330550 f2 = flt_82004D08 (2000.0)
    // The first band is empty on the console too (1500 < d < 1000 cannot hold), reproduced as written. The
    // traffic density scale is the literal 0.75f (flt_82020E88).

    // The two stack arrays handed to SelectRandomDestinations: 0x400 bytes each (0xA0 and 0x4A0 off r1) of
    // 16-bit elements (DWARF BrnFaceOffMode.cpp:115 / :116, `[512]`).
    // KU_MAX_LANDMARKS_IN_RANGE: the literal 512 at its uses (no DWARF name)
}

const f32 FaceOffMode::KF_OUTRO_TIME_SECONDS = 0.0f;

// X360: BrnGameState::FaceOffMode::GetName.
const char* FaceOffMode::GetName() const
{
    return "FaceOff";
}

// X360: BrnGameState::FaceOffMode::GetOutroTimeout. Returns the fixed constant (0.0). The DWARF
// declaration (virtual / trailing const / f32) is authoritative over the Hex-Rays double.
f32 FaceOffMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}

// X360: slot 8 of FaceOffMode's vtable 0x820D0500 = 0x827EAB30 (ICF-shared body). Its only load is
// flt_82001CC0, which x360rd reads as 0x00000000 == 0.0f: no intro (see the header).
f32 FaceOffMode::GetIntroDurationSeconds() const
{
    return 0.0f;
}

// DWARF BrnFaceOffMode.cpp:174: the override forwards to its base (0x82330670 is a bare tail call to
// GameMode::PreWorldUpdate 0x8232FB20).
void FaceOffMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                 const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                 const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCars,
                                 const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                 bool lbPaused,
                                 const ScoringSystem* lpScoringSystem)
{
    OfflineGameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalRaceCars, lpActiveRaceCars, lbPaused, lpScoringSystem);
}

// X360 0x82330440, DWARF BrnFaceOffMode.cpp:81 (locals :114 lpTriggerData, :115 laLandmarkIndices, :116
// luLandmarkAISections, :118 lPlayerPos, :119 lStartDir, :121 luChosenLandmarkLocalIndex, :122
// luNumLandmarksInRange). Fills the params block, then picks the one destination of the race: a random landmark
// in range of the player, drawn from the ModeManager's own generator and appended as the event's only
// checkpoint. lpScoringSystem is never read.
//
// There is no start grid, on the console too: SetStartingGrid's only ARTIST callers are the BurningRoute, Race,
// RoadRage, StuntAttack and Survivor Start bodies.
void FaceOffMode::Start(const StartGameModeParams* lpStartGameModeParams,
                        GameModeParams*            lpGameModeParams,
                        ScoringSystem*             lpScoringSystem)
{
    (void)lpScoringSystem;

    const BrnTrigger::TriggerData* lpTriggerData;
    LandmarkIndex laLandmarkIndices[512];
    u16           luLandmarkAISections[512];
    Vector3       lPlayerPos;
    Vector3       lStartDir;
    u32           luChosenLandmarkLocalIndex;
    u32           luNumLandmarksInRange;

    lpGameModeParams->Construct(lpStartGameModeParams->GetGameModeType());

    // PS3 DecFIGS BrnFaceOffMode.cpp:85..:108 (FaceOffMode::Start 0x1E706C): junction id :85, network players :86,
    // event junction id :89, rivals :90, traffic density :93, start mechanism :105, pursued car :108.
    lpGameModeParams->muJunctionID        = lpStartGameModeParams->GetJunctionID();
    lpGameModeParams->miNumNetworkPlayers = 0;
    lpGameModeParams->SetFlag(
                      GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
                    | GameModeParams::KU_FLAG_HAS_ROUTE
                    | GameModeParams::KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL);
    lpGameModeParams->muEventJunctionID   = lpStartGameModeParams->GetEventJunctionId();
    lpGameModeParams->SetNumRivals(KI_NUM_RIVALS_IN_FACE_OFF);
    lpGameModeParams->SetTrafficDensityScale(0.75f);
    lpGameModeParams->SetAISpeedSelectionMethod(static_cast<EAISpeedSelMethod_Stub>(1));
    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    lpGameModeParams->SetDefaultAIRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(1));
    lpGameModeParams->SetAIAggresiveCarCount(1);
    lpGameModeParams->SetStartMechanism(lpStartGameModeParams->GetStartMechanism());
    lpGameModeParams->mePursuedCarGlobalIndex = lpStartGameModeParams->GetPursuedCarGlobalIndex();

    miNumRivalsInRace = KI_NUM_RIVALS_IN_FACE_OFF;

    lpTriggerData = GetModeManager()->GetTriggerData();

    lPlayerPos = lpStartGameModeParams->GetPlayerPosition();
    lStartDir  = lpStartGameModeParams->GetStartDirection();

    luNumLandmarksInRange = SelectRandomDestinations(lpTriggerData, lPlayerPos, lStartDir,
                                                     1500.0f, 1000.0f,
                                                     laLandmarkIndices, luLandmarkAISections, true);
    if (luNumLandmarksInRange == 0u)
    {
        luNumLandmarksInRange = SelectRandomDestinations(lpTriggerData, lPlayerPos, lStartDir,
                                                         500.0f, 2000.0f,
                                                         laLandmarkIndices, luLandmarkAISections, false);
    }

    // The condition is spelled `> 0u`: with `!= 0u` the XDK threads the first test of luNumLandmarksInRange through
    // this one (the first call's success path jumps over both the retry and the assert, and the file string is
    // hoisted into the first block, one more callee-saved register), where ARTIST keeps the join (0x82330568:
    // lis / cmplwi / addi / bne) and saves r27..r31 only. What remains (89.9): ARTIST reads 0.75f (0x82020E88) and
    // 1000.0f (0x82020FA4) from the unity's own constant block through one anchor (`addi r28,r11,0xfa4`,
    // `lfs -0x11c(r28)`), 71 words apart, i.e. as named constants of other members; no DWARF names them, so the
    // two stay literals.
    CGS_ASSERT_AT(luNumLandmarksInRange > 0u, "Still no landmarks found, please make a note of the world location",
                  CGS_ARTIST_FILE, 150);

    // Random::RandomUInt(0, n - 1) inlined (CgsRandom.h:303's "luMod > 0" assert, the seed step, draw % n).
    luChosenLandmarkLocalIndex = GetModeManager()->GetRandom()->RandomUInt(0u, luNumLandmarksInRange - 1u);

    lpGameModeParams->AddCheckpoint(laLandmarkIndices[luChosenLandmarkLocalIndex],
                                    luLandmarkAISections[luChosenLandmarkLocalIndex]);

    CGS_ASSERT_AT(luChosenLandmarkLocalIndex < luNumLandmarksInRange,
                  "luChosenLandmarkLocalIndex < luNumLandmarksInRange", CGS_ARTIST_FILE, 157);
}

// DWARF BrnFaceOffMode.cpp:195 (0x82315CC0): both arguments are asserted and nothing else is filled in.
void FaceOffMode::FillInGameModeSpecificResults(const ScoringSystem* lpScoringSystem,
                                                GameStateModuleIO::FinishedModeAction* lpModeResultsAction)
{
    CGS_ASSERT_AT(lpScoringSystem != NULL, "lpScoringSystem != NULL", CGS_ARTIST_FILE, 197);
    CGS_ASSERT_AT(lpModeResultsAction != NULL, "lpModeResultsAction != NULL", CGS_ARTIST_FILE, 198);
}
}
