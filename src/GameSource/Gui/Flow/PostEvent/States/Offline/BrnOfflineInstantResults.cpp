// ===================================================================================
// BrnGui::InstantResultsState  -- the offline post-event instant-results presentation state
//   class:BrnGui::InstantResultsState
//
// ⭐⭐ THE CHAIN IN FRONT OF THIS STATE: ModeManager::FinishCurrentMode -> ShowModeResults
// posts game action 37 -> the bridge translates it to GUI 291 -> InGame::Update case 291 ->
// SendStateEvent("TO_OFF_POST") -> the screen flow ENTERS THIS STATE.
//
// FUNCTIONS BODIED HERE (X360 addresses; instruction counts from the exports):
//   InstantResultsState (ctor)     @0x825006D8 ( 56)   OnEnter        @0x824C3398 (357)
//   OnLeave                        @0x824C3930 (208)   Update         @0x824DF760 (244)
//   HandleIncomingEvents           @0x824DBAD8 (427)
//   AppendAllExpectedComponents    @0x824BB458 ( 31)   AppendExpectedScreenComponents
//                                                                     @0x824B3CB0 ( 83)
//   SelectSubstates                @0x824D59B0 ( 49)   UpdateSubstate @0x824DC188 (133)
//   TickSubstateAndEndIfDone       @0x824BB4D8 ( 27)   HasSubstateTimedOut @0x824B48C8 ( 52)
//   TriggerExitResults             @0x824D58A8 ( 66)   WillShowCredits @0x824C5C38 ( 59)
//   GetNextSubstate                @0x824B3820         ResetStateTimer @0x824B38C0
//   SetEventIconResource           @0x824B39B0         SetupComponents @0x824B3FF0 (492)
//   UpdateEventResults             @0x824BE228 (184)   UpdateSecondResultsPage
//                                                                     @0x824BE508 (103)
//   UpdateTakePhotoPage            @0x824C3C70         UpdateRankUp    @0x824BE6A8 ( 77)
//   UpdateLeaving                  @0x824BE7E0 ( 68)   HandleAptTriggers @0x824BDAB8 (475)
//
//   HandleControllerInput          @0x824B3E00 (124)   UpdatePhoto    @0x824B47C8 ( 55)
// RenderDebug @0x824BAF00 is reconstructed below; it remains diagnostic-only.
// ===================================================================================
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"
#include "GameSource/Input/GameInputActions.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.cpp"
#define CGS_ARTIST_FILE_BRNPHOTOBOOTHCOMPONENT_H "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnPhotoBoothComponent.h"
#define CGS_ARTIST_INSTANTRESULTS_H "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStream
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::Event
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // PlayAptMovie / Register
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"  // GuiEventAptTrigger(Payload)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"              // Playback::Name::MakeHash
#include "GameSource/Gui/BrnGuiWorldDataController.h"                     // GetProgressionData
#include "SharedClasses/Progression/BrnProgressionData.h"                 // GetProgressionRankCount
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiEventShowHideSatNav / ShowHideBoostBar
#include "GameSource/GameState/Progression/BrnProfile.h"  // BrnProgression::Profile getters
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf / SnPrintf
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"  // ParameterFormatType
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"  // ButtonIconComponent::EPadButton
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // BrnGameState::GameStateModuleIO::EGameModeType (assert bounds)

#include "SharedClasses/DataLists/VehicleList.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include <cstring>   // strcmp / strstr (HandleAptTriggers' component-name matching)
#include <cstdlib>   // getenv (the BRN_LOSE_DIAG witness)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventPlayMusicOnMenuStream) == 8),
              "ARTIST menu-music payload is eight bytes");
CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventWrapper<CgsGui::GuiEventPlayMusicOnMenuStream, 40>) == 20),
              "X360 channel-40 menu-music record is {8,23,12}+8");

namespace BrnGui
{
    namespace
    {
        // The state's inbound GUI queue. CgsGui::State only holds an INCOMPLETE
        // `InputBuffer::GuiEventQueue*`, so the concrete queue type has to be named here to
        // drain it; <18432,16> is the committed GUI queue shape and this is the house idiom
        // (identical typedef and cast in BrnPreRaceFlyBy_wJ_03.cpp:51, BrnBootAttract.cpp:15).
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // ---- observed event ids ---------------------------------------------------------
        // maiEventToObserve[15] @0x82065684, READ OUT OF THE IMAGE (the IDA export set is
        // function-only, so no data symbol carries it): {21, 6, 14, 16, 64, 322, 296, 297,
        // 299, 300, 301, 307, 350, 569, 436}.
        // ⭐ TWO INDEPENDENT CHECKS ON THE EXTENT. (a) The DWARF declares
        // `miNumEventsObserved = 15` (BrnOfflineInstantResults.cpp:83) and RegisterForEvents
        // is called with a literal 15; (b) the very next word in the image, @0x820656C0,
        // reads 15 -- i.e. the count constant sits immediately after its array, exactly as a
        // `const int32_t[15]` followed by `const int32_t = 15` would. And every one of the
        // fifteen ids appears as a case in HandleIncomingEvents' switch, which is a third.

        // ---- Apt FRAME-NAME tables (.rdata) ----------------------------------------------
        // ⭐⭐ THESE SIX TABLES WERE THE STANDING BLOCKER ON THIS SCREEN. A previous wave
        // reported them as "cannot be read on this box" and named producing an image dump as
        // the prerequisite. The reader existed all along -- it just lived in a %TEMP%
        // scratchpad, invisible to every wave. It is now `tools/re/x360rd.py` in the repo.
        //
        // ⚠️ THAT READER WAS ONCE MIS-CALIBRATED BY 1594 BYTES WITH ITS OWN SELF-TEST
        // PASSING, so nothing below is trusted on its say-so. Every value here survives THREE
        // independent checks:
        //
        //   1. THE STRING POOL TILES WITH NO GAPS. The 25 strings these tables point at run
        //      unbroken from 0x82065084 to 0x82065274: each one's length + NUL, rounded up to
        //      4, lands EXACTLY on the next string's address, 24 times in a row. A reader off
        //      by any non-zero amount cannot produce that.
        //   2. THE DWARF DECLARES THE ARRAY SIZES, AND ALL TWENTY MATCH. e.g.
        //      KAC_RESULTS_ICON_NAME[6] vs "Medal"(5+1); KAC_CAR_UNLOCK_MANUFACTURER_ICON_NAME[21]
        //      vs "CarUnlockManuIcon_mc"(20+1); KAC_NEW_XS_CAR_LARGE_ICON_NAME[15] vs
        //      "carLargeXs_cpt"(14+1); KAC_UPGRADE_STATE_ANIMATOR[18] vs "mainStateAnimator"(17+1).
        //      Not one length is off by one.
        //   3. THE SEMANTICS LINE UP ONE-FOR-ONE. KAC_RESULTS_FRAMES[6] matches
        //      EResultsAnimations' six values in order (DETAILED_WIN -> "WinWithDetails",
        //      WIN_WITH_TARGETS -> "WinWithTargets", PLAIN_WIN -> "MiscTextPos", then the three
        //      losing twins); KAC_FINISH_POS_STRINGIDS[8] reads FIRST..EIGHTH in order.
        //   4. (bonus, from the code) UpdateEventResults @0x824BE228 SnPrintf's "%sOut" over
        //      KAC_RESULTS_FRAMES[mResultsIcon.GetState()] -- i.e. the strings must be Apt
        //      frame-label PREFIXES that take an "Out" suffix. "WinWithDetails"/"WinWithDetailsOut"
        //      is exactly that shape.
        //
        // The already-committed table below (maResourcesToLoad @0x82F26AFC) is a FIFTH check
        // on the reader's calibration at this very address: an earlier wave published
        // {217, type 4}, {55, type 4}, count 2 from an independent read, and the reader
        // reproduces those five words exactly.
        //
        // Getting one of these wrong shows an EMPTY MOVIE rather than an error, so they were
        // read, never guessed.

        // The SEVENTH table, recovered with the six above and self-evident in a way none of
        // them is: it reads FIRST..EIGHTH in order, and the DWARF declares both
        // `const char*[8] KAC_FINISH_POS_STRINGIDS` and `KI_NUM_FINISH_POS_STRINGS = 8`
        // beside it. SetupComponents indexes it with (miPlayerFinishPosition - 1) and asserts
        // that index against the count, which is a third check on the extent.

        // ---- component names (DWARF cpp:97..128; the image strings, lengths cross-checked
        //      against the DWARF's declared array sizes as described above) -----------------

        // The apt clip HandleAptTriggers drives the licence-upgrade animation on (the X360's
        // aAptTransition_1, shared with HandleControllerInput's "takePhotoOut" post).
        // The credits music stream WillShowCredits starts. ⭐ The X360 does NOT hold this as
        // an inline literal: it loads a `const char*` GLOBAL (`lwz r3, GunsAndRoses@l(r11)`)
        // whose value is the string at 0x820A9ADC, read out of the image here. It sits in the
        // shared sound-name pool, not this file's string block, which is why it is a pointer.

        // ---- durations (.rdata floats read at the addresses OnEnter/ResetStateTimer load
        //      them from; DWARF names from BrnOfflineInstantResults.cpp:41..57) -------------
        // ARTIST CRT initializer 0x82C54BB0..0x82C54BC8 writes flt_82FB4C10:
        // flt_82F2740C (4.5f) + flt_82065670 (2.0f). The raw BSS zero is not
        // the runtime value: the card appears first, then increments the win two seconds later.

        // ---- GUI event ids used by name below --------------------------------------------
        const s32 KI_EVENT_SETUP_COMPONENTS         = 307;

        // ---- what TriggerExitResults posts on its way out --------------------------------
        // GuiEventLeavePostEvent (292, 0x124) is the post-event TEARDOWN: GuiCache::RecEvent
        // case 292 clears mOfflinePostEventData and drops mbSuppressPostEventPresentation, and
        // BridgeGuiToGameState's case 292 turns it into game event 26.
        // The state-output channel every OutputGuiEvent<T> body passes (`li r5, 0x28`).
        // The FSM this screen hands the HUD flow back to. Spelled exactly as the image's
        // literal at the CgsIDCompress call site; BrnGameModule::BridgeGameToGui's stage-5
        // twin spells it "BrnFBFsm", and CgsIDCompress is case-folding, so the two agree.

        // ---- the two apt movies this screen swaps between --------------------------------
        // 217 is the "Results" apt (it is also maResourcesToLoad[0], and OnEnter seeds
        // meCurrentMainMovie with it). 218 is the movie the rank-up/photo page swaps in
        // (UpdateTakePhotoPage @0x824C3E28 `li r11, 0xDA` -> meCurrentMainMovie); the same two
        // literals appear in the asm as 0xD9 / 0xDA. Named here so the swap reads as a swap.
        const BrnGuiResourceId KU_RESULTS_MOVIE_RESOURCE = E_GUI_RESOURCEID_APT_PE_INSTANTRESULTS;   // "Results"
        const BrnGuiResourceId KU_PHOTO_MOVIE_RESOURCE   = E_GUI_RESOURCEID_APT_PE_UPGRADERANK;
    }
    const s32 InstantResultsState::miNumEventsObserved = 15;

    const s32 InstantResultsState::maiEventToObserve[15] = {
             21,    // CgsGui::GuiEventAptTrigger        -> HandleAptTriggers
              6,    // CgsGui::GuiEventControllerInputPressed -> HandleControllerInput
             14,    // load notification                 -> LargeCarComponent::HandleLoadNotification
             16,    // unload notification               -> LargeCarComponent::HandleUnloadNotification
             64,    // the GuiCache-is-ready event       -> latch mpGuiCache + copy the results
            322,    // (observed; handled by an arm this wave does not land)
            296,    // (observed; handled by an arm this wave does not land)
            297,    // (observed; handled by an arm this wave does not land)
            299,    // "told to start looking at new rivals"
            300,    // "told to look at new rival"
            301,    // "told to end rival unlocking sequence"
            307,    // -> SetupComponents  (the medal-counter refresh the finish also posts)
            350,    // progression-profile pointer       -> LicenseComponent::SetProfilePointer
            569,    // compressed still image            -> PhotoBoothComponent
            436,    // percentage complete               -> LicenseComponent::SetPercentageComplete
        };

    const char* InstantResultsState::KAC_HELPITEM_NAMES[3] = // @0x82F26B10, DWARF cpp:117
        {
            "HelpItem1", "HelpItem2", "HelpItem3"
        };
    const char* InstantResultsState::KAC_RESULTS_FRAMES[6] = // @0x82F26B1C, DWARF cpp:132
        {
            "WinWithDetails",    // E_RESULTS_DETAILED_WIN      = 0
            "WinWithTargets",    // E_RESULTS_WIN_WITH_TARGETS  = 1
            "MiscTextPos",       // E_RESULTS_PLAIN_WIN         = 2
            "LoseWithDetails",   // E_RESULTS_DETAILED_LOSS     = 3
            "LoseWithTargets",   // E_RESULTS_LOSS_WITH_TARGETS = 4
            "MiscTextNeg",       // E_RESULTS_PLAIN_LOSS        = 5
        };
    const char* InstantResultsState::KAC_SECOND_RESULTS_FRAMES[3] = // @0x82F26B34, DWARF cpp:142
        {
            "transIn", "transOut", "invisible"
        };
    const char* InstantResultsState::KAC_RANK_TEXT_FRAMES[3] = // @0x82F26B40, DWARF cpp:149
        {
            "transIn", "transOut", "invisible"
        };
    const char* InstantResultsState::KAC_CAR_TEXT_FRAMES[5] = // @0x82F26B4C, DWARF cpp:156
        {
            "transIn", "fadeOutText", "fadeInText", "transOut", "invisible"
        };
    const char* InstantResultsState::KAC_NEW_RIVALS_TEXT_FRAMES[6] = // @0x82F26B60, DWARF cpp:165
        {
            "transInIntro", "transOutIntro", "transInName",
            "transOutName", "transInOutro", "transOutOutro"
        };
    const s32 InstantResultsState::KI_NUM_FINISH_POS_STRINGS = 8;   // DWARF cpp:189
    const char* InstantResultsState::KAC_FINISH_POS_STRINGIDS[8] = // @0x82F26B78
        {
            "HUDMESSAGE_GAME_FINISH_FIRST",   "HUDMESSAGE_GAME_FINISH_SECOND",
            "HUDMESSAGE_GAME_FINISH_THIRD",   "HUDMESSAGE_GAME_FINISH_FOURTH",
            "HUDMESSAGE_GAME_FINISH_FIFTH",   "HUDMESSAGE_GAME_FINISH_SIXTH",
            "HUDMESSAGE_GAME_FINISH_SEVENTH", "HUDMESSAGE_GAME_FINISH_EIGHTH",
        };
    const char InstantResultsState::KAC_SHUTDOWN_CAR_TEXT_NAME[12] = "CarShutdown";   // [12]
    const char InstantResultsState::KAC_SECOND_RESULTS_ICON_NAME[18] = "SecondResultsIcon";   // [18]
    const char InstantResultsState::KAC_CAR_UNLOCK_MANUFACTURER_ICON_NAME[21] = "CarUnlockManuIcon_mc";   // [21]
    const char InstantResultsState::KAC_CAR_UNLOCK_TEXT_NAME[10] = "CarUnlock";   // [10]
    const char InstantResultsState::KAC_CAR_UNLOCK_DESC_NAME[22] = "CarUnlockDescText_cpt";   // [22]
    const char InstantResultsState::KAC_CAR_UNLOCK_ICON_NAME[8] = "CarIcon";   // [8]
    const char InstantResultsState::KAC_RANK_UP_ICON_NAME[9] = "RankIcon";   // [9]
    const char InstantResultsState::KAC_LICENSE_COMPONENT_NAME[12] = "License_cpt";   // [12]
    const char InstantResultsState::KAC_PHOTO_COMPONENT_NAME[15] = "PhotoBooth_cpt";   // [15]
    const char InstantResultsState::KAC_LARGE_EVENT_ICON_NAME[13] = "postModeIcon";   // [13]
    const char InstantResultsState::KAC_NEW_RIVAL_MANUFACTURER_ICON_NAME[17] = "RivalManuIcon_mc";   // [17]
    const char InstantResultsState::KAC_NEW_RIVAL_CAR_TEXT_NAME[14] = "NewRivalModel";   // [14]
    const char InstantResultsState::KAC_NEW_RIVAL_DESC_TEXT_NAME[9] = "NewRival";   // [9]
    const char InstantResultsState::KAC_NEW_RIVAL_ICON_NAME[10] = "NewRivals";   // [10]
    const char InstantResultsState::KAC_NEW_XS_CAR_LARGE_ICON_NAME[15] = "carLargeXs_cpt";   // [15]
    const char InstantResultsState::KAC_NEW_RIVAL_CAR_LARGE_ICON_NAME[13] = "carLarge_cpt";   // [13]
    const char InstantResultsState::KAC_RESULTS_ICON_NAME[6] = "Medal";   // [6]
    const char InstantResultsState::KAC_FINISHED_TEXT_NAME[9] = "Finished";   // [9]
    const char InstantResultsState::KAC_TARGET_RESULT_TEXT_NAME[13] = "TargetResult";   // [13]
    const char InstantResultsState::KAC_UPGRADE_STATE_ANIMATOR[18] = "mainStateAnimator";   // [18]
    const char InstantResultsState::KAC_UPGRADE_TEXTFIELD[19] = "upgradeTextOne_cpt";   // [19]
    // ARTIST keeps KF_SHOW_LICENSE_PAUSE in .data (0x82F2740C, read at 0x824BE4DC and by the CRT initializer
    // 0x82C54BB4 that builds KF_WIN_INCREMENT_PAUSE), where a literal initialiser is folded into .rdata.
    // A const initialised from another const lands in .data in the XDK (toy compiles); the value 4.5 is
    // KF_RESULTS_DURATION (ResetStateTimer loads it from 0x8206562C).
    const f32 InstantResultsState::KF_RESULTS_DURATION = 4.5f;
    // ARTIST's .rdata run 0x82065650..0x82065670 in DWARF's order (cpp:42..:49, :53); ResetStateTimer 0x824B38C0 reads
    // :43, :44, :47, :48 and :53 there, UpdateEventResults adds :42 (0x824BE4CC).
    const f32 InstantResultsState::KF_RESULTS_LICENSE_DURATION = 4.0f;    // 0x82065650
    const f32 InstantResultsState::KF_RESULTS_TWO_DURATION = 3.0f;        // 0x82065654
    const f32 InstantResultsState::KF_CAR_UNLOCK_DURATION = 7.4f;         // 0x82065658
    const f32 InstantResultsState::KF_CAR_UNLOCK_OUTRO_DURATION = 3.0f;   // 0x8206565C
    const f32 InstantResultsState::KF_RANK_UP_TEXT_DURATION = 2.0f;       // 0x82065660
    const f32 InstantResultsState::KF_RANK_UP_PIC_DURATION = 9.0f;        // 0x82065664
    const f32 InstantResultsState::KF_LEAVE_DELAY_DURATION = 0.5f;        // 0x82065668
    const f32 InstantResultsState::KF_LEAVE_LOST_DELAY_DURATION = 1.0f;   // 0x8206566C
    const f32 InstantResultsState::KF_SHOW_LICENSE_PAUSE = KF_RESULTS_DURATION;
    const f32 InstantResultsState::KF_WIN_INCREMENT_PAUSE = KF_SHOW_LICENSE_PAUSE + 2.0f;
    const f32 InstantResultsState::KF_LICENSE_RECAP_PAUSE = 2.0f;         // 0x82065670


