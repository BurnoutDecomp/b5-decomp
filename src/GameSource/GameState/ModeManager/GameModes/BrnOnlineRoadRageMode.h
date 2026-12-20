#pragma once

#include "GameSource/GameState/ModeManager/GameModes/BrnOnlineGameMode.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"

namespace BrnGameState
{
// OnlineRoadRageMode is a concrete game mode. The base types (OnlineGameMode -> GameMode) are #included from
// their own owning headers rather than forked locally. Only GetName is owned by this TU;
// OnlineRoadRageMode's remaining members/methods belong to the BrnOnlineRoadRageMode.cpp TU.
class OnlineRoadRageMode : public OnlineGameMode
{
public:
    // X360 0x823394A0, vtable 0x820D0860 slot 5 (vtbl+20). Fills the online road rage's
    // GameModeParams from the NetworkRoundManager's start events.
    virtual void Start(const StartGameModeParams* lpStartGameModeParams,
                       GameModeParams*            lpGameModeParams,
                       ScoringSystem*             lpScoringSystem);

    virtual const char* GetName() const;                               // slot 6, X360 0x827E25A0

    // Slot 24 (vtbl+96). 0x82C296C8 (`li r3,1; blr`) at slot 24 of vtable 0x820D0860, against the
    // GameMode base's 0x827E2F38 (`li r3,0`). DWARF BrnOnlineRoadRageMode.h:15 declares this
    // override; ADDED 2026-08-26 with the 26-slot base.
    virtual bool HasLoadingScreen() const;

    // Slot 26 (vtbl+104), ARTIST 0x82C296C8 (`li r3,1`): see BrnOnlineGameMode.h.
    virtual bool VirtualSlot26() const;
private:
    // Start initializes the generator at +0xC0 and passes it to the starting-grid setup.
    CgsNumeric::Random mRandom;
};

// ---- VTABLE-BINDING TRIPWIRE (see the explanation in BrnOfflineGameMode.h) ----------------------
CGS_STATIC_ASSERT((sizeof(static_cast<const char* (OnlineRoadRageMode::*)() const>(&OnlineRoadRageMode::GetName)) != 0),
              "OnlineRoadRageMode::GetName must bind GameMode vtable slot 6");
CGS_STATIC_ASSERT((sizeof(static_cast<bool (OnlineRoadRageMode::*)() const>(&OnlineRoadRageMode::HasLoadingScreen)) != 0),
              "OnlineRoadRageMode::HasLoadingScreen must bind GameMode vtable slot 24");
CGS_STATIC_ASSERT((sizeof(static_cast<void (OnlineRoadRageMode::*)(const StartGameModeParams*, GameModeParams*, ScoringSystem*)>(&OnlineRoadRageMode::Start)) != 0),
              "OnlineRoadRageMode::Start must bind GameMode vtable slot 5");
}
