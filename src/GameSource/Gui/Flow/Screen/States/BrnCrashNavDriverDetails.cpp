// ===================================================================================
// BrnGui::CrashNavDriverDetails -- the OFFLINE IN-GAME PAUSE SCREEN (the "Driver
// Details" screen the console opens on START during free burn). See the header for the
// entry chain and the measured member layout.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   CrashNavDriverDetails       @0x825001E0  (vtable-only ctor -- the implicit default
//                                             reproduces it; see the header)
//   GetResourcesToLoad          @0x82500308  (inline in the header)
//   OnEnter                     @0x824CEC80
//   OnLeave                     @0x824CEF18
//   Update                      @0x824DEB68
//   UpdateInitSetup             @0x824CF038
//   UpdateSetupLicense          @0x824C1C58
//   UpdateLoadResources         @0x824CF1E0
//   UpdateWFInit                @0x824BFE40
//   UpdateRunning               @0x824B83E0
//   UpdatePermanent             @0x824D9C18
//   ShowMenu                    @0x824BD0A0
//   HandleTriggers              @0x824B8548
//   HandleControllerInputPressed@0x824CF3B8
//   HandleStatData              @0x824B8618
//   UpdateStatsPanel            @0x824B8B80
//   HideTickerMessage           -- X360-INLINED into OnLeave (DWARF cpp:1205), de-inlined
//
// Every .rdata table below was read out of the image with the verified reader (the same
// one the 2026-08-27 GetResourcesToLoad sweep used), NOT guessed:
//   maiEventToObserve   @0x820664F0  {6,21,64,436,438,350,569,538}
//   maResourcesToLoad   @0x82066518  {{144,4},{63,4}}, count @0x82066528 = 2
//     -- type word 4 == E_GUI_RESOURCETYPE_APT (read from the image, NOT assumed:
//        an earlier draft of this file guessed FLAPT_HD_BUNDLE, which is 7)
//   KAPC_STAT_TEXTFIELD_NAMES        @0x82F271B8 (33 pointers)
//   KAPC_DISTRICT_{BILLBOARD,JUMPS,SMASHES}_TEXTFIELD_NAMES @0x82F2723C/50/64 (5 each)
//   KAPC_MENU_TEXT      @0x82F2701C  {"$DDETAILS_LICENSE","$DDETAILS_RECORDS","$DDETAILS_DISCOVER"}
//   the apt movie name  @0x82F27B20  "BrnCrashNavDriverDetails"
// ===================================================================================

#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavDriverDetails.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavDriverDetails.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                     // CgsCore::SnPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"                // CgsDev::StrStreamBase (the two <<-asserts)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"             // CgsLanguage::LanguageManager
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                         // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"    // StateInterface / GuiEventNetworkSuspension / PlayAptMovie
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // VariableEventQueue<18432,16> (in-queue view)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"  // GuiEventAptTriggerPayload / AptEventType
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"             // ButtonIconComponent::EPadButton
#include "GameSource/Gui/BrnGuiCache.h"                                     // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiEventActivateCrashNav / GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                    // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiWorldDataController.h"                       // WorldDataController::GetProgressionData
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                       // GuiEventStatsResponse (event 436)
#include "GameSource/Gui/Events/BrnGuiEventRankProgressResponse.h"          // GuiEventRankProgressResponse (event 438)
#include "SharedClasses/Progression/BrnProgressionData.h"                   // ProgressionData::GetProgressionRankCount
#include <stdlib.h>                                                  // getenv (the [DIAG] stat-text gate)
#include "GameSource/GameState/Progression/BrnProfile.h"                           // BrnProgression::Profile (mpProfile / the finished-game byte)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
// ---- .rdata statics ---------------------------------------------------------------
// @0x820664F0. 6 == controller-action, 21 == apt trigger, 64 == the per-frame GuiCache
// event, 436 == the stats response, 438 == the rank-progress response, 350 == the
// profile-pointer event, 569 == the compressed still image, 538 == (observed, no arm in
// this state's dispatch -- the console registers it and never switches on it).
const s32 CrashNavDriverDetails::maiEventToObserve[8] = { 6, 21, 64, 436, 438, 350, 569, 538 };
const s32 CrashNavDriverDetails::miNumEventsObserved  = 8;

// @0x82066518 / @0x82066528. Ids resolve through BrnGuiCache.cpp's
// gGuiResourceIdentifier: 144 == "BrnCrashNavDriverDetails" (the screen's own apt movie,
// GUIAPT/BRNCRASHNAVDRIVERDETAILS.bundle) and 63 == "B5HelperComponents".
const CgsGui::sResourceTuple CrashNavDriverDetails::maResourcesToLoad[] =
{
    { 144u, CgsGui::E_GUI_RESOURCETYPE_APT },   // BrnCrashNavDriverDetails (the screen's movie)
    {  63u, CgsGui::E_GUI_RESOURCETYPE_APT },   // B5HelperComponents
};
const u32 CrashNavDriverDetails::muNumResourcesToLoad = 2;

namespace
{
    // ---- out-queue channels (the AddEvent selector word) --------------------------

    // ---- observed event ids (the table above, by name at the dispatch sites) ------
    const s32 KI_EVENT_PROFILE_POINTER    = 350;
    const s32 KI_EVENT_STATS_RESPONSE     = 436;
    const s32 KI_EVENT_RANK_PROGRESS      = 438;
    const s32 KI_EVENT_STILL_IMAGE        = 569;

    // ---- controller action sub-ids (payload word +4). Roles are this switch's; the
    //      ids are the console vocabulary (GameInputActions.h: 41/42 the menu pair,
    //      45 GUI_START, 49 GUI_SELECT, 50 GUI_CANCEL, 54/55 the shoulder pair). ----

    // ---- the menu rows the licence/records/discover tabs drive (@0x82F2701C) ------
    const s32 KI_NUM_MENU_ROWS = 3;

    // The apt view-state each menu row transitions the stats panel to (the three
    // literals UpdateStatsPanel pushes at "apt_Transition").
    const char* const KPC_STATS_PANEL_LICENSE  = "License";
    const char* const KPC_STATS_PANEL_RECORDS  = "Records";
    const char* const KPC_STATS_PANEL_DISCOVER = "Discover";

    // ---- apt component names (@0x82F271B8 and the three district tables) ----------



    // The screen's own apt movie and the level it plays on (@0x82F27B20 / `li 3`).

