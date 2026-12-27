// ===================================================================================
// BrnGui::CarSelectUnlock -- out-of-line bodies + statics for the "car unlocked"
// celebration screen flow state.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   GetResourcesToLoad  @0x824B5A20
//   OnEnter             @0x824CA198
//   OnLeave             @0x824CA2E8
//   UpdateGetCache      @0x824C15A8
//   UpdateLoadResources @0x824D8268
//   UpdateRunning       @0x824CA420  (raw-asm walked; the Hex-Rays local allocation fails)
//   UpdateWFInit        @0x824B5B28
//
// The remaining two members the header declares -- Update (the fall-through internal
// state ladder) and PlayMovie (the screen's own apt-movie post) -- land here as well
// (p0 wave 2026-09-08); nothing of this class is bodied outside this file any more.
//
// The statics below are MEASURED (wave L headless-IDA dump,
// scratchpad/waveL/carselectunlock_rodata.txt): maiEventToObserve @0x82066054 =
// {64,73,74,76,538,6} (xrefs: OnEnter/OnLeave only), maResourcesToLoad @0x82F26D78 =
// {148,4},{55,4} (xref: UpdateLoadResources only; count is its `li r5, 2`), and
// unk_820046A7 is a genuine "" (the NUL tail after the "%s..." pool string).
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCarSelectUnlock.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectUnlock.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiEventTickerClearMessages / GuiEventTickerCustomMessage
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDConvertToString
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // E_FORMAT_ID_LOOKUP
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::VariableEventQueue / Event
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface (register / stop-loading / play-apt / out-queue)
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiWorldDataController.h"                     // BrnGui::WorldDataController
#include "SharedClasses/DataLists/VehicleList.h"                          // BrnResource::VehicleList
#include "SharedClasses/DataLists/VehicleListEntry.h"                     // BrnResource::VehicleListEntry
#include "GameSource/Input/GameInputActions.h"                       // EGameInputActions (the controller action vocabulary)

#include <cstring>   // std::strncpy / std::memset (ticker message build)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
    // ---- statics (DWARF cpp:26-53; .rdata) ----------------------------------------
    // The 6 event ids this state registers for -- DUMPED big-endian @0x82066054 (wave L).
    // Self-corroborating: 64 (gui cache) is what UpdateGetCache scans for, and 73/74/76,
    // 538 and 6 are exactly the five ids UpdateRunning dispatches. The count word 6 and
    // the muNumResourcesToLoad word 2 sit directly after the array in .rdata
    // (@0x8206606C / @0x82066070), exactly the DWARF's cpp:26/:36/:44 static order.
    const s32 CarSelectUnlock::maiEventToObserve[6] = { 64, 73, 74, 76, 538, 6 };
    const s32 CarSelectUnlock::miNumEventsObserved  = 6;

    // The two apt resources the unlock screen loads internally -- DUMPED @0x82F26D78
    // (wave L): { 148, 4 } and { 55, 4 }, bounded by the named neighbour table
    // unk_82F26D88 (BrnCrashNavStats' 1-entry list) and UpdateLoadResources' immediate
    // count (`li r5, 2`). gGuiResourceIdentifier @0x82F278E0 names the ids:
    // [148] "BrnCarSelectUnlock" (this screen's own movie) and [55] "B5ManufacturersIcon"
    // (the badge component bundle -- the same id 55 the CarSelectLivery sibling loads).
    CgsGui::sResourceTuple       CarSelectUnlock::maResourcesToLoad[] =
    {
        { 148u, CgsGui::E_GUI_RESOURCETYPE_APT },   // BrnCarSelectUnlock
        {  55u, CgsGui::E_GUI_RESOURCETYPE_APT },   // B5ManufacturersIcon
    };
    const u32 CarSelectUnlock::muNumResourcesToLoad = 2;

    // The apt component names passed to GuiComponent::Construct / AppendExpectedAptComponent.
    const char CarSelectUnlock::KAC_MANUFACTURER_LOGO[20]          = "ManufacturerLogo_mc";
    const char CarSelectUnlock::KAC_CAR_NAME[11]                   = "CarName_mc";
    const char CarSelectUnlock::macAnimComponentName[13]           = "LogoAnim_mcp";
    const char CarSelectUnlock::KAC_HELPITEM_CONTINUE[20]          = "HelpItemContinue_mc";
    const char CarSelectUnlock::macHelpPromptAnimComponentName[15] = "HelpPrompt_mcp";

    // The state's in-event queue (State +0x18) is the DWARF InputBuffer::GuiEventQueue, an
    // incomplete alias for this concrete queue instantiation the X360 walks by name.
    typedef CgsModule::VariableEventQueue<18432, 16> InGuiEventQueue;

    // The GuiCache event carried on the in-queue is event type 64 (== maiEventToObserve[0],
    // measured @0x82066054).

    // DWARF cpp:55 (printed without `extern`: internal linkage): the one float UpdateRunning compares
    // mrTimeScreenVisible against (both sites), MEASURED flt_82065B68 == 10.0f. A global static const, not a member of
    // the anonymous namespace below, so the XDK folds it to the shared 10.0 literal as ARTIST does (0x82065B68).
    static const f32 KF_SCREENSKIPTIMEOUT = 10.0f;

    namespace
    {

        // ---- the observed event ids UpdateRunning dispatches (maiEventToObserve) ----
        const s32 KI_EVENT_CAR_UNLOCK_NEW_CAR  = 73;   // GuiCarUnlockNewCarEvent (8-byte CgsID)
        const s32 KI_EVENT_CAR_UNLOCK_ADVANCE  = 74;   // advance request -> SendStateEvent("ADVANCE")
        const s32 KI_EVENT_CAR_UNLOCK          = 76;   // GuiCarUnlockEvent (8-byte CgsID)
        const s32 KI_EVENT_TICKER_ONOFF        = 538;  // ticker on/off (leading payload byte)

        // ---- the two accept action ids (X360 `cmpwi 0x2D / 0x31`) ----------------------
        // ⭐ VERIFIED GENUINE, NOT A PC COMPENSATION (input-vocabulary wave, 2026-08-29).
        // Four sibling screens carried an invented `case 45` arm to work around the old
        // KA_BINDINGS accept binding and all four were deleted in that wave; THIS one stays,
        // because the console body really does test both: UpdateRunning @0x824CA420 reads
        // `if (v19 == 45 || v19 == 49)`. Both ids are DWARF-named below
        // (GameSource/Input/GameInputActions.h) -- START and SELECT, two different controls
        // that this one screen deliberately treats alike.

    }

    // ---- GetResourcesToLoad @ 0x824B5A20 ------------------------------------------
    // This state loads its resources internally (UpdateLoadResources), so the generic loader
    // path is handed an EMPTY list -- after null-guarding both out params it writes {NULL, 0}.
    void CarSelectUnlock::GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                             u32* lpuNumberOfResources) const
    {
        CGS_ASSERT_STREAM_AT(lppResourceTuples != NULL, "Invalid pointer", CGS_ARTIST_FILE, 250);   // cpp:250
        CGS_ASSERT_STREAM_AT(lpuNumberOfResources != NULL, "Invalid pointer", CGS_ARTIST_FILE, 251); // cpp:251

        *lppResourceTuples    = NULL;
        *lpuNumberOfResources = 0;
    }

    // ---- OnEnter @ 0x824CA198 -----------------------------------------------------
    void CarSelectUnlock::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // X360: an inlined bare GuiEventStopAptLoadingMovie (GuiEvent<20>(1,12)) pushed onto the
        // output queue (channel 40, size 16) -- StopLoadingScreen() posts exactly that record.
        mpStateInterface->StopLoadingScreen();

        mAnimComponent.Construct(macAnimComponentName, mpStateInterface, NULL);
        mManufacturerLogo.Construct(KAC_MANUFACTURER_LOGO, mpStateInterface, NULL);
        mCarName.Construct(KAC_CAR_NAME, mpStateInterface, NULL);

        mbTickerVisible = false;   // +0x284 (cleared before the help item is constructed)
        mHelpItemContinue.Construct(KAC_HELPITEM_CONTINUE, mpStateInterface, NULL);
        mHelpItemContinue.SetItem("", ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                      ButtonIconComponent::E_PADBUTTON_INVISIBLE);

        mHelpPromptAnimComponent.Construct(macHelpPromptAnimComponentName, mpStateInterface, NULL);

        mHelpPromptVisible  = false;                        // +0x285
        mpGuiCache          = NULL;                         // +0x38
        meInternalState     = E_INTERNALSTATE_GETCACHE;     // +0x3C (0)
        mrTimeScreenVisible = 0.0f;                         // +0x280
    }

    // ---- OnLeave @ 0x824CA2E8 -----------------------------------------------------
    void CarSelectUnlock::OnLeave()
    {
        CGS_ASSERT_AT(mpGuiCache != NULL, "NULL != mpGuiCache", CGS_ARTIST_FILE, 184);   // cpp:184

        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // X360: an inlined bare GuiEventPlayAptMovie (GuiEvent<18>(8,12) { name, level }) pushed
        // onto the view-state channel (41, size 20) -- PlayAptMovie() posts exactly that record.
        // The leave-movie name @0x820046A7 is MEASURED "" (wave L dump: the NUL tail after the
        // "%s..." pool string), confirming the OnlinePreEvent sibling's reading.
        mpStateInterface->PlayAptMovie("", 3);

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        meInternalState = E_INTERNALSTATE_LEFT;   // +0x3C (4)
    }

    // ---- Update -------------------------------------------------------------------
    // The family's fall-through sub-state ladder: each rung re-stamps meInternalState and,
    // when its Update* returns true, falls straight into the next rung in the SAME frame.
    // The in-event queue is cleared unconditionally at the tail, so an event that no rung
    // consumed is still dropped before the next frame.
    void CarSelectUnlock::Update()
    {
        switch (meInternalState)
        {
        case E_INTERNALSTATE_GETCACHE:
            UpdateGetCache();
            // fall through

        case E_INTERNALSTATE_LOADRESOURCES:
            meInternalState = E_INTERNALSTATE_LOADRESOURCES;
            if (!UpdateLoadResources())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_WFINIT:
            meInternalState = E_INTERNALSTATE_WFINIT;
            if (!UpdateWFInit())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_RUNNING:
            meInternalState = E_INTERNALSTATE_RUNNING;
            UpdateRunning();
            break;

        case E_INTERNALSTATE_LEFT:
            // Inert once OnLeave has latched E_INTERNALSTATE_LEFT (no re-stamp, no rung).
            break;

        default:
            // The original streams the fixed prefix, then meInternalState, then a newline
            // into the assert message buffer and fires unconditionally; the macro carries
            // the fixed half of that text.
            // Streamed in place, as ARTIST builds it (cpp:162).
            CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                 CGS_ARTIST_FILE, 162);
            break;
        }

        reinterpret_cast<InGuiEventQueue*>(mpInGuiEventQueue)->Clear();
    }

    // ---- PlayMovie ----------------------------------------------------------------
    // Post the screen's own apt movie at level 3. The original inlines the record the
    // StateInterface helper builds -- GuiEventPlayAptMovie(8, 12) { movie name, level }
    // pushed onto the view-state channel 41 as a 20-byte record -- so the de-inlined call
    // is exact. The name matches this screen's own resource identifier (id 148).
    void CarSelectUnlock::PlayMovie()
    {
        // The movie name is the resource table entry (ARTIST lwz gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CARSELECT_UNLOCK]);
        // DWARF: the inlined StateInterface::PlayAptMovie.
        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CARSELECT_UNLOCK], 3);
    }

    // ---- UpdateGetCache @ 0x824C15A8 ----------------------------------------------
    // Scan the in-event queue for the GuiCache event (type 64) and latch its carried cache
    // pointer into mpGuiCache.
    void CarSelectUnlock::UpdateGetCache()
    {
        CGS_ASSERT_AT(mpGuiCache == NULL, "NULL == mpGuiCache", CGS_ARTIST_FILE, 215 /* ARTIST 0x824C15E0 */);   // cpp:215

        // The event walk every state's GetCache stage shares (OnlineMarkMan::UpdateGetCache is exact in it): the cache
        // event (id 64, DWARF GuiEventCache) carries the pointer, the assert is non-fatal and the store follows it.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != NULL, "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 225 /* ARTIST 0x824C1650 */);   // cpp:225
                mpGuiCache = lpCacheEvent->mpCachePointer;
                break;
            }
        }

        CGS_ASSERT_AT(mpGuiCache != NULL, "NULL != mpGuiCache", CGS_ARTIST_FILE, 234 /* ARTIST 0x824C1680 */);   // cpp:234
    }

    // ---- UpdateLoadResources @ 0x824D8268 -----------------------------------------
    // Once the cache reports the unlock resources loaded, play the movie and prime the
    // expected-apt-component list with the badge + the two animation clips.
    bool CarSelectUnlock::UpdateLoadResources()
    {
        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            PlayMovie();

            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, KAC_MANUFACTURER_LOGO);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mAnimComponent.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mHelpPromptAnimComponent.GetName());
            return true;
        }
        return false;
    }

    // ---- UpdateWFInit @ 0x824B5B28 ------------------------------------------------
    // Wait for the flow's apt components to finish initialising.
    bool CarSelectUnlock::UpdateWFInit()
    {
        CGS_ASSERT_STREAM_AT(mpGuiCache != NULL, "Should have aquired GuiCache in the previous state", CGS_ARTIST_FILE, 317);  // cpp:317

        // ARTIST 0x824B5BC8..0x824B5BD4 renormalises the bool result (clrlwi / cntlzw / rlwinm / xori 1).
        return mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN) != false;
    }

    // ---- UpdateRunning @ 0x824CA420 -----------------------------------------------
    // Drain the in-event queue while the celebration screen runs: tick the visible timer
    // (raising the CONTINUE prompt after the skip timeout), show the unlocked car's badge +
    // name on the new-car event, run the blurb ticker on the unlock event, and advance /
    // close out on player input. Locals, scopes and the typed event records are DWARF's
    // (_compile/BrnGuiScreenUnity.cpp, BrnCarSelectUnlock.cpp:337..:453).
    // Remaining difference (92.8, not exact): the frame slots of the four 16-byte objects and the five spilled string
    // pointers are rotated by one place against ARTIST (ARTIST 0x824CA6A4 puts the arm-73 name buffer at 0xA0, the closed
    // ticker record at 0xB0, the shared 32-byte buffer at 0xC0 and the arm-76 name buffer at 0xE0); every instruction and
    // the arm layout match. 45 arm orders were compiled (best 92.8 as written); no DWARF fact picks the slot order.
    void CarSelectUnlock::UpdateRunning()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:337
        s32 liEventSize;                   // :338
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :339

        // The frame tick is the .rdata literal 1/60 at 0x820139F8 (ARTIST 0x824CA458); DWARF names no constant for it.
        // fcmpu + ble (skip when <= or unordered): the prompt raises only on the ordered
        // strictly-greater side, which C++ `>` matches exactly.
        mrTimeScreenVisible += 0.016666668f;
        if (mrTimeScreenVisible > KF_SCREENSKIPTIMEOUT && !mHelpPromptVisible)
        {
            mHelpItemContinue.SetItem("$GENERAL_OPTION_CONTINUE",
                                      ButtonIconComponent::E_PADBUTTON_SELECT,
                                      ButtonIconComponent::E_PADBUTTON_INVISIBLE);
            mHelpPromptAnimComponent.Run("transin");   // DWARF AnimationComponent::Run (BrnAnimationComponent.h:64)
            mHelpPromptVisible = true;
        }

        while (lpEvent != 0)
        {
            switch (liEventId)
            {

                case KI_EVENT_CAR_UNLOCK:   // 76 -- run the unlocked car's blurb ticker
                {
                    // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                    // itself (cpp:366), and ARTIST reads its member straight from the cursor (0x824CA818 ld the CgsID).
                    const GuiCarUnlockEvent* lpCarUnlockEvent =
                        reinterpret_cast<const GuiCarUnlockEvent*>(lpEvent);   // :366
                    CGS_ASSERT_AT(lpCarUnlockEvent != NULL, "lpCarUnlockEvent", CGS_ARTIST_FILE, 367);   // cpp:367

                    GuiEventTickerClearMessages lClearMessage;   // :370
                    lClearMessage.mbForceFadeOut = true;
                    lClearMessage.mbDeleteChallengeMessages = false;
                    mpStateInterface->OutputGuiEvent(lClearMessage);

                    char lacCarNameId[13];          // :376
                    CgsIDConvertToString(lpCarUnlockEvent->mCurrentCarToUnlock, lacCarNameId);

                    char lacCarBlurbStringId[32];   // :377
                    CgsCore::SPrintf(lacCarBlurbStringId, 31, "CAR_BLURB_%s", lacCarNameId);
                    lacCarBlurbStringId[31] = 0;

                    // Format type 2 -- the same pass-through word the SetTicker sibling posts.
                    GuiEventTickerCustomMessage lTickerMessage;   // :382
                    lTickerMessage.Construct(false, false, true, false);
                    lTickerMessage.AddString(lacCarBlurbStringId, 2);
                    mpStateInterface->OutputGuiEvent(lTickerMessage);

                    mbTickerVisible = true;
                    break;
                }

                case KI_EVENT_CONTROLLER_INPUT_PRESSED:   // 6 -- skip-press clears the ticker
                {
                    const CgsGui::GuiEventControllerInputPressed* lpControllerPressedEvent =
                        static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);   // :394

                    // Same ordered strictly-greater compare as the prompt raise above.
                    if (mrTimeScreenVisible > KF_SCREENSKIPTIMEOUT)
                    {
                        if (lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_START ||
                            lpControllerPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                        {
                            GuiEventTickerClearMessages lGuiEventClearTicker;   // :401
                            lGuiEventClearTicker.mbForceFadeOut = true;
                            lGuiEventClearTicker.mbDeleteChallengeMessages = false;
                            mpStateInterface->OutputGuiEvent(lGuiEventClearTicker);
                        }
                    }
                    break;
                }

                case KI_EVENT_TICKER_ONOFF:   // 538 -- the ticker just closed
                {
                    // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                    // itself (cpp:411), and ARTIST reads its member straight from the cursor (0x824CA770 lbz the active flag).
                    const GuiEventTickerStatus* lpTickerStatus =
                        reinterpret_cast<const GuiEventTickerStatus*>(lpEvent);   // :411
                    if (mbTickerVisible && !lpTickerStatus->mbActive)
                    {
                        mbTickerVisible = false;
                        mHelpPromptAnimComponent.Run("transout");

                        GuiCarUnlockTickerClosed lSelectionEvent;   // :419
                        mpStateInterface->OutputGuiEvent(lSelectionEvent);
                    }
                    break;
                }

                case KI_EVENT_CAR_UNLOCK_ADVANCE:   // 74 -- leave the screen
                    SendStateEvent("ADVANCE");
                    break;

                case KI_EVENT_CAR_UNLOCK_NEW_CAR:   // 73 -- the car to celebrate (8-byte CgsID)
                {
                    // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                    // itself (cpp:441), and ARTIST reads its member straight from the cursor (0x824CA5D4 ld the CgsID).
                    const GuiCarUnlockNewCarEvent* lpNewCarEvent =
                        reinterpret_cast<const GuiCarUnlockNewCarEvent*>(lpEvent);   // :441

                    // Reset the skip timer and drop the CONTINUE prompt back to invisible
                    // ("" @0x820046A7, measured) while the logo animation transitions in.
                    mrTimeScreenVisible = 0.0f;
                    mHelpPromptVisible  = false;
                    mHelpItemContinue.SetItem("", ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                                  ButtonIconComponent::E_PADBUTTON_INVISIBLE);
                    mAnimComponent.Run("transin");

                    // Both list fetches go through the cache's world-data controller; the
                    // X360 inlines GetWorldDataController (its "mpWorldDataController"
                    // assert bakes BrnGuiCache.h:2324 at both sites).
                    mManufacturerLogo.Set(mpGuiCache->GetWorldDataController()->GetVehicleList(),
                                          lpNewCarEvent->mCarModelId);

                    CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 445);   // cpp:445

                    char lacCarNameId[13];         // :447
                    char lacCarNameStringId[32];   // :448

                    const BrnResource::VehicleListEntry* lpVehicleData =
                        mpGuiCache->GetWorldDataController()->GetVehicleList()->GetVehicleData(lpNewCarEvent->mCarModelId);   // :450
                    CGS_ASSERT_AT(lpVehicleData != NULL, "lpVehicleData", CGS_ARTIST_FILE, 451);   // cpp:451

                    // A livery variant shows its PARENT car's name; finish type 2 (or no
                    // parent) keeps the event's own id (`lbz +0xE9` == muLiveryType, then
                    // `ld +0x8` == mParentId). ARTIST 0x824CA688 dereferences lpVehicleData
                    // after the (non-gating) assert, with no guard.
                    if (lpVehicleData->GetLiveryType() == 2)
                    {
                        CgsIDConvertToString(lpNewCarEvent->mCarModelId, lacCarNameId);
                    }
                    else if (lpVehicleData->GetParentId() != 0)
                    {
                        CgsIDConvertToString(lpVehicleData->GetParentId(), lacCarNameId);
                    }
                    else
                    {
                        CgsIDConvertToString(lpNewCarEvent->mCarModelId, lacCarNameId);
                    }

                    CgsCore::SPrintf(lacCarNameStringId, 31, "CAR_CAPS_%s", lacCarNameId);
                    lacCarNameStringId[31] = 0;

                    mCarName.SetLocalisedText(lacCarNameStringId,
                                              CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    break;
                }

                default:
                    break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }
}

#undef CGS_ARTIST_FILE
