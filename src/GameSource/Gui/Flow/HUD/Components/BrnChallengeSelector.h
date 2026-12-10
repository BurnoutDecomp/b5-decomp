#pragma once

// BrnChallengeSelector.h
// Home of BrnGui::ChallengeSelector -- the in-race HUD component that lets the player
// scroll through the freeburn challenges currently available to the party, showing each
// challenge's localised description/title in an embedded text field and posting a
// "select challenge" GUI event when one is chosen. Derives from CgsGui::GuiComponent
// (the apt-view-state / output-event plumbing). Layout + method set from the DecFIGS
// DWARF (GameSource/Gui/Flow/Hud/Components/BrnChallengeSelector.h), X360-attested per
// the ledger.
//
// LAYOUT (X360 authoritative; offsets are the store/load displacements in Construct and
// the accessors, guest 32-bit byte offsets -- the PC gate compiles 64-bit so members are
// reached BY NAME):
//   +0x88   mpStateInterface  -- base GuiComponent member (a1[34])
//   +0x8C   mTextfield        -- BrnGui::TextField, sizeof 0x128 (embedded by value)
//   +0x1B4  mau16AvailableChallengeIndexToChallengeIndexMapping[2000]  (u16; @436)
//   +0x1154 miAvailableChallenges                                       (@4436)
//   +0x1158 miCurrentAvailableChallengeIndex                            (@4440)
//   +0x115C mpChallengeList                                             (@4444)
//   +0x1160 mpGuiCache                                                  (@4448)
//   +0x1164 mbIsHost                                                    (@4452)
//   +0x1165 mbVisible                                                   (@4453)

#include "types.hpp"
#include "BrnCommonTypes.h"                                          // CgsID (typedef u64)
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT (the inlined SetGuiCachePointer leaf)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"  // CgsGui::GuiComponent base
#include "GameSource/Gui/BrnGuiTextField.h"                          // BrnGui::TextField (by value)
#define CGS_ARTIST_FILE_BRNCHALLENGESELECTOR_H "..\\..\\..\\GameSource\\Gui/Flow/hud/Components/BrnChallengeSelector.h"

namespace CgsGui { struct StateInterface; struct GuiEventControllerInputPressed; }
namespace BrnResource { class ChallengeList; struct ChallengeListEntry; }

namespace BrnGui
{
    class GuiCache;

    struct ChallengeSelector : public CgsGui::GuiComponent
    {
        // @ 0x824158F0 -- base Construct, then construct the embedded "Text_mc" field and
        // clear the challenge/index/pointer/flag members.
        void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                       const char* lpacParentName) ;

        // ---- ledger TU `class:BrnGui::ChallengeSelector`, but DEFINED in this TU's
        //      BrnChallengeSelector.cpp (do not add second definitions) ----
        void Show();   // @ 0x82410AA8
        void Hide();   // @ 0x82436F70

        // Header-inline in the original; no out-of-line symbol exists.
        // RaceMainHudState::UpdateRunning's hide arms fold it to a byte load of mbVisible.
        bool IsVisible() { return mbVisible; }

        // ---- declared-only ----
        void HandleControllerInput(const CgsGui::GuiEventControllerInputPressed* lpEvent);

        // ADDITIVE GROW ([stuntrace F2] wave, 2026-08-27) -- the two DWARF-declared
        // one-line setters (BrnChallengeSelector.h:249 / :275). NEITHER has a symbol in
        // scratch/func_index.tsv: the X360 compiler INLINED both at every call site, so
        // the earlier "reconstructed in its own TU" note was optimistic -- there is
        // nothing to reconstruct out-of-line and a bare declaration would be an
        // unresolved external. Bodied here from their one attested call site each,
        // RaceMainHudState::UpdateWFInit @0x82480200:
        //     0x82480338  stw r3, 0x78FC(r31)   ; == mChallengeSelectorComponent(+0x67A0)
        //                                       ;    + 0x115C == mpChallengeList
        //     0x82480650  addi r30, r11, aLpguicache         ; "lpGuiCache",
        //     0x824806B4  li   r5, 0x115                     ;  BrnChallengeSelector.h:277
        //     0x824806C8  stw  r29, 0x7900(r31)  ; == +0x67A0 + 0x1160 == mpGuiCache
        // -- i.e. the "lpGuiCache" assert belongs to THIS leaf (its cited line 277 is
        // this header's, not the state's), and it is non-gating on console: the store
        // follows unconditionally. SetChallengeList carries no assert at all.
        void SetChallengeList(const BrnResource::ChallengeList* lpChallengeList)
        {
            mpChallengeList = lpChallengeList;
        }

        void SetGuiCachePointer(GuiCache* lpGuiCache)
        {
            CGS_ASSERT_AT(lpGuiCache != 0, "lpGuiCache", CGS_ARTIST_FILE_BRNCHALLENGESELECTOR_H, 277);   // BrnChallengeSelector.h:277
            mpGuiCache = lpGuiCache;
        }

        // ---- this TU's ledger functions ----
        // @ 0x82440138 -- resolve a challenge id to its available slot and select it
        // (showing the selector first when hidden).  Body: BrnChallengeSelector.cpp
        void SelectAvailableChallengeByID(CgsID lID, bool lbSelect);
        // @ 0x82439BA0 -- select the available challenge at the given slot: publish the
        // parameterised description/title text and (when lbSelect) post the
        // GuiChallengeSelectedEvent (selector action 2).
        // Body: BrnChallengeSelector_wL_01.cpp (part-file of the same TU) -- NOT
        // BrnChallengeSelector.cpp, whose old BLOCKED banner for it is retained only as a
        // do-not-redefine marker.
        void SelectAvailableChallenge(s32 liAvailableChallengeIndex, bool lbSelect);

        // ---- reconstructed in this TU ----
        // @ 0x8242C270 -- rebuild the available-challenge mapping table for the given party
        // player count; returns the new available-challenge count.
        s32 SetAvailableChallenges(s32 liNumPlayers);

        // @ 0x824159E0 -- current number of available challenges.
        s32 GetAvailableChallengeCount();

        // @ 0x824159E8 -- respond to an apt component-load notification: re-push the text
        // field's stored text, or publish the host/client transition-in view-state.
        void HandleLoadNotification(const char* lpacName);

    private:
        // @ 0x82415960 -- map an available-challenge slot index to its full challenge-list
        // index (via the mapping table); range-guarded.
        s32 GetChallengeIndex(s32 liAvailableChallengeIndex);

        // declared-only (own TU)
        const BrnResource::ChallengeListEntry* GetAvailableChallengeData(s32 liAvailableChallengeIndex);

        // ---- layout (DWARF offsets; see header banner) ----
        static const s32 KI_MAX_PROFILE_CHALLENGES = 2000;   // mapping-table capacity

        BrnGui::TextField                mTextfield;                                                     // +0x8C
        u16                              mau16AvailableChallengeIndexToChallengeIndexMapping[KI_MAX_PROFILE_CHALLENGES]; // +0x1B4
        s32                              miAvailableChallenges;             // +0x1154
        s32                              miCurrentAvailableChallengeIndex;  // +0x1158
        const BrnResource::ChallengeList* mpChallengeList;                  // +0x115C
        GuiCache*                        mpGuiCache;                        // +0x1160
        bool                             mbIsHost;                          // +0x1164
        bool                             mbVisible;                         // +0x1165

        static const char KAC_TEXT_FIELD_NAME[8];   // "Text_mc"
    };
}

#undef CGS_ARTIST_FILE_BRNCHALLENGESELECTOR_H