    // ⛔⛔ BANNER CORRECTION (2026-08-29) -- THESE WERE NOT ZERO, AND THE OLD NOTE SAID SO
    // WITH CONFIDENCE. It read: "both read all-zero in the image, and a whole-image scan of
    // the export set finds exactly ONE reference to either address: this file's UpdateWFInit
    // ... A non-zero const Vector2 would have been constant-folded into .rdata; landing
    // zeroed in .bss is the signature of a zero initialiser." Every clause of that is a trap:
    //   * .bss is zero in the image BY DEFINITION -- reading it proves nothing;
    //   * a `const Vector2` whose ctor is not constant-foldable is emitted to .bss and filled
    //     by a DYNAMIC initialiser, so "zero in .bss" is equally the signature of exactly that;
    //   * the scan was over the EXPORT SET, and the writer is an unnamed sub_ IDA never
    //     exported. Scanning the IMAGE for the `lis r?,0x82FB` + displacement pair finds it.
    //
    // THE WRITER: the static initialiser @0x82C54DA0 / @0x82C54DE0 --
    //     0x82C54DA0  lis  r10, 0x8206
    //     0x82C54DAC  lfs  f0, 0x5528(r10)   ; 0x82065528 == 500.0f   -> x
    //     0x82C54DB4  stfs f0, -16(r1)
    //     0x82C54DB8  lfs  f0, -0x4B60(r10') ; 0x8206B4A0 == 420.0f   -> y   (r10' = 0x8207<<16)
    //     0x82C54DBC  stfs f0, -12(r1)
    //     0x82C54DC0  std  r9, 0(r11)        ; r9 == 0 -> the z/w lanes
    //     0x82C54DC4  lis  r11, 0x82FB
    //     0x82C54DCC  addi r11, r11, 0x4A90  ; &KV2_LICENSE_POSITION
    //     0x82C54DD0  lvx128  v0, r0, r10    ; the 16 bytes just built on the stack
    //     0x82C54DD4  stvx128 v0, r0, r11    ; -> 0x82FB4A90
    // and the identical block at 0x82C54DE0 fills 0x82FB4C00 from 0x8206B4A4 == 517.0f and
    // the SAME 0x8206B4A0 == 420.0f. Both floats read out of the unpacked image with the
    // verified reader.
    // ⚠️ Landing these needed a SECOND fix to be visible at all: every reserved apt variable
    // (_x/_y/...) was being discarded with no diagnostic -- see CgsAptCommunicator.cpp (that
    // bug is FIXED; this line only records why). Either fix alone leaves the card where the
    // movie authored it, on top of the stat labels.
    // The console loads each with a single `lvx128 v1` -- one 16-byte VMX quad, which is
    // what a by-value rw Vector2 is -- and passes it straight to LicenseComponent::SetPosition.
    const Vector2 KV2_LICENSE_POSITION(500.0f, 420.0f);   // 0x82FB4A90 (HD)
    const Vector2 KV2_LICENSE_POSITION_SD(517.0f, 420.0f);   // 0x82FB4C00 (SD)

    // The HelpItem button-icon slot the console passes for "no button" (`li 15`); the
    // empty text is X360 unk_820046A7, the image's shared "" literal.

    // The take-photo prompt's localisation key and its button slot (`li 7`).
    const char* const KPC_TAKE_PHOTO_STRINGID = "$CAPS_BUTTON_TAKE_PHOTO";

    // ---- the state in-queue (the committed BrnCrashNavStats / BrnCredits idiom) ----
    typedef CgsModule::VariableEventQueue<18432, 16> DriverDetailsInQueue;

    // The event-64 payload view (the queue delivers the header-stripped payload; the
    // member name is the X360 assert's: "lpCacheEvent->mpCachePointer").

    // The event-350 payload view -- one profile pointer (the X360 reads `*i` and hands
    // it to LicenseComponent::SetProfilePointer / PhotoBoothComponent::SetProfilePointer).
    struct GuiEventProfilePointer : public CgsModule::Event
    {
        BrnProgression::Profile* mpProfile;
    };

    // ---- the small command records the screen posts ------------------------------
    // { 1, 539, 12 } ch 40 / 16 bytes -- posted when the photo booth is cancelled.
    struct GuiEventPhotoBoothCancelled : public CgsGui::GuiEvent<539>
    {
        GuiEventPhotoBoothCancelled() {}
    };

    // { 1, 533, 12 } ch 40 / 16 bytes -- the "front-end screen closed" record, the same
    // one BrnPauseScreen and CrashNavMapMain post on the way back into the game.
    struct GuiEventScreenClosed : public CgsGui::GuiEvent<533>
    {
        GuiEventScreenClosed() {}
    };

    // { 1, 435, 12 } and { 1, 437, 12 } ch 40 / 16 bytes -- the two data requests the
    // screen fires the frame it gets the cache (the stats + rank-progress queries whose
    // 436 / 438 responses UpdatePermanent and UpdateSetupLicense consume). The stats request
    // is BrnGuiEventTypeDefs.h's GuiEventStatsRequest.
    struct GuiEventRankProgressRequest : public CgsGui::GuiEvent<437>
    {
        GuiEventRankProgressRequest() {}
    };

    // The channel-41 apt-movie record UpdateLoadResources posts. The X360 stack-builds it
    // inline rather than calling StateInterface::PlayAptMovie, but the bytes are
    // byte-identical to that helper's ({ 8, 18, 12, name, level } at 20 bytes on 41), so
    // it is de-inlined back to the named record type.
    typedef CgsGui::GuiEventPlayAptMovie GuiEventPlayAptMovieRecord;

    // [DIAG] NOT IN THE X360 BINARY (BRN_SCREEN_DIAG=1). The text HandleStatData left in each
    // field, one line per field, so a live run reads the screen's values without OCR. Called
    // once per stats response (one per screen entry, plus the elite licence card's re-request).
}
const char* CrashNavDriverDetails::KAPC_MENU_TEXT[3] = {
        "$DDETAILS_LICENSE", "$DDETAILS_RECORDS", "$DDETAILS_DISCOVER",
    };
const char* CrashNavDriverDetails::KAPC_STAT_TEXTFIELD_NAMES[33] = {
        "hoursPlayed_cpt",        "percentageComplete_cpt", "totalMileage_cpt",
        "carsWon_cpt",            "carsToShutdown_cpt",     "roadsRuledAmount_cpt",
        "roadRulesTime_cpt",      "roadRulesShowtime_cpt",  "eventsFound_cpt",
        "driveThrusFound_cpt",    "smashes_cpt",            "stunts_cpt",
        "jumps_cpt",              "racesOne_cpt",           "roadRagesOne_cpt",
        "markedManOne_cpt",       "challengesOne_cpt",      "stuntRunsOne_cpt",
        "bestShowtime_cpt",       "bestStuntRun_cpt",       "totalTakedowns_cpt",
        "bestDrift_cpt",          "bestBoostChain_cpt",     "bestOncoming_cpt",
        "bestAirTime_cpt",        "bestSpin_cpt",           "bestBarrelRoll_cpt",
        "bestPowerParking_cpt",   "bestRoadRage_cpt",       "bodyShopsFound_cpt",
        "gasStationsFound_cpt",   "paintShopsFound_cpt",    "carParksFound_cpt",
    };
const char* CrashNavDriverDetails::KAPC_DISTRICT_BILLBOARD_TEXTFIELD_NAMES[5] = { "bbPBH_cpt",  "bbSL_cpt",  "bbHT_cpt",  "bbWM_cpt",  "bbDTP_cpt"  };
const char* CrashNavDriverDetails::KAPC_DISTRICT_JUMPS_TEXTFIELD_NAMES[5] = { "jmpPBH_cpt", "jmpSL_cpt", "jmpHT_cpt", "jmpWM_cpt", "jmpDTP_cpt" };
const char* CrashNavDriverDetails::KAPC_DISTRICT_SMASHES_TEXTFIELD_NAMES[5] = { "smhPBH_cpt", "smhSL_cpt", "smhHT_cpt", "smhWM_cpt", "smhDTP_cpt" };
const char CrashNavDriverDetails::KAC_MENU_COMPONENT[9] = "MenuItem";   // DWARF cpp:56
const char CrashNavDriverDetails::KAC_LICENSECOMP_NAME[12] = "License_cpt";   // DWARF cpp:58
const char CrashNavDriverDetails::KAC_PHOTOBOOTHCOMP_NAME[15] = "PhotoBooth_cpt";   // DWARF cpp:64
const char CrashNavDriverDetails::KAC_STATSPANEL_ANIM_NAME[23] = "statsPanelAnimator_cpt";   // DWARF cpp:66
const char CrashNavDriverDetails::KAC_TAKEPHOTO_PROMPT_NAME[20] = "TakePhotoPrompt_cpt";   // DWARF cpp:148
const char CrashNavDriverDetails::KAC_ACHIEVEMENTS_PROMPT_NAME[22] = "AchievementPrompt_cpt";   // DWARF cpp:68


