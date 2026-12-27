#include "GameSource/GameState/ModeManager/GameModes/BrnStuntAttackMode.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnStuntAttackMode.cpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"              // CgsDev::Log::gpDebugPrint (the filtered density print)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"        // GameActionQueue::AddEvent, CgsModule::Event
#include "GameSource/GameState/BrnGameActions.h"                        // SetBoostAction (action 170)
#include "GameSource/GameState/BrnGameStateModuleIO.h"                  // OutputBuffer::GetGameActionQueue / PreWorldInputBuffer::GetTimerStatusInterface
#include "GameSource/GameState/ModeManager/BrnModeManager.h"            // ModeManager::SetStartingGrid / GetProgressionManager
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h" // GameModeParams / StartGameModeParams / ProgressionRankData
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"  // ScoringSystem + the embedded StuntModeScoring
#include "GameSource/GameState/Progression/BrnProgressionManager.h"     // ProgressionManager::GetProfile / GetProgressionRankForGameMode / GetStuntRunScoreTarget
#include "GameSource/GameState/Progression/BrnProfile.h"                // Profile::GetTargetEvent
#include "GameSource/GameState/SharedIO/BrnTargetEventScore.h"          // GameStateModuleIO::TargetEventScore::miScore (+0x20)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // the active race-car accessors
#include "SharedClasses/Progression/BrnRaceEventData.h"                 // RaceEventData::GetRankTime
#include "rw/math/vpu/vector3_operation.h"                              // Vector3 Cross / Dot / Normalize / Magnitude
#include "SDKs/EATech/include/rw/math/vpu/trig.h"                      // ASin

namespace BrnGameState
{
// ============================================================================================
// TU-LOCAL CONSTANTS AND RECORDS. Every recovered value is image-cited
// (scratch/postfx_step9_final/envfix/work/image.bin, offset = VA - 0x82000000, big-endian);
// nothing here is invented.
// ============================================================================================
// DWARF BrnStuntAttackMode.h:94/:95.
const f32 StuntAttackMode::KF_INTRO_TIME_SECONDS = 6.0f;   // 0x82021240 (40 C0 00 00)
const f32 StuntAttackMode::KF_OUTRO_TIME_SECONDS = 0.0f;   // 0x82021244

namespace
{
    // ---- Start @0x82331E98 ------------------------------------------------------------------
    // 0x82331F68 `lfs f0, flt_82021138` -> params+0x30. image.bin @0x21138 == 3E 80 00 00 == 0.25f.
    // The literal at its use: the unit's constant block has no word of its own for it.

    // 0x82332040/0x82332044 `oris r11,r11,0x8D1 / ori r11,r11,0x803` on the 64-bit muFlags word
    // read+written at params+0x860. The value is therefore exactly 0x08D10803. Spelled out against
    // BrnGameModeParams.h's KU_FLAG_* table so the bits are readable rather than a magic literal:
    //   0x00000001 SET_CARS_TO_START_GRID          0x00000002 REMOVE_RIVALS_FROM_WORLD
    //   0x00000800 CLEAR_NEARBY_TRAFFIC            0x00010000 SET_ALL_CARS_TO_STARTING_AI_CONTROL
    //   0x00100000 DISABLE_UPCOMING_ROAD_SIGNS     0x00400000 DISABLE_ALL_TDS
    //   0x00800000 DISABLE_CRASH_EXTENSIONS        0x08000000 DONUT_START
    // (their sum is 1+2+0x800+0x10000+0x100000+0x400000+0x800000+0x8000000 == 0x08D10803.)
    // KU_STUNT_MODE_FLAGS: the flag expression written out at its use (no DWARF name)

    // 0x823451A0 `lfs f0, flt_82022E34`. image.bin @0x22E34 == 41 A0 00 00 == 20.0f. Compared
    // against |RaceCarState::mfSpeedMPH|, so the unit is mph.
    const f32 KF_MAX_DONUT_START_SPEED_MPH = 20.0f;   // DWARF BrnStuntAttackMode.cpp:27, data 41 A0 00 00

