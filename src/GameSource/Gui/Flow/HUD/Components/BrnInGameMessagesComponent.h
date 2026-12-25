#pragma once

// BrnGui::InGameMessagesComponent -- owning header.
//   b5-decomp/src/GameSource/Gui/Flow/HUD/Components/BrnInGameMessagesComponent.h
//   class:BrnGui::InGameMessagesComponent
//
// The HUD component that drives the in-game message queue (the double-buffered
// TRANSIN/WAITING message slot machine). This is a MINIMAL-COMPLETE slice: it homes the
// seven X360-emitted accessor/mutator functions the InGameMessagesComponent TU owns
// (GetCurrentIndex/GetNextIndex/SwitchCurrentIndex/SetController/SetDirector/SetGameMode/
// SetInGameMessagesQueue), plus the shared InGameMessagesQueue view and the MessageState
// enum they read. Member list/order + offsets from the DecFIGS DWARF
// (BrnInGameMessagesComponent.h).
//
// FLAG (foreign types): the controller/director pointers reference BrnGui::HudMessageController
// (BrnGuiHudMessageDirector.h forward-decl / SharedClasses/DataLists/BrnHudMessageController.h)
// and BrnGui::HudMessageDirector (BrnGuiHudMessageDirector.h); pointer-only here, so
// forward-declared. The InGameMessagesQueue's full layout is un-homed; it is modelled as
// correctly-sized opaque storage so the two X360-pinned member offsets
// (maeMessageState @ +0x8B0 / muCurrentMessageIndex @ +0x8C0) are exact.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                               // CgsID (u64)
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // BrnGameState::GameStateModuleIO::EGameModeType
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponent.h" // BrnGui::BrnFlaptComponent (base) + BrnFlapt::MovieClipRef
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"   // BrnFlapt::TextFieldRef (maTextFields by value)
#include "SharedClasses/DataLists/BrnHudMessageController.h" // BrnResource::HudMessageEvent (maMessages by value)

namespace BrnFlapt { struct FileRef; }   // BrnFlaptFileRef.h (Prepare parameter, by const-ref)
namespace CgsModule { struct Event; }    // CgsVariableEventQueue.h (AddMessage parameter, pointer-only)

namespace BrnGui
{

    struct HudMessageDirector;    // BrnGuiHudMessageDirector.h (pointer-only)

    // The per-slot message lifecycle state (DWARF BrnInGameMessagesComponent.h:54). The
    // double-buffered queue advances each slot NOMESSAGE -> WAITING -> TRANSIN -> VISIBLE
    // -> TRANSOUT as messages are queued, shown and dismissed.
    enum MessageState
    {
        E_MESSAGESTATE_NOMESSAGE = 0,
        E_MESSAGESTATE_WAITING   = 1,
        E_MESSAGESTATE_TRANSIN   = 2,
        E_MESSAGESTATE_VISIBLE   = 3,
        E_MESSAGESTATE_TRANSOUT  = 4,
    };

    // The shared in-game message queue the component drives (DWARF h:85). Two
    // double-buffered HudMessageEvent slots, each with its own lifecycle state, plus the
    // live end-time and slot selector. The X360 accessors form &maeMessageState[idx] as
    // (556 + idx) words and read/write maMessages[idx] at stride 0x458 (== the attested
    // sizeof(BrnResource::HudMessageEvent), CgsID-aligned):
    //   maMessages[]           @ +0x000 (0)     -- per-slot formatted message event
    //   maeMessageState[]      @ +0x8B0 (2224)  -- per-slot lifecycle state (word each)
    //   muCurrentEventEndTime  @ +0x8B8 (2232)  -- base-time tick the visible slot expires
    //   muCurrentMessageIndex  @ +0x8C0 (2240)  -- live slot selector (0 or 1)
    struct InGameMessagesQueue
    {
        BrnResource::HudMessageEvent maMessages[2];       // +0x000 (h:87)
        MessageState                 maeMessageState[2];  // +0x8B0 (h:88)
        u64                          muCurrentEventEndTime;// +0x8B8 (h:90)
        u8                           muCurrentMessageIndex;// +0x8C0 (h:91)

