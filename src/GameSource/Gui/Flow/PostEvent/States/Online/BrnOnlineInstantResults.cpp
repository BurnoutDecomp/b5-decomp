// ARTIST POST_ON_IR: original typed lifecycle, table, input and leave owner.

#include "GameSource/Gui/Flow/PostEvent/States/Online/BrnOnlineInstantResults.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#include <cstring>
#include "GameSource/Gui/BrnGuiShared.h"
#include "GameSource/Input/GameInputActions.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/PostEvent/States/Online/BrnOnlineInstantResults.cpp"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SnPrintf / SPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface out-queue
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::Event / AddEvent
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                     // CgsNumeric::Random::RandomInt
#include "GameSource/Gui/BrnGuiCache.h"                                   // GuiCache::GetOnlinePlayerInfo / GetRandomNumberGenerator
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventTickerClearMessages / GuiEventTickerCustomMessage
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"  // InGamePlayerStatusData
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
    const CgsGui::sResourceTuple OnlineInstantResultsState::maResourceTuplesToLoad[] =
        { { 226, CgsGui::E_GUI_RESOURCETYPE_APT } };
    const s32 OnlineInstantResultsState::miNumResourcesToLoad = 1;

    const OnlineInstantResultsState::AwardData
        OnlineInstantResultsState::KA_AWARD_OVERALL[OnlineInstantResultsState::KI_NUM_ONLINE_AWARD_TYPES] =
    {
        { 1, 1,
          { "ONLINE_AWARD_WINS_RACE_OVERALL", "ONLINE_AWARD_WINS_RACE_OVERALL_1", "ONLINE_AWARD_WINS_RACE_OVERALL_2",
            "ONLINE_AWARD_WINS_RACE_OVERALL_3", "ONLINE_AWARD_WINS_RACE_OVERALL_4", 0 },
          { "ONLINE_AWARD_WINS_RACE_OVERALL", "ONLINE_AWARD_WINS_RACE_OVERALL_1", "ONLINE_AWARD_WINS_RACE_OVERALL_2",
            "ONLINE_AWARD_WINS_RACE_OVERALL_3", "ONLINE_AWARD_WINS_RACE_OVERALL_4", 0 } },
        { 2, 1,
          { "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL", "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL_1",
            "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL_2", "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL_3", 0, 0 },
          { "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL_SINGLE", "ONLINE_AWARD_MOST_TAKEDOWNS_FOR_OVERALL_SINGLE_1", 0, 0, 0, 0 } },
        { 2, 1,
          { "ONLINE_AWARD_MOST_TAKEDOWNS_AGAINST_OVERALL", "ONLINE_AWARD_MOST_TAKEDOWNS_AGAINST_OVERALL_1",
            "ONLINE_AWARD_MOST_TAKEDOWNS_AGAINST_OVERALL_2", 0, 0, 0 },
          { "ONLINE_AWARD_MOST_TAKEDOWNS_AGAINST_OVERALL_SINGLE", 0, 0, 0, 0, 0 } },
        { 2, 1,
          { "ONLINE_AWARD_MOST_CRASHES_OVERALL", "ONLINE_AWARD_MOST_CRASHES_OVERALL_1", "ONLINE_AWARD_MOST_CRASHES_OVERALL_2",
            "ONLINE_AWARD_MOST_CRASHES_OVERALL_3", 0, 0 },
          { "ONLINE_AWARD_MOST_CRASHES_OVERALL_SINGLE", "ONLINE_AWARD_MOST_CRASHES_OVERALL_SINGLE_1", 0, 0, 0, 0 } },
        { 0, 0,
          { "ONLINE_AWARD_FASTEST_LAP_OVERALL", 0, 0, 0, 0, 0 },
          { "ONLINE_AWARD_FASTEST_LAP_OVERALL", 0, 0, 0, 0, 0 } },
        { 1, 1,
          { "ONLINE_AWARD_SHORTEST_ROUTE_OVERALL", "ONLINE_AWARD_SHORTEST_ROUTE_OVERALL_1", 0, 0, 0, 0 },
          { "ONLINE_AWARD_SHORTEST_ROUTE_OVERALL", "ONLINE_AWARD_SHORTEST_ROUTE_OVERALL_1", 0, 0, 0, 0 } },
        { 1, 1,
          { "ONLINE_AWARD_LONGEST_ROUTE_OVERALL", "ONLINE_AWARD_LONGEST_ROUTE_OVERALL_1", "ONLINE_AWARD_LONGEST_ROUTE_OVERALL_2",
            0, 0, 0 },
          { "ONLINE_AWARD_LONGEST_ROUTE_OVERALL", "ONLINE_AWARD_LONGEST_ROUTE_OVERALL_1", "ONLINE_AWARD_LONGEST_ROUTE_OVERALL_2",
            0, 0, 0 } },
        { 1, 1,
          { "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL", "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_1",
            "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_2", "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_3", 0, 0 },
          { "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL", "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_1",
            "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_2", "ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE_OVERALL_3", 0, 0 } },
        { 1, 1,
          { "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL", "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_1",
            "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_2", "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_3", 0, 0 },
          { "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL", "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_1",
            "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_2", "ONLINE_AWARD_MOST_TIME_IN_LAST_PLACE_OVERALL_3", 0, 0 } },
        { 1, 1,
          { "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL", "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_1",
            "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_2", "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_3", 0, 0 },
          { "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL", "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_1",
            "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_2", "ONLINE_AWARD_MOST_TIME_BOOSTING_OVERALL_3", 0, 0 } },
        { 2, 2,
          { "ONLINE_AWARD_LONGEST_DRIFT_OVERALL", "ONLINE_AWARD_LONGEST_DRIFT_OVERALL_1", "ONLINE_AWARD_LONGEST_DRIFT_OVERALL_2",
            "ONLINE_AWARD_LONGEST_DRIFT_OVERALL_3", "ONLINE_AWARD_LONGEST_DRIFT_OVERALL_4", 0 },
          { "ONLINE_AWARD_LONGEST_DRIFT_OVERALL_SINGLE", 0, 0, 0, 0, 0 } },
    };

    namespace
    {
        // Exact ARTIST XEX tables: evidence/original_data_receipt.json.
        const u32 KAU_TEAM_COLOURS[9] = { 0x00000000u, 0x00FF1000u, 0x000094FFu, 0x00FFFC00u, 0x00FD75FFu, 0x0060E924u, 0x00F47F18u, 0x00973AE1u, 0x001BF9E2u };
        const char* KAPC_TEAM_NAMES[9] =   // 0x82F265B4 (.data)
        { "", "$TEAM_RED", "$TEAM_BLUE", "$TEAM_YELLOW", "$TEAM_PINK", "$TEAM_GREEN", "$TEAM_ORANGE", "$TEAM_PURPLE", "$TEAM_CYAN" };
        const f32 KF_TABLE_HAD_DATA_MIN_DURATION = 0.5f;         // 82001DA0

        bool IsStuntRunResultsMode(s32 liMode)
        {
            // These are the ARTIST switch values, including target-only mode17.
            return liMode == 14 || liMode == 12 || liMode == 17;
        }

        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;
        CGS_STATIC_ASSERT((sizeof(GuiEventStopMode) == 12), "ARTIST GUI322 payload");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventControllerInputPressed) == 8), "ARTIST GUI6 stripped payload");

        // ARTIST writes type/size/offset and leaves the one-byte tag payload untouched.
        struct PostEventTag290 : CgsModule::Event { s32 GetEventType() const { return 290; } };
        struct PostEventTag292 : CgsModule::Event { s32 GetEventType() const { return 292; } };
        struct PostEventTag293 : CgsModule::Event { s32 GetEventType() const { return 293; } };
        struct PostEventTag294 : CgsModule::Event { s32 GetEventType() const { return 294; } };

        typedef BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData OnlinePlayerStatus;
        // (FindOnlinePlayerStatus re-built GuiCache::GetOnlinePlayerInfo(EActiveRaceCarIndex), the
        // DWARF h:775 header-inline scan; the callers use it directly.)










        // The GUI output channel the state's out-queue events go on.

        // The ticker string kinds AddString tags each line with.
        const s32 KI_TICKER_STRING_PARAMETER = 1;
        const s32 KI_TICKER_STRING_ID        = 2;

        // The award id the post event leaves in an unused slot.
        const s32 KI_ONLINE_AWARD_INVALID = -1;

        // An award value of exactly one picks the singular strings.
        const s32 KI_SINGLE_AWARD_VALUE = 1;

        // The number of online player records the GUI cache holds.
        const s32 KI_MAX_ONLINE_PLAYERS = 8;


        // ARTIST 184: {288, 184, 16} + the request; GuiOverlayRequest is 8-aligned (its CgsID),
        // so GuiEventOut seats it at offset 16 in the 304-byte record.
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304), "ARTIST184 wrapper");
    }
    const char* OnlineInstantResultsState::KAPC_ANIMATION_STATES[6] = { "instant", "current", "final", "StuntRun_Instant", "StuntRun_Current", "StuntRun_Current" };
    const char* OnlineInstantResultsState::KAPC_BUTTON_ANIMATION_STATES[4] = { "visible_no_continue", "visible_continue", "visible_all", "invisible" };

    const s32 OnlineInstantResultsState::maiEventToObserve[12] = { 21, 64, 318, 26, 321, 133, 322, 189, 6, 269, 44, 274 };
    const BrnGui::TableCell::TableCellComponentTypes OnlineInstantResultsState::maTableRowComponentTypes[6] = {
            TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD,
            TableCell::E_TABLECELLCOMPONENTTYPES_ICON,
            TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD,
            TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD,
            TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD,
            TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD
        };
    const char* OnlineInstantResultsState::maIconStates[3] = { "Red", "Blue", "Invisible" };
    const char* OnlineInstantResultsState::KAC_POSITION_NAMES[9] = { "EVENT_POSITION_INVALID", "$EVENT_POSITION_FIRST", "$EVENT_POSITION_SECOND", "$EVENT_POSITION_THIRD", "$EVENT_POSITION_FOURTH", "$EVENT_POSITION_FIFTH", "$EVENT_POSITION_SIXTH", "$EVENT_POSITION_SEVENTH", "$EVENT_POSITION_EIGHTH" };
    const char* OnlineInstantResultsState::KAPC_FINISH_STAT_STRINGID[8] = { "$FINISH_STAT_0", "$FINISH_STAT_1", "$FINISH_STAT_2", "$FINISH_STAT_3", "$FINISH_STAT_4", "$FINISH_STAT_5", "$FINISH_STAT_6", "$FINISH_STAT_7" };
    const f32 OnlineInstantResultsState::KF_STANDINGS_UPDATE_TIMEOUT = 2.0f;   // 8205FB74
    const f32 OnlineInstantResultsState::KF_UNORDERED_RESULTS_TIMEOUT = 15.0f;   // 8205EED0


    // Clear the ticker. In the standings-update sub-state, post one looping ticker message per
    // award given: one of the award's interchangeable string ids picked at random (the singular
    // set when the award value is exactly one), then -- as that award's strings require -- the
    // winner's quoted name and the value.
    //
    // DWARF BrnOnlineInstantResults.cpp: the clear-message event is a block of its own (:1560), the
    // sub-state failure streams its state (:1629; ARTIST lays the failing arm out first and returns), and the
    // award locals (:1569..:1574) are a block of their own, a sibling of the clear-message block (they share its
    // stack slots).
    void OnlineInstantResultsState::FillOutTicker()
    {
        {
            GuiEventTickerClearMessages lClearTickerMessagesEvent;
            lClearTickerMessagesEvent.mbForceFadeOut = false;
            lClearTickerMessagesEvent.mbDeleteChallengeMessages = false;
            mpStateInterface->OutputGuiEvent(lClearTickerMessagesEvent);
        }

        if (meCurrentState != E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE)
        {
            // The fire's line is 0x852 (ARTIST 0x82495188).
            CGS_FAIL_STREAM_AT("Ticker not set up for current substate : " << meCurrentState << "\n", CGS_ARTIST_FILE, 2130);
            return;
        }

        {
            GuiEventTickerCustomMessage lTickerMessage;
            s32 liAwardId;
            const s32 KI_VARIABLE_BUFFER_SIZE = 10;
            char lacVariableBuffer[KI_VARIABLE_BUFFER_SIZE];
            s32 liCurrentAward;
            s32 liParamCount;
            for (liCurrentAward = 0; liCurrentAward < mOnlinePostEvent.miNumAwardsGiven; ++liCurrentAward)
            {
                liAwardId = mOnlinePostEvent.maOnlineAwards[liCurrentAward].meOnlineAwardID;
                CGS_ASSERT_AT(liAwardId != BrnGameState::E_ONLINE_AWARD_INVALID, "liAwardId != BrnGameState::E_ONLINE_AWARD_INVALID", CGS_ARTIST_FILE, 2081);

                lTickerMessage.Construct(true, false, true, false);

                if (mOnlinePostEvent.maOnlineAwards[liCurrentAward].miAwardVariable != KI_SINGLE_AWARD_VALUE)
                {
                    const s32 liRandomIndex = mpGuiCache->GetRandomNumberGenerator()->RandomInt(0, KA_AWARD_OVERALL[liAwardId].CountStringsPlural() - 1);
                    lTickerMessage.AddString(KA_AWARD_OVERALL[liAwardId].mapcMultiString[liRandomIndex], KI_TICKER_STRING_ID);
                    liParamCount = KA_AWARD_OVERALL[liAwardId].miMultiParamCount;
                }
                else
                {
                    const s32 liRandomIndex = mpGuiCache->GetRandomNumberGenerator()->RandomInt(0, KA_AWARD_OVERALL[liAwardId].CountStringsSingle() - 1);
                    lTickerMessage.AddString(KA_AWARD_OVERALL[liAwardId].mapcSingleString[liRandomIndex], KI_TICKER_STRING_ID);
                    liParamCount = KA_AWARD_OVERALL[liAwardId].miSingleParamCount;
                }

                if (liParamCount > 0)
                {
                    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 2107);
                    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatusData =
                        mpGuiCache->GetOnlinePlayerInfo(
                            static_cast<EActiveRaceCarIndex>(mOnlinePostEvent.maOnlineAwards[liCurrentAward].mePlayerActiveRaceCarIndex));
                    CGS_ASSERT_AT(lpPlayerStatusData, "lpPlayerStatusData", CGS_ARTIST_FILE, 2109);

                    char lacBuffer[32];
                    CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "''%s''", lpPlayerStatusData->mPlayerName.GetPlayerName());
                    lacBuffer[sizeof(lacBuffer) - 1] = 0;
                    lTickerMessage.AddString(lacBuffer, KI_TICKER_STRING_PARAMETER);
                }

                if (liParamCount > 1)
                {
                    CgsCore::SPrintf(lacVariableBuffer, KI_VARIABLE_BUFFER_SIZE - 1, "%i",
                                     mOnlinePostEvent.maOnlineAwards[liCurrentAward].miAwardVariable);
                    lacVariableBuffer[KI_VARIABLE_BUFFER_SIZE - 1] = 0;
                    lTickerMessage.AddString(lacVariableBuffer, KI_TICKER_STRING_PARAMETER);
                }

                mpStateInterface->OutputGuiEvent(lTickerMessage);
            }
        }
    }

    void OnlineInstantResultsState::RenderDebug(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpInGamePlayerStatusData;
        char lacText[1024];
        char lacStatus[1024];
        s32 liIndex;
        GuiEventOnlinePostEvent::Record* lpPlayer;
        f32 lfY;

        CgsCore::SPrintf(lacText, sizeof(lacText), "HELLO!");
        // ARTIST float constants 0x82004A18, 0x820049E0 and 0x820054CC.
        lpDisplay->DrawText(lacText, 80.0f, 100.0f, 20.0f,
                            rw::RGBA(255, 255, 255, 255));

        lfY = 124.0f; // ARTIST 0x8206062C
        if (mOnlinePostEvent.miNumPlayersInEvent > 0)
        {
            for (liIndex = 0; liIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liIndex)
            {
                lpPlayer = &mOnlinePostEvent.maRecords[liIndex];
                if (lpPlayer->meActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                {
                    lpInGamePlayerStatusData = mpGuiCache->GetOnlinePlayerInfo(
                        static_cast<EActiveRaceCarIndex>(lpPlayer->meActiveRaceCarIndex));
                    if (lpInGamePlayerStatusData != NULL)
                    {
                        // ARTIST 0x824843E4..0x824844AC writes each status into lacStatus.
                        if (lpPlayer->mbHasDisconnected)
                        {
                            CgsCore::StrCpy(lacStatus, sizeof(lacStatus), "DISCONNECTED");
                        }
                        else if (lpPlayer->mbHasTimedOut)
                        {
                            CgsCore::StrCpy(lacStatus, sizeof(lacStatus), "TIMED OUT");
                        }
                        else if (lpPlayer->mFinishingTime.GetFloatVal() > 0.0f)
                        {
                            CgsCore::SPrintf(lacStatus, sizeof(lacStatus), "%.2f",
                                             lpPlayer->mFinishingTime.GetFloatVal());
                        }
                        else
                        {
                            CgsCore::StrCpy(lacStatus, sizeof(lacStatus), "PLAYING");
                        }

                        CgsCore::SPrintf(lacText, sizeof(lacText), "Name=%s %s TABLEPOS=%d",
                                         lpInGamePlayerStatusData->mPlayerName.GetPlayerName(),
                                         lacStatus, lpPlayer->miResultsTablePosition);
                    }
                    else
                    {
                        CgsCore::SPrintf(lacText, sizeof(lacText),
                                         "NO PLAYER INFO FOR ACTIVE RACE CAR %d",
                                         lpPlayer->meActiveRaceCarIndex);
                    }
                    // ARTIST 0x82004A18 and 0x820054CC.
                    lpDisplay->DrawText(lacText, 80.0f, lfY, 20.0f,
                                        rw::RGBA(255, 255, 255, 255));
                }
                lfY += 24.0f; // ARTIST 0x82025D50
            }

            CgsCore::SPrintf(lacText, sizeof(lacText), "%d PLAYERS IN GAME",
                             mOnlinePostEvent.miNumPlayersInEvent);
            lpDisplay->DrawText(lacText, 80.0f, lfY, 20.0f, rw::RGBA(255, 255, 255, 255)); // ARTIST 0x82004A18 and 0x820054CC
            CgsCore::SPrintf(lacText, sizeof(lacText), "STATE=%d", static_cast<s32>(meCurrentState));
            // ARTIST 0x82004A18, 0x82025D50 and 0x820054CC.
            lpDisplay->DrawText(lacText, 80.0f, lfY + 24.0f, 20.0f,
                                rw::RGBA(255, 255, 255, 255));
        }
    }

    // ARTIST82494418. Build every owned component before accepting a cache/load completion.
    void OnlineInstantResultsState::OnEnter()
    {
        s32  liIndex;                    // DWARF cpp:329
        char lacThisRowName[64];         // :349
        char lacThisComponentName[64];   // :350
        s8   liTextFieldCount;           // :351
        s8   liIconCount;                // :352
        u32  luIndex;                    // :386

        mOnlinePostEvent.Clear();
        meCurrentState = E_ONLINE_INSTANT_RESULTS_LOADING_SCREEN;
        mpGuiCache = 0;
        for (liIndex = 0; liIndex < 8; ++liIndex)
            mOnlineFinishingOrder.maeActiveRaceCarIndexForFinishPosition[liIndex] =
                E_ACTIVE_RACE_CAR_INDEX_INVALID;
        mpStateInterface->RegisterForEvents(maiEventToObserve, 12);

        liTextFieldCount = 0;
        liIconCount = 0;
        muNumTextFilesToLoad = 0;

        for (u32 liRow = 0; liRow < 8; ++liRow)   // DWARF :353, unsigned (0x82494600 cmplwi)
        {
            CgsCore::SPrintf(lacThisRowName, 64, "%s_%d", "NameRow", liRow);
            lacThisRowName[63] = 0;

            for (u32 liColumn = 0; liColumn < 6; ++liColumn)   // :357
            {
                CgsCore::SPrintf(lacThisComponentName, 64, "%s_%d", "CellComponent", liColumn);
                lacThisComponentName[63] = 0;

                if (maTableRowComponentTypes[liColumn] == TableCell::E_TABLECELLCOMPONENTTYPES_ICON)
                {
                    CGS_ASSERT_AT(liIconCount < Table::KI_MAX_ROWS_PER_TABLE,
                               "liIconCount < Table::KI_MAX_ROWS_PER_TABLE", CGS_ARTIST_FILE, 429);
                    maIcons[liIconCount].Construct(lacThisComponentName, mpStateInterface, maIconStates, lacThisRowName);
                    maapTableCellComponentPtrs[liRow][liColumn] = &maIcons[liIconCount];
                    ++liIconCount;
                }
                else if (maTableRowComponentTypes[liColumn] == TableCell::E_TABLECELLCOMPONENTTYPES_TEXTFIELD)
                {
                    CGS_ASSERT_AT(liTextFieldCount < 40,
                               "liTextFieldCount < KI_NUM_ONLINE_INSTANT_RESULTS_TEXT_FIELDS", CGS_ARTIST_FILE, 436);
                    maTextFields[liTextFieldCount].Construct(lacThisComponentName, mpStateInterface, lacThisRowName);
                    maapTableCellComponentPtrs[liRow][liColumn] = &maTextFields[liTextFieldCount];
                    ++liTextFieldCount;
                }
            }
        }

        muNumTextFilesToLoad = liTextFieldCount;

        mTableData.Construct();
        for (luIndex = 0; luIndex < 8; ++luIndex)
        {
            char lacText[8];   // DWARF :389
            CgsCore::SPrintf(lacText, 8, "Row_%d", luIndex);
            lacText[7] = 0;

            maTableRowDataSets[luIndex].Clear();
            maTableRowDataSets[luIndex].SetText(0, lacText);
            maTableRowDataSets[luIndex].SetInteger(1, 0);
            maTableRowDataSets[luIndex].SetInteger(2, 1);
            maTableRowDataSets[luIndex].SetInteger(3, 2);
            maTableRowDataSets[luIndex].SetInteger(4, 3);
            maTableRowDataSets[luIndex].SetInteger(5, 4);
            maTableRowDataSets[luIndex].SetInteger(6, 5);
            mTableData.AddRowData(&maTableRowDataSets[luIndex]);
        }

        mTable.Construct("NameRow", mpStateInterface, "Cell", maapTableCellComponentPtrs,
                         maTableRowComponentTypes, 8, 6, 0, 0xFFFFFFFFull);
        mTable.SetWrapped(false);
        mTable.SetEnableShowingAnim(true);
        miItemsLoaded = 0;
        mfUpdateTimer = 0.0f;
        mfTableHadDataDuration = 0.0f;
        meCurrentGameMode = BrnGameState::GameStateModuleIO::E_MODE_NONE;
        mbPlayerCanLeave = false;
        mbAbortDueToDisconnects = false;
        mbLeaveNextUpdate = false;
        mbCachedDisconnectEvent = false;
        for (liIndex = 0; liIndex < 8; ++liIndex)
            mabDirty[liIndex] = false;

        GuiEventTickerClearMessages lClearTickerMessagesEvent;
        lClearTickerMessagesEvent.mbForceFadeOut = true;
        lClearTickerMessagesEvent.mbDeleteChallengeMessages = false;
        mpStateInterface->OutputGuiEvent(lClearTickerMessagesEvent);
        mTitleTextfield.Construct("Title_mc", mpStateInterface, 0);
        mWinnerGamertag.Construct("gamertag_mc", mpStateInterface, 0);
        mCurrentRound.Construct("RoundText", mpStateInterface, 0);
        mRevengeColumnHeading.Construct("RevengeText", mpStateInterface, 0);
        mResultColumnHeading.Construct("TimeText", mpStateInterface, 0);
        mPointsColumnHeading.Construct("PointsText", mpStateInterface, 0);
        mAnimationComponent.Construct("ResultsAnim", mpStateInterface, 0);
        mButtonAnimationComponent.Construct("ButtonAnim", mpStateInterface, 0);
        mGamerTagColourAnimationComponent.Construct("Anim_GamerTag_Colour", mpStateInterface, 0);
        mYourTeamScoreHeading.Construct("YourTeamScoreHeading_mc", mpStateInterface, 0);
        mRivalTeamScoreHeading.Construct("RivalTeamScoreHeading_mc", mpStateInterface, 0);
        mYourTeamScore.Construct("YourTeamScore_mc", mpStateInterface, 0);
        mRivalTeamScore.Construct("RivalTeamScore_mc", mpStateInterface, 0);
        mYourTeamIs.Construct("YourTeamIs_mc", mpStateInterface, 0);
        PostEventTag290 lEnteredOnlinePostEvent;
        mpStateInterface->OutputGuiEvent(lEnteredOnlinePostEvent);
        mbReceivedFinishedModeResults = false;
    }

    // ARTIST82494F30. Keep the original cache write-back and both GUI output routes.
    void OnlineInstantResultsState::OnLeave()
    {
        GuiEventTickerClearMessages lClearTickerMessagesEvent;
        lClearTickerMessagesEvent.mbForceFadeOut = true;
        lClearTickerMessagesEvent.mbDeleteChallengeMessages = false;
        mpStateInterface->OutputGuiEvent(lClearTickerMessagesEvent);
        mpGuiCache->RecEvent(reinterpret_cast<const CgsModule::Event*>(&mOnlineFinishingOrder), 317,
                             static_cast<s32>(sizeof(mOnlineFinishingOrder)));
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, 12);
        mpStateInterface->PlayAptMovie("", 3);
        GuiEventNetworkOutputPlayerTexture lTexture = { GuiEventNetworkOutputPlayerTexture::E_OUTPUT_OFF, -1 };
        mpStateInterface->OutputGuiEvent(lTexture);
        GuiRequestCarControlChangeEvent lChangeEvent;
        lChangeEvent.mbPlayerShouldHaveControl = true;
        mpStateInterface->OutputGuiEvent(lChangeEvent);
        PostEventTag294 lLeft;
        mpStateInterface->OutputGuiEvent(lLeft);
    }

    // ARTIST824A25A0: resource completion then the actual expected-component set.
    void OnlineInstantResultsState::CheckForCompletedLoads()
    {
        // ARTIST 0x824A25B4..0x824A25C4 dispatches the three load states.
        switch (meCurrentState)
        {
        case E_ONLINE_INSTANT_RESULTS_LOADING_STANDINGS:
            if (mpGuiCache && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                ReorderResultsTable();
                if (meCurrentGameMode == 12 && mpGuiCache->miOnlineRoundIndex < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1)
                    SetResultColumnHeading();
                else
                    mResultColumnHeading.SetText("");
                mRevengeColumnHeading.SetText("");
                SetRoundText();
            }
            break;

        case E_ONLINE_INSTANT_RESULTS_LOADING_COMPONENTS:
            if (mpGuiCache && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(0, "", "RaceResult", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                if (IsStuntRunResultsMode(meCurrentGameMode))
                {
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleTextfield.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mWinnerGamertag.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCurrentRound.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mResultColumnHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRevengeColumnHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mPointsColumnHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mYourTeamScoreHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRivalTeamScoreHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mYourTeamScore.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRivalTeamScore.GetName());
                }
                UpdateCurrentScreenDisplay();
                mTable.SetupTable(&mTableData, true, true);
                for (s32 liCell = 0; liCell < 8; ++liCell)
                {
                    mTable.GetSelectable(liCell)->SetActive(false);
                    mTable.GetSelectable(liCell)->SetHighlighted(false);
                    mTable.SetIconState(liCell, 1, 2);
                }
                mTable.Update();
                mTitleTextfield.SetText("$ONLINE_RESULTS_RESULTS_TITLE");
                mPointsColumnHeading.SetText("$POINTS_RESULTS");
                if (meCurrentGameMode != 13)
                    mRevengeColumnHeading.SetLocalisedText("REVENGE_RESULTS", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                else
                    mRevengeColumnHeading.SetText("");
                SetResultColumnHeading();
                PopulateNameAndTimeTableCells(mpGuiCache->GetOnlinePostEventData());
                SetRoundText();
                if (IsStuntRunResultsMode(meCurrentGameMode))
                    UpdateStuntRunColoursAndScores();
                if (mbReceivedFinishedModeResults)
                {
                    meCurrentState = E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE;
                    FillOutTicker();
                }
                else
                    meCurrentState = E_ONLINE_INSTANT_RESULTS_UPDATING;
            }
            break;

        case E_ONLINE_INSTANT_RESULTS_LOADING_SCREEN:
            if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad, 1))
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[226], 3);
                meCurrentState = E_ONLINE_INSTANT_RESULTS_LOADING_COMPONENTS;
            }
            break;

        default:
            break;
        }
    }

    // ARTIST82483C28. An absent table position asserts and returns the original fallback 0.
    s32 OnlineInstantResultsState::GetOnlinePlayerIndexFromTablePosition(s32 liResultsTablePosition)
    {
        for (s32 liIndex = 0; liIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liIndex)
            if (liResultsTablePosition == mOnlinePostEvent.maRecords[liIndex].miResultsTablePosition)
                return liIndex;
        // ARTIST 0x82483C78..0x82483D60 prints the missing table position.
        CGS_FAIL_STREAM_AT("Could not find results for table position " << liResultsTablePosition << "\n", CGS_ARTIST_FILE, 893);
        return 0;
    }

    // DecFIGS h:803/819; ARTIST inlines these addresses at82494B00/8248B428.
    GuiEventOnlinePostEvent::Record* OnlineInstantResultsState::GetOnlinePlayerFromTablePosition(s32 liPosition)
    {
        return &mOnlinePostEvent.maRecords[GetOnlinePlayerIndexFromTablePosition(liPosition)];
    }
    GuiEventOnlinePostEvent::Record* OnlineInstantResultsState::GetOnlinePlayerFromSortedTablePosition(s32 liPosition)
    {
        return &mOnlinePostEvent.maRecords[maiOnlinePlayersIndexFromTablePosition[liPosition]];
    }

    // ARTIST82483D70: old/new table-position changes and newly appended records stay dirty.
    void OnlineInstantResultsState::UpdateDirtyFlags(const GuiEventOnlinePostEvent* lpEvent)
    {
        s32 liPlayer = 0;
        for (; liPlayer < mOnlinePostEvent.miNumPlayersInEvent && liPlayer < lpEvent->miNumPlayersInEvent; ++liPlayer)
            if (mOnlinePostEvent.maRecords[liPlayer].miResultsTablePosition != lpEvent->maRecords[liPlayer].miResultsTablePosition)
                mabDirty[liPlayer] = true;
        for (; liPlayer < lpEvent->miNumPlayersInEvent; ++liPlayer)
            mabDirty[liPlayer] = true;
    }

    // ARTIST82483E10. The last two stunt-run labels intentionally have identical text.
    void OnlineInstantResultsState::UpdateCurrentScreenDisplay()
    {
        if (meCurrentState == E_ONLINE_INSTANT_RESULTS_LOADING_COMPONENTS)
        {
            if (IsStuntRunResultsMode(meCurrentGameMode))
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[3], false);
            else
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[0], false);
            mButtonAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_BUTTON_ANIMATION_STATES[3], false);
        }
        else if (mpGuiCache->miOnlineRoundIndex == mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1)
        {
            if (IsStuntRunResultsMode(meCurrentGameMode))
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[5], false);
            else
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[2], false);
        }
        else
        {
            if (IsStuntRunResultsMode(meCurrentGameMode))
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[4], false);
            else
                mAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[1], false);
        }
    }

    // ARTIST82483FA8. Preserve the target's mode switch, including12/14/17.
    void OnlineInstantResultsState::SetResultColumnHeading()
    {
        switch (meCurrentGameMode)
        {
        case 10: mResultColumnHeading.SetText("$TIME_RESULTS"); break;
        case 11: mResultColumnHeading.SetText("$ONLINE_RESULTS_RR_RESULT_COLUMN_TITLE"); break;
        case 13: mResultColumnHeading.SetText("$ONLINE_RESULTS_BHR_RESULT_COLUMN_TITLE"); break;
        case 12: case 14: case 17:
            mResultColumnHeading.SetText("$ONLINE_RESULTS_STUNT_RUN_RESULT_COLUMN_TITLE"); break;
        default: CGS_FAIL_STREAM_AT("Invalid online game mode of: " << meCurrentGameMode << "\n", CGS_ARTIST_FILE, 1512); break;
        }
    }

    // ARTIST82484118. The visible round number is the original zero-based index plus1.
    void OnlineInstantResultsState::SetRoundText()
    {
        // ARTIST 0x8248413C..0x82484170 lays the standings arms out first.
        const char* lpcSource;
        if (meCurrentState >= E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE)
        {
            if (mpGuiCache->miOnlineRoundIndex == 0)
                lpcSource = "ONLINE_RESULTS_AFTER_ROUND";
            else
                lpcSource = "ONLINE_RESULTS_AFTER_ROUNDS";
        }
        else
        {
            lpcSource = "ONLINE_RESULTS_ROUND_NUMBER";
        }
        char lacRound[64];
        CgsCore::SPrintf(lacRound, 64, "%d", mpGuiCache->miOnlineRoundIndex + 1);
        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "$CURRENT_ROUND" + 1, lpcSource, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
            1, lacRound, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        mCurrentRound.SetText("$CURRENT_ROUND");
    }

    // ARTIST824A29C0/824955A0: only final-standings states receive table/accept inputs.
    void OnlineInstantResultsState::HandleControllerInputPressed(const CgsGui::GuiEventControllerInputPressed* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent, "Invalid event sent to OnlineInstantResultsState::HandleControllerInputPressed", CGS_ARTIST_FILE, 2216);
        // ARTIST 0x824A2A58..0x824A2A60: `addi r11, r11, -6 ; cmplwi r11, 1 ; bgt` -- a switch whose two adjacent
        // cases (FINAL_STANDINGSUPDATE 6, FINAL_STANDINGS 7) share one arm.
        switch (meCurrentState)
        {
        case E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE:
        case E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS:
            HandleControllerInputFinalStandingsSubState(lpEvent);
            break;
        default:
            break;
        }
    }
    // ARTIST 0x824955A0: the jump table (ids 41..51, 0x824955DC) lays the arms out OPTION0 (0x82495608), UP, DOWN,
    // SELECT (0x8249564C / 0x82495674 / 0x8249569C), so the source order is the layout order. DWARF's names:
    // parameter lpControllerEvent, local lSelectedPlayerOptionEvent (cpp:1779 family).
    void OnlineInstantResultsState::HandleControllerInputFinalStandingsSubState(
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_OPTION0:
            if (static_cast<u8>(mTable.GetHighlightedIndex()) < 128)
            {
                GuiEventNetworkSelectedPlayerOption lSelectedPlayerOptionEvent;
                lSelectedPlayerOptionEvent.meOptionSelected = GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_VIEW_GAMERCARD;
                lSelectedPlayerOptionEvent.mSelectedPlayerID = static_cast<s32>(mTable.GetHighlightedId());
                mpStateInterface->OutputGuiEvent(lSelectedPlayerOptionEvent);
            }
            break;
        case E_GAMEINPUTACTIONS_GUI_UP: mTable.HighlightPrevious(); break;
        case E_GAMEINPUTACTIONS_GUI_DOWN: mTable.HighlightNext(); break;
        case E_GAMEINPUTACTIONS_GUI_SELECT:
            if (mbPlayerCanLeave) mbLeaveNextUpdate = true;
            break;
        default: break;
        }
    }

    // ARTIST824844D0: cache a disconnect until the final standings can expose its leave path.
    void OnlineInstantResultsState::HandleDisconnectedEvent(const CgsGui::GuiEventNetworkDisconnected* lpEvent)
    {
        // ARTIST lays the caching arm out first (0x824844F0..0x82484514) and branches over it for the final-standings
        // state: the `!=` test.
        if (meCurrentState != E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS)
        {
            mbCachedDisconnectEvent = true;
            mDisconnectedEvent = *lpEvent;
        }
        else
        {
            mpStateInterface->GetAccessPointers()->GetGuiCache()->SetDoDisconnectPopup(
                reinterpret_cast<const CgsModule::Event*>(lpEvent));
            mbPlayerCanLeave = true;
            mbAbortDueToDisconnects = true;
            mbCachedDisconnectEvent = false;
            mButtonAnimationComponent.AddOutputAptViewState("apt_Transition", KAPC_BUTTON_ANIMATION_STATES[2], false);
        }
    }

    // ARTIST824956D8. The normal and disconnect outcomes retain their original consumers.
    void OnlineInstantResultsState::LeaveScreen()
    {
        if (mbAbortDueToDisconnects)
        {
            // DWARF: lDisconnnectAbortOverlayRequest is declared just above the assert (PS3 cpp:1837/1838).
            GuiOverlayRequest lDisconnnectAbortOverlayRequest;
            CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 2339);
            const s32 liError = mpGuiCache->GetDoDisconnectPopupError();
            if (liError != 0)
            {
                if (liError == 19)
                {
                    lDisconnnectAbortOverlayRequest.Construct("CNLobbyDiscD");
                }
                else
                {
                    lDisconnnectAbortOverlayRequest.Construct("CNLobbyDisc");
                }
                mpGuiCache->SetDoDisconnectPopup(0);
            }
            else
            {
                const bool lbPlayerDisconnected = mpGuiCache->GetOnlinePlayerDisconnected(
                    static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()));
                if (lbPlayerDisconnected)
                    lDisconnnectAbortOverlayRequest.Construct("GMModeDisc");
                else
                    lDisconnnectAbortOverlayRequest.Construct("GMModeNoPlys");
            }
            mpStateInterface->OutputGuiEvent(lDisconnnectAbortOverlayRequest);
            // ARTIST order (0x82495808..0x82495834): fsm id, run target, initial state, flow.
            GuiEventRunFsm lGuiEventRunFsm;
            lGuiEventRunFsm.mFsmId = CgsIDCompress("BRNFBFSM");
            lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_FREEBURN;
            lGuiEventRunFsm.mInitialStateId = CgsIDCompress("PAUSED");
            lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
            mpStateInterface->OutputGuiEvent(lGuiEventRunFsm);
            mpStateInterface->PlayAptMovie("", 3);
        }
        else
        {
            PostEventTag293 lLeftPostEvent;
            mpStateInterface->OutputGuiEvent(lLeftPostEvent);
            GuiEventRunFsm lRun;
            lRun.mInitialStateId = 0;
            if (mpGuiCache->GetGameMode() == -1)
            {
                lRun.mFsmId = CgsIDCompress("BRNFBFSM");
                lRun.meFsmToRun = E_GUI_HUD_FREEBURN;
            }
            else
            {
                lRun.mFsmId = CgsIDCompress("BRNEVENTFSM");
                lRun.meFsmToRun = E_GUI_HUD_EVENT;
            }
            lRun.meFlowToUse = E_GUIFLOW_HUD;
            mpStateInterface->OutputGuiEvent(lRun);
            SendStateEvent("TO_GAME_ROOM");
        }
    }

    // ARTIST824AB808. Process the registered original events, then loading/timer/leave work.
    void OnlineInstantResultsState::Update()
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        s32 liPositionIndex;

        for (liPositionIndex = 0; liPositionIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liPositionIndex)
        {
            CGS_ASSERT_AT(static_cast<s32>(mOnlinePostEvent.maRecords[liPositionIndex].miResultsTablePosition) >= 0,
                       "mOnlinePostEvent.maOnlinePlayers[liPositionIndex].miResultsTablePosition >= 0", CGS_ARTIST_FILE, 541);
            CGS_ASSERT_AT(static_cast<s32>(mOnlinePostEvent.maRecords[liPositionIndex].miResultsTablePosition) < mOnlinePostEvent.miNumPlayersInEvent,
                       "mOnlinePostEvent.maOnlinePlayers[liPositionIndex].miResultsTablePosition < mOnlinePostEvent.miNumPlayersInEvent", CGS_ARTIST_FILE, 542);
        }
        mTable.Update();
        while (lpEvent)
        {
            switch (liEventId)
            {
            case 318:
            {
                const GuiEventOnlinePostEvent* lpOnlinePostEvent =
                    reinterpret_cast<const GuiEventOnlinePostEvent*>(lpEvent);   // DWARF cpp:482
                if (meCurrentState != E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE &&
                    meCurrentState != E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS)
                    PopulateNameAndTimeTableCells(lpOnlinePostEvent);
                break;
            }

            case 26:
            {
                const CgsGui::GuiEventTimeInfo* lpTimeInfo =
                    reinterpret_cast<const CgsGui::GuiEventTimeInfo*>(lpEvent);   // DWARF cpp:500
                if (meCurrentState == E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE ||
                    meCurrentState == E_ONLINE_INSTANT_RESULTS_CURRENT_STANDINGSUPDATE ||
                    meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE)
                    mfUpdateTimer += lpTimeInfo->GetTimeStep();
                break;
            }

            case 64:
            {
                const GuiEventCache* lpGuiEventCache = static_cast<const GuiEventCache*>(lpEvent);   // DWARF cpp:510
                if (!mpGuiCache)
                {
                    mpGuiCache = lpGuiEventCache->mpCachePointer;
                    meCurrentGameMode = static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(
                        mpGuiCache->GetGameMode());
                    CGS_ASSERT_AT(meCurrentGameMode != BrnGameState::GameStateModuleIO::E_MODE_NONE,
                               "meCurrentGameMode != GsmIO::E_MODE_NONE", CGS_ARTIST_FILE, 588);
                    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mAnimationComponent.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mButtonAnimationComponent.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleTextfield.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mWinnerGamertag.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCurrentRound.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mResultColumnHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRevengeColumnHeading.GetName());
                    if (IsStuntRunResultsMode(meCurrentGameMode))
                        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mPointsColumnHeading.GetName());
                    mTable.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
                }
                break;
            }

            case 321:
                if (meCurrentState <= E_ONLINE_INSTANT_RESULTS_LOADING_COMPONENTS)
                {
                    mbReceivedFinishedModeResults = true;
                }
                else
                {
                    meCurrentState = E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE;
                    FillOutTicker();
                }
                break;

            case 133:
            {
                CGS_ASSERT_AT(lpEvent, "lpInviteFailedEvent", CGS_ARTIST_FILE, 634);
                const s32 liFailure = *reinterpret_cast<const s32*>(lpEvent);
                if (liFailure == 1)
                {
                    GuiOverlayRequest lInviteFailedOverlayRequest;   // DWARF cpp:551
                    lInviteFailedOverlayRequest.Construct("CNInvSmGame");
                    mpStateInterface->OutputGuiEvent(lInviteFailedOverlayRequest);
                }
                break;
            }

            case 322:
            {
                const GuiEventStopMode* lpStopMode = static_cast<const GuiEventStopMode*>(lpEvent);
                if (lpStopMode->meStoppedGameModeType < 10 || lpStopMode->meStoppedGameModeType == 15 || lpStopMode->meStoppedGameModeType == 16)
                {
                    mbPlayerCanLeave = true;
                    mbAbortDueToDisconnects = true;
                    mButtonAnimationComponent.Run(KAPC_BUTTON_ANIMATION_STATES[2]);
                    GuiRequestCarControlChangeEvent lChangeEvent;
                    lChangeEvent.mbPlayerShouldHaveControl = false;
                    mpStateInterface->OutputGuiEvent(lChangeEvent);
                }
                else if (lpStopMode->mbAbortDueToDisconnects || lpStopMode->mbIsLastRound)
                {
                    mbPlayerCanLeave = false;
                    mbAbortDueToDisconnects = lpStopMode->mbAbortDueToDisconnects;
                    GuiRequestCarControlChangeEvent lChangeEvent;
                    lChangeEvent.mbPlayerShouldHaveControl = false;
                    mpStateInterface->OutputGuiEvent(lChangeEvent);
                }
                else
                    SendStateEvent("TO_ON_PLAY");
                break;
            }

            case 189:
            {
                CGS_ASSERT_AT(lpEvent, "lpCompleteEvent", CGS_ARTIST_FILE, 695);
                const GuiOverlayCompleteEvent* lpCompleteEvent = static_cast<const GuiOverlayCompleteEvent*>(lpEvent);
                if ((lpCompleteEvent->mOverlayId == CgsIDCompress("GMModeDisc") ||
                     lpCompleteEvent->mOverlayId == CgsIDCompress("GMModeNoPlys") ||
                     lpCompleteEvent->mOverlayId == CgsIDCompress("CNLobbyDiscD") ||
                     lpCompleteEvent->mOverlayId == CgsIDCompress("CNLobbyDisc")) &&
                    lpCompleteEvent->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
                    SendStateEvent("DISCONNECT");
                break;
            }

            case 269:
            {
                const GuiEventNetworkSplashEvent* lpNetworkSplashEvent =
                    reinterpret_cast<const GuiEventNetworkSplashEvent*>(lpEvent);   // DWARF cpp:633
                if (lpNetworkSplashEvent->meSplashState == GuiEventNetworkSplashEvent::E_SPLASH_STATE_STOP)
                {
                    GuiEventNetworkSplashEvent lFinishedSplashEvent;   // DWARF cpp:638
                    lFinishedSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED;
                    mpStateInterface->OutputGuiEvent(lFinishedSplashEvent);
                }
                break;
            }

            case 6:
            {
                // The queue delivers the header-free GuiEventControllerInputPressed record
                // (DWARF h:522: HandleControllerInputPressed takes the event by pointer).
                HandleControllerInputPressed(static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent));
                break;
            }

            case 44:
                HandleDisconnectedEvent(reinterpret_cast<const CgsGui::GuiEventNetworkDisconnected*>(lpEvent));
                break;

            case 21:
                break;

            case 274:
            {
                CGS_ASSERT_AT(lpEvent, "lpPostGameProcessingFinished", CGS_ARTIST_FILE, 750);
                const GuiEventNetworkPostGameProcessingFinished* lpPostGameProcessingFinished =
                    reinterpret_cast<const GuiEventNetworkPostGameProcessingFinished*>(lpEvent);
                mbPlayerCanLeave = true;
                mbAbortDueToDisconnects = !lpPostGameProcessingFinished->mbIsStillInGame;
                mButtonAnimationComponent.Run(KAPC_BUTTON_ANIMATION_STATES[2]);
                break;
            }

            default:
                CGS_FAIL_AT("Unexpected event in OnlineInstantResultsState::Update", CGS_ARTIST_FILE, 765);
                break;
            }
            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
        mpInGuiEventQueue->Clear();
        CheckForCompletedLoads();

        if (meCurrentState == E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE &&
            mfUpdateTimer > KF_STANDINGS_UPDATE_TIMEOUT && mpGuiCache &&
            mOnlinePostEvent.miNumPlayersInEvent > 0)
        {
            if (meCurrentGameMode == 17)
            {
                if (mpGuiCache->miOnlineRoundIndex == mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1)
                    mfUpdateTimer = 16.0f; // ARTIST82004000, deliberately passes the 15-second leg below.
                mButtonAnimationComponent.Run(KAPC_BUTTON_ANIMATION_STATES[2]);
                mbPlayerCanLeave = true;
            }
            else
            {
                UpdateCurrentScreenDisplay();
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleTextfield.GetName());
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mWinnerGamertag.GetName());
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCurrentRound.GetName());
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mResultColumnHeading.GetName());
                mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRevengeColumnHeading.GetName());
                if (IsStuntRunResultsMode(meCurrentGameMode))
                {
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mPointsColumnHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mYourTeamScoreHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRivalTeamScoreHeading.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mYourTeamScore.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mRivalTeamScore.GetName());
                    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mYourTeamIs.GetName());
                }
                mTable.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
                meCurrentState = E_ONLINE_INSTANT_RESULTS_LOADING_STANDINGS;
            }
        }
        if (mfUpdateTimer > KF_UNORDERED_RESULTS_TIMEOUT)
        {
            PostEventTag292 lFinished;
            mpStateInterface->OutputGuiEvent(lFinished);
            mfUpdateTimer = 0.0f;
            meCurrentState = E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS;
        }
        if (mpGuiCache)
        {
            const GuiEventNetworkLobbyPlayerList* lpPlayerList = mpGuiCache->GetLobbyPlayerList();   // DWARF cpp:744
            for (s32 liPlayerIndex = 0; liPlayerIndex < lpPlayerList->miNumberOfPlayers; ++liPlayerIndex)   // :745
            {
                if (lpPlayerList->maPlayerLobbyInfo[liPlayerIndex].meReadyStatus ==
                    BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData::E_READY_STATUS_HOST)
                {
                    mbLeaveNextUpdate = true;
                    break;
                }
            }
        }
        if (mbLeaveNextUpdate && mbPlayerCanLeave)
        {
            if (mbCachedDisconnectEvent)
                HandleDisconnectedEvent(&mDisconnectedEvent);
            LeaveScreen();
            mbLeaveNextUpdate = false;
        }
    }

    // ARTIST82494A68: snapshot/dirty tracking, winner picture, then ordered finished rows.
    void OnlineInstantResultsState::PopulateNameAndTimeTableCells(const GuiEventOnlinePostEvent* lpEvent)
    {
        UpdateDirtyFlags(lpEvent);
        mOnlinePostEvent = *lpEvent;
        if (mTable.HasData() && mpGuiCache)
            mfTableHadDataDuration += mpGuiCache->GetTimeStep();
        else
            mfTableHadDataDuration = 0.0f;

        if (meCurrentState == E_ONLINE_INSTANT_RESULTS_UPDATING && mabDirty[0] == true)
        {
            const GuiEventOnlinePostEvent::Record* lpOnlinePlayer = GetOnlinePlayerFromTablePosition(0);
            CGS_ASSERT_AT(lpOnlinePlayer, "lpOnlinePlayer", CGS_ARTIST_FILE, 990);
            CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 991);
            CGS_ASSERT_AT(lpOnlinePlayer->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "lpOnlinePlayer->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 992);
            CGS_ASSERT_AT(lpOnlinePlayer->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "lpOnlinePlayer->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 993);
            const OnlinePlayerStatus* lpInGamePlayerStatusData = mpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpOnlinePlayer->meActiveRaceCarIndex));
            CGS_ASSERT_AT(lpInGamePlayerStatusData, "lpInGamePlayerStatusData", CGS_ARTIST_FILE, 995);
            GuiEventNetworkOutputPlayerTexture lOutputPlayerTexture =
                { GuiEventNetworkOutputPlayerTexture::E_OUTPUT_WINNER_IMAGE, lpInGamePlayerStatusData->mNetworkPlayerID };
            mpStateInterface->OutputGuiEvent(lOutputPlayerTexture);
        }
        if ((meCurrentState == E_ONLINE_INSTANT_RESULTS_UPDATING ||
             meCurrentState == E_ONLINE_INSTANT_RESULTS_SHOWING) &&
            mfTableHadDataDuration > KF_TABLE_HAD_DATA_MIN_DURATION)
        {
            s32 liFinishedPlayers = 0;
            s32 liUnfinishedPlayers = 0;
            s32 liOnlinePlayerIndex;   // :910
            for (s32 liPlayerIndex = 0; liPlayerIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liPlayerIndex)   // :913
            {
                const GuiEventOnlinePostEvent::Record* lpOnlinePlayer = GetOnlinePlayerFromTablePosition(liPlayerIndex);
                CGS_ASSERT_AT(lpOnlinePlayer, "lpOnlinePlayer", CGS_ARTIST_FILE, 1017);
                // An implicit Time(f32) conversion (DWARF's call list names Time::operator> only): ARTIST 0x82494D1C reloads the
                // temporary from its stack slot (0x50(r1)) instead of taking the constructor's returned `this`.
                if (lpOnlinePlayer->mFinishingTime > 0.0f || lpOnlinePlayer->mbHasDisconnected ||
                    lpOnlinePlayer->mbHasTimedOut || lpOnlinePlayer->mbWasEliminated)
                {
                    ++liFinishedPlayers;
                    CGS_ASSERT_AT(liUnfinishedPlayers == 0, "liUnfinishedPlayers == 0", CGS_ARTIST_FILE, 1026);
                }
                else
                    ++liUnfinishedPlayers;
            }
            CGS_ASSERT_AT(liFinishedPlayers + liUnfinishedPlayers == mOnlinePostEvent.miNumPlayersInEvent,
                       "(liFinishedPlayers + liUnfinishedPlayers) == mOnlinePostEvent.miNumPlayersInEvent", CGS_ARTIST_FILE, 1035);
            // DWARF :936 types liTablePositionIndex int8_t (ARTIST 0x82494E58 / 0x82494E5C `addi ; extsb` after the step); the record pointer
            // :938 is taken only on the dirty arm (0x82494E30 `mulli r11,r28,0x38`), from the first index call (:910).
            for (s8 liTablePositionIndex = 0; liTablePositionIndex < liFinishedPlayers; ++liTablePositionIndex)   // :936
            {
                liOnlinePlayerIndex = GetOnlinePlayerIndexFromTablePosition(liTablePositionIndex);   // :910
                const s32 liPlayerIndex = GetOnlinePlayerIndexFromTablePosition(liTablePositionIndex);   // :913
                if (mabDirty[liPlayerIndex])
                {
                    const GuiEventOnlinePostEvent::Record* lpPostEventOnlinePlayer = &mOnlinePostEvent.maRecords[liOnlinePlayerIndex];   // :938
                    SetAptData(liTablePositionIndex, lpPostEventOnlinePlayer, true, false, false);
                    mabDirty[liPlayerIndex] = false;
                }
            }
            const GuiEventOnlinePostEvent::Record* lpOnlineWinningPlayer = GetOnlinePlayerFromTablePosition(0);
            mWinnerGamertag.SetText(mpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpOnlineWinningPlayer->meActiveRaceCarIndex))->mPlayerName.GetPlayerName());
            if (IsStuntRunResultsMode(meCurrentGameMode))
                UpdateStuntRunColoursAndScores();
            if (liFinishedPlayers == mOnlinePostEvent.miNumPlayersInEvent)
                meCurrentState = E_ONLINE_INSTANT_RESULTS_SHOWING;
        }
    }

    // ARTIST8248A808. r6=this-round, r7=hide repeated team, r8=team results.
    void OnlineInstantResultsState::SetAptData(s32 liTablePositionIndex, const GuiEventOnlinePostEvent::Record* lpPostEventOnlinePlayer,
                                               bool lbResultsForThisRoundOnly, bool lbHideRepeatedTeam,
                                               bool lbTeamResults)
    {
        s32  liRivalryLevel;       // DWARF cpp:1189
        char lacRivalryLevel[8];   // :1190
        char lacPoints[8];         // :1191
        char lacString[64];        // :1192

        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1586);
        CGS_ASSERT_AT(lpPostEventOnlinePlayer, "lpPostEventOnlinePlayer", CGS_ARTIST_FILE, 1588);
        CGS_ASSERT_AT(lpPostEventOnlinePlayer->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "lpPostEventOnlinePlayer->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1589);
        CGS_ASSERT_AT(lpPostEventOnlinePlayer->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "lpPostEventOnlinePlayer->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1590);
        const OnlinePlayerStatus* lpInGamePlayerStatusData = mpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex));
        CGS_ASSERT_AT(lpInGamePlayerStatusData, "lpInGamePlayerStatusData", CGS_ARTIST_FILE, 1593);
        CGS_ASSERT_AT(mTable.HasData() == true, "mTable.HasData() == true", CGS_ARTIST_FILE, 1595);
        mTable.GetSelectable(liTablePositionIndex)->SetActive(true);
        const s32 liTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex));
        if (IsStuntRunResultsMode(meCurrentGameMode))
            mTable.SetColourValue(liTablePositionIndex, 0, KAU_TEAM_COLOURS[liTeam]);
        mTable.SetText(liTablePositionIndex, 0, lpInGamePlayerStatusData->mPlayerName.GetPlayerName());

        if (lpPostEventOnlinePlayer->mbHasDisconnected)
        {
            const CgsUnicode::CgsUtf8* lpcString =   // DWARF cpp:1212
                mpStateInterface->GetLanguageManager()->FindString("EVENT_POSITION_DISCONNECTED");
            mpStateInterface->GetLanguageManager()->AddString(KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, lpcString);
        }
        else if (meCurrentGameMode == 13)
        {
            if (lpPostEventOnlinePlayer->miLandmarksNotVisited == 0)
            {
                const CgsUnicode::CgsUtf8* lpcString =   // DWARF cpp:1223
                    mpStateInterface->GetLanguageManager()->FindString("ONLINE_RESULTS_HOME_RUN");
                mpStateInterface->GetLanguageManager()->AddString(KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, lpcString);
            }
            else
            {
                const char* lpcLandmarkStringID;   // DWARF cpp:1219
                if (lpPostEventOnlinePlayer->miLandmarksVisited == 1)
                {
                    lpcLandmarkStringID = "ONLINE_RESULTS_NUM_LANDMARK";
                }
                else
                {
                    lpcLandmarkStringID = "ONLINE_RESULTS_NUM_LANDMARKS";
                }

                CgsCore::SPrintf(lacString, 64, "%d", lpPostEventOnlinePlayer->miCumulativeLandmarksVisited);
                mpStateInterface->GetLanguageManager()->FormatAndAddText(
                    KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, lpcLandmarkStringID,
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1,
                    lacString, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            }
        }
        else if (meCurrentGameMode == 11 &&
                 mpGuiCache->GetCurrentOnlinePlayerTeam(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex)) == 1)
        {
            const char* lpcEliminationStringID;   // DWARF cpp:1256
            if (lpPostEventOnlinePlayer->miEliminations == 1)
            {
                lpcEliminationStringID = "ONLINE_RESULTS_NUM_ELIMINATION";
            }
            else
            {
                lpcEliminationStringID = "ONLINE_RESULTS_NUM_ELIMINATIONS";
            }

            CgsCore::SPrintf(lacString, 64, "%d", static_cast<s32>(lpPostEventOnlinePlayer->miEliminations));
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, lpcEliminationStringID,
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        else if (IsStuntRunResultsMode(meCurrentGameMode))
        {
            if (lbTeamResults)
            {
                CgsCore::SPrintf(lacString, 64, "%d", static_cast<s32>(mOnlinePostEvent.maHeader[liTeam]));
            }
            else
            {
                CgsCore::SPrintf(lacString, 64, "%d", static_cast<s32>(lpPostEventOnlinePlayer->muValue14));
            }
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, "%1",
                CgsLanguage::LanguageManager::E_FORMAT_TEXT, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        else if (lpPostEventOnlinePlayer->mbWasEliminated)
        {
            CgsCore::SPrintf(lacString, 64, "%f", static_cast<double>(lpPostEventOnlinePlayer->mfDistanceFromFinish));
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, "ONLINE_RESULTS_ELIMINATED",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
        }
        else if (lpPostEventOnlinePlayer->mbHasTimedOut)
        {
            CgsCore::SPrintf(lacString, 64, "%f", static_cast<double>(lpPostEventOnlinePlayer->mfDistanceFromFinish));
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, "ONLINE_RESULTS_DID_NOT_FINISH",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
        }
        else
        {
            CgsCore::SPrintf(lacString, 64, "%f", static_cast<double>(lpPostEventOnlinePlayer->mFinishingTime.GetFloatVal()));
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAPC_FINISH_STAT_STRINGID[liTablePositionIndex] + 1, "%1",
                CgsLanguage::LanguageManager::E_FORMAT_TEXT, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS_HUNDREDTHS);
        }

        if (lbHideRepeatedTeam ||
            (meCurrentState == E_ONLINE_INSTANT_RESULTS_CURRENT_STANDINGSUPDATE && !lbTeamResults) ||
            meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE ||
            meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS)
        {
            mTable.SetText(liTablePositionIndex, 3, "");
        }
        else
        {
            mTable.SetText(liTablePositionIndex, 3, KAPC_FINISH_STAT_STRINGID[liTablePositionIndex]);
        }

        if (lbHideRepeatedTeam || meCurrentGameMode == 13)
        {
            mTable.SetIconState(liTablePositionIndex, 1, 2);
            mTable.SetText(liTablePositionIndex, 2, " ");
        }
        else
        {
            liRivalryLevel = lpInGamePlayerStatusData->mLiveRevengeRelationship.GetCurrentScoreForLocalPlayer();
            if (liRivalryLevel > 0)
            {
                CgsCore::SPrintf(lacRivalryLevel, 8, "%d", liRivalryLevel);
                mTable.SetIconState(liTablePositionIndex, 1, 0);
            }
            else if (liRivalryLevel < 0)
            {
                CgsCore::SPrintf(lacRivalryLevel, 8, "%d", -liRivalryLevel);
                mTable.SetIconState(liTablePositionIndex, 1, 1);
            }
            else
            {
                CgsCore::SPrintf(lacRivalryLevel, 8, " ");
                mTable.SetIconState(liTablePositionIndex, 1, 2);
            }

            lacRivalryLevel[7] = 0;
            mTable.SetText(liTablePositionIndex, 2, lacRivalryLevel);
        }

        if (lbResultsForThisRoundOnly)
        {
            CgsCore::SPrintf(lacPoints, 8, "%d", static_cast<s32>(lpPostEventOnlinePlayer->miPointsFromThisRound));
        }
        else
        {
            CgsCore::SPrintf(lacPoints, 8, "%d", static_cast<s32>(lpPostEventOnlinePlayer->miTotalPoints));
        }
        lacPoints[7] = 0;

        if (lbHideRepeatedTeam ||
            ((meCurrentGameMode == 12 || meCurrentGameMode == 17) && meCurrentState <= E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE))
        {
            mTable.SetText(liTablePositionIndex, 4, "");
        }
        else
        {
            mTable.SetText(liTablePositionIndex, 4, lacPoints);
        }

        if ((!lbHideRepeatedTeam || IsStuntRunResultsMode(meCurrentGameMode)) &&
            meCurrentState >= E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE)
        {
            mTable.SetText(liTablePositionIndex, 5, "");
        }
        else
        {
            mTable.SetText(liTablePositionIndex, 5, KAC_POSITION_NAMES[liTablePositionIndex + 1]);
        }

        if (!lbHideRepeatedTeam && lbTeamResults && meCurrentGameMode == 12 &&
            meCurrentState >= E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE)
        {
            mTable.SetColourValue(liTablePositionIndex, 5, KAU_TEAM_COLOURS[liTeam]);
            mTable.SetText(liTablePositionIndex, 5, KAPC_TEAM_NAMES[liTeam]);
        }
        if (mTable.GetSelectable(liTablePositionIndex)->IsHighlighted())
            mTable.GetSelectable(liTablePositionIndex)->SetHighlighted(false);
    }

    // ARTIST8248AFF8: descending cumulative points; original team repetition/tie rules.
    void OnlineInstantResultsState::ReorderResultsTable()
    {
        GuiEventOnlinePostEvent::Record* lpFirstOnlinePlayer = 0;   // DWARF cpp:1389
        const OnlinePlayerStatus* lpFirstPlayerStatusData = 0;      // :1390

        for (s32 liDriverIndex = 0; liDriverIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liDriverIndex)   // :1396
        {
            maiOnlinePlayersIndexFromTablePosition[liDriverIndex] = liDriverIndex;
        }

        for (s32 liDriverIndex = 0; liDriverIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liDriverIndex)   // :1402
        {
            for (s32 liComparisonDriverIndex = liDriverIndex + 1;   // :1404
                 liComparisonDriverIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liComparisonDriverIndex)
            {
                if (static_cast<s32>(GetOnlinePlayerFromSortedTablePosition(liDriverIndex)->miTotalPoints) <
                    static_cast<s32>(GetOnlinePlayerFromSortedTablePosition(liComparisonDriverIndex)->miTotalPoints))
                {
                    const s32 liTempOnlinePlayersIndex = maiOnlinePlayersIndexFromTablePosition[liDriverIndex];   // :1409
                    maiOnlinePlayersIndexFromTablePosition[liDriverIndex] =
                        maiOnlinePlayersIndexFromTablePosition[liComparisonDriverIndex];
                    maiOnlinePlayersIndexFromTablePosition[liComparisonDriverIndex] = liTempOnlinePlayersIndex;
                }
            }
        }

        if (mpGuiCache)
        {
            mTable.SetupTable(&mTableData, true, true);
            for (s32 liCell = 0; liCell < 8; ++liCell)   // :1419
            {
                mTable.GetSelectable(liCell)->SetActive(false);
                mTable.GetSelectable(liCell)->SetHighlighted(false);
                mTable.SetIconState(liCell, 1, 2);
            }
            mTable.Update();
            if (mOnlinePostEvent.miNumPlayersInEvent > 0)
            {
                if (mpGuiCache->miOnlineRoundIndex == mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1)
                {
                    mTitleTextfield.SetText("$ONLINE_RESULTS_FINAL_STANDINGS_TITLE");
                    if (!IsStuntRunResultsMode(meCurrentGameMode))
                        mButtonAnimationComponent.Run(KAPC_BUTTON_ANIMATION_STATES[0]);
                    meCurrentState = E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE;
                    if (meCurrentGameMode != 13)
                    {
                        mRevengeColumnHeading.SetLocalisedText("REVENGE_RESULTS", CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                        s32  liRivalryLevel;       // DWARF :1443
                        char lacRivalryLevel[8];   // :1444
                        for (s8 liTablePositionIndex = 0;   // :1445
                             liTablePositionIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liTablePositionIndex)
                        {
                            GuiEventOnlinePostEvent::Record* lpPostEventOnlinePlayer =
                                GetOnlinePlayerFromSortedTablePosition(liTablePositionIndex);
                            CGS_ASSERT_AT(lpPostEventOnlinePlayer, "lpPostEventOnlinePlayer", CGS_ARTIST_FILE, 1921);
                            const OnlinePlayerStatus* lpInGamePlayerStatusData =
                                mpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex));
                            CGS_ASSERT_AT(lpInGamePlayerStatusData, "lpInGamePlayerStatusData", CGS_ARTIST_FILE, 1924);

                            liRivalryLevel = lpInGamePlayerStatusData->mLiveRevengeRelationship.GetCurrentScoreForLocalPlayer();
                            if (liRivalryLevel > 0)
                            {
                                CgsCore::SPrintf(lacRivalryLevel, 8, "%d", liRivalryLevel);
                                mTable.SetIconState(liTablePositionIndex, 1, 0);
                            }
                            else if (liRivalryLevel < 0)
                            {
                                CgsCore::SPrintf(lacRivalryLevel, 8, "%d", -liRivalryLevel);
                                mTable.SetIconState(liTablePositionIndex, 1, 1);
                            }
                            else
                            {
                                CgsCore::SPrintf(lacRivalryLevel, 8, " ");
                                mTable.SetIconState(liTablePositionIndex, 1, 2);
                            }

                            lacRivalryLevel[7] = 0;
                            mTable.SetText(liTablePositionIndex, 2, lacRivalryLevel);
                        }
                    }
                }
                else
                {
                    mTitleTextfield.SetText("$ONLINE_RESULTS_CURRENT_STANDINGS_TITLE");
                    meCurrentState = E_ONLINE_INSTANT_RESULTS_CURRENT_STANDINGSUPDATE;
                }
            }
            s32 liPreviousTeam = 0;
            for (s8 liTablePositionIndex = 0;   // DWARF :1486
                 liTablePositionIndex < mOnlinePostEvent.miNumPlayersInEvent; ++liTablePositionIndex)
            {
                GuiEventOnlinePostEvent::Record* lpPostEventOnlinePlayer = GetOnlinePlayerFromSortedTablePosition(liTablePositionIndex);
                if (!lpPostEventOnlinePlayer->mbHasDisconnected && !lpPostEventOnlinePlayer->mbHasTimedOut && lpPostEventOnlinePlayer->mFinishingTime.GetFloatVal() == 0.0f)
                    lpPostEventOnlinePlayer->mbHasTimedOut = true;
                bool lbHideRepeatedTeam = false;
                bool lbTeamResults = false;
                if (meCurrentGameMode == 12)
                {
                    lbTeamResults = true;
                    const s32 liTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex));
                    if (liTeam != liPreviousTeam)
                    {
                        lbHideRepeatedTeam = false;
                        liPreviousTeam = liTeam;
                    }
                    else
                    {
                        lbHideRepeatedTeam = true;
                    }
                }
                SetAptData(liTablePositionIndex, lpPostEventOnlinePlayer, false, lbHideRepeatedTeam, lbTeamResults);
                CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1998);
                const OnlinePlayerStatus* lpInGamePlayerStatusData = mpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpPostEventOnlinePlayer->meActiveRaceCarIndex));
                CGS_ASSERT_AT(lpInGamePlayerStatusData, "lpInGamePlayerStatusData", CGS_ARTIST_FILE, 2001);
                if (liTablePositionIndex == 0)
                {
                    lpFirstOnlinePlayer = lpPostEventOnlinePlayer;
                    lpFirstPlayerStatusData = lpInGamePlayerStatusData;
                }
                else if (liTablePositionIndex == 1 && lpPostEventOnlinePlayer->miTotalPoints == lpFirstOnlinePlayer->miTotalPoints)
                    lpFirstOnlinePlayer = 0;
                mTable.GetSelectable(liTablePositionIndex)->SetHighlightable(true);
                mTable.GetSelectable(liTablePositionIndex)->SetId(static_cast<u64>(static_cast<s64>(lpInGamePlayerStatusData->mNetworkPlayerID)));
            }
            if (lpFirstOnlinePlayer)
            {
                CGS_ASSERT_AT(lpFirstPlayerStatusData, "lpFirstPlayerStatusData", CGS_ARTIST_FILE, 2024);
                mWinnerGamertag.SetText(lpFirstPlayerStatusData->mPlayerName.GetPlayerName());
            }
            else
                mWinnerGamertag.SetText("$ONLINE_RESULTS_TIED");
            if (meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE && mOnlinePostEvent.miNumPlayersInEvent > 0)
                mTable.HighlightIndex(0);
        }
        if (IsStuntRunResultsMode(meCurrentGameMode))
            UpdateStuntRunColoursAndScores();
    }

    // ARTIST8248A2A0. Target team score/colour presentation, including the early score read.
    void OnlineInstantResultsState::UpdateStuntRunColoursAndScores()
    {
        if (!IsStuntRunResultsMode(meCurrentGameMode))
        {
            CGS_FAIL_STREAM_AT("Invalid game mode in call to UpdateStuntRunColoursAndScores", CGS_ARTIST_FILE, 1086);
            return;
        }
        const s32 liScoreCurrent = mpGuiCache->GetCurrentScoreInEvent();
        const s32 liScoreTarget = mpGuiCache->GetTargetScoreInEvent();
        s32 liYourTeamTotal = 0;
        s32 liRivalTeamTotal = 0;
        if (meCurrentState >= E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE)
        {
            mPointsColumnHeading.SetText("$POINTS_RESULTS");
            for (s32 liRow = 0; liRow < mOnlinePostEvent.miNumPlayersInEvent; ++liRow)
            {
                const GuiEventOnlinePostEvent::Record* lpPlayer = GetOnlinePlayerFromSortedTablePosition(liRow);
                CGS_ASSERT_AT(lpPlayer, "lpOnlinePlayer", CGS_ARTIST_FILE, 1109);
                const s32 liTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(static_cast<EActiveRaceCarIndex>(lpPlayer->meActiveRaceCarIndex));
                const s32 liTotal = static_cast<s32>(lpPlayer->miTotalPoints);
                const s32 liLocalTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(
                    static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()));
                if (liTeam == liLocalTeam)
                {
                    if (liTotal > liYourTeamTotal)
                    {
                        liYourTeamTotal = liTotal;
                    }
                }
                else
                {
                    if (liTotal > liRivalTeamTotal)
                    {
                        liRivalTeamTotal = liTotal;
                    }
                }
            }
            mYourTeamScore.SetLocalisedText(liYourTeamTotal, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            mYourTeamScoreHeading.SetText("$RESULTS_YOURTEAM_POINTS_HEADING");
            mRivalTeamScoreHeading.SetText("$RESULTS_RIVALTEAM_POINTS_HEADING");
            mRivalTeamScore.SetLocalisedText(liRivalTeamTotal, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        else if (meCurrentState >= E_ONLINE_INSTANT_RESULTS_UPDATING)
        {
            mPointsColumnHeading.SetText("");
            const s32 liTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(static_cast<EActiveRaceCarIndex>(mOnlinePostEvent.maRecords[GetOnlinePlayerIndexFromTablePosition(0)].meActiveRaceCarIndex));
            mWinnerGamertag.SetColour(KAU_TEAM_COLOURS[liTeam]);
            mYourTeamScore.SetLocalisedText(liScoreCurrent, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            mYourTeamScoreHeading.SetText("$RESULTS_YOURTEAM_POINTS_HEADING");
            mRivalTeamScore.SetLocalisedText(liScoreTarget, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            mRivalTeamScoreHeading.SetText("$RESULTS_RIVALTEAM_POINTS_HEADING");
        }
        const s32 liLocalTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(
            static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()));
        mYourTeamScoreHeading.SetColour(KAU_TEAM_COLOURS[liLocalTeam]);
        mRivalTeamScoreHeading.SetColour(KAU_TEAM_COLOURS[liLocalTeam == 1 ? 2 : 1]);
        if (meCurrentState == E_ONLINE_INSTANT_RESULTS_STANDINGSUPDATE ||
            meCurrentState == E_ONLINE_INSTANT_RESULTS_CURRENT_STANDINGSUPDATE)
        {
            if (liYourTeamTotal == liRivalTeamTotal)
            {
                mYourTeamIs.SetText("$ONLINE_STANDINGS_STUNTRUN_TIED");
            }
            else if (liYourTeamTotal > liRivalTeamTotal)
            {
                mYourTeamIs.SetText("$ONLINE_STANDINGS_STUNTRUN_WINNING");
            }
            else
            {
                mYourTeamIs.SetText("$ONLINE_STANDINGS_STUNTRUN_LOSING");
            }
        }
        else if (meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGSUPDATE ||
                 meCurrentState == E_ONLINE_INSTANT_RESULTS_FINAL_STANDINGS)
        {
            if (liYourTeamTotal == liRivalTeamTotal)
            {
                mYourTeamIs.SetText("$ONLINE_RESULTS_STUNTRUN_TIED");
            }
            else if (liYourTeamTotal > liRivalTeamTotal)
            {
                mYourTeamIs.SetText("$ONLINE_RESULTS_STUNTRUN_WON");
            }
            else
            {
                mYourTeamIs.SetText("$ONLINE_RESULTS_STUNTRUN_LOST");
            }
        }
        mTitleTextfield.SetText("$ONLINE_RESULTS_RESULTS_TITLE");
        SetResultColumnHeading();
        SetRoundText();
    }
}
