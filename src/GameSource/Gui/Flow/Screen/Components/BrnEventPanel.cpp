// ===================================================================================
// BrnGui::EventPanel  -- implementation
//   class:BrnGui::EventPanel
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   Construct                   @0x8243A2C0  (DWARF cpp:79)
//   AppendExpectedAptComponents @0x82417B40  (cpp:131)
//   SetEventData                @0x82430D70  (cpp:159)
//   GetStuntRunScore            @0x8242C888  (cpp:~455, private helper)
//   GetRoadRageTakedownScore    @0x8242CCB8  (cpp:~505, private helper)
//   SetCurrentGameMode          @0x82417BE0  (cpp:545)
//   TransitionIn                @0x82417D38  (cpp:602)
//   TransitionOut               @0x82417E98  (cpp:648)
//   SetPlayerRank               @0x82417A10
//   SetModeRanks                @0x82417A70
//   SetModeRankWins             -- inlined by CrashNavPanel::RecEvent @0x82442070
//   ConvertLocalEventDefToProgressionEventDef @0x824B3600
//
// Member access is BY NAME; the guest offsets in the comments are the proof, not the
// mechanism. See the header banner for the full member run.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/Components/BrnEventPanel.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnEventPanel.cpp"
// ConvertLocalEventDefToProgressionEventDef is header-inline in DWARF (BrnEventPanel.h:247): its default arm's
// assert bakes the header's path (ARTIST 0x82066D20) and line 336 (`li r5,0x150` at 0x824B3718).
#define CGS_ARTIST_FILE_BRNEVENTPANEL_H "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnEventPanel.h"
#define CGS_ARTIST_FILE_BRNEVENTPANEL_H2 "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\screen\\components\\BrnEventPanel.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDConvertToString
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // ParameterFormatType
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // VariableEventQueue::AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiWorldDataController.h"                     // BrnGui::WorldDataController
#include "GameSource/Math/BrnMathUtils.h"                                 // BrnMath::RoundWithNumSignificantFigures
#include "SharedClasses/Progression/BrnProgressionData.h"                 // BrnProgression::ProgressionData
#include "SharedClasses/Progression/BrnProgressionRankData.h"             // BrnProgression::ProgressionRankData

#include <cmath>   // std::floor
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // gpDebugPrint / gxMessageFilterFlags
#include "rw/math/fpu/scalar_operation.h"                                 // rw::math::fpu::Round
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\screen\\components\\BrnEventPanel.h".

namespace BrnGui
{
    typedef BrnProgression::RaceEventData       RaceEventData;
    typedef BrnProgression::ProgressionData     ProgressionData;
    typedef BrnProgression::ProgressionRankData ProgressionRankData;

    // ---- static out-of-line definitions ---------------------------------------------
    // IMAGE-CITED: image.bin (file offset == VA - 0x82000000, big-endian). The table at
    // VA 0x82F25180 holds six pointers -- 0x82049480 / 0x8204946C / 0x82049454 / 0x82049440 /
    // 0x82049428 / 0x82049414 -- resolving to the strings below, one per EEventType.
    const char* EventPanel::KAPC_EVENT_FILTER_OPTIONS[EventPanel::E_EVENT_TYPE_COUNT] =
    {
        "$GAMEMODE_RACE",           // E_EVENT_TYPE_RACE
        "$GAMEMODE_ROADRAGE",       // E_EVENT_TYPE_ROAD_RAGE
        "$GAMEMODE_STUNTATTACK",    // E_EVENT_TYPE_STUNT_ATTACK
        "$GAMEMODE_SURVIVAL",       // E_EVENT_TYPE_SURVIVOR
        "$GAMEMODE_BURNINGROUTE",   // E_EVENT_TYPE_BURNING_ROUTE
        "$CN_LEGEND_ALL_ON",        // E_EVENT_TYPE_ALL
    };

    // ---- file-static tables ----------------------------------------------------------
    // The six child text fields' apt clip names. IMAGE-CITED: the table Construct walks lives
    // at VA 0x82F251B0 and its loop bound is the NEXT table (off_82F251C8, the "Star0".."Star3"
    // names), which is what fixes the count at six.
    const char* EventPanel::KAPC_TEXTFIELD_NAMES[6] = {
        "EventName", "EventStart", "GoalTitle", "GoalText", "AdditionalTitle", "AdditionalBody",
    };

    // The mode-logo icon's state-identifier table (X360 off_82F25198, passed as
    // IconComponent::Construct's table argument @0x8243A330). IMAGE-CITED, six entries -- one
    // per BrnProgression::RaceEventData::EModeType, which is exactly how SetEventData indexes
    // it (`lbz r4, 0xEC(event); bl IconComponent::SetState`).
    static const char* const KAPC_MODE_LOGO_STATES[RaceEventData::E_MODE_COUNT] =
    {
        "race",          // E_MODE_RACE
        "roadRage",      // E_MODE_ROAD_RAGE
        "freestyle",     // E_MODE_STUNT_ATTACK
        "markedMan",     // E_MODE_SURVIVOR
        "burningRoute",  // E_MODE_BURNING_ROUTE
        "pursuit",       // E_MODE_PURSUIT
    };

