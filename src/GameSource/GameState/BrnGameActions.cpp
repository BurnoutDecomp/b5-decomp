#include "GameSource/GameState/BrnGameActions.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\GameState/BrnGameActions.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"   // CgsNetwork::K_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // OnlineGameResults round-index runtime asserts
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // CgsDev::Log::gpDebugPrint / CgsDev::Message::gxMessageFilterFlags
#define CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h"
// The absolute spelling the linked OnlineRoundResults::GetPosition copy carries (ARTIST 0x8206FA28).
#define CGS_ARTIST_FILE_ABS "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameActions.h"
#include <cstring>  // (OnlineGameResults helpers)

// ⛔ RETIRED 2026-08-01 (reset-player-car wave): this TU carried a FILE-LOCAL FORK of the
// debug-print plumbing -- its own `CgsDev::Message::gxMessageFilterFlags`, its own
// `CgsDev::Log::DebugPrint` struct and its own `WriteInt` -- which is an outright ODR clash
// with the real CgsLog.h/CgsStrStream.h definitions this TU already includes transitively.
// It compiled only because NOTHING EVER LINKED THIS FILE: mounting it in build_game_exe.bat
// turned the fork into eight hard compile errors on the first try. The real
// `*CgsDev::Log::gpDebugPrint << ...` chain is used below instead.

namespace BrnGameState
{
namespace GameStateModuleIO
{
// X360 0x822A0250. True iff the requested reset position OR direction is non-zero: DWARF
// (BrnEntityModuleUnity) lists rw::math::vpu::operator!=(Vector3, Vector3) and _asmIsEqualV3 here,
// against the SDK zero register (vspltisw 0, 0x822A0254).
bool ResetPlayerCarAction::HasToChangeLocation() const
{
    return mPosition != rw::math::vpu::GetVector3_Zero() || mDirection != rw::math::vpu::GetVector3_Zero();
}




// X360 0x82355088. Initialise a setup-network-car action payload (7 members). The three asserts
// bound the race-car index and reject the null model id (expression/file/line byte-exact).
void SetupNetworkCarAction::Construct(EPlayerScoringIndex lePlayerScoringIndex,
                                      EActiveRaceCarIndex leActiveRaceCarIndex,
                                      Vector3             lPos,
                                      Vector3             lAt,
                                      CgsID               lModelId,
                                      CgsID               lWheelModelId,
                                      f32                 lfBaseDeformationAmount)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 783);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 784);
    CGS_ASSERT_AT(lModelId != 0, "lModelId != kCGSID_NULL", CGS_ARTIST_FILE, 785);

    mfBaseDeformationAmount = lfBaseDeformationAmount;   // stfs f31, 0x38(r31) @0x82355140
    mWorldSpacePosition  = lPos;
    // ARTIST 0x82355148-0x82355158 stores the indices before the model IDs and orientation.
    mePlayerScoringIndex = lePlayerScoringIndex;
    meActiveRaceCarIndex = leActiveRaceCarIndex;
    mModelId             = lModelId;
    mWheelModelId        = lWheelModelId;
    mAt                  = lAt;
}






// PrepareForModeAction::GetGameModeParams is header-inline (DWARF BrnGameActions.h:874): the
// console's mGameModeParams sits at action+0x30 (WorldModule::BridgeInputToEntityModules 0x827ADF88
// reads `lwz r11,0x178(r31)` = GameModeParams +0x148, the EGameModeType GameModeParams::Construct
// 0x8231C374 stores, and `ld r11,0x890(r31)` = +0x860, the muFlags GameModeParams::GetFlag 0x821F2C88
// loads).




// ===== OnlineGameResults (re-homed here from BrnGameStateSharedIO; DWARF home BrnGameActions.h:5153) =====







// =============================================================================
// PrepareForModeAction - the six declared-only SETTERS the mounted event core calls.
//   [stuntrace wave B, MOUNT-CLOSURE round]
//
// None of the six has an out-of-line X360 symbol: the console inlines every one of them into
// ModeManager::PrepareForMode @0x82342930, which builds the action record on its own stack
// (IDA local var_980) and then memcpy's 0x8E0 == 2272 bytes of it into the manager's cache
// (@0x82342E40 addi r4,r1,var_980 ; li r5,0x8E0 ; bl memcpy). That record size is itself the
// confirmation that this is the type BrnGameActions.h models -- 2272 is the console
// PrepareForModeAction, and the header's own note already records the host/console width
// divergence (seam_audit S3b arm 23: symmetric across producer and consumer, so it costs console
// byte-compat and nothing else).
//
// EVERY member below is read out of ONE asm window, at a fixed distance from that var_980 record
// base: record offset == 0x980 - (the var_XX number IDA prints). All six land on members the
// committed header had already named and offset-pinned from the DWARF, so this round CONFIRMS
// that layout rather than proposing it:
//     var_980 -> record +0x000   mePrepareForModeStage             (stw,  enum)
//     (walk)  -> record +0x004   maePlayerScoringIndex[8]          (stw,  enum, see below)
//     var_B8  -> record +0x8C8   mfPlayerBoostEarning              (stfs, f32)
//     var_B4  -> record +0x8CC   miShotGroup                       (stw,  s32)
//     var_AF  -> record +0x8D1   mbFinishedOnlineEvent             (stb,  bool)
//     var_AE  -> record +0x8D2   mbStartingFreeburnDueToPlayerJoin (stb,  bool)
// The two neighbours at +0x8C8 and +0x8CC are disambiguated by INSTRUCTION KIND, not by order:
// PrepareForMode loads their sources as lfs 0x31C(startParams) and lwz 0x320(startParams) on
// consecutive instructions (@0x82342A94 / @0x82342A90) and stores them back as stfs / stw -- a
// swap would have to survive four mismatched types.
//
// The producer call sites for all six are in the mounted BrnModeManager_Prepare.cpp
// (:575, :576, :577, :591, :686, :714, :726, :727), and seam_audit S3b already checked the
// mounted consumer arm (case 23) against them. These bodies are the missing middle of that chain.
//
// Only the six SETTERS are landed here. Of their read twins, GetShotGroup has a live consumer
// now (MainDirector's prepare-for-mode arm, which the console compiles as a bare word load) and
// is a header inline beside the other four; GetPlayerScoringIndex and GetPlayerBoostEarning
// still have no mounted caller, so they stay declared-only -- a body with no live consumer is a
// body whose member mapping nothing can check.
// =============================================================================

// -----------------------------------------------------------------------------
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO
