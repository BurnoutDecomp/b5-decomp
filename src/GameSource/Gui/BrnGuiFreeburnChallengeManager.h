// BrnGuiFreeburnChallengeManager.h
// Home of BrnGui::FreeburnChallengeManager, the GUI-side freeburn-challenge tracker.
// This slice reconstructs the five out-of-line accessors the X360 ARTIST build emits:
//
//   GetCurrentChallenge          @ 0x8240EC30  -> mpCurrentChallenge                 (a1[5]  / 0x14)
//   GetCurrentAction             @ 0x8240EC88  -> mpCurrentChallenge->GetAction(miCurrentAction)
//   GetCurrentSuccessForARCI     @ 0x8240ED50  -> maaeComplete[miCurrentTargetIndex][arci]
//                                                 (IDA truncated the name to "GetCu")
//   GetCurrentContributionForARCI@ 0x8240EE50  -> maafIndividualTargetContributions[idx][arci]
//   GetCurrentTargetType         @ 0x8240EF50  -> maeChallengeTargetTypes[miCurrentTargetIndex]
//                                                 (IDA truncated the name to "GetCur")
//
// Sources:
//   * X360 BURNOUT_X360_ARTIST.XEX (binary, AUTHORITATIVE on word offsets):
//       meInternalState @ a1[1]=0x04, miCurrentTargetIndex @ a1[4]=0x10,
//       mpCurrentChallenge @ a1[5]=0x14, miTargetsCount @ a1[7]=0x1C,
//       maeChallengeTargetTypes @ a1[8]=0x20, maaeComplete @ a1[10]=0x28,
//       maafIndividualTargetContributions @ a1[26]=0x68, miCurrentAction @ a1[44]=0xB0.
//   * references/DecFIGS/dwarfdump/GameSource/Gui/BrnGuiFreeburnChallengeManager.h
//       (member names/order/types + EInternalState/EPageState enums).
//
// The four index-validating asserts (meInternalState != OFF; miCurrentTargetIndex <
// miTargetsCount; miCurrentTargetIndex < KI_MAX_ACTIONS_PER_CHALLENGE; ARCI bounds)
// are the project CGS_ASSERT (non-fatal; the X360 returns the value even on failure).

#pragma once

#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "types.hpp"                                            // s32/f32 widths, bool
#include "BrnCommonTypes.h"                                     // CgsID, Vector3
#include "GameSource/BurnoutConstants.h"                        // EActiveRaceCarIndex
#include "SharedClasses/DataLists/ChallengeListEntry.h"         // BrnResource::ChallengeListEntry(Action)
#include "GameShared/GameClasses/Core/CgsAssert.h"              // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"     // CGS_ASSERT_AT (GetCurrentChallenge's inlined assert)

namespace BrnGui
{

class GuiCache; // forward (mpGuiCache; full type in GameSource/Gui/BrnGuiCache.h)
struct PlayerPositionTableComponent; // friend below (reads mePageState inline)

// Freeburn-challenge GUI event payloads (pointer-only parameters of the handlers
// reconstructed below). Full layouts in GameSource/Gui/Events/BrnGuiChallengeEvents.h.
class GuiChallengeStartEvent;
class GuiChallengeTriggerResponse;
class GuiChallengeUpdateEvent;
struct GuiChallengeNotActiveStartEvent;          // GUI 583 (BrnGuiDemangledEventTypes.h)
struct GuiEventFburnChallengeEveryPlayerStatus;  // GUI 581 (BrnGuiDemangledEventTypes.h)

struct FreeburnChallengeManager
{
    // -- BrnGuiFreeburnChallengeManager.h:184 (DWARF) --
    enum EInternalState
    {
        E_INTERNAL_STATE_OFF         = 0,
        E_INTERNAL_STATE_NOT_ACTIVE  = 1,
        E_INTERNAL_STATE_INITIALISED = 2,
        E_INTERNAL_STATE_RUNNING     = 3,
        E_INTERNAL_STATE_RESULTS     = 4,
        E_INTERNAL_STATE_COUNT       = 5,
    };

    // -- BrnGuiFreeburnChallengeManager.h:173 (DWARF) --
    enum EPageState
    {
        E_PAGE_STATE_NONE        = 0,
        E_PAGE_STATE_AUTO_ROTATE = 1,
        E_PAGE_STATE_SELECT      = 2,
        E_PAGE_STATE_COUNT       = 3,
    };