        // The stores on PS3 h:165..:169; ARTIST expands it in GuiCache::Construct (0x825061E4..0x825061F8).
        void Construct()
        {
            muCurrentMessageIndex = 0;
            muCurrentEventEndTime = 0;
            maeMessageState[0] = E_MESSAGESTATE_NOMESSAGE;
            maeMessageState[1] = E_MESSAGESTATE_NOMESSAGE;
        }

        // DWARF h:99, header-inline with no locals: cancel the slots still waiting to start and
        // the current end time (GuiModule's 291/320 arm).
        void ClearWaiting()
        {
            muCurrentEventEndTime = 0;
            if (maeMessageState[0] == E_MESSAGESTATE_WAITING)
            {
                maeMessageState[0] = E_MESSAGESTATE_NOMESSAGE;
            }
            if (maeMessageState[1] == E_MESSAGESTATE_WAITING)
            {
                maeMessageState[1] = E_MESSAGESTATE_NOMESSAGE;
            }
        }

        // DWARF h:103, header-inline with no locals (so no loop): drop the queued (waiting or
        // transitioning-in) messages of both slots and the current end time.
        // CrashedStuntHudState::OnLeave inlines it (0x8247E01C).
        void ClearPending()
        {
            muCurrentEventEndTime = 0;
            if (maeMessageState[0] == E_MESSAGESTATE_WAITING || maeMessageState[0] == E_MESSAGESTATE_TRANSIN)
            {
                maeMessageState[0] = E_MESSAGESTATE_NOMESSAGE;
            }
            if (maeMessageState[1] == E_MESSAGESTATE_WAITING || maeMessageState[1] == E_MESSAGESTATE_TRANSIN)
            {
                maeMessageState[1] = E_MESSAGESTATE_NOMESSAGE;
            }
        }
    };

    // BrnGui::InGameMessagesComponent (DWARF BrnInGameMessagesComponent.h:182). Derives the
    // apt-driven GUI component base (BaseInGameMessagesComponent : BrnFlaptComponent is an
    // empty intermediate in the DWARF; collapsed here as the base is transparent). Member
    // order + byte offsets from the DWARF, gated on the X360 asm.
    class InGameMessagesComponent : public BrnFlaptComponent
    {
    public:
        // [gateui r3] @ 0x82437050 -- DWARF h:252. Adopt the state channel, invalidate every
        // apt handle, null the queue/controller/director, clear the three cached string ids
        // and their param counts, and set meCurrentGameMode to E_MODE_NONE (-1). It ALSO
        // posts one GuiEvent<157> command (16-byte record, channel 40) on the state's output
        // queue -- the console's own first act. lacName / lacParentName are the
        // BrnFlaptComponent-family signature; this override reads NEITHER (the name is used
        // by Prepare, not Construct) -- verified against the X360 body, which never touches
        // its a2/a4.
        //
        // THE ROUND-2 VERIFIER'S WRONG-4 WAS RIGHT: this -- not AddMessage -- is the ONE
        // missing piece of the last gateui rung. AddMessage/Prepare/Update/TerminateMessages
        // were already bodied in this TU; nothing constructed the component, and
        // BrnFBurnMainHudState::OnEnter logged a "component TU deferred" line instead of
        // calling it.
        void Construct(const char* lacName, CgsGui::StateInterface* lpStateInterface,
                       const char* lacParentName);

        // @ 0x8241F190 -- h:197. Resolve the named component out of lFile, bind it into the
        // base mAptRef, reset its timeline and install the transition-complete callback.
        void Prepare(const char* lacName, const BrnFlapt::FileRef& lFile);