    const char EventPanel::KAC_MODE_LOGO_NAME[13] = "modeLogo_cpt";
    const char EventPanel::KAC_CAR_ICON_NAME[12] = "carIcon_cpt";

    // The apt states the panel pushes on ITSELF (all through IconComponent::SetState) are plain string literals: DWARF
    // lists no variable for them (it prints external-linkage variables only) and ARTIST addresses each pooled
    // literal directly (`addi r4,r11,-0x43c`), where a file-scope array is reached off one symbol anchor.

    // The scratch capacity the console hard-codes (SPrintf is always called with 32 and the
    // buffer's byte 31 is cleared right after).

    // Milliseconds -> seconds, for a challenged-event time score (`fmuls` against
    // flt_820DB5CC @0x824312CC; IMAGE-CITED: image.bin @0xDB5CC == 3A 83 12 6F == 0.001f).

    // BrnMath::RoundWithNumSignificantFigures' second argument on the stunt-attack path
    // (`lfs f2, flt_82001D9C`; IMAGE-CITED: image.bin @0x1D9C == 40 00 00 00 == 2.0f exactly) --
    // the same constant the committed ProgressionManager::GetStuntRunScoreTarget uses.

    // ---------------------------------------------------------------------------------
    // The {1, 437, 12} "give me the player's rank progress" command Construct posts on the
    // state interface's output queue as channel 40, record size 16
    // (`v10 = {1, 0x1B5, 12}; AddEvent(si + 12, v10, 40, 16)` @0x8243A3B0..0x8243A3C8).
    // The answer arrives as the id-438 GuiEventRankProgressResponse that
    // CrashNavPanel::RecEvent already handles (and feeds back through SetPlayerRank /
    // SetModeRanks / SetModeRankWins).
    //
    // ⭐ THIS CLOSES A COMMITTED "FLAG NOT REPRODUCED". BrnCrashNavPanel.cpp's RecEvent banner
    // records the SAME record being posted from the id-64 cache-bind arm (@0x82442008) and left
    // out because "no committed event type carries X360 id 437". The panel posts it itself at
    // Construct time, and the committed BrnCrashNavStats.cpp precedent (GuiEventSetupDone,
    // `GuiEvent<435>(1, 12)` on the same queue and channel) is the shape to model it with.
    // FLAG: 437 is the X360 WIRE id; the DWARF `GuiEvent<N>` template id is not derivable from
    // the call site (see the "GuiEvent<450>; X360 id 455" note in BrnGuiEventTypeDefs.h). The
    // wire id is the self-consistent choice because this tree's own consumers compare against
    // wire ids (CrashNavPanel::RecEvent tests 436 / 438).
    // ---------------------------------------------------------------------------------
    struct GuiEventRankProgressRequest : public CgsGui::GuiEvent<437>
    {
    };
    static const s32 KI_REQUEST_RECORD_SIZE   = 16;

    // The sentinel Construct parks every rank/win slot and the current event id at
    // (`li r11, -1` then nine `stw`s plus the id store).
    static const s32 KI_RANK_UNSET = -1;

// @ 0x8243A2C0 -----------------------------------------------------------------------
    void EventPanel::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName)
    {
        // Base IconComponent construct: no state-identifier table for the panel itself.
        IconComponent::Construct(lpacName, lpStateInterface, 0, lpacParentName);

        // The six text fields, each parented under this panel's own name (the console
        // dispatches each through the field's vtable slot 0). DWARF BrnEventPanel.cpp:87 liEntry.
        s32 liEntry;
        for (liEntry = 0; liEntry < E_TEXTFIELD_COUNT; ++liEntry)
        {
            maTextfields[liEntry].Construct(KAPC_TEXTFIELD_NAMES[liEntry],
                                            lpStateInterface, GetName());
        }

        // The mode logo DOES get a state table (one entry per progression mode); the car icon
        // does not (its states are formatted "CAR_<id>" strings).
        mModeLogo.Construct(KAC_MODE_LOGO_NAME, lpStateInterface, KAPC_MODE_LOGO_STATES, GetName());
        mCarIcon.Construct(KAC_CAR_ICON_NAME, lpStateInterface, 0, GetName());

        // Statement order from the PS3 line table (BrnEventPanel.cpp:97..:111).
        miPlayerRank             = KI_RANK_UNSET;   // stw -1, 0x8B4
        muCurrentEventID         = static_cast<u32>(KI_RANK_UNSET);   // stw -1, 0x8B0
        miCurrentRaceRank        = KI_RANK_UNSET;   // 0x8B8
        miCurrentRoadRageRank    = KI_RANK_UNSET;   // 0x8BC
        miCurrentStuntAttackRank = KI_RANK_UNSET;   // 0x8C0
        miCurrentMarkedManRank   = KI_RANK_UNSET;   // 0x8C4
        miOfflineRaceRankWins    = KI_RANK_UNSET;   // 0x8C8
        miRoadRageRankWins       = KI_RANK_UNSET;   // 0x8CC
        miStuntAttackRankWins    = KI_RANK_UNSET;   // 0x8D0
        miMarkedManRankWins      = KI_RANK_UNSET;   // 0x8D4
        meCurrentGameMode        = E_EVENT_TYPE_COUNT;                // stw 6,  0x8AC

        GuiEventRankProgressRequest lRankRequestEvent;   // DWARF cpp:114
        mpStateInterface->OutputGuiEvent(lRankRequestEvent);

        mbActive = false;   // stb 0, 0x8D8 -- after the post, exactly as the asm orders it
    }

