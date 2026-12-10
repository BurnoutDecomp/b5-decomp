// ===================================================================================
// BrnGui::CrashNavAccountManagement -- CN_ACCT_MAN, the crash-nav online-account
// management tab (crash-nav settings row 5).
//   class:BrnGui::CrashNavAccountManagement
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. The class's whole
// ledger set is here (16 of 16); addresses are on each body. See the header banner
// for why this TU exists -- the class was the LAST header-only shell in the pause
// ring, so the tab registered for nothing, received nothing and drew nothing.
//
// THE SCREEN. A scrolling terms-of-service text field ("TOSText") over three YES/NO
// toggle rows, taken from .rdata @0x82F26FE8..0x82F27004:
//     row 0  "$ONLINE_LOGIN_QUESTION_SHARE_1"     { "$GENERAL_OPTION_YES", "$GENERAL_OPTION_NO" }
//     row 1  "$ONLINE_LOGIN_QUESTION_SHARE_2"     (same option pair, ids { 0, 1 })
//     row 2  "$ONLINE_LOGIN_QUESTION_TELEMETRY"
// and the TOS field cycles "$ONLINE_NEWS_DOWNLOADING_TOS" -> "~TOS_TEXT" ->
// "$ONLINE_NEWS_FAILED_DOWNLOAD_TOS" as the news/TOS download reports in.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavAccountManagement.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiEventOnlineAccountSettings / GuiEventNetworkNewsAndTOS
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiShared.h"          // gGuiResourceIdentifier (the apt movie names)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"   // GuiOverlayRequest / GuiOverlayWaitFinishRequest / GuiAudioTriggerEvent
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavAccountManagement.cpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // getenv ([acct])

#include <cstdlib>   // getenv ([acct])
#include <cstring>   // memcpy (the 112-byte audio-trigger record)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
    namespace
    {
        // ---- the nine ids this state observes (X360 .rdata @0x82066478, `li r5, 9`) ----
        // 6 controller input, 21 apt trigger, 64 the GuiCache publish, 266 the news/TOS
        // status, 44 the NETWORK DISCONNECT, 8 controller AXIS, 26 the per-frame tick the
        // TOS scroll integrates, 127 account-update complete, 125 the account settings.
        // (44 is "connection lost" -- BrnOnlinePreEvent.cpp:150, BrnInGame.cpp:869 and the
        //  CrashNavEnterOnline siblings' HandleDisconnectedEvent all read it that way, and
        //  the arm below agrees: it raises the lobby-DISCONNECT overlay.)

        const s32 KI_EVENT_ACCOUNT_SETTINGS   = 125;
        const s32 KI_EVENT_ACCOUNT_UPDATE_END = 127;
        const s32 KI_EVENT_DISCONNECTED       = 44;
        const s32 KI_EVENT_NEWS_AND_TOS       = 266;

        // EGameInputActions -- the six arms HandleControllerInput's jump table
        // (@0x824D9754, cases 41..50) actually carries; 45..48 fall to the default.


        const char* const KAC_TOGGLE_NAME   = "optionToggle";       // @0x820664A0
        const char* const KAC_TOS_TEXT_NAME = "TOSText";            // @0x820664B0
        const char* const KAC_OVERLAY_ACCT  = "CNOnlAcctMan";       // @0x8206A09C
        const char* const KAC_OVERLAY_DISC  = "CNLobbyDisc";        // @0x82062190
        const s32         KI_RESOURCE_ID_ACCT  = 142;               // 0x8E, the tuple's id

        // X360 `li r8, -1 ; clrldi r8, r8, 32` -- Selectable::K_INVALID_ID.

        // ---- the row tables (X360 .rdata, image-read) --------------------------------
        // @0x82F26FE8 -- every row offers the same YES/NO pair.
        const char* const KAPC_YES_NO_OPTIONS[2] =
        {
            "$GENERAL_OPTION_YES",   // id 0
            "$GENERAL_OPTION_NO",    // id 1
        };
        // The option ids the X360 builds inline on the stack for each SetupToggle
        // (`std r30(0), 0x50(r1)` / `std r27(1), 0x58(r1)`).
        u64 KAU_YES_NO_IDS[2] = { 0ull, 1ull };

        // @0x82F26FF0 -- one title per row.
        const char* const KAPC_ROW_TEXT[3] =
        {
            "$ONLINE_LOGIN_QUESTION_SHARE_1",
            "$ONLINE_LOGIN_QUESTION_SHARE_2",
            "$ONLINE_LOGIN_QUESTION_TELEMETRY",
        };

        // @0x82F26FFC -- indexed by ETOSTextState (`slwi r10, meTOSTextState, 2`).
        const char* const KAPC_TOS_TEXTS[3] =
        {
            "$ONLINE_NEWS_DOWNLOADING_TOS",
            "~TOS_TEXT",
            "$ONLINE_NEWS_FAILED_DOWNLOAD_TOS",
        };

        // ---- the TOS scroll kernel's constants ---------------------------------------

        // The two axis ids the scroll reads; any other axis leaves mfScrollAxis alone
        // (the X360 `bne` jumps PAST the store, it does not zero it).
        const s32 KI_AXIS_ID_A = 1;
        const s32 KI_AXIS_ID_B = 2;

        // The state's in-event queue (CgsGui::State +0x18).
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // [DIAG] NOT IN THE X360 BINARY -- BRN_ACCTMAN_DIAG=1.
    }
    const s32 CrashNavAccountManagement::maiEventToObserve[9] = { 6, 21, 64, 266, 44, 8, 26, 127, 125 };
    const s32 CrashNavAccountManagement::miNumEventsObserved = 9;
    // DWARF cpp:76 / cpp:77. The scroll step is ARTIST 0x820662F8 (0.2f), the dead zone 0x82066260 (0.25f).
    const f32 CrashNavAccountManagement::KF_TIME_TO_SCROLL_ONE_LINE = 0.2f;
    const f32 CrashNavAccountManagement::KF_AXIS_DEAD_ZONE = 0.25f;


    // ---- the static load table (X360 .rdata @0x82F26FDC / @0x82F26FE4) --------------
    CgsGui::sResourceTuple       CrashNavAccountManagement::maResourcesToLoad[1] =
    {
        { KI_RESOURCE_ID_ACCT, CgsGui::E_GUI_RESOURCETYPE_APT },   // { 142, 4 }
    };
    u32       CrashNavAccountManagement::muNumResourcesToLoad = 1;

    // ---- ctor ----------------------------------------------------------------------
    // None declared: BrnHudFlow-style pool construction in BrnScreenFlow::Prepare (0x82523E50) inlines
    // the implicit constructor (the vptr, MenuToggleGroupVarSize<3>'s constructor at +0x40 and
    // TextField's vptr at +0x2E48) and ARTIST has no out-of-line copy; OnEnter seeds the scalars.

    // ---- OnEnter @0x824CE110 -------------------------------------------------------
    // ⭐ REGISTER FIRST. Without this the state observes nothing and every arm below is
    // dead code -- which is precisely the state this tab was in.
    void CrashNavAccountManagement::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The entry seeding, in the X360's own store order (`stw r11, 0x38` / `0x3C`,
        // `stfs f0(0.0), 0x2F78` / `0x2F74`, `stw r11(0), 0x2F70`, then the three `stb 1`).
        meState             = E_STATE_INIT_SETUP;
        mpGuiCache          = 0;
        mfScrollAxis        = 0.0f;
        mfScrollAccumulator = 0.0f;
        meTOSTextState      = E_TOSTEXT_DOWNLOADING;
        mbShareInfo1        = true;
        mbShareInfo2        = true;
        mbTelemetry         = true;

        // The X360 dispatches the TOS field's Construct through its vtable slot 0
        // (`lwz r9, 0x2E48(this); lwz r9, 0(r9); bctrl`) with a NULL parent name.
        mTOSText.Construct(KAC_TOS_TEXT_NAME, mpStateInterface, 0);

        mMenuToggleGroup.Construct(KAC_TOGGLE_NAME, mpStateInterface,
                                   E_TOGGLEROW_COUNT, 0, SelectableGroup::KU64_NO_ID);
        mMenuToggleGroup.SetupGroup(E_TOGGLEROW_COUNT, 0);

        // Ask for the terms-of-service text and for the account's stored answers. The
        // replies come back as events 266 and 125, both of which this state observes.
        // DWARF locals GuiEventNetworkNewsAndTOS lNewsAndTOSEvent (cpp:122) and
        // GuiEventOnlineRequestAccountSettings lRequestAccount (cpp:126); the second is an empty
        // event, so its tag byte is copied unwritten.
        GuiEventNetworkNewsAndTOS lNewsAndTOSEvent;
        lNewsAndTOSEvent.meEventType = GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_REQUEST_TOS;
        mpStateInterface->OutputGuiEvent(lNewsAndTOSEvent);

        GuiEventOnlineRequestAccountSettings lRequestAccount;
        mpStateInterface->OutputGuiEvent(lRequestAccount);

    }

    // ---- OnLeave @0x824CE228 -------------------------------------------------------
    void CrashNavAccountManagement::OnLeave()
    {
        mMenuToggleGroup.Clear();      // group vtable slot 6 (`lwz r11, 0x18(vtbl)`)

        meState = E_STATE_LEAVING;

        // Symmetric with OnEnter: the observer table is only KI_MAX_OBSERVERS wide.
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The apt UNLOAD sentinel: the EMPTY movie name at the display level.
        mpStateInterface->PlayAptMovie("", KI_APT_DISPLAY_LEVEL);
    }

    // ---- Update @0x824E00A0 --------------------------------------------------------
    // The console's fall-through ladder (jump table @0x824E00D8). Each stage runs and,
    // when it reports done, the NEXT stage runs in the SAME visit. E_STATE_LEAVING is
    // the only arm that suppresses UpdatePermanent (`li r27, 0` @0x824E0150).
    void CrashNavAccountManagement::Update()
    {
        bool lbRunPermanent = true;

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

        // The leaving arm precedes the saving one (ARTIST 0x824E014C / 0x824E015C).
        case E_STATE_LEAVING:
            lbRunPermanent = false;
            meState = E_STATE_LEAVING;
            break;

        case E_STATE_SAVING:
            meState = E_STATE_SAVING;
            break;

        default:
            // Streamed in place (ARTIST 0x824E0168..0x824E0200, cpp:211).
            CGS_FAIL_STREAM_AT("Invalid internal state (" << meState << ") \n",
                                 CGS_ARTIST_FILE, 211);
            break;
        }


        if (lbRunPermanent)
        {
            UpdatePermanent();
        }

        // @0x824E0218, UNCONDITIONAL -- the queue is emptied even on the LEAVING arm that
        // skipped UpdatePermanent, so nothing this frame's state ignored survives into the
        // next one.
        reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->Clear();
    }

    // ---- UpdateInitSetup @0x824C1A58 -----------------------------------------------
    // Walk this frame's inbound events for the GuiCache publish and latch it.
    bool CrashNavAccountManagement::UpdateInitSetup()
    {
        bool lbReturnValue = false;                 // DWARF cpp:264
        const CgsModule::Event* lpEvent;            // DWARF cpp:268
        s32 liEventSize;                            // DWARF cpp:269
        s32 liEventId;                              // DWARF cpp:270

        // ARTIST 0x824C1A78 / 0x824C1AFC reload the queue pointer (this + 0x18) at each call and store nothing
        // into lpEvent / liEventSize first (same shape as CrashNavColourCalibrate::UpdateInitSetup).
        for (liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent =
                    reinterpret_cast<const GuiEventCache*>(lpEvent);   // DWARF cpp:278
                CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
    "Invalid cache in CrashNavAccountManagement::OnEnter", CGS_ARTIST_FILE, 279);   // cpp:279
                lbReturnValue = true;
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }
        }

        return lbReturnValue;
    }

    // ---- UpdateLoading @0x824CE2D0 -------------------------------------------------
    // Hold until the screen's one apt resource is resident, then declare the components
    // this tab expects and ask the view to play the movie.
    bool CrashNavAccountManagement::UpdateLoading()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 306);   // cpp:306

        bool lbReturnValue = false;

        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mMenuToggleGroup.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache, true);
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KI_RESOURCE_ID_ACCT],
                                           KI_APT_DISPLAY_LEVEL);
            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // ---- UpdateWFInit @0x824BFC88 --------------------------------------------------
    // Wait for those components, then build the three rows from the answers currently in
    // hand and show whichever TOS text the download has reached.
    bool CrashNavAccountManagement::UpdateWFInit()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 344);   // cpp:344

        if (!mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            return false;
        }

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 854);   // cpp:854 (the console asserts twice)

        // Each row is the same YES/NO pair with ids { 0, 1 }, and "yes" highlights item 0.
        mMenuToggleGroup.SetupToggle(E_TOGGLEROW_SHARE_INFO_1, 2, true,
                                     KAPC_ROW_TEXT[E_TOGGLEROW_SHARE_INFO_1],
                                     const_cast<const char**>(KAPC_YES_NO_OPTIONS),
                                     KAU_YES_NO_IDS);
        mMenuToggleGroup.HighlightItem(E_TOGGLEROW_SHARE_INFO_1, mbShareInfo1 ? 0 : 1);

        mMenuToggleGroup.SetupToggle(E_TOGGLEROW_SHARE_INFO_2, 2, true,
                                     KAPC_ROW_TEXT[E_TOGGLEROW_SHARE_INFO_2],
                                     const_cast<const char**>(KAPC_YES_NO_OPTIONS),
                                     KAU_YES_NO_IDS);
        mMenuToggleGroup.HighlightItem(E_TOGGLEROW_SHARE_INFO_2, mbShareInfo2 ? 0 : 1);

        mMenuToggleGroup.SetupToggle(E_TOGGLEROW_TELEMETRY, 2, true,
                                     KAPC_ROW_TEXT[E_TOGGLEROW_TELEMETRY],
                                     const_cast<const char**>(KAPC_YES_NO_OPTIONS),
                                     KAU_YES_NO_IDS);
        mMenuToggleGroup.HighlightItem(E_TOGGLEROW_TELEMETRY, mbTelemetry ? 0 : 1);

        RefreshTOSText();
        return true;
    }

    // ---- UpdatePermanent @0x824DE818 -----------------------------------------------
    // Drain the events (jump table @0x824DE8C4 for ids 6..26, then the three high ids)
    // and tick the group.
    void CrashNavAccountManagement::UpdatePermanent()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:450
        s32 liEventSize;                   // DWARF cpp:451
        s32 liEventId;                     // DWARF cpp:452

        // ARTIST 0x824DE838 / 0x824DEA90 reload the queue pointer (this + 0x18) at each call and store nothing
        // into lpEvent / liEventSize first.
        for (liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:   HandleControllerInput(lpEvent);       break;
            case KI_EVENT_APT_TRIGGER:        HandleTriggers(lpEvent);              break;
            case KI_EVENT_CONTROLLER_AXIS:    HandleControllerAxis(lpEvent);        break;
            case KI_EVENT_FRAME_TICK:
            {
                // The TOS scroll is this arm's own body (ARTIST 0x824DE948..0x824DE9BC; DWARF lists lpTimeInfo,
                // cpp:502, among UpdatePermanent's locals and no UpdateTOSScroll member): integrate the latched
                // axis into an accumulator and step the text field one line each time it crosses +/-0.2,
                // carrying the remainder.
                if (mfScrollAxis == 0.0f)
                {
                    mfScrollAccumulator = 0.0f;
                    break;
                }

                // Event 26 is DWARF CgsGui::GuiEventTimeInfo (CgsGuiEventTypeDefs.h:206): the frame delta is GetTimeStep().
                const CgsGui::GuiEventTimeInfo* lpTimeInfo = reinterpret_cast<const CgsGui::GuiEventTimeInfo*>(lpEvent);   // DWARF cpp:502

                // X360 `fmadds f0, dt, axis, accumulator`.
                mfScrollAccumulator = lpTimeInfo->GetTimeStep() * mfScrollAxis + mfScrollAccumulator;

                // The two arms store +1 and -1 into the field's scroll delta; see the [FLAG] on
                // TextField::ScrollDown/ScrollUp for why those two names carry those two signs.
                // DWARF cpp:76 KF_TIME_TO_SCROLL_ONE_LINE: -0.2f is the folded literal 0x82020A84 (ARTIST
                // 0x824DE868), the positive uses read the object 0x820662F8 (0x824DE984).
                if (mfScrollAccumulator <= -KF_TIME_TO_SCROLL_ONE_LINE)
                {
                    mTOSText.ScrollDown();                       // X360 `stw 1, 0x90(field)`
                    mfScrollAccumulator = mfScrollAccumulator + KF_TIME_TO_SCROLL_ONE_LINE;
                }
                else if (mfScrollAccumulator >= KF_TIME_TO_SCROLL_ONE_LINE)
                {
                    mTOSText.ScrollUp();                         // X360 `stw -1, 0x90(field)`
                    mfScrollAccumulator = mfScrollAccumulator - KF_TIME_TO_SCROLL_ONE_LINE;
                }
                break;
            }
            case KI_EVENT_ACCOUNT_SETTINGS:   HandleAccountSettings(lpEvent);       break;
            case KI_EVENT_ACCOUNT_UPDATE_END: HandleAccountUpdateComplete(lpEvent); break;
            case KI_EVENT_NEWS_AND_TOS:       HandleNewsAndTOSEvent(lpEvent);       break;

            case KI_EVENT_DISCONNECTED:
                // The online session dropped out from under the tab (ARTIST 0x824DE9C0..0x824DEA40): stop waiting
                // on the account-management overlay, raise the lobby-disconnect one, then leave ("GO_BACK").
                {
                    GuiOverlayRequest lDisconnnectOverlayRequest;           // DWARF cpp:486
                    GuiOverlayWaitFinishRequest lUpdatingOverlayFinished;   // DWARF cpp:487

                    lUpdatingOverlayFinished.Construct(KAC_OVERLAY_ACCT);
                    mpStateInterface->OutputGuiEvent(lUpdatingOverlayFinished);

                    lDisconnnectOverlayRequest.Construct(KAC_OVERLAY_DISC);
                    mpStateInterface->OutputGuiEvent(lDisconnnectOverlayRequest);
                    SendStateEvent("GO_BACK");
                }
                break;

            default:
                break;
            }
        }

        mMenuToggleGroup.Update();   // group vtable slot 5 (`lwz r11, 0x14(vtbl)`)
    }

    // ---- HandleControllerInput @0x824D9698 -----------------------------------------
    // Every arm is gated on the tab having settled (meState == MAIN) and, for the four
    // navigation arms, on the group actually moving -- a press that changes nothing
    // makes no sound. The console returns void here (no arm sets r3).
    void CrashNavAccountManagement::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavAccountManagement::HandleControllerInput", CGS_ARTIST_FILE, 565);   // cpp:565

        // DWARF locals lpControllerEvent (cpp:567) and `const EGameInputActions leButtonId` (cpp:569): the button id is
        // read once (ARTIST `lwz r31, 4(r27)`) and passed to TriggerSound from the register.
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =
            reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
        const EGameInputActions leButtonId = static_cast<EGameInputActions>(lpControllerEvent->miButtonId);

        switch (leButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_UP:
            if (meState == E_STATE_MAIN && mMenuToggleGroup.HighlightPrevious(false))
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            if (meState == E_STATE_MAIN && mMenuToggleGroup.HighlightNext(false))
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_LEFT:
            if (meState == E_STATE_MAIN && mMenuToggleGroup.HighlightPreviousItem())
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_RIGHT:
            if (meState == E_STATE_MAIN && mMenuToggleGroup.HighlightNextItem())
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_SELECT:
            // ⭐ THE SAVE. Publish the three answers and wait for the service to confirm.
            if (meState == E_STATE_MAIN)
            {
                ApplyAndSaveSettings();
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            // Leaving discards: nothing is published and nothing is waited on.
            if (meState == E_STATE_MAIN)
            {
                mMenuToggleGroup.Unloaded();
                SendStateEvent("GO_BACK");
                meState = E_STATE_LEAVING;
            }
            break;

        default:
            break;
        }
    }

    // ---- HandleControllerAxis @0x824B8090 ------------------------------------------
    // Latch the stick position the TOS scroll integrates, with a +/-0.25 dead zone.
    // ⚠️ The console's assert message here is SelectRoutes's, not this class's -- the
    // two screens share the literal. Kept verbatim; it is not a mis-copy.
    void CrashNavAccountManagement::HandleControllerAxis(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in SelectRoutes::HandleControllerAxis", CGS_ARTIST_FILE, 688);   // cpp:688

        const CgsGui::GuiEventControllerAxis* lpAxis =
            reinterpret_cast<const CgsGui::GuiEventControllerAxis*>(lpEvent);

        if (meState < E_STATE_MAIN)
        {
            mfScrollAxis = 0.0f;
            return;
        }

        if (lpAxis->miAxis != KI_AXIS_ID_A && lpAxis->miAxis != KI_AXIS_ID_B)
        {
            // The X360 `bne` jumps PAST the store: an unrelated axis leaves the last
            // latched value alone rather than clearing it.
            return;
        }

        const f32 lfValue = lpAxis->mfYAxis;
        mfScrollAxis = (lfValue < -KF_AXIS_DEAD_ZONE || lfValue > KF_AXIS_DEAD_ZONE)
                           ? lfValue
                           : 0.0f;
    }

    // ---- HandleTriggers @0x824B8180 ------------------------------------------------
    // The X360 body is the argument assert and nothing else: this screen's apt triggers
    // carry no arm. Kept so the dispatcher's case is faithful rather than absent.
    void CrashNavAccountManagement::HandleTriggers(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavAccountManagement::HandleTriggers", CGS_ARTIST_FILE, 759);   // cpp:759
        (void)lpEvent;
    }

    // ---- HandleAccountSettings @0x824B8218 -----------------------------------------
    // The account service's stored answers. Copied straight into the three row bools;
    // UpdateWFInit is what turns them into highlighted options.
    void CrashNavAccountManagement::HandleAccountSettings(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavAccountManagement::HandleAccountSettings", CGS_ARTIST_FILE, 796);   // cpp:796

        const GuiEventOnlineAccountSettings* lpSettings =
            reinterpret_cast<const GuiEventOnlineAccountSettings*>(lpEvent);

        mbShareInfo1 = lpSettings->mbAgreeToShareInfoEA;
        mbShareInfo2 = lpSettings->mbAgreeToShareInfoPartners;
        mbTelemetry  = lpSettings->mbTelemetryEnable;

    }

    // ---- HandleNewsAndTOSEvent @0x824BCFB0 -----------------------------------------
    // The news/TOS download reporting in. Only statuses 3 and 5 move the text; anything
    // else leaves it on whatever it was showing.
    void CrashNavAccountManagement::HandleNewsAndTOSEvent(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent != 0,
                   "Invalid event in CrashNavAccountManagement::HandleNewsAndTOSEvent", CGS_ARTIST_FILE, 722);   // cpp:722

        const GuiEventNetworkNewsAndTOS* lpNews = reinterpret_cast<const GuiEventNetworkNewsAndTOS*>(lpEvent);

        if (lpNews->meEventType == GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RETRIEVED_TOS)   // `cmpwi 3`
        {
            meTOSTextState = E_TOSTEXT_LOADED;
        }
        else if (lpNews->meEventType == GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_FAILED_TOS)   // `cmpwi 5`
        {
            meTOSTextState = E_TOSTEXT_FAILED;
        }

        RefreshTOSText();

    }

    // ---- HandleAccountUpdateComplete @0x824CE3D0 -----------------------------------
    // The service confirmed the update: stop waiting on the overlay and leave.
    void CrashNavAccountManagement::HandleAccountUpdateComplete(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in CrashNavAccountManagement::HandleAccountUpdateComplete", CGS_ARTIST_FILE, 773);   // cpp:773
        (void)lpEvent;

        GuiOverlayWaitFinishRequest lWait;
        lWait.Construct(KAC_OVERLAY_ACCT);
        mpStateInterface->OutputGuiEvent(lWait);

        mMenuToggleGroup.Unloaded();
        SendStateEvent("GO_BACK");

    }

    // ---- ApplyAndSaveSettings @0x824CE4C8 ------------------------------------------
    // ⭐ THE WHOLE POINT OF THE TAB. Read the three rows' highlighted option ids back out
    // of the group, publish them as event 126, raise the "please wait" overlay and park
    // in E_STATE_SAVING until the service answers with event 127.
    void CrashNavAccountManagement::ApplyAndSaveSettings()
    {
        // The console reads each answer the long way -- GetSelectable(row), then the row's
        // INNER SelectableGroup at +0xA8, then its highlighted Selectable's id qword at
        // +0x10 -- and folds `id == 0` (i.e. "$GENERAL_OPTION_YES") to the bool with
        // `cntlzw` + `rlwinm 27,31,31`.
        bool labAnswers[E_TOGGLEROW_COUNT];
        for (s32 liRow = 0; liRow < E_TOGGLEROW_COUNT; ++liRow)
        {
            MenuToggle* lpRow = mMenuToggleGroup.GetSelectable(liRow);
            CGS_ASSERT(lpRow != 0, "GetHighlighted()");   // BrnSelectableGroup.h:218
            // MenuToggle::GetHighlightedId @0x82489080 IS that chain (row + 0xA8, then
            // SelectableGroup::GetHighlighted, then the id qword), assert included.
            labAnswers[liRow] = (lpRow->GetHighlightedId() == 0ull);
        }

        {
            GuiEventOnlineAccountUpdate lUpdateEvent;   // DWARF cpp:867
            lUpdateEvent.mbAgreeToShareInfoEA       = labAnswers[E_TOGGLEROW_SHARE_INFO_1];
            lUpdateEvent.mbAgreeToShareInfoPartners = labAnswers[E_TOGGLEROW_SHARE_INFO_2];
            lUpdateEvent.mbTelemetryEnable          = labAnswers[E_TOGGLEROW_TELEMETRY];
            mpStateInterface->OutputGuiEvent(lUpdateEvent);
        }

        {
            GuiOverlayRequest lRequest;
            lRequest.Construct(KAC_OVERLAY_ACCT);
            mpStateInterface->OutputGuiEvent(lRequest);
        }

        meState = E_STATE_SAVING;

    }

    // ---- TriggerSound @0x824CE698 --------------------------------------------------
    // The menu click. Moving between ROWS and moving between OPTIONS are different cues,
    // and any other action reaching here is the console's own assert.
    void CrashNavAccountManagement::TriggerSound(const EGameInputActions leButton)
    {
        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:910
        const char* lpcLabel = 0;             // DWARF cpp:912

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
            CGS_FAIL_AT("lpcLabel", CGS_ARTIST_FILE, 941);   // cpp:941
            break;
        }

        lAudioTrigger.Construct(7, "", lpcLabel, "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
    }

    // ---- RefreshTOSText ------------------------------------------------------------
    // The three-statement run the X360 inlines at both of its sites (UpdateWFInit's tail
    // @0x824BFDF8 and HandleNewsAndTOSEvent's tail @0x824BD06C): pick the text by state,
    // ask the field to reset its scroll, and push it to apt.
    void CrashNavAccountManagement::RefreshTOSText()
    {
        mTOSText.SetText(KAPC_TOS_TEXTS[meTOSTextState]);
        mTOSText.ResetScroll();          // X360 `li 1 ; stb r11, 0x125(field)`
    }
}