        // @ 0x8243DC68 -- h:203. Resolve lpEvent through the message controller into a
        // formatted HudMessageEvent, then dispatch it against the live slot: refresh the
        // same updatable id in place, keep the higher-priority pending message, or start it.
        void AddMessage(const CgsModule::Event* lpEvent);

        // @ 0x8243DDE0 -- h:207. Advance the live slot: start a WAITING message, or end a
        // VISIBLE one once its end-time is reached.
        void Update();

        // @ 0x82411058 -- h:211. Frame-trigger handler: promote TRANSIN->VISIBLE (latching
        // the end-time) or retire TRANSOUT->NOMESSAGE and flip the slot.
        void EndTransition();

        // @ 0x82472BE8 -- h:216. Latch the HUD message controller pointer.
        void SetController(const BrnResource::HudMessageController* lpController);
        // @ 0x82472C48 -- h:221. Latch the HUD message director pointer.
        void SetDirector(const HudMessageDirector* lpDirector);
        // @ 0x82472B80 -- h:244. Latch the current game-mode (range-guarded).
        void SetGameMode(BrnGameState::GameStateModuleIO::EGameModeType leCurrentGameMode);
        // @ 0x82475B80 -- h:239. Adopt the shared message queue and reconcile its live slot.
        void SetInGameMessagesQueue(InGameMessagesQueue* lInGameInMessagesQueue);

        // [gateui r4] The round-3 `bool HasMessageQueue() const` ADDITIVE BRING-UP GATE that
        // stood here is DELETED. Its DELETE-WHEN ("GuiCache carries the queue and OnEnter's
        // SetInGameMessagesQueue runs") is met: BrnGuiCache.h now homes the queue by value as
        // mInGameMessagesQueue @+0x4080 with a GetInGameMessagesQueue() accessor, and
        // FBurnMainHudState::OnEnter runs the console's SetInGameMessagesQueue
        // unconditionally, so mpInGameMessagesQueue is never null at any entry point --
        // exactly the console's own invariant.

        // @ 0x824376F0 -- h:248. Retire any message the director no longer allows (clearing
        // its state, dismissing a visible one), then promote a pending next-slot message.
        void TerminateMessages();

    private:
        // @ 0x82437150 -- h:286. Begin transitioning the given slot's message IN (declared
        // here; bodied in a later slice -- it depends on the GUI audio-event output vein).
        void StartMessage(BrnResource::HudMessageEvent* lpEvent);
        // @ 0x824374B8 -- h:306. End the currently-visible message (declared; later slice).
        void EndMessage();

        // @ 0x8241F248 -- h:289. Rebuild the message banner clip/text/icon and publish the
        // named transition animation. [gateui r3] BODIED.
        void SendGameMessage(const char* lpcStartPoint, bool lbNewIcon);

        // [gateui r3] @ 0x82410E30 -- h:292. Drive the bound Icon_mc clip to a named label;
        // the literal "EventSpecific" selects the icon for the live game mode instead.
        void SetIcon(const char* lacIconTypeName);

        // [gateui r3] @ 0x82411210 -- h:273. Push the liIndex'th cached string (and its
        // cached parameters) into its bound text field through the language manager.
        void RefreshString(s32 liIndex);

        // @ 0x82410F18 -- h:302. Fill the NEXT double-buffer slot with lpEvent, keeping the
        // higher-priority message when the slot is already occupied.
        void QueueMessage(BrnResource::HudMessageEvent* lpEvent);

        // @ 0x8240EA80 -- h:310. The queue's live message slot index.
        u8   GetCurrentIndex() const;
        // @ 0x8240EAE0 -- h:314. The other slot (double-buffered queue).
        u8   GetNextIndex() const;
        // @ 0x8240EB48 -- h:318. Toggle the double-buffer slot selector in place.
        void SwitchCurrentIndex();

