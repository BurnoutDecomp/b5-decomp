#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineFreeBurnMode.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnOnlineFreeBurnMode.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"

namespace BrnGameState
{
// EGameModeState (GameStateModuleIO) state-machine ids (named file-local, mirroring BrnGameMode.cpp).
// The game-mode state ids are DWARF GameStateModuleIO::EGameModeState (BrnGameStateSharedIO.h:93),
// E_GMS_COUNTDOWN .. E_GMS_ONLINE_SPLASH, used directly (one file-local copy per mode could not
// live in the BrnGameStateScoringAndModesUnity TU).
//
//
//
//
//
//

// X360: BrnGameState::OnlineFreeBurnMode::GetName.
const char* OnlineFreeBurnMode::GetName() const
{
    return "OnlineFreeBurn";
}

// X360: BrnGameState::OnlineFreeBurnMode::Start (0x823160C8). On this X360 build the override is
// an unconditional assert: starting online FreeBurn through this mode object is a programmer error
// (the mode is brought up another way). All three parameters are ignored. (The PS3 DecFIGS body
// shows a full set-up; the X360 ledger is authoritative and is solely this assert stub.)
void OnlineFreeBurnMode::Start(const StartGameModeParams* /*lpStartGameModeParams*/,
                               GameModeParams* /*lpGameModeParams*/,
                               ScoringSystem* /*lpScoringSystem*/)
{
    CGS_FAIL_STREAM_AT("Trying to start online freeburn mode when it doesn't exist!\n", CGS_ARTIST_FILE, 52);
}

// X360: BrnGameState::OnlineFreeBurnMode::SendEvent (0x82331460). The online-freeburn state
// machine. ABORT -> Quit; RESTART -> OnlineLoading; the per-state flow is the freeburn-specific
// OnlineLoading->Intro->OnlineSplash->Countdown->InProgress->Quit. SetCurrentState returns void.
// (The default arm's assert message text is a copy/paste artifact baked into the freeburn TU.)
void OnlineFreeBurnMode::SendEvent(EGameModeEvent leEvent)
{
    if (leEvent == E_GME_ABORT)
    {
        SetCurrentState(GameStateModuleIO::E_GMS_QUIT);
        return;
    }
    if (leEvent == E_GME_RESTART)
    {
        SetCurrentState(GameStateModuleIO::E_GMS_ONLINE_LOADING);
        return;
    }

    // The case groups follow ARTIST's layout: its jump table points at the bodies in this source order
    // (states 6, 1, 7, 0, 2, then the default assert block); QUIT and every other quiet state share the epilogue.
    switch (meCurrentState)
    {
        case GameStateModuleIO::E_GMS_ONLINE_LOADING:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_INTRO);
            }
            break;
        case GameStateModuleIO::E_GMS_INTRO:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_ONLINE_SPLASH);
            }
            break;
        case GameStateModuleIO::E_GMS_ONLINE_SPLASH:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_COUNTDOWN);
            }
            break;
        case GameStateModuleIO::E_GMS_COUNTDOWN:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_IN_PROGRESS);
            }
            break;
        case GameStateModuleIO::E_GMS_IN_PROGRESS:
            if (leEvent == E_GME_NEXT)
            {
                SetCurrentState(GameStateModuleIO::E_GMS_QUIT);
            }
            break;
        case GameStateModuleIO::E_GMS_QUIT:
            break;
        default:
            CGS_FAIL_AT("Should not be in this state in Showtime mode!", CGS_ARTIST_FILE, 175);
            break;
    }
}

// X360 vtable slot 23 (vtbl+92), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 23 of vtable
// 0x820D09E8; the GameMode base is 0x82C296C8 == `li r3,1`. SetupGameMode @0x8234B158 gates the
// WaitForStreaming path on this.
bool OnlineFreeBurnMode::RequiresStreaming() const
{
    return false;
}
}

#undef CGS_ARTIST_FILE
