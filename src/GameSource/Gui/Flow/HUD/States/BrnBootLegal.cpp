#include "GameSource/Gui/Flow/HUD/States/BrnBootLegal.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnBootLegal.cpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface (Register/OutputGuiEvent/PlayAptMovie/GetOutputEventQueue)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>, CgsModule::Event
#include <cstddef>                                                        // offsetof
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::VariableEventQueue (the in-queue)
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsID, CgsIDCompress
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CgsDev::Assert (the X360 "unexpected event" assert)
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiOverlayRequest
#include "GameSource/Gui/BrnGuiVideoEvents.h"                             // BrnGui::GuiEventPlayVideo/StopVideo (508/509, the attract loop)
#include "GameSource/Gui/BrnGuiShared.h"                                   // KPC_MENU_MUSIC_STREAM_NAME
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log (diag probe)
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/X360/BrnSystemHWX360.h"
#include "GameSource/Resource/BrnDLCManager.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"         // CgsResource::ID::HashString (the attract video resource id)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"             // CgsSound::Playback::Name::MakeHash
#include "GameSource/Input/GameInputActions.h"                       // EGameInputActions (the controller action vocabulary)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"                // KI_EVENT_GUI_CACHE / KI_EVENT_OVERLAY_COMPLETE / KI_EVENT_VIDEO_FINISHED

// BrnGui::BootLegal -- the boot legal / title-screen state (BF_LEGAL), reconstructed from
// BURNOUT_X360_ARTIST.XEX (OnEnter 0x82477028 / Update 0x82477270 / OnLeave 0x82477E28 /
// DisplaySelectionMenu 0x82475C20 / UpdateSelectionMenu 0x82473978). It builds the five apt
// animator components + the title-screen menu, drives a 0..10 stage machine that fades the HD
// composite / ESRB in, runs the attract loop, and on "press start" shows the title_screen02
// menu and posts the boot-flow command events.
//
// x64-native faithful reconstruction. The X360 reaches:
//   * the state IN-queue at `this+0x18`  -> the base CgsGui::State::mpInGuiEventQueue,
//     reinterpreted as CgsModule::VariableEventQueue<18432,16>* (same idiom as BrnBootVideos);
//   * the StateInterface OUT-queue at `mpStateInterface+0x0C` -> reached by name through
//     CgsGui::StateInterface::GetOutputEventQueue() (a VariableEventQueue<65536,16>), the same
//     pattern BrnPausedHudState uses to post its GuiEvent record.
// The inline "AddEvent(out, &record, channel, size)" sites are modelled as the GuiEvent<N>
// command records the X360 builds byte-for-byte (header { muHeader0, muEventType, muHeader2 }
// + the trailing payload words), pushed with their X360 channel id (40 = GuiEventOut,
// 41 = GuiOutViewState) and record size.
//
// Rodata dumped from the decrypted ARTIST XEX (file_off = 0x3000 + vaddr - 0x82000000, BE):
//   off_82F25CF8 menu-text table : { "$TITLESCREEN_MENU_NORMAL", "$TITLESCREEN_MENU_BEATTHETEAM" }  (ends @ off_82F25D00)
//   off_82F25D00 view-state table: { "Normal", "BeatTheTeam" }                                       (indexed by mu8SelectedMenuIndex)
//   off_82F25D08 attract table   : { "attract" }                                                     (the attract movie name)
//   off_82F27AE0[0]              : "Title_Screen02"  (the title-screen apt movie)
//   flt_8205AAF0 = 3.0 (wait-start dwell)   flt_8205AB7C = 25.0 (attract idle timeout)   flt_82001DA0 = 0.5 (accept dwell)
//   dword_8205AAD0 = { 6, 143, 510, 64, 567, 190, 189 } (the 7 observed event ids)

namespace BrnGui
{
namespace
{
    // ---- The state IN-queue is an 18KB variable event queue (X360 VariableEventQueue<18432,16>). ----
    typedef CgsModule::VariableEventQueue<18432, 16> BootInQueue;

    // ---- Update in-queue event ids (read off GetFirstEvent/GetNextEvent). ----
    const s32 KI_EVENT_ACTION_A        = 6;    // controller action (sub-id at payload+4)
    const s32 KI_EVENT_ACTION_B        = 21;   // controller action (alternate channel)
    const s32 KI_EVENT_START           = 143;  // "press start" feedback
    const s32 KI_EVENT_OVERLAY_OPENED  = 190;  // sign-out overlay opened (id)
    const s32 KI_EVENT_RESOURCE_READY  = 567;  // boot resources ready

    // ---- Controller action sub-ids (payload word +4 of action events 6/21). Named from the
    //      DWARF vocabulary (GameSource/Input/GameInputActions.h).
    // ⚠️ THIS TU IS WHERE THE WHOLE MISNAMING STARTED. 41 was called MENU_NEXT and 42
    // MENU_PREV -- exactly backwards -- and the PC binding table was then written against
    // those names, so Down moved every menu highlight UP across the game. 45 was called
    // "BACK" and 49 "STOP"; 45 is GUI_START (the START button, which is why it ALSO feeds
    // the press-start path below) and 49 is GUI_SELECT (accept).

    // ---- Stage timing constants (rodata floats). ----

    // ---- The apt / view-state / movie strings (rodata). ----
    // off_82F25CF8 .. off_82F25D00 : the two title-screen menu localisation keys.
    const char* const KAAC_MENU_TEXT[] =
    {
        "$TITLESCREEN_MENU_NORMAL",       // off 82F25CF8 -> 8205A660
        "$TITLESCREEN_MENU_BEATTHETEAM",  // off 82F25CFC -> 8205A640
    };
    const s32 KI_NUM_MENU_ENTRIES = 2;

    // off_82F25D00 : the per-entry apt view-state name (indexed by the chosen menu entry).
    const char* const KAAC_MENU_VIEW_STATE[] =
    {
        "Normal",       // off 82F25D00 -> 82051230
        "BeatTheTeam",  // off 82F25D04 -> 8205A634
    };

    // ----------------------------------------------------------------------------------
    // FLAG: the higher-layer GUI event payloads the X360 emits through OutputGuiEvent<T>.
    // The full record bodies live in the movie-manager / sound / game-state headers; modelled
    // here as minimal GuiEvent-derived carriers so OutputGuiEvent<T> can size/queue them. The
    // queued bytes are the small leading header the boot path fills; the engine consumers fill
    // the rest. (Same modelling discipline as BrnPausedHudState's GuiEventPausedHudEnter.)
    // ----------------------------------------------------------------------------------

    // The mute and port records are BrnGui::GuiMuteDac (X360 id 88, one byte) and BrnGui::GuiEventSetPlayer0ControllerPort
    // (DWARF BrnGuiEventTypeDefs.h:817, X360 id 143, one word), the types ARTIST's OutputGuiEvent<> instances 0x82476BB0 /
    // 0x82476D88 name; BrnGuiDemangledEventTypes.h homes them.
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiMuteDac>) == 16),
                  "ARTIST event 88 channel-40 record is {1,88,12}+1");
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventSetPlayer0ControllerPort>) == 16),
                  "ARTIST event 143 channel-40 record is {4,143,12}+4");


}   // anonymous namespace
}   // namespace BrnGui

// ==================================================================================
namespace BrnGui
{
    // ⭐ RECOVERED 2026-08-16 (boot audit F-P8b-13). The legal-screen static resource list
    // (.rdata @0x82F25CEC, count @0x82F25CF4 = 1) read out of the decrypted XEX: the single
    // entry is the title screen's own apt, id 128 "Title_Screen02" (name via off_82F278E0),
    // type 4 = E_GUI_RESOURCETYPE_APT. With the table empty, GetResourcesToLoad handed the
    // loader nothing and OnLeave's UnloadResources dropped nothing.
    CgsGui::sResourceTuple       BootLegal::maResourcesToLoad[1] =
    {
        { 128u, CgsGui::E_GUI_RESOURCETYPE_APT },   // Title_Screen02
    };
    u32                          BootLegal::muNumResourcesToLoad  = 1u;

