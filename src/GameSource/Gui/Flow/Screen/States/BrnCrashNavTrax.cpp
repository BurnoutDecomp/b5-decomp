// ===================================================================================
// BrnGui::CrashNavTrax -- THE PAUSE MENU'S "EA TRAX" TAB (CN_TRAX, script id 94).
//
// Owner, 2026-09-16: "make more UI work, like the EA Trax UI ... Every elements of the
// pause menu need to work 1:1".
//
// ⭐⭐ THIS TAB DID NOT EXIST IN CODE. The class was a header-only shell (only
// GetResourcesToLoad), so OnEnter / Update / OnLeave fell through to the do-nothing
// CgsGui::State base, the state registered for no events and therefore received none, and
// the component that draws the track list had no TU on the compile line at all. Unlike
// CN_STATS, this one IS reachable in the shipped flow: BRNSCREENFSM's NextState_8CN_SETTINGS
// sends "TO_TRAX" to Transition_8CN_SETTINGS_94CN_TRAX, and CN_SETTINGS is one RB press
// from the START pause screen.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (16 functions):
//   CrashNavTrax::OnEnter          @0x824B8C90   OnLeave              @0x824CF630
//   Update                         @0x824E0D50   UpdateInitSetup      @0x824C1DE0
//   UpdateLoading                  @0x824CF6C0   UpdateWFInit         @0x824D9D58
//   UpdatePermanent                @0x824E03B8   HandleControllerInput@0x824DECF8
//   HandleTriggers                 @0x824B8D00   HandleOverlayCompleteEvent @0x824DEF60
//   HandleTraxEnabledStateChange   @0x824CF898   OnUpdatePlayOrderMode@0x824CF7C0
//   PreviewTrack                   @0x824CF830   ApplyAndSaveSettings @0x824CF938
//   StateCancelFlow                @0x824D9E30   GetResourcesToLoad   @0x825000E0 (header)
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavTrax.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavTrax.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"            // CgsIDCompress
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"       // CgsGui::GuiEvent<N> / CgsModule::Event
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"           // VariableEventQueue
#include "GameSource/Gui/BrnGuiShared.h"   // gGuiResourceIdentifier / EGuiResourceId
#include "GameSource/Gui/BrnGuiCache.h"                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"   // OptionsDataProfile (the save path)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"           // GuiOverlayRequest
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
    // ---- static out-of-line definitions -------------------------------------------
    // .rdata @0x82066620, read out of the image: { 6, 0x15, 0x40, 0xBD } -- controller
    // input (6), apt trigger (21), GuiCache handover (64), overlay complete (189). These
    // are exactly the four ids UpdateInitSetup / UpdatePermanent switch on.
    const s32 CrashNavTrax::maiEventToObserve[4] = { 6, 21, 64, 189 };
    const s32 CrashNavTrax::miNumEventsObserved  = 4;

    // .rdata, read out of the image: { {0x91, 4}, {0x56, 4} }, count word = 2.
    CgsGui::sResourceTuple       CrashNavTrax::maResourcesToLoad[] =
    {
        { 145u, CgsGui::E_GUI_RESOURCETYPE_APT },
        {  86u, CgsGui::E_GUI_RESOURCETYPE_APT },
    };
    u32       CrashNavTrax::muNumResourcesToLoad = 2;

    // DWARF BrnCrashNavTrax.cpp:50 -- the apt instance name OnEnter constructs the list
    // component under (X360 .rdata "EATraxMenuInstance", 18 chars + NUL == the DWARF's 19).
    const char CrashNavTrax::mpacEATraxMenuComponentName[19] = "EATraxMenuInstance";

    namespace
    {
        // The state in-queue is an 18KB variable event queue (X360
        // VariableEventQueue<18432,16>), reached through the base State's
        // mpInGuiEventQueue -- the committed BrnCrashNavStats / BrnCredits idiom.
        typedef CgsModule::VariableEventQueue<18432, 16> CrashNavTraxInQueue;


        // The controller actions this screen answers. 41/42 move the highlight, 43/44
        // change the highlighted track's state, 51 changes EVERY track's state, 52 flips
        // the play order, 55 auditions the highlighted track, 49/50 accept and cancel.



        // "no track" for the preview channel -- the value ACCEPT and the cancel flow both
        // post to stop whatever is auditioning (`li r11, -1` @0x824D9E5C).
        const s32 KI_PREVIEW_STOP = -1;

        // ---- the three records this screen posts on channel 40 ---------------------
        // Each is the X360's stack record verbatim: { payload bytes, wire type, payload
        // offset } followed by the payload, handed to AddEvent with the record's own size.
        // They are spelled here rather than taken from BrnGuiDemangledEventTypes.h because
        // that header's GuiEventAudioTraxUpdate is a 20-byte placeholder slice and
        // including it alongside BrnGuiEventTypeDefs.h is a hard C2011 (the same clash the
        // CrashNavOptions wave hit).

        // type 458 (0x1CA), record 48: the two per-track bit fields, republished whenever
        // a track's state changes. `li r11, 0x20 / 0x1CA / 0x10` @0x824CF910..0x824CF928,
        // then AddEvent(queue, rec, 40, 0x30). The 8-byte alignment of FastBitArray<128>
        // is what puts the payload at +16 rather than +12.
        struct GuiEventAudioTraxUpdateRecord
        {
            s32 miSize;      // 32 -- payload bytes
            s32 miType;      // 458
            s32 miOffset;    // 16 -- payload offset
            s32 miPad;
            GuiEventAudioTraxUpdate::EATraxArrayType mEnabledInFreeBurn;   // +0x10
            GuiEventAudioTraxUpdate::EATraxArrayType mEnabledInEvents;     // +0x20
        };

        // type 356 (0x164), record 16: the same "commit the profile" marker
        // CrashNavOptionsData::OutputEvents ends with.
        struct GuiEventTraxCommitRecord
        {
            s32 miSize;      // 1
            s32 miType;      // 356
            s32 miOffset;    // 12
            u8  mbFlag;      // +0x0C -- 0
        };


        template <typename T>
        void PostRecord(CgsGui::StateInterface* lpStateInterface, const T& lrRecord)
        {
            lpStateInterface->GetOutputEventQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lrRecord), KI_CHANNEL_GUI_OUT,
                static_cast<s32>(sizeof(T)));
        }
    }

    // ---- OnEnter @0x824B8C90 --------------------------------------------------------
    void CrashNavTrax::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        meCurrentState = E_INTERNALSCREENSTATE_SETUP;   // this+0x38 = 0
        mpGuiCache     = 0;                             // this+0x3C = 0

        // The X360 passes a null parent prefix and -1 for the DWARF's unused 4th argument.
        mEATraxMenuComponent.Construct(mpacEATraxMenuComponentName, mpStateInterface, 0, -1);

        meTraxPlayOrderMode =
            GuiEventAudioTraxPlayOrder::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL;   // this+0x230 = 0
    }

    // ---- OnLeave @0x824CF630 --------------------------------------------------------
    // Stamp LEAVING first (the asm stores 4 before the unregister), drop the event
    // registration and tear the movie down with the empty-name PlayAptMovie every sibling
    // state leaves on.
    void CrashNavTrax::OnLeave()
    {
        meCurrentState = E_INTERNALSCREENSTATE_LEAVING;
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        mpStateInterface->PlayAptMovie("", KI_APT_DISPLAY_LEVEL);
    }

    // ---- Update @0x824E0D50 ---------------------------------------------------------
    // The family's fall-through sub-state ladder. ⚠️ Its "run permanent" flag is the
    // INVERSE of the one CrashNavStats uses: here `v2 = 0` before the switch and only the
    // LEAVING arm sets it, and the tail runs UpdatePermanent when it is still clear -- so
    // UpdatePermanent runs in every state except LEAVING, which is the same net behaviour
    // spelled the other way round. Reproduced as the console spells it.
    void CrashNavTrax::Update()
    {
        bool lbLeavingScreen = false;   // X360 `v2 = 0`

        switch (meCurrentState)
        {
        case E_INTERNALSCREENSTATE_SETUP:
            meCurrentState = E_INTERNALSCREENSTATE_SETUP;
            if (!UpdateInitSetup())
            {
                break;
            }
            // fall through

        case E_INTERNALSCREENSTATE_LOADING:
            meCurrentState = E_INTERNALSCREENSTATE_LOADING;
            if (!UpdateLoading())
            {
                break;
            }
            // fall through

        case E_INTERNALSCREENSTATE_INITIALISING:
            meCurrentState = E_INTERNALSCREENSTATE_INITIALISING;
            if (!UpdateWFInit())
            {
                break;
            }
            // fall through

        case E_INTERNALSCREENSTATE_RUNNING:
            // The DWARF's UpdateRunning (cpp:333) is folded to exactly this one call.
            meCurrentState = E_INTERNALSCREENSTATE_RUNNING;
            mEATraxMenuComponent.Update();
            break;

        case E_INTERNALSCREENSTATE_LEAVING:
            lbLeavingScreen      = true;
            meCurrentState = E_INTERNALSCREENSTATE_LEAVING;
            break;

        default:
            // X360 cpp:155 -- the streamed form, "Invalid internal state (" << state << ").
            // Streamed in place, as ARTIST builds it (cpp:155).
            CGS_FAIL_STREAM_AT("Invalid internal state (" << meCurrentState << ") \n",
                                 CGS_ARTIST_FILE, 155);
            break;
        }

        if (!lbLeavingScreen)
        {
            UpdatePermanent();
        }

        // The in-queue is cleared unconditionally, so an event no rung consumed is dropped.
        mpInGuiEventQueue->Clear();
    }

    // ---- UpdateInitSetup @0x824C1DE0 ------------------------------------------------
    // Wait for the GuiCache handover. ⚠️ Unlike its siblings this rung does NOT post a
    // "setup done" command -- it only latches the cache and reports true.
    bool CrashNavTrax::UpdateInitSetup()
    {
        bool lbInitialSetupComplete = false;
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer, "Invalid cache in RaceMainHudState::OnEnter", CGS_ARTIST_FILE, 219);

                lbInitialSetupComplete = true;
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        return lbInitialSetupComplete;
    }

    // ---- UpdateLoading @0x824CF6C0 --------------------------------------------------
    // Once both apt resources are in, show the movie and register the ONE apt component
    // this screen waits on -- the track list itself. The console inlines the DWARF's
    // SetExpectedAptComponentList (cpp:277) into this tail.
    bool CrashNavTrax::UpdateLoading()
    {
        CGS_ASSERT_AT(NULL != mpGuiCache, "NULL != mpGuiCache", CGS_ARTIST_FILE, 245);   // cpp:245

        bool lbReturnValue = false;

        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CRASHNAV_TRAX], KI_APT_DISPLAY_LEVEL);

            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN,
                                                   mEATraxMenuComponent.GetName());
            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // ---- UpdateWFInit @0x824D9D58 ---------------------------------------------------
    // The components are up: seed the list from the PROFILE's two bit fields and its play
    // order, then clear the "settings changed" latch that seeding just set -- entering the
    // tab must not count as an edit, or BACK would ask to discard on an untouched screen.
    bool CrashNavTrax::UpdateWFInit()
    {
        CGS_ASSERT_AT(NULL != mpGuiCache, "NULL != mpGuiCache", CGS_ARTIST_FILE, 298);   // cpp:298

        bool lbReturnValue = false;

        if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            lbReturnValue = true;
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

            mEATraxMenuComponent.Initialize(mpGuiCache->GetMenuOptionsData()->GetTraxAvailableInFreeBurn(),
                                            mpGuiCache->GetMenuOptionsData()->GetTraxAvailableInEvents());

            meTraxPlayOrderMode = mpGuiCache->GetMenuOptionsData()->GetTraxPlayOrderMode();
            OnUpdatePlayOrderMode();

            mEATraxMenuComponent.ResetSettingsChanged();
        }

        return lbReturnValue;
    }

    // ---- UpdatePermanent @0x824E03B8 ------------------------------------------------
    void CrashNavTrax::UpdatePermanent()
    {



        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInput(lpEvent);
                break;
            case KI_EVENT_APT_TRIGGER:
                HandleTriggers(lpEvent);
                break;
            case KI_EVENT_OVERLAY_COMPLETE:
                HandleOverlayCompleteEvent(lpEvent);
                break;
            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ---- HandleControllerInput @0x824DECF8 ------------------------------------------
    // ⚠️ THE FIVE LIST ARMS ARE GATED ON `meCurrentState >= RUNNING` (`*(v3+56) >= 3`) but
    // ACCEPT, BACK and the play-order flip are NOT. That is the console's own asymmetry --
    // you can back out of, or accept, a screen that is still loading.
    void CrashNavTrax::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavTrax::HandleControllerInput", CGS_ARTIST_FILE, 408);   // cpp:408

        // The state delivers the controller record behind the CgsModule::Event base: DWARF cpp:408's local
        // lpControllerEvent (the 8-byte {pad, button} record, ARTIST `lwz r11,4(r27)` 0x824DED8C).
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =
            reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);

        // ARTIST's jump table (ids 41..55, 0x824DEDB4) lays the arms out UP, DOWN, LEFT, RIGHT, OPTION0, RSHOULDER,
        // SELECT, CANCEL, OPTION1; the running-state gate is read afresh in each of the first six (cmpwi 3, blt).
        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_UP:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                mEATraxMenuComponent.HandleInput(
                    EATraxMenuComponent::E_INPUTCOMMAND_HIGHLIGHT_PREVIOUS_TRACK);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                mEATraxMenuComponent.HandleInput(
                    EATraxMenuComponent::E_INPUTCOMMAND_HIGHLIGHT_NEXT_TRACK);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_LEFT:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                mEATraxMenuComponent.HandleInput(
                    EATraxMenuComponent::E_INPUTCOMMAND_CHANGE_CURRENT_TRACK_STATE_TO_PREVIOUS);
                HandleTraxEnabledStateChange();
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_RIGHT:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                mEATraxMenuComponent.HandleInput(
                    EATraxMenuComponent::E_INPUTCOMMAND_CHANGE_CURRENT_TRACK_STATE_TO_NEXT);
                HandleTraxEnabledStateChange();
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_OPTION0:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                mEATraxMenuComponent.HandleInput(
                    EATraxMenuComponent::E_INPUTCOMMAND_CHANGE_ALL_TRACKS_TO_NEXT);
                HandleTraxEnabledStateChange();
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_RSHOULDER:
            if (meCurrentState >= E_INTERNALSCREENSTATE_RUNNING)
            {
                PreviewTrack(mEATraxMenuComponent.GetHighlightedTrackIndex());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_SELECT:
            // Stop any audition, commit, leave.
            PreviewTrack(KI_PREVIEW_STOP);
            ApplyAndSaveSettings();
            SendStateEvent("GO_BACK");
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            // Discarding edited settings asks first; an untouched tab just leaves.
            if (mEATraxMenuComponent.SettingsChanged())
            {
                GuiOverlayRequest lConfirmCancleOverlayRequest;
                lConfirmCancleOverlayRequest.Construct(KAC_CANCEL_CONFIRM_OVERLAY);
                mpStateInterface->OutputGuiEvent(lConfirmCancleOverlayRequest);
            }
            else
            {
                StateCancelFlow();
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_OPTION1:
            // (mode + 1) % 2 -- the selector only has SEQUENTIAL and RANDOM.
            meTraxPlayOrderMode = static_cast<GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode>(
                (static_cast<s32>(meTraxPlayOrderMode) + 1) %
                GuiEventAudioTraxPlayOrder::E_TRAX_PLAY_ORDER_MODE_COUNT);
            OnUpdatePlayOrderMode();
            break;

        default:
            break;
        }
    }

    // ---- HandleTriggers @0x824B8D00 -------------------------------------------------
    // The console's whole body is the null assert -- this screen's apt clips raise no
    // trigger it acts on.
    void CrashNavTrax::HandleTriggers(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event in CrashNavTrax::HandleTriggers", CGS_ARTIST_FILE, 636);   // cpp:636
        (void)lpEvent;
    }

    // ---- HandleOverlayCompleteEvent @0x824DEF60 -------------------------------------
    void CrashNavTrax::HandleOverlayCompleteEvent(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent != 0,
            "lpOverlayCompleteEvent",
                CGS_ARTIST_FILE, 544 /* ARTIST 0x824DEF8C */);   // cpp:544


        const GuiOverlayCompletePayload* lpOverlayCompleteEvent =
            reinterpret_cast<const GuiOverlayCompletePayload*>(lpEvent);

        if (lpOverlayCompleteEvent->mOverlayId ==
                CgsIDCompress(KAC_CANCEL_CONFIRM_OVERLAY) &&
            lpOverlayCompleteEvent->meLeaveMethod == 1)
        {
            StateCancelFlow();
        }
    }

    // ---- OnUpdatePlayOrderMode @0x824CF7C0 ------------------------------------------
    // Push the new order to the caption and publish it so the music module reorders now --
    // it is audible before ACCEPT commits it, exactly like the volume rows on the options
    // tab.
    void CrashNavTrax::OnUpdatePlayOrderMode()
    {
        mEATraxMenuComponent.UpdatePlayOrderMode(meTraxPlayOrderMode);

        GuiEventAudioTraxPlayOrder lPlayOrderEvent;   // DWARF local (cpp:599)
        lPlayOrderEvent.meMode = meTraxPlayOrderMode;
        mpStateInterface->OutputGuiEvent(lPlayOrderEvent);
    }

    // ---- PreviewTrack @0x824CF830 ---------------------------------------------------
    // Audition liTrackIndex, or stop when it is -1.
    void CrashNavTrax::PreviewTrack(s32 liTrackIndex)
    {
        GuiEventAudioTraxPreview lPreviewEvent;   // DWARF local (cpp:616)
        lPreviewEvent.miPreviewTrackIndex  = liTrackIndex;
        lPreviewEvent.mbPlayOnEATraxSlider = false;
        mpStateInterface->OutputGuiEvent(lPreviewEvent);
    }

    // ---- HandleTraxEnabledStateChange @0x824CF898 -----------------------------------
    // Republish BOTH bit fields straight from the component, so a track that was just
    // enabled or disabled takes effect immediately -- the change is live before it is
    // saved, and StateCancelFlow is what puts the profile's copy back.
    void CrashNavTrax::HandleTraxEnabledStateChange()
    {
        // DWARF locals (cpp:649 / :650 / :653): the two bit fields copied out of the component,
        // then the event built from the copies.
        GuiEventAudioTraxUpdate::EATraxArrayType lEATraxEnabledInFreeBurnBitfield =
            *mEATraxMenuComponent.GetTraxEnabledInFreeBurnBitfieldPtr();
        GuiEventAudioTraxUpdate::EATraxArrayType lEATraxEnabledInEventsBitfield =
            *mEATraxMenuComponent.GetTraxEnabledInEventsBitfieldPtr();
        GuiEventAudioTraxUpdate lUpdateEvent;
        lUpdateEvent.mEATraxEnabledInFreeBurn = lEATraxEnabledInFreeBurnBitfield;
        lUpdateEvent.mEATraxEnabledInEvents   = lEATraxEnabledInEventsBitfield;
        mpStateInterface->OutputGuiEvent(lUpdateEvent);
    }

    // ---- ApplyAndSaveSettings @0x824CF938 -------------------------------------------
    // ⭐ THE SAVE. The two bit fields and the play order go into the profile, then the
    // commit marker (type 356) asks the save system to write it out -- the same marker
    // CrashNavOptionsData::OutputEvents ends with.
    void CrashNavTrax::ApplyAndSaveSettings()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 670 /* ARTIST 0x824CF974 */);   // cpp:670

        // DWARF lists no local here: ARTIST 0x824CF938 re-reads mpGuiCache before each of the three setters.
        mpGuiCache->GetMenuOptionsData()->SetTraxAvailableInFreeBurn(
            mEATraxMenuComponent.GetTraxEnabledInFreeBurnBitfieldPtr());
        mpGuiCache->GetMenuOptionsData()->SetTraxAvailableInEvents(
            mEATraxMenuComponent.GetTraxEnabledInEventsBitfieldPtr());
        mpGuiCache->GetMenuOptionsData()->SetTraxPlayOrderMode(meTraxPlayOrderMode);

        GuiEventTraxCommitRecord lAutoSaveEvent;
        lAutoSaveEvent.mbFlag   = 0;     // ARTIST stores the flag, the offset, then the size and type
        lAutoSaveEvent.miOffset = 12;
        lAutoSaveEvent.miSize   = 1;
        lAutoSaveEvent.miType   = 356;
        PostRecord(mpStateInterface, lAutoSaveEvent);
    }

    // ---- StateCancelFlow @0x824D9E30 ------------------------------------------------
    // Leave WITHOUT saving, and undo the live changes: stop the audition, go back, then
    // republish the PROFILE's bit fields and play order over the edited ones. Note the
    // order -- the console sends GO_BACK before it restores, and the restore reads the
    // profile fresh rather than trusting a cached copy.
    void CrashNavTrax::StateCancelFlow()
    {
        PreviewTrack(KI_PREVIEW_STOP);
        SendStateEvent("GO_BACK");

        // No profile local (DWARF has none): ARTIST re-reads mpGuiCache for each accessor call.
        GuiEventAudioTraxUpdate lUpdateEvent;            // DWARF local (cpp:571)
        lUpdateEvent.mEATraxEnabledInFreeBurn = *mpGuiCache->GetMenuOptionsData()->GetTraxAvailableInFreeBurn();
        lUpdateEvent.mEATraxEnabledInEvents   = *mpGuiCache->GetMenuOptionsData()->GetTraxAvailableInEvents();

        GuiEventAudioTraxPlayOrder lPlayOrderEvent;      // DWARF local (cpp:576)
        lPlayOrderEvent.meMode = mpGuiCache->GetMenuOptionsData()->GetTraxPlayOrderMode();

        mpStateInterface->OutputGuiEvent(lUpdateEvent);
        mpStateInterface->OutputGuiEvent(lPlayOrderEvent);
    }
}

#undef CGS_ARTIST_FILE
