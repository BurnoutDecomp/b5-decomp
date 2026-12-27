// ===================================================================================
// BrnGui::GuiNetworkRouteInfo -- the online route-info panel.
//   b5-decomp/src/GameSource/Gui/Flow/Screen/Components/BrnGuiNetworkRouteInfo.cpp
//
// Reconstructed from the console image; the assembly listing of each function
// arbitrates over the decompiler output throughout.
//
// The tables below are the image's static data, read back value for value, except
// K_MAP_DISPLAY_RECT, which the image fills in its dynamic initialiser ({591, 316}).
// The game-mode string table has eight rows in this build (modes 10..17); SetInfo's
// search is bounded by the table's end.
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnGuiNetworkRouteInfo.cpp"
#include "GameSource/Gui/Flow/Screen/Components/BrnGuiNetworkRouteInfo.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStreamBase
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface::GetLanguageManager
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // FormatAndAddText
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameSource/Gui/BrnGuiCache.h"                                   // GuiCache
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"           // GuiEventNetworkGameParams
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"                         // MapTransform
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"                 // KU_LIGHT_TRIGGER_ID_OWNER_TAG

namespace BrnGui
{
    namespace
    {
        namespace GSM = BrnGameState::GameStateModuleIO;

        // The state in-queue concrete type (GuiEventQueue is its pointer-only face).
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // The GUI module's per-frame GuiCache post.
        const s32 KI_GUI_CACHE_EVENT_ID = 64;


        // The ARTIST build's online stunt co-op mode (one past the online-free-burn
        // showtime entry).
        const GSM::EGameModeType KE_MODE_ONLINE_STUNT_COOP = static_cast<GSM::EGameModeType>(17);

        // The zoom-fit aspect base handed to MapTransform::CalculateZoomFactor.
        const f32 KF_MAP_BASE_ASPECT_RATIO = 1.7777778f;

        // The owner name the icon set is parented under.

        // The rounds text's formatter scratch.
        const s32 KI_FORMAT_BUFFER_COUNT  = 3;
        const s32 KI_FORMAT_BUFFER_LENGTH = 64;
    }

    // ---- the per-mode option string table ----------------------------------------------
    struct GameModeToString
    {
        GSM::EGameModeType meGameMode;
        const char*        mpcStringID;
    };

    const s32 KI_NUM_GAME_MODES = 8;

    const GameModeToString KA_GAMEMODE_TO_STRING[KI_NUM_GAME_MODES] =
    {
        { GSM::E_MODE_ONLINE_RACE,             "$ONLINE_GAME_OPTION_MODE_RACE" },
        { GSM::E_MODE_ONLINE_ROAD_RAGE,        "$ONLINE_GAME_OPTION_MODE_ROAD_RAGE" },
        { GSM::E_MODE_ONLINE_FUGITIVE,         "$ONLINE_GAME_OPTION_MODE_STUNT" },
        { GSM::E_MODE_ONLINE_BURNING_HOME_RUN, "$ONLINE_GAME_OPTION_MODE_BURNING_HOME_RUN" },
        { GSM::E_MODE_ONLINE_FREE_BURN,        "$ONLINE_GAME_OPTION_MODE_STUNT_FREE_FOR_ALL" },
        { GSM::E_MODE_ONLINE_FREE_BURN_LOBBY,  "$ONLINE_GAME_OPTION_MODE_FREE_BURN" },
        { GSM::E_MODE_ONLINE_SHOWTIME,         "$ONLINE_GAME_OPTION_MODE_SHOWTIME" },
        { KE_MODE_ONLINE_STUNT_COOP,           "$ONLINE_GAME_OPTION_MODE_STUNT_COOP" },
    };

    // ---- class statics --------------------------------------------------------------------
    const char* GuiNetworkRouteInfo::KPAC_OPTIONS_ANIMATOR_COMPONENT[E_OPTION_COMPONENT_COUNT] =
    {
        "GameOptions_1_anim", "GameOptions_2_anim", "GameOptions_3_anim",
        "GameOptions_4_anim", "GameOptions_5_anim", "GameOptions_6_anim",
        "GameOptions_7_anim", "GameOptions_8_anim", "GameOptions_9_anim",
    };