    // The seven events OnEnter registers (DWARF BrnBootLegal.cpp:42 / :54): dword_8205AAD0.
    const s32                    BootLegal::maiEventToObserve[7] = { 6, 143, 510, 64, 567, 190, 189 };
    const s32                    BootLegal::miNumEventsObserved  = 7;

    // DWARF BrnBootLegal.cpp:63..:72, in ARTIST's .rdata order: 3.0f 0x8205AAF0, the six component names
    // 0x8205AAF4..0x8205AB78, 25.0f 0x8205AB7C (Update reaches the first float from the second, -0x8C, so the
    // names lie between them; they fill DWARF's lines :64..:69).
    const f32  COPYRIGHT_DELAY_TIME = 3.0f;
    const char BootLegal::macHDCompAnimatorName[18]         = "HDCompAnimator_mc";
    const char BootLegal::macESRBAnimatorName[10]           = "esrb_anim";
    const char BootLegal::macPressStartCompAnimatorName[30] = "StartMessageAnimatorComponent";
    const char BootLegal::macBackgroundAnimatorName[28]     = "BackgroundAnimatorComponent";
    const char BootLegal::macSelectionMenuAnimatorName[31]  = "SelectionMenuAnimatorComponent";
    const char BootLegal::macSelectionMenuName[9]           = "MenuItem";
    const f32  ATTRACT_DELAY_TIME   = 25.0f;
    const u32  ATTRACT_MOVIE_COUNT  = 1;
    const char* macAttractVideoName[ATTRACT_MOVIE_COUNT] = { "attract" };   // 0x82F25D08 (.data)

    // ------------------------------------------------------------------ OnEnter @ 0x82477028
    void BootLegal::OnEnter()
    {
        // Reset the cache + stage bookkeeping (the X360 zeroes this+0x48 and this+0x38).
        meUpdateStage = E_STAGE_WAIT_CACHE;
        mpGuiCache    = 0;

        // Observe the 7 boot GUI events.
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // Post the three boot-setup command records onto the out-queue (mpStateInterface+0xC):
        //   ch 41 (view-state) GuiEvent<214> { 1, 214, 12 } flag 0     (16 bytes)
        //   ch 40 (gui-out)    GuiEvent<20>  { 1, 20, 12 }            (16 bytes)
        //   ch 41 (view-state) GuiEvent<25>  { 8, 25, 12, 0, 1.0f }   (20 bytes)
        // DWARF locals lHideBoostBarEvent (cpp:103) / lClearScreen (cpp:112); the id-20 record
        // between them is the header-inline StateInterface::StopLoadingScreen.
        GuiEventShowHideBoostBar lHideBoostBarEvent;
        lHideBoostBarEvent.mbShow = false;
        mpStateInterface->OutputViewState(lHideBoostBarEvent);
        mpStateInterface->StopLoadingScreen();
        CgsGui::GuiEventClearScreenSet lClearScreen;
        lClearScreen.meClearScreen = CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_ACTIVE;
        lClearScreen.mfAlpha       = 1.0f;
        mpStateInterface->OutputViewState(lClearScreen);

        // Build the five apt animator components + the title-screen menu (the X360 calls each
        // component's vtable Construct; here we call CgsGui::GuiComponent::Construct by name).
        mHDCompAnimator.Construct(macHDCompAnimatorName, mpStateInterface, 0);
        mEsrbAnimator.Construct(macESRBAnimatorName, mpStateInterface, 0);
        mStartMessageAnimator.Construct(macPressStartCompAnimatorName, mpStateInterface, 0);
        mBackgroundAnimator.Construct(macBackgroundAnimatorName, mpStateInterface, 0);
        mSelectionMenuAnimator.Construct(macSelectionMenuAnimatorName, mpStateInterface, 0);
        mSelectionMenu.Construct(macSelectionMenuName, mpStateInterface, KI_NUM_MENU_ENTRIES, 0, 0xFFFFFFFFu);   // li r8,-1; clrldi

        // Initial state: idx 0, no sign-out, wait-for-start armed, stage timer 0.
        muCurrentAttractMovieIdx = 0;
        mbSignOutPending         = false;
        mbWaitForStartPressed    = true;
        mfStageStartTime         = 0.0f;

        // A soft reboot that is NOT an invite reboot pops the "you were signed out" overlay and
        // posts a sign-out command (GuiEvent<88> { 1, 88, 12 } flag 1, ch 40).
        if (gpBurnoutGame->HasGameBeenSoftRebooted() &&
            !gpBurnoutGame->HasGameBeenRebootedDueToInvite())
        {
            GuiOverlayRequest lOverlay;
            lOverlay.Construct("SignOut");
            mpStateInterface->OutputGuiEvent(lOverlay);
            GuiMuteDac lMuteDac;
            lMuteDac.maData[0] = 1;
            mpStateInterface->OutputGuiEvent(lMuteDac);
        }
    }

    // ------------------------------------------------------------------ OnLeave @ 0x82477E28
    void BootLegal::OnLeave()
    {
        // Post the leave view-state command (GuiEvent<25> { 8, 25, 12, 1, 1.0f }, ch 41, size 20 --
        // 0x82477E3C li r28,1 feeds the reserved dword, unlike OnEnter's {..,0,1.0f} post),
        // tear down the menu component (menu vtable +0x18 == slot 6 == MenuComponent::Clear), then
        // unregister the observed events.
        {
            CgsGui::GuiEventClearScreenSet lClearScreen;   // DWARF cpp:543
            lClearScreen.meClearScreen = CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_INACTIVE;
            lClearScreen.mfAlpha       = 1.0f;
            mpStateInterface->OutputViewState(lClearScreen);
        }
        mSelectionMenu.Clear();
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // Post the second leave command, StateInterface::PlayAptMovie("", 1): the GuiEventPlayAptMovie record
        // { 8, 18, 12, "", 1 } on the view-state channel (DWARF OnLeave calls PlayAptMovie, as BootVideos does).
        mpStateInterface->PlayAptMovie("", 1);

        // Unload the legal screen's resources from the cache and clear its expected apt list.
        if (mpGuiCache != 0)
            mpGuiCache->UnloadResources(maResourcesToLoad, muNumResourcesToLoad);
        if (mpGuiCache != 0)
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
    }

    // ------------------------------------------------ DisplaySelectionMenu @ 0x82475C20
    void BootLegal::DisplaySelectionMenu()
    {
        // Lay out the 2-entry menu and set each row's localisation-key text.
        mSelectionMenu.SetupMenu(KI_NUM_MENU_ENTRIES, true);
        for (s32 liIndex = 0; liIndex != KI_NUM_MENU_ENTRIES; ++liIndex)   // `!=`: ARTIST 0x82475C74 bne
            mSelectionMenu.SetText(liIndex, KAAC_MENU_TEXT[liIndex]);
        mSelectionMenu.Update();                        // (*(*menu + 0x14))(menu) == slot 5

        // FLAG: the apt-view boundary. AddOutputAptViewState hands the transition to the apt
        // engine (a CgsGui::GuiComponent boundary); do NOT body the apt engine here.
        mStartMessageAnimator.AddOutputAptViewState("apt_Transition", "transout", false);  // this+0x170
        mSelectionMenuAnimator.AddOutputAptViewState("apt_Transition", "transin", false);  // this+0x288
    }

