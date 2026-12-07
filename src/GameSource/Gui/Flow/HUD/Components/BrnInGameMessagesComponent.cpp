#include "GameSource/Gui/Flow/HUD/Components/BrnInGameMessagesComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnInGameMessagesComponent.cpp"
// The header-inline asserts (GetCurrentIndex / GetNextIndex / SwitchCurrentIndex, and every site that
// inlines them) carry the header's own path; SetController / SetDirector / SetGameMode /
// SetInGameMessagesQueue another spelling of it.
#define CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\hud\\components\\BrnInGameMessagesComponent.h"
#define CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER "..\\..\\..\\GameSource\\Gui/Flow/Hud/Components/BrnInGameMessagesComponent.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"            // CgsIDUnCompress (StartMessage's log line)
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"       // CgsGui::GuiEvent<N> (Construct's post)
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"         // BrnFlapt::FileRef::FindComponent (Prepare)
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h" // BrnFlapt::MovieClipInstance::ResetTimeline
#include "GameSource/Gui/BrnGuiHudMessageDirector.h"      // BrnGui::HudMessageDirector::IsMessageAllowed (TerminateMessages)
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                     // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface::GetAccessPointers
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"            // CgsSystem::GetSystemTimerBaseTime / Frequency
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"          // BrnReplays::GuiModuleStaticLayout
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"   // BrnGui::GuiAudioEvent (StartMessage / EndMessage)
#include <xtl.h>
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy (XMemCpy)

// BrnGui::InGameMessagesComponent -- the HUD in-game message queue driver, reconstructed from
// BURNOUT_X360_ARTIST.XEX: the double-buffered slot accessors (GetCurrentIndex / GetNextIndex /
// SwitchCurrentIndex), the controller / director / game-mode latches, the queue adopt-and-reconcile
// (SetInGameMessagesQueue) and the message state machine (Add / Queue / Start / Update / End).

namespace BrnGui
{
namespace
{
    // Index offset of KAPC_GAMEMODE_ICON_NAMES: SetIcon indexes it with meCurrentGameMode + 1
    // (E_MODE_NONE == -1, ARTIST 0x82410EE4 `addi r11, r11, 0x4838` / 0x82410EEC `addi r11, r11, 4`).
    const s32 KI_GAME_MODE_ICON_BIAS = 1;

    // The localised-string id TYPE the component looks its strings up with (the X360 passes
    // the literal 9 at every SetLocalisedText call site in RefreshString).
    const s32 KI_STRING_ID_TYPE = 9;

    // The two bounds SetIcon's game-mode guard tests, spelled as the console does
    // (GsmIO::E_MODE_NONE == -1, GsmIO::E_MODE_COUNT == 18).
    const s32 KI_GAME_MODE_NONE  = -1;
    const s32 KI_GAME_MODE_COUNT = 18;
}

    // The text-field clips SendGameMessage hides and the field names inside each clip's parent
    // (ARTIST 0x82F2482C / 0x82F24884, .data: non-const pointers).
    const char* InGameMessagesComponent::KAPC_TEXTFIELD_NAMES[KI_MAX_NUM_STRINGS] =
    {
        "String1_mc", "String2_mc", "String3_mc",
    };

    const char* InGameMessagesComponent::KAPC_TEXTFIELD_FIELD_NAMES[KI_MAX_NUM_STRINGS] =
    {
        "String1_txt", "String2_txt", "String3_txt",
    };

    // The icon label per game mode, from E_MODE_NONE (-1): ARTIST 0x82F24838 (.data).
    const char* InGameMessagesComponent::KAPC_GAMEMODE_ICON_NAMES[19] =
    {
        /* -1 E_MODE_NONE */ "PosMessIcon",
        /*  0 */ "RaceIcon",       /*  1 */ "invisible",     /*  2 */ "PosMessIcon",
        /*  3 */ "RoadRageIcon",   /*  4 */ "invisible",     /*  5 */ "BurningRouteIcon",
        /*  6 */ "invisible",      /*  7 */ "StuntIcon",     /*  8 */ "MarkedManIcon",
        /*  9 */ "invisible",      /* 10 */ "RaceIcon",      /* 11 */ "RoadRageIcon",
        /* 12 */ "StuntIcon",      /* 13 */ "invisible",     /* 14 */ "StuntIcon",
        /* 15 */ "PosMessIcon",    /* 16 */ "PosMessIcon",   /* 17 */ "StuntIcon",
    };