// ---------------------------------------------------------------- OnEnter @0x824CEC80
// Register the 8 observed ids, POST THE PAUSE (the deactivate pair), build every apt
// component the screen owns, then put the per-visit state back to its cold start and
// fire the stats query.
void CrashNavDriverDetails::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // ⭐ THE PAUSE. Byte-identical to CrashNavMapMain::OnEnter @0x824CCA44/4C/50:
    //     { 8, 191, 12, 0, 0 } ch 40 / 20  == GuiEventActivateCrashNav(false)
    //     { 4,  45, 12, 1    } ch 40 / 16  == GuiEventNetworkSuspension(true)
    // GameBridgeGUIToX_GameState's case 191 turns the 191{0} into game event 93 payload 1
    // -> RequestPause(4) -> action 86 -> mbSimPaused, and ConstructUpdateSetFromFsm then
    // ORs bit 0x1 into the in-game update set.
    GuiEventActivateCrashNav lActivateCrashNav;
    lActivateCrashNav.muActivate = 0u;
    lActivateCrashNav.muParam = 0;
    mpStateInterface->OutputGuiEvent(lActivateCrashNav);

    CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
    lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_RESUME;
    mpStateInterface->OutputGuiEvent(lSuspensionEvent);

    // The 33 stat fields, then the three district columns in lock-step (the X360 runs one
    // loop over the stat names and a second, 5-iteration loop that constructs one field
    // from each district table per pass). Each Construct is the TextField vtable slot 0.
    for (s32 liCurrentTextfield = 0; liCurrentTextfield < KI_NUM_STAT_TEXTFIELDS; ++liCurrentTextfield)
        maStatTextfields[liCurrentTextfield].Construct(KAPC_STAT_TEXTFIELD_NAMES[liCurrentTextfield], mpStateInterface, 0);

    for (s32 lCountyIndex = 0; lCountyIndex < KI_NUM_DISTRICTS; ++lCountyIndex)
    {
        maDistrictBillboardsTextfields[lCountyIndex].Construct(
            KAPC_DISTRICT_BILLBOARD_TEXTFIELD_NAMES[lCountyIndex], mpStateInterface, 0);
        maDistrictJumpsTextfields[lCountyIndex].Construct(
            KAPC_DISTRICT_JUMPS_TEXTFIELD_NAMES[lCountyIndex], mpStateInterface, 0);
        maDistrictSmashesTextfields[lCountyIndex].Construct(
            KAPC_DISTRICT_SMASHES_TEXTFIELD_NAMES[lCountyIndex], mpStateInterface, 0);
    }

    // The menu: 3 rows, no parent, no apt id (`li r6,3; li r7,0; li r8,-1; clrldi r8,r8,32`, i.e. 0xFFFFFFFF zero-extended).
    mMenuComponent.Construct(KAC_MENU_COMPONENT, mpStateInterface, KI_NUM_MENU_ROWS, 0,
                             SelectableGroup::KU64_NO_ID);

    mStatsPanelAnimator.Construct(KAC_STATSPANEL_ANIM_NAME, mpStateInterface, 0);
    mLicenseComponent.Construct(KAC_LICENSECOMP_NAME, mpStateInterface, 0);

    mbShowLicense = false;                                       // stb 0, +0x50DC
    // `li r6,5; li r7,4; li r8,1; li r9,1; li r10,0` == (back = B, confirm = A,
    // take-photo string = TAKEPHOTO, back string = BACK, no parent).
    mPhotoBoothComponent.Construct(KAC_PHOTOBOOTHCOMP_NAME, mpStateInterface,
                                   ButtonIconComponent::E_PADBUTTON_BACK,
                                   ButtonIconComponent::E_PADBUTTON_SELECT,
                                   PhotoBoothComponent::E_TAKEPHOTOSTRING_TAKEPHOTO,
                                   PhotoBoothComponent::E_BACKSTRING_BACK, 0);
    mTakePhotoPrompt.Construct(KAC_TAKEPHOTO_PROMPT_NAME, mpStateInterface, 0);

    mbRefreshTakePhotoPrompt = true;                             // stb 1, +0x56C0
    mbIsCameraConnected      = false;                            // stb 0, +0x56C1
    mAchievementsPrompt.Construct(KAC_ACHIEVEMENTS_PROMPT_NAME, mpStateInterface, 0);

    mpGuiCache                = 0;                               // stw 0, +0x490C
    mbStatsDataReceived       = false;                           // stb 0, +0x4908
    meAchievementsTickerState = E_ACHIEVEMENTS_TICKER_INACTIVE;   // stw 0, +0x56C4

    // { 1, 539, 12 } -- the screen's own "opened" record (the same id the photo-booth
    // cancel arm posts; the console posts it here unconditionally).
    GuiEventPhotoBoothCancelled lOpened;
    mpStateInterface->OutputGuiEvent(lOpened);

    meInternalState = E_INTERNALSTATE_GETCACHE;                  // stw 0, +0x3844
}

// ----------------------------------------------------------- HideTickerMessage (inlined)
// DWARF cpp:1205 (the dump's one local, cpp:1213, is `GuiEventTickerClearMessages
// lClearTickerMessage`; its calls are OutputGuiEvent<GuiEventTickerClearMessages> and
// GuiEventWrapper<...,40>::SetRawEvent). ARTIST keeps no out-of-line copy: the body is the head of
// OnLeave @0x824CEF18 (0x824CEF54..0x824CEF68: two `stb 0` into the scratch pair, then one `sth`
// at wrapper +0xC), so the unity inlines it.
void CrashNavDriverDetails::HideTickerMessage()
{
    GuiEventTickerClearMessages lClearTickerMessage;
    lClearTickerMessage.mbForceFadeOut = false;
    lClearTickerMessage.mbDeleteChallengeMessages = false;
    mpStateInterface->OutputGuiEvent(lClearTickerMessage);
}

// ---------------------------------------------------------------- OnLeave @0x824CEF18
void CrashNavDriverDetails::OnLeave()
{
    if (meAchievementsTickerState == E_ACHIEVEMENTS_TICKER_SHOWING)
    {
        // HideTickerMessage, inlined by the console (DWARF cpp:1205/:1213): the XDK keeps the
        // member out of line here (OnLeave 75.2 with the call, exact with the DWARF local
        // `lClearTicker` (OnLeave's own DWARF local) written in the arm; ARTIST has no out-of-line copy), so the
        // verified baseline stays: the shared ticker clear, both flags 0 (ARTIST 0x824CEF54..0x824CEF68:
        // two `stb 0` into the scratch pair, then one `sth` at wrapper +0xC).
        GuiEventTickerClearMessages lClearTicker;
        lClearTicker.mbForceFadeOut = false;
        lClearTicker.mbDeleteChallengeMessages = false;
        mpStateInterface->OutputGuiEvent(lClearTicker);
    }

    mMenuComponent.Clear();                       // component vtable slot 6 (+0x18)
    mLicenseComponent.ReleaseResources();
    mPhotoBoothComponent.ReleaseResources();

    if (mpGuiCache != 0)
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // Stop the screen's apt movie: the same { 8, 18, 12, name, level } record
    // UpdateLoadResources posts, with the EMPTY name and level 3 -- exactly what
    // StateInterface::PlayAptMovie("", 3) builds (CrashNavStats::OnLeave posts the
    // identical pair through the named helper).
    mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);

    meInternalState = E_INTERNALSTATE_LEAVING;
}

// ----------------------------------------------------------------- Update @0x824DEB68
// The fall-through ladder: each rung that reports "done" advances the state AND runs the
// next rung in the same frame (the X360's chained `goto`s), and every rung except
// LEAVING is followed by the permanent per-frame pass.
void CrashNavDriverDetails::Update()
{
    bool lbIsUpdateActive = true;

    switch (meInternalState)
    {
    case E_INTERNALSTATE_GETCACHE:
        if (!UpdateInitSetup())
            break;
        // fall through
    case E_INTERNALSTATE_SETUPLICENSE:
        meInternalState = E_INTERNALSTATE_SETUPLICENSE;
        if (!UpdateSetupLicense())
            break;
        // fall through
    case E_INTERNALSTATE_LOADRESOURCES:
        meInternalState = E_INTERNALSTATE_LOADRESOURCES;
        if (!UpdateLoadResources())
            break;
        // fall through
    case E_INTERNALSTATE_WFINIT:
        meInternalState = E_INTERNALSTATE_WFINIT;
        if (!UpdateWFInit())
            break;
        // fall through
    case E_INTERNALSTATE_RUNNING:
        meInternalState = E_INTERNALSTATE_RUNNING;
        UpdateRunning();
        break;

    case E_INTERNALSTATE_LEAVING:
        lbIsUpdateActive = false;
        break;

    default:
        // The streamed assert ARTIST builds in place (0x824DEC38..0x824DECD0).
        CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                             CGS_ARTIST_FILE, 358);   // cpp:358
        break;
    }

    if (lbIsUpdateActive == true)
        UpdatePermanent();

    // The console clears its in-queue at the end of every Update, whatever the rung did.
    mpInGuiEventQueue->Clear();
}

// -------------------------------------------------------- UpdateInitSetup @0x824CF038
// Wait for the per-frame GuiCache event, latch the cache into this state and both
// data-owning components, and fire the two profile queries.
bool CrashNavDriverDetails::UpdateInitSetup()
{
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    bool lbReturnValue = false;

    CGS_ASSERT_AT(mpGuiCache == 0, "NULL == mpGuiCache", CGS_ARTIST_FILE, 394);   // cpp:394

    for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        if (liEventId != KI_EVENT_GUI_CACHE)
            continue;

        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0,
                   "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 404);      // cpp:404

        mpGuiCache = lpCacheEvent->mpCachePointer;

        GuiEventStatsRequest lDataRequest;
        mpStateInterface->OutputGuiEvent(lDataRequest);

        GuiEventRankProgressRequest lRankRequestEvent;
        mpStateInterface->OutputGuiEvent(lRankRequestEvent);

        // The two component-side latches (each carries its own assert on the console --
        // BrnLicenseComponent.h:366 and BrnPhotoBoothComponent.h:262).
        mLicenseComponent.SetCachePointer(mpGuiCache);
        mPhotoBoothComponent.SetCachePointer(mpGuiCache);
        lbReturnValue = true;
        break;
    }

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 428);   // cpp:428
    return lbReturnValue;
}

// ----------------------------------------------------- UpdateSetupLicense @0x824C1C58
// Wait for the rank-progress response and hand everything the licence card shows to the
// LicenseComponent, then pick the DMV photo-booth style.
bool CrashNavDriverDetails::UpdateSetupLicense()
{
    // DWARF cpp:446..:449: four plain function-level locals; lbReturnValue is seeded before the
    // cpp:451 assert (ARTIST li r29,0 at 0x824C1C68). The drain is a plain while loop.
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    bool lbReturnValue = false;

    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 451);   // cpp:451

    liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != 0)
    {
        if (liEventId == KI_EVENT_RANK_PROGRESS)
        {
            const GuiEventRankProgressResponse* lpRankResponse =
                reinterpret_cast<const GuiEventRankProgressResponse*>(lpEvent);

            // The console reads the response's rank word INLINE here (lwz +0x20) rather than
            // through GetPlayerRank, because the sentinel is exactly what it is testing for.
            s32 liCurrentRank;
            s32 liPointsToNextRank;
            if (lpRankResponse->HasPlayerFinishedLastRank())
            {
                // No online rank in the response: fall back to the progression table's last
                // rank index (`*(progressionData + 0x14) - 1`).
                liCurrentRank = static_cast<s32>(
                    mpGuiCache->GetWorldDataController()->GetProgressionData()
                        ->GetProgressionRankCount()) - 1;
                liPointsToNextRank = 0;
            }
            else
            {
                liCurrentRank             = lpRankResponse->GetPlayerRank();
                liPointsToNextRank = static_cast<s32>(mpGuiCache->GetLicencePointsToNextRank());
            }

            const BrnProgression::Profile* lpProgressionProfile = mpGuiCache->GetProgressionProfile();
            CGS_ASSERT_AT(lpProgressionProfile != 0, "lpProgressionProfile", CGS_ARTIST_FILE, 477);   // cpp:477

            // lbElite is the SENTINEL ITSELF (the X360 computes it as cntlzw(rank+1)>>5, i.e.
            // "the response carried -1"); lbFinishedGame is the profile's completion byte.
            mLicenseComponent.SetPlayerInfo(mpGuiCache->GetPlayerName(),
                                            lpRankResponse->HasPlayerFinishedLastRank(),
                                            lpProgressionProfile->AreGoldCarsUnlocked(),
                                            liCurrentRank, liPointsToNextRank,
                                            /*lbShowUpgradePending*/ false,
                                            /*lbShowPoints*/ true);

            // `stw 0x5B, +0x5174` -- the photo booth's resource id, i.e. the inlined
            // SetVisualStyle(E_PHOTOBOOTH_STYLE_BASIC) (ARTIST 0x824C1D9C `li r11, 0x5B`: that case stores
            // E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_BASIC == 91; DMV_FULL_PAGE would store 92).
            mPhotoBoothComponent.SetVisualStyle(PhotoBoothComponent::E_PHOTOBOOTH_STYLE_BASIC);

            lbReturnValue = true;
            break;
        }

        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 499);   // cpp:499
    return lbReturnValue;
}

// ---------------------------------------------------- UpdateLoadResources @0x824CF1E0
// Hold until the screen's two resources AND both components' resources are in, then
// re-arm the expected-apt-component bookkeeping for everything this screen owns and
// START THE SCREEN'S APT MOVIE.
bool CrashNavDriverDetails::UpdateLoadResources()
{
    // DWARF cpp:517 lbReturnValue, seeded false before the cpp:519 assert (ARTIST 0x824CF1F0);
    // the three resource gates chain into one if (0x824CF224..0x824CF274), the movie name is
    // the resource table entry (lwz gGuiResourceIdentifier[144], the inlined PlayAptMovie).
    bool lbReturnValue = false;
    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 519);   // cpp:519

    if (mpGuiCache != 0
        && mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad) == true
        && mLicenseComponent.EnsureResourcesAreLoaded()
        && mPhotoBoothComponent.EnsureResourcesAreLoaded())
    {
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

        // Every text field, the stats-panel animator and the take-photo prompt register their
        // apt component name with the cache (the X360 passes each component's macName to the
        // name-hashing GuiCache::AppendExpectedAptComponent overload).
        for (s32 liCurrentTextfield = 0; liCurrentTextfield < KI_NUM_STAT_TEXTFIELDS; ++liCurrentTextfield)   // DWARF cpp:529
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, maStatTextfields[liCurrentTextfield].GetName());

        for (s32 lCountyIndex = 0; lCountyIndex < KI_NUM_DISTRICTS; ++lCountyIndex)   // DWARF cpp:535
        {
            mpGuiCache->AppendExpectedAptComponent(
                E_GUIFLOW_SCREEN, maDistrictBillboardsTextfields[lCountyIndex].GetName());
            mpGuiCache->AppendExpectedAptComponent(
                E_GUIFLOW_SCREEN, maDistrictJumpsTextfields[lCountyIndex].GetName());
            mpGuiCache->AppendExpectedAptComponent(
                E_GUIFLOW_SCREEN, maDistrictSmashesTextfields[lCountyIndex].GetName());
        }

        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mStatsPanelAnimator.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTakePhotoPrompt.GetName());

        mMenuComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
        mLicenseComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN);
        mPhotoBoothComponent.AppendExpectedAptComponents(E_GUIFLOW_SCREEN);

        mLicenseComponent.OnLoad();
        mPhotoBoothComponent.OnLoad();

        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CRASHNAV_DRIVER_DETAILS],
                                       KI_APT_MOVIE_LEVEL);
        lbReturnValue = true;
    }
    return lbReturnValue;
}

// ----------------------------------------------------------- UpdateWFInit @0x824BFE40
// Wait for the apt components to initialise, bring the menu up, place the licence card,
// and (if the stats already arrived) re-push every field's stored text now that its clip
// exists.
bool CrashNavDriverDetails::UpdateWFInit()
{
    bool lbReturnValue = false;   // DWARF local cpp:578

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 581);   // cpp:581

    if (mpGuiCache != 0 && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN) == true)
    {
        ShowMenu();

        mbShowLicense = true;
        if (mpGuiCache->IsHighDefinition())
        {
            mLicenseComponent.SetPosition(KV2_LICENSE_POSITION);
        }
        else
        {
            mLicenseComponent.SetPosition(KV2_LICENSE_POSITION_SD);
        }

        if (mbStatsDataReceived == true)
        {
            // The text was formatted before the clips existed: re-push it (DWARF inlines
            // TextField::RefreshText, h:215).
            for (s32 liCurrentTextfield = 0; liCurrentTextfield < KI_NUM_STAT_TEXTFIELDS; ++liCurrentTextfield)
                maStatTextfields[liCurrentTextfield].RefreshText();

            for (s32 lCountyIndex = 0; lCountyIndex < KI_NUM_DISTRICTS; ++lCountyIndex)
            {
                maDistrictBillboardsTextfields[lCountyIndex].RefreshText();
                maDistrictJumpsTextfields[lCountyIndex].RefreshText();
                maDistrictSmashesTextfields[lCountyIndex].RefreshText();
            }
        }

        lbReturnValue = true;
    }

    // ⛔⛔ THE ACHIEVEMENTS TICKER / "PARADISE AWARDS" PROMPT IS **OFF IN ARTIST**. THIS BLANK
    // SetItem IS FAITHFUL -- DO NOT "RESTORE" IT (verified negative, 2026-08-29).
    //
    // Someone comparing this screen against a RETAIL PS3 shot will see a second bottom prompt
    // ("PARADISE AWARDS" + the square glyph) beside RETURN TO GAME, and a ticker line reading
    // "Press the square button to access your Paradise Awards." Neither is missing from this
    // reconstruction: the X360 build we transcribe does not have them.
    //
    // MEASURED, both sides:
    //   * X360 ARTIST. The whole class is 16 functions (identity.json); +0x56C8
    //     (mAchievementsPrompt) is touched in exactly THREE of them and +0x56C4
    //     (meAchievementsTickerState) in exactly TWO -- scanned over the `assembly` listings,
    //     not just the pseudocode:
    //         ctor @0x825001E0        vptr store only
    //         OnEnter @0x824CEC80     Construct(+0x56C8); stw 0 -> +0x56C4 (INACTIVE)
    //         UpdateWFInit @0x824BFE40  THIS call -- SetItem(&unk_820046A7, 15, 15)
    //         OnLeave @0x824CEF18     cmpwi +0x56C4, 1  -> HideTickerMessage
    //     `unk_820046A7` is the image's shared "" literal (it is what AptString::Create and
    //     MassiveBaseObject::SetLastError pass for an empty string), and 15 == 15 ==
    //     E_PADBUTTON_INVISIBLE. So meAchievementsTickerState is written ONLY to INACTIVE and
    //     can never reach E_ACHIEVEMENTS_TICKER_SHOWING; the OnLeave arm and HideTickerMessage
    //     are dead code the console still links. There is no `$ACHIEVEMENTS` string anywhere in
    //     the ARTIST export set, and there is no `BrnGui::CrashNavAchievements` class either --
    //     the screen that prompt would open DOES NOT EXIST in this build.
    //   * DecFIGS PS3 (Dec-2007) -- the second witness, and it HAS the feature:
    //         UpdateWFInit @0x4D9CD0 (PS3) calls, at BOTH exits,
    //             HelpItem::SetItem(this+22208, "$ACHIEVEMENTS",
    //                               E_PADBUTTON_OPTION0 /*6, the square glyph*/,
    //                               E_PADBUTTON_INVISIBLE);
    //         UpdatePermanent @0x50D1AC (PS3) carries an arm for GUI EVENT 523 that runs the
    //             INACTIVE -> SHOWING -> SHOWN ladder, builds a GuiEventTickerCustomMessage
    //             (id 537 -- see the id-536 note above) and asserts "Unrecognised
    //             achievements ticker state" at BrnCrashNavDriverDetails.cpp:810.
    //         `BrnCrashNavAchievements.h` exists in the DecFIGS DWARF tree.
    //     The X360 UpdatePermanent's switch is {6, 21, 350} + {436, 569} -- no 523 -- and 523 is
    //     not in maiEventToObserve either, so the event could not be delivered even if it were.
    //
    // ⇒ This is a PLATFORM/BUILD delta, not a decomp defect: the X360 shows achievements through
    // the Xbox Guide (BrnGameState::AchievementManagerX360 -> XUserWriteAchievements), so the
    // in-game awards list is a PS3 thing (AchievementManagerPS3), and ARTIST ships the prompt
    // blanked with the movie's `AchievementPrompt_cpt` component still authored in the .apt.
    // Adding it back would mean transcribing the PS3 build over the X360 spine -- a deliberate
    // cross-build import, which the ladder does not allow without an explicit decision.
    //
    // Unconditional, outside the gate (the X360 runs it on the fall-through too): blank
    // the achievements prompt.
    // `li r5,15; li r6,15` -- E_PADBUTTON_INVISIBLE on both slots, i.e. text only.
    mAchievementsPrompt.SetItem("",
                                ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                ButtonIconComponent::E_PADBUTTON_INVISIBLE);
    return lbReturnValue;
}

// ---------------------------------------------------------- UpdateRunning @0x824B83E0
// The steady state: keep the take-photo prompt in step with the camera, and keep the
// licence card's visibility in step with the photo booth's.
bool CrashNavDriverDetails::UpdateRunning()
{
    // No DecFIGS local covers this function (DWARF lists none): the camera status is read at each use, as ARTIST does
    // (0x824B8458 / 0x824B8474 / 0x824B84A4 reload the cache word).
    if (mbRefreshTakePhotoPrompt)
    {
        // With a menu row other than "License" highlighted, or no camera attached, the
        // prompt is blank; otherwise it offers the take-photo button. `li r5,7` / `li r5,15`:
        // E_PADBUTTON_OPTION1 offers the glyph, E_PADBUTTON_INVISIBLE blanks it.
        if (mMenuComponent.miHighlightedIndex == 0)
        {
            if (mpGuiCache->GetCamStatus() != 0)
            {
                mTakePhotoPrompt.SetItem(KPC_TAKE_PHOTO_STRINGID, ButtonIconComponent::E_PADBUTTON_OPTION1,
                                         ButtonIconComponent::E_PADBUTTON_INVISIBLE);
            }
            else
            {
                mTakePhotoPrompt.SetItem("", ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                         ButtonIconComponent::E_PADBUTTON_INVISIBLE);
            }
        }
        else
        {
            mTakePhotoPrompt.SetItem("", ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                     ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        }

        mbRefreshTakePhotoPrompt = false;
    }

    // Camera hot-plug: any change in "a camera is attached" re-arms the prompt next frame.
    if (mbIsCameraConnected != (mpGuiCache->GetCamStatus() != 0))
        mbRefreshTakePhotoPrompt = true;

    mbIsCameraConnected = (mpGuiCache->GetCamStatus() != 0);

    // The camera went away while the booth was open: shut the booth and put the licence
    // back on screen.
    if (mPhotoBoothComponent.IsActive() && mpGuiCache->GetCamStatus() == 0)
    {
        mPhotoBoothComponent.HideComponent(false);
        mbShowLicense = true;
    }

    // ARTIST 0x824B84C0..0x824B8518: the show test and the visibility test are one condition, and the hide arm
    // re-tests mbShowLicense on the path that arrives with the licence visible (0x824B84F4 cmplwi r11,0).
    if (mbShowLicense && !mLicenseComponent.IsVisible())
    {
        if (mLicenseComponent.IsFirstResourceLoaded())
            mLicenseComponent.ShowLicense(false);
    }
    else if (!mbShowLicense && mLicenseComponent.IsVisible() && !mLicenseComponent.IsHiding())
    {
        mLicenseComponent.HideLicense();
    }

    mPhotoBoothComponent.SendPlayerPictureEvent();
    mLicenseComponent.SendPlayerPictureEvent();
    return true;
}

// -------------------------------------------------------- UpdatePermanent @0x824D9C18
// The per-frame event pass that runs under every rung of the ladder.
bool CrashNavDriverDetails::UpdatePermanent()
{


    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
        case KI_EVENT_CONTROLLER_INPUT_PRESSED:
            if (meInternalState == E_INTERNALSTATE_RUNNING)
                HandleControllerInputPressed(lpEvent);
            break;

        case KI_EVENT_APT_TRIGGER:
            HandleTriggers(lpEvent);
            break;

        case KI_EVENT_PROFILE_POINTER:
        {
            const GuiEventProfilePointer* lpProfileEvent =
                reinterpret_cast<const GuiEventProfilePointer*>(lpEvent);
            mLicenseComponent.SetProfilePointer(lpProfileEvent->mpProfile);
            mPhotoBoothComponent.SetProfilePointer(lpProfileEvent->mpProfile);
            break;
        }

        case KI_EVENT_STATS_RESPONSE:
        {
            mbStatsDataReceived = true;
            const GuiEventStatsResponse* lpCurrentStats =
                reinterpret_cast<const GuiEventStatsResponse*>(lpEvent);
            HandleStatData(lpCurrentStats);
            // [DIAG] BRN_SCREEN_DIAG only -- not in the X360 binary.
            // The percentage-complete word the licence card shows: +0xC4 of the same record
            // (the console reads `i[49]`).
            mLicenseComponent.SetPercentageComplete(lpCurrentStats->miPercentageComplete);
            break;
        }

        case KI_EVENT_STILL_IMAGE:
            mPhotoBoothComponent.HandleCompressedStillImageEvent(lpEvent);
            break;

        default:
            break;
        }
    }

    mMenuComponent.Update();   // component vtable slot 5 (+0x14) == SelectableGroup::Update
    return true;
}

// ---------------------------------------------------------------- ShowMenu @0x824BD0A0
void CrashNavDriverDetails::ShowMenu()
{
    mMenuComponent.SetupMenu(KI_NUM_MENU_ROWS, /*lbWrap*/ true);
    // An equality exit test: ARTIST closes the loop with `cmpw ; bne` (@0x824BD0F0).
    for (s32 liIndex = 0; liIndex != KI_NUM_MENU_ROWS; ++liIndex)
        mMenuComponent.SetText(liIndex, KAPC_MENU_TEXT[liIndex]);
}

// ---------------------------------------------------------- HandleTriggers @0x824B8548
// Route the apt trigger to the licence card: type 1 is a load trigger, type 4 a
// transition trigger. Everything else is ignored.
void CrashNavDriverDetails::HandleTriggers(const CgsModule::Event* lpEvent)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0,
        "Invalid event in CrashNavDriverDetails::::HandleTriggers", "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavDriverDetails.cpp", 1023); // cpp:1023

    const CgsGui::GuiEventAptTriggerPayload* lpAptTrigger =
        reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);

    // The X360 tests the payload's leading word against 1 and 4, which the DWARF's own
    // AptEventType names E_APT_EVENT_ONLOAD and E_APT_EVENT_TRANSITION_COMPLETE.
    if (lpAptTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
        mLicenseComponent.HandleAptLoadTriggers(lpAptTrigger);
    else if (lpAptTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE)
        mLicenseComponent.HandleAptTransitionTriggers(lpAptTrigger);
}

// ---------------------------------------- HandleControllerInputPressed @0x824CF3B8
// ⭐ THE RESUME LIVES HERE. Cases 45 (GUI_START) and 50 (GUI_CANCEL) post the exact
// mirror of OnEnter's pause pair and send "GO_BACK", which the BRNSCREENFSM turns into
// Transition_111CN_D_DETAIL_4INGAME.
void CrashNavDriverDetails::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
{
    const s32 liAction = *reinterpret_cast<const s32*>(
        reinterpret_cast<const u8*>(lpEvent) + 4);

    switch (liAction)
    {
    case E_GAMEINPUTACTIONS_GUI_LSHOULDER:
        SendStateEvent("TOGGLE_LEFT");
        break;

    case E_GAMEINPUTACTIONS_GUI_RSHOULDER:
        SendStateEvent("TOGGLE_RIGHT");
        break;

    case E_GAMEINPUTACTIONS_GUI_SELECT:
        if (mPhotoBoothComponent.IsActive()
            && mLicenseComponent.IsFirstResourceLoaded()
            && mPhotoBoothComponent.Select())
        {
            mbShowLicense = true;
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_START:
    case E_GAMEINPUTACTIONS_GUI_CANCEL:
        if (mPhotoBoothComponent.IsActive())
        {
            // Inside the photo booth these two back OUT of the booth, not out of the
            // screen.
            if (mLicenseComponent.IsFirstResourceLoaded() && mPhotoBoothComponent.Cancel())
            {
                GuiEventPhotoBoothCancelled lCancelled;
                mpStateInterface->OutputGuiEvent(lCancelled);
                mbShowLicense = true;
            }
        }
        else
        {
            // ⭐ THE RESUME, in the console's own order.
            CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
            lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
            mpStateInterface->OutputGuiEvent(lSuspensionEvent);

            GuiEventScreenClosed lClosed;
            mpStateInterface->OutputGuiEvent(lClosed);

            GuiEventActivateCrashNav lActivateCrashNav;
            lActivateCrashNav.muActivate = 1u;
            lActivateCrashNav.muParam = 0;
            // This object already carries ARTIST's {8,191,12}+payload record.
            // Keep those bytes and put the record on GuiEventOut for the PC drain.
            mpStateInterface->OutputGuiEvent(lActivateCrashNav);

            SendStateEvent("GO_BACK");             // CN_D_DETAIL(111) -> INGAME(4)
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_UP:
        // Menu vtable +0x38 == MenuComponent::HighlightPrevious (@0x824E4DE8, which tail-
        // calls SelectableGroup::HighlightPrevious with lbQuiet false). Verified against
        // the vtable at off_82074068, NOT against slot order.
        if (!mPhotoBoothComponent.IsActive())
        {
            mMenuComponent.HighlightPrevious();
            mbRefreshTakePhotoPrompt = true;
            UpdateStatsPanel();
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_DOWN:
        // Menu vtable +0x34 == HighlightNext (@0x824E4DE0).
        if (!mPhotoBoothComponent.IsActive())
        {
            mMenuComponent.HighlightNext();
            mbRefreshTakePhotoPrompt = true;
            UpdateStatsPanel();
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_OPTION1:
        if (mMenuComponent.miHighlightedIndex == 0
            && !mPhotoBoothComponent.IsActive()
            && mpGuiCache->GetCamStatus() != 0)
        {
            mbShowLicense = false;
            mPhotoBoothComponent.ShowComponent(false);
        }
        break;

    default:
        break;
    }
}

// ------------------------------------------------------- UpdateStatsPanel @0x824B8B80
// The highlighted menu row picks the stats-panel apt view state, and row 0 ("License")
// is the only one that shows the licence card.
void CrashNavDriverDetails::UpdateStatsPanel()
{
    // ARTIST 0x824B8B90..0x824B8BA8: a switch on the highlighted row (SelectableGroup::
    // GetHighlightedIndex, a header-inline accessor in DWARF), no local; each case runs the same
    // view-state transition (DWARF lists three AnimationComponent::Run calls) and the default arm is
    // the streamed assert alone (no separate debug print), which reads the index again.
    switch (mMenuComponent.GetHighlightedIndex())
    {
    case 0:
        mbShowLicense = true;
        mStatsPanelAnimator.AddOutputAptViewState("apt_Transition", KPC_STATS_PANEL_LICENSE, false);
        break;
    case 1:
        mbShowLicense = false;
        mStatsPanelAnimator.AddOutputAptViewState("apt_Transition", KPC_STATS_PANEL_RECORDS, false);
        break;
    case 2:
        mbShowLicense = false;
        mStatsPanelAnimator.AddOutputAptViewState("apt_Transition", KPC_STATS_PANEL_DISCOVER, false);
        break;
    default:
        CGS_FAIL_STREAM_AT("Unhandled menu option index " << mMenuComponent.GetHighlightedIndex()
                           << " in CrashNavDriverDetails::UpdateStatsPanel()\n", CGS_ARTIST_FILE, 1200);   // cpp:1200
        break;
    }
}

// ----------------------------------------------------------- HandleStatData @0x824B8618
// Fill all 33 stat fields plus the three 5-district columns from the stats response.
//
// READ BY NAME. GuiEventStatsResponse (BrnGuiEventStatsResponse.h) names every field of the
// 432-byte record at the console's offsets; each read below carries the X360 load it replaces.
// Every textfield, offset, format id and key string is the console's, in the console's order.
//
// ⛔ [owner list 2026-09-28, L6] TWO OF THESE ARE FLOATS, AND THE s32 BYTE CURSOR THIS FUNCTION
// USED TO READ THROUGH TURNED THEM INTO INTEGERS. The producer stores +0xF4 / +0xF8 with `stfs`
// (TranslateGameActionsToGuiEvents case 180 @0x823ECA6C / @0x823ECA84), and this consumer loads
// them with `lfs`:
//     0x824B8968  lfs  f1, 0xF4(r31)                  -> SetLocalisedText(f32, 5): the air time as is
//     0x824B8978  lfs  f0, 0xF8(r31) / fctiwz / stfiwx -> "%d" of the TRUNCATED spin angle
// The old `static_cast<f32>(Word(0xF4))` and `"%d", Word(0xF8)` reinterpreted the IEEE bits: a
// 7.43 s best air time printed as "-21474836.-48 Seconds" and a 373.1 degree spin as
// "1,136,300,654 Degrees". Every other field is a word -- `lwz`, then `extsw/std/lfd/fcfid/frsp`
// where the field takes a float (the time played, the mileage, the best drift, the best oncoming).
void CrashNavDriverDetails::HandleStatData(const GuiEventStatsResponse* lpStatsEvent)
{
    CGS_ASSERT_AT(lpStatsEvent != 0,
        "lpStatsEvent", CGS_ARTIST_FILE, 1050); // ARTIST 0x824B8644
    CGS_ASSERT_AT(mpGuiCache != 0,
        "mpGuiCache", CGS_ARTIST_FILE, 1051);   // ARTIST 0x824B866C

    typedef CgsLanguage::LanguageManager LM;
    const LM* lpLanguageManager = mpStateInterface->GetLanguageManager();

    char lacStatBuffer[64]; // ARTIST 0x824B8620 and 0x824B86EC
    lacStatBuffer[sizeof(lacStatBuffer) - 1] = 0;

    // --- the plain single-value fields -------------------------------------------
    maStatTextfields[0].SetLocalisedText(static_cast<f32>(lpStatsEvent->miTimePlayed),         // lwz 0x20
                                         LM::E_FORMAT_HOURS_MINUTES_SECONDS);
    maStatTextfields[1].SetLocalisedText(lpStatsEvent->miPercentageComplete,                   // lwz 0xC4
                                         LM::E_FORMAT_PERCENTAGE);
    maStatTextfields[2].SetLocalisedText(static_cast<f32>(lpStatsEvent->miDistanceOffline),    // lwz 0x1C
                                         LM::E_FORMAT_AUTO_DISTANCE_LONG);

    // --- the "x of y" fields ------------------------------------------------------
    CgsUnicode::CgsUtf8* const lpFormattedText = reinterpret_cast<CgsUnicode::CgsUtf8*>(lacStatBuffer);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miCarsCollected,            // 0x24
                                          lpStatsEvent->miCarsTotal, 64);                      // 0x28
    maStatTextfields[3].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);

    maStatTextfields[4].SetLocalisedText(lpStatsEvent->miCarsToShutdown,                       // 0xC0
                                         LM::E_FORMAT_INTEGER);

    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mRoadsRuledComplete,        // 0xB4
                                          lpStatsEvent->mNumberOfRoads, 64);                   // 0xB8
    maStatTextfields[5].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mRoadsRuledTime,            // 0xAC
                                          lpStatsEvent->mNumberOfRoads, 64);                   // 0xB8
    maStatTextfields[6].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mRoadsRuledCrash,           // 0xB0
                                          lpStatsEvent->mNumberOfRoads, 64);                   // 0xB8
    maStatTextfields[7].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miEventsFound,              // 0x104
                                          lpStatsEvent->miTotalEvents, 64);                    // 0x108
    maStatTextfields[8].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miSmashes,                  // 0x70
                                          lpStatsEvent->miSmashTot, 64);                       // 0x74
    maStatTextfields[10].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miStunts,                   // 0x78
                                          lpStatsEvent->miStuntTot, 64);                       // 0x7C
    maStatTextfields[11].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miJumps,                    // 0x68
                                          lpStatsEvent->miJumpTot, 64);                        // 0x6C
    maStatTextfields[12].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);

    // --- the per-event-type "won" counts ------------------------------------------
    maStatTextfields[13].SetLocalisedText(lpStatsEvent->miRacesWon,      LM::E_FORMAT_INTEGER);  // 0xCC
    maStatTextfields[14].SetLocalisedText(lpStatsEvent->miRoadRagesWon,  LM::E_FORMAT_INTEGER);  // 0xD0
    maStatTextfields[15].SetLocalisedText(lpStatsEvent->miMarkedManWon,  LM::E_FORMAT_INTEGER);  // 0xD4
    maStatTextfields[16].SetLocalisedText(lpStatsEvent->miChallengesWon, LM::E_FORMAT_INTEGER);  // 0xD8
    maStatTextfields[17].SetLocalisedText(lpStatsEvent->miStuntRunsWon,  LM::E_FORMAT_INTEGER);  // 0xDC
    maStatTextfields[18].SetLocalisedText(lpStatsEvent->miBestShowtime,  LM::E_FORMAT_MONEY);    // 0xE0

    // --- the "best" records, each a localisation key with one integer parameter ----
    CgsCore::SnPrintf(lacStatBuffer, 64, "%d", lpStatsEvent->miHighestStuntScore);                 // 0x100
    maStatTextfields[19].SetLocalisedText("CV_PANEL_EVENTS_SCORE", LM::E_FORMAT_ID_LOOKUP,
                                          1, lacStatBuffer, LM::E_FORMAT_INTEGER);

    maStatTextfields[20].SetLocalisedText(lpStatsEvent->miTotalTakedowns,                      // 0x88
                                          LM::E_FORMAT_INTEGER);
    maStatTextfields[21].SetLocalisedText(static_cast<f32>(lpStatsEvent->miBestDrift),         // 0xEC
                                          LM::E_FORMAT_AUTO_DISTANCE_LONG);

    CgsCore::SnPrintf(lacStatBuffer, 64, "%d", lpStatsEvent->miBestBoostChain);                    // 0xE8
    maStatTextfields[22].SetLocalisedText("STAT_BURNOUTS", LM::E_FORMAT_ID_LOOKUP,
                                          1, lacStatBuffer, LM::E_FORMAT_INTEGER);

    maStatTextfields[23].SetLocalisedText(static_cast<f32>(lpStatsEvent->miBestOncoming),      // 0xF0
                                          LM::E_FORMAT_AUTO_DISTANCE_LONG);
    maStatTextfields[24].SetLocalisedText(lpStatsEvent->mfBestAirtime,                         // lfs 0xF4
                                          LM::E_FORMAT_SECONDS_HUNDREDTHS_LONG);

    // `fctiwz` truncates toward zero, as the C++ conversion does.
    CgsCore::SnPrintf(lacStatBuffer, 64, "%d", static_cast<s32>(lpStatsEvent->mfBestSpin));        // lfs 0xF8
    maStatTextfields[25].SetLocalisedText("STAT_DEGREES", LM::E_FORMAT_ID_LOOKUP,
                                          1, lacStatBuffer, LM::E_FORMAT_INTEGER);

    CgsCore::SnPrintf(lacStatBuffer, 64, "%d", lpStatsEvent->miBestNumBarrelRolls);                // 0xFC
    maStatTextfields[26].SetLocalisedText("x %1", LM::E_FORMAT_TEXT,
                                          1, lacStatBuffer, LM::E_FORMAT_INTEGER);

    maStatTextfields[27].SetLocalisedText(lpStatsEvent->miPowerParkingBest,                    // 0x2C
                                          LM::E_FORMAT_PERCENTAGE);
    maStatTextfields[28].SetLocalisedText("CV_PANEL_EVENTS_TD_COUNT", LM::E_FORMAT_ID_LOOKUP,
                                          lpStatsEvent->miBestRoadRageTakedownCount,          // 0xE4
                                          LM::E_FORMAT_INTEGER);

    // --- the three district columns, one district per pass ------------------------
    // The X360 walks one word cursor from event+0x134 (0x824B8A1C) and reads the three "found"
    // counts at +0/+0x14/+0x28 and their totals at +0x3C/+0x50/+0x64 -- element lCountyIndex of
    // each of the six named district arrays.
    for (s32 lCountyIndex = 0; lCountyIndex < KI_NUM_DISTRICTS; ++lCountyIndex)
    {
        lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mBillboardStunts[lCountyIndex],
                                              lpStatsEvent->mMaxBillboardStunts[lCountyIndex], 64);
        maDistrictBillboardsTextfields[lCountyIndex].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);

        lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mJumpStunts[lCountyIndex],
                                              lpStatsEvent->mMaxJumpStunts[lCountyIndex], 64);
        maDistrictJumpsTextfields[lCountyIndex].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);

        lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->mSmashStunts[lCountyIndex],
                                              lpStatsEvent->mMaxSmashStunts[lCountyIndex], 64);
        maDistrictSmashesTextfields[lCountyIndex].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    }

    // --- the four "found" tallies the console formats after the district loop ------
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miTotalDriveThrusFound,     // 0x130
                                          lpStatsEvent->miTotalDriveThrus, 64);                // 0x12C
    maStatTextfields[9].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miGasStationsFound,         // 0x110
                                          lpStatsEvent->miGasStationsTotal, 64);               // 0x120
    maStatTextfields[30].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miPaintShopsFound,          // 0x114
                                          lpStatsEvent->miPaintShopsTotal, 64);                // 0x124
    maStatTextfields[31].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miBodyShopsFound,           // 0x10C
                                          lpStatsEvent->miBodyShopsTotal, 64);                 // 0x11C
    maStatTextfields[29].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
    // "carParksFound_cpt" is fed the JUNK-YARD pair -- the console's own choice.
    lpLanguageManager->FormatXoverYString(lpFormattedText, lpStatsEvent->miJunkYardsFound,           // 0x118
                                          lpStatsEvent->miJunkYardsTotal, 64);                 // 0x128
    maStatTextfields[32].SetLocalisedText(lacStatBuffer, LM::E_FORMAT_TEXT);
}

}
