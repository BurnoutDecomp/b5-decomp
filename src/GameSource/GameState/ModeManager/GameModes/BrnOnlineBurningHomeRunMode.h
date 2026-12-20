#pragma once

#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineGameMode.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // GameStateModuleIO::GameActionQueue (PickNewBurningHomeRunRunner)
#include "GameSource/GameState/BrnGameEvents.h"          // GameStateModuleIO::StartNetworkGameEvent (PickRandomRunnerAndSetTeams)

namespace BrnGameState
{
// OnlineBurningHomeRunMode is a concrete game mode. The base types (OnlineGameMode -> GameMode) are #included from
// their own owning headers rather than forked locally. Only GetName is owned by this TU;
// OnlineBurningHomeRunMode's remaining members/methods belong to the BrnOnlineBurningHomeRunMode.cpp TU.
class OnlineBurningHomeRunMode : public OnlineGameMode
{
public:
    // X360 0x82339968, vtable 0x820D0960 slot 5 (vtbl+20). Fills the burning home run's
    // GameModeParams from the NetworkRoundManager's start events and resets the runner counters.
    virtual void Start(const StartGameModeParams* lpStartGameModeParams,
                       GameModeParams*            lpGameModeParams,
                       ScoringSystem*             lpScoringSystem);

    // X360 0x8234CFD0, vtable 0x820D0960 slot 2 (vtbl+8). The base pass, the runner-switch clock,
    // then the runner's crash count: a new crash either hands the runner role on or tells the HUD
    // how many crashes are left.
    virtual void PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
                                const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                                bool lbTakedownCamActive,
                                const ScoringSystem* lpScoringSystem);

    virtual const char* GetName() const;                               // slot 6, X360 0x827E25C0

    // Slot 24 (vtbl+96). 0x82C296C8 (`li r3,1; blr`) at slot 24 of vtable 0x820D0960, against the
    // GameMode base's 0x827E2F38 (`li r3,0`). DWARF BrnOnlineBurningHomeRunMode.h:33 declares this
    // override; ADDED 2026-08-26 with the 26-slot base.
    virtual bool HasLoadingScreen() const;

    // Slot 26 (vtbl+104), ARTIST 0x82C296C8 (`li r3,1`): see BrnOnlineGameMode.h.
    virtual bool VirtualSlot26() const;

    // The runner (blue team) left or lost the host: the nearest connected red-team car
    // becomes the runner (action 167). Called by ModeManager::SetPlayerDisconnected / HandleNewHostEvent.
    void PickNewBurningHomeRunRunner(const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                                     GameStateModuleIO::GameActionQueue* lpActionQueue);

    // Debug info BrnOnlineBurningHomeRunMode.cpp. Hand the runner (blue team) from the old car to
    // the new one: teams, HUD team-change messages, boost, invulnerability for a local new runner,
    // and the runner crash/time counters. Body in BrnOnlineBurningHomeRunMode_wBT_05.cpp.
    void SwitchBurningHomeRunRunner(::EActiveRaceCarIndex leOldRunnerRaceCarIndex,
                                    ::EActiveRaceCarIndex leNewRunnerRaceCarIndex,
                                    GameStateModuleIO::OutputBuffer* lpOutputBuffer);

private:
    // X360 0x82316158. DWARF BrnOnlineBurningHomeRunMode.cpp:125 (parameter names are DWARF's).
    // Everyone in the field goes on the red team, the empty slots on no team, and one car drawn
    // from mRandom on the blue team.
    void PickRandomRunnerAndSetTeams(const GameStateModuleIO::StartNetworkGameEvent* lpStartGameEvent,
                                     GameModeParams* lpGameModeParams);

    // Start and PickRandomRunnerAndSetTeams use the generator at +0xC0 (seed +0xE0).
    CgsNumeric::Random mRandom;

    // The runner counters (console +0xF0..+0xFC). The three words are the debug info's, in its
    // order; PreWorldUpdate compares the runner's crash count minus the first against the other
    // two. The float has no debug-info name: PreWorldUpdate adds the frame time to it and
    // SwitchBurningHomeRunRunner ignores a switch until it reaches 1 s, then clears it.
    s32 miNumCrashesWhenPlayerBecameRunner;   // +0xF0
    s32 miNumCrashesAsRunner;                 // +0xF4
    s32 miMaxCrashesBeforeChange;             // +0xF8
    f32 mfTimeSinceRunnerSwitch;              // +0xFC
};

// ---- VTABLE-BINDING TRIPWIRE (see the explanation in BrnOfflineGameMode.h) ----------------------
CGS_STATIC_ASSERT((sizeof(static_cast<const char* (OnlineBurningHomeRunMode::*)() const>(&OnlineBurningHomeRunMode::GetName)) != 0),
              "OnlineBurningHomeRunMode::GetName must bind GameMode vtable slot 6");
CGS_STATIC_ASSERT((sizeof(static_cast<bool (OnlineBurningHomeRunMode::*)() const>(&OnlineBurningHomeRunMode::HasLoadingScreen)) != 0),
              "OnlineBurningHomeRunMode::HasLoadingScreen must bind GameMode vtable slot 24");
CGS_STATIC_ASSERT((sizeof(static_cast<void (OnlineBurningHomeRunMode::*)(const StartGameModeParams*, GameModeParams*, ScoringSystem*)>(&OnlineBurningHomeRunMode::Start)) != 0),
              "OnlineBurningHomeRunMode::Start must bind GameMode vtable slot 5");
CGS_STATIC_ASSERT((sizeof(static_cast<void (OnlineBurningHomeRunMode::*)(GameStateModuleIO::OutputBuffer*,
                                                                    const GameStateModuleIO::PreWorldInputBuffer*,
                                                                    const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface*,
                                                                    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*,
                                                                    bool,
                                                                    const ScoringSystem*)>(&OnlineBurningHomeRunMode::PreWorldUpdate)) != 0),
              "OnlineBurningHomeRunMode::PreWorldUpdate must bind GameMode vtable slot 2");
}