// @ 0x82417B40 -----------------------------------------------------------------------
    void EventPanel::AppendExpectedAptComponents(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        CGS_ASSERT_AT(lpGuiCache != 0,
            "lpGuiCache",
                "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnEventPanel.cpp", 134 /* ARTIST 0x82417B68 */);   // cpp:134


        lpGuiCache->AppendExpectedAptComponent(leFlow, GetNameHash());     // lwz +0x84

        for (s32 liField = 0; liField < E_TEXTFIELD_COUNT; ++liField)      // li r31, 6
        {
            lpGuiCache->AppendExpectedAptComponent(leFlow, maTextfields[liField].GetNameHash());
        }

        // The two icons go through the BY-NAME overload (sub_824F87C0, which hashes the string
        // itself) rather than the by-hash one -- the console passes `addi r5, this, 0x788` /
        // `0x81C`, i.e. the icons' macName addresses, not their cached hashes.
        lpGuiCache->AppendExpectedAptComponent(leFlow, mModeLogo.GetName());
        lpGuiCache->AppendExpectedAptComponent(leFlow, mCarIcon.GetName());
    }

// @ 0x82430D70 -----------------------------------------------------------------------
    void EventPanel::SetEventData(u32 luEventId, const void* lpChallengedScores,
                                  const GuiCache* lpGuiCache, bool lbShowPanel)
    {
        CGS_ASSERT_AT(lpGuiCache != 0, "lpGuiCache", CGS_ARTIST_FILE, 163);   // cpp:163

        // Same event AND no challenged-score override -> nothing changed.
        if (luEventId == muCurrentEventID && lpChallengedScores == 0)
        {
            return;
        }
        muCurrentEventID = luEventId;   // stw 0x8B0

        if (!lbShowPanel)
        {
            if (mbActive)
            {
                SetState("none");
            }
            return;
        }

        if (luEventId == 0)
        {
            // The map has no event highlighted yet -- park on the "searching" artwork.
            if (mbActive)
            {
                SetState("Searching");
            }
            return;
        }

        char lacScratch[KI_SCRATCH_LEN];
        GuiEventUpdateSatNav::SatNavIconInfo lDestinationIconInfo;   // one slot for every arm (r1+0x90 at ARTIST 0x82431028 and 0x82431258)

        CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "EV_%06u", luEventId);
        lacScratch[KI_SCRATCH_LEN - 1] = 0;
        maTextfields[E_TEXTFIELD_EVENT_NAME].SetLocalisedText(lacScratch, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

        CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "ST_%06u", luEventId);
        lacScratch[KI_SCRATCH_LEN - 1] = 0;
        maTextfields[E_TEXTFIELD_EVENT_START].SetLocalisedText(lacScratch, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

        CGS_ASSERT_AT(lpGuiCache->GetWorldDataController() != 0,
                   "lpGuiCache->GetWorldDataController()", CGS_ARTIST_FILE, 211);   // cpp:211
        const WorldDataController* const lpWorldDataController = lpGuiCache->GetWorldDataController();

        const RaceEventData* const lpEventData =
            lpWorldDataController->GetEventInfoFromEventId(luEventId);
        CGS_ASSERT_AT(lpEventData != 0, "lpEventData", CGS_ARTIST_FILE, 216);           // cpp:216

        // The logo artwork is picked straight off the event's mode byte.
        mModeLogo.SetState(static_cast<u32>(lpEventData->GetMode()));

        switch (static_cast<RaceEventData::EModeType>(lpEventData->GetMode()))
        {
        case RaceEventData::E_MODE_RACE:
        {
            // The "get from A to B" mode shows the END LANDMARK's lower-case name as the goal.
            maTextfields[E_TEXTFIELD_GOAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_END", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            const BrnProgression::CheckpointData* const lpEndCheckpoint =
                lpEventData->GetCheckpointData(lpEventData->GetCheckpointCount() - 1);
            CGS_ASSERT_AT(lpEndCheckpoint != 0, "lpEndCheckpoint", CGS_ARTIST_FILE, 229);   // cpp:229

            lpGuiCache->GetLandmarkInfoFromID(lpEndCheckpoint->GetLandmarkId(), &lDestinationIconInfo);

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "LM_LOWER_%llu",
                             lDestinationIconInfo.GetCgsId());
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_GOAL_TEXT].SetLocalisedText(lacScratch, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            maTextfields[E_TEXTFIELD_ADDITIONAL_TITLE].ClearText();
            maTextfields[E_TEXTFIELD_ADDITIONAL_BODY].ClearText();
            break;
        }

        case RaceEventData::E_MODE_SURVIVOR:
        {
            // The "get from A to B" mode shows the END LANDMARK's lower-case name as the goal.
            maTextfields[E_TEXTFIELD_GOAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_END", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            const BrnProgression::CheckpointData* const lpEndCheckpoint =
                lpEventData->GetCheckpointData(lpEventData->GetCheckpointCount() - 1);
            CGS_ASSERT_AT(lpEndCheckpoint != 0, "lpEndCheckpoint", CGS_ARTIST_FILE, 251);   // cpp:251

            lpGuiCache->GetLandmarkInfoFromID(lpEndCheckpoint->GetLandmarkId(), &lDestinationIconInfo);

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "LM_LOWER_%llu",
                             lDestinationIconInfo.GetCgsId());
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_GOAL_TEXT].SetLocalisedText(lacScratch, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            maTextfields[E_TEXTFIELD_ADDITIONAL_TITLE].ClearText();
            maTextfields[E_TEXTFIELD_ADDITIONAL_BODY].ClearText();
            break;
        }

        case RaceEventData::E_MODE_ROAD_RAGE:
        {
            CGS_ASSERT_AT(miCurrentRoadRageRank >= 0, "0 <= miCurrentRoadRageRank", CGS_ARTIST_FILE, 269);   // cpp:269

            maTextfields[E_TEXTFIELD_GOAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_TAKEDOWNS",
                                                                 CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            // The console re-resolves the rank record purely to assert it before asking for the
            // target; the target helper resolves it again for itself.
            const ProgressionRankData* lpRankData =
                lpWorldDataController->GetProgressionData()->GetProgressionRankData(miCurrentRoadRageRank);
            CGS_ASSERT_AT(lpRankData != 0, "lpRankData", CGS_ARTIST_FILE, 276); // cpp:276

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "%d",
                             GetRoadRageTakedownScore(lpWorldDataController));
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_GOAL_TEXT].SetLocalisedText(
                "CV_PANEL_EVENTS_TD_COUNT", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lacScratch, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);

            maTextfields[E_TEXTFIELD_ADDITIONAL_TITLE].ClearText();
            maTextfields[E_TEXTFIELD_ADDITIONAL_BODY].ClearText();
            break;
        }

        case RaceEventData::E_MODE_STUNT_ATTACK:
        {
            CGS_ASSERT_AT(miCurrentStuntAttackRank >= 0, "0 <= miCurrentStuntAttackRank", CGS_ARTIST_FILE, 297); // cpp:297

            maTextfields[E_TEXTFIELD_GOAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_SCORE",
                                                                 CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            // A challenged event carries the score to beat in its record's leading word; without
            // one the panel computes the rank-interpolated target itself.
            const s32 liScore = (lpChallengedScores != 0)
                ? *reinterpret_cast<const s32*>(lpChallengedScores)
                : GetStuntRunScore(lpWorldDataController, lpEventData);

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "%d", liScore);
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_GOAL_TEXT].SetLocalisedText(
                "CV_PANEL_EVENTS_SCORE", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1, lacScratch, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);

            maTextfields[E_TEXTFIELD_ADDITIONAL_TITLE].ClearText();
            maTextfields[E_TEXTFIELD_ADDITIONAL_BODY].ClearText();
            break;
        }

        case RaceEventData::E_MODE_BURNING_ROUTE:
        {
            // The only DETAILED arm: destination + target time + the required car.
            maTextfields[E_TEXTFIELD_GOAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_END",
                                                                  CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            const BrnProgression::CheckpointData* const lpEndCheckpoint =
                lpEventData->GetCheckpointData(lpEventData->GetCheckpointCount() - 1);
            CGS_ASSERT_AT(lpEndCheckpoint != 0, "lpEndCheckpoint", CGS_ARTIST_FILE, 334);   // cpp:334

            lpGuiCache->GetLandmarkInfoFromID(lpEndCheckpoint->GetLandmarkId(), &lDestinationIconInfo);

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "LM_LOWER_%llu",
                             lDestinationIconInfo.GetCgsId());
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_GOAL_TEXT].SetLocalisedText(lacScratch, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            maTextfields[E_TEXTFIELD_ADDITIONAL_TITLE].SetLocalisedText("CN_PANEL_EVENTS_TIME",
                                                                        CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);

            // A challenged time arrives in MILLISECONDS in the record's leading word; the
            // event's own limit is already a float in seconds (`lfs f1, 0x24(event)`).
            const f32 lfTargetTime = (lpChallengedScores != 0)
                ? (static_cast<f32>(*reinterpret_cast<const s32*>(lpChallengedScores)) *
                   0.001f)
                : lpEventData->GetTimeLimitSlow();

            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "%f", lfTargetTime);
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            maTextfields[E_TEXTFIELD_ADDITIONAL_BODY].SetLocalisedText(
                lacScratch, CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS);

            // The car the burning route must be driven in (`ld r3, 0x10(event)`).
            char lacCarName[13];   // DWARF cpp:335
            CgsIDConvertToString(lpEventData->GetSpecialEventCarId(), lacCarName);
            CgsCore::SPrintf(lacScratch, KI_SCRATCH_LEN, "CAR_%s", lacCarName);
            lacScratch[KI_SCRATCH_LEN - 1] = 0;
            mCarIcon.SetState(lacScratch);
            break;
        }

        default:
            // Streamed (ARTIST 0x82431344): the mode, ") for event with id ", the event id, "\n".
            CGS_FAIL_STREAM_AT("Invalid mode type in panel (" << static_cast<RaceEventData::EModeType>(lpEventData->GetMode())
                               << ") for event with id " << luEventId << "\n", CGS_ARTIST_FILE, 373);
            break;
        }

        // Finally re-park the panel on whichever layout this mode uses. BURNING ROUTE is the
        // only "detailed" one (`cmplwi r11, 4` @0x824313C8).
        if (mbActive)
        {
            SetState(lpEventData->GetMode() == RaceEventData::E_MODE_BURNING_ROUTE
                         ? "detailed" : "simple");
        }
    }

// DWARF cpp:378, expanded at every call in ARTIST (0x8242C948, 0x8242CE3C) ------------------
    s32 EventPanel::GetRankThresholdForEvent(s32 liProgressionRank,
                                             BrnGameState::GameStateModuleIO::EGameModeType leGameModeType,
                                             const WorldDataController* lpGuiWorldData) const
    {
        const ProgressionRankData* lpProgressionRankData =
            lpGuiWorldData->GetProgressionData()->GetProgressionRankData(liProgressionRank);

        switch (leGameModeType)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE:
            return lpProgressionRankData->GetNumWinsToRankUpRace();

        case BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE:
            return lpProgressionRankData->GetNumWinsToRankUpRoadRage();

        case BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK:
            return lpProgressionRankData->GetNumWinsToRankUpStunt();

        case BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN:
            return lpProgressionRankData->GetNumWinsToRankUpMarkedMan();

        default:
            break;
        }

        return 0;
    }

// @ 0x8242CCB8 -----------------------------------------------------------------------
    s32 EventPanel::GetRoadRageTakedownScore(const WorldDataController* lpGuiWorldData) const
    {
        const ProgressionData* lpProgressionData = lpGuiWorldData->GetProgressionData();
        CGS_ASSERT_AT(lpProgressionData != 0, "lpProgressionData != NULL", CGS_ARTIST_FILE, 511);   // cpp:511

        const s8 liLastRankForGameMode = static_cast<s8>(lpProgressionData->GetProgressionRankCount() - 1);
        const ProgressionRankData* lpProgressionRankDataLastRank =
            lpProgressionData->GetProgressionRankData(liLastRankForGameMode);
        CGS_ASSERT_AT(lpProgressionRankDataLastRank != 0, "lpProgressionRankDataLastRank", CGS_ARTIST_FILE, 516); // cpp:516

        const s32 liCurrentRank = miCurrentRoadRageRank;

        // Top rank: nothing above to interpolate towards, so that rank's own target IS the answer.
        if (liCurrentRank >= liLastRankForGameMode)
        {
            return lpProgressionRankDataLastRank->GetRoadRageTakedownTarget();
        }

        const ProgressionRankData* lpProgressionRankDataThisRank = lpProgressionData->GetProgressionRankData(liCurrentRank);
        CGS_ASSERT_AT(lpProgressionRankDataThisRank != 0, "lpProgressionRankDataThisRank", CGS_ARTIST_FILE, 526);  // cpp:526

        const ProgressionRankData* lpProgressionRankDataNextRank = lpProgressionData->GetProgressionRankData(liCurrentRank + 1);
        CGS_ASSERT_AT(lpProgressionRankDataNextRank != 0, "lpProgressionRankDataNextRank", CGS_ARTIST_FILE, 529);  // cpp:529

        const f32 lfTotalNumberOfWinsForThisRank = static_cast<f32>(
            GetRankThresholdForEvent(liCurrentRank, BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE, lpGuiWorldData));
        const f32 lfTotalNumberOfWinsForNextRank = static_cast<f32>(
            GetRankThresholdForEvent(liCurrentRank + 1, BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE, lpGuiWorldData));
        const f32 lfCurrentEventWins             = static_cast<f32>(miRoadRageRankWins);
        const f32 lfCurrentRelativeEventRatio =
            (lfCurrentEventWins - lfTotalNumberOfWinsForThisRank) /
            (lfTotalNumberOfWinsForNextRank - lfTotalNumberOfWinsForThisRank);

        const f32 lfThisRoadRageTakedownTarget = static_cast<f32>(lpProgressionRankDataThisRank->GetRoadRageTakedownTarget());
        const f32 lfNextRoadRageTakedownTarget = static_cast<f32>(lpProgressionRankDataNextRank->GetRoadRageTakedownTarget());

        const f32 lfRoadRageFinalTarget = rw::math::fpu::Round<f32>(
            lfCurrentRelativeEventRatio * (lfNextRoadRageTakedownTarget - lfThisRoadRageTakedownTarget) +
            lfThisRoadRageTakedownTarget);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "******************************\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "liCurrentRank: " << liCurrentRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfTotalNumberOfWinsForThisRank: " << lfTotalNumberOfWinsForThisRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfTotalNumberOfWinsForNextRank: " << lfTotalNumberOfWinsForNextRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfCurrentEventWins: " << lfCurrentEventWins << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfThisRoadRageTakedownTarget: " << lfThisRoadRageTakedownTarget << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfNextRoadRageTakedownTarget: " << lfNextRoadRageTakedownTarget << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfRoadRageFinalTarget: " << lfRoadRageFinalTarget << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfRoadRageFinalTarget: " << lfRoadRageFinalTarget << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "******************************\n";

        return static_cast<s32>(lfRoadRageFinalTarget);
    }

// @ 0x8242C888 -----------------------------------------------------------------------
    s32 EventPanel::GetStuntRunScore(const WorldDataController* lpGuiWorldData,
                                     const RaceEventData* lpEventData) const
    {
        const ProgressionData* lpProgressionData = lpGuiWorldData->GetProgressionData();
        CGS_ASSERT_AT(lpProgressionData != 0, "lpProgressionData != NULL", CGS_ARTIST_FILE, 460);   // cpp:460

        const s8  liLastRankForGameMode = static_cast<s8>(lpProgressionData->GetProgressionRankCount() - 1);
        const s32 liCurrentRank         = miCurrentStuntAttackRank;

        // Top rank: the event's own score IS the target. ARTIST passes the player's overall rank here
        // (lwz r4, 0x8b4 at 0x8242C930), not the stunt rank it has just compared (0x8c0).
        if (liCurrentRank >= liLastRankForGameMode)
        {
            return lpEventData->GetRankScore(miPlayerRank);
        }

        const f32 lfTotalNumberOfWinsForThisRank = static_cast<f32>(
            GetRankThresholdForEvent(liCurrentRank, BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK, lpGuiWorldData));
        const f32 lfTotalNumberOfWinsForNextRank = static_cast<f32>(
            GetRankThresholdForEvent(liCurrentRank + 1, BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK, lpGuiWorldData));
        const f32 lfCurrentEventWins             = static_cast<f32>(miStuntAttackRankWins);
        const f32 lfCurrentRelativeEventRatio =
            (lfCurrentEventWins - lfTotalNumberOfWinsForThisRank) /
            (lfTotalNumberOfWinsForNextRank - lfTotalNumberOfWinsForThisRank);

        const f32 lfThisStuntRunScore = static_cast<f32>(lpEventData->GetRankScore(liCurrentRank));
        const f32 lfNextStuntRunScore = static_cast<f32>(lpEventData->GetRankScore(liCurrentRank + 1));

        const f32 lfStuntRunScoreFinalTarget =
            rw::math::fpu::Lerp<f32>(lfThisStuntRunScore, lfNextStuntRunScore, lfCurrentRelativeEventRatio);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "******************************\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "liCurrentRank: " << liCurrentRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfTotalNumberOfWinsForThisRank: " << lfTotalNumberOfWinsForThisRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfTotalNumberOfWinsForNextRank: " << lfTotalNumberOfWinsForNextRank << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfCurrentEventWins: " << lfCurrentEventWins << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfThisStuntRunScore: " << lfThisStuntRunScore << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfNextStuntRunScore: " << lfNextStuntRunScore << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "lfStuntRunScoreFinalTarget: " << lfStuntRunScoreFinalTarget << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "BrnMath::RoundWithNumSignificantFigures( lfStuntRunScoreFinalTarget, 2.0f ): " << BrnMath::RoundWithNumSignificantFigures(lfStuntRunScoreFinalTarget, 2.0f) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "******************************\n";

        return BrnMath::RoundWithNumSignificantFigures(lfStuntRunScoreFinalTarget, 2.0f);
    }

// @ 0x82417BE0 -----------------------------------------------------------------------
    void EventPanel::SetCurrentGameMode(EventPanel::EEventType leGameMode)
    {
        CGS_ASSERT_AT(static_cast<s32>(leGameMode) >= E_EVENT_TYPE_RACE &&
                       static_cast<s32>(leGameMode) < E_EVENT_TYPE_COUNT,
                   "E_EVENT_TYPE_RACE <= leNewMode && E_EVENT_TYPE_COUNT > leNewMode", CGS_ARTIST_FILE, 574); // cpp:574

        if (leGameMode == meCurrentGameMode)
        {
            return;
        }

        const bool lbWasActive = mbActive;   // lbz 0x8D8, read BEFORE the store
        meCurrentGameMode = leGameMode;      // stw 0x8AC

        if (!lbWasActive)
        {
            return;   // hidden panel: latch the mode, animate nothing
        }

        if (muCurrentEventID == 0)
        {
            SetState("none");
            return;
        }

        switch (leGameMode)
        {
        case E_EVENT_TYPE_RACE:
        case E_EVENT_TYPE_ROAD_RAGE:
        case E_EVENT_TYPE_STUNT_ATTACK:
        case E_EVENT_TYPE_SURVIVOR:
        case E_EVENT_TYPE_ALL:
            SetState("simple");
            break;

        case E_EVENT_TYPE_BURNING_ROUTE:
            SetState("detailed");
            break;

        default:
            // ARTIST 0x82417CF0 streams the member (`lwz r30,0x8ac(r30)` after the stream is built), as TransitionIn does.
            CGS_FAIL_STREAM_AT("Unknown type of event currently selected: Type " << meCurrentGameMode << "\n", CGS_ARTIST_FILE, 612);   // cpp:612
            break;
        }
    }

// @ 0x82417D38 -----------------------------------------------------------------------
    void EventPanel::TransitionIn()
    {
        if (muCurrentEventID == 0)
        {
            SetState("transInNone");
        }
        else
        {
            switch (meCurrentGameMode)
            {
            case E_EVENT_TYPE_RACE:
            case E_EVENT_TYPE_ROAD_RAGE:
            case E_EVENT_TYPE_STUNT_ATTACK:
            case E_EVENT_TYPE_SURVIVOR:
            case E_EVENT_TYPE_ALL:
                SetState("transInSimple");
                break;

            case E_EVENT_TYPE_BURNING_ROUTE:
                SetState("transInDetailed");
                break;

            default:
                CGS_FAIL_STREAM_AT("Unknown type of event currently selected: Type " << meCurrentGameMode << "\n", CGS_ARTIST_FILE, 658);   // cpp:658
                break;
            }
        }

        // Every arm -- the assert arm included -- raises the active flag.
        mbActive = true;
    }

// @ 0x82417E98 -----------------------------------------------------------------------
    void EventPanel::TransitionOut()
    {
        if (muCurrentEventID == 0)
        {
            SetState("transOutNone");
        }
        else
        {
            switch (meCurrentGameMode)
            {
            case E_EVENT_TYPE_RACE:
            case E_EVENT_TYPE_ROAD_RAGE:
            case E_EVENT_TYPE_STUNT_ATTACK:
            case E_EVENT_TYPE_SURVIVOR:
            case E_EVENT_TYPE_ALL:
                SetState("transOutSimple");
                break;

            case E_EVENT_TYPE_BURNING_ROUTE:
                SetState("transOutDetailed");
                break;

            default:
                CGS_FAIL_STREAM_AT("Unknown type of event currently selected: Type " << meCurrentGameMode << "\n", CGS_ARTIST_FILE, 704);
                break;
            }
        }

        // Every arm clears BOTH the event id and the active flag (`stw r27, 0x8B0` /
        // `stb r27, 0x8D8` with r27 == 0, repeated in each arm).
        muCurrentEventID = 0;
        mbActive         = false;
    }

// Inlined by CrashNavPanel::RecEvent @0x82442070..0x8244208C ---------------------------
    void EventPanel::SetModeRankWins(s32 liRaceWins, s32 liRoadRageWins,
                                     s32 liStuntAttackWins, s32 liMarkedManWins)
    {
        miOfflineRaceRankWins = liRaceWins;        // +0x8C8
        miRoadRageRankWins    = liRoadRageWins;    // +0x8CC
        miStuntAttackRankWins = liStuntAttackWins; // +0x8D0
        miMarkedManRankWins   = liMarkedManWins;   // +0x8D4
    }