    // ---- static resource list -------------------------------------------------------------
    // GetResourcesToLoad's asm @0x82500808 pins both addresses (`lis/addi unk_82F26AFC` -> *r4,
    // `lwz dword_82F26B0C` -> *r5). The extent is self-confirming: 0x82F26B0C - 0x82F26AFC ==
    // 0x10 == exactly two 8-byte tuples, the count word itself reads 2, and the DWARF spells
    // the member `sResourceTuple[2]`. Each id is named via gGuiResourceIdentifier[id].
    CgsGui::sResourceTuple       InstantResultsState::maResourcesToLoad[] =
    {
        { 217u, CgsGui::E_GUI_RESOURCETYPE_APT },   // Results
        {  55u, CgsGui::E_GUI_RESOURCETYPE_APT },   // B5ManufacturersIcon
    };
    u32       InstantResultsState::muNumResourcesToLoad = 2;    // @0x82F26B0C

    // @0x825006D8 -- default constructor.
    // ⭐ CORRECTION TO WHAT WAS COMMITTED HERE. The previous body read
    //      mCarUnlockId = -1;  mPendingRivalId = -1;
    // on the strength of the two `stw r11(-1)` at 0x22E8 / 0x2310. Those are NOT those
    // members. mCarUnlockId is at 0x2240 and mPendingRivalId at 0x2258 -- both proved by
    // OnEnter's own `std` (EIGHT-byte) zero stores, which is also why they are CgsID (u64)
    // and not s32. 0x22E8 and 0x2310 land INSIDE mResults, at record-relative +112 and +152,
    // and both are CgsArray "used before Construct" sentinels: +112 is
    // maCarsToUnlockFromSpecialEvent's count word, +152 its maLiveryTypes count (the DWARF
    // DerivedCarArray). The whole X360 body is inlined member default-construction (one
    // vtable store per embedded component, in address order), which the compiler emits.
    // InstantResultsState::InstantResultsState is implicit: DWARF BrnOfflineInstantResults.h:51 lists no declaration line.
        // +0x22E8 / +0x2310: DerivedCarArray's two Array ctors (implicit).
        // (nothing else: ARTIST 0x825006D8 is member construction only)

    // @0x824B3820 -- return the next active sub-state whose enable flag is raised, scanning
    // forward from meActiveSubState+1; if none is enabled before E_ACTIVE_SUBSTATE_EVENT_COUNT
    // the state machine falls through to E_ACTIVE_SUBSTATE_EVENT_DONE.
    InstantResultsState::EResultsActiveSubStates InstantResultsState::GetNextSubstate()
    {
        CGS_ASSERT_AT(meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT,
                   "meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT", "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.h", 603 /* ARTIST 0x824B3858 */);

        // DWARF's two locals (h:605 leNextState, h:608 liSubstateIndex): the default is chosen
        // before the scan and the loop leaves through `break` (ARTIST 0x824B3864 `li r3,9` first).
        EResultsActiveSubStates leNextState = E_ACTIVE_SUBSTATE_EVENT_DONE;
        for (s32 liSubstateIndex = meActiveSubState + 1; liSubstateIndex < E_ACTIVE_SUBSTATE_EVENT_COUNT; ++liSubstateIndex)
        {
            if (mabSubStateFlags[liSubstateIndex] == true)
            {
                leNextState = static_cast<EResultsActiveSubStates>(liSubstateIndex);
                break;
            }
        }

        return leNextState;
    }

    // @0x824B38C0 -- prime mfTimeRemaining with the on-screen duration for the current active
    // sub-state. The X360 switches on meActiveSubState and loads a distinct .rdata float per
    // case; the E_ACTIVE_SUBSTATE_EVENT_LEAVING(8) case picks a longer dwell on a losing result.
    void InstantResultsState::ResetStateTimer()
    {
        switch (meActiveSubState)
        {
        case E_ACTIVE_SUBSTATE_EVENT_RESULTS:            // 0
            mfTimeRemaining = KF_RESULTS_DURATION;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_RESULTS_TWO:        // 1
            mfTimeRemaining = KF_RESULTS_TWO_DURATION;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_TAKE_PHOTO:         // 2 (PS3 h:652; 0x824B3928, shared with the equal 2.0 of arm 3)
            mfTimeRemaining = KF_LICENSE_RECAP_PAUSE;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK:         // 5 (PS3 h:658, 0x824B3938)
            mfTimeRemaining = KF_CAR_UNLOCK_DURATION;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_RANK_UP_TEXT:       // 3 (PS3 h:664)
            mfTimeRemaining = KF_RANK_UP_TEXT_DURATION;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE:    // 4 (0x824B3948)
            mfTimeRemaining = KF_RANK_UP_PIC_DURATION;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_LEAVING:            // 8
        {
            // DWARF h:676 lbPlayerLostEvent. ARTIST 0x824B3958 reads the results icon's state
            // (IconComponent::GetState, +0x1FA8 == mResultsIcon + 0x90, unsigned compares), not meWinState.
            bool lbPlayerLostEvent = mResultsIcon.GetState() == E_RESULTS_DETAILED_LOSS
                                  || mResultsIcon.GetState() == E_RESULTS_PLAIN_LOSS;
            if (lbPlayerLostEvent)
                mfTimeRemaining = KF_LEAVE_DELAY_DURATION + KF_LEAVE_LOST_DELAY_DURATION;   // PS3 h:682; 1.5 at 0x82004D04
            else
                mfTimeRemaining = KF_LEAVE_DELAY_DURATION;
            break;
        }
        default:                                         // 6, 7 and out-of-range
            mfTimeRemaining = 0.0f;
            break;
        }
    }

    // @0x824B39B0 -- pick the large event-icon resource for the current offline game mode and
    // push it into mLargeIconResource. Recognised modes map to a fixed BrnGuiResourceId
    // (116..120); any other mode falls back to the default icon (116) after a debug-only
    // complaint.
    void InstantResultsState::SetEventIconResource()
    {
        // The asserts name the header (BrnOfflineInstantResults.h:711..713, ARTIST 0x824B39E8 / 0x824B3A1C / 0x824B3A48).
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_INSTANTRESULTS_H, 711);
        CGS_ASSERT_AT(mpGuiCache->GetGameMode() >= BrnGameState::GameStateModuleIO::E_MODE_NONE,
                   "mpGuiCache->GetGameMode() >= BrnGameState::GameStateModuleIO::E_MODE_NONE", CGS_ARTIST_INSTANTRESULTS_H, 712);
        CGS_ASSERT_AT(mpGuiCache->GetGameMode() < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT,
                   "mpGuiCache->GetGameMode() < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT", CGS_ARTIST_INSTANTRESULTS_H, 713);

