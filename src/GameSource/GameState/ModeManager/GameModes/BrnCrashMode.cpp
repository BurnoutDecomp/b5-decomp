#include "GameSource/GameState/ModeManager/GameModes/BrnCrashMode.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"   // slot order: ARTIST 0x82CD05A4 / 0x82CD05A8 end this unity

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnGameState
{
namespace
{
// flt_82008718 (x360rd: 0x3951B717 == 0.0002f), the only load in 0x827E2600. No DWARF name: the
// DWARF declares the override at BrnCrashMode.h:100 with no named constant beside it.
// KF_SHOWTIME_INTRO_DURATION_SECONDS: the literal 0.0002f at its uses (no DWARF name)
}

// X360: BrnGameState::CrashMode::GetName (0x827E24C8, slot 6). `addi r3,r11,0x5D8` -> 0x820D05D8,
// which reads "CrashMode\0" (x360rd).
const char* CrashMode::GetName() const
{
    return "CrashMode";
}

// X360: BrnGameState::CrashMode::GetIntroDurationSeconds (0x827E2600, slot 8 of vtable 0x820D0570,
// the body OnlineShowtimeMode's slot 8 shares). DWARF shape is f32 (Hex-Rays widens the FP return
// to double).
f32 CrashMode::GetIntroDurationSeconds() const
{
    return 0.0002f;
}

// X360: BrnGameState::CrashMode::SendEvent (0x82330A58). Maps an inbound EGameModeEvent to a
// state transition. ABORT -> Quit(5); RESTART -> Intro(1); otherwise the per-state flow
// Intro(1)->InProgress(2)->Outro(3)->Results(4)->Quit(5). Showtime has no countdown phase, so any
// other current state is a programmer error (the X360-baked assert). SetCurrentState returns void;
// the pseudocode's result/return-result are register artifacts and are dropped. State ids are
// GameStateModuleIO::EGameModeState values passed as raw s32 to the base SetCurrentState.
void CrashMode::SendEvent(EGameModeEvent leEvent)
{
    if (leEvent == E_GME_ABORT)
    {
        SetCurrentState(5);   // -> Quit
        return;
    }
    if (leEvent == E_GME_RESTART)
    {
        SetCurrentState(1);   // -> Intro
        return;
    }

    switch (meCurrentState)
    {
        case 1:   // Intro
            if (leEvent == E_GME_NEXT || leEvent == E_GME_USER_ACCEPT)
            {
                SetCurrentState(2);   // -> InProgress
            }
            break;
        case 2:   // InProgress
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(3);   // -> Outro
            }
            break;
        case 3:   // Outro
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(4);   // -> Results
            }
            break;
        case 4:   // Results
            if (leEvent == E_GME_USER_ACCEPT || leEvent == E_GME_NEXT)
            {
                SetCurrentState(5);   // -> Quit
                return;
            }
            break;
        case 5:   // Quit -- terminal
            return;
        default:
            CGS_FAIL_AT(
                "Should not be in this state in Showtime mode!",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../GameState/ModeManager/GameModes/BrnCrashMode.cpp", 151 /* ARTIST 0x82330B60 */);

            break;
    }
}

// X360: BrnGameState::CrashMode::Start (0x82322210).
//
// Sets up the mutable GameModeParams for the offline Crash/Showtime mode. The Hex-Rays output
// operates on the OLD GameModeParams layout (`GameModeParamsOld`, raw byte pokes); this
// reconstruction de-inlines those into the committed named members (AGENTS.md no-raw-offset rule).
// The first (StartGameModeParams*) and third (ScoringSystem*) DWARF params are unused by the body.
//
// The X360 asm composes the full 64-bit crash flag mask in r12 -- `li r12,1; sldi r12,r12,32;
// oris r12,r12,0x1042; ori r12,r12,0x139E` (== 0x1_1042139E) -- and ORs it into the u64 muFlags
// (`ld r10,0x860; or r11,r10,r12; std r11,0x860`). The high bit 0x1_00000000 is a GENUINE flag
// (KU_FLAG_DISABLE_PROP_PROGRESSION), built by `li 1; sldi 32`, NOT the .data base pointer -- the
// 0x82000000 the earlier reconstruction mistook for the high half is only the `lis r11,flt_...@ha`
// float-load base for mfTrafficDensityScale. PS3 DecFIGS 0x1D6B70 confirms the literal: `|= 0x11042139ELL`.
// The mask decomposes EXACTLY (verified) to the 12 named KU_FLAG_* bits below.
void CrashMode::Start(const StartGameModeParams* /*lpStartGameModeParams*/,
                      GameModeParams*            lpGameModeParams,
                      ScoringSystem*             /*lpScoringSystem*/)
{
    lpGameModeParams->Construct(GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME);

    // Crash traffic density: a fixed tuning value the X360 loads from .rdata flt_82005548 (the
    // float bits are not in the available X360 exports). RESOLVED from the PS3 DecFIGS build
    // (CrashMode::Start 0x1D6B70), where the same store reads the literal 2.5
    // (`*(lpGameModeParams + 48) = 2.5`). Same source -> the X360 value is 2.5.
    // KF_CRASH_TRAFFIC_DENSITY_SCALE: the literal 2.5f at its uses (no DWARF name)
    lpGameModeParams->SetTrafficDensityScale(2.5f);   // 0x82005548 (ARTIST CrashMode::Start 0x82322210)

    // mfTrafficSpeedScale = 1.3: ARTIST 0x8232225C `stfs f13, 0x38` (flt_8201ECC8 == 0x3FA66666) and
    // PS3 DecFIGS 0x1D6B70 `*(+56) = 1.3`; +0x38 is the member GameModeParams::Construct seeds third
    // (0x8231C3E4), after mfTrafficDensityScale +0x30 and mfLargeVehicleProbability +0x34. DWARF
    // declares no setter for it.
    lpGameModeParams->mfTrafficSpeedScale = 1.3f;

    // muFlags |= 0x1_1042139E (full 64-bit X360 crash mask; the 0x1_00000000 bit is a real flag).
    lpGameModeParams->SetFlag(
        GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD               // 0x000000002
      | GameModeParams::KU_FLAG_DISABLE_CRASH_CLEAN_UP                 // 0x000000004
      | GameModeParams::KU_FLAG_ENABLE_EASY_CRASHING                  // 0x000000008
      | GameModeParams::KU_FLAG_PLAYER_MUST_BE_CRASHING               // 0x000000010
      | GameModeParams::KU_FLAG_SET_DIRECTOR_TO_CRASH_MODE_AFTER_INTRO // 0x000000080
      | GameModeParams::KU_FLAG_ALLOW_CRASH_PLAY_CONTROLS             // 0x000000100
      | GameModeParams::KU_FLAG_USE_SHOWTIME_VEHICLE_BEHAVIOUR        // 0x000000200
      | GameModeParams::KU_FLAG_HARDCORE_TRAFFIC_SWERVING            // 0x000001000
      | GameModeParams::KU_FLAG_DISABLE_TRAFFIC_RESET               // 0x000020000
      | GameModeParams::KU_FLAG_DISABLE_ALL_TDS                     // 0x000400000
      | GameModeParams::KU_FLAG_EASY_SMASH_PROPS                    // 0x010000000
      | GameModeParams::KU_FLAG_DISABLE_PROP_PROGRESSION);          // 0x100000000
}

// X360 vtable slot 13 (vtbl+52), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 13 of CrashMode's
// vtable 0x820D0570 (the offline base carries GameMode::ShouldExit 0x82315B80 there instead).
// Crash/Showtime is a stationary mode by design, so the base's "player has not moved or touched the
// controls" idle-exit test must never fire.
bool CrashMode::ShouldExit(const ScoringSystem* lpScoringSystem) const
{
    (void)lpScoringSystem;
    return false;
}

// X360 vtable slot 23 (vtbl+92), folded leaf 0x827E2F38 == `li r3,0; blr` (the base is
// 0x82C296C8 == `li r3,1`). SetupGameMode @0x8234B158 gates the streaming wait on this.
bool CrashMode::RequiresStreaming() const
{
    return false;
}
}