    // 0x8233229C `lfs f0, flt_82004A28` -> params+0x6C when the event has no authored rank time.
    // image.bin @0x4A28 == 42 F0 00 00 == 120.0f.
    const f32 KF_STUNT_RACE_DEFAULT_TIME_LIMIT_SECONDS = 120.0f;   // DWARF BrnStuntAttackMode.cpp:30, data 42 F0 00 00

    // ---- PreWorldUpdate @0x82344EE0 ---------------------------------------------------------
    // 0x82345168 `lfs f0, flt_82CDB884`. image.bin @0xCDB884 == 3D B2 B8 C2 == 0.0872664600610733f
    // == 5 degrees in radians (5 * pi / 180 == 0.0872664626). AUTHORED as a float constant in the
    // data segment, not computed.
    const f32 KF_DEFAULT_EXIT_ANGLE = 5.0f * rw::math::fpu::DEGREES_TO_RADIANS;   // DWARF BrnStuntAttackMode.cpp:32, data 3D B2 B8 C2

    // 0x823451B4 `lfs f0, flt_820211C8`. image.bin @0x211C8 == 40 C0 00 00 == 6.0f. The countdown
    // hold gives up after this many seconds no matter which way the player is pointing. (Same
    // VALUE as KF_INTRO_TIME_SECONDS but a DIFFERENT constant -- flt_82021240 vs flt_820211C8.)
    const f32 KF_MAX_DONUT_START_TIME = 6.0f;   // DWARF BrnStuntAttackMode.cpp:33, data 40 C0 00 00
}

// X360: 0x827E2528.
const char* StuntAttackMode::GetName() const
{
    return "Stunt Race";
}

// X360: 0x827E2538. Returns the inlined KF_INTRO_TIME_SECONDS (6.0). DWARF shape is f32.
f32 StuntAttackMode::GetIntroDurationSeconds() const
{
    return KF_INTRO_TIME_SECONDS;
}

// X360: 0x827E2548. Stunt Attack has no outro hold, so the timeout is zero.
f32 StuntAttackMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}

// X360: 0x827E2558. The countdown-end hook CountdownState polls: hold the player on the line
// until they face the required start direction. Hex-Rays renders this as a raw read of the bool
// member at +212 (mbPlayerPointingInStartDirection), restored here to the named member.
// The SOLE writer of that member is PreWorldUpdate below.
bool StuntAttackMode::ShouldCountdownEnd() const
{
    return mbPlayerPointingInStartDirection;
}

// X360 vtable slot 13 (vtbl+52), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 13 of the
// StuntAttackMode vtable 0x820D0720 (the offline base carries GameMode::ShouldExit 0x82315B80
// there instead). A stunt race ends through ShouldFinish (slot 14), never through the shared
// "player has been stationary / has not touched the controls" idle-exit test -- which matters,
// because standing still while lining up a stunt is normal play.
bool StuntAttackMode::ShouldExit(const ScoringSystem* lpScoringSystem) const
{
    (void)lpScoringSystem;
    return false;
}

// X360 vtable slot 23 (vtbl+92), folded leaf 0x827E2F38 == `li r3,0; blr`; the GameMode base is
// 0x82C296C8 == `li r3,1`. SetupGameMode @0x8234B158 reads this through vtbl+92 to decide whether
// to wait on GameStateModule::WaitForStreaming -- so a stunt race does NOT take that path.
bool StuntAttackMode::RequiresStreaming() const
{
    return false;
}

// ============================================================================================
// StuntAttackMode::Start -- X360 0x82331E98 (vtable slot 5, vtbl+20)
// ============================================================================================
// Builds the mutable GameModeParams for a stunt race out of the immutable StartGameModeParams
// plus the per-rank tuning record, then seats the grid and installs the score/time targets.
// Reconstructed from the ASSEMBLY (the Hex-Rays rendering of this body is heavily distorted --
// it shows the VMX start-direction block as inline `__asm`, mis-renders the `progMgr + 0x170`
// profile sub-object test as `== -368`, and calls RaceEventData::GetRankTime twice because the
// compiler rematerialised it).
//
// REGISTER MAP (asm 0x82331EA8..0x82331EB0): r25 = this, r29 = lpStartGameModeParams,
// r31 = lpGameModeParams. r6 -- the ScoringSystem* the base slot passes -- is NEVER READ, which
// is why the parameter is unused below (same as the committed RaceMode/Pursuit/BurningRoute
// Start bodies).
//
// CONSOLE OFFSET -> NAME, every one re-derived this pass, none taken on report:
//   StartGameModeParams  +0x2D0 meGameModeType        +0x2F0 mStartDirection
//                        +0x310 meStartMechanism      +0x328 muEventJunctionId
//                        +0x32C mpEventData           +0x330 muJunctionID
//                        +0x334 mpProgressionRankData +0x338 mfProgressionRankAsRatio
//   GameModeParams       +0x00 miNumRivals   +0x01 miNumNetworkPlayers   +0x04 mfProgressionRankAsRatio
//                        +0x30 mfTrafficDensityScale  +0x34 mfLargeVehicleProbability
//                        +0x3C meStartMechanism       +0x40 mTrafficLightTriggerId
//                        +0x44 muEventJunctionID      +0x48 muJunctionID
//                        +0x68 mfNeedForGold          +0x6C mfModeTimeLimit
//                        +0x74 mfOvertakingDifficulty[8]     +0x860 muFlags
// The +0x30/+0x34/+0x3C/+0x40/+0x44/+0x48 run is INDEPENDENTLY corroborated by the committed
// ModeManager::SetStartingGrid banner (BrnModeManager_IntroPlay.cpp:195-199), which derived the
// identical map from a different call site. The +0x60/+0x64/+0x68/+0x6C run is pinned by
// GameModeParams::Construct @0x8231C3A8..0x8231C3BC (four consecutive `stfs 0.0`) together with
// BurningRouteMode::Start @0x82331D7C..0x82331D88, which writes ONE time value into all four --
// the classic {bronze, silver, gold, mode time limit} quartet. So +0x68 is the gold threshold
// (for a stunt race: the target SCORE) and +0x6C is the mode time limit.
// (i) ScoringSystem::OnModeStart @0x823382A8 confirms the consumer: for mode 7 it does
//     `lfs f0, 0x68(params) ; fctiwz ; StuntModeScoring::Activate(&mStuntModeScoring, (s32)f0)`.
//
// [x] THE TWO LINK-TIME HOLES ARE CLOSED (2026-08-26, wave-B CLOSURE round). This banner used to
// read "declaration-complete, body-incomplete" for:
//   * BrnProgression::ProgressionManager::GetProgressionRankForGameMode (X360 0x8237B4E8)
//   * BrnProgression::ProgressionManager::GetStuntRunScoreTarget        (X360 0x8237B6B0)
// Both are now BODIED in BrnProgressionManager.cpp, along with the third function they stand on,
// ProgressionManager::GetRankThresholdForEvent (X360 0x82370260). The one thing that had blocked
// all three -- a name for the per-rank stunt threshold byte at ProgressionRankData+0x61 -- is now
// GetNumWinsToRankUpStunt (DWARF BrnProgressionRankData.h:311, declared in BrnGameModeParams.h).
// Consequence for this body: `lpGameModeParams->mfNeedForGold` below now receives a REAL
// interpolated target on the no-TargetEventScore path, not a link error.
//
// DROPPED (deliberately, matching the committed PursuitMode::Start precedent): the
// `CgsDev::Message::gxMessageFilterFlags & 1` debug-print of
// "lpProgressionRankData->GetLargeVehicleProbability() :    " at 0x82331F8C..0x82331FD4. It has
// no effect on state; this tree has no CgsDev::Log stream vocabulary wired into GameModes/.
// ============================================================================================
void StuntAttackMode::Start(const StartGameModeParams* lpStartGameModeParams,
                            GameModeParams*            lpGameModeParams,
                            ScoringSystem*             /*lpScoringSystem*/)
{
    // 0x82331EB4..0x82331EE0 -- assert strings verbatim, file/line come from CGS_ASSERT.
    const BrnProgression::RaceEventData* lpEventData = lpStartGameModeParams->GetEventData();   // DWARF :60
    CGS_ASSERT_AT(lpEventData != 0, "lpEventData", CGS_ARTIST_FILE, 66);                       // :66

    // The inlined GetProgressionRankData carries its own assert (BrnGameModeParams.h:945, ARTIST 0x82331F00).
    const BrnProgression::ProgressionRankData* lpProgressionRankData =
        lpStartGameModeParams->GetProgressionRankData();
    CGS_ASSERT_AT(lpProgressionRankData != 0, "lpProgressionRankData", CGS_ARTIST_FILE, 69);                             // :69

    // 0x82331F40..0x82331F48.
    lpGameModeParams->Construct(lpStartGameModeParams->GetGameModeType());

    // 0x82331F4C..0x82331F78. The console's six stores here are INTERLEAVED by the scheduler
    // (`stw 0x44` @F5C, `stb 1` @F64, `stb 0` @F6C, `stfs 0x30` @F70, `stw 0x48` @F74), not
    // grouped -- they are six independent writes to six distinct fields with no read between
    // them, so declaration order is the same program. Written in field order for legibility.
    // The PS3 line table (BrnStuntAttackMode.cpp:71..75) orders them: event junction, junction, network
    // player count, rival count, traffic density scale.
    lpGameModeParams->muEventJunctionID = lpStartGameModeParams->GetEventJunctionId();
    lpGameModeParams->muJunctionID      = lpStartGameModeParams->GetJunctionID();
    lpGameModeParams->miNumNetworkPlayers = 0;                 // `stb r23, 1(r31)`
    lpGameModeParams->SetNumRivals(0);                         // `stb r23, 0(r31)`
    lpGameModeParams->mfTrafficDensityScale = 0.25f;

    // 0x82331F78..0x82331FD4 -- the filtered debug print (PS3 line :77; DWARF's call list names
    // StrStreamBase::operator<<), as RoadRageMode / SurvivorMode print their densities.
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "lpProgressionRankData->GetLargeVehicleProbability() :    "
                                   << lpProgressionRankData->GetLargeVehicleProbability() << "\n";
    }

    // 0x82331FD8..0x82331FDC.
    lpGameModeParams->SetLargeVehicleProbability(lpProgressionRankData->GetLargeVehicleProbability());

    // 0x82331FE0..0x82332000 -- the inlined GetProgressionRankAsRatio carries its own assert
    // (BrnGameModeParams.h:960).
    lpGameModeParams->SetProgressionRankAsRatio(lpStartGameModeParams->GetProgressionRankAsRatio());

    // 0x82332008..0x82332030 -- the 8-float copy the console emits as an unrolled loop from
    // rankData+0x2C into params+0x74. That IS ProgressionRankData::GetOvertakingDifficulty
    // (DWARF :192, "copies maOvertakingDifficulty[8], byte +44"); same de-inlining the committed
    // PursuitMode::Start uses for the identical loop.
    lpProgressionRankData->GetOvertakingDifficulty(lpGameModeParams->mfOvertakingDifficulty);

    // 0x82332034..0x82332048 -- read-modify-write of the 64-bit flag word.
    lpGameModeParams->SetFlag(
                      GameModeParams::KU_FLAG_SET_CARS_TO_START_GRID
                    | GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
                    | GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC
                    | GameModeParams::KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL
                    | GameModeParams::KU_FLAG_DISABLE_UPCOMING_ROAD_SIGNS
                    | GameModeParams::KU_FLAG_DISABLE_ALL_TDS
                    | GameModeParams::KU_FLAG_DISABLE_CRASH_EXTENSIONS
                    | GameModeParams::KU_FLAG_DONUT_START);

    // 0x8233204C..0x82332050.
    lpGameModeParams->meStartMechanism = lpStartGameModeParams->GetStartMechanism();

    // 0x82332054..0x82332078. The console reads the CURRENT miNumRivals back out of the params
    // (`lbz r11, 0(r31); extsb; addi r5, r11, 1`) to size the grid -- rivals plus the player -- so
    // for a stunt race that is exactly one car. lbPushForwards is `li r6,1`.
    lpGameModeParams->SetTrafficLightTriggerId(lpStartGameModeParams->GetTrafficLightTriggerId());
    mpModeManager->SetStartingGrid(lpGameModeParams, lpGameModeParams->miNumRivals + 1, true);

    // 0x8233207C..0x82332088. `li r4,7` == E_MODE_STUNT_ATTACK; the caller sign-extends the s8
    // result (`extsb r30, r30` @0x82332240) before using it as a rank index.
    // ARTIST reloads the ModeManager and its progression manager from the mode at every use (0x82332074,
    // 0x8233207C..84, 0x823320B8, 0x823320E4..E8, 0x82332110..18, 0x82332140..4C): no pointer local, DWARF's
    // only local here is liRank (BrnStuntAttackMode.cpp:100).
    s8 liRank = mpModeManager->GetProgressionManager()->GetProgressionRankForGameMode(
                    GameStateModuleIO::E_MODE_STUNT_ATTACK);

    // 0x8233208C..0x8233210C -- three guards, all fired AFTER the call above (the console
    // evaluates the rank first and only then checks the pointers; kept in that order). The first tests the
    // field itself (`cmplwi`, its text is the member's name), the next two an accessor's value (`cmpwi`,
    // `addic.` for the profile's address).
    CGS_ASSERT_AT(mpModeManager != 0, "mpModeManager", CGS_ARTIST_FILE, 105);                                          // :105
    CGS_ASSERT_AT(mpModeManager->GetProgressionManager() != 0, "mpModeManager->GetProgressionManager()", CGS_ARTIST_FILE, 106); // :106
    CGS_ASSERT_AT(mpModeManager->GetProgressionManager()->GetProfile() != 0, "mpModeManager->GetProgressionManager()->GetProfile()", CGS_ARTIST_FILE, 107); // :107

    // 0x82332110..0x8233215C. If the profile already carries a target-event record for this
    // event, its stored score (TargetEventScore::miScore @+0x20) is the target; otherwise ask the
    // progression manager to interpolate one across the player's rank.
    // [!] The console keys GetTargetEvent on the word it JUST stored at params+0x44
    // (`lwz r4, 0x44(r31)`), i.e. muEventJunctionID -- the event's junction id doubles as the
    // event CgsID here. Read from the params, not from the start params, exactly as shipped.
    // This target-event block exists only in the X360 file (the PS3 body goes from SetStartingGrid at
    // BrnStuntAttackMode.cpp:98 to its own rank query at :100, and ARTIST asserts :105..:107), so DWARF lists no
    // local for it. ARTIST calls GetTargetEvent once (0x82332120) and both tests and reads the result.
    const GameStateModuleIO::TargetEventScore* lpTargetEvent =
        mpModeManager->GetProgressionManager()->GetProfile()->GetTargetEvent(lpGameModeParams->muEventJunctionID);

    // 0x82332160..0x82332184 `fcfid / frsp / stfs 0x68(r31)` -- an s64->f64->f32 conversion of the
    // sign-extended integer target, taken from the arm that produced it.
    if (lpTargetEvent != 0)
    {
        lpGameModeParams->mfNeedForGold = static_cast<f32>(lpTargetEvent->miScore);
    }
    else
    {
        lpGameModeParams->mfNeedForGold = static_cast<f32>(
            mpModeManager->GetProgressionManager()->GetStuntRunScoreTarget(lpGameModeParams, lpStartGameModeParams));
    }

    // 0x82332188..0x823321EC -- the start direction. The console loads the 16-byte
    // StartGameModeParams::mStartDirection, stores it to mStartDir, ZEROES the Y lane, stores it
    // again, then normalises in place (vrsqrtefp + two Newton refinements) and stores a third
    // time. The native Normalize retains the estimate and refinement sequence.
    mStartDir   = lpStartGameModeParams->GetStartDirection();
    mStartDir.SetY(0.0f);
    mStartDir   = rw::math::vpu::Normalize(mStartDir);

    // 0x823321F0..0x82332228 -- ONE authored junction overrides the trigger-data direction.
    if (lpGameModeParams->muJunctionID == 423176u)   // 0x00067508: ARTIST 0x82332170..0x823321F8 lis r9,6 / ori r9,r9,0x7508 (the one junction whose start direction is authored in code)
    {
        // DWARF call list: Vector3::Set; ARTIST 0x823321FC..0x82332218: x <- flt_82026CDC (3F 53 49 38), y <- 0, z <- flt_82026CD8 (BF 10 8C 61)
        mStartDir.Set(0.8253359794616699f, 0.0f, -0.5646420121192932f);
    }

    // 0x8233222C..0x82332230 -- arm the one-shot "fill the player's boost" post that
    // PreWorldUpdate drains on its next tick.
    mbNeedToFillBoost = true;

    // 0x82332234..0x823322B4 -- the mode time limit. GetRankTime answering (within epsilon) zero
    // is treated exactly like "no event data at all": both take the 120 s default. ARTIST reads the event
    // data through the start params' accessor each time (`lwz r3, 0x32C(r29)` at 0x82332234 and 0x82332280,
    // the signed `cmpwi`) and calls GetRankTime a second time on the non-zero arm; the zero test is
    // rw::math::fpu::IsZero (DWARF's call list), whose tolerance is rwmath's EPSILON (0x82002514 is -EPSILON).
    if (lpStartGameModeParams->GetEventData() != 0
        && !rw::math::fpu::IsZero(lpStartGameModeParams->GetEventData()->GetRankTime(static_cast<u32>(liRank))))
    {
        lpGameModeParams->mfModeTimeLimit = lpStartGameModeParams->GetEventData()->GetRankTime(static_cast<u32>(liRank));
    }
    else
    {
        lpGameModeParams->mfModeTimeLimit = KF_STUNT_RACE_DEFAULT_TIME_LIMIT_SECONDS;
    }

    // `stfs f31(0.0), 0xD0(r25)` on BOTH tails (0x8233228C and 0x823322A8).
    mfCountdownTimer = 0.0f;
}

// ============================================================================================
// StuntAttackMode::PreWorldUpdate -- X360 0x82344EE0 (vtable slot 2, vtbl+8)
// ============================================================================================
// THE SOLE WRITER of mbPlayerPointingInStartDirection, which ShouldCountdownEnd returns -- so
// without this body a started stunt race hangs in countdown forever (hazard H8's prediction).
//
// REGISTER MAP (asm 0x82344F08..0x82344F24): r31 = this, r29 = lpOutput, r27 = lpInput,
// r26 = lpGlobalRaceCars, r30 = lpActiveRaceCars, r25 = lbPaused, r24 = lpScoringSystem. The
// base call at 0x82344FE8..0x82345004 forwards ALL SIX unchanged.
//
// Structure:
//   1. two null tripwires on the two buffers;
//   2. the one-shot boost fill (drains mbNeedToFillBoost, which Start arms);
//   3. GameMode::PreWorldUpdate (the base drives the state machine);
//   4. ONLY while meCurrentState == E_GMS_COUNTDOWN (0): advance mfCountdownTimer and recompute
//      mbPlayerPointingInStartDirection.
// ============================================================================================
void StuntAttackMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                     const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                     const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
                                     const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                                     bool lbTakedownCamActive,
                                     const ScoringSystem* lpScoringSystem)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 161);   // :161
    CGS_ASSERT_AT(lpInput  != 0, "lpInput != NULL", CGS_ARTIST_FILE, 162);    // :162

    // ---- 0x82344F74..0x82344FE4 : the one-shot boost fill ----------------------------------
    if (mbNeedToFillBoost)
    {
        // The console fires the interface's own "Player car index hasn't been set" tripwire here
        // (BrnRaceCarEntityModuleOutputInterface.h:980) because it inlined the accessor; calling
        // the accessor reproduces it (its committed body carries the same diagnostic), so it is
        // NOT restated at this call site.
        // X360 0x82344FD4/0x82344FD0 `li r5,0xAA / li r6,0x14`: action 170 (DWARF E_ACTION_SET_BOOST), 20 bytes. The
        // console writes only meRaceCarIndex, mxFlags (KX_SET_BOOST_AMOUNT) and mfBoostAmount before the post; the other
        // two members keep stack residue on the wire.
        GameStateModuleIO::SetBoostAction lSetBoostAction;
        lSetBoostAction.meRaceCarIndex = lpActiveCarInterface->GetPlayerActiveRaceCarIndex();
        lSetBoostAction.mxFlags        = GameStateModuleIO::SetBoostAction::KX_SET_BOOST_AMOUNT;
        lSetBoostAction.mfBoostAmount  = 1.0f;   // flt_82001C98 (image.bin @0x1C98 == 3F 80 00 00): a literal; DWARF names no constant

        lpOutput->GetGameActionQueue()->AddGameAction(lSetBoostAction);

        mbNeedToFillBoost = false;
    }

    // ---- 0x82344FE8..0x82345004 : the base, all six arguments forwarded ---------------------
    GameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalCarInterface, lpActiveCarInterface,
                             lbTakedownCamActive, lpScoringSystem);

    // ---- 0x82345008..0x823451CC : countdown-only ---------------------------------------------
    // `lwz r11, 0x28(r31) ; cmpwi 0 ; bne -> skip` -- GameMode::meCurrentState (+40) == 0 ==
    // E_GMS_COUNTDOWN. Everything below therefore only runs while the player is on the line.
    if (GetCurrentState() == 0)
    {
        // 0x82345014..0x82345038. The console calls PreWorldInputBuffer::GetTimerStatusInterface
        // and reads the SIM timer status (the second 0x18-byte block): the words at +0x20 and +0x1C are
        // its mfTimeStepMultiplier and mfBaseTimeStep (0x1C == 0x18 + 0x04, 0x20 == 0x18 + 0x08),
        // multiplied and added to the countdown in one fused step.
        mfCountdownTimer += lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();

        // 0x8234503C..0x823450C4 (first GetPlayerDirection + normalise + dot).
        // The console flattens the car's forward vector onto the XZ plane, normalises it, and dots it
        // with mStartDir (which Start already normalised).
        Vector3 lStartCrossProduct;   // DWARF BrnStuntAttackMode.cpp:172..:175
        Vector3 lPlayerDirNoY;
        f32     lfAngleToStart;
        f32     lfDotToStart;

        lPlayerDirNoY = lpActiveCarInterface->GetPlayerDirection();
        lPlayerDirNoY.SetY(0.0f);
        lfDotToStart = rw::math::vpu::Dot(rw::math::vpu::Normalize(lPlayerDirNoY), mStartDir);

        // 0x823450C8..0x82345164 (second GetPlayerDirection -- the RAW one, pitch included -- then
        // the cross product, its magnitude signed by the Y lane (Sgn) and XMVectorASin).
        lStartCrossProduct = rw::math::vpu::Cross(lpActiveCarInterface->GetPlayerDirection(), mStartDir);
        lfAngleToStart = rw::math::vpu::ASin(rw::math::vpu::Magnitude(lStartCrossProduct) * rw::math::vpu::Sgn(lStartCrossProduct.GetY()));

        // 0x82345168..0x823451CC -- the three-way OR the console builds with two fall-through
        // branches into `li r11,1`.
        // [!] ASYMMETRY IS THE CONSOLE'S, NOT A TRANSCRIPTION SLIP: the angle test is
        // `angle < 5 degrees && angle > 0` -- STRICTLY POSITIVE. A player rotated the other way (the
        // cross product's Y lane negative, so a negative angle) does NOT satisfy this arm and has to
        // fall through to the speed test or the 6-second timeout. The asm is
        // `bge -> fallback ; ble(0.0) -> fallback ; dot <= 0 -> fallback` at 0x82345174..0x8234518C;
        // there is no absolute value anywhere in the sequence. Do not "fix" it.
        //
        // 0x82345190..0x823451AC. sub_82310240 == GetPlayerRaceCarState (see the identification
        // banner in BrnRCEntityActiveRaceCarOutputInterface.cpp); +0x3CC off the returned element is
        // RaceCarState::mfSpeedMPH. Already moving fast enough -> stop holding the player.
        mbPlayerPointingInStartDirection =
            ((lfAngleToStart < KF_DEFAULT_EXIT_ANGLE) && (lfAngleToStart > 0.0f) && (lfDotToStart > 0.0f)) ||
            (rw::math::vpu::Abs<float>(lpActiveCarInterface->GetPlayerRaceCarState()->mfSpeedMPH) > KF_MAX_DONUT_START_SPEED_MPH) ||
            (mfCountdownTimer > KF_MAX_DONUT_START_TIME);
    }
}