    const char* GuiNetworkRouteInfo::KPAC_HEADING_COMPONENT[E_OPTION_COMPONENT_COUNT] =
    {
        "Heading1", "Heading2", "Heading3", "Heading4", "Heading5",
        "Heading6", "Heading7", "Heading8", "Heading9",
    };

    const char* GuiNetworkRouteInfo::KPAC_VALUE_COMPONENT[E_OPTION_COMPONENT_COUNT] =
    {
        "Value1", "Value2", "Value3", "Value4", "Value5",
        "Value6", "Value7", "Value8", "Value9",
    };

    const s32 GuiNetworkRouteInfo::KAI_RACE_OPTION_TO_COMPONENT_MAPPING[E_OPTION_COMPONENT_COUNT] =
    {
        0, 3, 2, -1, 1, -1, -1, -1, -1,
    };

    const s32 GuiNetworkRouteInfo::KAI_ROAD_RAGE_OPTION_TO_COMPONENT_MAPPING[E_OPTION_COMPONENT_COUNT] =
    {
        0, 3, 2, 4, 1, -1, -1, -1, -1,
    };

    const s32 GuiNetworkRouteInfo::KAI_BHR_OPTION_TO_COMPONENT_MAPPING[E_OPTION_COMPONENT_COUNT] =
    {
        0, 3, 4, 3, 1, -1, -1, 5, 6,
    };

    const char GuiNetworkRouteInfo::KAC_APT_STATE[10] = "apt_state";

    const char GuiNetworkRouteInfo::KAC_NUM_ROUNDS_STRING_ID[12]           = "$NUM_ROUNDS";
    const char GuiNetworkRouteInfo::KAC_NUM_ROUNDS_FORMAT_STRING_ID[27]    = "ONLINE_ROUTE_CURRENT_ROUND";
    const char GuiNetworkRouteInfo::KAC_NUM_ROUNDS_RR_FORMAT_STRING_ID[30] = "ONLINE_ROUTE_CURRENT_ROUND_RR";

    const char* GuiNetworkRouteInfo::KPAC_HEADING_STRING_IDS[E_OPTION_COMPONENT_COUNT] =
    {
        "$ONLINE_GAME_OPTION_MODE",
        "$ONLINE_GAME_OPTION_TRAFFIC",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS",
        "$ONLINE_GAME_OPTION_RED_TEAM",
        "$ONLINE_GAME_OPTION_ROUNDS",
        "$ONLINE_GAME_OPTION_TRAF_CHK",
        "$ONLINE_GAME_OPTION_BOOST",
        "$ONLINE_GAME_OPTION_CR_LIMIT",
        "$ONLINE_GAME_OPTION_TIME_LIMIT",
    };

    const char* GuiNetworkRouteInfo::KPAC_VEHICLE_CLASS_STRING_IDS[10] =
    {
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_1",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_5",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_4",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_3",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_2",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_6",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_7",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_8",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_9",
        "$ONLINE_GAME_OPTION_VEHICLE_CLASS_10",
    };

    const char* GuiNetworkRouteInfo::KPAC_RED_TEAM_INFINITE_BOOST_STRING_IDS[2] =
    {
        "$ONLINE_GAME_OPTION_INFINITE_BOOST",
        "$ONLINE_GAME_OPTION_NORMAL_BOOST",
    };

    const char* GuiNetworkRouteInfo::KPAC_TRAFFIC_STRING_IDS[2] =
    {
        "$GENERAL_OPTION_ON",
        "$GENERAL_OPTION_OFF",
    };

    const char* GuiNetworkRouteInfo::KPAC_TRAFFIC_CHECKING_STRING_IDS[2] =
    {
        "$GENERAL_OPTION_ON",
        "$GENERAL_OPTION_OFF",
    };

