#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineShowtimeMode.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"      // complete GameModeParams/StartGameModeParams/ScoringSystem
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                   // GetNetworkRoundManager / SetOnlineRaceCars
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h"   // GetNetworkGameEvent + StartNetworkGameEvent

namespace BrnGameState
{
const f32 OnlineShowtimeMode::KF_INTRO_DURATION_SECONDS = 0.0002f;

// EGameModeState (GameStateModuleIO) state-machine ids, X360-attested by the raw 0..7 the
// SetCurrentState pseudocode passes (named file-local, mirroring the committed BrnGameMode.cpp).
// The game-mode state ids are DWARF GameStateModuleIO::EGameModeState (BrnGameStateSharedIO.h:93),
// E_GMS_COUNTDOWN .. E_GMS_ONLINE_SPLASH, used directly (one file-local copy per mode could not
// live in the BrnGameStateScoringAndModesUnity TU).
//
//
//
//
//

// X360: BrnGameState::OnlineShowtimeMode::GetName (0x827E25F0).
const char* OnlineShowtimeMode::GetName() const
{
    return "OnlineShowtime";
}

// X360: BrnGameState::OnlineShowtimeMode::GetIntroDurationSeconds (0x827E2600). Returns the
// near-zero timed-intro constant. DWARF shape is f32 (Hex-Rays widens the FP return to double).
f32 OnlineShowtimeMode::GetIntroDurationSeconds() const
{
    return KF_INTRO_DURATION_SECONDS;
}

// X360: BrnGameState::OnlineShowtimeMode::SendEvent (0x82331330). Drives the Showtime online
// mode's state machine. ABORT -> Quit; RESTART -> Intro; otherwise the per-state flow
// Intro->InProgress->Outro->Results->Quit. SetCurrentState returns void (the pseudocode's
// result/return-result are register artifacts, dropped). The default arm should never be reached.
void OnlineShowtimeMode::SendEvent(EGameModeEvent leEvent)
{
    if (leEvent == E_GME_ABORT)
    {
        SetCurrentState(GameStateModuleIO::E_GMS_QUIT);
        return;
    }
    if (leEvent == E_GME_RESTART)
    {
        SetCurrentState(GameStateModuleIO::E_GMS_INTRO);
        return;
    }

    switch (meCurrentState)
    {
        case GameStateModuleIO::E_GMS_INTRO:
            if (leEvent == E_GME_NEXT || leEvent == E_GME_USER_ACCEPT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_IN_PROGRESS);
            }
            break;
        case GameStateModuleIO::E_GMS_IN_PROGRESS:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_OUTRO);
            }
            break;
        case GameStateModuleIO::E_GMS_OUTRO:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_RESULTS);
            }
            break;
        case GameStateModuleIO::E_GMS_RESULTS:
            if (leEvent == E_GME_USER_ACCEPT || leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_QUIT);
            }
            break;
        case GameStateModuleIO::E_GMS_QUIT:
            break;
        default:
            CGS_FAIL_AT(
                "Should not be in this state in Showtime mode!",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../GameState/ModeManager/GameModes/BrnOnlineShowtimeMode.cpp", 161 /* ARTIST 0x82331438 */);

            break;
    }
}

// X360: BrnGameState::OnlineShowtimeMode::Start (0x82322278).
//
// Online showtime mode set-up: mirrors CrashMode::Start (same crash/showtime rules) but pulls the
// per-player network ids from the ModeManager's cached StartNetworkGameEvent and places the online
// race cars via ModeManager::SetOnlineRaceCars. Raw-offset pokes on the OLD GameModeParams layout
// are de-inlined to the committed named members; the first/third params are dropped by Hex-Rays.
void OnlineShowtimeMode::Start(const StartGameModeParams* /*lpStartGameModeParams*/,
                              GameModeParams*             lpGameModeParams,
                              ScoringSystem*              /*lpScoringSystem*/)
{
    // v5 in the pseudocode: the StartNetworkGameEvent the ModeManager cached when the network game
    // started. X360 *(*(this+160)+28004) == the NetworkRoundManager (owned by mpModeManager) cached
    // event. Reconstructed via the two DWARF-attested accessors (ModeManager::GetNetworkRoundManager
    // -> NetworkRoundManager::GetNetworkGameEvent) rather than an invented single accessor.
    const GameStateModuleIO::StartNetworkGameEvent* lpStartNetworkGameEvent =
        GetModeManager()->GetNetworkRoundManager()->GetNetworkGameEvent();

    // `li r28,1` @0x82322288 / `stb r28, 0xAC(r29)` @0x823222A0 -> *(this+172) = 1.
    // [!] NAME CORRECTED 2026-08-26 (wave-B fix round): +0xAC is mbIsOnline, not `mbConstructed`.
    // OfflineGameMode::Construct @0x8232FE78 stores 0 into the same byte and OnlineGameMode::
    // Construct @0x8232FEB4 stores 1; no OFFLINE mode's Start touches +0xAC, while all three
    // ONLINE Start bodies re-assert it. See the +160..+179 table in BrnGameMode.h.
    mbIsOnline = true;

    lpGameModeParams->Construct(GameStateModuleIO::E_MODE_ONLINE_SHOWTIME);

    // Crash/showtime traffic density loaded from .rdata flt_82005548 (see CrashMode::Start note).
    // RESOLVED from the PS3 DecFIGS build (OnlineShowtimeMode::Start 0x1D6CA4), where the same store
    // reads the literal 2.5 (`*(v4 + 48) = 2.5`). Same source -> the X360 value is 2.5.
    // KF_CRASH_TRAFFIC_DENSITY_SCALE: the literal 2.5f at its uses (no DWARF name)
    lpGameModeParams->SetTrafficDensityScale(2.5f);   // 0x82005548 (ARTIST OnlineShowtimeMode::Start 0x82322278)

    lpGameModeParams->mfTrafficSpeedScale = 1.3f;   // ARTIST 0x823222E0 `stfs f13, 0x38` (as CrashMode::Start)
    lpGameModeParams->mbIsOnline = true;       // X360 *(a3+148)=1 (mbIsOnline is a public member; no SetIsOnline exists)

    // muFlags |= 0x1_1042139E (full 64-bit X360 crash mask: li r12,1; sldi 32; oris 0x1042; ori 0x139E
    // @ X360 0x82322278). The 0x1_00000000 bit is a genuine flag (KU_FLAG_DISABLE_PROP_PROGRESSION),
    // NOT a data-base artifact. PS3 DecFIGS 0x1D6CA4 confirms the literal: `|= 0x11042139ELL`.
    lpGameModeParams->SetFlag(
        GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD
      | GameModeParams::KU_FLAG_DISABLE_CRASH_CLEAN_UP
      | GameModeParams::KU_FLAG_ENABLE_EASY_CRASHING
      | GameModeParams::KU_FLAG_PLAYER_MUST_BE_CRASHING
      | GameModeParams::KU_FLAG_SET_DIRECTOR_TO_CRASH_MODE_AFTER_INTRO
      | GameModeParams::KU_FLAG_ALLOW_CRASH_PLAY_CONTROLS
      | GameModeParams::KU_FLAG_USE_SHOWTIME_VEHICLE_BEHAVIOUR
      | GameModeParams::KU_FLAG_HARDCORE_TRAFFIC_SWERVING
      | GameModeParams::KU_FLAG_DISABLE_TRAFFIC_RESET
      | GameModeParams::KU_FLAG_DISABLE_ALL_TDS
      | GameModeParams::KU_FLAG_EASY_SMASH_PROPS
      | GameModeParams::KU_FLAG_DISABLE_PROP_PROGRESSION);

    // The eight teams: event +0x78..+0x94 (maePlayerTeam) -> params +0x118..+0x134 (maePlayerTeam),
    // ARTIST 0x823222E8..0x82322320, as OnlineFreeBurnLobbyMode::Start; SetOnlineRaceCars below
    // copies every other per-car run.
    for (s32 liPlayer = 0; liPlayer < GameStateModuleIO::KI_MAX_RACE_CARS; ++liPlayer)
    {
        lpGameModeParams->maePlayerTeam[liPlayer] =
            static_cast<EPlayerTeam_Stub>(static_cast<s32>(lpStartNetworkGameEvent->maePlayerTeam[liPlayer]));
    }

    // Place the online race cars on the grid from the start event (DWARF-attested 2-arg const).
    GetModeManager()->SetOnlineRaceCars(lpGameModeParams, lpStartNetworkGameEvent);
}

// X360 vtable slot 13 (vtbl+52), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 13 of vtable
// 0x820D0AE8 (the GameMode base carries GameMode::ShouldExit 0x82315B80 there). Showtime is a
// stationary mode by design, so the shared "player has not moved / has not touched the controls"
// idle-exit test must never fire.
bool OnlineShowtimeMode::ShouldExit(const ScoringSystem* lpScoringSystem) const
{
    (void)lpScoringSystem;
    return false;
}

// X360 vtable slot 23 (vtbl+92), folded leaf 0x827E2F38 == `li r3,0; blr`; the GameMode base is
// 0x82C296C8 == `li r3,1`.
bool OnlineShowtimeMode::RequiresStreaming() const
{
    return false;
}
}