// ============================================================================================
// StuntAttackMode::ShouldFinish -- X360 0x823162B8 (vtable slot 14, vtbl+56)
// ============================================================================================
// Polled every frame by ModeManager::UpdateCurrentMode and ModeManager::PreWorldUpdate through
// `(*(*mode+56))(mode, &mScoringSystem)`. The whole body is eight instructions:
//
//   lbz  r11, 0x37A(r4)         ; scoring +890
//   bne  -> loc_823162FC        ; set  -> zero the two timers and answer false
//   lfs  f13, 0x5CF4(r4)        ; scoring +23796 == mfPlayerTimeWithoutInput
//   lfs  f0,  flt_820211D4      ; image.bin @0x211D4 == 40 80 00 00 == 4.0f
//   ble  -> false
//   lfs  f13, 0x5CF0(r4)        ; scoring +23792 == mfPlayerTimeStationary
//   lfs  f0,  flt_82020F90      ; image.bin @0x20F90 == 40 40 00 00 == 3.0f
//   bgt  -> true                ; else false
//   loc_823162FC: lfs f0, flt_82001CC0 (== 0.0f) ; stfs -> 0x5CF4 ; stfs -> 0x5CF0 ; return 0
//
// OFFSET -> NAME, both halves re-derived rather than left as raw offsets:
//   * +23796 / +23792 are mfPlayerTimeWithoutInput / mfPlayerTimeStationary -- the SAME pair
//     GameMode::ShouldExit @0x82315B80 reads (see its banner in BrnGameMode.cpp), reached here
//     through the four committed named accessors Get/ResetPlayerNoInputTime and
//     Get/ResetPlayerStationaryTime (BrnScoringSystem.h:609-612).
//   * +890 (0x37A) is INSIDE the embedded offline stunt scorer: BrnScoringSystem.h:710 pins
//     mStuntModeScoring at ss+0x350, and 0x350 + 0x2A == 0x37A. StuntModeScoring +0x2A is
//     mbComboInProgress -- pinned independently by the one-line getter
//     StuntModeScoring::IsComboInProgress @0x82313510, whose entire body is `lbz r3, 0x2A(r3); blr`.
//     So the console's guard is "a stunt COMBO is still running": while it is, the idle timers are
//     held at zero and the mode cannot finish.
//   * The OFFLINE scorer (ss+0x350) is the right one -- StuntAttackMode is an offline mode; the
//     online twin lives at ss+0x2620 and is reached by GetOnlineStuntScorer().
//
// The two float thresholds are the same authored constants ShouldExit uses (4 s without input,
// 3 s stationary), so a stunt race ends on the SAME idle rule the base would have exited on --
// which is exactly why StuntAttackMode also overrides ShouldExit to false (slot 13): the event
// must FINISH (results, scoring, progression) rather than silently exit.
// ============================================================================================
bool StuntAttackMode::ShouldFinish(ScoringSystem* lpScoringSystem)
{
    // ARTIST 0x823162C0 branches away on a combo in progress: the idle test is the fall-through arm.
    if (!lpScoringSystem->GetStuntScorer()->IsComboInProgress())
    {
        return (lpScoringSystem->GetPlayerNoInputTime()    > 4.0f) &&    // 0x820211D4 (4.0f)
               (lpScoringSystem->GetPlayerStationaryTime() > 3.0f);      // 0x82020F90 (3.0f)
    }

    // `stfs f0(0.0), 0x5CF4(r4)` then `stfs f0, 0x5CF0(r4)` -- order preserved.
    lpScoringSystem->ResetPlayerNoInputTime();
    lpScoringSystem->ResetPlayerStationaryTime();
    return false;
}
}

#undef CGS_ARTIST_FILE