    const char* GuiNetworkRouteInfo::KPAC_BOOST_TYPE_STRING_IDS[6] =
    {
        "$ONLINE_GAME_OPTION_BOOST_B1",
        "$ONLINE_GAME_OPTION_BOOST_B2",
        "$ONLINE_GAME_OPTION_BOOST_B3",
        "$ONLINE_GAME_OPTION_BOOST_B4",
        "$ONLINE_GAME_OPTION_BOOST_B5",
        "$ONLINE_GAME_OPTION_BOOST_I",
    };

    const char* GuiNetworkRouteInfo::KPAC_CRASH_LIMIT_STRING_IDS[6] =
    {
        "$ONLINE_GAME_OPTION_CR_LIMIT_1",
        "$ONLINE_GAME_OPTION_CR_LIMIT_2",
        "$ONLINE_GAME_OPTION_CR_LIMIT_3",
        "$ONLINE_GAME_OPTION_CR_LIMIT_4",
        "$ONLINE_GAME_OPTION_CR_LIMIT_5",
        "$ONLINE_GAME_OPTION_CR_LIMIT_N",
    };

    const char* GuiNetworkRouteInfo::KPAC_TIME_LIMIT_STRING_IDS[3] =
    {
        "$ONLINE_GAME_OPTION_TIME_LIMIT_10",
        "$ONLINE_GAME_OPTION_TIME_LIMIT_20",
        "$ONLINE_GAME_OPTION_TIME_LIMIT_30",
    };

    const char* GuiNetworkRouteInfo::KPAC_STATE_ID[E_STATE_COUNT]  = { "visible", "invisible" };
    const char* GuiNetworkRouteInfo::KPAC_OPTION_STATE_ID[2]       = { "visible", "invisible" };

    const s32 GuiNetworkRouteInfo::KI_NUM_COMPONENTS_TO_LOAD = 11; // ARTIST 0x8204C7A0
    const char GuiNetworkRouteInfo::macCrashNavBoroughName[11] = "Borough_mc";
    const char GuiNetworkRouteInfo::macSatNavIconBaseName[11]  = "SatNavIcon";

    const Vector2 GuiNetworkRouteInfo::K_MAP_DISPLAY_RECT(591.0f, 316.0f);

    // ------------------------------------------------------------ ctor
    // Member construction only (the nine animators and text-field pairs, the map component
    // with its map manager, the county outline).
    // GuiNetworkRouteInfo::GuiNetworkRouteInfo is implicit: DWARF BrnGuiNetworkRouteInfo.h:56 lists no declaration line.

    // ------------------------------------------------------------ Construct
    void GuiNetworkRouteInfo::Construct(const char* lpacName, GuiEventRenderMainMap::EMapType leMapType,
                                        CgsGui::StateInterface* lpStateInterface,
                                        const char* lpacParentName)
    {
        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        for (s32 liComponent = 0; liComponent < E_OPTION_COMPONENT_COUNT; ++liComponent)
        {
            maOptionsAnimator[liComponent].Construct(KPAC_OPTIONS_ANIMATOR_COMPONENT[liComponent],
                                                     lpStateInterface, GetName());
            maHeading[liComponent].Construct(KPAC_HEADING_COMPONENT[liComponent],
                                             lpStateInterface, GetName());
            maValue[liComponent].Construct(KPAC_VALUE_COMPONENT[liComponent],
                                           lpStateInterface, GetName());
            maHeading[liComponent].SetAutoSize(true);
            maValue[liComponent].SetAutoSize(true);
        }

        // DWARF local lMainMapData; both rectangles are built as Vector4 temporaries and copied in
        // (ARTIST 0x82425568..0x824255E8 stores the lanes at sp+0x50/0x60, then vector-copies to the bundle at sp+0x70).
        // The layout rectangles are pooled literals in ARTIST (no named objects): view {0, 0.175, 1, 0.84027779},
        // padding {0.4, 0.18055555, 0.95, 0.7}.
        MainMapComponent::MainMapParameterBundle lMainMapData;
        lMainMapData.mv4ViewRect    = Vector4(0.0f, 0.175f, 1.0f, 0.84027779f);
        lMainMapData.mv4PaddingRect = Vector4(0.4f, 0.18055555f, 0.95f, 0.7f);
        lMainMapData.meMapType      = static_cast<GuiEventRenderMainMap::EMapType>(leMapType);

        mMainMapComponent.Construct(mpStateInterface, &lMainMapData);
        mMainMapComponent.Prepare();
        mMainMapComponent.SetStickMapToScreenEdges(false, false, false, false);

        mpIconManager = 0;
        mv2WorldCenterPoint.SetZero();

        mCrashNavBorough.Construct(macCrashNavBoroughName, mpStateInterface, 0);

        meState               = E_STATE_INVISIBLE;
        mpGuiCache            = 0;
        miNumComponentsLoaded = 0;
        mbReceivedInfo        = false;
        mbShowingMap          = false;

        // DWARF lTriggerID (BrnGuiNetworkRouteInfo.cpp:281): ARTIST's `lis r11, 0x3900` (0x8242563C) is the
        // handle for hull 0, light trigger 0 (LightTriggerId::Set(0, 0) folded).
        BrnTraffic::LightTriggerId lTriggerID;
        lTriggerID.Set(0, 0);
        mEvent.Construct(0, lTriggerID, 0, 0);

        mIconManagerOwnerId = MapIconManager::E_CRASHNAV_MAP_ONLINE;
    }