    // ------------------------------------------------ UpdateSelectionMenu @ 0x82473978
    void BootLegal::UpdateSelectionMenu(s32 liAction)
    {
        // X360 @0x82473978: 41 -> menu vtable +0x38, 42 -> +0x34. ⚠️ THE TWO CALLS WERE
        // SWAPPED HERE: on a BrnGui::MenuComponent the component vtable's slot 14 (+0x38) is
        // HighlightPrevious and slot 13 (+0x34) is HighlightNext -- attested by the sibling
        // MenuComponent consumer BrnGui::CrashNavEnterOnline (BrnCrashNavEnterOnline_wI_04
        // .cpp:171, same slots, same class) and consistent with every other 41/42 consumer
        // (41 == previous). It was invisible because this menu has TWO rows and wraps.
        if (liAction == E_GAMEINPUTACTIONS_GUI_UP)
            mSelectionMenu.HighlightPrevious();          // vtable slot 14 (lwz 0x38)
        else if (liAction == E_GAMEINPUTACTIONS_GUI_DOWN)
            mSelectionMenu.HighlightNext();              // vtable slot 13 (lwz 0x34)

        // Read the highlighted row straight off the menu's SelectableGroup (the X360 reads its
        // cached +0x3BD copy of this).
        mSelectionMenu.Update();                        // (*(*menu + 0x14))(menu) == slot 5

        // Re-add the background's apt view state for the now-selected entry ("Normal"/"BeatTheTeam").
        // FLAG: the apt-view boundary (see DisplaySelectionMenu).
        mBackgroundAnimator.AddOutputAptViewState(           // this+0x1FC
            "apt_Transition", KAAC_MENU_VIEW_STATE[mSelectionMenu.GetHighlightedIndex()], false);
    }

    // ------------------------------------------------------------------ Update @ 0x82477270
    void BootLegal::Update()
    {


        // DWARF BrnBootLegal.cpp:159..:165: the function-scope locals, in this order.
        const CgsModule::Event* lpEvent;
        s32  liEventSize;
        s32  liEventId;
        bool lbKeyPressed    = false;   // a START / SELECT action arrived this frame
        bool lbVideoFinished = false;   // a 510 (video-finished) event arrived this frame
        bool lbStartPressed  = false;   // a START action arrived this frame
        bool lbDoneLoading   = false;   // the cache reported its resources loaded this frame

        // ---- Drain the in-queue, accumulating the per-frame flags. ----
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
                if (meUpdateStage == E_STAGE_WAIT_CACHE)
                {
                    const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);   // DWARF cpp:178
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in BootLegal::Update", CGS_ARTIST_FILE, 198);
                    mpGuiCache = lpCacheEvent->mpCachePointer;
                    if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
                    {
                        const CgsGui::sResourceTuple lSaveLoadResourceTuple = {E_GUI_RESOURCEID_APT_SAVELOAD, CgsGui::E_GUI_RESOURCETYPE_APT};   // DWARF cpp:185
                        mpGuiCache->EnsureResourceIsLoaded(lSaveLoadResourceTuple);
                        lbDoneLoading = true;
                    }
                }
                break;

            case KI_EVENT_RESOURCE_READY:
                mbWaitForStartPressed = true;
                break;

            case KI_EVENT_VIDEO_FINISHED:
                lbVideoFinished = true;
                break;

            case KI_EVENT_OVERLAY_OPENED:
            {
                // 190: a sign-out overlay opened -- if it is the SignOut overlay, flag it.
                const GuiOverlayShowingNotification* lpOverlayEvent =
                    static_cast<const GuiOverlayShowingNotification*>(lpEvent);   // DWARF cpp:211
                if (CgsIDCompress("SignOut") == lpOverlayEvent->GetOverlayID())
                {
                    mbSignOutPending = true;
                }
                break;
            }