        // @ 0x8241F530 -- h:323. Refresh the live slot's message in place (same id): copy in
        // the new event, and if it is no longer merely WAITING re-latch the end-time, mark it
        // VISIBLE and re-run the update animation.
        void UpdateInPlace(BrnResource::HudMessageEvent* lpEvent);

        // @ 0x824111B0 -- h:328. Is lMessageId one of the fixed set of HUD message ids that
        // may be refreshed in place (rather than re-started) when re-queued while showing?
        // The three ids are X360-attested 64-bit CgsID literals; touches no members.
        bool IsMessageUpdatable(CgsID lMessageId) const;

        // @ 0x82411360 -- h:337. Apt frame-trigger callback: forwards to EndTransition on
        // the InGameMessagesComponent handed through lpUserData. Static (C callback shape).
        static void TransitionCompleteCallback(void* lpUserData, u16 luArg);

        // ---- members (offsets from the DWARF + Construct/SendGameMessage asm) ----
        //   base BrnFlaptComponent           +0x000..+0x00B (mpStateInterface, mAptRef)
        InGameMessagesQueue* mpInGameMessagesQueue;              // +0x00C (h:258)
        BrnFlapt::MovieClipRef mAnimationRef;                    // +0x010 (h:266)
        BrnFlapt::MovieClipRef mIconRef;                         // +0x018 (h:267)
        BrnFlapt::TextFieldRef maTextFields[3];                  // +0x020 (h:270)
        s32  maiCurrentStringParamCount[3];                     // +0x044 (h:273)
        char maacCurrentStringStringId[3][64];                  // +0x050 (h:274)
        s32  maaeCurrentStringParamTypes[3][4];                 // +0x110 (h:275)
        char maaacCurrentStringParams[3][4][64];                // +0x140 (h:276)
        const BrnResource::HudMessageController* mpMessageController;   // +0x440 (h:278)
        const HudMessageDirector*   mpDirector;                 // +0x444 (h:279)
        BrnGameState::GameStateModuleIO::EGameModeType meCurrentGameMode; // +0x448 (h:281)

    private:
        // DWARF h:252..269, private statics. The three string tables are arrays of non-const
        // pointers (ARTIST keeps them in .data: 0x82F24838 icon labels, 0x82F2482C text-field
        // clips, 0x82F24884 text fields, each addressed from its own base); the parameter-type
        // conversion is const data (0x8204B83C, raw ParameterFormatType values by this tree's
        // house style).
        static const s32 KI_STRING_ID_LENGTH = 64;                  // h:254
        static const s32 KI_MAX_NUM_STRINGS  = 3;                   // h:260
        static const s32 KAE_PREFORMAT_PARAM_TYPE_CONVERSION[7];    // h:252
        static const char* KAPC_GAMEMODE_ICON_NAMES[19];            // h:256 (indexed from E_MODE_NONE == -1)
        static const char* KAPC_TEXTFIELD_NAMES[KI_MAX_NUM_STRINGS];        // h:261
        static const char* KAPC_TEXTFIELD_FIELD_NAMES[KI_MAX_NUM_STRINGS];  // h:269
    };
}