    // ------------------------------------------------------------ Destruct
    void GuiNetworkRouteInfo::Destruct()
    {
        // meState first, as the DecFIGS PS3 body (0x3C744C) and ARTIST's scheduling (0x824170F0) show.
        meState               = E_STATE_INVISIBLE;
        miNumComponentsLoaded = 0;
        mpGuiCache            = 0;
        mbReceivedInfo        = false;

        if (mpIconManager != 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: GuiNetworkRouteInfo is calling ReleaseResources.\n";
            }
            mpIconManager->ReleaseResources(mpStateInterface, mIconManagerOwnerId);
        }
    }

    // ------------------------------------------------------------ Update
    void GuiNetworkRouteInfo::Update(InputBuffer::GuiEventQueue* lpInGuiEventQueue)
    {
        StateInputQueue* lpInQueue = reinterpret_cast<StateInputQueue*>(lpInGuiEventQueue);
        // Both out-parameters start uninitialised: ARTIST @0x824301C0 passes their stack
        // slots straight to GetFirstEvent with no prior store.
        const CgsModule::Event* lpEvent;
        s32 liSize;

        for (s32 liEventId = lpInQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = lpInQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liEventId == KI_GUI_CACHE_EVENT_ID)
            {
                HandleGuiCacheEvent(lpEvent);
            }
            mMainMapComponent.RecvEvent(lpEvent, liEventId);
        }

        if (miNumComponentsLoaded == KI_NUM_COMPONENTS_TO_LOAD && mbReceivedInfo && mbShowingMap)
        {
            mv2WorldCenterPoint = mMainMapComponent.Update(mv2WorldCenterPoint);
            mCrashNavBorough.SetCurrentBorough(meSelectedCounty);
            UpdateIconManager();

            if (mMainMapComponent.IsZooming())
            {
                mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM, CalculateZoomFactor(), false);
            }
        }
    }

    // ------------------------------------------------------------ HandleGuiCacheEvent
    void GuiNetworkRouteInfo::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);

        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in HandleGuiCacheEvent::Update", CGS_ARTIST_FILE, 414);

        if (mpGuiCache == 0)
        {
            mpGuiCache = lpCacheEvent->mpCachePointer;
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 419);

            mpIconManager = mpGuiCache->GetMapIconManager();
            CGS_ASSERT_AT(mpIconManager != 0, "mpIconManager", CGS_ARTIST_FILE, 422);
        }
    }

    // ------------------------------------------------------------ SetState
    void GuiNetworkRouteInfo::SetState(EState leState)
    {
        switch (leState)
        {
        case E_STATE_VISIBLE:
            meState  = E_STATE_VISIBLE;
            AddOutputAptViewState(KAC_APT_STATE, KPAC_STATE_ID[E_STATE_VISIBLE], false);
            break;

        case E_STATE_INVISIBLE:
            meState  = E_STATE_INVISIBLE;
            AddOutputAptViewState(KAC_APT_STATE, KPAC_STATE_ID[E_STATE_INVISIBLE], false);
            break;

        default:
            CGS_FAIL_AT("Invalid state", CGS_ARTIST_FILE, 455);
            return;
        }
    }

    // ------------------------------------------------------------ SetInfo
    void GuiNetworkRouteInfo::SetInfo(s32 liCurrentRound, const GuiEventNetworkGameParams* lpCreateMatchEvent)
    {
        if (miNumComponentsLoaded != KI_NUM_COMPONENTS_TO_LOAD)
        {
            return;
        }

        CGS_ASSERT_AT(liCurrentRound >= 0, "liCurrentRound >= 0", CGS_ARTIST_FILE, 481);
        CGS_ASSERT_AT(liCurrentRound < static_cast<s32>(GSM::KU_MAX_ONLINE_ROUNDS_IN_MODE),
                   "liCurrentRound < (int32_t) BrnGameState::GameStateModuleIO::KU_MAX_ONLINE_ROUNDS_IN_MODE", CGS_ARTIST_FILE, 482);

        mEvent = lpCreateMatchEvent->maEvents[liCurrentRound];


        s32 liGameModeIndex = 0;
        for (; liGameModeIndex < KI_NUM_GAME_MODES; ++liGameModeIndex)
        {
            if (KA_GAMEMODE_TO_STRING[liGameModeIndex].meGameMode == lpCreateMatchEvent->meGameMode)
            {
                break;
            }
        }
        CGS_ASSERT_AT(liGameModeIndex < KI_NUM_GAME_MODES, "Can't find game mode string", CGS_ARTIST_FILE, 493);

        const s32* lpiMappingTable;

        switch (lpCreateMatchEvent->meGameMode)
        {
        case GSM::E_MODE_ONLINE_RACE:
            lpiMappingTable = KAI_RACE_OPTION_TO_COMPONENT_MAPPING;
            break;

        case GSM::E_MODE_ONLINE_ROAD_RAGE:
        case GSM::E_MODE_ONLINE_FUGITIVE:
        case GSM::E_MODE_ONLINE_FREE_BURN:
        case KE_MODE_ONLINE_STUNT_COOP:
            lpiMappingTable = KAI_ROAD_RAGE_OPTION_TO_COMPONENT_MAPPING;
            break;

        case GSM::E_MODE_ONLINE_BURNING_HOME_RUN:
            lpiMappingTable = KAI_BHR_OPTION_TO_COMPONENT_MAPPING;
            break;

        case GSM::E_MODE_ONLINE_FREE_BURN_LOBBY:
            return;

        default:
            CGS_FAIL_AT("Invalid game mode!\n", CGS_ARTIST_FILE, 532);   // ARTIST 0x82435A24 li r5,0x214
            lpiMappingTable = KAI_RACE_OPTION_TO_COMPONENT_MAPPING;
            break;
        }

        ShowAppropiateOptions(lpiMappingTable);

        // ---- the "round N of M" text ---------------------------------------------------
        char laacFormatBuffer[KI_FORMAT_BUFFER_COUNT][KI_FORMAT_BUFFER_LENGTH];

        if (lpCreateMatchEvent->meGameMode != GSM::E_MODE_ONLINE_ROAD_RAGE ||
            mpGuiCache->GetGameMode() == GSM::E_MODE_ONLINE_ROAD_RAGE)
        {
            CgsCore::SPrintf(laacFormatBuffer[0], KI_FORMAT_BUFFER_LENGTH, "%d", liCurrentRound + 1);
            CgsCore::SPrintf(laacFormatBuffer[1], KI_FORMAT_BUFFER_LENGTH, "%d", lpCreateMatchEvent->miNumRounds);

            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAC_NUM_ROUNDS_STRING_ID + 1, KAC_NUM_ROUNDS_FORMAT_STRING_ID,
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 2,
                laacFormatBuffer[0], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[1], CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        else
        {
            // The road-rage form also carries the following round's number.
            CgsCore::SPrintf(laacFormatBuffer[0], KI_FORMAT_BUFFER_LENGTH, "%d", liCurrentRound + 1);
            CgsCore::SPrintf(laacFormatBuffer[1], KI_FORMAT_BUFFER_LENGTH, "%d", liCurrentRound + 2);
            CgsCore::SPrintf(laacFormatBuffer[2], KI_FORMAT_BUFFER_LENGTH, "%d", lpCreateMatchEvent->miNumRounds);

            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                KAC_NUM_ROUNDS_STRING_ID + 1, KAC_NUM_ROUNDS_RR_FORMAT_STRING_ID,
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 3,
                laacFormatBuffer[0], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[1], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[2], CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }

        // ---- the option rows -------------------------------------------------------------
        SetOptionText(E_OPTION_COMPONENT_VEHICLE_CLASS, lpiMappingTable,
                      KPAC_VEHICLE_CLASS_STRING_IDS[lpCreateMatchEvent->miVehicleClass]);

        SetOptionText(E_OPTION_COMPONENT_BOOST_TYPE, lpiMappingTable,
                      KPAC_BOOST_TYPE_STRING_IDS[lpCreateMatchEvent->meBoostType]);

        if (lpCreateMatchEvent->meGameMode == GSM::E_MODE_ONLINE_BURNING_HOME_RUN || lpCreateMatchEvent->meGameMode == GSM::E_MODE_ONLINE_ROAD_RAGE)
        {
            if (lpCreateMatchEvent->mbInfiniteBoost)
            {
                SetOptionText(E_OPTION_COMPONENT_INFINITE_BOOST, lpiMappingTable,
                              KPAC_RED_TEAM_INFINITE_BOOST_STRING_IDS[0]);
            }
            else
            {
                SetOptionText(E_OPTION_COMPONENT_INFINITE_BOOST, lpiMappingTable,
                              KPAC_RED_TEAM_INFINITE_BOOST_STRING_IDS[1]);
            }
        }

        if (lpCreateMatchEvent->mbTrafficOn)
        {
            SetOptionText(E_OPTION_COMPONENT_TRAFFIC, lpiMappingTable, KPAC_TRAFFIC_STRING_IDS[0]);
        }
        else
        {
            SetOptionText(E_OPTION_COMPONENT_TRAFFIC, lpiMappingTable, KPAC_TRAFFIC_STRING_IDS[1]);
        }

        // The console reads mbTrafficCheckingOn here but selects the "off" string either way.
        if (lpCreateMatchEvent->mbTrafficCheckingOn)
        {
            SetOptionText(E_OPTION_COMPONENT_TRAFFIC_CHECKING, lpiMappingTable, KPAC_TRAFFIC_CHECKING_STRING_IDS[1]);
        }
        else
        {
            SetOptionText(E_OPTION_COMPONENT_TRAFFIC_CHECKING, lpiMappingTable, KPAC_TRAFFIC_CHECKING_STRING_IDS[1]);
        }

        if (lpCreateMatchEvent->meGameMode == GSM::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            SetOptionText(E_OPTION_COMPONENT_CRASH_LIMIT, lpiMappingTable,
                          KPAC_CRASH_LIMIT_STRING_IDS[lpCreateMatchEvent->miNumRunnerCrashes - 1]);
        }

        if (lpCreateMatchEvent->meGameMode == GSM::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            SetOptionText(E_OPTION_COMPONENT_TIME_LIMIT, lpiMappingTable,
                          KPAC_TIME_LIMIT_STRING_IDS[lpCreateMatchEvent->miTimeLimit]);
        }

        SetOptionText(E_OPTION_COMPONENT_GAMEMODE, lpiMappingTable, KA_GAMEMODE_TO_STRING[liGameModeIndex].mpcStringID);
        SetOptionText(E_OPTION_COMPONENT_NUM_ROUNDS, lpiMappingTable, KAC_NUM_ROUNDS_STRING_ID);

        mbReceivedInfo = true;

        // ---- the route map: only for a real event with a start junction ------------------
        if (mpGuiCache != 0 &&
            !GSM::IsOnlineFreeBurnLobby(static_cast<GSM::EGameModeType>(lpCreateMatchEvent->meGameMode)) &&
            mEvent.GetTrafficLightTriggerId().IsValid())
        {
            mbShowingMap = true;
            meSelectedCounty = static_cast<BrnWorld::ECounty>(
                mpGuiCache->GetEventStartInfoFromLightTriggerID(mEvent.GetTrafficLightTriggerId())->GetCounty());
            SetupMap();
        }
        else
        {
            mbShowingMap = false;
        }
    }

    // ------------------------------------------------------------ SetOptionText
    void GuiNetworkRouteInfo::SetOptionText(EOptionComponent leOption, const s32* lpiMappingTable,
                                            const char* lpacText)
    {
        if (lpiMappingTable[leOption] > -1)
        {
            maHeading[lpiMappingTable[leOption]].SetText(KPAC_HEADING_STRING_IDS[leOption]);
            maValue[lpiMappingTable[leOption]].SetText(lpacText);
        }
    }

    // ------------------------------------------------------------ AppendExpectedAptComponent
    void GuiNetworkRouteInfo::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        lpGuiCache->AppendExpectedAptComponent(leFlow, GetName());

        for (s32 liComponent = 0; liComponent < E_OPTION_COMPONENT_COUNT; ++liComponent)
        {
            lpGuiCache->AppendExpectedAptComponent(leFlow, maHeading[liComponent].GetName());
            lpGuiCache->AppendExpectedAptComponent(leFlow, maValue[liComponent].GetName());
            lpGuiCache->AppendExpectedAptComponent(leFlow, maOptionsAnimator[liComponent].GetName());
        }
    }

    // ------------------------------------------------------------ SetupMap
    void GuiNetworkRouteInfo::SetupMap()
    {
        CGS_ASSERT_AT(mpIconManager != 0,
            "mpIconManager",
                CGS_ARTIST_FILE, 679 /* ARTIST 0x824302F4 */);


        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: GuiNetworkRouteInfo is calling SetOwnerParameters with OwnerID "
                                       << static_cast<s32>(mIconManagerOwnerId) << ".\n";
        }

        mIconManagerOwnerId = mpIconManager->SetOwnerParameters(
            mpStateInterface, macSatNavIconBaseName, KAC_ONLINEROUTEMAP_NUMICONS, mIconManagerOwnerId,
            false, false, false, GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT, "RouteInfo");

        mpIconManager->mbRotateSatNav       = false;
        mpIconManager->meIconSizeMode       = MapIconManager::E_ICONSIZE_LARGE;
        mpIconManager->mbShowingOnlineRoute = true;
        mpIconManager->SetIconsVisible(true);

        mCrashNavBorough.SetCurrentBorough(meSelectedCounty);
        SetActiveLandmarks();
        mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM, CalculateZoomFactor(), false);
    }

    // ------------------------------------------------------------ UpdateIconManager
    void GuiNetworkRouteInfo::UpdateIconManager()
    {
        if (mpGuiCache != 0 && mpIconManager != 0 && mbReceivedInfo && mbShowingMap)
        {
            mpIconManager->SetIconFilter(MapIconManager::E_ICONFILTER_ALL);
            mpIconManager->SetIsDisplayingEvent(false);
            mpIconManager->SetSelectedCheckpointInMenu(0);
            mpIconManager->SetSelectedLightTriggerID(mEvent.GetTrafficLightTriggerId());
            mpIconManager->ClearIconInfo();
            mpIconManager->Update();
        }
    }

    // ------------------------------------------------------------ CalculateZoomFactor
    // Fit the round's start junction and every landmark of the event into the map display
    // rectangle, and aim the map at the middle of that box.
    f32 GuiNetworkRouteInfo::CalculateZoomFactor()
    {
        // DWARF cpp:726..738: the index first, two positions, the two corners of the box, then the landmark index and its record.
        s32 liLandmarkIndex;
        Vector2 lv2Pos1;
        Vector2 lv2Pos2;
        Vector2 lBBPos1;
        Vector2 lBBPos2;

        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mEvent.GetTrafficLightTriggerId());
        CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 744);

        BrnGameState::LandmarkIndex lLandmarkIndex;
        GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;

        if (mEvent.GetNumLandmarks() > 0)
        {
            lLandmarkIndex = mEvent.GetLandmark(0);
            mpGuiCache->GetLandmarkInfoFromIndex(lLandmarkIndex, &lLandmarkInfo);

            lv2Pos1 = MapTransform::Flatten(lpEventStart->GetPosition());
            lv2Pos2 = MapTransform::Flatten(lLandmarkInfo.mv3Position);
            lBBPos1 = rw::math::vpu::Min(lv2Pos1, lv2Pos2);
            lBBPos2 = rw::math::vpu::Max(lv2Pos1, lv2Pos2);

            for (liLandmarkIndex = 1; liLandmarkIndex < mEvent.GetNumLandmarks(); ++liLandmarkIndex)
            {
                lLandmarkIndex = mEvent.GetLandmark(liLandmarkIndex);
            mpGuiCache->GetLandmarkInfoFromIndex(lLandmarkIndex, &lLandmarkInfo);

                lv2Pos1 = MapTransform::Flatten(lLandmarkInfo.mv3Position);
                lBBPos1 = rw::math::vpu::Min(lBBPos1, lv2Pos1);
                lBBPos2 = rw::math::vpu::Max(lBBPos2, lv2Pos1);
            }
        }
        else
        {
            lBBPos1 = MapTransform::Flatten(lpEventStart->GetPosition());
            lBBPos2 = lBBPos1;
        }

        mMainMapComponent.SetDesiredWorldCentre((lBBPos2 + lBBPos1) / 2.0f);

        return MapTransform::CalculateZoomFactor(lBBPos1, lBBPos2, K_MAP_DISPLAY_RECT, KF_MAP_BASE_ASPECT_RATIO);
    }

    // ------------------------------------------------------------ SetActiveLandmarks
    void GuiNetworkRouteInfo::SetActiveLandmarks()
    {
        GuiEventSetActiveLandmarks lActiveLandmarks;
        lActiveLandmarks.muNumLandmarks = static_cast<u32>(mEvent.GetNumLandmarks());

        for (s32 liLandmark = 0; liLandmark < mEvent.GetNumLandmarks(); ++liLandmark)
        {
            lActiveLandmarks.maLandmarkIndices[liLandmark] = mEvent.GetLandmark(liLandmark);
        }

        mpGuiCache->HandleSetActiveLandmarksEvent(&lActiveLandmarks);
    }

    // ------------------------------------------------------------ ShowAppropiateOptions
    // Show each option row the mode's mapping table places, hide the rest.
    void GuiNetworkRouteInfo::ShowAppropiateOptions(const s32* lpiMappingTable)
    {
        CGS_ASSERT_AT(lpiMappingTable != 0, "lpiMappingTable", CGS_ARTIST_FILE, 829 /* ARTIST 0x8241744C */);

        // DWARF cpp:808 liOptionIndex / cpp:809 liMappingIndex.
        s32 liOptionIndex;
        s32 liMappingIndex;
        for (liOptionIndex = 0; liOptionIndex < E_OPTION_COMPONENT_COUNT; ++liOptionIndex)
        {
            for (liMappingIndex = 0; liMappingIndex < E_OPTION_COMPONENT_COUNT; ++liMappingIndex)
            {
                if (lpiMappingTable[liMappingIndex] == liOptionIndex)
                {
                    break;
                }
            }

            if (liMappingIndex == E_OPTION_COMPONENT_COUNT)
            {
                maOptionsAnimator[liOptionIndex].Run(KPAC_OPTION_STATE_ID[1]);
            }
            else
            {
                maOptionsAnimator[liOptionIndex].Run(KPAC_OPTION_STATE_ID[0]);
            }
        }
    }
}

#undef CGS_ARTIST_FILE