    // The message-parameter type -> the language manager's ParameterFormatType, one entry per
    // CgsGui::HudMessageParamTypes (UNUSED / STRING / INT / FLOAT / MONEY / TIME / STRINGID):
    // ARTIST 0x8204B83C (.rdata).
    const s32 InGameMessagesComponent::KAE_PREFORMAT_PARAM_TYPE_CONVERSION[7] = { 0, 0, 11, 11, 14, 6, 9 };

    // @ 0x8240EA80 -- h:310. Return the queue's live message slot index.
    u8 InGameMessagesComponent::GetCurrentIndex() const
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != 0,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE, 397 /* ARTIST 0x8240EAA8 */);

        return mpInGameMessagesQueue->muCurrentMessageIndex;
    }

    // @ 0x8240EAE0 -- h:314. The other of the two slots (double-buffered queue).
    u8 InGameMessagesComponent::GetNextIndex() const
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != 0,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE, 413 /* ARTIST 0x8240EB08 */);

        return static_cast<u8>(1 - mpInGameMessagesQueue->muCurrentMessageIndex);
    }

    // @ 0x8240EB48 -- BrnInGameMessagesComponent.h:429. Toggle the double-buffer slot selector
    // in place: muCurrentMessageIndex = 1 - muCurrentMessageIndex (uint8_t; the asm does
    // subfic r10,r10,1 on the lbz'd byte and stb's it back). The queue pointer is asserted
    // non-NULL; the store follows regardless.
    void InGameMessagesComponent::SwitchCurrentIndex()
    {
        CGS_ASSERT_AT(mpInGameMessagesQueue != NULL,
            "mpInGameMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE, 429 /* ARTIST 0x8240EB70 */);


        mpInGameMessagesQueue->muCurrentMessageIndex =
            static_cast<u8>(1 - mpInGameMessagesQueue->muCurrentMessageIndex);
    }

    // @ 0x82472BE8 -- h:216. Latch the HUD message controller pointer.
    void InGameMessagesComponent::SetController(const BrnResource::HudMessageController* lpController)
    {
        CGS_ASSERT_AT(lpController != 0,
            "lpController", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER, 487 /* ARTIST 0x82472C14 */);
        mpMessageController = lpController;
    }

    // @ 0x82472C48 -- h:221. Latch the HUD message director pointer.
    void InGameMessagesComponent::SetDirector(const HudMessageDirector* lpDirector)
    {
        CGS_ASSERT_AT(lpDirector != 0,
            "lpDirector", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER, 504 /* ARTIST 0x82472C74 */);
        mpDirector = lpDirector;
    }

    // @ 0x82472B80 -- h:244. Latch the current game-mode. The X360 range guard uses the guest
    // GsmIO::E_MODE_COUNT (== 18) as the upper bound; reproduced as the literal from the asm
    // (the committed SharedIO enum spells E_MODE_COUNT as 17, so the numeric bound is written
    // out rather than the symbol to stay store-for-store).
    void InGameMessagesComponent::SetGameMode(BrnGameState::GameStateModuleIO::EGameModeType leCurrentGameMode)
    {
        CGS_ASSERT_AT((BrnGameState::GameStateModuleIO::E_MODE_NONE <= leCurrentGameMode) && (leCurrentGameMode < 18),
            "(GsmIO::E_MODE_NONE <= leCurrentGameMode) && (GsmIO::E_MODE_COUNT > leCurrentGameMode)",
                CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER, 469 /* ARTIST 0x82472BB4 */);

        meCurrentGameMode = leCurrentGameMode;
    }

    // @ 0x82475B80 -- h:239. Adopt the shared message queue and reconcile its live slot: a slot
    // mid-TRANSIN (state 2) is rewound to WAITING (1); any other in-flight state is cleared (0)
    // and the current index flipped so the next Update re-picks the slot. muCurrentMessageIndex
    // indexes maeMessageState (the +0x22C word-offset the asm forms is (556 + idx) words ==
    // &maeMessageState[idx]).
    void InGameMessagesComponent::SetInGameMessagesQueue(InGameMessagesQueue* lInGameInMessagesQueue)
    {
        CGS_ASSERT_AT(lInGameInMessagesQueue != 0, "lInGameInMessagesQueue != NULL", CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER, 356 /* ARTIST 0x82475BBC */);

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

    // @ 0x824111B0 -- h:328. The fixed set of HUD message ids that may be refreshed in place
    // (rather than re-started) when the same id is re-queued while already showing. The X360
    // builds each 64-bit CgsID literal with lis/ori + insrdi and compares with cmpld against
    // the arg; reproduced as the full 64-bit hashes. Touches no members.
    bool InGameMessagesComponent::IsMessageUpdatable(CgsID lMessageId) const
    {
        // One condition, two returns (ARTIST: the three compares branch to a shared li r3,1).
        if (lMessageId == 0xB9390CF6BDFC2D84ULL || lMessageId == 0xB9390CF6BDFC65B5ULL ||
            lMessageId == 0xB9390CEDADB37000ULL)
        {
            return true;
        }
        return false;
    }

    // @ 0x8241F190 -- h:197. Resolve lacName within lFile, bind the located component's
    // MovieClipRef into the base mAptRef, rewind its timeline, and install the
    // transition-complete frame-trigger callback (passing `this` as the user data).
    void InGameMessagesComponent::Prepare(const char* lacName, const BrnFlapt::FileRef& lFile)
    {
        // DWARF: the inlined base BrnFlaptComponent::Prepare (asserts on BrnGuiFlaptComponent.h:133
        // and BrnFlaptMovieClipRef.h:272, ARTIST 0x8241F1B8/0x8241F208).
        BrnFlaptComponent::Prepare(lacName, lFile, NULL);

        mAptRef.SetFrameTriggerCallback(
            reinterpret_cast<void*>(&InGameMessagesComponent::TransitionCompleteCallback), this);
    }

    // @ 0x8243DDE0 -- h:207. Drive the live slot each frame: a WAITING message is started;
    // a VISIBLE one is ended once the current base time reaches its latched end-time.
    void InGameMessagesComponent::Update()
    {
        switch (mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()])
        {
        case E_MESSAGESTATE_WAITING:
            StartMessage(&mpInGameMessagesQueue->maMessages[GetCurrentIndex()]);
            break;

        case E_MESSAGESTATE_VISIBLE:
            if (CgsSystem::GetSystemTimerBaseTime() >= mpInGameMessagesQueue->muCurrentEventEndTime)
                EndMessage();
            break;

        default:
            break;
        }
    }

    // @ 0x82411058 -- h:211. Apt frame-trigger: a TRANSIN slot is latched VISIBLE with its
    // end-time computed from the message duration (base time + duration * timer frequency);
    // a TRANSOUT slot is cleared to NOMESSAGE and the double buffer flipped.
    void InGameMessagesComponent::EndTransition()
    {
        switch (mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()])
        {
        case E_MESSAGESTATE_TRANSIN:
        {
            const f32 lfTimeToAdd =   // DWARF cpp:558
                static_cast<f32>(static_cast<f64>(CgsSystem::GetSystemTimerFrequency())) *
                mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mfDuration;
            mpInGameMessagesQueue->muCurrentEventEndTime =
                CgsSystem::GetSystemTimerBaseTime() + static_cast<s64>(lfTimeToAdd);
            mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] = E_MESSAGESTATE_VISIBLE;
            break;
        }

        case E_MESSAGESTATE_TRANSOUT:
            mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] = E_MESSAGESTATE_NOMESSAGE;
            SwitchCurrentIndex();
            break;

        default:
            break;
        }
    }

    // @ 0x82410F18 -- h:302. Fill the NEXT double-buffer slot with lpEvent. If the slot is
    // free (NOMESSAGE) the event is copied in and marked WAITING; if it already holds a
    // WAITING message the incoming one only replaces it when it is higher priority.
    void InGameMessagesComponent::QueueMessage(BrnResource::HudMessageEvent* lpEvent)
    {
        const u8 liNextIndex = GetNextIndex();   // DWARF cpp:472

        CGS_ASSERT_STREAM_AT(mpInGameMessagesQueue->maeMessageState[liNextIndex] == E_MESSAGESTATE_NOMESSAGE ||
                                 mpInGameMessagesQueue->maeMessageState[liNextIndex] == E_MESSAGESTATE_WAITING,
                             "Invalid state for filling out the next message", CGS_ARTIST_FILE, 482);   // cpp:482

        if (mpInGameMessagesQueue->maeMessageState[liNextIndex] == E_MESSAGESTATE_NOMESSAGE)
        {
            XMemCpy(&mpInGameMessagesQueue->maMessages[liNextIndex], lpEvent,
                    sizeof(BrnResource::HudMessageEvent));
            mpInGameMessagesQueue->maeMessageState[liNextIndex] = E_MESSAGESTATE_WAITING;
        }
        else if (lpEvent->miPriority > mpInGameMessagesQueue->maMessages[liNextIndex].miPriority)
        {
            XMemCpy(&mpInGameMessagesQueue->maMessages[liNextIndex], lpEvent,
                    sizeof(BrnResource::HudMessageEvent));
        }
    }

    // @ 0x82411360 -- h:337. Apt frame-trigger callback shape (void*, u16). Forwards to
    // EndTransition on the InGameMessagesComponent supplied through lpUserData; luArg is
    // the trigger frame id, unused here.
    void InGameMessagesComponent::TransitionCompleteCallback(void* lpUserData, u16 /*luArg*/)
    {
        CGS_ASSERT_AT(lpUserData != NULL,
            "lpUserData",
                CGS_ARTIST_FILE, 789 /* ARTIST 0x82411384 */);

        static_cast<InGameMessagesComponent*>(lpUserData)->EndTransition();
    }

    // @ 0x8243DC68 -- h:203. Ask the message controller to format lpEvent into a live
    // HudMessageEvent, then dispatch it against the current slot: an already-showing entry
    // whose id matches and is updatable is refreshed in place; otherwise the incoming
    // message replaces a lower-priority pending one (kept via QueueMessage) or, when it wins
    // (or the slot is free), starts immediately. The X360 reads the incoming event's
    // miForceRemoveThreshold (+0xC) against the slot's miPriority (+8) for the keep/start
    // decision; reproduced verbatim.
    void InGameMessagesComponent::AddMessage(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != NULL, "Invalid event passed in", CGS_ARTIST_FILE, 186);   // cpp:186

        const GuiHudMessage* lpInHudMessage = reinterpret_cast<const GuiHudMessage*>(lpEvent);   // DWARF cpp:190
        BrnResource::HudMessageEvent lMessageEvent;                                              // DWARF cpp:192
        if (mpMessageController != NULL && mpMessageController->GetMessage(lpInHudMessage, &lMessageEvent))
        {
            if (mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] == E_MESSAGESTATE_NOMESSAGE)
            {
                StartMessage(&lMessageEvent);
                return;
            }
            if (lMessageEvent.mHudMessageId == mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mHudMessageId &&
                IsMessageUpdatable(lMessageEvent.mHudMessageId))
            {
                UpdateInPlace(&lMessageEvent);
                return;
            }
            if (lMessageEvent.miForceRemoveThreshold >= mpInGameMessagesQueue->maMessages[GetCurrentIndex()].miPriority)
            {
                StartMessage(&lMessageEvent);
                return;
            }
            QueueMessage(&lMessageEvent);
        }
    }

    // @ 0x8241F530 -- h:323. Refresh the live slot's message in place. The incoming event
    // must carry the same id as the slot (else the "different message type" tripwire) and the
    // slot must be occupied. Copy the new event in; if the slot is past WAITING, re-latch the
    // end-time (base time + duration * timer frequency), mark it VISIBLE and re-run the update
    // animation. Finally re-raise the GUI-module static-layout StartMessage flags.
    void InGameMessagesComponent::UpdateInPlace(BrnResource::HudMessageEvent* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->mHudMessageId ==
                                 mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mHudMessageId,
                             "Trying to update a different message type", CGS_ARTIST_FILE, 599);   // cpp:599

        CGS_ASSERT_STREAM_AT(mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] != E_MESSAGESTATE_NOMESSAGE,
                             "Invalid state to update a message in", CGS_ARTIST_FILE, 601);        // cpp:601

        if (&mpInGameMessagesQueue->maMessages[GetCurrentIndex()] != lpEvent)
            XMemCpy(&mpInGameMessagesQueue->maMessages[GetCurrentIndex()], lpEvent,
                    sizeof(BrnResource::HudMessageEvent));

        if (mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] != E_MESSAGESTATE_WAITING)
        {
            const f32 lfTimeToAdd =   // DWARF cpp:611
                static_cast<f32>(static_cast<f64>(CgsSystem::GetSystemTimerFrequency())) *
                mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mfDuration;
            mpInGameMessagesQueue->muCurrentEventEndTime =
                CgsSystem::GetSystemTimerBaseTime() + static_cast<s64>(lfTimeToAdd);

            mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] = E_MESSAGESTATE_VISIBLE;

            SendGameMessage("updateAnim", false);
        }

        mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->StartMessage();
    }

    // @ 0x824376F0 -- h:248. Retire the director-disallowed messages from each double-buffer
    // slot: if a slot holds a message the director no longer allows, dismiss a non-WAITING one
    // with an "invisible" transition and clear its state to NOMESSAGE. Then, if the live slot
    // is now empty and the other slot is WAITING, flip to it and start its message.
    void InGameMessagesComponent::TerminateMessages()
    {
        CGS_ASSERT_AT(mpDirector != NULL, "mpDirector", CGS_ARTIST_FILE, 670);

        if (mpInGameMessagesQueue->maeMessageState[0] != E_MESSAGESTATE_NOMESSAGE)
        {
            if (!mpDirector->IsMessageAllowed(mpInGameMessagesQueue->maMessages[0].mHudMessageId))
            {
                if (mpInGameMessagesQueue->maeMessageState[0] != E_MESSAGESTATE_WAITING)
                    SendGameMessage("invisible", false);
                mpInGameMessagesQueue->maeMessageState[0] = E_MESSAGESTATE_NOMESSAGE;
            }
        }

        if (mpInGameMessagesQueue->maeMessageState[1] != E_MESSAGESTATE_NOMESSAGE)
        {
            if (!mpDirector->IsMessageAllowed(mpInGameMessagesQueue->maMessages[1].mHudMessageId))
            {
                if (mpInGameMessagesQueue->maeMessageState[1] != E_MESSAGESTATE_WAITING)
                    SendGameMessage("invisible", false);
                mpInGameMessagesQueue->maeMessageState[1] = E_MESSAGESTATE_NOMESSAGE;
            }
        }

        CGS_ASSERT_AT(mpInGameMessagesQueue != NULL, "mpInGameMessagesQueue != NULL",
                      CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE, 397);
        if (mpInGameMessagesQueue->maeMessageState[mpInGameMessagesQueue->muCurrentMessageIndex] ==
            E_MESSAGESTATE_NOMESSAGE)
        {
            if (mpInGameMessagesQueue->maeMessageState[GetNextIndex()] == E_MESSAGESTATE_WAITING)
            {
                SwitchCurrentIndex();
                const u8 luIndex = GetCurrentIndex();
                StartMessage(&mpInGameMessagesQueue->maMessages[luIndex]);
            }
        }
    }

    // ====================================================================================
    // [gateui r3] The five bodies this TU was missing. Until they landed the whole TU was
    // unmountable (five LNK2019s reachable from Update / AddMessage / TerminateMessages),
    // which is why BrnFBurnMainHudState::OnEnter could only log "InGameMessagesComponent --
    // component TU deferred" and its RecvEvent case 154 was an empty arm.
    //
    // The four .rodata tables these bodies index were dumped from a private copy of the
    // ARTIST .i64 with headless idat (they are not in the JSON export set) -- see the table
    // block at the top of this file.
    // ====================================================================================

    // @ 0x82437050 -- h:252. Store map, in the console's order:
    //   +0x00  mpStateInterface = lpStateInterface   (assert BrnGuiFlaptComponent.h:113)
    //   +0x04  mAptRef          = invalid            (a1[1] = a1[2] = 0)
    //          post GuiHudMessageControllerRequest {1,157,12} on the state's output queue, channel 40, 16 B
    //   +0x0C  mpInGameMessagesQueue = 0
    //   +0x440 mpMessageController   = 0
    //   +0x444 mpDirector            = 0
    //   the 3-iteration loop: maiCurrentStringParamCount[i] = 0;
    //          memset(maacCurrentStringStringId[i], 0, 64)
    //   +0x448 meCurrentGameMode = -1  (E_MODE_NONE)
    //   +0x10..+0x43 mAnimationRef / mIconRef / maTextFields[3] zeroed (a1[4..16])
    // What is NOT cleared: maaeCurrentStringParamTypes and maaacCurrentStringParams.
    // Reproduced -- SendGameMessage rewrites both before RefreshString reads them.
    void InGameMessagesComponent::Construct(const char* /*lacName*/,
                                            CgsGui::StateInterface* lpStateInterface,
                                            const char* /*lacParentName*/)
    {
        // The X360 opens with the shared base's tripwire, the interface store and the clip
        // invalidate -- i.e. BrnFlaptComponent::Construct, inlined.
        BrnFlaptComponent::Construct(lpStateInterface);

        {
            GuiHudMessageControllerRequest lRequestEvent;   // DWARF cpp:100
            mpStateInterface->OutputGuiEvent(lRequestEvent);
        }

        mpInGameMessagesQueue = NULL;
        mpMessageController   = NULL;
        mpDirector            = NULL;

        for (s32 liIter = 0; liIter < 3; ++liIter)
        {
            // String id first (ARTIST: the memset, then the count store @0x824370F8).
            std::memset(maacCurrentStringStringId[liIter], 0,
                        sizeof(maacCurrentStringStringId[liIter]));
            maiCurrentStringParamCount[liIter] = 0;
        }

        meCurrentGameMode =
            static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(-1);   // E_MODE_NONE

        mAnimationRef.SetInvalid();
        mIconRef.SetInvalid();
        for (s32 liIter = 0; liIter < 3; ++liIter)
            maTextFields[liIter].SetInvalid();
    }

    // @ 0x82410E30 -- h:292. Drive the icon clip to the named label. The literal
    // "EventSpecific" means "use the icon for the live game mode": KAPC_GAMEMODE_ICON_NAMES is
    // read from E_MODE_NONE (-1), so the live mode indexes it biased by one.
    void InGameMessagesComponent::SetIcon(const char* lacIconTypeName)
    {
        CGS_ASSERT_AT(lacIconTypeName != NULL, "NULL != lacIconTypeName", CGS_ARTIST_FILE, 438 /* ARTIST 0x82410E68 */);   // cpp:438

        if (std::strcmp("EventSpecific", lacIconTypeName) == 0)
        {
            CGS_ASSERT_AT(static_cast<s32>(meCurrentGameMode) >= KI_GAME_MODE_NONE &&
                           static_cast<s32>(meCurrentGameMode) < KI_GAME_MODE_COUNT,
                       "(GsmIO::E_MODE_NONE <= meCurrentGameMode) && (GsmIO::E_MODE_COUNT > meCurrentGameMode)",
                       CGS_ARTIST_FILE, 444 /* ARTIST 0x82410ED0 */);   // cpp:444

            mIconRef.GotoAndPlayLabel(
                KAPC_GAMEMODE_ICON_NAMES[static_cast<s32>(meCurrentGameMode) + KI_GAME_MODE_ICON_BIAS]);
        }
        else
        {
            mIconRef.GotoAndPlayLabel(lacIconTypeName);
        }
    }

    // @ 0x82411210 -- h:273. Push the liIndex'th cached string into its bound text field: the
    // parameterised overload when the string takes parameters, the plain id lookup when it
    // does not. Nothing happens at all when that field was never bound (the whole body sits
    // inside `if (maTextFields[liIndex] is valid)`).
    void InGameMessagesComponent::RefreshString(s32 liStringIndex)
    {
        if (maTextFields[liStringIndex].IsValid())
        {
            if (maiCurrentStringParamCount[liStringIndex] != 0)
            {
                char* lapcTempArray[4];   // DWARF cpp:737
                for (s32 liIter = 0; liIter < maiCurrentStringParamCount[liStringIndex]; ++liIter)   // cpp:738
                    lapcTempArray[liIter] = maaacCurrentStringParams[liStringIndex][liIter];

                maTextFields[liStringIndex].SetLocalisedText(maacCurrentStringStringId[liStringIndex],
                                                             KI_STRING_ID_TYPE,
                                                             maiCurrentStringParamCount[liStringIndex],
                                                             lapcTempArray,
                                                             maaeCurrentStringParamTypes[liStringIndex]);
            }
            else
            {
                maTextFields[liStringIndex].SetLocalisedText(maacCurrentStringStringId[liStringIndex],
                                                             KI_STRING_ID_TYPE);
            }

            // The replay mirror: the field's rendered text, 128 bytes per message slot
            // (ARTIST 0x82411328..0x82411350).
            CgsCore::MemCpy(&mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()
                                 ->maMessageSlots[liStringIndex],
                            maTextFields[liStringIndex].GetText(),
                            sizeof(BrnReplays::GuiModuleMessageSlot));
        }
    }

    // @ 0x8241F248 -- h:289. Re-bind the whole message banner against the live slot and run
    // the named transition: drive the outer clip to the message's own style label, resolve
    // the SpecificMessage_mc animation clip and play lpcAnimName on it, resolve its Icon_mc,
    // bind the (up to) three string containers + their PARENT's text fields, set the icon,
    // then copy the message's three strings and their parameters into the component's cache
    // and refresh each one.
    // WARNING lbNewIcon is DEAD in the ARTIST build: its parameter register is never read
    // (SetIcon runs unconditionally). Kept because the DWARF declares it (h:289) and both
    // callers pass it; reproduced as written rather than "cleaned up".
    void InGameMessagesComponent::SendGameMessage(const char* lpcStartPoint, bool /*lbNewIcon*/)
    {
        BrnResource::HudMessageEvent* lpCurrentMessage =   // DWARF cpp:333
            &mpInGameMessagesQueue->maMessages[GetCurrentIndex()];

        mAptRef.GotoAndPlayLabel(lpCurrentMessage->macMessageStyle);

        mAnimationRef = mAptRef.FindChildMovieClipOnFrame("SpecificMessage_mc");
        mAnimationRef.GotoAndPlayLabel(lpcStartPoint);
        mIconRef = mAnimationRef.FindChildMovieClip("Icon_mc");

        s32 liIndex = 0;                          // DWARF cpp:360
        BrnFlapt::MovieClipRef lTextComponent;    // DWARF cpp:358
        while (liIndex < KI_MAX_NUM_STRINGS &&
               mAnimationRef.TryFindChildComponentRecursively(KAPC_TEXTFIELD_NAMES[liIndex], &lTextComponent))
        {
            lTextComponent.SetVisible(false);

            BrnFlapt::MovieClipRef lTextFieldParent = lTextComponent.GetParent();   // DWARF cpp:371
            maTextFields[liIndex] = lTextFieldParent.FindChildTextField(KAPC_TEXTFIELD_FIELD_NAMES[liIndex]);

            if (liIndex == 0)
                maTextFields[0].SetAutoSize(true);

            ++liIndex;
        }
        // Every container the message does not use leaves its field unbound.
        for (; liIndex < KI_MAX_NUM_STRINGS; ++liIndex)
            maTextFields[liIndex].SetInvalid();

        SetIcon(lpCurrentMessage->macIcon);

        for (s32 liIter = 0; liIter < KI_MAX_NUM_STRINGS; ++liIter)   // DWARF cpp:391
        {
            maiCurrentStringParamCount[liIter] = lpCurrentMessage->maiStringParamCount[liIter];

            CGS_ASSERT_AT(maiCurrentStringParamCount[liIter] >= 0,
                       "maiCurrentStringParamCount[liIter] >= 0", CGS_ARTIST_FILE, 403);                    // cpp:403
            CGS_ASSERT_AT(maiCurrentStringParamCount[liIter] <=
                           BrnResource::HudMessageEvent::KI_MAX_PARAMS_PER_STRING,
                       "maiCurrentStringParamCount[liIter] <= "
                       "BrnResource::HudMessageEvent::KI_MAX_PARAMS_PER_STRING", CGS_ARTIST_FILE, 404);     // cpp:404

            XMemCpy(maacCurrentStringStringId[liIter], lpCurrentMessage->maacString[liIter],
                    sizeof(maacCurrentStringStringId[liIter]));

            for (s32 liIter2 = 0; liIter2 < maiCurrentStringParamCount[liIter]; ++liIter2)   // DWARF cpp:392
            {
                XMemCpy(maaacCurrentStringParams[liIter][liIter2],
                        lpCurrentMessage->maacStringParam[liIter][liIter2].macParameter,
                        sizeof(maaacCurrentStringParams[liIter][liIter2]));
                maaeCurrentStringParamTypes[liIter][liIter2] =
                    KAE_PREFORMAT_PARAM_TYPE_CONVERSION[static_cast<s32>(
                        lpCurrentMessage->maacStringParam[liIter][liIter2].meParamType)];
            }

            RefreshString(liIter);
        }
    }

    // @ 0x82437150 -- h:286. Begin transitioning lpEvent IN on the live slot: validate the
    // slot state, log the message name, copy the event into the slot (unless it already IS
    // the slot), mark it TRANSIN, post the audio record, raise the replay static-layout
    // message flags and run the "transin" animation.
    void InGameMessagesComponent::StartMessage(BrnResource::HudMessageEvent* lpEvent)
    {
        if (mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] != E_MESSAGESTATE_NOMESSAGE)
        {
            // NOTE the asymmetry, and that it is the console's: the INCOMING event's
            // miForceRemoveThreshold (+0x0C) is compared against the RESIDENT message's
            // miPriority (+0x08), not against its own priority.
            CGS_ASSERT_STREAM_AT(mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] == E_MESSAGESTATE_WAITING ||
                                     lpEvent->miForceRemoveThreshold >=
                                         mpInGameMessagesQueue->maMessages[GetCurrentIndex()].miPriority,
                                 "Invalid state to start a message in", CGS_ARTIST_FILE, 290);   // cpp:290
        }

        char lacMsgName[KI_CGSID_STRING_LEN];   // DWARF cpp:291
        CgsIDUnCompress(lpEvent->mHudMessageId, lacMsgName);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "\nHUD MSGS : STARTING MESSAGE NAMED \"" << lacMsgName << "\"\n\n";

        if (&mpInGameMessagesQueue->maMessages[GetCurrentIndex()] != lpEvent)
            XMemCpy(&mpInGameMessagesQueue->maMessages[GetCurrentIndex()], lpEvent,
                    sizeof(BrnResource::HudMessageEvent));

        mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] = E_MESSAGESTATE_TRANSIN;

        GuiAudioEvent lAudioEvent;   // DWARF cpp:307
        lAudioEvent.ConstructHudMessage(1, 0, 0, mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mHudMessageId);
        mpStateInterface->OutputGuiEvent(lAudioEvent);

        mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->StartMessage();

        SendGameMessage("transin", true);
    }

    // @ 0x824374B8 -- h:298. End the visible message: mark the slot TRANSOUT, post the audio
    // record (its param1 == 1 is the ONLY byte that differs from StartMessage's), run the
    // "transout" animation, then drop the replay static-layout message flags.
    void InGameMessagesComponent::EndMessage()
    {
        CGS_ASSERT_STREAM_AT(mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] == E_MESSAGESTATE_VISIBLE,
                             "In Game Messages can only be removed when in the visible state.\n",
                             CGS_ARTIST_FILE, 521);   // cpp:521

        mpInGameMessagesQueue->maeMessageState[GetCurrentIndex()] = E_MESSAGESTATE_TRANSOUT;

        GuiAudioEvent lAudioEvent;   // DWARF cpp:530
        lAudioEvent.ConstructHudMessage(1, 1, 0, mpInGameMessagesQueue->maMessages[GetCurrentIndex()].mHudMessageId);
        mpStateInterface->OutputGuiEvent(lAudioEvent);

        SendGameMessage("transout", false);

        mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->EndMessage();
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_FILE
#undef CGS_ARTIST_BRNINGAMEMESSAGESCOMPONENT_HEADER