// @ 0x82417A10 -----------------------------------------------------------------------
    void EventPanel::SetPlayerRank(s32 iRank)
    {
        CGS_ASSERT_AT(iRank >= 0,
            "0<=liCurrentRank", CGS_ARTIST_FILE_BRNEVENTPANEL_H2, 258 /* ARTIST 0x82417A3C */);   // @0x82417A4C  h:258

        miPlayerRank = iRank;   // +0x8B4
    }

// @ 0x82417A70 -----------------------------------------------------------------------
    void EventPanel::SetModeRanks(s32 iRaceRank, s32 iRoadRageRank,
                                  s32 iStuntAttackRank, s32 iMarkedManRank)
    {
        CGS_ASSERT_AT(iRaceRank >= 0,
            "0<=liCurrentRaceRank", CGS_ARTIST_FILE_BRNEVENTPANEL_H2, 279 /* ARTIST 0x82417AA8 */);        // @0x82417AB4  h:279
        CGS_ASSERT_AT(iRoadRageRank >= 0,
            "0<=liCurrentRoadRageRank", CGS_ARTIST_FILE_BRNEVENTPANEL_H2, 280 /* ARTIST 0x82417ACC */);    // @0x82417AD8  h:280

        CGS_ASSERT_AT(iStuntAttackRank >= 0,
            "0<=liCurrentStuntAttackRank", CGS_ARTIST_FILE_BRNEVENTPANEL_H2, 281 /* ARTIST 0x82417AF0 */); // @0x82417AFC  h:281

        CGS_ASSERT_AT(iMarkedManRank >= 0,
            "0<=liCurrentMarkedManRank", CGS_ARTIST_FILE_BRNEVENTPANEL_H2, 282 /* ARTIST 0x82417B14 */);   // @0x82417B20  h:282


        miCurrentRaceRank        = iRaceRank;        // +0x8B8
        miCurrentRoadRageRank    = iRoadRageRank;    // +0x8BC
        miCurrentStuntAttackRank = iStuntAttackRank; // +0x8C0
        miCurrentMarkedManRank   = iMarkedManRank;   // +0x8C4
    }

// @ 0x824B3600 -----------------------------------------------------------------------
    BrnProgression::RaceEventData::EModeType
    EventPanel::ConvertLocalEventDefToProgressionEventDef(EventPanel::EEventType lpOurEnum)
    {
        // Map the panel's local event-filter type onto a progression race-event mode. DWARF names the parameter
        // lpOurEnum and the result leReturnEventType (BrnEventPanel.h:310, from the unity CU's dump); ARTIST sets
        // r27 = 6 at entry (0x824B3610), the initial E_MODE_COUNT the default arm returns, and gives
        // E_EVENT_TYPE_ALL its own `li r3,6` arm. The mapping is identity for the five concrete modes.
        BrnProgression::RaceEventData::EModeType leReturnEventType = RaceEventData::E_MODE_COUNT;
        switch (lpOurEnum)
        {
            case E_EVENT_TYPE_RACE:          leReturnEventType = RaceEventData::E_MODE_RACE;          break;   // 0 -> 0
            case E_EVENT_TYPE_ROAD_RAGE:     leReturnEventType = RaceEventData::E_MODE_ROAD_RAGE;     break;   // 1 -> 1
            case E_EVENT_TYPE_STUNT_ATTACK:  leReturnEventType = RaceEventData::E_MODE_STUNT_ATTACK;  break;   // 2 -> 2
            case E_EVENT_TYPE_SURVIVOR:      leReturnEventType = RaceEventData::E_MODE_SURVIVOR;      break;   // 3 -> 3
            case E_EVENT_TYPE_BURNING_ROUTE: leReturnEventType = RaceEventData::E_MODE_BURNING_ROUTE; break;   // 4 -> 4
            case E_EVENT_TYPE_ALL:           leReturnEventType = RaceEventData::E_MODE_COUNT;         break;   // 5 -> 6
            default:
                // ARTIST 0x824B3694..0x824B372C: "Unknown event type " << (int)lpOurEnum << "\n" (DWARF h:321's
                // StrStream; the PS3 line drifts to 336 on the X360).
                CGS_FAIL_STREAM_AT("Unknown event type " << static_cast<s32>(lpOurEnum) << "\n",
                                   CGS_ARTIST_FILE_BRNEVENTPANEL_H, 336 /* ARTIST 0x824B3718 */);
                break;
        }
        return leReturnEventType;
    }

}

#undef CGS_ARTIST_FILE_BRNEVENTPANEL_H2