            case KI_EVENT_OVERLAY_COMPLETE:
            {
                // 189: the SignOut overlay closed -- clear the flag and reset the stage timer.
                const GuiOverlayCompleteEvent* lpCompleteEvent =
                    static_cast<const GuiOverlayCompleteEvent*>(lpEvent);   // DWARF cpp:223
                if (CgsIDCompress("SignOut") == lpCompleteEvent->mOverlayId
                    && lpCompleteEvent->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
                {
                    mfStageStartTime = mpGuiCache->GetTime();
                    mbSignOutPending = false;
                }
                break;
            }

            case KI_EVENT_ACTION_A:
            case KI_EVENT_ACTION_B:
            {
                const CgsGui::GuiEventControllerInputPressed* lpControllerPressedEvent =
                    static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);   // DWARF cpp:239
                if (lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_START ||
                    lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                {
                    lbKeyPressed = true;
                }
                else if ((lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_UP ||
                          lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_DOWN) &&
                         meUpdateStage == E_STAGE_MENU_ACTIVE)
                {
                    UpdateSelectionMenu(lpControllerPressedEvent->miButtonId);
                }

                // The START button also feeds the press-start path, through event 143's arm: ARTIST keeps one
                // store for both (0x82477638, the jump table's target for 143).
                if (lpControllerPressedEvent->miButtonId != E_GAMEINPUTACTIONS_GUI_START)
                {
                    break;
                }
            }
            // fall through

            case KI_EVENT_START:
                lbStartPressed = true;
                break;

            default:
                CGS_FAIL_AT("Unexpected event in IntroHudState::Update", CGS_ARTIST_FILE, 293);
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // ---- The stage machine (X360 switch on this+0x48). ----
        switch (meUpdateStage)
        {
        case E_STAGE_WAIT_CACHE:
            if (lbDoneLoading)
            {
                meUpdateStage = E_STAGE_START_MOVIE;
                mpInGuiEventQueue->Clear();
                return;
            }
            break;

        case E_STAGE_START_MOVIE:
            // Register the 5 apt components as "expected" with the cache, play the title-screen
            // apt movie + the menu-stream music, and (on a non-invite soft reboot) mute the DAC.
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_HUD, mHDCompAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_HUD, mEsrbAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_HUD, mStartMessageAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_HUD, mBackgroundAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_HUD, mSelectionMenuAnimator.GetName());

            {
                GuiEventBlackOverlayFadeIn lFadeInRequest;   // DWARF cpp:301
                mpStateInterface->OutputGuiEvent(lFadeInRequest);
            }
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_TITLE_SCREEN], 1);   // 0x82F278E0 + 0x200

            {
                // GuiEventPlayMusicOnMenuStream { hash = MakeHash("GunsAndRoses") } (ch via OutputGuiEvent).
                CgsGui::GuiEventPlayMusicOnMenuStream lMusic;
                lMusic.mName = CgsSound::Playback::Name(KPC_MENU_MUSIC_STREAM_NAME);
                lMusic.mbRewardsScreenCredits = false;
                lMusic.mbOverrideCustomSoundtracks = false;
                mpStateInterface->OutputGuiEvent(lMusic);
            }

            if (gpBurnoutGame->HasGameBeenSoftRebooted() &&
                !gpBurnoutGame->HasGameBeenRebootedDueToInvite())
            {
                GuiMuteDac lMute;
                lMute.maData[0] = 0;
                mpStateInterface->OutputGuiEvent(lMute);
            }

            meUpdateStage = E_STAGE_FADE_IN;
            break;

        case E_STAGE_FADE_IN:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 363);
            // Wait until every expected apt component has initialised, then fade the HD composite
            // in (unless already faded) and show/hide the ESRB panel.
            if (!mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
                break;

            // ARTIST selects the ESRB panel from the actual SKU, and the HD composite
            // from the cache video-mode flag.
            if (!mpGuiCache->IsHighDefinition())
                mHDCompAnimator.Run("transin");  // this+0x58
            if (mpGuiCache->GetSku() == CgsLanguage::E_SKU_US)
                mEsrbAnimator.Run("visible");
            else
                mEsrbAnimator.Run("invisible"); // this+0xE4

            mfStageStartTime = mpGuiCache->GetTime();
            meUpdateStage    = E_STAGE_WAIT_START;
            break;

        case E_STAGE_WAIT_START:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 393);
            // Hold for the wait-start dwell unless a sign-out is up, then post the
            // GuiEvent<90> command and advance.
            if (mbSignOutPending ||
                mpGuiCache->GetTime() <= (mfStageStartTime + COPYRIGHT_DELAY_TIME))
                break;
            {
                CgsGui::GuiEvent<90> lEvent;   // DWARF cpp:376 `GuiEvent<91> lEvent` (PS3 id)
                mpStateInterface->OutputGuiEvent(lEvent);
            }
            meUpdateStage = E_STAGE_PRESTART_OR_IDLE;
            break;

        case E_STAGE_PRESTART_OR_IDLE:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 416);
            // If start was already pressed -- or the cache forces it via *(cache+77578)/
            // *(cache+77579) (0x82477A1C / 0x82477A2C) -- transin the start message and jump
            // to the menu path; otherwise idle until the attract timeout, then play the attract loop.
            if (mbWaitForStartPressed == true || mpGuiCache->GetPlayerSignInReported() ||
                mpGuiCache->GetPlayerSignOutReported())
            {
                mStartMessageAnimator.Run("transin");   // this+0x170
                meUpdateStage = E_STAGE_START_PRESSED;
                break;
            }
            if (mbWaitForStartPressed &&
                mpGuiCache->GetTime() > (mfStageStartTime + ATTRACT_DELAY_TIME))
            {
                // -> begin the attract loop (LABEL_64): play the empty-name apt + reset the idx.
                CGS_ASSERT_AT(mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_FILE, 430);
                mpStateInterface->PlayAptMovie("", 1);
                muCurrentAttractMovieIdx = 0;
                meUpdateStage = E_STAGE_ATTRACT_PREPARE;
            }
            break;

        case E_STAGE_ATTRACT_PREPARE:
            // Prepare + play the attract video, then wait for it to finish.
            {
                CgsGui::GuiEventPlayMusicOnMenuStream lMusic;
                lMusic.mName = CgsSound::Playback::K_NULL_NAME;
                lMusic.mbRewardsScreenCredits = false;
                lMusic.mbOverrideCustomSoundtracks = false;
                mpStateInterface->OutputGuiEvent(lMusic);

                // The X360 Prepare()s a MovieManager VideoDefinition and fills its video
                // resource id (CgsResource::ID::HashString(attractName)) + sound name
                // (MakeHash) from the attract table entry off_82F25D08[idx], then posts the
                // def as GuiEventPlayVideo. Post the typed BrnGui::GuiEventPlayVideo with
                // that id -- the reconstructed MovieManager's 508 record (BootVideos' proven
                // path); the def rect/crossfade defaults match, the sound-stream name is the
                // same follow-on as BootVideos. (The prior raw 112-byte def was never filled
                // -- a garbage id that hung the manager, killing press-start after the 25s
                // attract timeout.)
                CGS_ASSERT_AT(muCurrentAttractMovieIdx < ATTRACT_MOVIE_COUNT, "muCurrentAttractMovieIdx<ATTRACT_MOVIE_COUNT", CGS_ARTIST_FILE, 453);
                BrnGui::GuiEventPlayVideo lPlay;
                lPlay.mVideo.Prepare();
                lPlay.mVideo.mVideoResourceId.Construct(macAttractVideoName[muCurrentAttractMovieIdx]);
                // ARTIST 0x82477B48..50 stores the sound-name hash alongside the
                // resource id. A null sound name requests a stop instead of audio.
                lPlay.mVideo.mSoundStreamName = CgsSound::Playback::Name(macAttractVideoName[muCurrentAttractMovieIdx]);
                lPlay.mVideo.mbKeepMemoryWhenFinished = false;
                mpStateInterface->OutputGuiEvent<BrnGui::GuiEventPlayVideo>(lPlay);
            }
            meUpdateStage = E_STAGE_ATTRACT_PLAYING;
            break;

        case E_STAGE_ATTRACT_PLAYING:
            // On finish, advance the attract index (and loop). On a back/stop, stop the video.
            if (lbVideoFinished)
            {
                ++muCurrentAttractMovieIdx;
                meUpdateStage = (muCurrentAttractMovieIdx < ATTRACT_MOVIE_COUNT) ? E_STAGE_ATTRACT_PREPARE
                                                                                 : E_STAGE_START_MOVIE;
            }
            if (lbKeyPressed)
            {
                // X360: Prepare a def + post the stop record. The reconstructed MovieManager's
                // 509 record is the typed BrnGui::GuiEventStopVideo (immediate-stop flag clear,
                // the def-stop default).
                BrnGui::GuiEventStopVideo lStop;
                lStop.mVideo.Prepare();
                mpStateInterface->OutputGuiEvent<BrnGui::GuiEventStopVideo>(lStop);
                mpInGuiEventQueue->Clear();
                return;
            }
            break;

        case E_STAGE_START_PRESSED:
            // Start pressed: open the selection menu (and, if the BeatTheTeam DLC is enabled,
            // build it immediately) -- otherwise fall through to the attract / accept logic.
            if (lbStartPressed == true)
            {
                meUpdateStage = E_STAGE_MENU_ACTIVE;
                if (BrnResource::g_DLCFeatureAvailability.mBeatTheTeamGame.IsAvailable())
                {
                    DisplaySelectionMenu();
                    mpInGuiEventQueue->Clear();
                    return;
                }
            }
            else if (mbWaitForStartPressed &&
                     mpGuiCache->GetTime() > (mfStageStartTime + ATTRACT_DELAY_TIME))
            {
                CGS_ASSERT_AT(mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_FILE, 509);
                mpStateInterface->PlayAptMovie("", 1);
                muCurrentAttractMovieIdx = 0;
                meUpdateStage = E_STAGE_ATTRACT_PREPARE;
                break;
            }
            // An invite reboot routes the saved player-0 controller port back out, then clears.
            if (gpBurnoutGame->HasGameBeenRebootedDueToInvite())
            {
                const BrnHW::System360HW* lpSoftRebootData = gpBurnoutGame->GetSoftRebootData();
                CGS_ASSERT_AT(lpSoftRebootData != 0, "lpLaunchData", CGS_ARTIST_FILE, 527);
                GuiEventSetPlayer0ControllerPort lPort;
                lPort.miPort = static_cast<u32>(lpSoftRebootData->mLaunchData.mdwUserIndex);
                mpStateInterface->OutputGuiEvent(lPort);
                mpInGuiEventQueue->Clear();
                return;
            }
            // fall through to the shared accept handler.
            /* fallthrough */

        case E_STAGE_MENU_ACTIVE:
            // The accept handler (LABEL_85): on a back/accept action, post the accept commands,
            // play the accept sound, latch the chosen DLC mode, and advance to the dwell stage.
            if (lbKeyPressed == true)
            {
                GuiEventBlackOverlayFadeOut lFadeInRequest;   // DWARF cpp:467 (the local keeps the FadeIn spelling)
                mpStateInterface->OutputGuiEvent(lFadeInRequest);
                mfAcceptTime = mpGuiCache->GetTime();

                {
                    BrnGui::GuiAudioTriggerEvent lAudio;
                    lAudio.Construct(7, "", "Accept", "");
                    mpStateInterface->OutputGuiEvent<BrnGui::GuiAudioTriggerEvent>(lAudio);
                }

                if (BrnResource::g_DLCFeatureAvailability.mBeatTheTeamGame.IsAvailable() && mSelectionMenu.GetHighlightedIndex() == 1)
                    BrnResource::g_DLCFeatureAvailability.mBeatTheTeamGame.SetEnabledState(true);

                meUpdateStage = E_STAGE_ACCEPT_DWELL;
                CgsGui::GuiEvent<71> lResumePreparingWorldEvent;   // DWARF cpp:193
                mpStateInterface->OutputGuiEvent(lResumePreparingWorldEvent);
                mpInGuiEventQueue->Clear();
                return;
            }
            mpInGuiEventQueue->Clear();
            return;

        case E_STAGE_ACCEPT_DWELL:
            // After the accept dwell, post the final load command and advance to ACCEPTED.
            if ((mpGuiCache->GetTime() - mfAcceptTime) <= 0.5f)
                break;
            {
                CgsGui::GuiEvent<70> lEvent;   // DWARF cpp:511
                mpStateInterface->OutputGuiEvent(lEvent);
            }
            meUpdateStage = E_STAGE_ACCEPTED;
            break;

        default:
            break;
        }

        mpInGuiEventQueue->Clear();
    }
}
