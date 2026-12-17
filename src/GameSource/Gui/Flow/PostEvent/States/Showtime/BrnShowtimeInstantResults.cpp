// ===================================================================================
// BrnGui::ShowtimeInstantResultsState  -- the post-event SHOWTIME instant-results screen
//   TU: GameSource/Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.cpp
//
// ⭐⭐ A finished showtime session hands over to this state. The load-bearing body is Update's
// E_RESULTS_STATE_LOADING_RESOURCES arm:
//
//     mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[217], 3);
//
// That single call is what puts the screen on the display. Everything else here fills it in.
//
// RECONSTRUCTED FROM THE X360 ASM (15 bodies; addresses are ARTIST):
//   OnEnter                  @0x824C5D28   OnLeave              @0x824C5FD8
//   Update                   @0x824DFB48   UpdateSubstate       @0x824DC3C8
//   HandleIncomingEvents     @0x824D5A78   HandleAptTriggers    @0x824B4A58
//   AppendExpectedComponents @0x824B4998   SetupComponents      @0x824B4B00
//   SetupTotalling           @0x824BB548   SetupSummary         @0x824B4BC0
//   UpdateEventResults       @0x824D6008   UpdateScoreTotalling @0x824C60B8
//   TickSubstateAndEndIfDone @0x824B4C40   TriggerExitResults   @0x824C6430
//   CalculateMultiplier      @0x824B4D60
// plus the three that were already here (GetNextSubstate @0x824B3B30, ResetStateTimer
// @0x824B3BD0, SetMultiplierText @0x824B3C38).
//
// ⛔ CORRECTION TO THE PREVIOUS REVISION OF THIS FILE -- ResetStateTimer was WRONG, and it
// was wrong in a way no gate could see. It read `mabSubStateFlags[0]` (the bool at +0xA7C)
// where the X360 reads `meActiveSubState` (the int at +0xA78):
//     0x824B3BD0  lwz  r11, 0xA78(r3)      <-- an lwz of a WORD at 0xA78, not an lbz at 0xA7C
//     0x824B3BD4  cmpwi cr6, r11, 0
// The consequence was not cosmetic. OnEnter leaves meActiveSubState == -1 and
// mabSubStateFlags[0] == false, so the old code took the "prime the timer" branch on entry
// and the new one takes the "zero it" branch -- and once UpdateSubstate advances to
// E_ACTIVE_SUBSTATE_EVENT_DONE (1) the old code would keep re-priming a timer the console
// zeroes. The X360's own inlined copy of ResetStateTimer at the tail of OnEnter
// (0x824C5F50, same lwz 0xA78) is the second, independent attestation.
// ===================================================================================
#include "GameSource/Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SnPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStream
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::Event
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // PlayAptMovie / Register
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"  // GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // ParameterFormatType
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiEventShowHideSatNav / BoostBar / Hud
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"          // EPadButton
#include "GameSource/GameState/BrnGameStateSharedIO.h"  // EGameModeType (the mode asserts)

#include <cstring>   // strcmp (HandleAptTriggers' component-name matching)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.cpp".

namespace BrnGui
{
    // The tuning globals (DWARF BrnShowtimeInstantResults.cpp:37..43, namespace BrnGui; the dump
    // marks every const `extern const` and these six carry neither `const` nor `extern`, i.e.
    // internal linkage, hence `static`). ARTIST keeps all six in writable .data
    // 0x82F26BA0..0x82F26BB4. The two ints are plain globals: ARTIST loads them
    // (HandleIncomingEvents 0x824D5CF8 `lwz`, UpdateScoreTotalling 0x824C62C4 `lwz` + `divw`).
    // Internal linkage is what lets the compiler address the three floats off the last int in
    // UpdateScoreTotalling (ARTIST 0x824C610C..0x824C6198 `addi r11,r11,0x6bb4 ; lfs -0xc/-8/-4(r11)`).
    static int32_t   KI_NUM_CRASH_EXTENSIONS_ALLOWED   = 3;      // 0x82F26BA0
    static f32       KF_CRASH_EXTENSION                = 2.0f;   // 0x82F26BA4
    static f32       KF_TIME_FOR_DISTANCE_DOLLARS      = 8.0f;   // 0x82F26BA8
    static f32       KF_TIME_FOR_DISTANCE_BANKING      = 6.0f;   // 0x82F26BAC
    static f32       KF_TIME_FOR_MULTIPLIER_BANKING    = 3.0f;   // 0x82F26BB0
    static int32_t   KI_SCORE_MULTIPLIER_BANKING_SPEED = 120;    // 0x82F26BB4

    namespace
    {
        // The state's inbound GUI queue. CgsGui::State only holds an INCOMPLETE
        // `InputBuffer::GuiEventQueue*`, so the concrete queue type has to be named here to
        // drain it; <18432,16> is the committed GUI queue shape and this is the house idiom
        // (identical typedef and cast in BrnOfflineInstantResults.cpp:1324).
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // ---- observed event ids -----------------------------------------------------------
        // maiEventToObserve[7] @0x82065B74, READ OUT OF THE IMAGE with tools/re/x360rd.py (the
        // IDA export set is function-only, so no data symbol carries it):
        //     {21, 6, 44, 64, 322, 269, 81}
        // TWO INDEPENDENT CHECKS ON THE EXTENT: (a) the DWARF declares
        // `miNumEventsObserved = 7` (BrnShowtimeInstantResults.cpp:56) and both
        // RegisterForEvents (OnEnter) and UnRegisterForEvents (OnLeave) pass a literal 7;
        // (b) the three floats immediately BELOW the array at 0x82065B68/6C/70 are exactly
        // KF_TOTALLING/SUMMARY/TRANS_OUT_DURATION (10.0 / 3.0 / 1.0), i.e. the array's lower
        // bound is closed by known data too.
        // ⚠️ EVENT 109 IS HANDLED BUT NOT REGISTERED. HandleIncomingEvents has a real arm for
        // id 109 (the "everyone has finished" -> ADVANCE path) that is not in this list. That
        // is the console's own shape, not a transcription slip -- do not "fix" the table.

        // ---- GUI event ids used by name below ---------------------------------------------
        const s32 KI_EVENT_NETWORK_DISCONNECT   = 44;
        const s32 KI_EVENT_ALL_PLAYERS_FINISHED = 109;
        const s32 KI_EVENT_SHOWTIME_SWITCH      = 269;
        const s32 KI_EVENT_STOP_MODE            = 322;

        // GuiEventLeavePostEvent (292, 0x124) is the post-event TEARDOWN, the same event the
        // offline results screen posts on its way out.
        // The state-output channel every OutputGuiEvent<T> body passes (`li r5, 0x28`).

        // The FSM this screen hands the HUD flow back to when the session was OFFLINE
        // showtime. Spelled exactly as the image's literal at the CgsIDCompress call site
        // (off_820654E8); CgsIDCompress is case-folding, so it agrees with the "BrnFBFsm"
        // spelling BridgeGameToGui uses for the same id.

        // The apt movie this screen plays. 217 is "Results" -- the same movie the OFFLINE
        // results screen plays, and also maResourcesToLoad[0]. Update's asm reads it as
        // off_82F27C44, which is gGuiResourceIdentifier (off_82F278E0) + 0x364 bytes ==
        // + 217 entries; the resource table itself says 217 a second time.

        // ---- component names (X360 string literals at the Construct call sites) -----------
        // ⚠️ Only the names an OnEnter Construct actually passes are defined here. The DWARF
        // also declares KAC_MAIN_BG_ICON_NAME (char[11]), KAC_SECOND_RESULTS_ICON_NAME
        // (char[18]) and KAC_TOTAL_SCORE_ICON_NAME -- nothing in the ARTIST build's emitted
        // code references them, so their contents are NOT recoverable and are not invented.
        // The DWARF array lengths corroborate every name below (KAC_RESULTS_ICON_NAME is
        // char[6] == "Medal", KAC_FINISHED_TEXT_NAME char[9] == "Finished",
        // KAC_MULTIPLIER_SYMBOL_NAME char[11] == "ShowtimeEx"; the two char[13] slots are
        // told apart by WHICH member each Construct targets, not by length).

        // off_82F26BD4 .. unk_82F26BE0 -- three const char* read out of the image
        // (0x82065268 / 0x8206525C / 0x82065250). The loop bound IS the end address, so the
        // extent is the data's own, not a guess: (0x82F26BE0 - 0x82F26BD4) / 4 == 3.

        // ---- localisation ids (BrnShowtimeInstantResults.cpp:88..93) ----------------------
        // ⭐ Every one of these constants holds its OWN identifier as its value, and the DWARF
        // proves it independently: it declares KAC_SHOWTIME_OVER as char[18] and the literal
        // "KAC_SHOWTIME_OVER" is 18 bytes with its NUL; char[19] / "KAC_SHOWTIME_SCORE";
        // char[32] / "KAC_SHOWTIME_DISTANCE_IN_METRES"; char[39] /
        // "KAC_SHOWTIME_DAMAGE_WITHOUT_MULTIPLIER". Six for six.

        // ---- apt icon states the count-up drives (X360 string literals) --------------------

        // ---- audio triggers ----------------------------------------------------------------
        // Action 7 is the same action byte every GuiAudioTriggerEvent::Construct site in the
        // tree passes; the component name is the empty string (&unk_820046A7 -- the image byte
        // there is 0, read not assumed).
        const s32  KI_AUDIO_ACTION                 = 7;

        // flt_820DB5A8 -- metres to yards. The image word is 0x3F8BFB85 == 1.0936133f, which
        // is the standard conversion to five places, so the identification is arithmetic
        // rather than a reading of intent.
        const f32 KF_METRES_TO_YARDS = 1.0936133f;

        // The SnPrintf scratch SetupSummary formats the base score into (X360 sp+0x50, 64
        // bytes, with index 63 explicitly cleared).
        const u32 KU_SCORE_TEXT_LEN = 64;
    }
    const s32 ShowtimeInstantResultsState::miNumEventsObserved = 7;

    const s32 ShowtimeInstantResultsState::maiEventToObserve[7] = {
             21,    // CgsGui::GuiEventAptTrigger              -> HandleAptTriggers
              6,    // CgsGui::GuiEventControllerInputPressed  (observed; no arm in this build)
             44,    // network disconnect                      -> SetDoDisconnectPopup + DISCONNECT
             64,    // the GuiCache-is-ready event             -> latch mpGuiCache + copy results
            322,    // stop mode                               -> DISCONNECT or TriggerExitResults
            269,    // online-showtime switch                  -> re-post on the out queue
             81,    // car-select start (online)               -> TO_ON_CARSEL
        };

    const char ShowtimeInstantResultsState::KAC_RESULTS_ICON_NAME[6] = "Medal";
    const char ShowtimeInstantResultsState::KAC_FINISHED_TEXT_NAME[9] = "Finished";
    const char ShowtimeInstantResultsState::KAC_TOTAL_SCORE_TEXT_NAME[13] = "TargetResult";
    const char ShowtimeInstantResultsState::KAC_MULTIPLIER_TEXT_NAME[13] = "ShowtimeMult";
    const char ShowtimeInstantResultsState::KAC_MULTIPLIER_SYMBOL_NAME[11] = "ShowtimeEx";
    const char* ShowtimeInstantResultsState::KAC_HELPITEM_NAMES[3] = {
            "HelpItem1", "HelpItem2", "HelpItem3",
        };
    const char ShowtimeInstantResultsState::KAC_SHOWTIME_OVER[18] = "KAC_SHOWTIME_OVER";
    const char ShowtimeInstantResultsState::KAC_SHOWTIME_SCORE[19] = "KAC_SHOWTIME_SCORE";
    const char ShowtimeInstantResultsState::KAC_SHOWTIME_DAMAGE_WITHOUT_MULTIPLIER[39] = "KAC_SHOWTIME_DAMAGE_WITHOUT_MULTIPLIER";
    const char ShowtimeInstantResultsState::KAC_SHOWTIME_DISTANCE_IN_METRES[32] = "KAC_SHOWTIME_DISTANCE_IN_METRES";


    // ---- static resource list ---------------------------------------------------------------
    // The three apt packages the results screen loads (read from the image).
    CgsGui::sResourceTuple       ShowtimeInstantResultsState::maResourcesToLoad[] =
        { { 217, CgsGui::E_GUI_RESOURCETYPE_APT }, { 70, CgsGui::E_GUI_RESOURCETYPE_APT },
          {  55, CgsGui::E_GUI_RESOURCETYPE_APT } };
    u32       ShowtimeInstantResultsState::muNumResourcesToLoad = 3;

    // X360 .rdata durations (loaded by ResetStateTimer for the TOTALLING/SUMMARY/LEAVING cases).
    const f32 ShowtimeInstantResultsState::KF_TOTALLING_DURATION = 10.0f;   // cpp:33, flt_82065B68
    const f32 ShowtimeInstantResultsState::KF_SUMMARY_DURATION   =  3.0f;   // cpp:34, flt_82065654
    const f32 ShowtimeInstantResultsState::KF_TRANS_OUT_DURATION =  1.0f;   // cpp:35, flt_82001C98

    // =======================================================================================
    //  Lifecycle
    // =======================================================================================

    // ---------------------------------------------------------------------------------------
    // OnEnter  @0x824C5D28  (cpp:112)
    // Register for the seven observed events, seed the whole scalar tail, take the sat-nav /
    // boost bar / HUD off the display, then construct the six screen components. The tail is
    // an INLINED ResetStateTimer (0x824C5F50 onward is character-for-character the standalone
    // body at 0x824B3BD0), preceded by the one store the inline does not cover,
    // miCurrentMultiplier = 0.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache       = 0;
        meCurrentState   = E_RESULTS_STATE_UNLOADED;
        meActiveSubState = E_ACTIVE_SUBSTATE_EVENT_NONE;

        for (s32 liSubState = 0; liSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT; ++liSubState)
            mabSubStateFlags[liSubState] = false;

        // DONE is always reachable; RESULTS is raised by Update once the components report in.
        mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_DONE] = true;

        meSubStateState  = E_SUBSTATE_INVALID;
        meTotallingStage = E_TOTALLING_SUBSTATE_INVALID;

        // ---- three state-interface events, posted before any component exists ---------------
        // Identical shapes to the offline results screen's, and decoded the same way:
        //   {12, 213, 12} + 3 words on channels 41 AND 42 -> GuiEventShowHideSatNav, i.e.
        //        OutputViewState then OutputInternalState of the same object. Payload words
        //        are (1, 0.0f, 0) == (E_MAPTYPE_GPS, no fade, DO NOT SHOW).
        //   {1, 214, 12} + 1 byte on channel 41 -> GuiEventShowHideBoostBar, byte 0 == hide.
        //   {1, 148, 12} + 1 byte on channel 40 -> GuiEventShowHideHud, byte 0 == hide.
        // ⭐ The third one is why this screen was invisible in a different sense than the
        // wave brief assumed: the state hides the in-game HUD on entry, so if it then draws
        // nothing the frame is genuinely emptier than the control's, not merely unchanged.
        GuiEventShowHideSatNav lHideSatNav;
        lHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
        mpStateInterface->OutputViewState(lHideSatNav);
        mpStateInterface->OutputInternalState(lHideSatNav);

        GuiEventShowHideBoostBar lHideBoostBar;
        lHideBoostBar.mbShow = false;
        mpStateInterface->OutputViewState(lHideBoostBar);

        GuiEventShowHideHud lHideHudEvent;   // DWARF local cpp:149
        lHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lHideHudEvent);

        // ---- the components -----------------------------------------------------------------
        for (s32 liHelpItem = 0; liHelpItem < KI_HELPITEMS; ++liHelpItem)
        {
            mHelpItems[liHelpItem].Construct(KAC_HELPITEM_NAMES[liHelpItem], mpStateInterface, 0);
        }

        // The icon FIRST: its composed name is the parent of all four text fields (the X360
        // caches `r31 + 0x9E0` == mResultsIcon.GetName() and passes it to each Construct).
        mResultsIcon.Construct(KAC_RESULTS_ICON_NAME, mpStateInterface, 0, 0);

        mFinishedText.Construct(KAC_FINISHED_TEXT_NAME, mpStateInterface,
                                mResultsIcon.GetName());
        mTotalScoreText.Construct(KAC_TOTAL_SCORE_TEXT_NAME, mpStateInterface,
                                  mResultsIcon.GetName());
        mMultiplierText.Construct(KAC_MULTIPLIER_TEXT_NAME, mpStateInterface,
                                  mResultsIcon.GetName());
        mMultSymbolText.Construct(KAC_MULTIPLIER_SYMBOL_NAME, mpStateInterface,
                                  mResultsIcon.GetName());

        miCurrentMultiplier = 0;
        ResetStateTimer();
    }

    // ---------------------------------------------------------------------------------------
    // OnLeave  @0x824C5FD8  (cpp:183)
    // Hand the HUD flow back to the FreeBurn FSM (offline sessions only), drop the cache,
    // clear the apt movie, and stop observing.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::OnLeave()
    {
        // The two ONLINE modes keep their own flow, so only an offline showtime session
        // re-runs BRNFBFSM here. The X360 tests 15 and 16, which are
        // E_MODE_ONLINE_FREE_BURN_LOBBY and E_MODE_ONLINE_SHOWTIME.
        const bool lbWasOnlineSession =
            mResults.meFinishedGameModeType
                == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY
            || mResults.meFinishedGameModeType
                == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME;

        if (!lbWasOnlineSession)
        {
            GuiEventRunFsm lGuiEventRunFsm;   // DWARF local cpp:192
            lGuiEventRunFsm.mInitialStateId = 0;
            lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_FREEBURN;
            lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_FREEBURN]);
            lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
            mpStateInterface->OutputGuiEvent(lGuiEventRunFsm);
        }

        mpGuiCache = 0;

        // Play the EMPTY apt movie at level 3 -- the level Update played the results movie
        // into, so this clears it. The name pointer is &unk_820046A7 and the image byte there
        // is 0, i.e. the empty string (read, not assumed). Unlike the offline sibling there is
        // no second movie to clear: this screen only ever plays one.
        mpStateInterface->PlayAptMovie("", 3);

        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        meCurrentState = E_RESULTS_STATE_INVALID;
    }

    // ---------------------------------------------------------------------------------------
    // Update  @0x824DFB48  (cpp:223)
    // The load ladder. ⭐ Case E_RESULTS_STATE_LOADING_RESOURCES is the line the whole
    // "showtime has no pixels" problem came down to.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::Update()
    {
        switch (meCurrentState)
        {
        case E_RESULTS_STATE_UNLOADED:
            // Nothing to prepare on this screen -- unlike the offline sibling there is no
            // licence, photo booth or per-mode icon to resolve first, so the arrival of the
            // cache is the whole precondition.
            if (mpGuiCache != 0)
                meCurrentState = E_RESULTS_STATE_LOADING_RESOURCES;
            break;

        case E_RESULTS_STATE_LOADING_RESOURCES:
            if (mpGuiCache != 0
                && mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
            {
                // ⭐⭐ THIS IS THE LINE THAT PUTS THE SHOWTIME RESULTS SCREEN ON THE DISPLAY.
                mpStateInterface->PlayAptMovie(
                    gGuiResourceIdentifier[217], 3);

                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                AppendExpectedComponents();

                meCurrentState = E_RESULTS_STATE_LOADING_COMPONENTS;
            }
            break;

        case E_RESULTS_STATE_LOADING_COMPONENTS:
            if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                // Only now is the RESULTS sub-state reachable: GetNextSubstate scans
                // mabSubStateFlags, and this is the store that raises index 0.
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_RESULTS] = true;
                meCurrentState = E_RESULTS_STATE_ACTIVE;

                GuiEventShowHideHud lHideHudEvent;   // DWARF local cpp:266
                lHideHudEvent.mbShow = false;
                mpStateInterface->OutputGuiEvent(lHideHudEvent);
            }
            break;

        case E_RESULTS_STATE_ACTIVE:
            UpdateSubstate();
            break;

        // ARTIST lays the failure arm out after the working arms (0x824DFC64, jump table entry 0), the switch's
        // case-group order being the source order.
        case E_RESULTS_STATE_INVALID:
            CGS_FAIL_STREAM_AT("Invalid state", CGS_ARTIST_FILE, 281);                        // cpp:281
            break;

        default:
            break;
        }

        HandleIncomingEvents();
        mpInGuiEventQueue->Clear();
    }

    // =======================================================================================
    //  Components
    // =======================================================================================

    // ---------------------------------------------------------------------------------------
    // AppendExpectedComponents  @0x824B4998  (cpp:303)
    // Register every component whose apt counterpart must report in before the screen counts
    // as initialised. The X360 passes each component's OWN name buffer (component + 4 ==
    // macName), i.e. the composed "<parent>_<name>", not the raw literal -- which is why the
    // asm's offsets sit four bytes above the members'. The icon is registered FIRST, before
    // the four fields parented to it.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::AppendExpectedComponents()
    {
        CGS_ASSERT_AT(mpGuiCache,
            "mpGuiCache", CGS_ARTIST_FILE, 305 /* ARTIST 0x824B49BC */);                          // cpp:305

        for (s32 liHelpItem = 0; liHelpItem < KI_HELPITEMS; ++liHelpItem)
        {
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN,
                                                   mHelpItems[liHelpItem].GetName());
        }

        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mResultsIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mFinishedText.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTotalScoreText.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mMultiplierText.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mMultSymbolText.GetName());
    }

    // ---------------------------------------------------------------------------------------
    // SetupComponents  @0x824B4B00  (cpp:519)
    // Fill the three help items and kick the icon into its "scoring" artwork.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::SetupComponents()
    {
        mHelpItems[0].SetItem("$GENERAL_OPTION_RETRY",
                              ButtonIconComponent::E_PADBUTTON_OPTION0,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        mHelpItems[1].SetItem("$GENERAL_OPTION_CONTINUE",
                              ButtonIconComponent::E_PADBUTTON_SELECT,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        // The third help item's caption is &unk_820046A7 -- the image byte there is 0, i.e.
        // the EMPTY STRING. Same constant, same reading, as the offline sibling.
        mHelpItems[2].SetItem("",
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);

        CGS_ASSERT_AT(mResults.meFinishedGameModeType
                       == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME
                   || mResults.meFinishedGameModeType
                       == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME,
            "mResults.meFinishedGameModeType == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME || mResults.meFinishedGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME",
                CGS_ARTIST_FILE, 527 /* ARTIST 0x824B4B78 */);   // cpp:527


        mResultsIcon.SetState("scoring");
        SetMultiplierText();
    }

    // ---------------------------------------------------------------------------------------
    // SetupTotalling  @0x824BB548  (cpp:543)
    // Turn the raw session record into the four running counters the count-up ladder drains.
    // The distance is converted metres -> yards and scaled by 100 to become "dollars"; the
    // multiplier bonus is (base + distance) * (multiplier - 1).
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::SetupTotalling()
    {
        miBankingDollarTotal = mResults.miBaseScore;

        // fmuls / fctiwz: the truncation to int happens BEFORE the x100, not after.
        miDistanceDollars =
            100 * static_cast<s32>(mResults.mfDistanceTravelled * KF_METRES_TO_YARDS);

        miScoreMultiplierDollars =
            (mResults.miBaseScore + miDistanceDollars) * (mResults.miScoreMultiplier - 1);

        miBankingDistanceDollars = miDistanceDollars;
        miBankingScoreMultiplier = miScoreMultiplierDollars;

        // ARTIST 0x824BB5A0..0x824BB5D8 is CalculateMultiplier @0x824B4D60 inlined.
        miCurrentMultiplier = CalculateMultiplier();

        meTotallingStage = E_TOTALLING_SUBSTATE_SHOWING_DISTANCE_METRES;
    }

    // ---------------------------------------------------------------------------------------
    // SetupSummary  @0x824B4BC0  (cpp:569)
    // The end-of-count-up caption pair: "SHOWTIME OVER" plus the final score.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::SetupSummary()
    {
        mFinishedText.SetLocalisedText(KAC_SHOWTIME_OVER,
                                       CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

        // The X360 prints the score with a bare "%d" into a 64-byte stack buffer and clears
        // index 63 before handing the buffer to the ONE-POSITIONAL-PARAMETER form.
        // ⚠️ THE SLOT IS miModeScore (+0x1C), NOT miBaseScore (+0x24). `lwz r6, 0xAA4(r31)`
        // @0x824B4BF0, and mResults is based at +0xA88, so 0xAA4 - 0xA88 == 0x1C. Every OTHER
        // read in this TU -- SetupTotalling, CalculateMultiplier -- uses 0xAAC == +0x24 ==
        // miBaseScore, which is exactly why this one is easy to get wrong: the summary shows
        // the MODE score, while the count-up ladder works off the base damage score.
        char lacScoreText[KU_SCORE_TEXT_LEN];
        CgsCore::SnPrintf(lacScoreText, KU_SCORE_TEXT_LEN, "%d", mResults.miModeScore);
        lacScoreText[KU_SCORE_TEXT_LEN - 1] = 0;

        mTotalScoreText.SetLocalisedText(KAC_SHOWTIME_SCORE,
                                         CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                                         1, lacScoreText,
                                         CgsLanguage::LanguageManager::E_FORMAT_MONEY);
    }

    // =======================================================================================
    //  Sub-state machine
    // =======================================================================================

    // ---------------------------------------------------------------------------------------
    // UpdateSubstate  @0x824DC3C8  (cpp:597)
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::UpdateSubstate()
    {
        // Both asserts are streamed in place (ARTIST 0x824DC400 / 0x824DC4A4).
        CGS_ASSERT_STREAM_AT(meCurrentState == E_RESULTS_STATE_ACTIVE,
                             "Invalid state (" << meCurrentState << ")", CGS_ARTIST_FILE, 599);

        switch (meActiveSubState)
        {
        case E_ACTIVE_SUBSTATE_EVENT_NONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;

        case E_ACTIVE_SUBSTATE_EVENT_RESULTS:
            UpdateEventResults();
            break;

        case E_ACTIVE_SUBSTATE_EVENT_DONE:
            TriggerExitResults();
            break;

        default:
            CGS_FAIL_STREAM_AT("Invalid substate (" << meActiveSubState << ")",
                                 CGS_ARTIST_FILE, 627);                // cpp:627
            break;
        }
    }

    // ---------------------------------------------------------------------------------------
    // UpdateEventResults  @0x824D6008  (cpp:642)
    // The four-phase presentation: set up, count up, summarise, transition out.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::UpdateEventResults()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RESULTS,
                   "E_ACTIVE_SUBSTATE_EVENT_RESULTS == meActiveSubState", CGS_ARTIST_FILE, 644);        // cpp:644

        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
            SetupTotalling();
            SetupComponents();
            meSubStateState = E_SUBSTATE_TOTALLING;
            ResetStateTimer();
            break;

        case E_SUBSTATE_TOTALLING:
            UpdateScoreTotalling();
            if (TickSubstateAndEndIfDone())
            {
                SetupSummary();
                meSubStateState = E_SUBSTATE_SUMMARY;
                ResetStateTimer();
                mResultsIcon.SetState("showtime");
            }
            break;

        case E_SUBSTATE_SUMMARY:
            if (TickSubstateAndEndIfDone())
            {
                mResultsIcon.SetState("showtimeOut");
                meActiveSubState = GetNextSubstate();
                meSubStateState  = E_SUBSTATE_LEAVING;
                ResetStateTimer();
            }
            break;

        case E_SUBSTATE_LEAVING:
            if (TickSubstateAndEndIfDone())
            {
                mResultsIcon.SetState("Invisible");
                meActiveSubState = GetNextSubstate();
                meSubStateState  = E_SUBSTATE_SET_UP_COMPONENTS;
                ResetStateTimer();
            }
            break;

        default:
            // The console streams the offending value into the message buffer (DWARF lStrStream, cpp:717; ARTIST
            // 0x824D6190..0x824D61F0 builds the StrStream and streams `lwz r4,0xA80(r31)`, meSubStateState). The
            // literal is the console's own, copy-and-paste artefact and all ("car unlock" on the showtime
            // screen) -- transcribed, not corrected.
            CGS_FAIL_STREAM_AT(
                       "Should not be updating car unlock when substate is in state " << meSubStateState << "\n", CGS_ARTIST_FILE, 717);  // cpp:717
            break;
        }
    }

    // ---------------------------------------------------------------------------------------
    // UpdateScoreTotalling  @0x824C60B8  (cpp:732)
    // The count-up ladder itself. Each rung runs until mfTimeRemaining drops below its own
    // threshold, then hands over to the next. The tail line runs on EVERY rung: the damage
    // total is re-pushed to the caption each frame.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::UpdateScoreTotalling()
    {
        s32 liScoreToBank;   // DWARF local

        switch (meTotallingStage)
        {
        case E_TOTALLING_SUBSTATE_SHOWING_DISTANCE_METRES:
            if (mfTimeRemaining <= KF_TIME_FOR_DISTANCE_DOLLARS)
            {
                mResultsIcon.SetState("DistToDollars");
                meTotallingStage = E_TOTALLING_SUBSTATE_SHOWING_DISTANCE_DOLLARS;
            }
            else
            {
                mTotalScoreText.SetLocalisedText(
                    KAC_SHOWTIME_DISTANCE_IN_METRES,
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                    mResults.mfDistanceTravelled,
                    CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
            }
            break;

        case E_TOTALLING_SUBSTATE_SHOWING_DISTANCE_DOLLARS:
            if (mfTimeRemaining <= KF_TIME_FOR_DISTANCE_BANKING)
            {
                meTotallingStage = E_TOTALLING_SUBSTATE_BANKING_DISTANCE;
            }
            else
            {
                mTotalScoreText.SetLocalisedText(
                    miBankingDistanceDollars,
                    CgsLanguage::LanguageManager::E_FORMAT_MONEY);
            }
            break;

        case E_TOTALLING_SUBSTATE_BANKING_DISTANCE:
            if (mfTimeRemaining <= KF_TIME_FOR_MULTIPLIER_BANKING)
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(KI_AUDIO_ACTION, "", "ShowtimeCountStart");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
                meTotallingStage = E_TOTALLING_SUBSTATE_SHOWING_MULTIPLICATION;
            }
            else
            {
                // The distance pot is banked in ONE go, not drained. DWARF local liScoreToBank; ARTIST subtracts it from the
                // pot it was just read from (0x824C61F0 `subf r9, r11, r11`).
                liScoreToBank = miBankingDistanceDollars;
                if (liScoreToBank > 0)
                {
                    miBankingDollarTotal    += liScoreToBank;
                    miBankingDistanceDollars -= liScoreToBank;
                    mResultsIcon.SetState("BankDist");
                }
                CGS_ASSERT_AT(miBankingDistanceDollars >= 0,
                              "miBankingDistanceDollars >= 0", CGS_ARTIST_FILE, 812);   // cpp:812
            }
            break;

        case E_TOTALLING_SUBSTATE_SHOWING_MULTIPLICATION:
            CGS_ASSERT_AT(mResults.miScoreMultiplier > 0,
                       "mResults.miScoreMultiplier > 0", CGS_ARTIST_FILE, 819);                // cpp:819

            if (miBankingScoreMultiplier <= 0)
            {
                mResultsIcon.SetState("BankAll");

                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(KI_AUDIO_ACTION, "", "ShowtimeCountEnd");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);

                meTotallingStage = E_TOTALLING_SUBSTATE_BANKING_SCORE;
            }
            else
            {
                // Drain the multiplier pot at a fixed rate, but never past what is left:
                // the console's `v12 & ~((v9-v12)>>31) | ((v9-v12)>>31) & v9` is a branchless
                // min() of the per-frame step and the remaining balance.
                // ARTIST 0x824C62C8..0x824C62F0: divw, then the mask min `a & ~m | b & m` with m = (b - a) >> 31.
                liScoreToBank = miScoreMultiplierDollars / KI_SCORE_MULTIPLIER_BANKING_SPEED;
                liScoreToBank = (liScoreToBank & ~((miBankingScoreMultiplier - liScoreToBank) >> 31))
                              | (((miBankingScoreMultiplier - liScoreToBank) >> 31) & miBankingScoreMultiplier);

                if (liScoreToBank > 0)
                {
                    miBankingScoreMultiplier -= liScoreToBank;
                    miBankingDollarTotal     += liScoreToBank;
                }

                CGS_ASSERT_AT(miBankingScoreMultiplier >= 0,
                           "miBankingScoreMultiplier >= 0", CGS_ARTIST_FILE, 843);             // cpp:843

                const s32 liNewMultiplier = CalculateMultiplier();   // DWARF local
                if (liNewMultiplier != miCurrentMultiplier)
                {
                    miCurrentMultiplier = liNewMultiplier;
                    SetMultiplierText();
                    mResultsIcon.SetState("PulseMultiplier");
                }
            }
            break;

        case E_TOTALLING_SUBSTATE_BANKING_SCORE:
            break;

        default:
            CGS_FAIL_STREAM_AT("Invalid totalling substate - " << meTotallingStage << "\n", CGS_ARTIST_FILE, 870);          // cpp:870
            break;
        }

        // Runs on every rung including the default one -- the X360 falls through the whole
        // switch into this single tail call.
        mFinishedText.SetLocalisedText(KAC_SHOWTIME_DAMAGE_WITHOUT_MULTIPLIER,
                                       CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                                       miBankingDollarTotal,
                                       CgsLanguage::LanguageManager::E_FORMAT_MONEY);
    }

    // ---------------------------------------------------------------------------------------
    // TickSubstateAndEndIfDone  @0x824B4C40  (cpp:891)
    // Run the sub-state clock down by one frame, and -- this is the interesting part -- give
    // the player MORE time whenever another car has crashed since the last tick, up to
    // KI_NUM_CRASH_EXTENSIONS_ALLOWED times. That is what makes a big pile-up hold the
    // count-up open.
    // ---------------------------------------------------------------------------------------
    bool ShowtimeInstantResultsState::TickSubstateAndEndIfDone()
    {
        CGS_ASSERT_AT(meActiveSubState > E_ACTIVE_SUBSTATE_EVENT_NONE
                       && meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT,
                   "(E_ACTIVE_SUBSTATE_EVENT_NONE < meActiveSubState) && "
                   "(E_ACTIVE_SUBSTATE_EVENT_COUNT > meActiveSubState)", CGS_ARTIST_FILE, 894);     // cpp:894
        CGS_ASSERT_AT(meSubStateState == E_SUBSTATE_TOTALLING
                       || meSubStateState == E_SUBSTATE_SUMMARY,
                   "E_SUBSTATE_TOTALLING == meSubStateState || "
                   "E_SUBSTATE_SUMMARY == meSubStateState", CGS_ARTIST_FILE, 896);                  // cpp:896
        bool lbReturn = false;                                                                         // DWARF cpp:898
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 900);                                 // cpp:900

        mfTimeRemaining -= mpGuiCache->GetTimeStep();

        const s32 liCarsCrashed = mpGuiCache->GetShowTimeCarsCrashed();
        if (miLastCrashedCars != liCarsCrashed)
        {
            miLastCrashedCars = liCarsCrashed;
            if (miCrashExtensionsRemaining > 0)
            {
                --miCrashExtensionsRemaining;
                mfTimeRemaining += KF_CRASH_EXTENSION;
            }
        }

        if (mfTimeRemaining <= 0.0f)
            lbReturn = true;
        return lbReturn;
    }

    // ---------------------------------------------------------------------------------------
    // TriggerExitResults  @0x824C6430  (cpp:933)
    // Leave: advance the flow FSM and post the post-event teardown. Simpler than the offline
    // sibling's -- there are no credits and no music-stream suppression on this screen.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::TriggerExitResults()
    {
        SendStateEvent("ADVANCE");

        // {1, 292, 12} on channel 40: the empty event's wrapper (DWARF cpp:937 local).
        GuiEventLeavePostEvent lGuiEventLeavePostEvent;
        mpStateInterface->OutputGuiEvent(lGuiEventLeavePostEvent);
    }

    // ---------------------------------------------------------------------------------------
    // CalculateMultiplier  @0x824B4D60  (cpp:951)
    // The multiplier the count-up is currently showing: how many times the base-plus-distance
    // pot the still-unbanked multiplier balance represents, rounded, plus one.
    // ---------------------------------------------------------------------------------------
    s32 ShowtimeInstantResultsState::CalculateMultiplier()
    {
        s32 liMultiplierToShow;   // DWARF cpp:953

        if (mResults.miBaseScore > 0)
        {
            s32 liScoreToMultiply;         // DWARF cpp:957
            s32 liTotalAmountToBeAdded;    // DWARF cpp:961

            liTotalAmountToBeAdded = miDistanceDollars + mResults.miBaseScore;
            liScoreToMultiply = miBankingScoreMultiplier + liTotalAmountToBeAdded / 2;
            liMultiplierToShow = liScoreToMultiply / liTotalAmountToBeAdded + 1;
        }
        else
        {
            liMultiplierToShow = 1;
        }

        return liMultiplierToShow;
    }

    // =======================================================================================
    //  Events
    // =======================================================================================

    // ---------------------------------------------------------------------------------------
    // HandleIncomingEvents  @0x824D5A78  (cpp:330)
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::HandleIncomingEvents()
    {
        // DWARF cpp:334..:336: plain locals, no initialisers (ARTIST stores nothing to the two out-parameters
        // before GetFirstEvent), and the queue read through mpInGuiEventQueue at every use.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {
            // The X360 re-reads meCurrentState at the top of every iteration and stops
            // dispatching once the state has been invalidated (OnLeave ran).
            if (meCurrentState == E_RESULTS_STATE_INVALID)
                break;

            // Case groups in DWARF's line order (lpCacheEvent :348, lpStopMode :369, :390, lpNetworkSplashEvent
            // :411, lShowHideHud :434, lpGuiCache :446); ARTIST lays the dense table arms (64, 21, 44) out first,
            // then 81, then 322, 269, 109.
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
            {
                const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);   // DWARF cpp:348
                // Latched ONCE: the X360 guards the whole arm on `if (!mpGuiCache)`.
                if (mpGuiCache == 0)
                {
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer,
                               "Invalid cache in "
                               "ShowtimeInstantResultsState::UpdateLoadingScreen", CGS_ARTIST_FILE, 349);

                    mpGuiCache = lpCacheEvent->mpCachePointer;

                    // X360: memcpy(&mResults, (u8*)cache + 40552, 192), the cache pointer read from the event
                    // again (0x824D5CDC `lwz r11,0(r27)`; the PS3 body reads it from the event too). Expressed as
                    // the struct copy it is, so no offset arithmetic survives into the C++.
                    mResults = lpCacheEvent->mpCachePointer->GetOfflinePostEventData();

                    // Seed the crash-extension clock from the session's live crash count, so
                    // the first TickSubstateAndEndIfDone only extends on a NEW crash.
                    // The cache read comes first in source: both builds load it before the +0xB50 store (ARTIST
                    // lwzx 0x824D5CFC ahead of stw 0x824D5D00; PS3 0x502154 the same), which an int store to
                    // miCrashExtensionsRemaining ahead of it would forbid.
                    miLastCrashedCars          = mpGuiCache->GetShowTimeCarsCrashed();
                    miCrashExtensionsRemaining = KI_NUM_CRASH_EXTENSIONS_ALLOWED;
                }
                break;
            }

            case KI_EVENT_APT_TRIGGER:
                HandleAptTriggers(
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent));
                break;

            case 6:   // CgsGui::GuiEventControllerInputPressed. ARTIST's jump table (0x824D5B70 `addi r11,r3,-6 ;
                      // cmplwi 0x3a`) spans ids 6..64: label 6 calls the DWARF member, which inlines to nothing.
                HandleControllerInput(static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent));
                break;

            case KI_EVENT_STOP_MODE:
            {
                // Two BYTES in the record distinguish a disconnect-driven stop from a normal
                // one (DWARF lpStopMode :369, GuiEventStopMode). The reads are lbz at +0xA then +9
                // (0x824D5E08 / 0x824D5E14).
                const GuiEventStopMode* lpStopMode = static_cast<const GuiEventStopMode*>(lpEvent);
                if (lpStopMode->mbAbortDueToDisconnects || lpStopMode->mbIsLastRound)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags
                         & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "\n\nONLINE SHOWTIME INSTANT RESULTS: STOP MODE "
                               "(DUE TO DISCONNECT) RECEIVED\n\n";
                    }
                    SendStateEvent("DISCONNECT");
                }
                else
                {
                    if ((CgsDev::Message::gxMessageFilterFlags
                         & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "\n\nONLINE SHOWTIME INSTANT RESULTS: STOP MODE "
                               "(NORMAL) RECEIVED\n\n";
                    }
                    TriggerExitResults();
                }
                break;
            }

            case KI_EVENT_NETWORK_DISCONNECT:
                CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 390);                         // cpp:390
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("DISCONNECT");
                if ((CgsDev::Message::gxMessageFilterFlags
                     & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "\n\nONLINE SHOWTIME INSTANT RESULTS: NETWORK DISCONNECT RECEIVED\n\n";
                }
                break;

            case KI_EVENT_SHOWTIME_SWITCH:
            {
                // Re-post the splash state on the OUT queue so the mode manager sees it, but only
                // for the one sub-state the screen forwards (STOP -> FINISHED).
                const GuiEventNetworkSplashEvent* lpNetworkSplashEvent =
                    reinterpret_cast<const GuiEventNetworkSplashEvent*>(lpEvent);   // DWARF cpp:411
                if (lpNetworkSplashEvent->meSplashState == GuiEventNetworkSplashEvent::E_SPLASH_STATE_STOP)
                {
                    GuiEventNetworkSplashEvent lFinishedSplashEvent;   // DWARF cpp:416
                    lFinishedSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED;
                    mpStateInterface->OutputGuiEvent(lFinishedSplashEvent);
                }
                break;
            }

            case KI_EVENT_CAR_SELECT_START:
            {
                // Re-post the HUD hide, this time on the INTERNAL-STATE channel (42) rather
                // than the OutputGuiEvent channel (40) OnEnter used, then hand the flow to
                // the online car-select screen.
                // ⚠️ The payload byte is 0 -- the same value OnEnter posts, i.e. HIDE. An
                // earlier draft of this arm called it "show the HUD again"; the console
                // stores `li r11, 0 / stb r11, sp+0x8C`, so it does not.
                GuiEventShowHideHud lShowHideHud;   // DWARF local cpp:434
                lShowHideHud.mbShow = false;
                mpStateInterface->OutputInternalState(lShowHideHud);

                CGS_ASSERT_AT(*reinterpret_cast<const s32*>(lpEvent) == 2,
                           "static_cast<const GuiCarSelectStartEvent*>( lpEvent )"
                           "->meCarSelectType == GsmIO::E_CAR_SELECT_TYPE_ONLINE_EVENT_START", CGS_ARTIST_FILE, 438);
                                                                              // cpp:438
                SendStateEvent("TO_ON_CARSEL");
                break;
            }

            case KI_EVENT_ALL_PLAYERS_FINISHED:
            {
                // The online "everyone is done" path. The X360 walks
                // mpStateInterface->GetAccessPointers()->mpGuiCache by hand (four asserts on
                // the way) rather than using its own mpGuiCache, because this arm can run
                // before the cache event has been latched.
                CGS_ASSERT_AT(mpStateInterface, "mpStateInterface", CGS_ARTIST_FILE, 450);             // cpp:450
                CGS_ASSERT_AT(mpStateInterface->GetAccessPointers(),
                           "mpStateInterface->GetAccessPointers()", CGS_ARTIST_FILE, 451);          // cpp:451
                GuiCache* lpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();   // DWARF cpp:446
                CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_FILE, 453);                         // cpp:453

                if (lpGuiCache->GetGameMode()
                        != BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME)
                    break;

                SendStateEvent("ADVANCE");

                {
                    GuiEventLeavePostEvent lGuiEventLeavePostEvent;
                    mpStateInterface->OutputGuiEvent(lGuiEventLeavePostEvent);
                }
                break;
            }

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ---------------------------------------------------------------------------------------
    // HandleAptTriggers  @0x824B4A58  (cpp:482)
    // When the "Finished" caption's apt clip finishes loading, re-push the text the field is
    // already holding -- otherwise the clip comes up with the previous frame's string.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::HandleAptTriggers(
        const CgsGui::GuiEventAptTriggerPayload* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent,
                   "lpEvent",
                       "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.cpp",
                       484 /* ARTIST 0x824B4A84 */);

        if (lpEvent->meEventType != CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
            return;

        if (std::strcmp(mFinishedText.GetName(), lpEvent->mpacComponentName) == 0)
            mFinishedText.RefreshText();
    }

    // ---------------------------------------------------------------------------------------
    // HandleControllerInput  (DWARF h:288, cpp:507)
    // Empty in the PS3 build (0x4C29D0); no X360 export (inlined into HandleIncomingEvents).
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::HandleControllerInput(const CgsGui::GuiEventControllerInputPressed* lpEvent)
    {
    }

    // =======================================================================================
    //  Small helpers (these three predate this wave; ResetStateTimer is CORRECTED -- see the
    //  banner).
    // =======================================================================================

    // ---------------------------------------------------------------------------------------
    // GetNextSubstate  @0x824B3B30  (DWARF h:271)
    // Scan mabSubStateFlags forward from just past meActiveSubState for the first raised flag
    // and return its index; if none is raised, return E_ACTIVE_SUBSTATE_EVENT_DONE.
    // ---------------------------------------------------------------------------------------
    ShowtimeInstantResultsState::EResultsActiveSubStates
    ShowtimeInstantResultsState::GetNextSubstate()
    {
        CGS_ASSERT_AT(meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT,
                      "meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT",
                      "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.h", 273);   // ARTIST 0x824B3B68

        // DWARF's two locals (h:275 leNextState, h:278 liSubstateIndex): the default is chosen
        // before the scan and the loop leaves through `break` (ARTIST 0x824B3B74 `li r3,1` first).
        EResultsActiveSubStates leNextState = E_ACTIVE_SUBSTATE_EVENT_DONE;
        for (s32 liSubstateIndex = meActiveSubState + 1;
             liSubstateIndex < E_ACTIVE_SUBSTATE_EVENT_COUNT; ++liSubstateIndex)
        {
            if (mabSubStateFlags[liSubstateIndex] == true)
            {
                leNextState = static_cast<EResultsActiveSubStates>(liSubstateIndex);
                break;
            }
        }
        return leNextState;
    }

    // ---------------------------------------------------------------------------------------
    // ResetStateTimer  @0x824B3BD0  (DWARF h:303)
    // Reload mfTimeRemaining with the duration for the current sub-state -- but only while the
    // RESULTS sub-state is the active one; every other sub-state gets a zero clock.
    // ⛔ THE GATE IS meActiveSubState (`lwz r11, 0xA78`), NOT mabSubStateFlags[0]. The previous
    // revision of this file had the wrong member; see the file banner.
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::ResetStateTimer()
    {
        if (meActiveSubState != E_ACTIVE_SUBSTATE_EVENT_RESULTS)
        {
            mfTimeRemaining = 0.0f;
            return;
        }

        switch (meSubStateState)
        {
        case E_SUBSTATE_TOTALLING:
            mfTimeRemaining = KF_TOTALLING_DURATION;
            break;
        case E_SUBSTATE_SUMMARY:
            mfTimeRemaining = KF_SUMMARY_DURATION;
            break;
        case E_SUBSTATE_LEAVING:
            mfTimeRemaining = KF_TRANS_OUT_DURATION;
            break;
        default:
            mfTimeRemaining = 0.0f;
            break;
        }
    }

    // ---------------------------------------------------------------------------------------
    // SetMultiplierText  @0x824B3C38  (DWARF h:354)
    // A multiplier of 1 or less means "no multiplier": both the value field and the 'X' symbol
    // are cleared. Otherwise the value is formatted into the multiplier field and the symbol
    // field shows "X".
    // ---------------------------------------------------------------------------------------
    void ShowtimeInstantResultsState::SetMultiplierText()
    {
        if (miCurrentMultiplier > 1)
        {
            mMultiplierText.SetLocalisedText(
                miCurrentMultiplier, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            mMultSymbolText.SetText("X");
        }
        else
        {
            mMultiplierText.ClearText();
            mMultSymbolText.ClearText();
        }
    }
}
