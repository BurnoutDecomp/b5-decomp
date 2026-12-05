#pragma once

#include "types.hpp"
#include "GameSource/GameState/ModeManager/GameModes/BrnOfflineGameMode.h"

namespace BrnGameState
{
// FaceOffMode is a concrete offline game mode. Bases (OfflineGameMode -> GameMode) are #included
// from their owning headers, never forked. Only GetName and GetOutroTimeout are owned by this
// TU (DWARF-attested); the rest of the mode belongs to BrnFaceOffMode.cpp.
//
// The override set (vtable 0x820D0500) is the DWARF's: slot 2 PreWorldUpdate (0x82330670), slot 5 Start
// (0x82330440), slot 8 GetIntroDurationSeconds, slot 15 FillInGameModeSpecificResults (0x82315CC0).
class FaceOffMode : public OfflineGameMode
{
public:
    virtual const char* GetName() const;
    virtual f32         GetOutroTimeout() const;

    // DWARF BrnFaceOffMode.cpp:174 / :195. PreWorldUpdate forwards to the base (ARTIST 0x82330670 is a bare
    // tail call); FillInGameModeSpecificResults (0x82315CC0) only asserts its two arguments.
    virtual void        PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                       const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                       const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCars,
                                       const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                       bool lbPaused,
                                       const ScoringSystem* lpScoringSystem);
    virtual void        FillInGameModeSpecificResults(const ScoringSystem* lpScoringSystem,
                                                      GameStateModuleIO::FinishedModeAction* lpModeResultsAction);

    // Slot 5 (vtbl+20), X360 0x82330440, DWARF BrnFaceOffMode.cpp:81 (the header's :99-:112 override block).
    // Reads r3/r4/r5 only: the ScoringSystem* is never touched.
    virtual void        Start(const StartGameModeParams* lpStartGameModeParams,
                              GameModeParams*            lpGameModeParams,
                              ScoringSystem*             lpScoringSystem);

    // Slot 8 (vtbl+32), LANDED 2026-09-25 (crash parity FX-SCENARIOS). X360 0x827EAB30 -- a body
    // shared by ICF (IDA files it as MovieVideoRenderer::GetRenderingDelay): `lis/lfs f1,
    // flt_82001CC0 ; blr` == 0.0f. DWARF BrnFaceOffMode.h:99 declares the override. With 0.0
    // ModeManager::StartModeIntro's `mfDurationSeconds > 0.0f` (fcmpu/bgt) leaves mbDoIntro false:
    // a Face Off has NO intro. Until then it inherited the GameMode base's 6.0.
    virtual f32         GetIntroDurationSeconds() const;

private:
    // Start writes the rival count at +0xBC.
    s32 miNumRivalsInRace;
    bool mbPlayerBeatMainRival; // DecFIGS declaration; constructor placements bound the containing extent.

    // DWARF: BrnFaceOffMode.cpp:27. The mode's fixed outro timeout; the X360 GetOutroTimeout body
    // returns 0.0, so this constant is 0.0f for this build (same shape as RaceMode).
    static const f32 KF_OUTRO_TIME_SECONDS;
};

// ---- VTABLE-BINDING TRIPWIRE (see the explanation in BrnOfflineGameMode.h) ----------------------
CGS_STATIC_ASSERT((sizeof(static_cast<const char* (FaceOffMode::*)() const>(&FaceOffMode::GetName)) != 0),
              "FaceOffMode::GetName must bind GameMode vtable slot 6");
CGS_STATIC_ASSERT((sizeof(static_cast<f32 (FaceOffMode::*)() const>(&FaceOffMode::GetOutroTimeout)) != 0),
              "FaceOffMode::GetOutroTimeout must bind GameMode vtable slot 16");
CGS_STATIC_ASSERT((sizeof(static_cast<f32 (FaceOffMode::*)() const>(&FaceOffMode::GetIntroDurationSeconds)) != 0),
              "FaceOffMode::GetIntroDurationSeconds must bind GameMode vtable slot 8");
CGS_STATIC_ASSERT((sizeof(static_cast<void (FaceOffMode::*)(const StartGameModeParams*, GameModeParams*, ScoringSystem*)>(&FaceOffMode::Start)) != 0),
              "FaceOffMode::Start must bind GameMode vtable slot 5");
}