    // Per-ARCI completion state for a target. Mirrors
    // BrnGameState::GameStateModuleIO::EFreeburnChallengeSuccess
    // (BrnGameStateSharedIO.h:541, DWARF). Reproduced by value here so the
    // maaeComplete[2][8] array has the correct 4-byte element width without pulling
    // the GameState-IO header graph into this GUI tracker.
    enum EFreeburnChallengeSuccess
    {
        E_FREEBURN_CHALLENGE_SUCCESS_NONE             = 0,
        E_FREEBURN_CHALLENGE_SUCCESS_NOT_IN_CHALLENGE = 1,
        E_FREEBURN_CHALLENGE_SUCCESS_CONTRIBUTING     = 2,
        E_FREEBURN_CHALLENGE_SUCCESS_DONE             = 3,
        E_FREEBURN_CHALLENGE_SUCCESS_COUNT            = 4,
    };

    static const s32 KI_MAX_TARGETS = 2; // == BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE
    static const s32 KI_MAX_ARCI    = 8; // == E_ACTIVE_RACE_CAR_INDEX_COUNT

    // ---- lifecycle (X360 out-of-line) ----
    // ⭐ [stuntrace] THE OWNER'S ENTRY POINT. BrnGui::GuiModule::Construct @0x82518028 is the
    // manager's ONE constructor call site (`FreeburnChallengeManager::Construct(gm + 309584,
    // gm + 1005376)`) and the store that follows it -- `*(gm + 1021868) = gm + 309584`, i.e.
    // GuiCache +0x406C -- is the ONLY writer of GuiCache::mpChallengeManager in the image.
    void Construct(GuiCache* lpCache);                                   // @0x82501C80

    // @0x824F3F10 -- the page auto-rotate tick. BrnGui::GuiModule::Update @0x82527A58 calls it
    // once per frame, immediately after BurnoutSkillsManager::Update and immediately before
    // the base CgsGui::GuiModule::Update that ticks the flows.
    void Update();

    // ---- reconstructed state transitions (X360 out-of-line) ----
    void StartChallenge(const GuiChallengeStartEvent* lpEvent);          // @0x82509D60
    void TriggerChallenge(const GuiChallengeTriggerResponse* lpEvent);   // @0x8250A160
    void HandleNewData(const GuiChallengeUpdateEvent* lpEvent);          // @0x824F3FC8

    // The remaining GuiModule::Update event arms (GUI 544/578/579/581/583/584).
    void StartNotActiveChallenge(const GuiChallengeNotActiveStartEvent* lpEvent);
    void FinishChallenge();
    void SelectNext();
    void HandleCompletionStatus(const GuiEventFburnChallengeEveryPlayerStatus* lpCompletionEvent);

    // GUI 578 and GUI 584: GuiModule::Update stores the state word directly (no call, no
    // assert), so these two methods are header inlines.
    void StartResults()           { meInternalState = E_INTERNAL_STATE_RESULTS; }
    void EndNotActiveChallenge()  { meInternalState = E_INTERNAL_STATE_OFF; }

    const BrnGameState::GameStateModuleIO::FburnChallengeEveryPlayerStatusData* GetCompletedChallengesData() const
    { return &mCompletedData; }

    // ---- reconstructed accessors (X360 out-of-line) ----
    // DWARF h:235 -- a header inline: RaceMainHudState::StartFreeburnChallengeTicker (0x8247A9C0) carries the
    // assert and the load itself (0x8247AA78..0x8247AAA8); the out-of-line copy is ARTIST 0x8240EC30.
    const BrnResource::ChallengeListEntry* GetCurrentChallenge() const
    {
        CGS_ASSERT_AT(meInternalState != E_INTERNAL_STATE_OFF,
            "meInternalState != E_INTERNAL_STATE_OFF",
                "..\\..\\..\\GameSource\\Gui/BrnGuiFreeburnChallengeManager.h", 235 /* ARTIST 0x8240EC58 */);

        return mpCurrentChallenge;
    }
    const BrnResource::ChallengeListEntryAction* GetCurrentAction() const;             // @0x8240EC88
    EFreeburnChallengeSuccess GetCurrentSuccessForARCI(EActiveRaceCarIndex leARCI) const;  // @0x8240ED50
    f32  GetCurrentContributionForARCI(EActiveRaceCarIndex leARCI) const;              // @0x8240EE50
    f32  GetCurrentContributionOverall() const;                                       // @0x824F4160
    BrnResource::ChallengeListEntryAction::EChallengeDataType GetCurrentTargetType() const; // @0x8240EF50

    // ADDITIVE GROW (PlayerPositionSingle::RenderValue @0x824220C4, which inlines all
    // three; DWARF decls h:148/h:152). IsRunning/IsShowingResults are the two live
    // display states the HUD value renderer draws for.
    bool IsRunning() const        { return meInternalState == E_INTERNAL_STATE_RUNNING; }
    bool IsShowingResults() const { return meInternalState == E_INTERNAL_STATE_RESULTS; }
    // RUNNING or RESULTS (inlined by HandleNewData's assert and the map-icon pass).
    bool IsStarted() const        { return IsRunning() || IsShowingResults(); }

    // DWARF h:140, header-inline (CompassComponent::ShowChallengeOnCompass @0x82428CC0 inlines
    // it as three equality tests, 2 / 3 / 4: `meInternalState in {INITIALISED, RUNNING, RESULTS}`
    // -- the manager is "active" once a challenge is initialised through until its results are
    // being shown). The chain, not a range compare, is what ARTIST has (0x82428D10..0x82428D2C).
    bool IsActive() const
    {
        return meInternalState == E_INTERNAL_STATE_INITIALISED
            || meInternalState == E_INTERNAL_STATE_RUNNING
            || meInternalState == E_INTERNAL_STATE_RESULTS;
    }

    // DWARF h:128 / h:132, header-inline: ARTIST has no out-of-line copy and tests miTargetsCount in place
    // (PlayerPositionSingleComponent::RenderValue 0x82422100, ProcessOnlineFreeburnTable 0x8243EB40).
    bool AreTargetsAvailable() const         { return miTargetsCount > 0; }
    bool AreMultipleTargetsAvailable() const { return miTargetsCount > 1 && mePageState != E_PAGE_STATE_COUNT; }   // 0x8243EA78..0x8243EA94

    // ADDITIVE GROW ([stuntrace wS2] wave, 2026-08-27). RaceMainHudState::UpdateWFInit
    // @0x82480200 and ::UpdatePermenant @0x824806E8 inline three more reads of the same
    // two words this struct already exposes as IsRunning/IsActive:
    //   `lwz r10, 4(r3) ; cmpwi r10, 1`   (@0x8248038C) -- the NOT_ACTIVE ticker arm:
    //       IsActive() -> StartFreeburnChallengeTicker, else state == 1 ->
    //       StartFreeburnChallengeNotActiveTicker.
    //   `lbz r11, 0x18(r3) ; cmplwi r11, 1` (@0x82480310) -- the host gate on the
    //       freeburn-challenge START button: shown only when this machine is the local host.
    // Neither has a standalone X360 symbol (both call sites fold the load), so both are
    // header inlines like IsRunning/IsActive above. FLAG: accessor names not DWARF-attested;
    // the MEMBERS are the DWARF meInternalState (:199) and mbIsLocalHost (:206).
    bool IsNotActive() const      { return meInternalState == E_INTERNAL_STATE_NOT_ACTIVE; }
    bool IsLocalHost() const      { return mbIsLocalHost; }


private:
    friend struct PlayerPositionTableComponent;   // the position table's inline mePageState read
    // ---- layout (DWARF order; word offsets X360-verified through miCurrentAction) ----
    GuiCache*                  mpGuiCache;             // :198  @0x00  a1[0]
    EInternalState             meInternalState;        // :199  @0x04  a1[1]
    f32                        mfTimeToNextChange;     // :200  @0x08  a1[2]
    EPageState                 mePageState;            // :201  @0x0C  a1[3]
    s32                        miCurrentTargetIndex;   // :202  @0x10  a1[4]
    const BrnResource::ChallengeListEntry* mpCurrentChallenge; // :205 @0x14 a1[5]
    bool                       mbIsLocalHost;          // :206  @0x18  a1[6]
    s32                        miTargetsCount;         // :207  @0x1C  a1[7]
    BrnResource::ChallengeListEntryAction::EChallengeDataType maeChallengeTargetTypes[KI_MAX_TARGETS]; // :208 @0x20 a1[8..9]
    EFreeburnChallengeSuccess  maaeComplete[KI_MAX_TARGETS][KI_MAX_ARCI];               // :211  @0x28  a1[10..25]
    f32                        maafIndividualTargetContributions[KI_MAX_TARGETS][KI_MAX_ARCI]; // :212 @0x68 a1[26..41]
    s32                        maiOverallTargetRemaining[KI_MAX_TARGETS];               // :213  @0xA8  a1[42..43]
    s32                        miCurrentAction;        // :214  @0xB0  a1[44]
    // DWARF :217; ARTIST Construct +0xB8, local completion bits at +0x7F0.
    BrnGameState::GameStateModuleIO::FburnChallengeEveryPlayerStatusData mCompletedData;


};

} // namespace BrnGui