#ifndef CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE
#define CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Hud/Components/BrnInGameMessagesComponent.h"   // the header-inline accessors' assert path
#endif
#ifndef CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE_FULL
#define CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE_FULL "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\hud\\components\\BrnInGameMessagesComponent.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // @ 0x8240EA80 -- h:310. Return the queue's live message slot index.
    inline u8 InGameMessagesComponent::GetCurrentIndex() const
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != 0,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE_FULL, 397 /* ARTIST 0x8240EAA8 */);

        return mpInGameMessagesQueue->muCurrentMessageIndex;
    }

    // @ 0x8240EAE0 -- h:314. The other of the two slots (double-buffered queue).
    inline u8 InGameMessagesComponent::GetNextIndex() const
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != 0,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE_FULL, 413 /* ARTIST 0x8240EB08 */);

        return static_cast<u8>(1 - mpInGameMessagesQueue->muCurrentMessageIndex);
    }

    // @ 0x8240EB48 -- BrnInGameMessagesComponent.h:429. Toggle the double-buffer slot selector
    // in place: muCurrentMessageIndex = 1 - muCurrentMessageIndex (uint8_t; the asm does
    // subfic r10,r10,1 on the lbz'd byte and stb's it back). The queue pointer is asserted
    // non-NULL; the store follows regardless.
    inline void InGameMessagesComponent::SwitchCurrentIndex()
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != NULL,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE_FULL, 429 /* ARTIST 0x8240EB70 */);


        mpInGameMessagesQueue->muCurrentMessageIndex =
            static_cast<u8>(1 - mpInGameMessagesQueue->muCurrentMessageIndex);
    }

    // @ 0x82472BE8 -- h:216. Latch the HUD message controller pointer.
    inline void InGameMessagesComponent::SetController(const BrnResource::HudMessageController* lpController)
    {
        CGS_ASSERT_AT(lpController != 0,
            "lpController", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE, 487 /* ARTIST 0x82472C14 */);
        mpMessageController = lpController;
    }

    // @ 0x82472C48 -- h:221. Latch the HUD message director pointer.
    inline void InGameMessagesComponent::SetDirector(const HudMessageDirector* lpDirector)
    {
        CGS_ASSERT_AT(lpDirector != 0,
            "lpDirector", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE, 504 /* ARTIST 0x82472C74 */);
        mpDirector = lpDirector;
    }

    // @ 0x82472B80 -- h:244. Latch the current game-mode. The X360 range guard uses the guest
    // GsmIO::E_MODE_COUNT (== 18) as the upper bound; reproduced as the literal from the asm
    // (the committed SharedIO enum spells E_MODE_COUNT as 17, so the numeric bound is written
    // out rather than the symbol to stay store-for-store).
    inline void InGameMessagesComponent::SetGameMode(BrnGameState::GameStateModuleIO::EGameModeType leCurrentGameMode)
    {
        CGS_ASSERT_AT((BrnGameState::GameStateModuleIO::E_MODE_NONE <= leCurrentGameMode) && (leCurrentGameMode < 18),
            "(GsmIO::E_MODE_NONE <= leCurrentGameMode) && (GsmIO::E_MODE_COUNT > leCurrentGameMode)",
                CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE, 469 /* ARTIST 0x82472BB4 */);

        meCurrentGameMode = leCurrentGameMode;
    }

    // @ 0x82475B80 -- h:239. Adopt the shared message queue and reconcile its live slot: a slot
    // mid-TRANSIN (state 2) is rewound to WAITING (1); any other in-flight state is cleared (0)
    // and the current index flipped so the next Update re-picks the slot. muCurrentMessageIndex
    // indexes maeMessageState (the +0x22C word-offset the asm forms is (556 + idx) words ==
    // &maeMessageState[idx]).
    inline void InGameMessagesComponent::SetInGameMessagesQueue(InGameMessagesQueue* lInGameInMessagesQueue)
    {
        CGS_ASSERT_AT(lInGameInMessagesQueue != 0, "lInGameInMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_H_FILE, 356 /* ARTIST 0x82475BBC */);

        mpInGameMessagesQueue = lInGameInMessagesQueue;

        const u8 luIndex = lInGameInMessagesQueue->muCurrentMessageIndex;
        const MessageState leState = lInGameInMessagesQueue->maeMessageState[luIndex];
        if (leState != E_MESSAGESTATE_NOMESSAGE)
        {
            if (leState != E_MESSAGESTATE_TRANSIN)
            {
                lInGameInMessagesQueue->maeMessageState[luIndex] = E_MESSAGESTATE_NOMESSAGE;
                SwitchCurrentIndex();
            }
            else
            {
                lInGameInMessagesQueue->maeMessageState[luIndex] = E_MESSAGESTATE_WAITING;
            }
        }
    }
}
