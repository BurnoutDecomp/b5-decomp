// ===================================================================================
// BrnGui::CrashNavOptionsData  -- the CrashNav "options" screen data model
//   class:BrnGui::CrashNavOptionsData
//
//   SetFromProfile @ 0x82482A28
//   SetToProfile   @ 0x82482B10
//   OutputEvents   @ 0x82494278
// Reconstructed store-for-store from the X360 asm.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavOptions.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"
#include "GameSource/Gui/BrnGuiShared.h"                                   // gGuiResourceIdentifier (the apt movie name)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                            // GuiOverlayRequest
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavOptions.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // getenv ([opt])
#include <cstdlib>                                           // getenv ([opt])
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
    // DWARF BrnCrashNavOptions.cpp:52 / :71 / :77 / :99.
    const char* CrashNavOptionsData::KAPC_OPTIONS[4] =   // ARTIST 0x82F26F5C
    {
        "$OPTIONS_MENU_CAMERA",         // 0x820649E8
        "$OPTIONS_MENU_MUSIC_VOLUME",   // 0x820649CC
        "$OPTIONS_MENU_SFX_VOLUME",     // 0x820649B0
        "$OPTIONS_MENU_TIPS",           // 0x8206499C
    };
    const char* CrashNavOptionsData::KAPC_OPTION_LABELS[2] =   // ARTIST 0x82F26F6C
    {
        "$GENERAL_OPTION_ON",
        "$GENERAL_OPTION_OFF",
    };
    const char* CrashNavOptionsData::KAPC_USB_CAMERA_LABELS[3] =   // ARTIST 0x82F26F74
    {
        "$GENERAL_OPTION_OFF",
        "$GENERAL_OPTION_ON",
        "$CAMERA_OPTION_FRIENDS_ONLY",
    };
    // The first entry is the letter "O", not a zero (0x8204B414).
    const char* CrashNavOptionsData::KAPC_OPTION_SOUND_VOLUMES[12] =   // ARTIST 0x82F26FAC
    {
        "O", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11",
    };


    // @ 0x82482A28 -- pull the whole option model out of the persisted profile block.
    // Asserts the profile non-null (non-gating), then copies field by field via the
    // profile getters, in the X360 call order (each getter self-asserts !mbIsLocked).
    void CrashNavOptionsData::SetFromProfile(OptionsDataProfile* lpProfile)
    {
        CGS_ASSERT_AT(lpProfile != 0,
                   "lpOptionsData", CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE, 418);  // 0x82482A54

        meCameraUserOption = static_cast<s32>(lpProfile->GetCameraFeed());
        meVoipVolume       = static_cast<EOptionsVoipVolumes>(lpProfile->GetVoipVolume());
        meMusicVolume      = static_cast<EOptionsSoundVolumes>(lpProfile->GetMusicVolume());
        meSFXVolume        = static_cast<EOptionsSoundVolumes>(lpProfile->GetSFXVolume());
        mbSixAxisShowtime  = lpProfile->GetSixAxisShowtime();
        mbSixAxisSteering  = lpProfile->GetSixAxisSteering();
        mbForceFeedback    = lpProfile->GetForceFeedback();
        mbDefaultGameCamera = lpProfile->GetDefaultGameCamera();
        mbTips             = lpProfile->GetTips();
    }

    // @ 0x82482B10 -- write the whole option model back into the persisted profile block.
    // Asserts the profile non-null (non-gating), then pushes field by field via the
    // profile setters, in the X360 call order (DefaultGameCamera loaded before Tips).
    void CrashNavOptionsData::SetToProfile(OptionsDataProfile* lpProfile)
    {
        CGS_ASSERT_AT(lpProfile != 0,
                   "lpOptionsData", CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE, 435);  // 0x82482B3C

        lpProfile->SetCameraFeed(
            static_cast<BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions>(meCameraUserOption));
        lpProfile->SetVoipVolume(static_cast<s32>(meVoipVolume));
        lpProfile->SetMusicVolume(static_cast<s32>(meMusicVolume));
        lpProfile->SetSFXVolume(static_cast<s32>(meSFXVolume));
        lpProfile->SetSixAxisShowtime(mbSixAxisShowtime);
        lpProfile->SetSixAxisSteering(mbSixAxisSteering);
        lpProfile->SetForceFeedback(mbForceFeedback);
        lpProfile->SetDefaultGameCamera(mbDefaultGameCamera);
        lpProfile->SetTips(mbTips);
    }

    // @ 0x82494278 -- publish the option model as a burst of GuiEvent records onto the
    // state's large output queue (channel id 40 = GuiEventOut). Store-for-store faithful
    // to the X360: seven records in asm order. meVoipVolume (this+0x04) is deliberately
    // NOT emitted; the audio-volumes record (type 463) is pushed twice with a byte-
    // identical {music,sfx} payload exactly as the X360 does. The default-game-camera
    // value is the RAW PROFILE word at +0x734C (asm: a bare `lwz r11, 0x734C(r28)` --
    // NO getter call, NO lock assert, NO ==1 normalization).
    void CrashNavOptionsData::OutputEvents(OptionsDataProfile* lpProfile,
                                           CgsGui::StateInterface* lpStateInterface)
    {
        CgsGui::GuiStackEventQueue::GuiEventQueueLarge* lpQueue =
            lpStateInterface->GetOutputEventQueue();

        // (1) camera-user-option (type 278) -- payload = meCameraUserOption (this+0x00).
        {
            GuiEventCrashNavCameraUserOption lEvent;
            lEvent.miCameraUserOption = meCameraUserOption;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (2) audio volumes (type 463) -- payload = { meMusicVolume(+0x08), meSFXVolume(+0x0C) }.
        {
            GuiEventAudioSettings lAudioSettingsEvent;   // DWARF BrnCrashNavOptions.h:454
            lAudioSettingsEvent.miMusicVolume = static_cast<s32>(meMusicVolume);
            lAudioSettingsEvent.miSfxVolume   = static_cast<s32>(meSFXVolume);
            lpStateInterface->OutputGuiEvent(lAudioSettingsEvent);

            // (3) the X360 pushes the same {music,sfx} record a second time, byte-identical.
            lpStateInterface->OutputGuiEvent(lAudioSettingsEvent);
        }

        // (4) controller toggles (type 472) -- payload = { showtime(+0x10), steering(+0x11), force(+0x12) }.
        {
            GuiEventCrashNavControllerToggles lEvent;
            lEvent.mbSixAxisShowtime = mbSixAxisShowtime;
            lEvent.mbSixAxisSteering = mbSixAxisSteering;
            lEvent.mbForceFeedback   = mbForceFeedback;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (5) default-game-camera (type 475) -- payload = the RAW PROFILE word at +0x734C.
        // The X360 emits a plain `lwz r11, 0x734C(r28)` here: the raw 32-bit flag word,
        // NOT OptionsDataProfile::GetDefaultGameCamera() (which would assert !mbIsLocked and
        // normalize to `word == 1`). Read the modelled member's word directly to match.
        {
            GuiEventCrashNavDefaultGameCamera lEvent;
            lEvent.miDefaultGameCamera = *reinterpret_cast<const s32*>(
                reinterpret_cast<const u8*>(lpProfile) + 0x734C);   // profile mbDefaultGameCamera word
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (6) tips (type 473) -- payload byte = mbTips (this+0x13).
        {
            GuiEventCrashNavTips lEvent;
            lEvent.mbTips = mbTips;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (7) commit marker (type 356) -- payload byte 0.
        {
            GuiEventCrashNavCommit lEvent;
            lEvent.mbFlag = 0;
            lpStateInterface->OutputGuiEvent(lEvent);
        }
    }

    // ===================================================================================
    // BrnGui::CrashNavOptions -- THE CRASH-NAV "OPTIONS" TAB.
    //
    // ⭐⭐ WHY THIS SLICE EXISTS. Until now the class was a header-only SHELL: it declared
    // GetResourcesToLoad and SetSettingsFromProfile and nothing else, so OnEnter / Update /
    // OnLeave fell through to the do-nothing CgsGui::State base. A state that registers for
    // no events receives none, so the tab could not be navigated, no option could be
    // changed, and -- the owner's report -- nothing it showed was ever applied or SAVED.
    // The console's save path is the ACCEPT arm below: ApplyAndSaveSettings ->
    // CrashNavOptionsData::SetToProfile (persist) + ::OutputEvents (publish). Both of those
    // already had bodies in this TU; nothing ever called them.
    // This is the same defect CrashNavSettings was fixed out of -- see that header's banner.
    //
    // Bodies reconstructed from BURNOUT_X360_ARTIST.XEX:
    //   CrashNavOptions             @0x82508AA0    OnEnter            @0x824BCEE8
    //   OnLeave                     @0x824CDAD0    Update             @0x824E0BD8
    //   UpdateInitSetup             @0x824C18B8    UpdateLoading      @0x824CDC00
    //   UpdateWFInit                @0x824C19B8    UpdatePermanent    @0x824DFF90
    //   HandleControllerInput       @0x824DE418    HandleTriggers     @0x824B7F90
    //   HandleOverlayCompleteEvent  @0x824D95F0    HandleOptionChanged@0x824D9408
    //   ApplyAndSaveSettings        @0x824CDD00    UpdateSoundSettings@0x824CDF10
    //   RestoreSoundSettings        @0x824CDDA0    RestoreVoipSettings@0x824CDE68
    //   StateCancelFlow             @0x824CE0C0    TriggerSound       @0x824CDFB0
    //   CrashNavOptionsData::SetUpComponent<4> @0x824C0210
    // ===================================================================================
    namespace
    {
        // The four ids this state observes (X360 .rdata @0x82066440, `li r5, 4`).
        // 64 == the GuiCache publish, 6 == controller input, 21 == apt trigger,
        // 189 == overlay complete -- the four UpdateInitSetup/UpdatePermanent switch on.


        // EGameInputActions, exactly the six arms the X360 switch has.

        const s32 KI_CHANNEL_GUI_VIEW = 41;

        // The confirm-discard overlay the CANCEL arm raises when something was edited.
        const char* const KAC_OPTION_TOGGLE_NAME     = "optionToggle";
        const char* const KAC_HELP_ITEM_NAME         = "HelpItemAccept_mc";

        // type 474 (0x1DA), record 16: the VOIP volume restored from the profile.
        // (The five records CrashNavOptionsData::OutputEvents posts live in the header;
        // this one is only ever posted by RestoreVoipSettings, so it homes here.)
        struct GuiEventCrashNavVoipVolume : public CgsGui::GuiEvent<474>
        {
            s32 miVoipVolume;   // +0x0C
        };

        // X360 `li r8, -1 ; clrldi r8, r8, 32` -- Selectable::K_INVALID_ID.

        // The screen's one resource tuple is { id 0x8D, type 4 } (maResourcesToLoad below),
        // and UpdateLoading plays that same identifier's movie.
        const s32 KI_RESOURCE_ID_OPTIONS = 0x8D;

        // The state's in-event queue (CgsGui::State +0x18) is the DWARF
        // InputBuffer::GuiEventQueue, an incomplete alias for the concrete instantiation.
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // The event-64 payload view (same local view the sibling CrashNav TUs carry; the
        // type has no committed home yet).


    }
    // ARTIST .rdata 0x82066440 holds { 6, 21, 64, 189 }.
    const s32 CrashNavOptions::maiEventToObserve[4] =
        { KI_EVENT_CONTROLLER_INPUT_PRESSED, KI_EVENT_APT_TRIGGER, KI_EVENT_GUI_CACHE, KI_EVENT_OVERLAY_COMPLETE };
    const s32 CrashNavOptions::miNumEventsObserved = 4;


    // The options screen's apt package (read from the image).
    CgsGui::sResourceTuple       CrashNavOptions::maResourcesToLoad[1] =
        { { KI_RESOURCE_ID_OPTIONS, CgsGui::E_GUI_RESOURCETYPE_APT } };
    u32       CrashNavOptions::muNumResourcesToLoad = 1;

    // CrashNavOptions @0x82508AA0 is the implicit constructor (vptrs and the members' own
    // constructors only); it is emitted where BrnScreenFlow::Prepare creates the state.

    // ---- OnEnter @0x824BCEE8 -------------------------------------------------------
    void CrashNavOptions::OnEnter()
    {
        // ⭐ REGISTER FIRST. Without this the state observes nothing, receives nothing, and
        // every arm below is dead code -- which is precisely the state this tab was in.
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        meState    = E_STATE_INIT_SETUP;   // `stw r11, 0x38`
        mpGuiCache = 0;                    // `stw r11, 0x3C`

        // The model's entry defaults through the header-inline CrashNavOptionsData::Construct
        // (DecFIGS OnEnter calls it): ARTIST stores all nine fields, this+0x3CE0 = 0,
        // +0x3CE4/+0x3CE8/+0x3CEC = 8, then the bools showtime 0, steering 0, force feedback 1,
        // tips 0, default game camera 1 (stb @0x824BCF50..0x824BCF60). SetSettingsFromProfile
        // overwrites them in UpdateWFInit.
        mOptionsData.Construct(0, CrashNavOptionsData::E_OPTION_VOIP_VOLUMES_8,
                               CrashNavOptionsData::E_OPTION_SOUND_VOLUMES_8,
                               CrashNavOptionsData::E_OPTION_SOUND_VOLUMES_8,
                               false, false, true, false, true);

        mMenuToggleGroup.Construct(KAC_OPTION_TOGGLE_NAME, mpStateInterface,
                                   E_OPTIONROW_COUNT, 0, SelectableGroup::KU64_NO_ID);
        mMenuToggleGroup.SetupGroup(E_OPTIONROW_COUNT, 0);

        mHelpItem.Construct(KAC_HELP_ITEM_NAME, mpStateInterface, 0);

        mbSettingsChanged = false;         // `stb r11, 0x3EA4`
    }

    // ---- OnLeave @0x824CDAD0 -------------------------------------------------------
    void CrashNavOptions::OnLeave()
    {
        mMenuToggleGroup.Clear();          // component vtable slot 6 (`lwz r11, 0x18(vtbl)`)

        meState = E_STATE_LEAVING;         // `stw r11, 0x38` == 4

        // Symmetric with OnEnter: the observer table is only KI_MAX_OBSERVERS wide, so a
        // state that registers on every entry without releasing runs it out.
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The apt UNLOAD sentinel: the EMPTY movie name at the display level.
        mpStateInterface->PlayAptMovie("", KI_APT_DISPLAY_LEVEL);

        // Stop any preview this tab started: GuiEventAudioTraxPreview { -1, false } (DWARF
        // cpp:280 lPreviewEvent; ARTIST 0x824CDB74..0x824CDB98, payload words -1 / 0).
        GuiEventAudioTraxPreview lPreviewEvent;
        lPreviewEvent.miPreviewTrackIndex  = -1;
        lPreviewEvent.mbPlayOnEATraxSlider = false;
        mpStateInterface->OutputGuiEvent(lPreviewEvent);

        // The "volume scrubbing finished" cue to the sound module (DWARF cpp:286).
        GuiAudioTriggerEvent lAudioTrigger;
        lAudioTrigger.Construct(1, "", "AdjustGameVolume", "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
    }

    // ---- Update @0x824E0BD8 --------------------------------------------------------
    // The console's fall-through ladder: each stage runs, and when it reports done the NEXT
    // stage runs in the SAME visit (the `goto LABEL_n` chain), so a fast load settles in one
    // frame. E_STATE_LEAVING is the only stage that suppresses UpdatePermanent.
    void CrashNavOptions::Update()
    {
        bool lbUpdateActive = true;

        switch (meState)
        {
        case E_STATE_INIT_SETUP:
            meState = E_STATE_INIT_SETUP;
            if (!UpdateInitSetup())
            {
                break;
            }
            // fall through
        case E_STATE_LOADING:
            meState = E_STATE_LOADING;
            if (!UpdateLoading())
            {
                break;
            }
            // fall through
        case E_STATE_WF_INIT:
            meState = E_STATE_WF_INIT;
            if (!UpdateWFInit())
            {
                break;
            }
            // fall through
        case E_STATE_MAIN:
            meState = E_STATE_MAIN;
            break;

        case E_STATE_LEAVING:
            lbUpdateActive = false;
            meState = E_STATE_LEAVING;
            break;

        default:
            // Streamed in place (ARTIST 0x824E0C90..0x824E0D28).
            CGS_FAIL_STREAM_AT("Invalid internal state (" << meState << ") \n",
                                 CGS_ARTIST_FILE, 241);   // cpp:241
            break;
        }


        if (lbUpdateActive)
        {
            UpdatePermanent();
        }

        mpInGuiEventQueue->Clear();
    }

    // ---- UpdateInitSetup @0x824C18B8 -----------------------------------------------
    // Walk this frame's inbound events for the GuiCache publish and latch it. Returns true
    // once the cache is in hand, which is what advances the ladder.
    bool CrashNavOptions::UpdateInitSetup()
    {
        bool lbReturnValue = false;   // DWARF cpp:305

        const CgsModule::Event* lpEvent;   // cpp:309 / :310 / :311
        s32                     liEventSize;
        s32                     liEventId;
        for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent =
                    reinterpret_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
    "Invalid cache in CrashNavOptions::OnEnter", CGS_ARTIST_FILE, 320);   // cpp:320
                lbReturnValue = true;
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }
        }

        return lbReturnValue;
    }

    // ---- UpdateLoading @0x824CDC00 -------------------------------------------------
    // Hold until the screen's resources are resident, then DECLARE the apt components this
    // tab expects and ask the view to play the movie. Returns true once declared.
    bool CrashNavOptions::UpdateLoading()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 347);   // cpp:347

        bool lbReturnValue = false;   // DWARF local cpp:350

        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mMenuToggleGroup.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache, true);
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CRASHNAV_OPTIONS],
                                           KI_APT_DISPLAY_LEVEL);
            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // ---- UpdateWFInit @0x824C19B8 --------------------------------------------------
    // Wait for those components to initialise, then fill the model from the profile and
    // build the four rows. This is the first frame the tab can be read or driven.
    bool CrashNavOptions::UpdateWFInit()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 385);   // cpp:385

        bool lbReturnValue = false;

        if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            lbReturnValue = true;
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            SetSettingsFromProfile();
            mOptionsData.SetUpComponent<E_OPTIONROW_COUNT>(&mMenuToggleGroup);
        }

        return lbReturnValue;
    }

    // ---- UpdatePermanent @0x824DFF90 -----------------------------------------------
    // Runs in every stage but LEAVING: drain the events, tick the group, and keep the help
    // prompt honest -- ACCEPT is only offered once something has actually been edited.
    void CrashNavOptions::UpdatePermanent()
    {
        mbInputHandled = false;


        const CgsModule::Event* lpEvent;
        s32                     liEventSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                // One consumer per frame: the console latches the first arm that claims it.
                if (!mbInputHandled)
                {
                    mbInputHandled = HandleControllerInput(lpEvent);
                }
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
        }

        mMenuToggleGroup.Update();   // group vtable slot 5 (`lwz r11, 0x14(vtbl)`)

        if (mbSettingsChanged)
        {
            mHelpItem.SetItem("$CAPS_BUTTON_ACCEPT",
                              ButtonIconComponent::E_PADBUTTON_SELECT,      // X360 `li r5, 4`
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);  // X360 `li r6, 15`
        }
        else
        {
            mHelpItem.SetItem("",
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE,   // X360 `li r5, 15`
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        }
    }

    // ---- HandleControllerInput @0x824DE418 -----------------------------------------
    // Returns true when this state consumed the press (UpdatePermanent's one-per-frame
    // latch). Every navigation arm is gated on the tab having settled (meState >= MAIN)
    // AND on the group actually moving -- a press that changes nothing is not consumed.
    bool CrashNavOptions::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavOptions::HandleControllerInput", CGS_ARTIST_FILE, 509);   // cpp:509

        // DWARF cpp:512 / :514.
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =
            reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
        const EGameInputActions leButtonId = static_cast<EGameInputActions>(lpControllerEvent->miButtonId);

        switch (leButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_UP:
            if (meState < E_STATE_MAIN)
            {
                return true;
            }
            {
                // DWARF cpp:526 / :527: the row the cursor is on BEFORE it moves.
                const bool lbWasOnMusicVolume = mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_MUSIC_VOLUME;
                const bool lbWasOnSFXVOlume   = mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_SFX_VOLUME;

                if (!mMenuToggleGroup.HighlightPrevious(false))
                {
                    return true;
                }
                TriggerSound(leButtonId);

                // Landing on the music row auditions track 57 (ARTIST 0x824DE564: li 0x39); leaving it stops
                // the preview (-1, false). DWARF lPreviewEvent cpp:537 / :545.
                if (mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_MUSIC_VOLUME)
                {
                    GuiEventAudioTraxPreview lPreviewEvent;
                    lPreviewEvent.miPreviewTrackIndex  = 57;
                    lPreviewEvent.mbPlayOnEATraxSlider = true;
                    mpStateInterface->OutputGuiEvent(lPreviewEvent);
                }
                else if (lbWasOnMusicVolume)
                {
                    GuiEventAudioTraxPreview lPreviewEvent;
                    lPreviewEvent.miPreviewTrackIndex  = -1;
                    lPreviewEvent.mbPlayOnEATraxSlider = false;
                    mpStateInterface->OutputGuiEvent(lPreviewEvent);
                }

                // The volume-scrub cue: action 0 when the cursor lands on the SFX row, 1 when it leaves
                // (DWARF lAudioTrigger cpp:562).
                if (mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_SFX_VOLUME)
                {
                    GuiAudioTriggerEvent lAudioTrigger;
                    lAudioTrigger.Construct(0, "", "AdjustGameVolume", "");
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);

                    return true;
                }
                else if (lbWasOnSFXVOlume)
                {
                    GuiAudioTriggerEvent lAudioTrigger;
                    lAudioTrigger.Construct(1, "", "AdjustGameVolume", "");
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);

                    return true;
                }
            }
            return true;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            if (meState < E_STATE_MAIN)
            {
                return true;
            }
            {
                // DWARF cpp:578 / :579.
                const bool lbWasOnMusicVolume = mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_MUSIC_VOLUME;
                const bool lbWasOnSFXVOlume   = mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_SFX_VOLUME;

                if (!mMenuToggleGroup.HighlightNext(false))
                {
                    return true;
                }
                TriggerSound(leButtonId);

                // DWARF lPreviewEvent cpp:588 / :596.
                if (mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_MUSIC_VOLUME)
                {
                    GuiEventAudioTraxPreview lPreviewEvent;
                    lPreviewEvent.mbPlayOnEATraxSlider = true;
                    lPreviewEvent.miPreviewTrackIndex  = 57;
                    mpStateInterface->OutputGuiEvent(lPreviewEvent);
                }
                else if (lbWasOnMusicVolume)
                {
                    GuiEventAudioTraxPreview lPreviewEvent;
                    lPreviewEvent.mbPlayOnEATraxSlider = false;
                    lPreviewEvent.miPreviewTrackIndex  = -1;
                    mpStateInterface->OutputGuiEvent(lPreviewEvent);
                }

                // DWARF lAudioTrigger cpp:606.
                if (mMenuToggleGroup.GetHighlightedIndex() == E_OPTIONROW_SFX_VOLUME)
                {
                    GuiAudioTriggerEvent lAudioTrigger;
                    lAudioTrigger.Construct(0, "", "AdjustGameVolume", "");
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);

                    return true;
                }
                else if (lbWasOnSFXVOlume)
                {
                    GuiAudioTriggerEvent lAudioTrigger;
                    lAudioTrigger.Construct(1, "", "AdjustGameVolume", "");
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);

                    return true;
                }
            }
            return true;

        case E_GAMEINPUTACTIONS_GUI_LEFT:
            if (meState < E_STATE_MAIN || !mMenuToggleGroup.HighlightPreviousItem())
            {
                return true;
            }
            HandleOptionChanged();
            TriggerSound(leButtonId);
            return true;

        case E_GAMEINPUTACTIONS_GUI_RIGHT:
            if (meState < E_STATE_MAIN || !mMenuToggleGroup.HighlightNextItem())
            {
                return true;
            }
            HandleOptionChanged();
            TriggerSound(leButtonId);
            return true;

        case E_GAMEINPUTACTIONS_GUI_SELECT:
            // ⭐ THE SAVE. Persist the model into the profile block and publish it, then
            // tear the group down and leave the tab.
            ApplyAndSaveSettings();
            mMenuToggleGroup.Unloaded();
            SendStateEvent("GO_BACK");
            return true;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            // Discarding edited settings asks first; an untouched tab just leaves.
            if (mbSettingsChanged)
            {
                GuiOverlayRequest lConfirmCancleOverlayRequest;   // DWARF cpp:672
                lConfirmCancleOverlayRequest.Construct(KAC_CANCEL_CONFIRM_OVERLAY);
                mpStateInterface->OutputGuiEvent(lConfirmCancleOverlayRequest);
            }
            else
            {
                StateCancelFlow();
            }
            return true;

        default:
            return false;
        }
    }

    // ---- HandleTriggers @0x824B7F90 ------------------------------------------------
    // The X360 body is the argument assert and nothing else: this screen's apt triggers
    // carry no arm. Kept so the dispatcher's case is faithful rather than absent.
    void CrashNavOptions::HandleTriggers(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
            "Invalid event in CrashNavOptions::HandleTriggers", CGS_ARTIST_FILE, 706); // cpp:706
        (void)lpEvent;
    }

    // ---- HandleOverlayCompleteEvent @0x824D95F0 ------------------------------------
    // The confirm-discard overlay's answer. Only OUR overlay, and only a positive answer,
    // discards: restore the live audio to the profile's values and leave.
    void CrashNavOptions::HandleOverlayCompleteEvent(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent != 0,
            "lpOverlayCompleteEvent",
                CGS_ARTIST_FILE, 1017 /* ARTIST 0x824D961C */);   // cpp:1017


        const GuiOverlayCompletePayload* lpOverlayCompleteEvent =
            reinterpret_cast<const GuiOverlayCompletePayload*>(lpEvent);

        if (lpOverlayCompleteEvent->mOverlayId ==
                CgsIDCompress(KAC_CANCEL_CONFIRM_OVERLAY) &&
            lpOverlayCompleteEvent->meLeaveMethod == 1)
        {
            RestoreSoundSettings();
            RestoreVoipSettings();
            mMenuToggleGroup.Unloaded();
            SendStateEvent("GO_BACK");
        }
    }

    // ---- HandleOptionChanged @0x824D9408 -------------------------------------------
    // Copy the highlighted row's selected id into the model. Every arm dirties the screen,
    // and the two volume rows also publish immediately so the change is AUDIBLE while it is
    // being scrubbed -- the value is not committed to the profile until ACCEPT.
    void CrashNavOptions::HandleOptionChanged()
    {
        // DWARF liOptionIndex (cpp:719) and lCurrentOption (cpp:721, the header-inline
        // MenuToggleGroup::GetHighlightedItemId, BrnMenuToggleGroup.h:222). ARTIST has no
        // null test on the row (no assert between GetSelectable and the +0xA8 group).
        const s32 liOptionIndex = mMenuToggleGroup.GetHighlightedIndex();
        const u64 lCurrentOption = mMenuToggleGroup.GetHighlightedItemId(liOptionIndex);

        switch (liOptionIndex)
        {
        case E_OPTIONROW_CAMERA:
            mOptionsData.SetCameraUserOptions(static_cast<s32>(lCurrentOption));
            mbSettingsChanged = true;
            break;

        case E_OPTIONROW_MUSIC_VOLUME:
            mOptionsData.SetMusicVolume(
                static_cast<CrashNavOptionsData::EOptionsSoundVolumes>(lCurrentOption));
            UpdateSoundSettings();
            mbSettingsChanged = true;
            break;

        case E_OPTIONROW_SFX_VOLUME:
            mOptionsData.SetSFXVolume(
                static_cast<CrashNavOptionsData::EOptionsSoundVolumes>(lCurrentOption));
            UpdateSoundSettings();
            mbSettingsChanged = true;
            break;

        case E_OPTIONROW_TIPS:
            // The row's options are { $GENERAL_OPTION_ON, $GENERAL_OPTION_OFF }, so id 0
            // means tips ON, id 1 OFF; any other id is the failing stream assert at cpp:830 (ARTIST
            // 0x824D94F8..0x824D9510 branch to the assert arm, which stores no tips value; "\n" is
            // 0x82001CC4).
            mbSettingsChanged = true;
            if (lCurrentOption == 0)
            {
                mOptionsData.SetTips(true);
            }
            else if (lCurrentOption == 1)
            {
                mOptionsData.SetTips(false);
            }
            else
            {
                CGS_FAIL_STREAM_AT("Invalid ID for selected option " << lCurrentOption << "\n", CGS_ARTIST_FILE, 830);   // cpp:830
            }
            break;

        default:
            CGS_FAIL_STREAM_AT("Unknown option " << liOptionIndex, CGS_ARTIST_FILE, 837);   // cpp:837
            break;
        }

        // [DIAG] NOT IN THE X360 BINARY -- [opt] the edited model, per keypress.
    }

    void CrashNavOptions::SetSettingsFromProfile()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 853);
        mOptionsData.SetFromProfile(mpGuiCache->GetMenuOptionsData());
    }

    // ---- ApplyAndSaveSettings @0x824CDD00 ------------------------------------------
    // ⭐ THE WHOLE POINT OF THE TAB. SetToProfile persists the edited model into the
    // profile block the GUI cache owns; OutputEvents publishes the same model as the six
    // records the rest of the game listens for. Both bodies already existed in this TU --
    // this is the call that was missing.
    void CrashNavOptions::ApplyAndSaveSettings()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 867 /* ARTIST 0x824CDD38 */);             // cpp:867
        CGS_ASSERT_AT(mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_FILE, 868 /* ARTIST 0x824CDD60 */); // cpp:868

        mOptionsData.SetToProfile(mpGuiCache->GetMenuOptionsData());
        mOptionsData.OutputEvents(mpGuiCache->GetMenuOptionsData(), mpStateInterface);

        // [DIAG] NOT IN THE X360 BINARY -- [opt] what was PERSISTED, read back out
        // of the profile block so this line proves the WRITE, not the model.
    }

    // ---- UpdateSoundSettings @0x824CDF10 -------------------------------------------
    // Publish the model's CURRENT (uncommitted) volumes so scrubbing is audible.
    void CrashNavOptions::UpdateSoundSettings()
    {
        CGS_ASSERT_AT(mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_FILE, 927 /* ARTIST 0x824CDF38 */);

        GuiEventAudioSettings lAudioSettingsEvent;   // DWARF cpp:929
        lAudioSettingsEvent.miMusicVolume = static_cast<s32>(mOptionsData.GetMusicVolume());
        lAudioSettingsEvent.miSfxVolume   = static_cast<s32>(mOptionsData.GetSFXVolume());
        mpStateInterface->OutputGuiEvent(lAudioSettingsEvent);
    }

    // ---- RestoreSoundSettings @0x824CDDA0 ------------------------------------------
    // The inverse: republish the PROFILE's volumes, undoing an abandoned scrub.
    void CrashNavOptions::RestoreSoundSettings()
    {
        CGS_ASSERT_AT((mpStateInterface != 0) && (mpGuiCache != 0),
                   "( mpStateInterface ) && ( mpGuiCache )", CGS_ARTIST_FILE, 886);   // cpp:886

        // DWARF local lAudioSettingsEvent (cpp:888); GetMenuOptionsData() per read, no profile local.
        GuiEventAudioSettings lAudioSettingsEvent;
        lAudioSettingsEvent.miMusicVolume = mpGuiCache->GetMenuOptionsData()->GetMusicVolume();
        lAudioSettingsEvent.miSfxVolume   = mpGuiCache->GetMenuOptionsData()->GetSFXVolume();
        mpStateInterface->OutputGuiEvent(lAudioSettingsEvent);
    }

    // ---- RestoreVoipSettings @0x824CDE68 -------------------------------------------
    void CrashNavOptions::RestoreVoipSettings()
    {
        CGS_ASSERT_AT((mpStateInterface != 0) && (mpGuiCache != 0),
                   "( mpStateInterface ) && ( mpGuiCache )", CGS_ARTIST_FILE, 906 /* ARTIST 0x824CDEAC */);   // cpp:906

        GuiEventCrashNavVoipVolume lVoipEvent;
        lVoipEvent.miVoipVolume =
            static_cast<s32>(mpGuiCache->GetMenuOptionsData()->GetVoipVolume());
        mpStateInterface->OutputGuiEvent(lVoipEvent);
    }

    // ---- TriggerSound @0x824CDFB0 --------------------------------------------------
    // The menu click. Moving between ROWS and moving between OPTIONS are different cues,
    // and any other action reaching here is the console's own assert.
    void CrashNavOptions::TriggerSound(const EGameInputActions leButton)
    {
        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:968
        const char* lpcLabel = 0;             // DWARF cpp:970

        switch (leButton)
        {
        case 0x25:   // 37
        case 0x26:   // 38
        case E_GAMEINPUTACTIONS_GUI_UP:
        case E_GAMEINPUTACTIONS_GUI_DOWN:
            lpcLabel = "MenuToggleDefault";
            break;

        case 0x27:   // 39
        case 0x28:   // 40
        case E_GAMEINPUTACTIONS_GUI_LEFT:
        case E_GAMEINPUTACTIONS_GUI_RIGHT:
            lpcLabel = "MenuItemToggleDefault";
            break;

        default:
            CGS_FAIL_AT("lpcLabel", CGS_ARTIST_FILE, 999);   // cpp:999
            break;
        }

        lAudioTrigger.Construct(7, "", lpcLabel, "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
    }

    // ---- StateCancelFlow @0x824CE0C0 -----------------------------------------------
    void CrashNavOptions::StateCancelFlow()
    {
        RestoreSoundSettings();
        RestoreVoipSettings();
        mMenuToggleGroup.Unloaded();
        SendStateEvent("GO_BACK");
    }
}

#undef CGS_ARTIST_FILE