#ifndef CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE
#define CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiFreeburnChallengeManager.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
// @ 0x8240EC88 — guards meInternalState != OFF; mpCurrentChallenge non-null;
// miCurrentAction < mpCurrentChallenge->GetNumActions(); then return the action.
inline const BrnResource::ChallengeListEntryAction* FreeburnChallengeManager::GetCurrentAction() const
{
    CGS_ASSERT_AT( meInternalState != E_INTERNAL_STATE_OFF,
        "meInternalState != E_INTERNAL_STATE_OFF",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 251 /* ARTIST 0x8240ECBC */);

    CGS_ASSERT_AT( mpCurrentChallenge,
        "mpCurrentChallenge", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 252 /* ARTIST 0x8240ECE4 */);
    CGS_ASSERT_AT( miCurrentAction < mpCurrentChallenge->GetNumActions(),
        "miCurrentAction < mpCurrentChallenge->GetNumActions()",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 253 /* ARTIST 0x8240ED14 */);

    return mpCurrentChallenge->GetAction( miCurrentAction );
}

// @ 0x8240ED50 (IDA "GetCu") — guards internal-state/target-index/ARCI bounds, then
// return maaeComplete[miCurrentTargetIndex][leARCI].
inline FreeburnChallengeManager::EFreeburnChallengeSuccess
FreeburnChallengeManager::GetCurrentSuccessForARCI( EActiveRaceCarIndex leARCI ) const
{
    CGS_ASSERT_AT( meInternalState != E_INTERNAL_STATE_OFF,
        "meInternalState != E_INTERNAL_STATE_OFF", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 270 );
    CGS_ASSERT_AT( miCurrentTargetIndex < miTargetsCount,
        "miCurrentTargetIndex < miTargetsCount", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 271 );
    CGS_ASSERT_AT( miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE,
        "miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 272 );
    CGS_ASSERT_AT( leARCI >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leARCI >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 273 );
    CGS_ASSERT_AT( leARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 274 );
    return maaeComplete[ miCurrentTargetIndex ][ leARCI ];
}

// @ 0x8240EE50 — guards internal-state/target-index/ARCI bounds, then return
// maafIndividualTargetContributions[miCurrentTargetIndex][leARCI].
inline f32 FreeburnChallengeManager::GetCurrentContributionForARCI( EActiveRaceCarIndex leARCI ) const
{
    CGS_ASSERT_AT( meInternalState != E_INTERNAL_STATE_OFF,
        "meInternalState != E_INTERNAL_STATE_OFF",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 291 /* ARTIST 0x8240EE80 */);

    CGS_ASSERT_AT( miCurrentTargetIndex < miTargetsCount,
        "miCurrentTargetIndex < miTargetsCount",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 292 /* ARTIST 0x8240EEAC */);

    CGS_ASSERT_AT( miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE,
        "miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 293 /* ARTIST 0x8240EED4 */);

    CGS_ASSERT_AT( leARCI >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leARCI >= E_ACTIVE_RACE_CAR_INDEX_0",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 294 /* ARTIST 0x8240EEF8 */);

    CGS_ASSERT_AT( leARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 295 /* ARTIST 0x8240EF1C */);

    return maafIndividualTargetContributions[ miCurrentTargetIndex ][ leARCI ];
}

// @ 0x8240EF50 (IDA "GetCur") — guards internal-state/target-index, then return
// maeChallengeTargetTypes[miCurrentTargetIndex].
inline BrnResource::ChallengeListEntryAction::EChallengeDataType
FreeburnChallengeManager::GetCurrentTargetType() const
{
    CGS_ASSERT_AT( meInternalState != E_INTERNAL_STATE_OFF,
        "meInternalState != E_INTERNAL_STATE_OFF", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 341 );
    CGS_ASSERT_AT( miCurrentTargetIndex < miTargetsCount,
        "miCurrentTargetIndex < miTargetsCount", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 342 );
    CGS_ASSERT_AT( miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE,
        "miCurrentTargetIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE", CGS_ARTIST_BRNGUIFREEBURNCHALLENGEMANAGER_H_FILE, 343 );
    return maeChallengeTargetTypes[ miCurrentTargetIndex ];
}
}