        // DWARF h:715 leGameMode. ARTIST's jump table spans modes 0..8 (cmplwi 8; the arms of 0x824B3A9C..0x824B3ACC
        // are modes 8, 5, 7, 3; mode 0 shares the default's trailing store).
        BrnGameState::GameStateModuleIO::EGameModeType leGameMode = mpGuiCache->GetGameMode();
        switch (leGameMode)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN:
            mLargeIconResource.muId = 117;
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_BURNING_ROUTE:
            mLargeIconResource.muId = 120;
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK:
            mLargeIconResource.muId = 119;
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE:
            mLargeIconResource.muId = 118;
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE:
            mLargeIconResource.muId = 116;
            break;
        default:
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "Invalid game mode in InstantResultsState::SetEventIconResource- "
                    << leGameMode
                    << ", should really be an error but for debug purposes we'll play nice\n";
            }
            mLargeIconResource.muId = 116;
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // OnEnter  @0x824C3398  (cpp:265, 357 instructions)
    //
    // Register for the fifteen observed events, reset the state/substate machine, then
    // CONSTRUCT ALL TWENTY-FOUR EMBEDDED COMPONENTS. The X360 emits the construction as a
    // flat run of calls in exactly the order below.
    //
    // ⚠️⚠️ THE ORDER OF THE COMPONENT CONSTRUCTION IS LOAD-BEARING, NOT COSMETIC. Several
    // components are parented by NAME to a component constructed EARLIER, and the X360 passes
    // that parent as `mResultsIcon.GetName()` / `mNewRivalsIcon.GetName()` -- i.e. it reads
    // the earlier component's own macName buffer, which GuiComponent::SetName only fills
    // during ITS Construct. So the five icons must be constructed BEFORE the text fields that
    // hang off them, or the parent string is an empty buffer and the child's composed
    // "<parent>_<name>" is wrong. (In the asm this is unmistakable: the parent argument for
    // "Finished"/"TargetResult" is `a1 + 7964`, which is mResultsIcon + 4 == its macName, and
    // for the rival trio `a1 + 8556` == mNewRivalsIcon.macName -- while "CarShutdown" and the
    // car-unlock trio get plain string literals instead.)
    // -----------------------------------------------------------------------------------
    void InstantResultsState::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache       = 0;
        meCurrentState   = E_RESULTS_STATE_UNLOADED;
        meActiveSubState = E_ACTIVE_SUBSTATE_EVENT_NONE;

        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "OnEnter"
                                       << " (meCurrentState = " << meCurrentState << ")\n";
        }

        // meCurrentMainMovie is resource id 217 -- the same "Results" apt the state's own
        // maResourcesToLoad[0] requests. Update case 1 turns it into the PlayAptMovie call
        // that actually puts this screen on the display.
        meCurrentMainMovie = KU_RESULTS_MOVIE_RESOURCE;
        meWinState         = E_RESULTS_COUNT;      // the out-of-range "not decided yet" seed

        // DWARF cpp:292 liIndex: the one index the function declares, shared by its two loops.
        s32 liIndex;
        for (liIndex = 0; liIndex < E_ACTIVE_SUBSTATE_EVENT_COUNT; ++liIndex)
            mabSubStateFlags[liIndex] = false;

        meSubStateState = E_SUBSTATE_INVALID;

        // LEAVING and DONE are always reachable; SelectSubstates adds the rest once the
        // results record has arrived.
        mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_LEAVING] = true;
        mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_DONE]    = true;

        mfTimeToShowLicense  = KF_SHOW_LICENSE_PAUSE;
        mbLicenseShown       = false;
        mfTimeToIncrementWin = KF_WIN_INCREMENT_PAUSE;
        mbWinsIncremented    = false;

        mePhotoPresentationStage  = E_PHOTO_PRESENTATION_COUNT;    // 6, the "inactive" seed
        meRankUpPresentationStage = E_RANKUP_PRESENTATION_COUNT;   // 9, ditto
        mbStartedUpgradeTransOut  = false;

        meCarUnlockPresentationStage         = E_CAR_UNLOCK_PRESENTATION_WAITING;
        miCurrentCarUnlockIndex              = 0;
        mCarUnlockId                         = 0;
        mfCarUnlockPresentationTimeRemaining = KF_CAR_UNLOCK_DURATION;

        meNewRivalsPresentationStage     = E_NEW_RIVALS_PRESENTATION_WAITING;
        mPendingRivalId                  = 0;
        mfRivalPresentationTimeRemaining = 3.0f;

        meFreeCarPresentationStages        = E_FREE_CAR_UNLOCK_PRESENTATION_WAITING;
        mPendingFreeCarId                  = 0;
        mfFreeCarPresentationTimeRemaining = KF_CAR_UNLOCK_DURATION;

        // ---- three state-interface events, posted before any component exists -----------
        // The X360 stack-builds two wrapper records and posts them on three channels. Both
        // records decode unambiguously against the wrapper shapes CgsGuiStateInterface.h
        // already documents:
        //   {12, 213, 12} + 3 words on channels 41 AND 42 -> GuiEventShowHideSatNav
        //        (sizeof 12, type 213, payload offset 12 -> total 24)  == OutputViewState
        //        then OutputInternalState of the same object, the attested pair shape.
        //        Payload words are (1, 0.0f, 0) == (E_MAPTYPE_GPS, no fade, DO NOT SHOW).
        //   {1, 214, 12} + 1 byte on channel 41   -> GuiEventShowHideBoostBar (total 16),
        //        payload byte 0 == hide.
        // i.e. the results screen takes the GPS map and the boost bar off the display first.
        GuiEventShowHideSatNav lShowHideSatNav;   // DWARF cpp:327
        lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
        mpStateInterface->OutputViewState(lShowHideSatNav);
        mpStateInterface->OutputInternalState(lShowHideSatNav);

        GuiEventShowHideBoostBar lHideBoostBarEvent;   // DWARF cpp:335
        lHideBoostBarEvent.mbShow = false;
        mpStateInterface->OutputViewState(lHideBoostBarEvent);

        for (liIndex = 0; liIndex < KI_HELPITEMS; ++liIndex)
        {
            mHelpItems[liIndex].Construct(KAC_HELPITEM_NAMES[liIndex], mpStateInterface, 0);
        }

        // ---- the five icons FIRST: two of them are named parents below --------------------
        mResultsIcon.Construct(KAC_RESULTS_ICON_NAME, mpStateInterface, KAC_RESULTS_FRAMES, 0);
        mSecondResultsIcon.Construct(KAC_SECOND_RESULTS_ICON_NAME, mpStateInterface,
                                     KAC_SECOND_RESULTS_FRAMES, 0);
        mCarUnlockIcon.Construct(KAC_CAR_UNLOCK_ICON_NAME, mpStateInterface,
                                 KAC_CAR_TEXT_FRAMES, 0);
        mRankUpIcon.Construct(KAC_RANK_UP_ICON_NAME, mpStateInterface, KAC_RANK_TEXT_FRAMES, 0);
        mNewRivalsIcon.Construct(KAC_NEW_RIVAL_ICON_NAME, mpStateInterface,
                                 KAC_NEW_RIVALS_TEXT_FRAMES, 0);

        // ---- then everything parented off them --------------------------------------------
        mFinishedText.Construct(KAC_FINISHED_TEXT_NAME, mpStateInterface, mResultsIcon.GetName());
        mTargetResultText.Construct(KAC_TARGET_RESULT_TEXT_NAME, mpStateInterface,
                                    mResultsIcon.GetName());
        mShutdownText.Construct(KAC_SHUTDOWN_CAR_TEXT_NAME, mpStateInterface,
                                KAC_SECOND_RESULTS_ICON_NAME);
        mCarUnlockManuIcon.Construct(KAC_CAR_UNLOCK_MANUFACTURER_ICON_NAME, mpStateInterface,
                                     KAC_CAR_UNLOCK_ICON_NAME);
        mCarUnlockText.Construct(KAC_CAR_UNLOCK_TEXT_NAME, mpStateInterface,
                                 KAC_CAR_UNLOCK_ICON_NAME);
        mCarUnlockDescText.Construct(KAC_CAR_UNLOCK_DESC_NAME, mpStateInterface,
                                     KAC_CAR_UNLOCK_ICON_NAME);
        mNewRivalManuIcon.Construct(KAC_NEW_RIVAL_MANUFACTURER_ICON_NAME, mpStateInterface,
                                    mNewRivalsIcon.GetName());
        mNewRivalCarText.Construct(KAC_NEW_RIVAL_CAR_TEXT_NAME, mpStateInterface,
                                   mNewRivalsIcon.GetName());
        mNewRivalDescText.Construct(KAC_NEW_RIVAL_DESC_TEXT_NAME, mpStateInterface,
                                    mNewRivalsIcon.GetName());

        mLicense.Construct(KAC_LICENSE_COMPONENT_NAME, mpStateInterface, 0);
        mPhotoBoothComponent.Construct(KAC_PHOTO_COMPONENT_NAME, mpStateInterface,
                                       static_cast<ButtonIconComponent::EPadButton>(5),
                                       static_cast<ButtonIconComponent::EPadButton>(4),
                                       static_cast<PhotoBoothComponent::ETakePhotoStringType>(1),
                                       static_cast<PhotoBoothComponent::EBackStringType>(2),
                                       0);
        mLargeEventIcon.Construct(KAC_LARGE_EVENT_ICON_NAME, mpStateInterface, 0, 0);

        // The large event icon's own resource slot. The id half is filled in by
        // SetEventIconResource once the game mode is known; the TYPE half is seeded here.
        // Update asserts "0 != mLargeIconResource.muId" before using it.
        mLargeIconResource.muId   = 0;
        mLargeIconResource.meType = CgsGui::E_GUI_RESOURCETYPE_APT;

        mUnlockedXSCarComponent.Construct(KAC_NEW_XS_CAR_LARGE_ICON_NAME, mpStateInterface, 0);
        mUnlockedRivalCarComponent.Construct(KAC_NEW_RIVAL_CAR_LARGE_ICON_NAME, mpStateInterface, 0);
        mUnlockedFreeCarComponent.Construct(KAC_NEW_RIVAL_CAR_LARGE_ICON_NAME, mpStateInterface, 0);

        mUpgradeText.Construct(KAC_UPGRADE_TEXTFIELD, mpStateInterface, 0);
        mUpgradeStateAnimator.Construct(KAC_UPGRADE_STATE_ANIMATOR, mpStateInterface, 0);

        mpcAnimatingComponentName = 0;

        ResetStateTimer();
    }

    // -----------------------------------------------------------------------------------
    // Update  @0x824DF760  (cpp:504, 244 instructions)
    //
    // The four-step load ladder that ends with the results movie on screen:
    //   UNLOADED -> prime the licence panel and pick the event icon -> LOADING_RESOURCES
    //   LOADING_RESOURCES -> once every resource is in, PLAY THE APT MOVIES -> LOADING_COMPONENTS
    //   LOADING_COMPONENTS -> once every expected apt component reports in -> ACTIVE
    //   ACTIVE -> run the substate machine
    // ⭐ THE PIXELS HAPPEN IN CASE LOADING_RESOURCES: the two PlayAptMovie calls are what put
    // the "Results" movie and the mode icon on the display. Everything after that is content.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::Update()
    {

        switch (meCurrentState)
        {
        case E_RESULTS_STATE_UNLOADED:
            if (mpGuiCache != 0)
            {
                // A rank-up run shows "1 point to the next rank"; otherwise the licence panel
                // gets the live remaining-points count + 1 (X360 `*(cache + 47220) + 1`, the
                // 0xB874 halfword GetLicencePointsToNextRank already homes).
                // DWARF cpp:513 / :526 / :531 / :536. ARTIST tests the rank-up flag with `bne` to the
                // literal 1 and lets the licence-points read fall through (0x824DF7C4..0x824DF7DC).
                int32_t liWinsRequiredBeforeThisEvent;
                if (!mResults.mbHasRankedUp)
                    liWinsRequiredBeforeThisEvent = mpGuiCache->GetLicencePointsToNextRank() + 1;
                else
                    liWinsRequiredBeforeThisEvent = 1;

                const BrnProgression::Profile* lpProgressionProfile = mpGuiCache->GetProgressionProfile();
                CGS_ASSERT_AT(lpProgressionProfile, "lpProgressionProfile", CGS_ARTIST_FILE, 527);   // cpp:527

                bool lbHasCompleted100Percent =
                    lpProgressionProfile->GetSeen100PercentCompletionSequence();
                bool lbCurrentlyElite =
                    lpProgressionProfile->GetSeenEliteCompletionSequence();

                mLicense.SetPlayerInfo(mpGuiCache->GetPlayerName(), lbCurrentlyElite, lbHasCompleted100Percent,
                                       mResults.miPlayerOldRank, liWinsRequiredBeforeThisEvent, true, true);

                // The photo booth's own resource id: 93 when the player ranked up this event,
                // 91 otherwise (X360 `*(a1 + 5540)`, i.e. mPhotoBoothComponent + 0x94).
                // ARTIST 0x824DF85C..0x824DF870: `li 0x5d ; bne ; li 0x5b ; stw`, the shape of an if / else of two
                // SetPhotoResourceId calls (a ternary compiles to arithmetic).
                if (mResults.mbHasRankedUp)
                    mPhotoBoothComponent.SetPhotoResourceId(E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_DMV_UPGRADE);
                else
                    mPhotoBoothComponent.SetPhotoResourceId(E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_BASIC);

                SetEventIconResource();
                CGS_ASSERT_AT(0 != mLargeIconResource.muId, "0 != mLargeIconResource.muId", CGS_ARTIST_FILE, 555); // cpp:555

                meCurrentState = E_RESULTS_STATE_LOADING_RESOURCES;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "Update"
                                               << " (meCurrentState = " << meCurrentState << ")\n";
                }
            }
            break;

        case E_RESULTS_STATE_LOADING_RESOURCES:
            if (mpGuiCache != 0
                && mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad)
                && mLicense.EnsureResourcesAreLoaded()
                && mPhotoBoothComponent.EnsureResourcesAreLoaded()
                && mpGuiCache->EnsureResourceIsLoaded(mLargeIconResource))
            {
                // ⭐⭐ THIS IS THE LINE THE WHOLE CAMPAIGN WAS ABOUT.
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[meCurrentMainMovie], 3);
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[mLargeIconResource.muId], 2);

                mLicense.OnLoad();
                mPhotoBoothComponent.OnLoad();

                mpGuiCache->ClearExpectedAptComponentList(static_cast<GuiFlow>(0));
                AppendAllExpectedComponents();

                meCurrentState = E_RESULTS_STATE_LOADING_COMPONENTS;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "Update"
                                               << " (meCurrentState = " << meCurrentState << ")\n";
                }
            }
            break;

        case E_RESULTS_STATE_LOADING_COMPONENTS:
            if (mpGuiCache->AreAllAptComponentsInitialised(static_cast<GuiFlow>(0)))
            {
                meCurrentState = E_RESULTS_STATE_ACTIVE;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "Update"
                                               << " (meCurrentState = " << meCurrentState << ")\n";
                }
            }
            break;

        case E_RESULTS_STATE_ACTIVE:
            UpdateSubstate();
            break;

        case E_RESULTS_STATE_PHOTO_INTERRUPT:
            UpdatePhoto();
            break;

        case E_RESULTS_STATE_INVALID:   // ARTIST lays the failure arm out last (DWARF lStrStream :622, jump table entry 0)
            CGS_FAIL_STREAM_AT("Invalid state", CGS_ARTIST_FILE, 622);            // cpp:622
            break;

        default:
            break;
        }

        HandleIncomingEvents();


        mpInGuiEventQueue->Clear();
    }

    // -----------------------------------------------------------------------------------
    // OnLeave  @0x824C3930  (cpp:399, 208 instructions)
    // Post the three tear-down state-interface events, release every streamed component
    // resource, drop the large event icon, and unregister.
    // ARTIST clears ordinary ticker messages, then explains a win that did not count
    // towards the licence. The later suggested-mode scan remains unattributed.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::OnLeave()
    {
        // Two "play the EMPTY apt movie" view-state events, at apt levels 3 and 2 -- i.e.
        // exactly the two levels Update played the results movie and the mode icon into, so
        // this clears them. The record is {8, 18, 12} + {level, name} on channel 41, which is
        // GuiEventPlayAptMovie's own attested shape (GuiEvent<18>(8, 12), and
        // StateInterface::PlayAptMovie @0x82436F10 posts precisely that). The name pointer is
        // &unk_820046A7, and the image byte at 0x820046A7 is 0 -- the EMPTY STRING (it is the
        // NUL of the "%s%s%s" literal at 0x820046A0, reused as ""). Read, not assumed.
        mpStateInterface->PlayAptMovie("", 3);
        mpStateInterface->PlayAptMovie("", 2);

        GuiEventTickerClearMessages lClearTickerMessagesEvent;
        lClearTickerMessagesEvent.mbForceFadeOut = false;
        lClearTickerMessagesEvent.mbDeleteChallengeMessages = false;
        mpStateInterface->OutputGuiEvent(lClearTickerMessagesEvent);

        mLicense.ReleaseResources();
        mPhotoBoothComponent.ReleaseResources();
        mUnlockedXSCarComponent.ReleaseResources();
        mUnlockedRivalCarComponent.ReleaseResources();
        mUnlockedFreeCarComponent.ReleaseResources();

        // ARTIST tests mpGuiCache once (0x824C3A28 `lwz r3,0x21FC(r31) ; beq` to the UnRegisterForEvents call):
        // the large-icon unload, the licence-win ticker and the suggested-mode scan sit in one block.
        if (mpGuiCache != 0)
        {
            if (mLargeIconResource.muId != 0)
            {
                mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource);
                mLargeIconResource.muId = 0;
            }

            if (IsWinSequence() && !mResults.mbCountsTowardsProgression)
            {
                GuiEventTickerCustomMessage lTickerMessage;
                lTickerMessage.Construct(false, false, true, false);
                lTickerMessage.AddString("NO_LICENCE_WIN_ACQUIRED", 2);
                mpStateInterface->OutputGuiEvent(lTickerMessage);
            }

            // DWARF cpp:449 / :455. After two consecutive losses at rank 0 or 1 the original works out the next
            // offline mode to suggest (skipping the modes 2, 4, 6 and 9) and asserts it is a valid offline mode
            // (ARTIST 0x824C3AE4..0x824C3BB0: GetNumConsecutiveLosses >= 2 on the cache, miPlayerOldRank <= 1,
            // GetGameMode < 10, the successor mod 10, then the two asserts at cpp:468 / :469). The result is
            // not used afterwards on the console either.
            if (mpGuiCache->GetNumConsecutiveLosses() >= 2 && mResults.miPlayerOldRank <= 1)
            {
                BrnGameState::GameStateModuleIO::EGameModeType leCurrentGameMode = mpGuiCache->GetGameMode();
                if (leCurrentGameMode < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT)
                {
                    int32_t liSuggestedGameMode =
                        (leCurrentGameMode + 1) % BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT;
                    while (liSuggestedGameMode == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME
                        || liSuggestedGameMode == BrnGameState::GameStateModuleIO::E_MODE_PURSUIT
                        || liSuggestedGameMode == BrnGameState::GameStateModuleIO::E_MODE_ELIMINATOR
                        || liSuggestedGameMode == BrnGameState::GameStateModuleIO::E_MODE_TRAFFIC_ATTACK)
                    {
                        liSuggestedGameMode =
                            (liSuggestedGameMode + 1) % BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT;
                    }
                    CGS_ASSERT_AT(liSuggestedGameMode >= 0, "liSuggestedGameMode >= 0", CGS_ARTIST_FILE, 468);
                    CGS_ASSERT_AT(liSuggestedGameMode < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT,
                                  "liSuggestedGameMode < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT",
                                  CGS_ARTIST_FILE, 469);
                }
            }
        }

        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        meCurrentState = E_RESULTS_STATE_INVALID;

        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "OnLeave"
                                       << " (meCurrentState = " << meCurrentState << ")\n";
        }

        mpGuiCache = 0;
    }

    // -----------------------------------------------------------------------------------
    // AppendExpectedScreenComponents  @0x824B3CB0  (cpp:772, 83 instructions)
    // Register every component whose apt counterpart must report in before the screen counts
    // as initialised. The X360 passes each component's OWN name buffer (this + <component> +
    // 4 == its macName), i.e. the composed "<parent>_<name>", not the raw literal -- so the
    // parented children register under their composed names.
    // ⚠️ mUpgradeText / mUpgradeStateAnimator / the three LargeCarComponents / the licence and
    // photo booth are deliberately NOT in this list; the X360 list is exactly the seventeen
    // below (three help items, five icons, nine text/manufacturer components).
    // -----------------------------------------------------------------------------------
    void InstantResultsState::AppendExpectedScreenComponents()
    {
        CGS_ASSERT_AT(mpGuiCache,
            "mpGuiCache",
                CGS_ARTIST_FILE, 774 /* ARTIST 0x824B3CD4 */);     // cpp:774


        const GuiFlow leFlow = static_cast<GuiFlow>(0);

        for (s32 liIndex = 0; liIndex < KI_HELPITEMS; ++liIndex)
        {
            mpGuiCache->AppendExpectedAptComponent(leFlow, mHelpItems[liIndex].GetName());
        }

        mpGuiCache->AppendExpectedAptComponent(leFlow, mResultsIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mSecondResultsIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mCarUnlockIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mRankUpIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mNewRivalsIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mFinishedText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mTargetResultText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mShutdownText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mCarUnlockManuIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mCarUnlockText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mCarUnlockDescText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mNewRivalManuIcon.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mNewRivalCarText.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mNewRivalDescText.GetName());
    }

    // AppendAllExpectedComponents  @0x824BB458  (cpp:753, 31 instructions)
    void InstantResultsState::AppendAllExpectedComponents()
    {
        CGS_ASSERT_AT(mpGuiCache,
            "mpGuiCache",
                CGS_ARTIST_FILE, 755 /* ARTIST 0x824BB480 */);     // cpp:755


        AppendExpectedScreenComponents();

        const GuiFlow leFlow = static_cast<GuiFlow>(0);
        mpGuiCache->AppendExpectedAptComponent(leFlow, mPhotoBoothComponent.GetName());
        mpGuiCache->AppendExpectedAptComponent(leFlow, mLargeEventIcon.GetName());
    }

    // -----------------------------------------------------------------------------------
    // SelectSubstates  @0x824D59B0  (49 instructions)
    // Decide which of the ten sub-states this results run will actually visit. OnEnter has
    // already raised LEAVING and DONE; this adds the rest from the results record.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::SelectSubstates()
    {
        // The cache's "skip the presentation" flag (GuiCache +0x4B77, `lbz`). When it is
        // clear the ordinary results pages run.
        if (!mpGuiCache->IsPostEventPresentationSuppressed())
        {
            mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_RESULTS] = true;
            if (mResults.meFinishedGameModeType == 4)
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_RESULTS_TWO] = true;

            mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_TAKE_PHOTO] = true;
            if (mResults.mbHasRankedUp)
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE] = true;
        }

        if (!WillShowCredits())
        {
            if (IsXSCarInUnlockedArray(0, 0, 0))
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK] = true;
            if (mResults.mbHasUnlockedFreeCar)
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK] = true;
            if (mResults.mNewlyUnlockedRivalID != 0)
                mabSubStateFlags[E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS] = true;
        }
    }

    // HasSubstateTimedOut  @0x824B48C8  (cpp:3250, 52 instructions)
    // Tick the current substate's dwell down by one frame and report whether it expired.
    bool InstantResultsState::HasSubstateTimedOut()
    {
        CGS_ASSERT_AT(meActiveSubState > E_ACTIVE_SUBSTATE_EVENT_NONE
                       && meActiveSubState < E_ACTIVE_SUBSTATE_EVENT_COUNT,
                   "(E_ACTIVE_SUBSTATE_EVENT_NONE < meActiveSubState) && "
                   "(E_ACTIVE_SUBSTATE_EVENT_COUNT > meActiveSubState)", CGS_ARTIST_FILE, 3250);        // cpp:3250
        CGS_ASSERT_AT(meSubStateState == E_SUBSTATE_RUNNING,
                   "E_SUBSTATE_RUNNING == meSubStateState", CGS_ARTIST_FILE, 3251);                     // cpp:3251
        bool lbReturn = false;                                                                             // DWARF cpp:3253
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 3255);                                    // cpp:3255

        mfTimeRemaining -= mpGuiCache->GetTimeStep();
        if (mfTimeRemaining <= 0.0f)
            lbReturn = true;
        return lbReturn;
    }

    // TickSubstateAndEndIfDone  @0x824BB4D8  (27 instructions)
    bool InstantResultsState::TickSubstateAndEndIfDone()
    {
        // DWARF cpp:3225 lbReturn seeded false (ARTIST 0x824BB4F0), the test is `== true`.
        bool lbReturn = false;
        if (HasSubstateTimedOut() == true)
        {
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            lbReturn = true;
        }
        return lbReturn;
    }

    // -----------------------------------------------------------------------------------
    // UpdateSubstate  @0x824DC188  (133 instructions)
    // Dispatch the ten presentation stages and pump both player-picture components.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateSubstate()
    {
        // Both asserts are streamed in place (ARTIST 0x824DC1D0 / 0x824DC334).
        CGS_ASSERT_STREAM_AT(meCurrentState == E_RESULTS_STATE_ACTIVE,
                             "Invalid state (" << meCurrentState << ")", CGS_ARTIST_FILE, 1632);

        switch (meActiveSubState)
        {
        case E_ACTIVE_SUBSTATE_EVENT_NONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;
        case E_ACTIVE_SUBSTATE_EVENT_RESULTS:               UpdateEventResults();       break;
        case E_ACTIVE_SUBSTATE_EVENT_RESULTS_TWO:           UpdateSecondResultsPage();  break;
        case E_ACTIVE_SUBSTATE_EVENT_TAKE_PHOTO:            UpdateTakePhotoPage();      break;
        // The case bodies in ARTIST's order (0x824DC2E0..0x824DC304): free car, car, rank up,
        // licence.
        case E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK:       UpdateFreeCarUnlock();      break;
        case E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK:            UpdateCarUnlock();          break;
        case E_ACTIVE_SUBSTATE_EVENT_RANK_UP_TEXT:          UpdateRankUp();             break;
        case E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE:       UpdateLicense();            break;
        case E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS: UpdateShowingRivals();     break;
        case E_ACTIVE_SUBSTATE_EVENT_LEAVING:               UpdateLeaving();            break;
        case E_ACTIVE_SUBSTATE_EVENT_DONE:                  TriggerExitResults();       break;
        default:
            CGS_FAIL_STREAM_AT("Invalid substate (" << meActiveSubState << ")",
                                 CGS_ARTIST_FILE, 1706);                         // cpp:1706
            break;
        }

        mLicense.SendPlayerPictureEvent();
        mPhotoBoothComponent.SendPlayerPictureEvent();
    }

    // -----------------------------------------------------------------------------------
    // SetupComponents  @0x824B3FF0  (cpp:1300+, 492 instructions)
    //
    // ⭐⭐ THIS IS THE FUNCTION THAT REVEALS THE SCREEN. Everything before it only LOADS.
    // Measured 2026-08-29: with OnEnter/Update landed but this still a stub, the results
    // movie mounts and COMPOSES -- apt levels 2, 3, 4 and 5 all report live=1 composed=1 --
    // and the display shows nothing, because nothing has pushed a frame onto the components.
    // The tail below is what does:
    //     mResultsIcon.SetState(meWinState)   -> KAC_RESULTS_FRAMES[meWinState] as "apt_state"
    //     mLargeEventIcon.SetState("transIn") -> the mode icon transitions in (win only)
    //
    // Original per-mode result text and animation selection. Race (0), Marked Man (8)
    // and Burning Route (5) now use the producer-pinned win/crashed-out/timed-out bytes.
    // Road Rage (3) displays takedowns against its target. Pursuit (4) and mode 6 are recovered.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::SetupComponents()
    {
        mHelpItems[0].SetItem("$GENERAL_OPTION_RETRY",
                              ButtonIconComponent::E_PADBUTTON_OPTION0,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        mHelpItems[1].SetItem("$GENERAL_OPTION_CONTINUE",
                              ButtonIconComponent::E_PADBUTTON_SELECT,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        // The third help item's caption is &unk_820046A7 -- the image byte there is 0, i.e.
        // the EMPTY STRING (it is the NUL of the "%s%s%s" literal at 0x820046A0). Read.
        mHelpItems[2].SetItem("",
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                              ButtonIconComponent::E_PADBUTTON_INVISIBLE);

        CGS_ASSERT_STREAM_AT(mResults.meFinishedGameModeType >= 0, "Invalid finish position", CGS_ARTIST_FILE, 1312);  // cpp:1312

        // DWARF cpp:1315 / :1318: one signed-byte index and ONE 1024-byte text buffer shared by every arm
        // (ARTIST's frame holds a single buffer at sp+0xA0..0x49F, its last byte cleared after each SPrintf).
        s8 liFinishPositionIndex = mResults.miPlayerFinishPosition - 1;
        char lacResultText[1024];

        // The X360 seeds PLAIN_LOSS before the switch; every arm below only overrides it.
        meWinState = E_RESULTS_PLAIN_LOSS;

        // The arms follow ARTIST's layout (jump table 0x824B410C, arms ascending): 0, 4, 1, 6, 7/9, 3, 8, 5, default.
        switch (mResults.meFinishedGameModeType)
        {
        case 0: // Race, ARTIST 0x824B4134..0x824B41E0.
            CGS_ASSERT_AT(liFinishPositionIndex >= 0, "liFinishPositionIndex >= 0", CGS_ARTIST_FILE, 1324);   // cpp:1324
            CGS_ASSERT_AT(liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS,
                       "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS", CGS_ARTIST_FILE, 1325);
            // ARTIST tests the win byte (+0xB1) and the timeout byte (+0xB3) BEFORE the call and carries the
            // call in both arms (0x824B4180..0x824B41E0).
            if (mResults.mbPlayerWon && !mResults.mbTimedOut)
            {
                mFinishedText.SetLocalisedText(KAC_FINISH_POS_STRINGIDS[liFinishPositionIndex],
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_DETAILED_WIN;
            }
            else
            {
                mFinishedText.SetLocalisedText(KAC_FINISH_POS_STRINGIDS[liFinishPositionIndex],
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_DETAILED_LOSS;
            }
            break;

        case 4: // Pursuit, ARTIST 0x824B41E4..0x824B4220: `lbz 0x232B` (mbTimedOut), no asserts.
            if (!mResults.mbTimedOut)
            {
                mFinishedText.SetLocalisedText("POSTRACE_FINISH_PURSUIT_WIN",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_WIN;
            }
            else
            {
                mFinishedText.SetLocalisedText("POSTRACE_FINISH_PURSUIT_LOSE",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_LOSS;
            }
            break;

        case 1:
            CGS_ASSERT_AT(liFinishPositionIndex >= 0, "liFinishPositionIndex >= 0", CGS_ARTIST_FILE, 1359);          // cpp:1359
            CGS_ASSERT_AT(liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS,
                       "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS", CGS_ARTIST_FILE, 1360);               // cpp:1360
            if (mResults.miPlayerFinishPosition == 0)
            {
                mFinishedText.SetLocalisedText("POSTRACE_EVENT_WON",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_WIN;
            }
            else
            {
                mFinishedText.SetLocalisedText("POSTRACE_EVENT_LOST",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_LOSS;
            }
            break;

        case 6: // ARTIST 0x824B42B0..0x824B4348: asserts 1378 / 1379, then the elimination byte (+0xB4, `lbz 0x232C`)
                // or a non-first finish picks LOST.
            CGS_ASSERT_AT(liFinishPositionIndex >= 0, "liFinishPositionIndex >= 0", CGS_ARTIST_FILE, 1378);          // cpp:1378
            CGS_ASSERT_AT(liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS,
                       "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS", CGS_ARTIST_FILE, 1379);               // cpp:1379
            if (!mResults.mbEliminated && liFinishPositionIndex == 0)
            {
                mFinishedText.SetLocalisedText("POSTRACE_EVENT_WON",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_WIN;
            }
            else
            {
                mFinishedText.SetLocalisedText("POSTRACE_EVENT_LOST",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_PLAIN_LOSS;
            }
            break;

        case 7:
        case 9:
        {
            CGS_ASSERT_AT(liFinishPositionIndex >= 0, "liFinishPositionIndex >= 0", CGS_ARTIST_FILE, 1398);          // cpp:1398
            CGS_ASSERT_AT(liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS,
                       "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS", CGS_ARTIST_FILE, 1399);               // cpp:1399

            char* lpcParameterText[1];                                              // DWARF cpp:1407
            CgsLanguage::LanguageManager::ParameterFormatType leParamType;         // DWARF cpp:1409

            CgsCore::SPrintf(lacResultText, 1024, "%d", mResults.miModeScore);
            lacResultText[1023] = 0;
            lpcParameterText[0] = lacResultText;
            leParamType = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
            mFinishedText.SetLocalisedText("POSTRACE_FINISH_YOUR_SCORE_POINTS",
                                           CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                                           1, lpcParameterText, &leParamType);

            CgsCore::SPrintf(lacResultText, 1024, "%d", mpGuiCache->GetTargetScoreInEvent());
            lacResultText[1023] = 0;
            lpcParameterText[0] = lacResultText;
            leParamType = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
            mTargetResultText.SetLocalisedText("POSTRACE_FINISH_TARGET_SCORE_POINTS",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                                               1, lpcParameterText, &leParamType);

            if (liFinishPositionIndex == 0)
                meWinState = E_RESULTS_WIN_WITH_TARGETS;
            else
                meWinState = E_RESULTS_LOSS_WITH_TARGETS;
            break;
        }

        case 3: // Road Rage, ARTIST 0x824B4450..0x824B454C.
        {
            CGS_ASSERT_AT(liFinishPositionIndex >= 0, "liFinishPositionIndex >= 0", CGS_ARTIST_FILE, 1457);
            CGS_ASSERT_AT(liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS,
                       "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS", CGS_ARTIST_FILE, 1458);

            char* lpcParameterText[1];                                              // DWARF cpp:1466
            CgsLanguage::LanguageManager::ParameterFormatType leParamType;         // DWARF cpp:1468

            CgsCore::SPrintf(lacResultText, 1023, "%d", mpGuiCache->GetCurrentTakedownsInEvent());
            lacResultText[1023] = 0;
            lpcParameterText[0] = lacResultText;
            leParamType = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
            mFinishedText.SetLocalisedText("POSTRACE_FINISH_YOUR_SCORE_TDS",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lpcParameterText, &leParamType);

            CgsCore::SPrintf(lacResultText, 1023, "%d", mpGuiCache->GetTargetTakedownsInEvent());
            lacResultText[1023] = 0;
            lpcParameterText[0] = lacResultText;
            leParamType = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
            mTargetResultText.SetLocalisedText("POSTRACE_FINISH_TARGET_SCORE_TDS",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lpcParameterText, &leParamType);

            if (liFinishPositionIndex == 0)
                meWinState = E_RESULTS_WIN_WITH_TARGETS;
            else
                meWinState = E_RESULTS_LOSS_WITH_TARGETS;
            break;
        }

        case 8: // Marked Man, ARTIST 0x824B4550..0x824B4628.
            if (mResults.mbCrashedOut)
            {
                mFinishedText.SetLocalisedText("POSTRACE_TOTALLED",
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                meWinState = E_RESULTS_DETAILED_LOSS;
            }
            else
            {
                CGS_ASSERT_AT(BrnGameState::K_INVALID_LANDMARK != mpGuiCache->GetEventDestinationLandmarkIndex(),
                    "BrnGameState::K_INVALID_LANDMARK != mpGuiCache->GetEventDestinationLandmarkIndex()", CGS_ARTIST_FILE, 1521);
                GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;                 // DWARF cpp:1524
                mpGuiCache->GetLandmarkInfoFromIndex(mpGuiCache->GetEventDestinationLandmarkIndex(), &lLandmarkInfo);

                char* lpcParameterText[1];                                          // DWARF cpp:1532
                CgsLanguage::LanguageManager::ParameterFormatType leParamType;     // DWARF cpp:1534

                CgsCore::SPrintf(lacResultText, 1023, "LM_%llu", lLandmarkInfo.GetCgsId());
                lacResultText[1023] = 0;
                lpcParameterText[0] = lacResultText;
                leParamType = CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP;
                mFinishedText.SetLocalisedText("POSTRACE_FINISH_REACHED_DESTINATION",
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lpcParameterText, &leParamType);
                meWinState = E_RESULTS_DETAILED_WIN;
            }
            break;

        case 5: // Burning Route, ARTIST 0x824B4634..0x824B4724.
            if (mResults.mbTimedOut)
            {
                mFinishedText.SetLocalisedText("POSTRACE_OUTOFTIME",
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            }
            else
            {
                char* lpcParameterText[1];                                          // DWARF cpp:1560
                CgsLanguage::LanguageManager::ParameterFormatType leParamType;     // DWARF cpp:1562

                CgsCore::SPrintf(lacResultText, 1023, "%4.2f", static_cast<double>(mResults.mfTime));
                lacResultText[1023] = 0;
                lpcParameterText[0] = lacResultText;
                leParamType = CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS_HUNDREDTHS;
                mFinishedText.SetLocalisedText("POSTRACE_FINISH_YOUR_TIME",
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lpcParameterText, &leParamType);

                CgsCore::SPrintf(lacResultText, 1023, "%d", static_cast<s32>(mpGuiCache->GetTargetTimeInEvent()));
                lacResultText[1023] = 0;
                lpcParameterText[0] = lacResultText;
                leParamType = CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS_HUNDREDTHS;
                mTargetResultText.SetLocalisedText("POSTRACE_FINISH_TARGET_TIME",
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lpcParameterText, &leParamType);
            }
            if (mResults.mbTimedOut || mResults.mbCrashedOut)
                meWinState = E_RESULTS_DETAILED_LOSS;
            else
                meWinState = E_RESULTS_DETAILED_WIN;
            break;

        default:
            // The X360's default arm prints exactly this line (arms 2 and every unknown mode land here).
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Unhandled game mode! (" << mResults.meFinishedGameModeType << ")\n\n";
            }
            break;
        }

        // ---- the reveal ------------------------------------------------------------------
        mResultsIcon.SetState(static_cast<u32>(meWinState));
        if (IsWinSequence() == true)                            // 0/1/2 == the three WIN animations (ARTIST 0x824B4778..0x824B47A0)
        {
            mLargeEventIcon.SetState("transIn");
        }
        mpcAnimatingComponentName = mLargeEventIcon.GetName();
    }

    // -----------------------------------------------------------------------------------
    // UpdateEventResults  @0x824BE228  (cpp:1727, 184 instructions)
    // The RESULTS sub-state: set the components up on the first tick, then run the licence
    // win-increment / reveal timers until the dwell expires and hand over to the next one.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateEventResults()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RESULTS,
                   "E_ACTIVE_SUBSTATE_EVENT_RESULTS == meActiveSubState", CGS_ARTIST_FILE, 1727);            // cpp:1727

        // ARTIST 0x824BE26C: unsigned compare against 1, failure arm last: a switch with the streamed failure in default.
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
            SetupComponents();
            if (IsWinSequence() && mResults.mbCountsTowardsProgression)
                mfTimeRemaining += KF_RESULTS_LICENSE_DURATION; // ARTIST 0x824BE450..0x824BE470.
            mfTimeToShowLicense  = KF_SHOW_LICENSE_PAUSE;
            mbLicenseShown       = false;
            mfTimeToIncrementWin = KF_WIN_INCREMENT_PAUSE;
            mbWinsIncremented    = false;
            meSubStateState      = E_SUBSTATE_RUNNING;
            break;

        case E_SUBSTATE_RUNNING:
            // ARTIST 0x824BE318..0x824BE338 loads the cache's time step once per subtraction.
            mfTimeToShowLicense  -= mpGuiCache->GetTimeStep();
            mfTimeToIncrementWin -= mpGuiCache->GetTimeStep();

            if (TickSubstateAndEndIfDone())
            {
                // Push the "<frame>Out" transition onto the results icon, then start the mode
                // icon's own trans-out on a winning result. DWARF locals :1760 / :1761.
                const s32 KI_MAX_TRANSITION_LENGTH = 32;
                char lacTransitionOutName[KI_MAX_TRANSITION_LENGTH];
                CgsCore::SnPrintf(lacTransitionOutName, KI_MAX_TRANSITION_LENGTH, "%sOut",
                                  KAC_RESULTS_FRAMES[mResultsIcon.GetState()]);
                mResultsIcon.SetState(lacTransitionOutName);

                if (IsWinSequence() == true)
                {
                    mLargeEventIcon.SetState("transOut");
                    mpcAnimatingComponentName = mLargeEventIcon.GetName();
                }
            }
            else if (mfTimeToShowLicense > 0.0f || mbLicenseShown)
            {
                if (mfTimeToIncrementWin <= 0.0f && !mbWinsIncremented)
                {
                    mLicense.AddWin();
                    mbWinsIncremented = true;
                }
            }
            else
            {
                if (IsWinSequence() && mResults.mbCountsTowardsProgression)
                    mLicense.ShowLicense(false);
                mbLicenseShown = true;
            }
            break;

        default:
            CGS_FAIL_STREAM_AT("Should not be updating car unlock when substate is in state " << meSubStateState << "\n", CGS_ARTIST_FILE, 1796);    // cpp:1796
            break;
        }
    }

    // ARTIST 0x824B3E00: only the photo interrupt consumes select/cancel.
    void InstantResultsState::HandleControllerInput(const void* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 1217);
        // ARTIST 0x824B3E3C..0x824B3E4C dispatches the two photo controls.
        switch (static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent)->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            if (meCurrentState == E_RESULTS_STATE_PHOTO_INTERRUPT && mPhotoBoothComponent.Cancel())
            {
                meCurrentState = E_RESULTS_STATE_ACTIVE;
                mLicense.SetVisible(true);
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "HandleControllerInput"
                        << " (meCurrentState = " << meCurrentState << ")\n";
            }
            break;
        case E_GAMEINPUTACTIONS_GUI_SELECT:
            if (meCurrentState == E_RESULTS_STATE_PHOTO_INTERRUPT && mPhotoBoothComponent.Select())
            {
                meCurrentState = E_RESULTS_STATE_ACTIVE;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "HandleControllerInput"
                        << " (meCurrentState = " << meCurrentState << ")\n";
                if (mResults.mbHasRankedUp == true)
                    mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition", "takePhotoOut", false);
                else if (IsWinSequence() == true)
                    mLargeEventIcon.SetState("idle");
            }
            break;
        default:
            break;
        }
    }

    // ARTIST 0x824B47C8: resume results if the camera disappears during a photo.
    void InstantResultsState::UpdatePhoto()
    {
        if (mpGuiCache->GetCamStatus() != 0)
        {
            mPhotoBoothComponent.SendPlayerPictureEvent();
        }
        else
        {
            mPhotoBoothComponent.HideComponent(true);
            meCurrentState = E_RESULTS_STATE_ACTIVE;
            mLicense.SetVisible(true);
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "UpdatePhoto"
                    << " (meCurrentState = " << meCurrentState << ")\n";
            if (IsWinSequence() == true)   // ARTIST 0x824B48A8: cmplwi r11,1 ; bne
                mLargeEventIcon.SetState("idle");
        }
    }

    // -----------------------------------------------------------------------------------
    // UpdateSecondResultsPage  @0x824BE508  (cpp:1814, 103 instructions)
    // The RESULTS_TWO sub-state -- the second results page, which only the mode-4 (pursuit)
    // result raises (SelectSubstates gates it on `meFinishedGameModeType == 4`). Set-up pushes
    // the shutdown car's name into mShutdownText and shows mSecondResultsIcon on frame 0; the
    // running tick hands over on the dwell and flips the icon to frame 1 on the way out.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateSecondResultsPage()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RESULTS_TWO,
                   "E_ACTIVE_SUBSTATE_EVENT_RESULTS_TWO == meActiveSubState", CGS_ARTIST_FILE, 1814);         // cpp:1814

        // ARTIST 0x824BE54C: unsigned compare against 1, failure arm last: a switch with the streamed failure in default.
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
            {
                // "CAR_CAPS_<id>" -- the shutdown car's localised display name, built from the
                // cache's pursued-car id. The X360 caps the SPrintf at 31 and NUL-terminates the
                // 32nd byte itself. DWARF locals :1821 .. :1832.
                char lacCarId[13];
                CgsIDConvertToString(mpGuiCache->GetPursuitCarID(), lacCarId);
                lacCarId[12] = 0;   // ARTIST 0x824BE64C: stb r31,0x64(r1), the last of the id's 13 bytes

                const s32 KI_MAX_CAR_NAME_LENGTH = 32;
                char lacCarName[KI_MAX_CAR_NAME_LENGTH];
                CgsCore::SPrintf(lacCarName, KI_MAX_CAR_NAME_LENGTH - 1, "CAR_CAPS_%s", lacCarId);
                lacCarName[KI_MAX_CAR_NAME_LENGTH - 1] = 0;

                const char* lpcParameterText[1] = { lacCarName };
                CgsLanguage::LanguageManager::ParameterFormatType leParamType = CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP;

                mSecondResultsIcon.SetState(0u);
                mShutdownText.SetLocalisedText("POSTRACE_FINISH_PURSUIT_CAR_SHUTDOWN",
                                               CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
                                               1, lpcParameterText, &leParamType);

                meSubStateState = E_SUBSTATE_RUNNING;
            }
            break;

        case E_SUBSTATE_RUNNING:
            if (TickSubstateAndEndIfDone())
                mSecondResultsIcon.SetState(1u);
            break;

        default:
            CGS_FAIL_STREAM_AT("Should not be updating car unlock when substate is in state " << meSubStateState << "\n", CGS_ARTIST_FILE, 1858);     // cpp:1858
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // UpdateTakePhotoPage  @0x824C3C70  (cpp:1876..2061)
    //
    // ⭐⭐ THIS IS THE SUB-STATE THE RESULTS PRESENTATION WAS STUCK IN. Measured 2026-08-29
    // (five runs, rs1..rs5): the "YOU WIN" stamp/banner presentation DOES draw, the RESULTS
    // sub-state dwells out on schedule and hands over to TAKE_PHOTO -- and then the trap stub
    // logged 2,795 identical lines to the end of the run, because nothing advanced the
    // sub-state machine again. So the panel did not fail to appear; it appeared and then had
    // nowhere to go.
    //
    // TWO PATHS, chosen by whether a Live Vision camera is attached (mpGuiCache->miCamStatus,
    // already homed at +0x13B58 with all fifteen readers listed):
    //   * camera present AND a winning result -> hide the results icon + the licence panel and
    //     run the real mugshot: either the WAITING_FOR_CLEANUP ladder below (rank-up run) or a
    //     straight jump into E_RESULTS_STATE_PHOTO_INTERRUPT.
    //   * otherwise (the PC case -- there is no camera and no producer for GUI event 570, so
    //     miCamStatus is 0, which is exactly a 360 with nothing plugged in) -> seed the stage
    //     to OLD_LICENSE_RECAP on a win / DONE on a loss and let the dwell carry it out.
    //
    // ⚠️ TWO ARGUMENTS THE PSEUDOCODE DROPS, RECOVERED FROM THE ASM (AGENTS.md rung 1). Both
    // EnsureResource calls are rendered `EnsureResourceIsUnloaded(mpGuiCache)` with no second
    // argument at all; the asm shows `addi r4, r31, 0x19D8` (i.e. &mLargeIconResource) for the
    // first, and a STACK-BUILT sResourceTuple{ meCurrentMainMovie, E_GUI_RESOURCETYPE_APT } for
    // the second and for the case-1 EnsureResourceIsLoaded (`stw meCurrentMainMovie, var_50` /
    // `li 4` / `stw var_4C`). Taking the pseudocode literally would have unloaded nothing.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateTakePhotoPage()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_TAKE_PHOTO,
                   "E_ACTIVE_SUBSTATE_EVENT_TAKE_PHOTO == meActiveSubState", CGS_ARTIST_FILE, 1876);          // cpp:1876

        // The same unsigned compare against 1 as UpdateRankUp, the streamed failure (stream at 0x824C3CC8, line 2061) in default.
        // The bool results the original compared with `true` (EnsureResourceIsUnloaded / EnsureResourceIsLoaded,
        // IsWinSequence in two arms) read `cmplwi r11,1 ; bne` in ARTIST (0x824C3E20, 0x824C3E60, 0x824C406C).
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
        {
            if (IsWinSequence() == true && mpGuiCache->GetCamStatus() != 0)
            {
                mResultsIcon.SetState("Invisible");
                if (mLicense.IsVisible())
                    mLicense.SetVisible(false);

                if (mResults.mbHasRankedUp)
                {
                    // The rank-up run tears the results movie down first, so the photo page
                    // starts from the WAITING_FOR_CLEANUP rung of the ladder below.
                    mePhotoPresentationStage = E_PHOTO_PRESENTATION_WAITING_FOR_CLEANUP;
                }
                else
                {
                    // No rank-up: hand straight over to the mugshot interrupt, which Update
                    // routes to UpdatePhoto instead of the sub-state machine.
                    meCurrentState = E_RESULTS_STATE_PHOTO_INTERRUPT;
                    mPhotoBoothComponent.ShowComponent(false);
                    mePhotoPresentationStage = E_PHOTO_PRESENTATION_RUNNING;

                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: "
                                                   << "UpdateTakePhotoPage"
                                                   << " (meCurrentState = " << meCurrentState << ")\n";
                    }
                }
            }
            else
            {
                if (IsWinSequence() == true)
                    mePhotoPresentationStage = E_PHOTO_PRESENTATION_OLD_LICENSE_RECAP;
                else
                    mePhotoPresentationStage = E_PHOTO_PRESENTATION_DONE;
            }

            meSubStateState = E_SUBSTATE_RUNNING;
            break;
        }

        case E_SUBSTATE_RUNNING:
        {
        switch (mePhotoPresentationStage)
        {
        case E_PHOTO_PRESENTATION_WAITING_FOR_CLEANUP:
            // Wait for the results movie to finish animating out, then swap resource 217
            // (Results) for 218 (the rank-up/photo movie).
            if (!mLicense.IsVisible() && mpcAnimatingComponentName == 0
                && meCurrentMainMovie == KU_RESULTS_MOVIE_RESOURCE)
            {
                mpStateInterface->PlayAptMovie("", 3);
                mpStateInterface->PlayAptMovie("", 2);

                if (mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource))
                {
                    CgsGui::sResourceTuple lMainMovie;
                    lMainMovie.muId   = meCurrentMainMovie;
                    lMainMovie.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
                    if (mpGuiCache->EnsureResourceIsUnloaded(lMainMovie) == true)
                    {
                        meCurrentMainMovie       = KU_PHOTO_MOVIE_RESOURCE;
                        mePhotoPresentationStage = E_PHOTO_PRESENTATION_LOADING;
                    }
                }
            }
            break;

        case E_PHOTO_PRESENTATION_LOADING:
        {
            CgsGui::sResourceTuple lPhotoMovie;
            lPhotoMovie.muId   = meCurrentMainMovie;
            lPhotoMovie.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
            if (mpGuiCache->EnsureResourceIsLoaded(lPhotoMovie) == true)
            {
                mpGuiCache->ClearExpectedAptComponentList(static_cast<GuiFlow>(0));
                mpGuiCache->AppendExpectedAptComponent(static_cast<GuiFlow>(0),
                                                       mUpgradeText.GetName());
                mpGuiCache->AppendExpectedAptComponent(static_cast<GuiFlow>(0),
                                                       mUpgradeStateAnimator.GetName());
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[meCurrentMainMovie], 3);
                mePhotoPresentationStage = E_PHOTO_PRESENTATION_INITIALISING;
            }
            break;
        }

        case E_PHOTO_PRESENTATION_INITIALISING:
            if (mpGuiCache->AreAllAptComponentsInitialised(static_cast<GuiFlow>(0)))
            {
                mpGuiCache->ClearExpectedAptComponentList(static_cast<GuiFlow>(0));
                mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition", "takePhoto", false);
                meCurrentState = E_RESULTS_STATE_PHOTO_INTERRUPT;
                mPhotoBoothComponent.ShowComponent(false);

                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: "
                                               << "UpdateTakePhotoPage"
                                               << " (meCurrentState = " << meCurrentState << ")\n";
                }

                mePhotoPresentationStage = E_PHOTO_PRESENTATION_RUNNING;
            }
            break;

        case E_PHOTO_PRESENTATION_RUNNING:
            if (mResults.mbHasRankedUp)
            {
                mePhotoPresentationStage = E_PHOTO_PRESENTATION_DONE;
            }
            else
            {
                mLicense.SetVisible(true);
                mePhotoPresentationStage = E_PHOTO_PRESENTATION_OLD_LICENSE_RECAP;
            }
            break;

        case E_PHOTO_PRESENTATION_OLD_LICENSE_RECAP:
            if (HasSubstateTimedOut())
            {
                if (!mResults.mbHasRankedUp && mLicense.IsVisible())
                    mLicense.HideLicense();
                mePhotoPresentationStage = E_PHOTO_PRESENTATION_DONE;
            }
            break;

        case E_PHOTO_PRESENTATION_DONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;

        default:
            CGS_FAIL_AT("Invalid substate for taking new photo", CGS_ARTIST_FILE, 2053);                // cpp:2053
            break;
        }
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Should not be updating car unlock when substate is in state " << meSubStateState << "\n", CGS_ARTIST_FILE, 2061);     // cpp:2061
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // UpdateRankUp  @0x824BE6A8  (cpp:2576, 77 instructions)
    // The RANK_UP_TEXT sub-state: show mRankUpIcon on frame 0, dwell, flip it to frame 1 on
    // the way out. (SelectSubstates never raises this flag in the shipped offline path -- it
    // raises RANK_UP_LICENSE instead -- but the dispatch reaches it and the body is three
    // lines, so it is landed rather than left as a stub that would look like a real gap.)
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateRankUp()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_TEXT,
                   "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_TEXT == meActiveSubState", CGS_ARTIST_FILE, 2576);        // cpp:2576

        // ARTIST 0x824BE6E8: an unsigned compare against 1 with the failure arm laid out last, i.e. a switch whose
        // default holds the streamed failure (the assert streams the state word through operator<<).
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
            mRankUpIcon.SetState(0u);
            meSubStateState = E_SUBSTATE_RUNNING;
            break;

        case E_SUBSTATE_RUNNING:
            if (TickSubstateAndEndIfDone())
                mRankUpIcon.SetState(1u);
            break;

        default:
            CGS_FAIL_STREAM_AT("Should not be updating rank up when substate is in state " << meSubStateState << "\n", CGS_ARTIST_FILE, 2600);        // cpp:2600
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // UpdateLeaving  @0x824BE7E0  (cpp:3151, 68 instructions)
    // The LEAVING sub-state -- the last dwell before DONE hands the flow back to the FSM.
    // Set-up does nothing but arm the timer state; the running tick is the shared
    // TickSubstateAndEndIfDone, whose expiry moves meActiveSubState on to DONE and so reaches
    // TriggerExitResults. Without this body the presentation could never leave the screen.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::UpdateLeaving()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_LEAVING,
                   "E_ACTIVE_SUBSTATE_EVENT_LEAVING == meActiveSubState", CGS_ARTIST_FILE, 3151);             // cpp:3151

        // ARTIST 0x824BE820: as UpdateRankUp, a switch with the streamed failure in the default arm.
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
            meSubStateState = E_SUBSTATE_RUNNING;
            break;

        case E_SUBSTATE_RUNNING:
            TickSubstateAndEndIfDone();
            break;

        default:
            CGS_FAIL_STREAM_AT("Should not be waiting to leave when substate is " << meSubStateState << "\n", CGS_ARTIST_FILE, 3171);                 // cpp:3171
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // HandleIncomingEvents  @0x824DBAD8  (cpp:812, 427 instructions)
    //
    // ⭐ THE CASE-64 ARM IS WHY THE SCREEN CAN LOAD AT ALL. OnEnter deliberately leaves
    // mpGuiCache NULL, and Update's E_RESULTS_STATE_UNLOADED arm does nothing until it is
    // non-NULL -- so without this the state never leaves state 0 and never reaches the
    // PlayAptMovie in state 1. It is not optional decoration.
    //
    // The rival sequence's start/next/end notifications (299/300/301) drive its
    // presentation stages. Observed IDs 296/297 have no handler in ARTIST's switch.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::HandleIncomingEvents()
    {

        // DWARF function-level locals (lpEvent, liEventSize, liEventId): a plain while loop, not a for header.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        // The state is part of the loop's own test (PS3 cpp:822): dispatching stops once it has been invalidated (OnLeave ran).
        while (lpEvent != 0 && meCurrentState != E_RESULTS_STATE_INVALID)
        {
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);   // DWARF
                // Latched ONCE: the X360 guards the whole arm on `if (!mpGuiCache)`.
                if (mpGuiCache == 0)
                {
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
                        "Invalid cache in InstantResultsState::UpdateLoadingScreen", CGS_ARTIST_FILE, 831); // cpp:831

                    mpGuiCache = lpCacheEvent->mpCachePointer;

                    mLicense.SetCachePointer(mpGuiCache);
                    mPhotoBoothComponent.SetCachePointer(mpGuiCache);
                    mUnlockedXSCarComponent.SetCachePointer(mpGuiCache);
                    mUnlockedRivalCarComponent.SetCachePointer(mpGuiCache);
                    mUnlockedFreeCarComponent.SetCachePointer(mpGuiCache);

                    // X360: memcpy(&mResults, (u8*)cache + 40552, 192). Expressed as the
                    // struct copy it is, so no offset arithmetic survives into the C++. The source is the event's own
                    // pointer again (0x824DBDC0 lwz 0(r25)), not the latched member.
                    mResults = lpCacheEvent->mpCachePointer->GetOfflinePostEventData();

                    SelectSubstates();

                    // The console's debug dump of the result record, one globally-filtered stream per field (ARTIST
                    // 0x824DBC28.., each re-tests gxMessageFilterFlags; strings read from the image).
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "OFFLINE INSTANT RESULTS RECEIVED FOR GAME MODE = "
                                                   << mResults.meFinishedGameModeType << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Beaten Rival = " << mResults.mBeatenRival << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Player Finish Position = "
                                                   << static_cast<s32>(mResults.miPlayerFinishPosition) << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Cars To Unlock Count = "
                                                   << mResults.maCarsToUnlockFromSpecialEvent.GetLength() << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Rank Up (Old -> New) = " << mResults.mbHasRankedUp
                                                   << " ( old = " << mResults.miPlayerOldRank
                                                   << ", new = " << mResults.miPlayerNewRank << ")\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Cars Revealed = " << mResults.miCarsRevealed << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Events Unlocked = " << mResults.miEventsUnlocked << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Completed Last Rank = "
                                                   << mResults.mbCompletedLastRank << "\n";
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                        *CgsDev::Log::gpDebugPrint << "Results.Unlocked Free Car = "
                                                   << mResults.mbHasUnlockedFreeCar << "\n";
                }
                break;
            }

            case KI_EVENT_APT_TRIGGER:
                HandleAptTriggers(
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent));
                break;

            case KI_EVENT_LOAD_NOTIFICATION:
                mUnlockedXSCarComponent.HandleLoadNotification(
                    reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent));
                mUnlockedRivalCarComponent.HandleLoadNotification(
                    reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent));
                mUnlockedFreeCarComponent.HandleLoadNotification(
                    reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent));
                break;

            case KI_EVENT_UNLOAD_NOTIFICATION:
                mUnlockedXSCarComponent.HandleUnloadNotification(
                    reinterpret_cast<const CgsGui::GuiEventUnloadNotification*>(lpEvent));
                mUnlockedRivalCarComponent.HandleUnloadNotification(
                    reinterpret_cast<const CgsGui::GuiEventUnloadNotification*>(lpEvent));
                mUnlockedFreeCarComponent.HandleUnloadNotification(
                    reinterpret_cast<const CgsGui::GuiEventUnloadNotification*>(lpEvent));
                break;

            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                // The X360 gates controller input on the screen being at least ACTIVE.
                if (meCurrentState >= E_RESULTS_STATE_ACTIVE)
                    HandleControllerInput(lpEvent);
                break;

            case KI_EVENT_SETUP_COMPONENTS:
                // ⭐ GUI event 307 -- the id the finish also posts via game action 200. It
                // cannot OPEN this screen (that is 291 -> TO_OFF_POST), but it IS what this
                // state uses to (re)fill its components.
                SetupComponents();
                break;

            case 299: // ARTIST 0x824DBAD8: start the new-rivals introduction.
                CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS,
                    "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS == meActiveSubState", CGS_ARTIST_FILE, 901);
                CGS_ASSERT_AT(meNewRivalsPresentationStage == E_NEW_RIVALS_PRESENTATION_WAITING,
                    "E_NEW_RIVALS_PRESENTATION_WAITING == meNewRivalsPresentationStage", CGS_ARTIST_FILE, 902);
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "\n\n\n**********Told to start looking at new rivals\n\n\n";
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_INTRO_SET_UP;
                break;

            case 300: // The next rival's full-width CgsID.
                CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS,
                    "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS == meActiveSubState", CGS_ARTIST_FILE, 913);
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "\n\n\n**********Told to look at new rival\n\n\n";
                mPendingRivalId = *reinterpret_cast<const CgsID*>(lpEvent);
                if (meNewRivalsPresentationStage == E_NEW_RIVALS_PRESENTATION_INTRO)   // PS3 cpp:925..:931, one call per arm
                {
                    mNewRivalsIcon.SetState(1u);
                }
                else
                {
                    mNewRivalsIcon.SetState(3u);
                }
                break;

            case 301: // Finish the sequence after any active car reveal.
                CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS,
                    "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS == meActiveSubState", CGS_ARTIST_FILE, 938);
                if (meNewRivalsPresentationStage != E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL)
                    meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_OUTRO_ENDING;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "\n\n\n**********Told to end rival unlocking sequence\n\n\n";
                mNewRivalsIcon.SetState(3u);
                break;

            case KI_EVENT_PROGRESSION_PROFILE:
            {
                // DWARF local lpProfileEvent; ARTIST re-reads its pointer for each use (0x824DC0D8..0x824DC120).
                const GuiEventProgressionProfileData* lpProfileEvent =
                    reinterpret_cast<const GuiEventProgressionProfileData*>(lpEvent);
                CGS_ASSERT_AT(lpProfileEvent->mpProfile, "lpProfileEvent->mpProgressionProfile", CGS_ARTIST_FILE, 957);   // cpp:957
                mLicense.SetProfilePointer(lpProfileEvent->mpProfile);
                mPhotoBoothComponent.SetProfilePointer(lpProfileEvent->mpProfile);
                break;
            }

            case KI_EVENT_PERCENTAGE_COMPLETE:
                // The X360 reads the payload's word 49 (+0xC4) as the percentage.
                mLicense.SetPercentageComplete(
                    static_cast<s32>(reinterpret_cast<const u32*>(lpEvent)[49]));
                break;

            case KI_EVENT_COMPRESSED_STILL_IMAGE:
                mPhotoBoothComponent.HandleCompressedStillImageEvent(lpEvent);
                break;

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // -----------------------------------------------------------------------------------
    // WillShowCredits  @0x824C5C38  (cpp:3433, 59 instructions)
    //
    // ⛔ THE STANDING NOTE ON THIS FUNCTION WAS STALE. It said the body "needs
    // BrnGui::WorldDataController::GetProgressionData, which has no home in the tree" -- that
    // has had a real body since BrnGuiWorldDataController.cpp landed (@0x82428818,
    // BrnGuiWorldDataController.cpp:466), and GuiCache::GetWorldDataController has one too.
    // ⭐ AND ALL THREE RECORD SLOTS IT READS ARE ALREADY NAMED AND ATTESTED -- none of them is
    // in the un-attributable +0xB1..+0xB5 flag run this file's banner warns about:
    //     this+0x2330 -> mResults.mbHasRankedUp       (record +0xB8, `lbz`)
    //     this+0x231C -> mResults.miPlayerNewRank     (record +0xA4, `lwz`)
    //     this+0x232E -> mResults.mbCompletedLastRank (record +0xB6, `lbz`, compared to 1)
    // So there was nothing left to block on. The credits roll when the player has just ranked
    // up INTO the last licence rank, or has completed it.
    //
    // NOTE the side effect in the true arm: it does not just answer the question, it starts
    // the credits music. That is why TriggerExitResults may not call it twice.
    // -----------------------------------------------------------------------------------
    bool InstantResultsState::WillShowCredits()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 3433);     // cpp:3433

        // DWARF :3435 lbShowCredits (ARTIST 0x824C5C7C `li r28, 0`, returned at 0x824C5D0C / 0x824C5D18).
        bool lbShowCredits = false;
        if (mResults.mbHasRankedUp && !mpGuiCache->IsPostEventPresentationSuppressed())
        {
            // The last rank's index: the rank table's length minus one (`lwz r11, 0x14(r3)` on the
            // ProgressionData -- the same word ProgressionManager::GetProgressionRank clamps with,
            // which is what pins it as muProgressionRankCount rather than a rank value).
            // DWARF :3442 liRankCount, :3443 liBurnoutLicenseRank, :3448 lbJustHitOneHundred.
            const s32 liRankCount = static_cast<s32>(
                mpGuiCache->GetWorldDataController()->GetProgressionData()->GetProgressionRankCount());
            const s32 liBurnoutLicenseRank = liRankCount - 1;
            CGS_ASSERT_AT(liBurnoutLicenseRank > 0, "liBurnoutLicenseRank > 0", CGS_ARTIST_FILE, 3444);   // cpp:3444

            const bool lbJustHitOneHundred = mResults.mbCompletedLastRank;
            if (mResults.miPlayerNewRank == liBurnoutLicenseRank || lbJustHitOneHundred == true)
            {
                lbShowCredits = true;
                CgsGui::GuiEventPlayMusicOnMenuStream lPlayStartScreenMusicEvent;   // DWARF :3460
                lPlayStartScreenMusicEvent.mName = CgsSound::Playback::Name(KPC_MENU_MUSIC_STREAM_NAME);
                lPlayStartScreenMusicEvent.mbRewardsScreenCredits = true;
                lPlayStartScreenMusicEvent.mbOverrideCustomSoundtracks = false;
                mpStateInterface->OutputGuiEvent(lPlayStartScreenMusicEvent);
            }
        }
        return lbShowCredits;
    }

    // -----------------------------------------------------------------------------------
    // HandleAptTriggers  @0x824BDAB8  (cpp:1005, 475 instructions)
    //
    // ⛔⛔ THIS IS NOT "HOW A PLAYER SKIPS THE PRESENTATION", AND CALLING IT THAT SENT THE
    // LAST BRIEF LOOKING FOR A CONTROL THAT DOES NOT EXIST ON THIS SCREEN. Event 21 is
    // CgsGui::GuiEventAptTrigger -- the APT MOVIE's own callback, fired when a clip finishes
    // loading (E_APT_EVENT_ONLOAD) or finishes a transition (E_APT_EVENT_TRANSITION_COMPLETE).
    // The only controller-input handler this class has is HandleControllerInput @0x824B3E00,
    // and it answers exactly two buttons (49 / 50) and only while meCurrentState ==
    // E_RESULTS_STATE_PHOTO_INTERRUPT -- i.e. it is the PHOTO BOOTH's take/cancel pair, not a
    // skip. Every other page on this screen is timer-driven (HasSubstateTimedOut).
    //
    // ⭐⭐ WHAT IT ACTUALLY IS: THE HANG. Its last arm is the ONLY writer that clears
    // mpcAnimatingComponentName -- and UpdateTakePhotoPage's E_PHOTO_PRESENTATION_
    // WAITING_FOR_CLEANUP arm will not swap the results movie out until that pointer is null
    // (`!mLicense.IsVisible() && mpcAnimatingComponentName == 0 && ...`). SetupComponents and
    // UpdateEventResults both SET it to mLargeEventIcon.GetName(). So with this a stub the
    // screen reaches TAKE_PHOTO and waits forever for a transition-complete nothing consumes:
    // the same shape as the 2,795-identical-lines stall the previous wave fixed one step
    // earlier, moved one step later. A finished screen and a hung screen are the same picture,
    // which is why it survived.
    //
    // STRUCTURE (asm order; every strcmp target is `component + 4`, i.e. GuiComponent::macName,
    // so they are spelled GetName() here):
    //   ONLOAD (1):
    //     * mFinishedText / mTargetResultText -- re-push the field's stored text once its clip
    //       exists. The X360 passes `field + 0xA4`, which is macText: TextField::GetText().
    //     * mLicense -- matched with strstr, not strcmp (`strstr(Str = the trigger name,
    //       SubStr = License_cpt)`), because the licence owns a family of sub-clips whose
    //       names all CONTAIN its own. Inside, an exact match while the RANK_UP_LICENSE
    //       sub-state is running picks the upgrade caption+animation; then, matched or not,
    //       the trigger is forwarded to the component.
    //     * the three LargeCarComponents -- each gated on ITS OWN sub-state (XS car <-> 5,
    //       rival car <-> 7, free car <-> 6). Note the pairing is not positional: the RIVAL
    //       car is the one gated on 7.
    //   TRANSITION_COMPLETE (4):
    //     * an unconditional per-sub-state forward to the matching LargeCarComponent (no name
    //       test at all -- the component does its own),
    //     * the licence's transition forward,
    //     * the NewRivals icon -- drives meNewRivalsPresentationStage,
    //     * the CarUnlock icon -- drives whichever of the two unlock stage machines is live,
    //     * and finally the mpcAnimatingComponentName clear described above.
    //
    // ⚠️ ONE CONSOLE QUIRK PRESERVED: the FREE-car arm's failure assert streams
    // meCarUnlockPresentationStage (`lwz r29, 0x223C(r29)` at 0x824BE0DC), not the free-car
    // stage it just switched on. That is the console's own copy-paste; it is a diagnostic, so
    // it is reproduced rather than "corrected" -- correcting it would make our log disagree
    // with a real X360 log for the same event.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::HandleAptTriggers(const CgsGui::GuiEventAptTriggerPayload* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 1005);     // cpp:1005

        if (lpEvent->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
        {
            if (std::strcmp(mFinishedText.GetName(), lpEvent->mpacComponentName) == 0)
            {
                mFinishedText.RefreshText();
                return;
            }

            if (std::strcmp(mTargetResultText.GetName(), lpEvent->mpacComponentName) == 0)
            {
                mTargetResultText.RefreshText();
                return;
            }

            if (std::strstr(lpEvent->mpacComponentName, mLicense.GetName()) != 0)
            {
                if (meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE
                    && std::strcmp(mLicense.GetName(), lpEvent->mpacComponentName) == 0)
                {
                    const s32 liRankCount = static_cast<s32>(
                        mpGuiCache->GetWorldDataController()->GetProgressionData()
                            ->GetProgressionRankCount());   // DWARF cpp:1024
                    const s32 liBurnoutLicenseRank = liRankCount - 1;   // DWARF cpp:1025
                    CGS_ASSERT_AT(liBurnoutLicenseRank > 0,
                               "liBurnoutLicenseRank > 0", CGS_ARTIST_FILE, 1026);                       // cpp:1026

                    if (mResults.mbCompletedLastRank == true)   // ARTIST 0x824BDC30 cmplwi r11,1
                    {
                        mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition",
                                                                    "upgradeElite", false);
                        mUpgradeText.SetLocalisedText(
                            "COMPLETION_SEQUENCE_ELITE",
                            CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    }
                    else if (liBurnoutLicenseRank == mResults.miPlayerNewRank)
                    {
                        mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition",
                                                                    "upgradeBurnout", false);
                        mUpgradeText.SetLocalisedText(
                            "COMPLETION_SEQUENCE_BURNOUT",
                            CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    }
                    else
                    {
                        mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition",
                                                                    "upgrade", false);
                        mUpgradeText.SetLocalisedText(
                            "LICENSE_UPGRADE_PENDING",
                            CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    }
                }

                mLicense.HandleAptLoadTriggers(lpEvent);
                return;
            }

            if (std::strcmp(mUnlockedXSCarComponent.GetName(), lpEvent->mpacComponentName) == 0
                && meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK)
            {
                mUnlockedXSCarComponent.HandleAptLoadTriggers(lpEvent);
                return;
            }

            if (std::strcmp(mUnlockedRivalCarComponent.GetName(), lpEvent->mpacComponentName) == 0
                && meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS)
            {
                mUnlockedRivalCarComponent.HandleAptLoadTriggers(lpEvent);
                return;
            }

            if (std::strcmp(mUnlockedFreeCarComponent.GetName(), lpEvent->mpacComponentName) == 0
                && meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK)
            {
                mUnlockedFreeCarComponent.HandleAptLoadTriggers(lpEvent);
            }
            return;
        }

        if (lpEvent->meEventType
                != CgsGui::GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE)
        {
            return;
        }

        // The unconditional per-sub-state forward. No name test here -- each component's own
        // HandleAptTransitionTriggers compares the name and returns whether it claimed it.
        // ARTIST tests 5, 7, 6 in that order (0x824BDDC8..0x824BDDF0), not the ascending order a switch gets:
        // an if / else chain over the three sub-states, the three calls sharing one tail.
        if (meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK)
            mUnlockedXSCarComponent.HandleAptTransitionTriggers(lpEvent);
        else if (meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS)
            mUnlockedRivalCarComponent.HandleAptTransitionTriggers(lpEvent);
        else if (meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK)
            mUnlockedFreeCarComponent.HandleAptTransitionTriggers(lpEvent);

        if (std::strcmp(mLicense.GetName(), lpEvent->mpacComponentName) == 0)
        {
            mLicense.HandleAptTransitionTriggers(lpEvent);
            return;
        }

        if (std::strcmp(mNewRivalsIcon.GetName(), lpEvent->mpacComponentName) == 0)
        {
            CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS,
                       "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS == meActiveSubState", CGS_ARTIST_FILE, 1088);
                                                                                  // cpp:1088
            switch (meNewRivalsPresentationStage)
            {
            case E_NEW_RIVALS_PRESENTATION_INTRO:
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "\n\n\n**********Ready to set up new rival viewing (intro done)\n\n\n";
                }
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_TEXT;
                break;

            case E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL:
                if (mPendingRivalId != 0)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "\n\n\n**********Ready to set up new rival viewing "
                               "(rival pending)\n\n\n";
                    }
                    meNewRivalsPresentationStage =
                        E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_TEXT;
                }
                else
                {
                    meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_OUTRO_SET_UP;
                }
                break;

            case E_NEW_RIVALS_PRESENTATION_OUTRO_ENDING:
                mUnlockedRivalCarComponent.ReleaseResources();
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_CLEANING_UP;
                break;

            default:
                CGS_FAIL_STREAM_AT("InstantResultsState::HandleAptTriggers : Should not be receiving a transition complete when not expecting one (currently in state " << meNewRivalsPresentationStage << " )\n",
                    CGS_ARTIST_FILE, 1126);
                break;
            }
            return;
        }

        if (std::strcmp(mCarUnlockIcon.GetName(), lpEvent->mpacComponentName) == 0)
        {
            CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK
                           || meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK,
                       "( E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK == meActiveSubState ) || "
                       "( E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK == meActiveSubState )", CGS_ARTIST_FILE, 1134);
                                                                                  // cpp:1134
            // ARTIST lays the failure arm out first, then the free-car arm, then the car-unlock arm
            // (0x824BE044 / 0x824BE0A8 / 0x824BE140) behind the two compares: a switch with a default.
            switch (meActiveSubState)
            {
            case E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK:
                switch (meCarUnlockPresentationStage)
                {
                case E_CAR_UNLOCK_PRESENTATION_SHOWING_CAR:
                    meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_OUTRO_SET_UP;
                    break;
                case E_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING:
                    meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_CLEANING_UP;
                    break;
                default:
                    CGS_FAIL_STREAM_AT("InstantResultsState::HandleAptTriggers : Got a car unlock substate transition complete in state " << meCarUnlockPresentationStage << ".\n",
                        CGS_ARTIST_FILE, 1156);
                    break;
                }
                break;

            case E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK:
                switch (meFreeCarPresentationStages)
                {
                case E_FREE_CAR_UNLOCK_PRESENTATION_SHOWING_CAR:
                    meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO_SET_UP;
                    break;
                case E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING:
                    meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_CLEANING_UP;
                    break;
                default:
                    // ⚠️ the console streams the CAR-UNLOCK stage here, not the free-car one.
                    // See the banner: reproduced, not corrected.
                    CGS_FAIL_STREAM_AT("InstantResultsState::HandleAptTriggers : Got a free car unlock substate transition complete in state " << meCarUnlockPresentationStage << ".\n",
                        CGS_ARTIST_FILE, 1181);
                    break;
                }
                break;

            default:
                CGS_FAIL_STREAM_AT("InstantResultsState::HandleAptTriggers : Should not be receiving a car unlock transition complete when not expecting one (currently in state " << meActiveSubState << " )\n",
                    CGS_ARTIST_FILE, 1190);
                break;
            }
            return;
        }

        // ⭐ THE ONE ARM THE WHOLE SUB-STATE MACHINE WAITS ON -- see the banner.
        if (mpcAnimatingComponentName != 0
            && std::strcmp(mpcAnimatingComponentName, lpEvent->mpacComponentName) == 0)
        {
            mpcAnimatingComponentName = 0;
        }
    }

    // -----------------------------------------------------------------------------------
    // TriggerExitResults  @0x824D58A8  (cpp:3294, 66 instructions)
    // Leave the results screen: either into the credits, or back to the front end.
    //
    // ⭐⭐ COMPLETE NOW, AND THE PREVIOUS BANNER HERE WAS STALE IN THREE PLACES. It said
    // "GuiEventRunFsm has no home in the tree yet" (it has had one since 2026-08-27 --
    // BrnGuiEventTypeDefs.h:126, with the 144 wire id and a sizeof==24 static_assert), it
    // called the middle record "{12, 0x124, 12}-shaped" (the asm writes {1, 292, 12}: `stw
    // r30(=1)` at +0, `li r11,0x124` at +4, `li r11,0xC` at +8 -- a payload of ONE byte, the
    // C++ sizeof of an empty event struct), and it described the record as un-decoded when
    // 292 is already a named, consumed id on both sides of the bridge.
    //
    // THE EXIT SEQUENCE, read off @0x824D58A8 instruction by instruction:
    //   1. assert mpGuiCache                                                (cpp:3294)
    //   2. WillShowCredits() -> SendStateEvent("TO_CREDITS") and RETURN. Note the asm
    //      compares the returned byte against 1 (`clrlwi r11,r3,24 / cmplwi r11,1`), which
    //      is why WillShowCredits is a bool and not an int.
    //   3. SendStateEvent("ADVANCE")
    //   4. if the cache's presentation-suppressed byte (+0x4B77) is SET, post
    //      GuiEventPlayMusicOnMenuStream{ dword_830082A8, flagA=1, flagB=0 }.
    //      ⭐ dword_830082A8 is not opaque: its ONLY writer is the dyn-init
    //      sub_82C64F20, whose entire body is `dword_830082A8 =
    //      CgsSound::Playback::Name::MakeHash(&unk_820046A7)`, and 0x820046A7 is the second
    //      NUL after the "%s%s%s" literal at 0x820046A0 -- i.e. the EMPTY STRING (read out of
    //      the image here, and independently recorded by the wave that landed
    //      SetupComponents' third help item). So it is the "no stream / silence" hash, and
    //      the arm means "the presentation was skipped, so kill the menu-music stream".
    //   5. UNCONDITIONALLY post the post-event TEARDOWN, {1, 292, 12} on channel 40.
    //      GUI 292 is already homed at both ends: GuiCache::RecEvent case 292 clears
    //      mOfflinePostEventData and drops mbSuppressPostEventPresentation, and the GUI->game
    //      bridge's case 292 emits game event 26.
    //   6. UNCONDITIONALLY post GuiEventRunFsm{ CgsIDCompress("BRNFBFSM"), 0,
    //      E_GUI_HUD_FREEBURN, E_GUIFLOW_HUD } -- i.e. put the HUD flow back on the FreeBurn
    //      FSM. ⭐ That record is CHARACTER-FOR-CHARACTER the second of the two posts
    //      BrnGameModule::BridgeGameToGui makes at its stage 5 ("BrnFBFsm", 0,
    //      E_GUI_HUD_FREEBURN, E_GUIFLOW_HUD) -- the in-game handoff. Two independent
    //      producers, same record: that is the corroboration that the trailing pair of 1s
    //      really are (meFsmToRun, meFlowToUse) and not something else.
    //
    // WIRE SHAPES (asm, not inference). Both channel-40 posts are written through
    // GetOutputEventQueue()->AddEvent -- the standing accommodation documented in
    // CgsGuiStateInterface.h, because this build's OutputGuiEvent<T> direct-passes with
    // GetEventType() as the channel and GuiEventRunFsm is NOT a GuiEvent<N> subclass, so it
    // would carry no wrapper header at all. The console's own wrapper is
    // @0x824938D0: {sizeof=0x18, type=0x90, offset=0x10} + a 24-byte copy, AddEvent(..., 40,
    // 40). The offset is SIXTEEN, not twelve, because GuiEventRunFsm leads with a CgsID and
    // is 8-aligned -- exactly the "+0x0C for align<=4, +0x10 for align 8" rule
    // CgsGuiEvent.h's GuiEventWrapper note records.
    //
    // ⚠️ DELIVERY: on the console this record leaves on channel 40, the interpreter's
    // ProcessOutEvents case '(' UNWRAPS it (`lwz r11,8(r22)` / `lwz r6,0(r22)` /
    // `lwz r5,4(r22)` -> AddEvent into the module's out-event buffer @0x8285E568) and it
    // comes back around the module bus as GUI in-event 144, where GuiModule::Update's
    // case 144 hands it to GuiFsmController::RunFsm. This build's flow-out drain had no
    // seat for the inner id, so the paired change in BrnGuiModule.cpp's case-40 arm answers
    // it at the drain -- the same call, one hop earlier, exactly like the 507 arm already
    // sitting beside it. Without that half this post is a silent drop.
    // -----------------------------------------------------------------------------------
    void InstantResultsState::TriggerExitResults()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 3294);     // cpp:3294

        // DWARF :3297 lbShowCredits (ARTIST 0x824D58F4 `cmplwi r11, 1`).
        const bool lbShowCredits = WillShowCredits();
        if (lbShowCredits == true)
        {
            SendStateEvent("TO_CREDITS");
            return;
        }

        SendStateEvent("ADVANCE");

        if (mpGuiCache->IsPostEventPresentationSuppressed())
        {
            // The console loads the null name (K_NULL_NAME, ARTIST 0x830082A8: see the banner).
            CgsGui::GuiEventPlayMusicOnMenuStream lPlayStartScreenMusicEvent;
            lPlayStartScreenMusicEvent.mName = CgsSound::Playback::K_NULL_NAME;
            lPlayStartScreenMusicEvent.mbRewardsScreenCredits = true;
            lPlayStartScreenMusicEvent.mbOverrideCustomSoundtracks = false;
            mpStateInterface->OutputGuiEvent(lPlayStartScreenMusicEvent);
        }

        // ---- 5. the post-event teardown, {1, 292, 12} on channel 40 ---------------------
        // The one payload byte at +12 is never written by the console either (the `std r29`
        // that lands there runs AFTER the AddEvent, as part of building the NEXT record) --
        // it is the sizeof of an empty event struct, not a value. Zeroed here rather than
        // left indeterminate; no consumer reads it.
        {
            GuiEventLeavePostEvent lGuiEventLeavePostEvent;          // DWARF cpp:3317
            mpStateInterface->OutputGuiEvent(lGuiEventLeavePostEvent);
        }

        // ---- 6. hand the HUD flow back to the FreeBurn FSM ------------------------------
        // DWARF cpp:3322 lGuiEventRunFsm; ARTIST 0x824D5988..0x824D59A4 builds the 24-byte record and calls
        // OutputGuiEvent<GuiEventRunFsm> 0x824938D0, whose channel-40 wrapper carries {24, 144, 16}.
        {
            GuiEventRunFsm lGuiEventRunFsm;
            lGuiEventRunFsm.mInitialStateId = static_cast<CgsID>(0);   // the constructor's store, ARTIST 0x824D5984
            lGuiEventRunFsm.mFsmId          = CgsIDCompress("BRNFBFSM");
            lGuiEventRunFsm.meFsmToRun      = E_GUI_HUD_FREEBURN;
            lGuiEventRunFsm.meFlowToUse     = E_GUIFLOW_HUD;
            mpStateInterface->OutputGuiEvent(lGuiEventRunFsm);
        }
    }
    // ARTIST 0x824C0730. The optional outputs are the array index and full CgsID.
    bool InstantResultsState::IsXSCarInUnlockedArray(
        s32 liStartIndex, s32* lpiFoundIndex, CgsID* lpFoundCar)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 3485);
        // DWARF locals (BrnGuiScreenUnity dump): liNumCarsUnlocked cpp:3487, liUnlockIndex
        // cpp:3488, lUnlockedCarId cpp:3493, lpVehicleEntry cpp:3494; the entry comes from the
        // header-inline VehicleList::GetVehicleData(CgsID) (h:109; ARTIST 0x824C081C..30).
        const s32 liNumCarsUnlocked = mResults.maCarsToUnlockFromSpecialEvent.GetLength();
        for (s32 liUnlockIndex = liStartIndex; liUnlockIndex < liNumCarsUnlocked; ++liUnlockIndex)
        {
            const CgsID lUnlockedCarId = mResults.maCarsToUnlockFromSpecialEvent[liUnlockIndex];
            const BrnResource::VehicleListEntry* lpVehicleEntry =
                mpGuiCache->GetWorldDataController()->GetVehicleList()->GetVehicleData(lUnlockedCarId);
            CGS_ASSERT_AT(lpVehicleEntry != 0, "lpVehicleEntry", CGS_ARTIST_FILE, 3495);
            if (lpVehicleEntry->GetLiveryType() == BrnResource::VehicleListEntry::E_LIVERY_TYPE_PATTERN)
            {
                if (lpiFoundIndex != 0)
                    *lpiFoundIndex = liUnlockIndex;
                if (lpFoundCar != 0)
                    *lpFoundCar = lUnlockedCarId;
                return true;
            }
        }
        return false;
    }

    // ARTIST 0x824C4870. Each pattern-livery award runs its own reveal and cleanup.
    void InstantResultsState::UpdateCarUnlock()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK,
                   "E_ACTIVE_SUBSTATE_EVENT_CAR_UNLOCK == meActiveSubState", CGS_ARTIST_FILE, 2315);
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
        {
            CGS_ASSERT_AT(meCarUnlockPresentationStage == E_CAR_UNLOCK_PRESENTATION_WAITING,
                       "E_CAR_UNLOCK_PRESENTATION_WAITING == meCarUnlockPresentationStage", CGS_ARTIST_FILE, 2321);
            mResultsIcon.SetState("Invisible");
            const bool lbFound = IsXSCarInUnlockedArray(
                miCurrentCarUnlockIndex, &miCurrentCarUnlockIndex, &mCarUnlockId);
            CGS_ASSERT_AT(lbFound, "IsXSCarInUnlockedArray( miCurrentCarUnlockIndex, &miCurrentCarUnlockIndex, &mCarUnlockId )", CGS_ARTIST_FILE, 2327);
            CGS_ASSERT_AT(mCarUnlockId != 0, "Couldn't find an XS (pattern livery) car in the unlocked car list!\n", CGS_ARTIST_FILE, 2330);   // ARTIST 0x824C4DF4: the literal @0x82069340 ends in LF
            mUnlockedXSCarComponent.SetCarInfo(mCarUnlockId, E_GUI_RESOURCEID_APT_COMPONENT_LARGE_XS_CAR_ICON);
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2341);
            const BrnResource::VehicleList* lpVehicleList = mpGuiCache->GetWorldDataController()->GetVehicleList();
            CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList", CGS_ARTIST_FILE, 2343);
            const BrnResource::VehicleListEntry* lpVehicleListEntry = lpVehicleList->GetVehicleData(mCarUnlockId);
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 2345);

            GuiEventAudioGenericSequence lGenericSequenceEvent;
            lGenericSequenceEvent.mStreamName = lpVehicleListEntry->mRivalUnlockName;
            mpStateInterface->OutputGuiEvent(lGenericSequenceEvent);
            if (!mpGuiCache->GetProgressionProfile()->HasPlayerSeenTrainingType(BrnProgression::E_TRAINING_TYPE_LIVERY_WIN))
            {
                GuiEventRequestTraining lRequestTraining;
                lRequestTraining.meTrainingType = BrnProgression::E_TRAINING_TYPE_LIVERY_WIN;
                mpStateInterface->OutputGuiEvent(lRequestTraining);
            }
            else
            {
                GuiEventPostEventFreeCarSequenceStart lNewCarSequenceStartEvent;
                lNewCarSequenceStartEvent.mVoiceOver = lpVehicleListEntry->GetWonCarVoiceOverKey().GetHashKey();
                mpStateInterface->OutputGuiEvent(lNewCarSequenceStartEvent);
            }
            meSubStateState = E_SUBSTATE_RUNNING;
            break;
        }

        case E_SUBSTATE_RUNNING:
        switch (meCarUnlockPresentationStage)
        {
        case E_CAR_UNLOCK_PRESENTATION_WAITING:
            if (!mLicense.IsVisible() && mpcAnimatingComponentName == 0)
            {
                mLicense.ReleaseResources();
                mPhotoBoothComponent.ReleaseResources();
                mpStateInterface->PlayAptMovie("", 2);
                if (mLargeIconResource.muId != 0 && mpGuiCache != 0)
                    mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource);
                meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_INTRO_SET_UP;
            }
            break;
        case E_CAR_UNLOCK_PRESENTATION_INTRO_SET_UP:
        {
            CGS_ASSERT_AT(mCarUnlockId != 0, "mCarUnlockId != kCGSID_NULL", CGS_ARTIST_FILE, 2406);
            mCarUnlockIcon.SetState(0u);
            // DWARF :2408 KI_TEMP_STRING_LENGTH, :2409 char[13] lacCarUnlockId, :2410 char[64] lacCarStringID.
            const s32 KI_TEMP_STRING_LENGTH = 64;
            char lacCarUnlockId[13];
            char lacCarStringID[KI_TEMP_STRING_LENGTH];
            CgsIDConvertToString(mCarUnlockId, lacCarUnlockId);
            CgsCore::SnPrintf(lacCarStringID, KI_TEMP_STRING_LENGTH - 1, "CAR_CAPS_%s", lacCarUnlockId);
            lacCarStringID[KI_TEMP_STRING_LENGTH - 1] = 0;
            mCarUnlockManuIcon.Set(mpGuiCache->GetWorldDataController()->GetVehicleList(), mCarUnlockId);
            mCarUnlockText.SetLocalisedText(lacCarStringID, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            mCarUnlockDescText.SetLocalisedText("POSTRACE_NEW_CAR_DESC1", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_SHOWING_CAR_SET_UP_ICON;
            break;
        }
        case E_CAR_UNLOCK_PRESENTATION_SHOWING_CAR_SET_UP_ICON:
            if (mLicense.EnsureResourcesAreUnloaded() && mPhotoBoothComponent.EnsureResourcesAreUnloaded()
                && mUnlockedRivalCarComponent.EnsureResourcesAreUnloaded()
                && mUnlockedFreeCarComponent.EnsureResourcesAreUnloaded()
                && mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource)
                && mUnlockedXSCarComponent.EnsureResourcesAreLoaded())
            {
                mUnlockedXSCarComponent.OnLoad();
                mUnlockedXSCarComponent.ShowCar();
                mfCarUnlockPresentationTimeRemaining = KF_CAR_UNLOCK_DURATION;
                meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_SHOWING_CAR;
            }
            break;
        case E_CAR_UNLOCK_PRESENTATION_SHOWING_CAR:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2469);
            mfCarUnlockPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (!(mfCarUnlockPresentationTimeRemaining > 0.0f))
            {
                mCarUnlockIcon.SetState(1u);
                mfCarUnlockPresentationTimeRemaining = 3.0f;
            }
            break;
        case E_CAR_UNLOCK_PRESENTATION_OUTRO_SET_UP:
            mCarUnlockDescText.SetLocalisedText("POSTRACE_NEW_CAR_INSTRUCTIONS", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            mCarUnlockIcon.SetState(2u);
            meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_OUTRO;
            break;
        case E_CAR_UNLOCK_PRESENTATION_OUTRO:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2496);
            mfCarUnlockPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (!(mfCarUnlockPresentationTimeRemaining > 0.0f))
            {
                mUnlockedXSCarComponent.ReleaseResources();
                mCarUnlockIcon.SetState(3u);
                meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING;
            }
            break;
        case E_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING:
            break;
        case E_CAR_UNLOCK_PRESENTATION_CLEANING_UP:
            if (mUnlockedXSCarComponent.EnsureResourcesAreUnloaded())
                meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_DONE;
            break;
        case E_CAR_UNLOCK_PRESENTATION_DONE:
            ++miCurrentCarUnlockIndex;
            if (IsXSCarInUnlockedArray(miCurrentCarUnlockIndex, &miCurrentCarUnlockIndex, 0))
            {
                ResetStateTimer();
                meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
                meCarUnlockPresentationStage = E_CAR_UNLOCK_PRESENTATION_WAITING;
            }
            else
            {
                meActiveSubState = GetNextSubstate();
                ResetStateTimer();
                meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            }
            break;
        default:
            CGS_FAIL_STREAM_AT("Unknown car unlock presentation state (currently in state " << meCarUnlockPresentationStage << " )\n",
                CGS_ARTIST_FILE, 2550);
            break;
        }
        break;

        default:
            CGS_FAIL_STREAM_AT("Should not be updating car unlock presentation when substate is in state " << meSubStateState << ".\n",
                CGS_ARTIST_FILE, 2558);
            break;
        }
    }

    // ARTIST 0x824C41B0. The free-car award uses resource slot 121 and one car ID.
    void InstantResultsState::UpdateFreeCarUnlock()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK,
                   "E_ACTIVE_SUBSTATE_EVENT_FREE_CAR_UNLOCK == meActiveSubState", CGS_ARTIST_FILE, 2079);
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
        {
            mResultsIcon.SetState("Invisible");
            CGS_ASSERT_AT(mResults.mNewlyUnlockedFreeCarID != 0,
                       "Couldn't find an free car in the unlocked free car list!\n", CGS_ARTIST_FILE, 2089);
            mPendingFreeCarId = mResults.mNewlyUnlockedFreeCarID;
            mUnlockedFreeCarComponent.SetCarInfo(mPendingFreeCarId, E_GUI_RESOURCEID_APT_COMPONENT_LARGE_FREE_CAR_ICON);
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2100);
            const BrnResource::VehicleList* lpVehicleList = mpGuiCache->GetWorldDataController()->GetVehicleList();
            CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList", CGS_ARTIST_FILE, 2102);
            const BrnResource::VehicleListEntry* lpVehicleListEntry = lpVehicleList->GetVehicleData(mPendingFreeCarId);
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 2104);
            GuiEventAudioGenericSequence lGenericSequenceEvent;
            lGenericSequenceEvent.mStreamName = lpVehicleListEntry->mRivalUnlockName;
            mpStateInterface->OutputGuiEvent(lGenericSequenceEvent);
            meSubStateState = E_SUBSTATE_RUNNING;
            break;
        }

        case E_SUBSTATE_RUNNING:
        {
        switch (meFreeCarPresentationStages)
        {
        case E_FREE_CAR_UNLOCK_PRESENTATION_WAITING:
            if (!mLicense.IsVisible() && mpcAnimatingComponentName == 0)
            {
                mLicense.ReleaseResources();
                mPhotoBoothComponent.ReleaseResources();
                mUnlockedXSCarComponent.ReleaseResources();
                mUnlockedRivalCarComponent.ReleaseResources();
                mpStateInterface->PlayAptMovie("", 2);
                if (mLargeIconResource.muId != 0 && mpGuiCache != 0)
                    mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource);
                meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_INTRO_SET_UP;
            }
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_INTRO_SET_UP:
        {
            CGS_ASSERT_AT(mPendingFreeCarId != 0, "mPendingFreeCarId != kCGSID_NULL", CGS_ARTIST_FILE, 2149);
            mCarUnlockIcon.SetState(0u);
            // DWARF :2151 KI_TEMP_STRING_LENGTH, :2152 char[13] lacCarUnlockId, :2153 char[64] lacCarStringID.
            const s32 KI_TEMP_STRING_LENGTH = 64;
            char lacCarUnlockId[13];
            char lacCarStringID[KI_TEMP_STRING_LENGTH];
            CgsIDConvertToString(mPendingFreeCarId, lacCarUnlockId);
            CgsCore::SnPrintf(lacCarStringID, KI_TEMP_STRING_LENGTH - 1, "CAR_CAPS_%s", lacCarUnlockId);
            lacCarStringID[KI_TEMP_STRING_LENGTH - 1] = 0;
            mCarUnlockManuIcon.Set(mpGuiCache->GetWorldDataController()->GetVehicleList(), mPendingFreeCarId);
            mCarUnlockText.SetLocalisedText(lacCarStringID, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            mCarUnlockDescText.SetLocalisedText("POSTRACE_NEW_CAR_DESC1", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2185);
            const BrnResource::VehicleList* lpVehicleList = mpGuiCache->GetWorldDataController()->GetVehicleList();
            CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList", CGS_ARTIST_FILE, 2187);
            const BrnResource::VehicleListEntry* lpVehicleListEntry = lpVehicleList->GetVehicleData(mPendingFreeCarId);
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 2189);
            GuiEventPostEventFreeCarSequenceStart lFreeCarSequenceStartEvent;
            lFreeCarSequenceStartEvent.mVoiceOver = lpVehicleListEntry->GetWonCarVoiceOverKey().GetHashKey();
            mpStateInterface->OutputGuiEvent(lFreeCarSequenceStartEvent);
            meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_SHOWING_CAR_SET_UP_ICON;
            break;
        }
        case E_FREE_CAR_UNLOCK_PRESENTATION_SHOWING_CAR_SET_UP_ICON:
            if (mLicense.EnsureResourcesAreUnloaded() && mPhotoBoothComponent.EnsureResourcesAreUnloaded()
                && mUnlockedRivalCarComponent.EnsureResourcesAreUnloaded()
                && mUnlockedXSCarComponent.EnsureResourcesAreUnloaded()
                && mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource)
                && mUnlockedFreeCarComponent.EnsureResourcesAreLoaded())
            {
                mUnlockedFreeCarComponent.OnLoad();
                mUnlockedFreeCarComponent.ShowCar();
                mfFreeCarPresentationTimeRemaining = KF_CAR_UNLOCK_DURATION;
                meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_SHOWING_CAR;
            }
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_SHOWING_CAR:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2224);
            mfFreeCarPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (!(mfFreeCarPresentationTimeRemaining > 0.0f))
            {
                mCarUnlockIcon.SetState(1u);
                mfFreeCarPresentationTimeRemaining = 3.0f;
            }
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO_SET_UP:
            mCarUnlockDescText.SetLocalisedText("POSTRACE_NEW_CAR_INSTRUCTIONS", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            mCarUnlockIcon.SetState(2u);
            meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO;
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2250);
            mfFreeCarPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (!(mfFreeCarPresentationTimeRemaining > 0.0f))
            {
                mUnlockedFreeCarComponent.ReleaseResources();
                mCarUnlockIcon.SetState(3u);
                meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING;
            }
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_OUTRO_ENDING:
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_CLEANING_UP:
            if (mUnlockedFreeCarComponent.EnsureResourcesAreUnloaded())
                meFreeCarPresentationStages = E_FREE_CAR_UNLOCK_PRESENTATION_DONE;
            break;
        case E_FREE_CAR_UNLOCK_PRESENTATION_DONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;
        default:
            // The original diagnostic prints the XS-car stage even on this free-car path.
            CGS_FAIL_STREAM_AT("Unknown car unlock presentation state (currently in state " << meCarUnlockPresentationStage << " )\n",
                CGS_ARTIST_FILE, 2288);
            break;
        }
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Should not be updating car unlock presentation when substate is in state " << meSubStateState << ".\n",
                CGS_ARTIST_FILE, 2296);
            break;
        }
    }

    // ARTIST 0x824C4F98. Swap the results movie for the licence upgrade, then resume it.
    void InstantResultsState::UpdateLicense()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE,
                   "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_LICENSE == meActiveSubState", CGS_ARTIST_FILE, 2618);
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
        {
            meSubStateState = E_SUBSTATE_RUNNING;
            meRankUpPresentationStage = E_RANKUP_PRESENTATION_WAITING_FOR_CLEANUP_ONE;
            break;
        }

        case E_SUBSTATE_RUNNING:
        {
        switch (meRankUpPresentationStage)
        {
        case E_RANKUP_PRESENTATION_WAITING_FOR_CLEANUP_ONE:
            if (mpcAnimatingComponentName == 0 && mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource))
            {
                mpStateInterface->PlayAptMovie("", 2);
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_WAITING_FOR_CLEANUP_TWO;
            }
            break;
        case E_RANKUP_PRESENTATION_WAITING_FOR_CLEANUP_TWO:
            if (meCurrentMainMovie == KU_RESULTS_MOVIE_RESOURCE)
            {
                mpStateInterface->PlayAptMovie("", 3);
                // DWARF BrnOfflineInstantResults.cpp:2661 `sResourceTuple lResourceTuple`; ARTIST
                // 0x824C5138 builds it on the stack from meCurrentMainMovie.
                CgsGui::sResourceTuple lResourceTuple;
                lResourceTuple.muId   = meCurrentMainMovie;
                lResourceTuple.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
                if (mpGuiCache->EnsureResourceIsUnloaded(lResourceTuple) == true)
                {
                    meCurrentMainMovie = KU_PHOTO_MOVIE_RESOURCE;
                    meRankUpPresentationStage = E_RANKUP_PRESENTATION_LOADING;
                }
            }
            else
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_INITIALISING;
            break;
        case E_RANKUP_PRESENTATION_LOADING:
        {
            // DWARF :2680 `sResourceTuple lResourceTuple` (ARTIST 0x824C5178: {0xDA, APT}).
            CgsGui::sResourceTuple lResourceTuple;
            lResourceTuple.muId   = KU_PHOTO_MOVIE_RESOURCE;
            lResourceTuple.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
            if (mpGuiCache->EnsureResourceIsLoaded(lResourceTuple) == true)
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mUpgradeText.GetName());
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mUpgradeStateAnimator.GetName());
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[meCurrentMainMovie], 3);
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_INITIALISING;
            }
            break;
        }
        case E_RANKUP_PRESENTATION_INITIALISING:
            if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                // DWARF :2706 lbShowPoints, :2708 liRankCount, :2709 liBurnoutLicenseRank, :2722
                // lCommencingRankUpSequence. ARTIST 0x824C5224 sets lbShowPoints to 1 before the rank
                // count is read, then clears it (0x824C5280) when the rank is the burnout rank on either
                // side of the up-rank or the last rank is completed (`cmplwi r11, 1`).
                bool lbShowPoints = true;
                const s32 liRankCount = static_cast<s32>(
                    mpGuiCache->GetWorldDataController()->GetProgressionData()->GetProgressionRankCount());
                const s32 liBurnoutLicenseRank = liRankCount - 1;
                CGS_ASSERT_AT(liBurnoutLicenseRank > 0, "liBurnoutLicenseRank > 0", CGS_ARTIST_FILE, 2710);
                if (liBurnoutLicenseRank == mResults.miPlayerNewRank
                    || liBurnoutLicenseRank == mResults.miPlayerOldRank
                    || mResults.mbCompletedLastRank == true)
                    lbShowPoints = false;
                mLicense.RankUp(3.0f, 0.0f, lbShowPoints);
                GuiEventPostEventRankUpSequenceStart lCommencingRankUpSequence;
                // ARTIST 0x824C52A0: `cmpwi 6 / bgt` then `cmpwi 1 / bge`, else the rank falls to 6.
                lCommencingRankUpSequence.miPlayerNewRank = mResults.miPlayerNewRank > 6 || mResults.miPlayerNewRank < 1
                    ? 6 : mResults.miPlayerNewRank;
                lCommencingRankUpSequence.mbIsOneHundredPercentComplete = mpGuiCache->GetProgressionProfile()->AreGoldCarsUnlocked();
                mpStateInterface->OutputGuiEvent(lCommencingRankUpSequence);
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_RUNNING;
            }
            break;
        case E_RANKUP_PRESENTATION_RUNNING:
            if (HasSubstateTimedOut())
            {
                if (mLicense.IsVisible())
                    mLicense.HideLicense();
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_LEAVING;
            }
            else
            {
                if (!mbStartedUpgradeTransOut && !(mfTimeRemaining > 1.0f))
                {
                    mbStartedUpgradeTransOut = true;
                    const s32 liBurnoutLicenseRank = static_cast<s32>(
                        mpGuiCache->GetWorldDataController()->GetProgressionData()->GetProgressionRankCount()) - 1;
                    CGS_ASSERT_AT(liBurnoutLicenseRank > 0, "liBurnoutLicenseRank > 0", CGS_ARTIST_FILE, 2767);
                    const char* lpacTransition = mResults.mbCompletedLastRank == true ? "upgradeEliteOut"
                        : liBurnoutLicenseRank == mResults.miPlayerNewRank ? "upgradeBurnoutOut" : "upgradeOut";
                    mUpgradeStateAnimator.AddOutputAptViewState("apt_Transition", lpacTransition, false);
                }
                mLicense.Update();
            }
            break;
        case E_RANKUP_PRESENTATION_LEAVING:
            if (!mLicense.IsVisible())
            {
                mLicense.ReleaseResources();
                mpStateInterface->PlayAptMovie("", 3);
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_CLEANING_UP;
            }
            break;
        case E_RANKUP_PRESENTATION_CLEANING_UP:
        {
            // DWARF :2813 `sResourceTuple lResourceTuple` (ARTIST 0x824C541C: {0xDA, APT}).
            CgsGui::sResourceTuple lResourceTuple;
            lResourceTuple.muId   = KU_PHOTO_MOVIE_RESOURCE;
            lResourceTuple.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
            if (mpGuiCache->EnsureResourceIsUnloaded(lResourceTuple) == true)
            {
                meCurrentMainMovie = KU_RESULTS_MOVIE_RESOURCE;
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_RESTORING_STATE;
            }
            break;
        }
        case E_RANKUP_PRESENTATION_RESTORING_STATE:
        {
            // DWARF :2826 `sResourceTuple lResourceTuple` (ARTIST 0x824C5444: {0xD9, APT}).
            CgsGui::sResourceTuple lResourceTuple;
            lResourceTuple.muId   = KU_RESULTS_MOVIE_RESOURCE;
            lResourceTuple.meType = CgsGui::E_GUI_RESOURCETYPE_APT;
            if (mpGuiCache->EnsureResourceIsLoaded(lResourceTuple) == true)
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[meCurrentMainMovie], 3);
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                AppendExpectedScreenComponents();
                meCurrentState = E_RESULTS_STATE_LOADING_COMPONENTS;
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                    *CgsDev::Log::gpDebugPrint << "INSTANT RESULTS DEBUG: " << "UpdateLicense"
                                               << " (meCurrentState = " << meCurrentState << ")\n";
                meRankUpPresentationStage = E_RANKUP_PRESENTATION_DONE;
            }
            break;
        }
        case E_RANKUP_PRESENTATION_DONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;
        default:
            CGS_FAIL_AT("Invalid substate when upgrading license", CGS_ARTIST_FILE, 2857);
            break;
        }
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Should not be updating license when substate is in state " << meSubStateState << "\n",
                CGS_ARTIST_FILE, 2865);
            break;
        }
    }

    // ARTIST0x824C5598. Present the newly unlocked rival, then resume results teardown.
    void InstantResultsState::UpdateShowingRivals()
    {
        CGS_ASSERT_AT(meActiveSubState == E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS,
                   "E_ACTIVE_SUBSTATE_EVENT_RANK_UP_SHOWING_RIVALS == meActiveSubState", CGS_ARTIST_FILE, 2888);
        switch (meSubStateState)
        {
        case E_SUBSTATE_SET_UP_COMPONENTS:
        {
            CGS_ASSERT_AT(meNewRivalsPresentationStage == E_NEW_RIVALS_PRESENTATION_WAITING,
                       "E_NEW_RIVALS_PRESENTATION_WAITING == meNewRivalsPresentationStage", CGS_ARTIST_FILE, 2894);
            mResultsIcon.SetState("Invisible");
            GuiEventPostEventNewRivalSequenceStart lCommencingRivalUnlock;   // DWARF cpp:2907
            mPendingRivalId = mResults.mNewlyUnlockedRivalID;
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2910);
            const BrnResource::VehicleList* lpVehicleList = mpGuiCache->GetWorldDataController()->GetVehicleList();   // DWARF local
            CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList", CGS_ARTIST_FILE, 2912);
            const BrnResource::VehicleListEntry* lpVehicleListEntry = lpVehicleList->GetVehicleData(mPendingRivalId);   // DWARF local
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 2914);
            lCommencingRivalUnlock.mRivalUnlockName = lpVehicleListEntry->mRivalUnlockName;
            lCommencingRivalUnlock.mVoiceOver = lpVehicleListEntry->GetRivalReleasedVoiceOverKey().GetHashKey();
            mpStateInterface->OutputGuiEvent(lCommencingRivalUnlock);
            mUnlockedRivalCarComponent.SetCarInfo(mPendingRivalId, E_GUI_RESOURCEID_APT_COMPONENT_LARGE_RIVAL_CAR_ICON);
            meSubStateState = E_SUBSTATE_RUNNING;
            break;
        }

        case E_SUBSTATE_RUNNING:
        {
        switch (meNewRivalsPresentationStage)
        {
        case E_NEW_RIVALS_PRESENTATION_WAITING:
            if (!mLicense.IsVisible() && mpcAnimatingComponentName == 0)
            {
                mLicense.ReleaseResources();
                mPhotoBoothComponent.ReleaseResources();
                mUnlockedXSCarComponent.ReleaseResources();
                mpStateInterface->PlayAptMovie("", 2);
                if (mLargeIconResource.muId != 0 && mpGuiCache != 0)
                    mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource);
                mfRivalPresentationTimeRemaining = 3.0f;
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_TEXT;
            }
            break;
        case E_NEW_RIVALS_PRESENTATION_INTRO_SET_UP:
            mNewRivalsIcon.SetState(0u);
            mNewRivalDescText.SetLocalisedText("POSTRACE_NEW_RIVALS_INTRO", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_INTRO;
            break;
        case E_NEW_RIVALS_PRESENTATION_INTRO:
        case E_NEW_RIVALS_PRESENTATION_OUTRO_ENDING:
            break;
        case E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_TEXT:
        {
            CGS_ASSERT_STREAM_AT(mPendingRivalId != 0, "Cannot display a rival if we don't know who they are!", CGS_ARTIST_FILE, 2984);
            mNewRivalsIcon.SetState(2u);
            // DWARF :2990 char[13] lacCarId, :2995 KI_MAX_CAR_NAME_LENGTH, :2996 char[32] lacCarName.
            char lacCarId[13];
            CgsIDConvertToString(mPendingRivalId, lacCarId);
            lacCarId[12] = 0;
            const s32 KI_MAX_CAR_NAME_LENGTH = 32;
            char lacCarName[KI_MAX_CAR_NAME_LENGTH];
            CgsCore::SPrintf(lacCarName, KI_MAX_CAR_NAME_LENGTH, "$CAR_CAPS_%s", lacCarId);
            lacCarName[KI_MAX_CAR_NAME_LENGTH - 1] = 0;
            mNewRivalCarText.SetText(lacCarName);
            mNewRivalManuIcon.Set(mpGuiCache->GetWorldDataController()->GetVehicleList(), mPendingRivalId);
            mNewRivalDescText.SetLocalisedText("POSTRACE_NEW_RIVALS_DESCRIPTION_SUBTITLE", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            mPendingRivalId = 0;
            meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_ICON;
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "\n\n\n**********Entering showing rivals stage (done setting up rival reveal)\n\n\n";
            }
            break;
        }
        case E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL_SET_UP_ICON:
            if (mLicense.EnsureResourcesAreUnloaded() && mPhotoBoothComponent.EnsureResourcesAreUnloaded()
                && mUnlockedXSCarComponent.EnsureResourcesAreUnloaded()
                && mUnlockedFreeCarComponent.EnsureResourcesAreUnloaded()
                && mpGuiCache->EnsureResourceIsUnloaded(mLargeIconResource)
                && mUnlockedRivalCarComponent.EnsureResourcesAreLoaded())
            {
                mUnlockedRivalCarComponent.OnLoad();
                mUnlockedRivalCarComponent.ShowCar();
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL;
            }
            break;
        case E_NEW_RIVALS_PRESENTATION_SHOWING_RIVAL:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 3062);
            mfRivalPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (mfRivalPresentationTimeRemaining <= 0.0f)
            {
                mNewRivalsIcon.SetState(3u);
                mfRivalPresentationTimeRemaining = 3.0f;
            }
            break;
        case E_NEW_RIVALS_PRESENTATION_OUTRO_SET_UP:
            mNewRivalsIcon.SetState(4u);
            mNewRivalDescText.SetLocalisedText("POSTRACE_NEW_RIVALS_OUTRO", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
            meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_OUTRO;
            break;
        case E_NEW_RIVALS_PRESENTATION_OUTRO:
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 3090);
            mfRivalPresentationTimeRemaining -= mpGuiCache->GetTimeStep();
            if (mfRivalPresentationTimeRemaining <= 0.0f)
            {
                mNewRivalsIcon.SetState(5u);
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_OUTRO_ENDING;
            }
            break;
        case E_NEW_RIVALS_PRESENTATION_CLEANING_UP:
            if (mUnlockedRivalCarComponent.EnsureResourcesAreUnloaded())
                meNewRivalsPresentationStage = E_NEW_RIVALS_PRESENTATION_DONE;
            break;
        case E_NEW_RIVALS_PRESENTATION_DONE:
            meActiveSubState = GetNextSubstate();
            ResetStateTimer();
            meSubStateState = E_SUBSTATE_SET_UP_COMPONENTS;
            break;
        default:
            CGS_FAIL_STREAM_AT("Unknown rival presentation state (currently in state " << meNewRivalsPresentationStage << " )",
                CGS_ARTIST_FILE, 3126);
            break;
        }
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Should not be updating rival presentation when substate is in state " << meSubStateState << "\n",
                CGS_ARTIST_FILE, 3134);
            break;
        }
    }

    void InstantResultsState::RenderDebug(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        char lacText[1024];
        const CgsDev::RGBA KU_WHITE(255, 255, 255, 255);
        const CgsDev::RGBA KU_GREEN(0, 255, 0, 255);
        const CgsDev::RGBA KU_RED(0, 0, 255, 255);

        CgsCore::SPrintf(lacText, 1024, "OFFLINE RESULTS DEBUGGING");
        lpDisplay->DrawText(lacText, 80.0f, 100.0f, 15.0f, KU_WHITE);

        f32 lfY = 118.0f;
        CgsCore::SPrintf(lacText, 1023, "Current State = %d", static_cast<s32>(meCurrentState));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Win State = %d", static_cast<s32>(meWinState));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Active SubState = %d", static_cast<s32>(meActiveSubState));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "SubState State = %d", static_cast<s32>(meSubStateState));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Photo Presentation Stage = %d", static_cast<s32>(mePhotoPresentationStage));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Rank Up Presentation Stage = %d", static_cast<s32>(meRankUpPresentationStage));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Car Unlock Presentation Stage = %d", static_cast<s32>(meCarUnlockPresentationStage));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "New Rivals Presentation Stage = %d", static_cast<s32>(meNewRivalsPresentationStage));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Free Car Presentation Stage = %d", static_cast<s32>(meFreeCarPresentationStages));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_WHITE);
        lfY += 18.0f;

        CgsCore::SPrintf(lacText, 1023, "License Shown = %d", static_cast<s32>(mbLicenseShown));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_GREEN);
        lfY += 18.0f;
        // The native second print intentionally reads +0x2224 again, not mbWinsIncremented at +0x222C.
        CgsCore::SPrintf(lacText, 1023, "Wins Incremented = %d", static_cast<s32>(mbLicenseShown));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_GREEN);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Started Upgrade Trans Out = %d", static_cast<s32>(mbStartedUpgradeTransOut));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_GREEN);
        lfY += 18.0f;

        CgsCore::SPrintf(lacText, 1023, "Results.Finished Game Mode Type = %d", mResults.meFinishedGameModeType);
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Beaten Rival = %x",
                         static_cast<u32>(mResults.mBeatenRival));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Player Finish Position = %d", static_cast<s32>(mResults.miPlayerFinishPosition));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;

        // CgsArray::GetLength preserves the native assert-then-continue path and its -1 sentinel.
        const s32 liCarsToUnlockCount =
            static_cast<s32>(mResults.maCarsToUnlockFromSpecialEvent.GetLength());
        CgsCore::SPrintf(lacText, 1023, "Results.Cars To Unlock Count = %d", liCarsToUnlockCount);
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;

        CgsCore::SPrintf(lacText, 1023, "Results.Rank Up (Old -> New) = %d (%d -> %d)",
                         static_cast<s32>(mResults.mbHasRankedUp),
                         mResults.miPlayerOldRank, mResults.miPlayerNewRank);
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Cars Revealed = %d", mResults.miCarsRevealed);
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Events Unlocked = %d", mResults.miEventsUnlocked);
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Completed Last Rank = %d", static_cast<s32>(mResults.mbCompletedLastRank));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
        lfY += 18.0f;
        CgsCore::SPrintf(lacText, 1023, "Results.Unlocked Free Car = %d", static_cast<s32>(mResults.mbHasUnlockedFreeCar));
        lpDisplay->DrawText(lacText, 80.0f, lfY, 15.0f, KU_RED);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPHOTOBOOTHCOMPONENT_H
