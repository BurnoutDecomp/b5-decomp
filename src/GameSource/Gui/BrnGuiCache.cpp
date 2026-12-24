#include <float.h>
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/Events/BrnGuiEventReplayStatus.h"     // GuiReplayStatusEvent (524)
#include "GameSource/Gui/Events/BrnGuiMugshotControlEvent.h"   // GuiMugshotControlEvent (325)
#include "GameSource/Gui/BrnGuiRaceCarInfoEvent.h"      // [H3b] GuiRaceCarInfoEvent (207)
#include "GameSource/Gui/BrnGuiShared.h"               // BrnGui::EGuiResourceId + gGuiResourceIdentifier (this TU defines the table)
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"   // BrnGui::OptionsDataProfile (types the opaque +0xB878 reservation)
#include "GameShared/GameClasses/Containers/CgsHash.h" // CgsContainers::CgsHash::CalculateHash (AppendExpectedAptComponent name entry)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"           // Array<ProfileEvent,175> (RecEvent 556)
#include "GameSource/GameState/Progression/BrnProfile.h"          // BrnProgression::ProfileEvent (RecEvent 556)
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"          // GuiTracker::ClearTracker (RecEvent 321/322 tail)
#include "GameSource/Gui/SatNav/BrnMapIconManager.h"      // MapIconManager's hacked drive-through ids and positions (RecEvent 199)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData::Clear (RecEvent 322)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"  // BrnNetwork::E_PAYBACK_TYPE_COUNT (RecEvent 321/322 tail)
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"  // CgsNetwork::K_INVALID_PLAYER_ID (RecEvent 245)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"         // LobbyNameCmp (RecEvent 245)
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"   // GuiEventNetworkGameParams (RecEvent 257)
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h" // LobbyPlayerStatusData (GetOnlinePlayerColourFromARCI)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint (load / unload warnings)
// (GuiCache::GetNumEventStarts is homed in the partfile BrnGuiCache_wJ_01.cpp.)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiCache.cpp"   // this file's assert path (ARTIST 0x82070818)
#define CGS_ARTIST_CGSARRAY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsArray.h"   // the inlined CgsArray asserts below
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptObjectController.h"
#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventTimeInfo (the per-frame time latch)
// ([E1] GuiEventCurrentStatus(492) / GuiEventScoreUpdate(424) / GuiAttackScoreUpdate(428)
// live in BrnGuiEventTypeDefs.h, already reachable through BrnGuiCache.h. They were MOVED
// there out of BrnGuiDemangledEventTypes.h precisely because this TU cannot include that
// header: it and BrnGuiOptionsDataProfile.h both define BrnGui::GuiEventAudioTraxUpdate.)
// (GuiEventChangeDistrict now lives in BrnGuiEventTypeDefs.h, already included via BrnGuiCache.h)
#include "SharedClasses/World/BrnWorldRegion.h"        // BrnWorld::WorldRegion::DistrictToCounty (Construct's marker seed)
#define CGS_ARTIST_BRNGUICACHE_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h"
#include <cstring>   // std::memset (the ctor's zero-init of the unmodelled interior) / std::strlen
#define CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE "..\\..\\..\\GameSource\\Gui/BrnGuiCache.cpp"
#define CGS_ARTIST_FILE__ ""
#define CGS_ARTIST_FILE_BRNGUISHARED_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\BrnGuiShared.h"
// includes folded in from the BrnGuiCache_w*.cpp partfiles (2026-09-15)
#include "GameSource/Gui/BrnGuiWorldDataController.h"   // complete WorldDataController (GetFreeburnChallengeList callee)
#include "GameSource/GameState/BrnGameStateSharedIO.h" // SpecificGameModeEventInterface::Event (GetOnlineLandmarkIndex) + BrnGameState::LandmarkIndex
#include "GameSource/Replays/BrnReplayStatusInterface.h"        // StatusInterface::GetReel (ReplayConvert...)
#include "types.hpp"
#include "SharedClasses/Trigger/BrnLandmark.h"                 // BrnTrigger::Landmark (COMPLETE: field reads)
#include "GameSource/GameState/BrnGameStateTypes.h"          // BrnGameState::LandmarkIndex
#include "SharedClasses/Progression/BrnRaceEventData.h"      // RaceEventData / CheckpointData
#include "SharedClasses/DataLists/VehicleList.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX. StateLoadingHelper tracks how many of
// its watched resources are pending an unload. Increment/Decrement adjust the count
// and then run a debug consistency check: the count must equal the number of resources
// actually in a pending-unload state (LOAD_CANCELLED / UNLOAD_REQUESTED / UNLOADING).
// The consistency loop feeds CGS_ASSERT, which is a no-op in this build (CgsAssert.h),
// matching the project convention for the X360 assert machinery.

namespace BrnGui
{
        // ARTIST off_82F278E0, read directly from BURNOUT_X360_ARTIST.XEX.i64.
        // StateLoadingHelper::Update indexes this 237-entry table by resource id.
        //
        // NOT a file-static: the X360 references off_82F278E0 from FOUR TUs -- this one
        // (the resource pump) plus PhotoBoothComponent::OnLoad @0x8243CD68,
        // LicenseComponent::OnLoad @0x82440AC0 and LicenseComponent::Update @0x8243C0B8,
        // each of which turns a resource id into the apt movie name it plays. It is
        // therefore a shared global with its declaration in BrnGuiShared.h
        // (DWARF name: gGuiResourceIdentifier, BrnGuiShared.h:473) and its single
        // definition here, in the TU that owns the resource pump.
        const char* KPC_MENU_MUSIC_STREAM_NAME = "Guns_And_Roses";   // ARTIST 0x82F2CE5C -> 0x820A9ADC

        const char* gGuiResourceIdentifier[E_GUI_RESOURCEID_NUM] =
        {
            "<LANG DATABASE>", "boostbarmask", "boostfirebody", "boostbarbackground",
            "boostbarbackgroundendcap", "boostfireover", "boostbarendcap", "boostbarendglow",
            "boostearnflame", "boostbarboosting", "boostgrowfireball", "boostbarmultiplier",
            "boostbarglow", "<SCREEN FSM>", "<HUD FSM>", "<OVERLAY FSM>",
            "BRNEVENTFSM", "WesternB5Header_70", "WesternB5Body_35", "WesternB5DotMat_35",
            "DFHEIC", "JAMA", "B5ComponentUnity", "B5NorthIndicatorComponent",
            "B5CompassComponent", "SatNavDistance", "SatNavStatic", "CountdownIcon",
            "ChevronIcon", "TextField", "ColourField", "B5MultiTextField",
            "Timer", "B5RoadRuleComponent", "B5MenuToggle", "B5MenuItemColourPicker",
            "B5MenuItem", "B5HudMessage", "B5CrashedHudMessages", "B5PreRaceMessageComponent",
            "B5CustomComponentTexture", "B5MapCursor", "B5HudSingleMetricComponent",
            "B5HudFractionMetricComponent", "B5ProgressBar", "B5MugShot", "RoadRuleShot", "Ticker",
            "CrashNavPanel", "CrashNavLegend", "CrashNavBorough", "B5RivalPanel",
            "B5RivalIcon", "B5RivalTable", "B5CarouselScrollBar", "B5ManufacturersIcon",
            "B5Triggers", "Toggle", "B5ScrollableSelection", "B5HelpItem",
            "BoostMessage", "B5ControllerButtons", "B5PositionIndicatorComponent", "B5HelperComponents",
            "DistrictIcon", "DistrictMarker", "B5PhotoLicenseComponent", "B5SpecialComponent",
            "B5DriversLicenseComponents", "B5ColourSelector", "B5CarsIcon", "B5MedalIcon",
            "B5GameModeLogos", "B5RaceEventInfo", "B5SatNavOverlay", "B5PositionTableComponent",
            "B5FriendList", "B5FriendListChangeIcon", "B5EATraxInGameComponent", "B5OnlineInviteComponent",
            "B5SaveIconComponent", "B5PaybackComponent", "PlayerStatsBar", "RoadIconComponent",
            "B5RoadSigns", "B5RoadRulerIcon", "B5EATraxMenuComponent", "B5ShowTimeBar",
            "B5ShowtimeComponents", "B5JunctionInfoComponent", "B5VersionTextComponent",
            "B5PhotoBoothComponent", "B5PhotoBoothComponentDMV", "B5PhotoBoothCptDMVUpgrade",
            "B5OnlineCarSelectComponents", "B5SkipCrashPrompt", "B5AchievementIcons",
            "B5LicenseRank0", "B5LicenseRank1", "B5LicenseRank2", "B5LicenseRank3",
            "B5LicenseRank4", "B5LicenseRank5", "B5LicenseElite", "B5LicenseEliteFinal",
            "DestN", "DestNW", "DestW", "DestSW", "DestS", "DestSE", "DestE", "DestNE",
            "LargeRoadRageIcon", "LargeFreestyleIcon", "LargeBurningRouteIcon", "LargeRaceIconPost",
            "LargeMarkedManIconPost", "LargeRoadRageIconPost", "LargeFreestyleIconPost",
            "LargeBurningRouteIconPost", "CAR_PUSCC01", "CAR_PUSCC01", "CAR_PUSCC01", "CAR_PUSCC01",
            "main", "BrnBootPreload", "SaveLoadComponent", "Title_Screen02", "EA_HD_Logo",
            "EA_Criterion_Logo", "CrashNavTitleBar", "BrnCrashNavMapMain", "BrnCrashNavMapEvent",
            "BrnCrashNavNews", "BrnCrashNavScrbdMenu", "BrnCrashNavDriversLicense", "BrnCrashNavStats",
            "BrnCrashNavRivals", "BrnCrashNavSettings", "BrnCrashNavProfile", "BrnCrashNavOptions",
            "BrnCrashNavAccountManagement", "BrnCrashNavColourCalibrate", "BrnCrashNavDriverDetails",
            "BrnCrashNavTrax", "BrnCrashNavAchievements", "BrnIntro", "BrnCarSelectUnlock",
            "BrnCarSelectMain", "BrnCarSelectLivery", "BrnCarSelectOnlineEnd", "BrnDriversLicenseScreens",
            "BrnGeneralPause", "Credits", "ReplaysClips", "ReplaysClipsOnline", "ReplaysOptions",
            "ReplaysIntro", "ReplaysMain", "ReplaysOutro", "ReplaysLoading", "ReplaysInfo",
            "ReplaysCredits", "ON_IMG_GAL", "ON_CONN", "ON_DISC", "ON_GR_PI", "ON_LOAD",
            "ON_PAUSE", "ON_POST", "ON_YOU_WIN", "ON_MAIN", "ON_QMCMCM", "ON_QWKM",
            "ON_CUSTM", "ON_CREA", "ON_CRSUM", "ON_ROUT", "ON_TEAMS", "ON_RIVAL",
            "ON_NEWS", "ON_SCORB", "ON_CAR", "ON_MARK_MAN", "ON_PRE_EVENT", "ON_STATS",
            "ON_CHAL", "ON_VWOPT", "ON_BLACK", "B5NetworkPlayerStats", "B5NetworkRouteInfo",
            "B5RaceHud", "B5CrashedHud", "B5CrashedStuntHud", "B5IdleHud", "FLAPTHUD", "Overlays",
            "B5AlwaysAvailableContainer", "SatNavMap", "B5SatNavComponent", "SatNavMask",
            "PreRaceBackgroundMask", "MainMapBackgroundMask", "Icons_EventIcon_NotAttempted_Anim",
            "Icons_EventIcon_Completed_Anim", "Icons_CrashNavIcon", "BrnPreRaceFlyByRace",
            "BrnPreRaceFlyByFaceOff", "BrnPreRaceFlyByOfflShowtime", "BrnPreRaceFlyByRoadRage",
            "BrnPreRaceFlyByPursuit", "BrnPreRaceFlyByBurningRoute", "BrnPreRaceFlyByEliminator",
            "BrnPreRaceFlyByStuntAttack", "BrnPreRaceFlyByMarkedMan", "BrnPreRaceFlyByTrafficAttack",
            "Results", "BrnUpgrade", "DriversLicense", "RivalryUpdate", "BrnCompletedGame",
            "goldCarUnlock", "platinumCarUnlock", "BrnRivalShutdown", "BrnTrophyCarUnlock",
            "OnlineResults", "OnlineScalpsAndAwards", "pfxhooks", "<COLOURCUBE1>",
            "<COLOURCUBE2>", "<COLOURCUBE3>", "<COLOURCUBE4>", "<COLOURCUBE5>",
            "<COLOURCUBE6>", "RoadSigns_0", "Headtif"
        };
        CGS_STATIC_ASSERT((sizeof(gGuiResourceIdentifier) / sizeof(gGuiResourceIdentifier[0]) == 237),
                      "ARTIST GUI resource-name table must contain 237 entries");

        // DWARF BrnGuiShared.cpp:646 / :662 (declared in BrnGuiShared.h): the localisation ids of the twelve
        // short month names, and their count (the .rdata word 0x8206F584 holds 12).
        const char* KAPC_MONTH_STRINGIDS[12] =
        {
            "MONTH_SHORT_01", "MONTH_SHORT_02", "MONTH_SHORT_03", "MONTH_SHORT_04",
            "MONTH_SHORT_05", "MONTH_SHORT_06", "MONTH_SHORT_07", "MONTH_SHORT_08",
            "MONTH_SHORT_09", "MONTH_SHORT_10", "MONTH_SHORT_11", "MONTH_SHORT_12",
        };
        extern const s32 KI_NUM_MONTH_STRINGIDS = 12;

        // DWARF BrnGuiShared.cpp:97 (declared in BrnGuiShared.h), .data 0x82F277A8: the audio action names.
        const char* KAPC_AUDIO_ACTIONS[14] =
        {
            "ON_ENTER", "ON_LEAVE", "ON_FOCUS", "ON_LOSE_FOCUS",
            "ON_ACCEPT", "ON_CANCEL", "ON_TICK", "ON_CHANGE", "ON_UP",
            "ON_DOWN", "ON_LEFT", "ON_LEFTSWEEP", "ON_RIGHT", "ON_RIGHTSWEEP",
        };

        // DWARF BrnGuiShared.cpp:184..:191 (declared in BrnGuiShared.h): non-const pointers in .data, in this order.
        const char* KPC_EVENT_JUNCTIONS_PLURAL       = "EVENT_JUNCTIONS_PLURAL";
        const char* KPC_EVENT_DRIVETHRUS_PLURAL      = "EVENT_DRIVETHRUS_PLURAL";
        const char* KPC_DRIVETHRU_PAINT_SHOP_PLURAL  = "DRIVETHRU_PAINT_SHOP_PLURAL";
        const char* KPC_DRIVETHRU_BODY_SHOP_PLURAL   = "DRIVETHRU_BODY_SHOP_PLURAL";
        const char* KPC_DRIVETHRU_GAS_STATION_PLURAL = "DRIVETHRU_GAS_STATION_PLURAL";
        const char* KPC_DRIVETHRU_CAR_PARK_PLURAL    = "DRIVETHRU_CAR_PARK_PLURAL";
        const char* KPC_DRIVETHRU_JUNK_YARD_PLURAL   = "DRIVETHRU_JUNK_YARD_PLURAL";

    // ARTIST827E05B8: member constructors provide queue markers, Array
    // sentinels and Time defaults. Leave every other byte untouched.
    GuiCache::GuiCache()
    {
        // mCachedEventStarts / mEvents / mProfileEventState: their Array ctors (implicit).
        // mOfflinePostEventData: its DerivedCarArray's two Array ctors (implicit).
    }

    // @ 0x824FD978 (per-slot body inlined there) -- one watched slot to its reset state:
    // UNLOADED, no live resource, and the type back to the 23 wildcard ("no type
    // recorded yet" -- the value EnsureResourceIsLoaded/UnloadResource admit alongside
    // an exact match in their consistency asserts).
    void StateLoadingHelper::ResourceInfo::Construct()
    {
        meState    = E_STATE_UNLOADED;
        meType     = static_cast<CgsGui::ResourceRequestTypes>(23);
        mpResource = 0;
    }

    // @ 0x824FD978 -- reset the whole watcher: the 237 resource slots ({0, 23, NULL}
    // stores in the X360 loop), the control/pending counters, the dirty list, the two
    // load-request queues, and the three flow-layer expected-component blocks.
    void StateLoadingHelper::Construct()
    {
        muControlledComponentCount = 0;
        muPendingUnloadCount       = 0;

        for (u32 lu = 0; lu < KU_MAX_RESOURCES_TO_WATCH; ++lu)
            maResources[lu].Construct();

        maRequestDirtyList.Construct();
        miCurrentLoadRequestQueue = 0;
        for (s32 li = 0; li < KI_NUM_LOAD_REQUEST_QUEUES; ++li)
            mLoadRequestQueues[li].Construct();

        for (u32 luFlow = 0; luFlow < 3; ++luFlow)
        {
            ComponentsToWatch& lrWatch = maComponentsToWatch[luFlow];
            lrWatch.muNumberOfComponentsToWatch = 0;
            for (u32 lu = 0; lu < ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH; ++lu)
            {
                lrWatch.mauComponentsToWatchIds[lu] = 0;
                lrWatch.mabComponentsLoaded[lu]     = false;
            }
        }
    }

    // @ 0x82505860 -- the cache Construct. The X360 form takes the tracker + system-user
    // -profile pointers (asserted non-null, stored at +16468/+16472) and inits the far
    // member block before running the embedded watcher's Construct.
    // ⭐⭐ 2026-09-07: THE TWO ARGUMENTS ARE BACK. The old slice took none, with the note
    // "the tracker/profile owners are un-reconstructed on PC ... the pointer stores land
    // with their owners" -- but they never landed anywhere, so mpGuiTracker had readers and
    // NO writer in the whole tree and every sat-nav publish took the guarded absent branch.
    // See the header for the asm-to-C++ map of the prologue and the two stores.
    void GuiCache::Construct(GuiTracker* lpGuiTracker,
                             CgsGui::SystemUserProfile* lpSystemUserProfile)
    {
        // The padding split below must preserve the console's native car-unlock region.
        CGS_STATIC_ASSERT((sizeof(CgsID) == 8), "ARTIST car-unlock ID is eight bytes");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mCarUnlockNewCarId) == 0x4B68),
                          "ARTIST GuiCache car-unlock ID offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, meCarSelectType) == 0x4B70),
                          "ARTIST GuiCache car-select type offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mbJunkyardCarUnlockPending) == 0x4B74),
                          "ARTIST GuiCache junkyard unlock flag offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mbCarUnlockPending) == 0x4B75),
                          "ARTIST GuiCache car-unlock flag offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mbCarUnlockDetermined) == 0x4B76),
                          "ARTIST GuiCache car-unlock determination offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mbSuppressPostEventPresentation) == 0x4B77),
                          "ARTIST GuiCache post-event suppression offset");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mbIsNewProfile) == 0x4B78),
                          "ARTIST GuiCache mbIsNewProfile offset");

        // The console's two prologue asserts, in its order and with its own literals. Both
        // are NON-GATING (CgsDev::Assert::FireAssert returns and the stores run regardless),
        // so they are reproduced as plain CGS_ASSERTs ahead of the stores.
        s32 liIndex;   // DWARF cpp:1221

        CGS_ASSERT_STREAM_AT(lpGuiTracker != 0, "Invalid tracker pointer", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1226);       // BrnGuiCache.cpp:1226
        CGS_ASSERT_AT(lpSystemUserProfile != 0, "lpSystemUserProfile", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1227);    // BrnGuiCache.cpp:1227

        // The statements are in PS3 cpp:1226..:1480's order; the members ARTIST alone has (the lobby total, the replay block,
        // the DLC1 options) stand where its stores fall (0x82505930..0x825062A8).
        mpGuiTracker           = lpGuiTracker;
        mpSystemUserProfile    = lpSystemUserProfile;
        mCurrentLandmarkIndex  = BrnGameState::K_INVALID_LANDMARK;
        miNumPresetRaces       = 0;
        miOnlinePlayerCount    = 0;
        miTotalNumberPlayers   = 0;
        mpHudMessageController = 0;
        mpHudMessageDirector   = 0;
        mpPopupController      = 0;
        mpWorldDataController  = 0;
        mpProfile              = 0;
        mStateLoadingHelper.Construct();

        mCachedDistrictEvent.meDistrict  = BrnWorld::E_DISTRICT_INVALID;
        mCachedDistrictEvent.meCounty    = BrnWorld::WorldRegion::DistrictToCounty(BrnWorld::E_DISTRICT_INVALID);
        mCachedDistrictEvent.mu8Consumed = 0;
        muNumActiveLandmarks = 0;

        std::memset(&mOfflinePostEventData, 0, sizeof(mOfflinePostEventData));
        std::memset(&mLobbyPlayerInfoList, 0, sizeof(mLobbyPlayerInfoList));

        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            maPlayerInfo[liIndex].Clear();
        }

        macOnlineGameName[0]            = 0;
        mbIsOnlineHost                  = false;
        mu8GameFlowByte_4B34            = 0;
        miActiveControllerIndex         = -1;
        miConsecutiveLosses             = 0;
        mfAspectRatio                   = 0.0f;
        meLastDisconnectedError         = 0;
        mbIsGamePaused                  = false;
        mbIsNewProfile                  = true;
        mbInEventColouringGate          = false;
        mbInShortcut                    = false;
        mbOnlineStartInProgress         = false;
        mbInviteInProgress              = false;
        mbPerformingInvite              = false;
        mbIsStartingGameDueToPlayerJoin = false;
        mbRoadRuleFriendScoresAvailable = false;
        mbOnlineMatchRanked             = false;
        mbOnlineMatchUnranked           = false;
        mbOnlineStartPending            = false;
        mbGameplayUpdateActive          = false;
        mbIsAllowingSignInOutEvents     = false;
        mbGameplayHudReadyB             = false;
        mbGameplayHudReadyC             = false;
        mbFreeBurnMenuLocked            = false;
        mu8EATraxChyronActive           = 0;
        mu8EasyDriveGateState           = 0;
        mbAreRoadRulesAvailable         = false;
        mbPlayerSignInReported          = false;
        mbPlayerSignOutReported         = false;
        mbFreeBurnInputDisabled         = false;
        mbOnlineEventCompleted          = false;
        mbImageExportInProgress         = false;
        meGameModeType                  = BrnGameState::GameStateModuleIO::E_MODE_NONE;
        muEventID                       = 0;
        muJunctionID                    = 0;
        miNumDriveThroughs              = 0;
        meSatNavEventFilter             = 6;      // RaceEventData::E_MODE_COUNT
        mbSatNavEventFilterEnabled      = true;
        mbCarUnlockPending              = false;
        mbCarUnlockDetermined           = false;
        mbSuppressPostEventPresentation = false;
        meCurrentMedalTarget            = 3;

        mbReplayInfoVisible          = false;
        mbReplayExporting            = false;
        mbReplayDisplayHud           = true;
        mbReplayExportMaximumQuality = true;
        miReplayCamera               = 0;
        mbRenderReplayPlayerNames    = true;
        mbReplayShowCredits          = true;
        miReplayCurrentSlot          = -1;
        miReplaySlotsUsed            = 0;
        for (liIndex = 0; liIndex < 6; ++liIndex)
        {
            maReplayReelForSlot[liIndex] = 0;
        }

        mfEventTime  = -1.0f;
        mfTargetTime = -1.0f;
        for (liIndex = 0; liIndex < 4; ++liIndex)
        {
            mafTargetScores[liIndex] = 0.0f;
        }
        for (liIndex = 0; liIndex < 16; ++liIndex)
        {
            maCheckpointLandmarks[liIndex] = 0;
            maCheckpointDistricts[liIndex] = BrnWorld::E_DISTRICT_INVALID;
        }
        for (liIndex = 0; liIndex < 34; ++liIndex)
        {
            mRivalInfo.maRivalIds[liIndex] = 0;
            mRivalInfo.maRivalCarIds[liIndex] = 0;
            mRivalInfo.maRivalryStatus[liIndex] = 0;
        }

        mfDistanceInEvent              = -1.0f;
        mEventDestinationLandmarkIndex = BrnGameState::K_INVALID_LANDMARK;
        mEventDestinationDistrict      = BrnWorld::E_DISTRICT_INVALID;
        muCheckpointsInEvent           = 0;
        miCheckpointReached            = -1;
        miOpponentsInEvent             = -1;
        miTakedownsCurrent             = -1;
        miTakedownTarget               = -1;
        miScoreCurrent                 = -1;
        miScoreTarget                  = -1;
        miScoreCombo                   = -1;
        miComboMultiplier              = -1;
        miLastStuntScore               = -1;
        miLastStuntMultiplier          = -1;
        miPursuitRivalDamageLeft_9FE8  = -1;
        miPursuitRivalTotalDamage      = -1;
        mPursuedCarID                  = 0;
        meTrophyCarUnlockType          = 0;
        mTrophyCarID                   = 0;
        miShowTimeComboMultiplier      = -1;
        miShowTimeCarsCrashed          = -1;
        mfShowTimeDistanceTravelled    = -1.0f;
        miOnlineRoundIndex             = 0;
        mbEventPreparedForModeStart    = false;
        mbIsPreRaceFlyByActive         = false;
        mPFXHookEnumeration.miHookNameCount = -1;
        miGameFlowState                = 1;
        ClearReplayPlayerActive();

        mRaceCarInfo.Construct();
        mTrafficCarInfo.Construct();
        mVisibleOverheadSignArray.Construct();

        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            maRivalryStatus[liIndex]      = 0;
            maiCheckpointReached[liIndex] = 0;
        }
        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            maCurrentPlayerTeam[liIndex]        = 0;
            maOnlinePlayerDisconnected[liIndex] = false;
        }
        for (EActiveRaceCarIndex leCurrentARCI = E_ACTIVE_RACE_CAR_INDEX_0; leCurrentARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCurrentARCI++)
        {
            maOnlinePlayerEliminated[leCurrentARCI]  = false;
            maOnlinePlayerInCarSelect[leCurrentARCI] = false;
        }

        mGuiPlayerInfo.Construct();
        mePaybackAvailableType      = BrnNetwork::E_PAYBACK_TYPE_COUNT;
        mePaybackVictimRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
        mbPaybackAvailable          = false;
        mu16NumGoldMedals           = 0;
        mu16NumSilverMedals         = 0;
        mu16NumBronzeMedals         = 0;
        mu16LicencePointsToNextRank = 0;
        mu16NumTotalToNextReward    = 0;
        for (liIndex = 0; liIndex < 2; ++liIndex)
        {
            mabRoadRulesActive[liIndex] = false;
        }
        meActiveRoadRule                  = 0;
        meRoadRuleScoreMode               = static_cast<GuiEventSetRoadRuleScoreMode::ERoadPanelModes>(2);
        mbRoadRuleShotActive              = false;
        mbRoadRuleShotLocalPlayerNewRuler = false;
        mbRoadRuleShotTaken               = false;
        meRoadRuleShotOpponentARCI        = -1;
        mRoadRuleShotRoadId               = 0;
        mbIsRoadRuleShotTime              = true;
        mbJunkyardCarUnlockPending        = false;
        mCarUnlockNewCarId                = 0;
        // E_CAR_SELECT_TYPE_JUNKYARD is ARTIST's own seed (0x82506038 `stw 1`), as on the PS3 (cpp:1421).
        meCarSelectType                   = BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_JUNKYARD;
        mbFriendsListOpen                 = false;
        mbFriendsListChangePending        = false;
        meFriendListWaitReason            = E_FRIENDS_LIST_WAIT_REASON_NONE;
        // ARTIST clears the profile pointer latched above (0x82506058); event 506 brings the real one.
        mpSystemUserProfile               = 0;
        mTimeInfo.Set(0.0f, -FLT_MAX);
        mGameOptions.Construct();
        GetMenuOptionsData()->Construct();
        mOptionsDataProfileDLC1.Construct();
        mbOnlineGameOptionsChanged        = false;

        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            maShowtimeScoreData[liIndex].mNetworkPlayerID = -1;
            maShowtimeScoreData[liIndex].miShowtimeScore  = -1;
        }

        maStuntToDisplay[0].miStuntId = -1;
        muCurrentStunts               = 0;
        muAllStunts                   = 0;
        mfComboWarningTimeActive      = 0.0f;
        mbComboWarningActive          = false;
        mbComboInProgress             = false;
        mbAutoSaveEnabled             = false;
        mPreRaceData.Construct();
        mProfileEventState.maEvents.Construct();
        mEvents.mEvents.Construct();
        mbOnlineTimeoutPending        = false;
        mSku                          = CgsLanguage::E_SKU_DEFAULT;
        mLanguage                     = CgsLanguage::E_LANGUAGE_INVALID;
        mInGameMessagesQueue.Construct();
        miCamStatus                   = 0;
        mbGetCircleAsSelect           = false;
        mbCarSelectTransitionAlreadyShown = false;
        mbIsLoadingScreenVisible      = false;
        mRandom.Construct();
        mfDistanceDriven              = 0.0f;
        mbAutosaveIconVisible         = false;
        miSatNavZoomLevel             = 0;
    }

    // @0x8250DC30 -- publish the queue selected on the previous frame, clear it,
    // rotate the two-queue index, then turn each dirty cache slot into the exact
    // resource request described by its state, indexing ARTIST's off_82F278E0 table.
    // DWARF BrnGuiCache.cpp:123 liRequestQueueToFill, :130 luIndex, :132 luId, :133 lResourceInfo,
    // :135 lLoadRequest (a record the posters fill field by field, DWARF CgsGuiResourceModuleIO.h:162).
    void StateLoadingHelper::Update(CgsGui::ModelIO::InputBuffer* lpInputBuffer)
    {
        s32 liRequestQueueToFill;

        lpInputBuffer->GetLoadRequests()->AppendGuiQueue(mLoadRequestQueues[miCurrentLoadRequestQueue]);
        mLoadRequestQueues[miCurrentLoadRequestQueue].Clear();
        liRequestQueueToFill = miCurrentLoadRequestQueue;
        miCurrentLoadRequestQueue = (miCurrentLoadRequestQueue + 1) % KI_NUM_LOAD_REQUEST_QUEUES;

        for (u32 luIndex = 0; luIndex < maRequestDirtyList.GetLength(); ++luIndex)
        {
            // DWARF cpp:132 luId / :133 lResourceInfo (const) / :135 lLoadRequest; one AddGuiEvent per arm (PS3 cpp:147 / :156).
            u32 luId = maRequestDirtyList[luIndex];
            const ResourceInfo& lResourceInfo = maResources[luId];
            CgsGui::GuiEventLoadRequest lLoadRequest;

            lLoadRequest.meRequestType   = lResourceInfo.meType;
            lLoadRequest.mpacFileToLoad  = gGuiResourceIdentifier[luId];
            lLoadRequest.muLoadRequestId = luId;

            switch (lResourceInfo.meState)
            {
            case E_STATE_UNLOAD_REQUESTED:
                lLoadRequest.meLoadUnload = CgsGui::E_GUI_RESOURCEREQUEST_UNLOAD;
                maResources[luId].meState = E_STATE_UNLOADING;
                mLoadRequestQueues[liRequestQueueToFill].AddGuiEvent(lLoadRequest);
                break;

            case E_STATE_LOAD_REQUESTED:
                lLoadRequest.meLoadUnload = CgsGui::E_GUI_RESOURCEREQUEST_LOAD;
                maResources[luId].meState = E_STATE_LOADING;
                mLoadRequestQueues[liRequestQueueToFill].AddGuiEvent(lLoadRequest);
                break;

            default:
                break;
            }
        }
        maRequestDirtyList.Clear();
    }

    // @0x8250DD80 -- the observable resource portion of GuiCache::Update.
    void GuiCache::Update(CgsGui::ModelIO::InputBuffer* lpInputBuffer)
    {
        mStateLoadingHelper.Update(lpInputBuffer);

        // ARTIST 0x8250DDB8–0x8250DDE4 clears all eight replay-rendered flags
        // using the checked EActiveRaceCarIndex increment.
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            maReplayARCRendered[leActiveRaceCarIndex] = false;
        }
    }

    // @0x824FE3D0 -- direct resource-module loads that bypassed the cache are only
    // warned about in ARTIST (state UNLOADED). Cached LOADING transitions to LOADED;
    // a load which completed after cancellation is immediately scheduled to unload.
    // DWARF BrnGuiCache.cpp:581 luId, :582 lResourceInfo, :607 lResourceTuple; the asserts fire
    // at :576 / :579 / :593 / :602 / :620 / :628 / :633. The arms are in ARTIST's code order.
    void StateLoadingHelper::OnLoadNotification(const CgsGui::GuiEventLoadNotification* lpLoadEvent)
    {
        CGS_ASSERT_STREAM_AT(lpLoadEvent != 0, "Invalid load event sent to StateLoadingHelper::OnLoadNotification",
                             CGS_ARTIST_FILE, 576);
        CGS_ASSERT_STREAM_AT(lpLoadEvent->muLoadRequestId < KU_MAX_RESOURCES_TO_WATCH,
                             "Invalid resource id to mark as loaded in StateLoadingHelper::OnLoadNotification",
                             CGS_ARTIST_FILE, 579);

        u32 luId = lpLoadEvent->muLoadRequestId;
        ResourceInfo& lResourceInfo = maResources[luId];

        switch (lResourceInfo.meState)
        {
        case E_STATE_UNLOADED:
            // A direct StateInterface request bypassed the cache.
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "GuiCache: warning: load of resource Id=" << luId << " (\""
                                           << gGuiResourceIdentifier[luId] << "\") bypassed the cache\n";
            }
            break;

        case E_STATE_LOADING:
            CGS_ASSERT_STREAM_AT(lpLoadEvent->mResourceHandle.GetResource()->GetMemoryResource() != 0,
                                 "Invalid resource pointer", CGS_ARTIST_FILE, 593);
            lResourceInfo.meState = E_STATE_LOADED;
            lResourceInfo.mpResource = lpLoadEvent->mResourceHandle.GetResource()->GetMemoryResource();
            break;

        case E_STATE_LOAD_CANCELLED:
        {
            CGS_ASSERT_STREAM_AT(lpLoadEvent->mResourceHandle.GetResource()->GetMemoryResource() != 0,
                                 "Invalid resource pointer", CGS_ARTIST_FILE, 602);
            CgsGui::sResourceTuple lResourceTuple;
            lResourceTuple.muId = luId;
            lResourceTuple.meType = lResourceInfo.meType;
            lResourceInfo.meState = E_STATE_LOADED;
            lResourceInfo.mpResource = lpLoadEvent->mResourceHandle.GetResource()->GetMemoryResource();
            DecrementUnloadPending();
            UnloadResource(lResourceTuple);
            break;
        }

        case E_STATE_LOADED:
            CGS_FAIL_STREAM_AT("GuiCache: StateInterface::Request() called directly on a resource already in the GuiCache, Id="
                               << luId << " (\"" << gGuiResourceIdentifier[luId] << "\")\n",
                               CGS_ARTIST_FILE, 620);
            break;

        case E_STATE_LOAD_REQUESTED:
        case E_STATE_UNLOAD_REQUESTED:
        case E_STATE_UNLOADING:
        case E_STATE_UNLOAD_CANCELLED:
            CGS_FAIL_AT("GuiCache: bad state transition", CGS_ARTIST_FILE, 628);
            break;

        default:
            CGS_FAIL_STREAM_AT("StateLoadingHelper::OnLoadNotification: unknown state! Resource "
                               << gGuiResourceIdentifier[luId] << " is in state " << lResourceInfo.meState << "\n",
                               CGS_ARTIST_FILE, 633);
            break;
        }
    }

    // @0x824FE7E0 -- mirror completion for unloads. A cancelled unload returns to
    // UNLOADED, decrements the pending count, then re-requests the resource. DWARF
    // BrnGuiCache.cpp:657 luId, :658 lResourceInfo (the arms are in ARTIST's code order); the
    // asserts fire at :652 / :655 / :691 / :699 / :704.
    void StateLoadingHelper::OnUnloadNotification(const CgsGui::GuiEventUnloadNotification* lpUnloadEvent)
    {
        CGS_ASSERT_STREAM_AT(lpUnloadEvent != 0, "Invalid unload event sent to StateLoadingHelper::OnUnloadNotification",
                             CGS_ARTIST_FILE, 652);
        CGS_ASSERT_STREAM_AT(lpUnloadEvent->muLoadRequestId < KU_MAX_RESOURCES_TO_WATCH,
                             "Invalid resource id to mark as loaded in StateLoadingHelper::OnUnloadNotification",
                             CGS_ARTIST_FILE, 655);

        u32 luId = lpUnloadEvent->muLoadRequestId;
        ResourceInfo& lResourceInfo = maResources[luId];

        switch (lResourceInfo.meState)
        {
        case E_STATE_UNLOADED:
            // A direct StateInterface unload bypassed the cache.
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "GuiCache: warning: unload of resource Id=" << luId << " (\""
                                           << gGuiResourceIdentifier[luId] << "\") bypassed the cache\n";
            }
            break;

        case E_STATE_UNLOADING:
            lResourceInfo.meState = E_STATE_UNLOADED;
            lResourceInfo.mpResource = 0;
            DecrementUnloadPending();
            break;

        case E_STATE_UNLOAD_CANCELLED:
        {
            lResourceInfo.meState = E_STATE_UNLOADED;
            lResourceInfo.mpResource = 0;
            DecrementUnloadPending();
            CgsGui::sResourceTuple lResourceTuple;
            lResourceTuple.muId = luId;
            lResourceTuple.meType = lResourceInfo.meType;
            EnsureResourceIsLoaded(lResourceTuple);
            break;
        }

        case E_STATE_LOADED:
            CGS_FAIL_STREAM_AT("GuiCache: StateInterface::UnloadResource() called directly on a resource already in the GuiCache, Id="
                               << luId << " (\"" << gGuiResourceIdentifier[luId] << "\")\n",
                               CGS_ARTIST_FILE, 691);
            break;

        case E_STATE_LOAD_REQUESTED:
        case E_STATE_LOADING:
        case E_STATE_LOAD_CANCELLED:
        case E_STATE_UNLOAD_REQUESTED:
            CGS_FAIL_AT("GuiCache: bad state transition", CGS_ARTIST_FILE, 699);
            break;

        default:
            CGS_FAIL_STREAM_AT("StateLoadingHelper::OnUnloadNotification: unknown state! Resource "
                               << gGuiResourceIdentifier[luId] << " is in state " << lResourceInfo.meState << "\n",
                               CGS_ARTIST_FILE, 704);
            break;
        }
    }

    // @ 0x824FDA28 -- step one watched resource's state machine towards LOADED.
    // UNLOADED requests the load (after a null-resource check and a type-consistency
    // check against the recorded type -- 23 is the wildcard "unset" type); the three
    // pending-unload states step back to their load-side counterparts; the transit
    // states (LOAD_REQUESTED / LOADING / LOADED / UNLOAD_CANCELLED) are left alone;
    // anything else is the streamed unknown-state assert. Any state change re-appends
    // the resource id to the dirty list (erase-then-append keeps it unique). Returns
    // whether the resource is now LOADED. Locals and lines follow the DWARF scopes
    // (BrnGuiCache.cpp:197 luId, :198 lResourceInfo, :199 lePreviousState; the three
    // asserts stream at :195 / :211 / :258).
    bool StateLoadingHelper::EnsureResourceIsLoaded(const CgsGui::sResourceTuple& lResourceTuple)
    {
        CGS_ASSERT_STREAM_AT(lResourceTuple.muId < KU_MAX_RESOURCES_TO_WATCH,
    "lResourceTuple.muId out of bounds in StateLoadingHelper::EnsureResourceIsLoaded", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 195);

        u32 luId = lResourceTuple.muId;
        ResourceInfo& lResourceInfo = maResources[luId];
        EResourceState lePreviousState = lResourceInfo.meState;

        switch (lResourceInfo.meState)
        {
        case E_STATE_UNLOADED:
            CGS_ASSERT_AT(lResourceInfo.mpResource == 0, "lResourceInfo.mpResource==NULL", CGS_ARTIST_FILE, 207);
            // 23 is the wildcard "no type recorded yet" value the X360 admits alongside
            // an exact match.
            CGS_ASSERT_STREAM_AT(lResourceInfo.meType == 23 || lResourceInfo.meType == lResourceTuple.meType,
                       "GuiCache: inconsistent type used for resource Id=" << luId << " (\"" << gGuiResourceIdentifier[luId] << "\")\n",
                       CGS_ARTIST_FILE, 211);
            lResourceInfo.meState = E_STATE_LOAD_REQUESTED;
            lResourceInfo.meType  = lResourceTuple.meType;
            break;

        case E_STATE_LOAD_REQUESTED:
        case E_STATE_LOADING:
        case E_STATE_LOADED:
        case E_STATE_UNLOAD_CANCELLED:
            break;

        case E_STATE_LOAD_CANCELLED:
            lResourceInfo.meState = E_STATE_LOADING;
            break;

        case E_STATE_UNLOAD_REQUESTED:
            lResourceInfo.meState = E_STATE_LOADED;
            break;

        case E_STATE_UNLOADING:
            lResourceInfo.meState = E_STATE_UNLOAD_CANCELLED;
            break;

        default:
            CGS_FAIL_STREAM_AT("StateLoadingHelper::EnsureResourceIsLoaded: unknown state! Resource "
                               << gGuiResourceIdentifier[luId] << " is in state " << lResourceInfo.meState << "\n",
                               CGS_ARTIST_FILE, 258);
            break;
        }

        if (lResourceInfo.meState != lePreviousState)
        {
            maRequestDirtyList.EraseInstancesOf(luId);
            maRequestDirtyList.Append(luId);
        }

        return lResourceInfo.meState == E_STATE_LOADED;
    }

    // @ 0x824FDD20 -- recount the really-pending unloads (UNLOADING / LOAD_CANCELLED /
    // UNLOAD_REQUESTED), assert the latched count agreed and re-latch it. While ANY unload is
    // pending nothing loads (returns false); otherwise step every tuple and report whether all
    // of them reached LOADED. DWARF BrnGuiCache.cpp:292 luActualUnloadPendingCount, :293 luIndex,
    // :320 lbAllResourcesLoaded, :322 luIndex; the asserts fire at :288 and :308.
    bool StateLoadingHelper::EnsureResourcesAreLoaded(const CgsGui::sResourceTuple* laResourceTuples,
                                                      u32 luNumberOfResources)
    {
        CGS_ASSERT_AT(muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH,
                   "muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH", CGS_ARTIST_FILE, 288);

        u32 luActualUnloadPendingCount = 0;
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState == E_STATE_UNLOADING
                || maResources[luIndex].meState == E_STATE_LOAD_CANCELLED
                || maResources[luIndex].meState == E_STATE_UNLOAD_REQUESTED)
            {
                ++luActualUnloadPendingCount;
            }
        }

        CGS_ASSERT_STREAM_AT(muPendingUnloadCount == luActualUnloadPendingCount,
                             "Pending Unload count does not equal real pending unload count. This is skipable but might crash with out of memory error. Expected unload count: "
                             << muPendingUnloadCount << " Actual unload count: " << luActualUnloadPendingCount << "\n",
                             CGS_ARTIST_FILE, 308);
        muPendingUnloadCount = luActualUnloadPendingCount;

        if (luActualUnloadPendingCount != 0)
        {
            return false;
        }

        bool lbAllResourcesLoaded = true;
        for (u32 luIndex = 0; luIndex < luNumberOfResources; ++luIndex)
        {
            if (!EnsureResourceIsLoaded(laResourceTuples[luIndex]))
            {
                lbAllResourcesLoaded = false;
            }
        }
        return lbAllResourcesLoaded;
    }

    // @ 0x824FDF58 -- step one watched resource's state machine towards UNLOADED
    // (the mirror of EnsureResourceIsLoaded): LOAD_REQUESTED backs out to UNLOADED,
    // LOADING becomes LOAD_CANCELLED (+pending), LOADED becomes UNLOAD_REQUESTED
    // (+pending, after the live-resource and type-consistency asserts),
    // UNLOAD_CANCELLED resumes UNLOADING; the already-unloading states are left
    // alone. Any change re-appends the id to the dirty list. DWARF scopes: luId :365,
    // lResourceInfo :366, lePreviousState :367; the asserts fire at :376 / :380 / :429.
    void StateLoadingHelper::UnloadResource(const CgsGui::sResourceTuple& lResourceTuple)
    {
        u32 luId = lResourceTuple.muId;
        ResourceInfo& lResourceInfo = maResources[luId];
        EResourceState lePreviousState = lResourceInfo.meState;

        switch (lResourceInfo.meState)
        {
        case E_STATE_UNLOADED:
        case E_STATE_LOAD_CANCELLED:
        case E_STATE_UNLOAD_REQUESTED:
        case E_STATE_UNLOADING:
            break;

        case E_STATE_LOADED:
            CGS_ASSERT_AT(lResourceInfo.mpResource != 0, "lResourceInfo.mpResource!=NULL", CGS_ARTIST_FILE, 376);
            CGS_ASSERT_STREAM_AT(lResourceInfo.meType == 23 || lResourceInfo.meType == lResourceTuple.meType,
                       "GuiCache: inconsistent type used for resource Id=" << luId << " (\"" << gGuiResourceIdentifier[luId] << "\")\n",
                       CGS_ARTIST_FILE, 380);
            lResourceInfo.meState = E_STATE_UNLOAD_REQUESTED;
            lResourceInfo.meType  = lResourceTuple.meType;
            IncrementUnloadPending();
            break;

        case E_STATE_UNLOAD_CANCELLED:
            lResourceInfo.meState = E_STATE_UNLOADING;
            break;

        case E_STATE_LOAD_REQUESTED:
            lResourceInfo.meState = E_STATE_UNLOADED;
            break;

        case E_STATE_LOADING:
            lResourceInfo.meState = E_STATE_LOAD_CANCELLED;
            IncrementUnloadPending();
            break;

        default:
            CGS_FAIL_STREAM_AT("StateLoadingHelper::UnloadResource: unknown state! Resource "
                               << gGuiResourceIdentifier[luId] << " is in state " << lResourceInfo.meState << "\n",
                               CGS_ARTIST_FILE, 429);
            break;
        }

        if (lResourceInfo.meState != lePreviousState)
        {
            maRequestDirtyList.EraseInstancesOf(luId);
            maRequestDirtyList.Append(luId);
        }
    }

    // @ 0x824FE258 -- the unload-side mirror of EnsureResourceIsLoaded. The X360 body is
    // the bounds assert (BrnGuiCache.cpp:505, same message text as the load side but with
    // the Unloaded verb), then: if the slot is not already UNLOADED, step it with
    // UnloadResource and report NOT-yet-unloaded; otherwise report unloaded. DWARF
    // :507 lbIsUnloaded, :509 lResourceInfo.
    bool StateLoadingHelper::EnsureResourceIsUnloaded(const CgsGui::sResourceTuple& lResourceTuple)
    {
        CGS_ASSERT_STREAM_AT(lResourceTuple.muId < KU_MAX_RESOURCES_TO_WATCH,
                             "lResourceTuple.muId out of bounds in StateLoadingHelper::EnsureResourceIsUnloaded",
                             CGS_ARTIST_FILE, 505);

        bool lbIsUnloaded;
        const ResourceInfo& lResourceInfo = maResources[lResourceTuple.muId];
        if (lResourceInfo.meState == E_STATE_UNLOADED)
        {
            lbIsUnloaded = true;
        }
        else
        {
            UnloadResource(lResourceTuple);
            lbIsUnloaded = false;
        }
        return lbIsUnloaded;
    }

    // @ 0x824FE330 -- the unload-side mirror of EnsureResourcesAreLoaded. The X360 walks
    // ALL KU_MAX_RESOURCES_TO_WATCH slots first and bails out `false` the moment any of
    // them is mid-LOAD (LOAD_REQUESTED / LOADING) or has a cancelled unload
    // (UNLOAD_CANCELLED) -- i.e. nothing unloads while a load is in flight, the exact
    // counterpart of the load side's pending-unload gate. Only then does it step every
    // tuple and report whether ALL of them reached UNLOADED. (Note the X360 tests the
    // three states directly here; there is no latched counter on this side.)
    bool StateLoadingHelper::EnsureResourcesAreUnloaded(const CgsGui::sResourceTuple* laResourceTuples,
                                                        u32 luNumberOfResources)
    {
        // DWARF BrnGuiCache.cpp:539 int32_t liIndex (both loops), :550 lbAllResourcesUnloaded; the
        // bounds are the DWARF's uint32_t KU_MAX_RESOURCES_TO_WATCH and luNumberOfResources, and ARTIST
        // compares them with the SIGNED forms (cmpwi r9, 0xED at 0x824FE36C, cmpwi r5, 0 at 0x824FE378),
        // which a signed index against an unsigned bound only gives through the conversions below.
        s32 liIndex;
        for (liIndex = 0; liIndex < static_cast<s32>(KU_MAX_RESOURCES_TO_WATCH); ++liIndex)
        {
            if (maResources[liIndex].meState == E_STATE_LOADING
                || maResources[liIndex].meState == E_STATE_UNLOAD_CANCELLED
                || maResources[liIndex].meState == E_STATE_LOAD_REQUESTED)
            {
                return false;
            }
        }

        bool lbAllResourcesUnloaded = true;
        for (liIndex = 0; liIndex < static_cast<s32>(luNumberOfResources); ++liIndex)
        {
            if (!EnsureResourceIsUnloaded(laResourceTuples[liIndex]))
            {
                lbAllResourcesUnloaded = false;
            }
        }
        return lbAllResourcesUnloaded;
    }

    // @ 0x824FE1F8 -- request the unload of every watched slot of the given type
    // that is not already sitting UNLOADED.
    void StateLoadingHelper::UnloadAllResources(CgsGui::ResourceRequestTypes leType)
    {
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState != E_STATE_UNLOADED && maResources[luIndex].meType == leType)
            {
                CgsGui::sResourceTuple lResourceTuple;
                lResourceTuple.muId   = luIndex;
                lResourceTuple.meType = maResources[luIndex].meType;
                UnloadResource(lResourceTuple);
            }
        }
    }

    // @ 0x824EDC20 -- true once every expected apt component registered on the
    // flow layer has been marked initialised. The flow-range assert (cpp:895)
    // streams the offending value on the console; folded static.
    bool StateLoadingHelper::AreAllAptComponentsInitialised(GuiFlow leFlow) const
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 895);

        // ARTIST seeds the result true before the scan (`li r3,1` @0x824EDCE8).
        bool lbAllLoaded = true;
        const ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];
        for (u32 luIndex = 0; luIndex < lpComponentsToWatch->muNumberOfComponentsToWatch; ++luIndex)
        {
            if (!lpComponentsToWatch->mabComponentsLoaded[luIndex])
            {
                lbAllLoaded = false;
                break;
            }
        }
        return lbAllLoaded;
    }

    // @ 0x824EE058 -- zero the flow layer's per-component loaded flags and its
    // expected count (the id list is left to be overwritten by the next register).
    // Flow-range assert as above (cpp:1039).
    void StateLoadingHelper::ClearComponentInitialised(GuiFlow leFlow)
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 1039);

        ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];
        for (u32 luIndex = 0; luIndex < ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH;
             ++luIndex)
        {
            lpComponentsToWatch->mabComponentsLoaded[luIndex] = false;
        }
        lpComponentsToWatch->muNumberOfComponentsToWatch = 0;
    }

    // Stream one watched resource for the cache status dump: its load state, "\t-\t", its
    // resource type, " - ", then its identifier (or "<NULLSTRING>"). The type names follow the
    // console's own resource-type numbering, which carries an APT_MANUAL_LOADING at 5 and so
    // runs one ahead of CgsGui::ResourceRequestTypes from there on; the HD/SD bundle pairs print
    // as one name and the two flash-apt bundles (8, 9) print "Unknown".
    void StateLoadingHelper::AppendResourceInfo(u32 luIndex, CgsDev::StrStream lStream)
    {
        const ResourceInfo& lrResource = maResources[luIndex];

        switch (lrResource.meState)
        {
            case E_STATE_UNLOADED:         lStream << "UNLOADED";         break;
            case E_STATE_LOAD_REQUESTED:   lStream << "LOAD_REQUESTED";   break;
            case E_STATE_LOADING:          lStream << "LOADING";          break;
            case E_STATE_LOAD_CANCELLED:   lStream << "LOAD_CANCELLED";   break;
            case E_STATE_LOADED:           lStream << "LOADED";           break;
            case E_STATE_UNLOAD_REQUESTED: lStream << "UNLOAD_REQUESTED"; break;
            case E_STATE_UNLOADING:        lStream << "UNLOADING";        break;
            case E_STATE_UNLOAD_CANCELLED: lStream << "UNLOAD_CANCELLED"; break;
            default:                       lStream << "Unknown";          break;
        }

        lStream << "\t-\t";

        switch (static_cast<s32>(lrResource.meType))
        {
            case 0:                  lStream << "START";                     break;
            case 1: case 14: case 15: lStream << "BUNDLE";                   break;
            case 2: case 3:          lStream << "APT_BUNDLE";                break;
            case 4:                  lStream << "APT";                       break;
            case 5:                  lStream << "APT_MANUAL_LOADING";        break;
            case 6:                  lStream << "APT_LOADING_SCREEN";        break;
            case 7:                  lStream << "APT_PERSISTENT";            break;
            case 10:                 lStream << "FLAPT_PERSISTENT";          break;
            case 11:                 lStream << "TEXTURE";                   break;
            case 12:                 lStream << "LOCALISED_TEXT";            break;
            case 13:                 lStream << "LOCALISED_TEXT_BUNDLE";     break;
            case 16:                 lStream << "FONTDATA";                  break;
            case 17:                 lStream << "FSM_BUNDLE";                break;
            case 18:                 lStream << "FSM";                       break;
            case 19:                 lStream << "PFX_BUNDLE";                break;
            case 20:                 lStream << "PFX";                       break;
            case 21:                 lStream << "PFX_COLOURCUBE_DICTIONARY"; break;
            case 22:                 lStream << "PFX_COLOURCUBE";            break;
            case 23:                 lStream << "DONE";                      break;
            default:                 lStream << "Unknown";                   break;
        }

        lStream << " - ";

        if (gGuiResourceIdentifier[luIndex] != 0)
        {
            lStream << gGuiResourceIdentifier[luIndex];
        }
        else
        {
            lStream << "<NULLSTRING>";
        }
    }

    // DWARF BrnGuiCache.cpp:1189 (parameters luIndex / leGuiFlow / lbIsUsed / lbIsLoaded / luHash). The slot is
    // in use while the index is below the flow's watch count; an unused slot leaves the two outputs untouched
    // (ARTIST's inlined copy in ShowAptComponentGuiCacheStatus carries the previous row's values across, 0x824F8370..0x824F83A4).
    void StateLoadingHelper::GetAptComponentInfo(u32 luIndex, GuiFlow leGuiFlow, bool* lbIsUsed, bool* lbIsLoaded, u32* luHash)
    {
        if (luIndex >= maComponentsToWatch[leGuiFlow].muNumberOfComponentsToWatch)
        {
            *lbIsUsed = false;
        }
        else
        {
            *lbIsLoaded = maComponentsToWatch[leGuiFlow].mabComponentsLoaded[luIndex];
            *luHash = maComponentsToWatch[leGuiFlow].mauComponentsToWatchIds[luIndex];
            *lbIsUsed = true;
        }
    }

    // @ 0x824F85D8 -- register one component name hash as "expected" on the flow
    // layer. The three X360 asserts are non-gating (the append always runs): the
    // flow-range stream (cpp:784, folded static as above), the capacity check
    // (cpp:789) and the duplicate check (cpp:790, computed through the scan below
    // exactly as the X360 does).
    void StateLoadingHelper::AppendExpectedAptComponent(GuiFlow leFlow, u32 luComponentNameHash)
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 784);

        ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];
        CGS_ASSERT_STREAM_AT(lpComponentsToWatch->muNumberOfComponentsToWatch < ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH,
                             "Component list is full. Consider increasing the size, or are we doing something silly?",
                             CGS_ARTIST_FILE, 789);
        CGS_ASSERT_STREAM_AT(!IsWaitingAptComponent(leFlow, luComponentNameHash),
                             "Appending a component to the list that already exists", CGS_ARTIST_FILE, 790);

        lpComponentsToWatch->mauComponentsToWatchIds[lpComponentsToWatch->muNumberOfComponentsToWatch] = luComponentNameHash;
        lpComponentsToWatch->mabComponentsLoaded[lpComponentsToWatch->muNumberOfComponentsToWatch]     = false;
        ++lpComponentsToWatch->muNumberOfComponentsToWatch;
    }

    // @ 0x824EDB08 -- linear-scan the flow layer's expected component ids for the
    // hash. Flow-range assert as above (cpp:867).
    bool StateLoadingHelper::IsWaitingAptComponent(GuiFlow leFlow, u32 luComponentNameHash) const
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 867);

        const ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];
        for (u32 luIndex = 0; luIndex < lpComponentsToWatch->muNumberOfComponentsToWatch;
             ++luIndex)
        {
            if (lpComponentsToWatch->mauComponentsToWatchIds[luIndex] == luComponentNameHash)
            {
                return true;
            }
        }
        return false;
    }

    // @ 0x824EDEC8 -- consume an Apt ONLOAD trigger. ARTIST scans all three
    // flow watcher blocks and marks every matching component hash. It then binds
    // the Apt reference to a matching controlled component and removes that
    // pending entry by swapping the final entry down into the vacated slot.
    void StateLoadingHelper::MarkAptComponentInitialised(
        const CgsGui::GuiEventAptTriggerPayload* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
                             "Invalid apt trigger event sent to StateLoadingHelper::MarkAptComponentInitialised",
                             CGS_ARTIST_FILE, 988);

        for (s32 liFlow = 0; liFlow < 3; ++liFlow)
        {
            ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[liFlow];
            for (u32 luIndex = 0;
                 luIndex < lpComponentsToWatch->muNumberOfComponentsToWatch;
                 ++luIndex)
            {
                if (lpComponentsToWatch->mauComponentsToWatchIds[luIndex] ==
                    lpEvent->muComponentNameHash)
                {
                    lpComponentsToWatch->mabComponentsLoaded[luIndex] = true;
                }
            }
        }

        for (u32 luIndex = 0; luIndex < muControlledComponentCount; ++luIndex)
        {
            if (muControlledComponentNameHash[luIndex] != lpEvent->muComponentNameHash)
                continue;

            CgsGui::ObjectController* lpController = mpaControlledComponents[luIndex];
            lpController->AttachController(lpEvent->mpComponentRef);
            // ARTIST compares the index with the count itself (cmplw @0x824EE010), so the
            // last entry is always copied down (onto itself when it is the match).
            if (luIndex != muControlledComponentCount)
            {
                muControlledComponentNameHash[luIndex] =
                    muControlledComponentNameHash[muControlledComponentCount - 1];
                mpaControlledComponents[luIndex] = mpaControlledComponents[muControlledComponentCount - 1];
            }
            --muControlledComponentCount;
            break;
        }
    }

    // Append one controller + name-hash pair to the controlled list. The asserts do not gate:
    // a full list is written one past its end, as on the console.
    void StateLoadingHelper::AppendExpectedControlledObject(
        u32 luHashedComponentName, CgsGui::ObjectController* lpObjectController)
    {
        CGS_ASSERT_STREAM_AT(luHashedComponentName != 0, "Invalid name hash", CGS_ARTIST_FILE, 926);
        CGS_ASSERT_STREAM_AT(lpObjectController != 0, "Invliad controller object", CGS_ARTIST_FILE, 927);
        CGS_ASSERT_STREAM_AT(muControlledComponentCount < ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH,
                             "Too many components waiting", CGS_ARTIST_FILE, 928);

        mpaControlledComponents[muControlledComponentCount]       = lpObjectController;
        muControlledComponentNameHash[muControlledComponentCount] = luHashedComponentName;
        ++muControlledComponentCount;
    }

    // @ 0x824FEB58 / @ 0x824FEB50 / @ 0x824FEBB0 / @ 0x824EE7A8 / @ 0x824EE528 --
    // the GuiCache faces of the helpers above (X360: `addi r3,r3,8` + tail-branch
    // into the embedded watcher at +0x8).
    bool GuiCache::EnsureResourcesAreLoaded(const CgsGui::sResourceTuple* lpResources, u32 luCount)
    {
        return mStateLoadingHelper.EnsureResourcesAreLoaded(lpResources, luCount);
    }

    bool GuiCache::EnsureResourceIsLoaded(const CgsGui::sResourceTuple& lResource)
    {
        return mStateLoadingHelper.EnsureResourceIsLoaded(lResource);
    }

    // @ 0x824FEBB8 / @ 0x824FEBC0 -- both are literally `addi r3,r3,8` + tail-branch into
    // the embedded watcher, i.e. the same two-instruction face as the load pair above.
    bool GuiCache::EnsureResourceIsUnloaded(const CgsGui::sResourceTuple& lResource)
    {
        return mStateLoadingHelper.EnsureResourceIsUnloaded(lResource);
    }

    bool GuiCache::EnsureResourcesAreUnloaded(const CgsGui::sResourceTuple* lpResources, u32 luCount)
    {
        return mStateLoadingHelper.EnsureResourcesAreUnloaded(lpResources, luCount);
    }

    // @ 0x824FEB60 -- the single-tuple GuiCache face, and the same two-instruction shape as
    // the four above: `addi r3, r3, 8` + `b BrnGui__StateLoadingHelper__UnloadResource`.
    // The tail-branch leaves r4 (the sResourceTuple reference) untouched, which is why the
    // IDA pseudocode shows only one parameter -- the DWARF signature (BrnGuiCache.h:638,
    // `void UnloadResource(const sResourceTuple&)`) is the attested one, and the +8 is
    // mStateLoadingHelper. PreRaceFlyByState::OnLeave is the caller
    // (BrnPreRaceFlyBy_wJ_02.cpp:324 / :334).
    void GuiCache::UnloadResource(const CgsGui::sResourceTuple& lResource)
    {
        mStateLoadingHelper.UnloadResource(lResource);
    }

    void GuiCache::UnloadResources(const CgsGui::sResourceTuple* lpResources, u32 luCount)
    {
        for (u32 luResource = 0; luResource < luCount; ++luResource)
            mStateLoadingHelper.UnloadResource(lpResources[luResource]);
    }

    // @ 0x824ED6C0 -- StateLoadingHelper::GetLoadedResource. The id -> loaded-asset lookup:
    //     if (luId >= 0xED) assert;                       ; 0xED == 237 == KU_MAX_RESOURCES_TO_WATCH
    //     v4 = 12 * luId + this;                          ; ResourceInfo stride 12 {state,type,ptr}
    //     if (!*(v4 + 8)) assert("maResources[luId].mpResource!=NULL");
    //     return *(v4 + 8);
    // Both asserts are the console's own (BrnGuiCache.cpp:345 / :346).
    //
    // ⭐ This is the whole of the "resource id -> asset" binding. The id is an index into
    // maResources, and maResources[id].mpResource is filled by the resource module's LOADED
    // notification -- so an id only resolves if something ASKED for it first
    // (EnsureResourceIsLoaded on a matching sResourceTuple). It was declared and never
    // defined, which is why BrnNetworkPlayerImageRenderer could not link.
    const void* StateLoadingHelper::GetLoadedResource(u32 luId) const
    {
        CGS_ASSERT_AT(luId < KU_MAX_RESOURCES_TO_WATCH,
                   "(luId >= 0) && (luId < KU_MAX_RESOURCES_TO_WATCH)", CGS_ARTIST_FILE, 345);
        CGS_ASSERT_AT(maResources[luId].mpResource != 0, "maResources[luId].mpResource!=NULL", CGS_ARTIST_FILE, 346);
        return maResources[luId].mpResource;
    }

    // @ 0x824EE520 -- the GuiCache face: `return StateLoadingHelper::GetLoadedResource(this + 8);`
    void* GuiCache::GetLoadedResource(u32 luId) const
    {
        // DWARF BrnGuiCache.h:858 declares GuiCache's accessor as `void *` over StateLoadingHelper's `const void *`
        // (h:176): the qualifier is dropped here so the callers take a mutable Texture2D* with no cast of their own.
        return const_cast<void*>(mStateLoadingHelper.GetLoadedResource(luId));
    }

    void GuiCache::UnloadAllResources(CgsGui::ResourceRequestTypes leType)
    {
        mStateLoadingHelper.UnloadAllResources(leType);
    }

    bool GuiCache::AreAllAptComponentsInitialised(GuiFlow leFlow) const
    {
        return mStateLoadingHelper.AreAllAptComponentsInitialised(leFlow);
    }

    void GuiCache::ClearExpectedAptComponentList(GuiFlow leFlow)
    {
        mStateLoadingHelper.ClearComponentInitialised(leFlow);
    }

    // s32 GuiCache::GetOnlinePlayerCount() const (DWARF h:918): header-inline (BrnGuiCache.h).

    // ARTIST 0x824EE530: `addi r3,r3,8` and a tail call into the helper (ImageGalleryState @0x82484720 and
    // FBurnMainHudState @0x82475328 drive it).
    void GuiCache::SetExpectedAptComponentList(GuiFlow leFlow,
                                               const u32* lpauComponentNameHashes,
                                               u32 luCount)
    {
        mStateLoadingHelper.SetExpectedAptComponentList(leFlow, lpauComponentNameHashes, luCount);
    }

    namespace
    {
        // The 12-byte payload GuiEventStopMode (id 322) carries -- GameBridgeGameStateToX's copy of
        // the action-39 StopModeAction (GameBridgeGameStateToX_EventFlowGuiEvents.cpp, StopModeWire322:
        // +0x00 <- action+0x00, +0x04 <- action+0x0C, +0x08 <- action+0x11, +0x09 <- +0x12, +0x0A <-
        // +0x13). Field identities are the PRODUCER's (SendModeStopMessages @0x8234BEC0): the stopped
        // mode, miNumUnsucessfulGameModeAttempts, lbTimedOut, "no network rounds remaining", and
        // mbModeStartFromRegionEnabled. BrnGuiDemangledEventTypes.h's GuiEventStopMode is the 12-byte
        // GuiEvent<322> HEADER shell every consumer reads past; the two other consumers
        // (BrnInGame.cpp case 322, BrnShowtimeInstantResults.cpp KI_EVENT_STOP_MODE) read the same
        // bytes at +9 / +10 off a raw cursor.
        struct GuiEventStopModePayload
        {
            s32 meGameModeType;                     // +0x00
            s32 miNumConsecutiveLosses;             // +0x04 (DWARF BrnGuiEventTypeDefs.h:662)
            u8  mbTimedOut;                         // +0x08
            u8  mbNoRoundsRemaining;                // +0x09
            u8  mbModeStartedFromRegion;            // +0x0A
            u8  muPad0B;                            // +0x0B
        };
        CGS_STATIC_ASSERT((sizeof(GuiEventStopModePayload) == 12),
                      "X360 AddGuiEvent<GuiEventStopMode> posts 12 bytes (id 322)");

        // The 12-byte payload GUI event 204 carries -- the sat-nav event-filter pair. Producer:
        // FBurnMainHudState::Enable/DisableSatNavEventsFilter (BrnFBurnMainHudState.cpp, its
        // GuiEvent204 record: display type, mode filter, show byte). Case 204 below reads the
        // filter word (+4) and the show byte (+8); the display type (+0) is the custom-renderer
        // path's, not the cache's.
        struct GuiEventSatNavEventFilterPayload
        {
            s32 miDisplayType;   // +0x00
            s32 miModeFilter;    // +0x04  -> meSatNavEventFilter (+0x8034)
            bool mbShow;         // +0x08  -> mbSatNavEventFilterEnabled (+0x8038)
            u8  mau8Pad[3];      // +0x09
        };
        CGS_STATIC_ASSERT((sizeof(GuiEventSatNavEventFilterPayload) == 12),
                      "GUI event 204 rides a 12-byte record (GuiEvent<204>(12, 12) at the producer)");

        // The three network roster records BrnGameModule::BridgeNetworkToGui posts every frame
        // (GameBridgeNetworkToX.cpp builds them at these record offsets). This TU cannot include
        // BrnGuiDemangledEventTypes.h, where the ids are declared opaque, so the fields the
        // cache reads are named here.
        //
        // GUI 243 GuiEventNetworkPlayerList, 168 bytes: one {player id, name} pair per player
        // (20-byte stride), then the count and the total player count.
        struct GuiEventNetworkPlayerListPayload
        {
            struct PlayerNameInfo
            {
                BrnNetwork::NetworkPlayerID mPlayerID;     // +0x00
                CgsNetwork::PlayerName      mPlayerName;   // +0x04
            };
            PlayerNameInfo maPlayerNameInfo[8];            // +0x00 (stride 20)
            s32            miNumPlayers;                   // +0xA0
            s32            miTotalNumberPlayers;           // +0xA4
        };
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkPlayerListPayload::PlayerNameInfo) == 20),
                      "the id-243 roster row is 20 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkPlayerListPayload) == 168),
                      "AddGuiEvent<GuiEventNetworkPlayerList> posts 168 bytes (id 243)");

        // GUI 245 GuiEventNetworkPlayerStatus, 2544 bytes: the eight in-game player records,
        // the count, the game name and the local-player-is-host byte.
        struct GuiEventNetworkPlayerStatusPayload
        {
            BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData maPlayerInfo[8]; // +0x000 (stride 312)
            s32  miNumPlayers;                             // +0x9C0
            char macGameName[36];                          // +0x9C4
            bool mbLocalPlayerIsHost;                      // +0x9E8
            u8   mau8Pad[7];                               // +0x9E9
        };
        CGS_STATIC_ASSERT((sizeof(BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData) == 312),
                      "the in-game player record stride is 312 bytes");
        CGS_STATIC_ASSERT((offsetof(GuiEventNetworkPlayerStatusPayload, miNumPlayers) == 0x9C0),
                      "id-245 count @+0x9C0");
        CGS_STATIC_ASSERT((offsetof(GuiEventNetworkPlayerStatusPayload, macGameName) == 0x9C4),
                      "id-245 game name @+0x9C4");
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkPlayerStatusPayload) == 2544),
                      "AddGuiEvent<GuiEventNetworkPlayerStatus> posts 2544 bytes (id 245)");

        // GUI 239 GuiEventRaceDistanceRemaining, 144 bytes (BridgeGameStateToGui). The cache
        // reads only the eliminated bytes at +0x80.
        struct GuiEventRaceDistanceRemainingPayload
        {
            CgsID maCarId[8];                              // +0x00
            f32   mafDistanceToFinish[8];                  // +0x40
            s32   maiOnlineStuntScore[8];                  // +0x60
            bool  mabPlayerEliminated[8];                  // +0x80
            bool  mabValid[8];                             // +0x88
        };
        CGS_STATIC_ASSERT((offsetof(GuiEventRaceDistanceRemainingPayload, mabPlayerEliminated) == 0x80),
                      "id-239 eliminated bytes @+0x80");
        CGS_STATIC_ASSERT((sizeof(GuiEventRaceDistanceRemainingPayload) == 144),
                      "AddGuiEvent<GuiEventRaceDistanceRemaining> posts 144 bytes (id 239)");

        // The GuiEventNetworkLobbyPlayerList record (id 244) is 456 bytes.
        const s32 KI_NETWORK_LOBBY_PLAYER_LIST_SIZE = 456;
    }

    // ARTIST 0x825062C0. Resolve at most two parent levels, as the console
    // does for paint/livery variants, using the GUI's loaded vehicle list.
    CgsID GuiCache::GetOriginalCarId(CgsID lCarId)
    {
        CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController != NULL", CGS_ARTIST_FILE, 3164);
        if (mpWorldDataController == 0)
            return lCarId;
        const BrnResource::VehicleList* lpVehicleList = mpWorldDataController->GetVehicleList();
        CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList != NULL", CGS_ARTIST_FILE, 3171);
        // DWARF cpp:3070..3096 locals lpVehicleList / lpVehicleListEntry / lParentCarId / lpParentVehicleListEntry /
        // lParentOfParentCarId. ARTIST 0x8250636C reads the entry's parent id once (ld r30,8(r3)) and tests it.
        const BrnResource::VehicleListEntry* lpVehicleListEntry = lpVehicleList->GetVehicleData(lCarId);
        if (lpVehicleListEntry == 0)
            return lCarId;
        const CgsID lParentCarId = lpVehicleListEntry->GetParentId();
        if (lParentCarId == 0)
            return lCarId;
        const BrnResource::VehicleListEntry* lpParentVehicleListEntry = lpVehicleList->GetVehicleData(lParentCarId);
        CGS_ASSERT_AT(lpParentVehicleListEntry != 0, "lpParentVehicleListEntry != NULL", CGS_ARTIST_FILE, 3190);
        // ARTIST 0x825063AC..0x825063B8 loads the grandparent id straight into the return register and replaces it
        // with the parent id when zero.
        CgsID lParentOfParentCarId = lpParentVehicleListEntry->GetParentId();
        if (lParentOfParentCarId == 0)
            lParentOfParentCarId = lParentCarId;
        return lParentOfParentCarId;
    }

    void GuiCache::RecEvent(const CgsModule::Event* lpEvent, s32 liEventId, s32 liEventSize)
    {
        switch (liEventId)
        {
        case 199:
            // [hud H3b tracking slice 2026-08-25] X360 case 199 @0x8250DDF0: the per-frame
            // GuiEventUpdateSatNav icon array (count @+0x900, clamped to 48). The PLAYER
            // arm (icon type 0) is THE producer of the mv4WorldCameraPosition block the
            // whole sat-nav view chain reads -- gated on the case-376 pair being live and
            // the case-207 used byte (IsActiveRaceCarIndexUsed).
            // ⭐⭐ [minimap blips, issue #9, 2026-09-07] the DRIVE-THRU arm (icon types 7 / 9 / 10 /
            // 11 / 12 -- note 8 CAR_PARK is NOT in the console's case list and is dropped here
            // too) IS LANDED below, with its producer: GameStateModule::SendSetUpAllDriveThrusMessage
            // -> action 45 -> the bridge's case-45 arm -> this event. The old note blamed the
            // world route-information bridge; that function is the sat-nav ROUTE LINE producer
            // (event 211) and never carried a drive-thru icon.
            {
                const BrnGui::GuiEventUpdateSatNav* lpSatNavEvent =
                    reinterpret_cast<const BrnGui::GuiEventUpdateSatNav*>(lpEvent);
                s32 liNumIcons = lpSatNavEvent->miNumIcons;              // @+0x900
                if (liNumIcons >= BrnGui::GuiEventUpdateSatNav::KI_MAX_SAT_NAV_ICONS)
                    liNumIcons = BrnGui::GuiEventUpdateSatNav::KI_MAX_SAT_NAV_ICONS;

                for (s32 liIcon = 0; liIcon < liNumIcons; ++liIcon)
                {
                    const BrnGui::GuiEventUpdateSatNav::SatNavIconInfo& lrIcon =
                        lpSatNavEvent->maIconInfo[liIcon];

                    switch (lrIcon.GetIconType())
                    {
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:
                        if (mGuiPlayerInfo.mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                            IsActiveRaceCarIndexUsed(mGuiPlayerInfo.mePlayerActiveRaceCarIndex) == true)
                        {
                            mGuiPlayerInfo.mv3PlayerCarPosition = Vector3(lrIcon.GetPositionLane().mV);   // stvx +19168
                            mGuiPlayerInfo.mfRotation    = lrIcon.GetRotation();       // +19220 (lfs icon+24)
                            mGuiPlayerInfo.meCurrentCounty = lrIcon.GetCounty();   // +19224
                            mGuiPlayerInfo.meCurrentDistrict = lrIcon.GetDistrict(); // +19228
                        }
                        break;
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNKYARD:     // 7
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_BODYSHOP:     // 9
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_GAS_STATION:  // 10
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PAINT_SHOP:   // 11
                    case BrnGui::GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_TIRE_SHOP:    // 12
                    {
                        typedef BrnGui::GuiEventUpdateSatNav::SatNavIconInfo SatNavIconInfo;
                        const s32 KI_MAX_DRIVE_THRUS_IN_THE_WORLD =
                            static_cast<s32>(sizeof(maDriveThroughInfo) / sizeof(maDriveThroughInfo[0]));   // 46
                        CGS_ASSERT_AT(miNumDriveThroughs < KI_MAX_DRIVE_THRUS_IN_THE_WORLD,
                                   "miNumDriveThroughs < (static_cast<const int32_t>(KI_MAX_DRIVE_THRUS_IN_THE_WORLD))", CGS_ARTIST_FILE, 1603);
                        if (miNumDriveThroughs >= KI_MAX_DRIVE_THRUS_IN_THE_WORLD)
                        {
                            break;
                        }

                        bool lbIsNew = true;
                        for (s32 liStored = 0; liStored < miNumDriveThroughs; ++liStored)
                        {
                            if (maDriveThroughInfo[liStored].GetCgsId() == lrIcon.GetCgsId())
                            {
                                lbIsNew = false;
                                break;
                            }
                        }
                        if (!lbIsNew)
                        {
                            break;
                        }

                        SatNavIconInfo& lrStored = maDriveThroughInfo[miNumDriveThroughs];
                        lrStored = lrIcon;   // the whole 48-byte record

                        for (s32 liEntry = 0; liEntry < MapIconManager::KI_HACKED_DRIVETHROUGH_POSITIONS_COUNT; ++liEntry)
                        {
                            if (MapIconManager::KA_HACKED_DRIVETHROUGH_IDS[liEntry] == lrIcon.GetCgsId())
                            {
                                lrStored.SetPositionLane(MapIconManager::KAV_HACKED_DRIVETHROUGH_POSITIONS[liEntry]);
                            }
                        }

                        ++miNumDriveThroughs;
                        break;
                    }

                    default:
                        // (rival/network icons are read straight off the record by the
                        // renderer's icon pass; the cache stores nothing for them here.)
                        break;
                    }
                }
            }
            break;

        case 201:
        {
            // GuiEventHideDriveThru: find the drive-thru row carrying the event's CgsID (whole
            // 64-bit compare) and hide its map icon. An id with no row is ignored.
            CgsID lDriveThruId;
            std::memcpy(&lDriveThruId, lpEvent, sizeof(lDriveThruId));
            for (s32 liDriveThrough = 0; liDriveThrough < miNumDriveThroughs; ++liDriveThrough)
            {
                if (maDriveThroughInfo[liDriveThrough].GetCgsId() == lDriveThruId)
                {
                    maDriveThroughInfo[liDriveThrough].SetHiddenDriveThru(true);

                    break;
                }
            }
            break;
        }

        case 203:
            // X360 case 203 @0x8250DDF0: `memcpy(this + 22160, payload, 8416)` -- 22160 == 0x5690,
            // mCachedEventStarts (DWARF h:1714), and 8416 == the whole GuiEventUpdateEventStarts
            // (the game state's SetUpAllEventStartsInterface, queued with no GuiEvent header in
            // front of it: see BrnGuiEventTypeDefs.h for the asm that settles that). THIS ARM IS
            // WHAT SILENCES "Unable to find event start with event id: ": the GetEventStartInfoFrom*
            // lookups walk what it copies in.
            mCachedEventStarts = *reinterpret_cast<const BrnGui::GuiEventUpdateEventStarts*>(lpEvent);
            break;

        case 207:   // DWARF cpp:1654 lpRaceCarInfo; ARTIST copies the 240-byte record (0x8250E4A4)
            mRaceCarInfo = *reinterpret_cast<const GuiRaceCarInfoEvent*>(lpEvent);
            break;

        case 208:
            // ARTIST 8250E4C4 copies 656 bytes to mTrafficCarInfo. The jump
            // table subtracts four from the event id before indexing.
            mTrafficCarInfo = *reinterpret_cast<const GuiTrafficCarInfoEvent*>(lpEvent);
            break;

        case 210:
            // ARTIST 8250E4E4 copies the complete 1040-byte sign array.
            mVisibleOverheadSignArray =
                reinterpret_cast<const GuiOverheadSignInfoEvent*>(lpEvent)->mVisibleOverheadSignArray;
            break;

        // GUI 108 GuiEventOnlineTimeout: a timeout is pending while the posted time is not
        // negative (`fcmpu` + `bge`, so a NaN counts as pending).
        case 108:
            mbOnlineTimeoutPending = !(*reinterpret_cast<const f32*>(lpEvent) < 0.0f);   // +0x13B5C
            break;

        // ---- X360 case 237 (GuiGameModeStarted): `*(a1 + 40980) = 0` -- the mode is PLAYING, so
        // the "prepared for mode start" window closes. RaceMainHudState::UpdateWFInit reads this
        // through IsEventPreparedForModeStart() to decide whether a (re)entry must wait for the
        // countdown GO; with the flag down, an unpause mid-race reveals the HUD at once.
        case 237:
            mbEventPreparedForModeStart = false;   // stb 0, +0xA014
            break;

        case 166:   // ARTIST 0x8250E554: the landmark half-word of the payload.
            mCurrentLandmarkIndex = *reinterpret_cast<const BrnGameState::LandmarkIndex*>(
                reinterpret_cast<const u8*>(lpEvent) + 4);
            break;

        case 169:
            // ADDITIVE (HUD H1 wave, 2026-08-25). X360 case 169 @0x8250DDF0 (h1_dump.txt):
            // three word copies of the GuiEventChangeDistrict record into the marker source
            // words. BOTH producers route here -- the game bridge's fresh region change
            // (consumed byte 0) and FBurnMainHudState's own consumed-marking write-back
            // (the state calls RecEvent directly with the byte set).
            {
                mCachedDistrictEvent = *reinterpret_cast<const BrnGui::GuiEventChangeDistrict*>(lpEvent);
            }
            break;

        // GUI 239 GuiEventRaceDistanceRemaining: the per-car eliminated bytes.
        case 239:
        {
            const GuiEventRaceDistanceRemainingPayload* lpDistance =
                reinterpret_cast<const GuiEventRaceDistanceRemainingPayload*>(lpEvent);
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                maOnlinePlayerEliminated[liIndex] = lpDistance->mabPlayerEliminated[liIndex];
            }
            break;
        }

        case 170:
        {
            const GuiEventSetAvailablePresetRaces* lpRaces =
                reinterpret_cast<const GuiEventSetAvailablePresetRaces*>(lpEvent);
            miNumPresetRaces = lpRaces->miNumPresetRaces;
            CGS_ASSERT_AT(miNumPresetRaces >= 0 && miNumPresetRaces <= 6,
                       "miNumPresetRaces >= 0 && miNumPresetRaces <= KI_MAX_RACES_AT_LANDMARK", CGS_ARTIST_FILE, 1786);
            // Only the live rows are copied. The original refresh reads row0 even at count0.
            std::memcpy(maPresetRaces, lpRaces->maPresetRaces,
                        static_cast<size_t>(miNumPresetRaces) * sizeof(PresetRace));
            // DWARF cpp:3811 takes `const LandmarkIndex*`; the committed layouts spell these arrays u16 (same 2 bytes,
            // see the declaration), hence the view at each call.
            UpdateTrackerInfo(reinterpret_cast<const BrnGameState::LandmarkIndex*>(
                                  lpRaces->maPresetRaces[0].GetLandmarkIndexArray()),
                              lpRaces->maPresetRaces[0].GetNumLandmarks());
            break;
        }

        case 14:
            mStateLoadingHelper.OnLoadNotification(
                reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent));
            break;

        case 16:
            mStateLoadingHelper.OnUnloadNotification(
                reinterpret_cast<const CgsGui::GuiEventUnloadNotification*>(lpEvent));
            break;

        case 21:
        {
            const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
                reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
            if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
                mStateLoadingHelper.MarkAptComponentInitialised(lpTrigger);
            break;
        }

        case 147:
            // [hud H3b tracking slice 2026-08-25] X360 case 147 @0x8250DDF0 (h1_dump.txt):
            // the three HUD words {speed, rpm, gear} -> +19208/+19212/+19216. The producer
            // is the bridge's GuiEventUpdateHud post; the satnav component's GuiPlayerInfo
            // view reads miPlayerSpeedMph (@+0x4B08) for its view-distance/zoom math.
            {
                const BrnGui::GuiEventUpdateHud* lpHudEvent =
                    reinterpret_cast<const BrnGui::GuiEventUpdateHud*>(lpEvent);
                mGuiPlayerInfo.miPlayerMPH = lpHudEvent->miPlayerMPH;   // +19208
                mGuiPlayerInfo.miPlayerRPM      = lpHudEvent->miPlayerRPM;   // +19212
                mGuiPlayerInfo.miPlayerGear     = lpHudEvent->miPlayerGear;  // +19216, full signed word
            }
            break;

        // ---- the network arms: the online roster, the game params and the connection state ----
        // The first sub-switch (ids 4..243, rebased by -4) carries 44 / 58 / 108 / 239 / 240 / 243,
        // id 244 is tested on its own before it, and the second sub-switch (rebased by -0xF5)
        // carries 245 / 257 / 273 / 320.

        // GUI 243 GuiEventNetworkPlayerList: the pre-game roster. Latch the two counts, clear all
        // eight in-game player records, then seed one record per listed player with its name and
        // network id and no race car yet (id 245 fills in the rest by id).
        case 243:
        {
            CGS_ASSERT_AT(lpEvent != 0, "lpNetworkPlayerList", CGS_ARTIST_FILE, 1953);
            const GuiEventNetworkPlayerListPayload* lpNetworkPlayerList =
                reinterpret_cast<const GuiEventNetworkPlayerListPayload*>(lpEvent);

            miOnlinePlayerCount  = lpNetworkPlayerList->miNumPlayers;                            // +0xAC74 <- +0xA0
            miTotalNumberPlayers = lpNetworkPlayerList->miTotalNumberPlayers;                    // +0xAC78 <- +0xA4
            // DWARF cpp:1897 liIndex, shared by both loops; it lists no element pointer or reference (D20), so every
            // use subscripts the arrays.
            s32 liIndex;
            for (liIndex = 0; liIndex < 8; ++liIndex)
            {
                maPlayerInfo[liIndex].Clear();
            }
            for (liIndex = 0; liIndex < miOnlinePlayerCount; ++liIndex)
            {
                std::memcpy(&maPlayerInfo[liIndex].mPlayerName,
                            &lpNetworkPlayerList->maPlayerNameInfo[liIndex].mPlayerName,
                            sizeof(maPlayerInfo[liIndex].mPlayerName));
                maPlayerInfo[liIndex].meActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                maPlayerInfo[liIndex].mNetworkPlayerID     = lpNetworkPlayerList->maPlayerNameInfo[liIndex].mPlayerID;
            }
            break;
        }

        case 26: // ARTIST 0x8250E768: cache the frame delta and game time.
            mTimeInfo = *reinterpret_cast<const CgsGui::GuiEventTimeInfo*>(lpEvent);
            break;

        // GUI 58: the game launched -- nobody is disconnected or eliminated yet.
        case 58:
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                maOnlinePlayerDisconnected[liIndex] = false;
            }
            for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leIndex++)
            {
                maOnlinePlayerEliminated[leIndex] = false;
            }
            break;

        // ================================================================================
        // ⭐⭐⭐ [A9 mode-type arm 2026-08-27] THE MODE-START SEED -- and THE writer of
        // meGameModeType (+0x9E58).
        //
        // X360 GuiCache::RecEvent @0x8250DDF0, `jumptable 8250DE3C case 89` @0x8250E7E0
        // (the first sub-switch rebases by -4, so jump-table case N == GUI event id N + 4;
        // 89 + 4 == 93 == GuiEventPrepareForModeStart). Producer:
        // BrnGame::TranslateEventFlowGameActionToGuiEvent's case-23 arm
        // (GameBridgeGameStateToX_EventFlowGuiEvents.cpp:509), mounted and called.
        //
        // ⛔ WHY THIS ARM IS THE #1 BLOCKER IT IS. meGameModeType had NO writer anywhere in
        // src before this. It is the switch variable of EventInfoComponent::Update
        // @0x82435430 (`if (lpCache->GetGameMode() == meCurrentEventType) switch (...)`), the
        // gate RaceMainHudState::SetupEventInfo @0x82474A60 seeds the component's event type
        // from, and the mode word RecEvent's OWN case-424 and case-428 arms assert against.
        // With it stuck at 0 the stunt readout could never reach its case 7 -- the whole
        // score / timer / multiplier column rendered blank no matter what the producers did.
        // ================================================================================
        case 93:
        {
            const BrnGui::GuiEventPrepareForModeStart* lpPrepare =
                reinterpret_cast<const BrnGui::GuiEventPrepareForModeStart*>(lpEvent);

            // ---- the mode identity (@0x8250E7E4..0x8250E8F0) --------------------------
            meGameModeType = lpPrepare->meGameModeType;              // stw  +0x9E58
            muEventID      = lpPrepare->muEventJunctionID;           // stw  +0x9E5C
            muJunctionID   = lpPrepare->muJunctionID;                // stw  +0x9E60

            // `li r8, 3` @0x8250E7E8 -- the medal target is seeded to the console's literal
            // 3 (E_CURRENT_MEDAL_TARGET_TIME_NONE); RecEvent's case-424 arm overwrites it
            // every frame from ScoringOutputInterface::meCurrentMedalTarget.
            meCurrentMedalTarget = 3;                                // stw  +0x9F28

            // `lbz 0x90(payload) ; stb 0x4B4C` @0x8250E8FC/0x8250E904. The SAME byte this arm
            // gates its own online tail on, five statements down.
            mbOnlineStartInProgress = lpPrepare->mbIsOnline;  // stb  +0x4B4C

            // ---- the timers + the medal score targets --------------------------------
            // ⚠️ mfEventTime and mfTargetTime take the SAME payload word (+0x84,
            // GameModeParams::mfModeTimeLimit): @0x8250E90C `lfs f13, 0x84(r11)` -> +0x9F2C
            // and @0x8250E91C `lfs f13, 0x84(r30)` -> +0x9F30. Not a transcription slip --
            // at mode start the elapsed clock IS the full limit, and case 424 then drives
            // the two apart every frame.
            mfEventTime  = lpPrepare->mfModeTimeLimit;               // stfs +0x9F2C
            mfTargetTime = lpPrepare->mfModeTimeLimit;               // stfs +0x9F30
            // Highest medal first: [0] gold (+0x80), [1] silver (+0x7C), [2] bronze (+0x78).
            mafTargetScores[0] = lpPrepare->mfNeedForGold;           // stfs +0x9F34
            mafTargetScores[1] = lpPrepare->mfNeedForSilver;         // stfs +0x9F38
            mafTargetScores[2] = lpPrepare->mfNeedForBronze;         // stfs +0x9F3C
            // (mafTargetScores[3] @+0x9F40 is NOT written by this arm.)

            // ---- the "nothing scored yet" reset run (r29 == -1 throughout) ------------
            miTakedownsCurrent            = -1;                      // stwx +0x9FBC
            // flt_820037C8, read from the image rodata at VA 0x820037C8: BF 80 00 00 == -1.0f.
            // The NEGATIVE sentinel is load-bearing: RecEvent's case-424 arm only lifts the
            // cached distance back to 0.0f when it has gone negative.
            mfDistanceInEvent             = -1.0f;                   // stfsx +0x9F48
            miScoreCurrent                = -1;                      // stwx +0x9FC4
            miScoreTarget                 = -1;                      // stwx +0x9FC8
            miScoreCombo                  = -1;                      // stwx +0x9FCC
            miComboMultiplier             = -1;                      // stwx +0x9FD0
            miPursuitRivalDamageLeft_9FE8 = -1;                      // stwx +0x9FE8

            // ---- the per-mode scalars carried straight off the wire -------------------
            miPursuitRivalTotalDamage = lpPrepare->miPursuitRivalTotalDamage;  // stwx +0x9FEC
            mPursuedCarID             = lpPrepare->mPursuedCarId;              // stdx +0x9FE0 (8B)
            // BYTE store on the console (`lbz 0x8C ; stbx 0x9FB8`) into a u8 member -- see
            // the width correction on muCheckpointsInEvent in BrnGuiCache.h.
            muCheckpointsInEvent      = lpPrepare->mu8CheckpointCount;         // stbx +0x9FB8
            miCheckpointReached       = 0;                                     // stwx +0x9FB4
            // ⚠️ SIGN-EXTENDED, not zero-extended: `lbz r11, 0x8F(r30) ; extsb r11, r11 ;
            // stwx r11, r31, r19` @0x8250E97C..0x8250E984. A road-rage threshold of 0xFF on
            // the wire means -1 ("no target"), which a zero-extending read would turn into
            // 255 takedowns.
            miTakedownTarget          = lpPrepare->mi8RoadRageThreshold;       // extsb + stwx +0x9FC0
            miOpponentsInEvent        = static_cast<s8>(lpPrepare->mu8CarCount); // stbx +0x9F44

            // Every mode start forgets the previous online post-event record.
            mOnlinePostEventData.Clear();

            mbEventPreparedForModeStart = true;                      // stbx +0xA014 (r20 == 1)
            mbOnlineTimeoutPending      = false;                     // stbx +0x13B5C (r24 == 0)
            // @0x8250E9B8..0x8250E9C8: `addi r11, r31, 0x4B7C ; mtctr 8 ; stw ; addi 4 ; bdnz`.
            for (s32 liLane = 0; liLane < 8; ++liLane)
                maiCheckpointReached[liLane] = 0;

            // ---- the checkpoint tables (@0x8250E9CC..0x8250EA98) ----------------------
            // Copy the wire's live entries, then fill the remainder of BOTH tables up to
            // KI_MAX_LANDMARKS_IN_MODE. Nothing is written at all when the count is zero --
            // the console guards the whole block on it.
            if (lpPrepare->mu8CheckpointCount != 0)
            {
                const s32 KI_MAX_LANDMARKS_IN_MODE = 16;   // `cmplwi r11, 0x10` @0x8250E9E4
                CGS_ASSERT_AT(static_cast<s32>(lpPrepare->mu8CheckpointCount) <= KI_MAX_LANDMARKS_IN_MODE,
                           "lpGuiEventPrepareForModeStart->muCheckpointsInEvent <= KI_MAX_LANDMARKS_IN_MODE", CGS_ARTIST_FILE, 2094); // cpp:2094

                s32 liCheckpoint = 0;
                for (; liCheckpoint < static_cast<s32>(lpPrepare->mu8CheckpointCount); ++liCheckpoint)
                {
                    maCheckpointLandmarks[liCheckpoint] = lpPrepare->mau16CheckpointLandmark[liCheckpoint]; // sth +0x9F54
                    maCheckpointDistricts[liCheckpoint] = lpPrepare->maiCheckpointDistrict[liCheckpoint];   // stw +0x9F74
                }
                for (; liCheckpoint < KI_MAX_LANDMARKS_IN_MODE; ++liCheckpoint)
                {
                    maCheckpointLandmarks[liCheckpoint] = 0;    // `sth 0`
                    maCheckpointDistricts[liCheckpoint] = 18;   // `stw 18` == BrnWorld::E_DISTRICT_INVALID
                }
            }

            if (mbOnlineStartInProgress)
            {
                // ---- the ONLINE tail (@0x8250EAA8..) ---------------------------------
                miOnlineRoundIndex = lpPrepare->miCurrentRound;      // stw +0xA7FC
                CGS_ASSERT_AT(miOnlineRoundIndex >= 0 && static_cast<u32>(miOnlineRoundIndex) < 10u,
                           "miRoundIndex>=0 && uint32_t(miRoundIndex)<BrnGameState::GameStateModuleIO::"
                           "KU_MAX_ONLINE_ROUNDS_IN_MODE", CGS_ARTIST_FILE, 2115);        // cpp:2115 (`cmplwi r11, 0xA`)

                // ARTIST 8250EAE8..EB04 indexes the 44-byte round record.
                UpdateTrackerInfo(&mGameOptions.maEvents[miOnlineRoundIndex]);

                // ARTIST 0x8250EB0C..0x8250EBDC: the race modes 10 and 11 head for the round's first landmark.
                if (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE
                    || meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 2126);
                    mEventDestinationLandmarkIndex = mGameOptions.maEvents[miOnlineRoundIndex].GetLandmark(0);
                    const BrnTrigger::Landmark* lpLandmark =
                        mpWorldDataController->GetLandmarkInfoFromIndex(mEventDestinationLandmarkIndex);
                    CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_FILE, 2129);
                    mEventDestinationDistrict = lpLandmark->GetDistrict();
                }
                else
                {
                    mEventDestinationLandmarkIndex = BrnGameState::K_INVALID_LANDMARK;
                    mEventDestinationDistrict      = BrnWorld::E_DISTRICT_INVALID;
                }

                // ARTIST 0x8250EBE0..0x8250EC7C: a free-burn round that is no lobby transition forgets who had disconnected
                // and who was eliminated.
                if (BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(meGameModeType) && !lpPrepare->mbOnlineLobbyTransition)
                {
                    for (s32 liPlayer = 0; liPlayer < 8; ++liPlayer)
                    {
                        maOnlinePlayerDisconnected[liPlayer] = false;
                    }
                    for (EActiveRaceCarIndex leCurrentARCI = E_ACTIVE_RACE_CAR_INDEX_0;
                         leCurrentARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                         leCurrentARCI++)
                    {
                        maOnlinePlayerEliminated[leCurrentARCI] = false;
                    }
                }
            }
            else
            {
                // ---- the OFFLINE tail (@0x8250EBxx) ----------------------------------
                // The event's destination is checkpoint 0 when the mode carries checkpoints,
                // and the invalid pair otherwise.
                if (lpPrepare->mu8CheckpointCount != 0)
                {
                    mEventDestinationLandmarkIndex = BrnGameState::LandmarkIndex(lpPrepare->mau16CheckpointLandmark[0]); // sth +0x9F4C
                    mEventDestinationDistrict      = lpPrepare->maiCheckpointDistrict[0];   // stw +0x9F50
                }
                else
                {
                    mEventDestinationLandmarkIndex = BrnGameState::K_INVALID_LANDMARK; // sth +0x9F4C (word_82F27F00)
                    mEventDestinationDistrict      = 18;      // stw +0x9F50 (E_DISTRICT_INVALID)
                }
                // ARTIST 8250ECD8..ECE4 also publishes an empty tracker when count is zero. DWARF cpp:3811 takes
                // `const LandmarkIndex*`: the u16 array is viewed as it (see the declaration).
                UpdateTrackerInfo(reinterpret_cast<const BrnGameState::LandmarkIndex*>(lpPrepare->mau16CheckpointLandmark),
                                  lpPrepare->mu8CheckpointCount);
            }

            miSatNavZoomLevel = 0;   // stw +0x803C -- both tails converge on this
            break;
        }

        // GUI 240 GuiEventRaceDistanceToCheckpoint: the player's distance to the next checkpoint.
        case 240:
            mfDistanceToCheckpoint = *reinterpret_cast<const f32*>(lpEvent);   // stfsx +0xA010
            break;

        // ARTIST RecEvent 94 / 106: EasyDrive's open state and pending-change icon.
        // ARTIST8250DDF0: both payloads write one cache byte.
        case 96:
            mu8EasyDriveGateState = *reinterpret_cast<const u8*>(lpEvent);
            break;

        case 238: // ARTIST0x8250ED20..0x8250EDE4.
        {
            const GuiEventRacePositionInfo* positions = reinterpret_cast<const GuiEventRacePositionInfo*>(lpEvent);
            // One copy of the 24-byte record over the three tables (0x8250ED38..0x8250ED4C).
            CGS_STATIC_ASSERT(offsetof(GuiCache, maEventPositionValid) + sizeof(maEventPositionValid) - offsetof(GuiCache, maEventPositionOfRaceCar) == sizeof(GuiEventRacePositionInfo),
                              "the race position record");
            std::memcpy(maEventPositionOfRaceCar, positions, sizeof(GuiEventRacePositionInfo));
            if (mGuiPlayerInfo.mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                CGS_ASSERT_AT(mGuiPlayerInfo.mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "lePlayerActiveRaceCar < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2407);
                if (maEventPositionValid[mGuiPlayerInfo.mePlayerActiveRaceCarIndex])
                {
                    const u8 position = static_cast<u8>(maEventPositionOfRaceCar[mGuiPlayerInfo.mePlayerActiveRaceCarIndex]);
                    mGuiPlayerInfo.mbPlayerRacePositionchanged = mGuiPlayerInfo.muPlayerRacePosition != position;
                    mGuiPlayerInfo.muPlayerRacePosition = position;
                }
                else
                {
                    mGuiPlayerInfo.mbPlayerRacePositionchanged = false;
                    mGuiPlayerInfo.muPlayerRacePosition = 0;
                }
            }
            break;
        }

        case 171:
            HandleSetActiveLandmarksEvent(reinterpret_cast<const GuiEventSetActiveLandmarks*>(lpEvent));
            break;

        case 79:
            // ARTIST 0x8250EE0C copies GuiEnteredJunkyard's bool to +0x4B57.
            mbFreeBurnMenuLocked = *reinterpret_cast<const bool*>(lpEvent);
            break;

        case 81:
            // Event 81 (table index 77) reaches 0x8250EE20 and copies payload word 0 to
            // this+0x4B70 (meCarSelectType).
            meCarSelectType = *reinterpret_cast<const BrnGameState::GameStateModuleIO::ECarSelectType*>(lpEvent);
            break;

        // ARTIST8250DDF0, event 192: completing car select owns the final HUD-ready byte.
        case 192:
        {
            if (*reinterpret_cast<const s32*>(lpEvent) != 4)
                break;
            meCarSelectType = BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_NONE;
            if (mpProfile)
            {
                CGS_ASSERT_AT(mGuiPlayerInfo.mOriginalCarId != 0, "mGuiPlayerInfo.mOriginalCarId != kCGSID_NULL", CGS_ARTIST_FILE, 2554);
                if (mpProfile->FindCar(mGuiPlayerInfo.mOriginalCarId))
                    mGuiPlayerInfo.mbShowNearestBodyShop = mpProfile->FindCar(mGuiPlayerInfo.mOriginalCarId)->GetUnlockDeformationAmount() > 0.0f;
                else
                    mGuiPlayerInfo.mbShowNearestBodyShop = true;
            }
            mbGameplayHudReadyC = true;
            break;
        }

        case 128:
        case 129:
            // ARTIST table indices 124/125 share 0x8250EEE8:
            // preparing for invite on, invite-received flag off.
            mbInviteInProgress = true;
            mbPerformingInvite = false;
            break;

        case 131:
            // ARTIST 0x8250EF04 clears the named eight-player tables in this order:
            // disconnected, then eliminated/in-car-select interleaved per player.
            for (s32 liPlayer = 0; liPlayer < 8; ++liPlayer)
                maOnlinePlayerDisconnected[liPlayer] = false;
            for (EActiveRaceCarIndex leCurrentARCI = E_ACTIVE_RACE_CAR_INDEX_0;
                 leCurrentARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leCurrentARCI++)
            {
                maOnlinePlayerEliminated[leCurrentARCI]  = false;
                maOnlinePlayerInCarSelect[leCurrentARCI] = false;
            }
            mbInviteInProgress = false;
            mbPerformingInvite = true;
            break;

        case 132:
            // ARTIST 0x8250EF78 clears both invite-state bytes.
            mbInviteInProgress = false;
            mbPerformingInvite = false;
            break;

        case 109:
            // ARTIST table index 105 reaches 0x8250EF90 and latches this+0x4B4E.
            // NetworkOutStartingGameDueToPlayerJoin already publishes GUI event 109.
            mbIsStartingGameDueToPlayerJoin = true;
            break;

        case 4:
        {
            const CgsGui::GuiEventActiveUserIndex* lpActiveUserIndex =
                reinterpret_cast<const CgsGui::GuiEventActiveUserIndex*>(lpEvent);
            CGS_ASSERT_AT(lpActiveUserIndex != 0, "lpActiveUserIndex", CGS_ARTIST_FILE, 2624);
            miActiveControllerIndex = lpActiveUserIndex->miActiveUserIndex;
            break;
        }

        // GUI 44 GuiEventNetworkDisconnected: the local player is marked disconnected, the
        // +0x4B50 byte (mbIsConnectedToNetwork in the reference member run) drops, the params mirror's
        // security goes back to public and the friends-panel branch mirror is cleared.
        case 44:
            maOnlinePlayerDisconnected[mGuiPlayerInfo.mePlayerActiveRaceCarIndex] = true;   // stbx 1, +0xB84C + idx, unchecked (0x8250F008)
            mbRoadRuleFriendScoresAvailable = false;                       // stb 0,  +0x4B50
            mGameOptions.meSecurity         = 0;                           // stwx 0, +0xA9C0
            meFriendListWaitReason          = E_FRIENDS_LIST_WAIT_REASON_NONE;   // stwx 0, +0xB868
            break;

        // ARTIST 0x8250DDF0: these notifications carry no cache payload; they maintain the
        // event-opponent count consumed by GetOpponentsInEvent and HandleEliminatedEvent.
        case 150:
            ++miOpponentsInEvent;
            break;

        case 151:
            --miOpponentsInEvent;
            break;

        case 177:
        {
            const GuiDirtyTrickNewEvent* lpDTNewEvent = reinterpret_cast<const GuiDirtyTrickNewEvent*>(lpEvent);
            if (lpDTNewEvent->meAggressorActiveRaceCarIndex == mGuiPlayerInfo.mePlayerActiveRaceCarIndex)
            {
                mePaybackAvailableType      = lpDTNewEvent->meTrickType;
                mePaybackVictimRaceCarIndex = lpDTNewEvent->meVictimActiveRaceCarIndex;
            }
            break;
        }

        case 179:
        {
            const GuiDirtyTrickTriggerEvent* lpDirtyTrickTriggeredEvent =
                reinterpret_cast<const GuiDirtyTrickTriggerEvent*>(lpEvent);
            if (lpDirtyTrickTriggeredEvent->meAggressorActiveRaceCarIndex == mGuiPlayerInfo.mePlayerActiveRaceCarIndex)
            {
                mePaybackAvailableType      = BrnNetwork::E_PAYBACK_TYPE_COUNT;
                mePaybackVictimRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                mbPaybackAvailable          = false;
            }
            break;
        }

        case 73:
            // ARTIST RecEvent table case 69 is incoming GUI event 73 (the switch
            // subtracts four). NewCarUnlockedAction posts the 8-byte CgsID payload.
            mbJunkyardCarUnlockPending = true;
            mCarUnlockNewCarId = *reinterpret_cast<const CgsID*>(lpEvent);
            break;

        case 74:
            // ARTIST RecEvent table case 70 is incoming GUI event 74. The original
            // ignores its one-byte payload and clears both car-unlock fields.
            mbJunkyardCarUnlockPending = false;
            mCarUnlockNewCarId = 0;
            break;

        case 94:
            mbFriendsListOpen = *reinterpret_cast<const bool*>(lpEvent);
            mbFriendsListChangePending = false;
            break;

        case 106:
            if (!mbFriendsListOpen) mbFriendsListChangePending = true;
            break;

        // ARTIST8250F154..F16C: copy all1744 bytes, then enter event colouring.
        case 159:
        {
            mPreRaceData = *reinterpret_cast<const GuiEventPreRaceMessages*>(lpEvent);
            mbInEventColouringGate = true;
            break;
        }

        case 162:   // ARTIST8250F17C..F188: clear count, retain message rows.
            mPreRaceData.miNumMessages = 0;
            break;

        case 194:
            // [map-event exit wave 2026-09-12] the preset-race response
            // (BrnGui::GuiEventSpecificPresetRaces): the payload is a whole per-mode
            // preset-event interface, copied verbatim out of the game-state output buffer
            // by the game-state to GUI bridge, and adopted by value into the cache's
            // mEvents storage, after which the online finish-point bitmask is rebuilt.
            // ⚠️ The id is 194, and 194 is what this switch (which reads the RAW event id)
            // must carry: the first sub-switch rebases by -4, so a jump-table case N is GUI
            // event id N + 4 -- the same convention the 199 and 203 arms below already use.
            // The producer bakes it: AddGuiEvent<GuiEventSpecificPresetRaces> passes id 194
            // with a 7704-byte record. 190 is GuiOverlayShowingNotification, an 8-byte
            // record (BrnGuiEventTypeDefs.h:1152), and is NOT this.
            // Body: GameSource/Gui/BrnGuiCache_wB_13.cpp.
            HandleSpecificPreSetRacesEvent(
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface*>(
                    lpEvent));
            break;

        case 145:   // ARTIST 0x8250F1B0
            mbGameplayHudReadyB     = true;
            mu8GameFlowByte_4B34    = 0;
            mbPlayerSignInReported  = false;
            mbPlayerSignOutReported = false;
            break;

        case 89:   // ARTIST 0x8250F1E4
            mbGameplayHudReadyB = false;
            break;

        // ARTIST8250F1F8..F220; native jump index is event id minus4.
        // CP15's canonical notifications are raw enum payloads at+0.
        case 27:
            mSku = reinterpret_cast<const CgsGui::GuiEventSetSku*>(lpEvent)->meSku;
            break;

        case 29:
            mLanguage = reinterpret_cast<const CgsGui::GuiEventSetLanguageNotification*>(lpEvent)->meLanguage;
            break;

        case 87:
            // ARTIST table index 83 reaches 0x8250F230 and stores 1 at this+0x12F0A.
            mbPlayerSignInReported = true;
            break;

        case 86:
            // ARTIST table index 82 reaches 0x8250F24C and stores 1 at this+0x12F0B.
            mbPlayerSignOutReported = true;
            break;

        case 32:   // ARTIST 0x8250F268
            mbGetCircleAsSelect = true;
            break;

        case 33:   // ARTIST 0x8250F284
            mbIsLoadingScreenVisible = *reinterpret_cast<const bool*>(lpEvent);
            break;

        case 204:
            // [hud H3b tracking slice 2026-08-25] X360 case 204: the sat-nav event-filter
            // pair -- `+32824 (mbSatNavEventFilterEnabled) = payload[8];
            // +32820 (meSatNavEventFilter) = payload word @+4`. The producer is the FBurn
            // HUD state's Enable/DisableSatNavEventsFilter (the record rides channel 40
            // into the module input; its channel-41 twin feeds the custom-renderer path).
            {
                const GuiEventSatNavEventFilterPayload* lpFilter =
                    reinterpret_cast<const GuiEventSatNavEventFilterPayload*>(lpEvent);
                mbSatNavEventFilterEnabled = lpFilter->mbShow;                       // +32824
                meSatNavEventFilter        = lpFilter->miModeFilter;                        // +32820
            }
            break;

        // GUI 244 publishes the whole cached lobby roster.
        case 244:
        {
            CGS_STATIC_ASSERT(offsetof(GuiCache, mLobbyPlayerInfoList) == 0xB640,
                              "ARTIST lobby roster offset");
            CGS_STATIC_ASSERT(offsetof(GuiCache, maCurrentPlayerTeam) == 0xB808,
                              "ARTIST lobby roster tail");
            const GuiEventNetworkLobbyPlayerList* lpNetworkPlayerList =
                reinterpret_cast<const GuiEventNetworkLobbyPlayerList*>(lpEvent);
            CGS_ASSERT_AT(lpNetworkPlayerList != 0, "lpNetworkPlayerList", CGS_ARTIST_FILE, 1943);
            std::memcpy(&mLobbyPlayerInfoList, lpNetworkPlayerList, sizeof(mLobbyPlayerInfoList));
            break;
        }

        // GUI 320: an online showtime event (mode 16) has completed.
        case 320:
            if (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME)
                mbOnlineEventCompleted = true;                             // stb 1, +0x4B5A
            break;

        case 377:
            // ⭐ [boost-bar gate 2026-08-25] X360 @0x8250F58C. Latch the new state word
            // (+0x4B30), DROP the gameplay-HUD-active gate (+0x407C -- the flow states'
            // UpdateWFInit/UpdateSetupState re-raise it, see the header's SetGameplayHudActive
            // note), clear the +0x4B34 byte when the new state is 1 or 3, and reset the
            // +0x9FD4/+0x9FD8 last-score pair to -1.
            // ⛔ RE-ATTRIBUTED 2026-09-17: this arm is the console's `case 377` (GuiPlayer-
            //   CrashingStateChangeEvent -- the CRASH-BAR state 0..3, which is what the
            //   "+0x4B30 game flow state" word holds: HudMessageDirector::CheckMessageIsAvailable
            //   reads it as 'crashed' for 0/2), NOT case 132 (GuiEventInviteComplete, whose
            //   console arm is two byte clears at +0x4B4D/+0x4B4F). Under 132 it never ran, so
            //   mbGameplayHudActive was never dropped on a crash bar, HudMessageAnalyzer's
            //   crash-boundary deferral never deferred, and every leave-crash message (the
            //   road-rage "RRDamCrit" among them) was fired while the crash HUD was still up and
            //   cancelled by its OnExit. 377 is forwarded to RecEvent by GuiModule::Update.
            {
                const s32 liNewFlowState = *reinterpret_cast<const s32*>(lpEvent);
                miGameFlowState     = liNewFlowState;             // stw +0x4B30
                mbGameplayHudActive = false;                      // stb 0 +0x407C
                if (liNewFlowState == 1 || liNewFlowState == 3)
                    mu8GameFlowByte_4B34 = 0;                     // stb 0 +0x4B34
                miLastStuntScore          = -1;                   // stwx -1 +0x9FD4
                miLastStuntMultiplier  = -1;                   // stwx -1 +0x9FD8
            }
            break;

        // GUI 317 GuiEventOnlineEventFinishingOrder: keep the finishing order, then (log
        // filter bit 0) print the eight car indices on one line.
        case 317:
        {
            mOnlineFinishingOrder = *reinterpret_cast<const GuiEventOnlineEventFinishingOrder*>(lpEvent);
            for (s32 liPosition = 0; liPosition < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liPosition)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1))
                    *CgsDev::Log::gpDebugPrint
                        << static_cast<s32>(mOnlineFinishingOrder.maeActiveRaceCarIndexForFinishPosition[liPosition])
                        << " ";
            }
            if ((CgsDev::Message::gxMessageFilterFlags & 1))
                *CgsDev::Log::gpDebugPrint << "\n";
            break;
        }

        // GUI 318 GuiEventOnlinePostEvent: keep the whole post-event record.
        case 318:
            mOnlinePostEventData = *reinterpret_cast<const GuiEventOnlinePostEvent*>(lpEvent);
            break;

        case 376:
            // [hud H3b tracking slice 2026-08-25] X360 case 376: the player race-car index
            // pair, with the console's four range asserts (BrnGuiCache.cpp:1904-1907).
            // This pair GATES the case-199 player store above.
            {
                const BrnGui::GuiPlayerRaceCarIdEvent* lpRaceCarIdEvent =
                    reinterpret_cast<const BrnGui::GuiPlayerRaceCarIdEvent*>(lpEvent);
                CGS_ASSERT_AT(lpRaceCarIdEvent->mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID,
                           "lpRaceCarIdEvent->mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1904); // :1904
                CGS_ASSERT_AT(lpRaceCarIdEvent->mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "lpRaceCarIdEvent->mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1905);   // :1905
                CGS_ASSERT_AT(lpRaceCarIdEvent->mePlayerGlobalRaceCarIndex > E_GLOBAL_RACE_CAR_INDEX_INVALID,
                           "lpRaceCarIdEvent->mePlayerGlobalRaceCarIndex > E_GLOBAL_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1906); // :1906
                CGS_ASSERT_AT(lpRaceCarIdEvent->mePlayerGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                           "lpRaceCarIdEvent->mePlayerGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1907);   // :1907
                mGuiPlayerInfo.mePlayerActiveRaceCarIndex =
                    static_cast<EActiveRaceCarIndex>(lpRaceCarIdEvent->mePlayerActiveRaceCarIndex); // +19200
                mGuiPlayerInfo.mePlayerGlobalRaceCarIndex =
                    static_cast<EGlobalRaceCarIndex>(lpRaceCarIdEvent->mePlayerGlobalRaceCarIndex); // +19204
            }
            break;

        // GUI 245 GuiEventNetworkPlayerStatus: the per-frame in-game status, taken only while the
        // cache is in an online event (+0x4B4C, raised by id 93). Each status record overwrites
        // the cached record with the same network id; then the host byte and the game name.
        case 245:
        {
            if (!mbOnlineStartInProgress)
                break;

            CGS_ASSERT_AT(lpEvent != 0, "lpNetworkPlayerStatus", CGS_ARTIST_FILE, 1984);
            const GuiEventNetworkPlayerStatusPayload* lpNetworkPlayerStatus =
                reinterpret_cast<const GuiEventNetworkPlayerStatusPayload*>(lpEvent);

            for (s32 liIndex = 0; liIndex < lpNetworkPlayerStatus->miNumPlayers; ++liIndex)
            {
                const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData& lrStatus =
                    lpNetworkPlayerStatus->maPlayerInfo[liIndex];
                const BrnNetwork::NetworkPlayerID lNetworkPlayerID = lrStatus.mNetworkPlayerID;
                CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                           "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1990);

                BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpData = 0;
                for (s32 liSlot = 0; liSlot < 8; ++liSlot)
                {
                    BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpSlot =
                        &maPlayerInfo[liSlot];
                    if (lpSlot->mNetworkPlayerID == lNetworkPlayerID)
                    {
                        lpData = lpSlot;
                        break;
                    }
                }
                CGS_ASSERT_AT(lpData != 0, "lpData", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 1993);

                CGS_ASSERT_AT((lpData->mPlayerName.macName[0] == 0) ||
                               (LobbyNameCmp(lpData->mPlayerName.macName, lrStatus.mPlayerName.macName) == 0),
                           "( lpData->mPlayerName.IsEmpty() ) || ( lpData->mPlayerName.IsEqualTo( lpNetworkPlayerStatus->maPlayerInfo[liIndex].mPlayerName ) )", CGS_ARTIST_FILE, 1997);
                std::memcpy(lpData, &lrStatus, sizeof(*lpData));   // XMemCpy, 312 bytes
            }

            mbIsOnlineHost = lpNetworkPlayerStatus->mbLocalPlayerIsHost;   // +0xB864 <- +0x9E8
            CgsCore::StrnCpy(macOnlineGameName, lpNetworkPlayerStatus->macGameName, sizeof(macOnlineGameName));   // ARTIST 0x8250F8E4 (inlined StrnCpy assert, CgsStringUtils.h:55)
            break;
        }

        // GUI 257 copies the whole 480-byte payload into its cached game-options owner.
        case 257:
            CGS_STATIC_ASSERT(offsetof(GuiCache, mGameOptions) == 0xA800,
                              "ARTIST online game options offset");
            CGS_STATIC_ASSERT(offsetof(GuiCache, mbOnlineGameOptionsChanged) == 0xA9E0,
                              "ARTIST online game options tail");
            std::memcpy(&mGameOptions, lpEvent, sizeof(mGameOptions));
            break;

        case 289:
            // ⭐⭐ [results-screen wave 2026-08-29] THE OFFLINE EVENT-RESULT RECORD. X360:
            //     case 289: memcpy(a1 + 40552, a2, 192);
            // Measured, not deduced: with this arm missing, InstantResultsState copied an
            // ALL-ZERO record out of the cache and its own reconstructed SetupComponents
            // printed the console's own "Unhandled game mode! (0)" -- correct behaviour on a
            // zero record, and indistinguishable in a frame sweep from the screen being
            // broken. The record's home (+40552 == +0x9E68) and its 192-byte extent are
            // pinned three independent ways now: this store, the consumer's own
            // memcpy(this + 0x2278, cache + 40552, 192) @0x824DBAD8, and the fact that the
            // consumer's next member sits exactly 192 bytes on.
            mOfflinePostEventData = *reinterpret_cast<
                const GuiEventOfflinePostEvent::OfflinePostEventData*>(lpEvent);
            break;

        // ---- X360 case 322 (GuiEventStopMode) @0x82510110..0x825101F4, then the shared tail ------
        // LANDED 2026-09-10. Until then NOTHING on this build ever took the cache out of an event:
        // meGameModeType stayed at the finished event's type (so MapIconManager::UpdateWorldIcons
        // kept drawing the event's checkpoint / finish landmarks on the minimap after the results
        // screen), the tracker kept its route, and the in-event colouring gate stayed up.
        case 322:
        {
            CGS_ASSERT_AT(lpEvent != 0, "lpStopModeEvent", CGS_ARTIST_FILE, 2337);                                   // cpp:2337
            const GuiEventStopModePayload* lpStop =
                reinterpret_cast<const GuiEventStopModePayload*>(lpEvent);

            mbOnlineEventCompleted            = false;                                        // stb 0, +0x4B5A
            miConsecutiveLosses               = lpStop->miNumConsecutiveLosses;               // stw, +0x4B3C
            mbEventPreparedForModeStart       = false;                                        // stb 0, +0xA014

            // `lbz 0xA(rec) || lbz 8(rec)` -- a region start or a timed-out stop drops the eight
            // cached online player records and their two counters.
            if (lpStop->mbModeStartedFromRegion != 0 || lpStop->mbTimedOut != 0)
            {
                for (s32 liPlayer = 0; liPlayer < 8; ++liPlayer)                             // +0xAC80, stride 312
                {
                    maPlayerInfo[liPlayer].Clear();
                }
                miOnlinePlayerCount  = 0;                                                    // stw 0, +0xAC74
                miTotalNumberPlayers = 0;                                                    // stw 0, +0xAC78
            }

            // `stb 0, +0x7790 + 0x30*i + 0x23` for i < miNumDriveThroughs -- every drive-thru icon
            // un-hidden again -- then the sat-nav zoom back to 0.
            for (s32 liDriveThrough = 0; liDriveThrough < miNumDriveThroughs; ++liDriveThrough)
            {
                maDriveThroughInfo[liDriveThrough].SetHiddenDriveThru(false);
            }
            miSatNavZoomLevel = 0;                                                            // stw 0, +0x803C
        }

        // FALLS THROUGH into the tail case 321 shares (the console's LABEL_232).

        // ---- X360 case 321 (GuiEventFinishedModeResults, the bridge's action-38 copy) is the tail
        // alone: `goto LABEL_232` @0x8250DE3C jumptable. Both ends of an event converge here.
        case 321:
        {
            GuiTracker* lpGuiTracker = GetGuiTracker();      // lwz +0x4054, read BEFORE the stores

            mbInEventColouringGate      = false;                                              // stb 0,  +0x4B4A
            mbOnlineStartInProgress     = false;                                              // stb 0,  +0x4B4C
            mbPaybackAvailable          = false;                                              // stb 0,  +0x4B64
            mePaybackVictimRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;                    // stw -1, +0x4B60
            meGameModeType              = BrnGameState::GameStateModuleIO::E_MODE_NONE;       // stw -1, +0x9E58
            mePaybackAvailableType      = BrnNetwork::E_PAYBACK_TYPE_COUNT;       // stw 3,  +0x4B5C

            CGS_ASSERT_AT(lpGuiTracker != 0, "GetGuiTracker() != NULL", CGS_ARTIST_FILE, 2381);                        // cpp:2381
            // The seven inlined stores @0x825101D0..0x825101F0 (+0 / +1 / +2 / +4 / +0x65050 /
            // +0x65068 / +0x65060) ARE GuiTracker::ClearTracker @0x824FA0A8, store for store.
            lpGuiTracker->ClearTracker();
            break;
        }

        case 325:   // the road-rule mugshot (ARTIST 0x8250FB54..0x8250FD90)
        {
            const GuiMugshotControlEvent* lpControlEvent = reinterpret_cast<const GuiMugshotControlEvent*>(lpEvent);
            CGS_ASSERT_AT(lpControlEvent != 0, "lpControlEvent", CGS_ARTIST_FILE, 2441);

            if (lpControlEvent->meImageType == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT ||
                lpControlEvent->meImageType == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT)
            {
                switch (lpControlEvent->meResponse)
                {
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE:
                    mRoadRuleShotRoadId                = lpControlEvent->mRoadId;
                    mbRoadRuleShotActive               = true;
                    mbRoadRuleShotLocalPlayerNewRuler  = !lpControlEvent->mbLocalAggressor;
                    mbRoadRuleShotTaken                = false;
                    meRoadRuleShotOpponentARCI         = lpControlEvent->meOpponentARCI;
                    mbIsRoadRuleShotTime               = lpControlEvent->meImageType == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT;
                    break;
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_TAKE:
                    mbRoadRuleShotTaken = true;
                    break;
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_SHOW:
                    mRoadRuleShotRoadId                = lpControlEvent->mRoadId;
                    mbRoadRuleShotActive               = true;
                    mbRoadRuleShotLocalPlayerNewRuler  = !lpControlEvent->mbLocalAggressor;
                    mbRoadRuleShotTaken                = true;
                    meRoadRuleShotOpponentARCI         = lpControlEvent->meOpponentARCI;
                    mbIsRoadRuleShotTime               = lpControlEvent->meImageType == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT;
                    break;
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
                    mRoadRuleShotRoadId               = 0;
                    mbRoadRuleShotActive              = false;
                    mbRoadRuleShotLocalPlayerNewRuler = false;
                    mbRoadRuleShotTaken               = false;
                    meRoadRuleShotOpponentARCI        = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                    mbIsRoadRuleShotTime              = true;
                    break;
                default:
                    break;
                }
            }

            if (lpControlEvent->meResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT ||
                lpControlEvent->meResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT)
            {
                mRoadRuleShotRoadId               = 0;
                mbRoadRuleShotActive              = false;
                mbRoadRuleShotLocalPlayerNewRuler = false;
                mbRoadRuleShotTaken               = false;
                meRoadRuleShotOpponentARCI        = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                mbIsRoadRuleShotTime              = true;
                mbFreeBurnInputDisabled           = false;
            }

            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Setting a mugshot state (Gui Cache) at " << GetTime()
                                           << "\nImage type : " << static_cast<s32>(lpControlEvent->meImageType)
                                           << "\nMugshot response : " << static_cast<s32>(lpControlEvent->meResponse) << "\n";

            if (!lpControlEvent->mbLocalAggressor)
            {
                if (lpControlEvent->meResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE)
                    mbFreeBurnInputDisabled = true;
                if (lpControlEvent->meResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT)
                    mbFreeBurnInputDisabled = false;
            }
            break;
        }

        case 267:
        {
            const GuiNetworkRemotePlayerDisconnectEvent* lpRemotePlayerDisconnectEvent =
                reinterpret_cast<const GuiNetworkRemotePlayerDisconnectEvent*>(lpEvent);
            CGS_ASSERT_AT(lpRemotePlayerDisconnectEvent != 0, "lpRemotePlayerDisconnectEvent", CGS_ARTIST_FILE, 2648);
            maOnlinePlayerDisconnected[lpRemotePlayerDisconnectEvent->GetActiveRaceCarIndex()] = true;
            maShowtimeScoreData[lpRemotePlayerDisconnectEvent->GetActiveRaceCarIndex()].meActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
            maShowtimeScoreData[lpRemotePlayerDisconnectEvent->GetActiveRaceCarIndex()].mNetworkPlayerID = -1;
            maShowtimeScoreData[lpRemotePlayerDisconnectEvent->GetActiveRaceCarIndex()].miShowtimeScore = -1;
            break;
        }

        case 370:   // ARTIST 0x8250FE3C
            mbPaybackAvailable = true;
            break;

        // The road-rule state the HUD, the ticker and the road panels read back. All four
        // records are flat; 336 reads its rule type at +0x08.
        case 330:   // GuiEventSetRoadRuleScoreMode -> the panel scoring mode (+44096)
            meRoadRuleScoreMode =
                reinterpret_cast<const GuiEventSetRoadRuleScoreMode*>(lpEvent)->meNewRoadRuleScoreMode;
            break;

        case 335:   // GuiEventRoadRuleBegin -> that score type's rule is running (+44100)
            mabRoadRulesActive[reinterpret_cast<const GuiEventRoadRuleBegin*>(lpEvent)->meRuleType] = true;
            break;

        case 336:   // GuiEventRoadRuleEnd -> that score type's rule is over
            mabRoadRulesActive[reinterpret_cast<const GuiEventRoadRuleEnd*>(lpEvent)->meRuleType] = false;
            break;

        case 343:   // GuiEventRoadRuleChangeMode -> the active road rule (+44092, GetActiveRoadRule)
            meActiveRoadRule = reinterpret_cast<const GuiEventRoadRuleChangeMode*>(lpEvent)->meScoreType;
            break;

        case 307: // GuiEventMedalUpdate; ARTIST 0x8250FEB8..0x8250FEF4.
        {
            const u16* lpMedals = reinterpret_cast<const u16*>(lpEvent);
            mu16NumGoldMedals = lpMedals[0];
            mu16NumSilverMedals = lpMedals[1];
            mu16NumBronzeMedals = lpMedals[2];
            mu16LicencePointsToNextRank = lpMedals[3];
            break;
        }

        case 350:
            // ADDITIVE (HUD H1 wave, 2026-08-25 -- landed as the fix for the odometer's
            // mpProfile assert storm: the odometer TU reads the cache profile every frame,
            // and the PC cache never consumed the event that carries it). X360 case 350
            // @0x8250DDF0 (h1_dump.txt), the load-bearing store:
            //     assert lpProfileEvent (cpp:2977)
            //     mpProfile = payload->mpProfile;               // +16476 <- *(payload+0)
            //     *(byte*)(this+80794) = payload->flag;         // the road-rules byte
            //     DetermineCarUnlockPending when it has not run yet or a junkyard unlock waits;
            //     the road panel mode, while still unset, from AreGoldCarsUnlocked.
            {
                const BrnGui::GuiEventProgressionProfileData* lpProfileEvent =
                    reinterpret_cast<const BrnGui::GuiEventProgressionProfileData*>(lpEvent);
                CGS_ASSERT_AT(lpProfileEvent != 0, "lpProfileEvent", CGS_ARTIST_FILE, 2977);   // cpp:2977
                mpProfile = lpProfileEvent->mpProfile;
                mbAreRoadRulesAvailable = lpProfileEvent->mbRoadRulesAvailable;

                // ARTIST 0x8250FF44..0x8250FF98
                if (!mbCarUnlockDetermined || mbJunkyardCarUnlockPending)
                    DetermineCarUnlockPending(lpProfileEvent->mpProfile);
                if (meRoadRuleScoreMode == 2)   // Construct's seed: no panel mode chosen yet
                    meRoadRuleScoreMode = static_cast<GuiEventSetRoadRuleScoreMode::ERoadPanelModes>(mpProfile->AreGoldCarsUnlocked() == true);
            }
            break;

        // ---- [FX-FLOW 2026-09-24, crash-parity G13-X5 remainder] the free-burn rival shutdown ----
        // The jump table at 0x8250F34C is indexed `id - 0xF5` (`addi r11, r5, -0xF5` @0x8250F320),
        // so its entries 128 / 129 are GUI 373 / 374:
        //   373 (GuiShutdownEvent, the 8-byte {CgsID mVictimCarID} TranslateGameActionsToGuiEvents
        //       posts from action 120): `ld r11, 0(r30) ; stdx r11, r31, 0x9FF0` (0x8250FFA8..B4) --
        //       mShutdownCarID, which OfflineRivalShutdown reads through GetShutdownCarID() (its
        //       kCGSID_NULL assert is why this writer had to land before the 120 arm).
        //   374 (GuiShutdownFinishedEvent, 1 byte, from action 121): `li r11, 1 ; stb r11, 0x4B75(r31)`
        //       (0x8250FFC4..C8) -- mbCarUnlockPending raised without reading the payload.
        case 373:
            mShutdownCarID = *reinterpret_cast<const CgsID*>(lpEvent);   // +0x9FF0
            break;

        case 374:
            mbCarUnlockPending = true;                                     // +0x4B75
            break;

        case 375:
        {
            // GuiEventTrophyCarUnlock: the award screen's unlock type (+0xA000) and car (+0x9FF8).
            const GuiEventTrophyCarUnlock* lpTrophyEvent =
                reinterpret_cast<const GuiEventTrophyCarUnlock*>(lpEvent);
            meTrophyCarUnlockType = lpTrophyEvent->meUnlockType;
            mTrophyCarID          = lpTrophyEvent->mTrophyCarID;
            break;
        }

        case 304:
            // X360 case 304: `*(a1 + 19319) = 1`. ⭐ This is the PRODUCER of the byte
            // InstantResultsState::SelectSubstates and ::WillShowCredits gate on, which
            // upgrades mbSuppressPostEventPresentation from consumer-named to
            // producer-attested: 304 raises it, 292 clears it.
            mbSuppressPostEventPresentation = true;    // stb 1, +19319
            break;

        case 292:
            // X360 case 292: the post-event teardown. If more than one car is queued in the
            // record's unlock array, re-run the car-unlock determination; then CLEAR the
            // record and drop the presentation-suppressed byte.
            // ⭐ `Array<__int64,8>::GetLength(a1 + 40600)` in the X360 is this record's
            // maCarsToUnlockFromSpecialEvent -- 40600 == 40552 + 48 -- which independently
            // re-confirms that member's +0x30 placement from a SECOND function.
            if (mOfflinePostEventData.maCarsToUnlockFromSpecialEvent.GetLength() > 1)
                DetermineCarUnlockPending(mpProfile);
            // ARTIST zero-fills the 192 bytes (`memset(+40552, 0, 192)`); a default-
            // constructed record would instead leave the arrays' -1 "unconstructed"
            // sentinels behind, which the console's cleared record never has.
            std::memset(&mOfflinePostEventData, 0, sizeof(mOfflinePostEventData));
            mbSuppressPostEventPresentation = false;   // stb 0, +19319
            break;

        case 366:   // ARTIST 0x82510060: a body shop visit refreshes the nearest-body-shop flag.
        {
            const GuiDriveThroughEvent* lpGuiDriveThroughEvent = reinterpret_cast<const GuiDriveThroughEvent*>(lpEvent);
            CGS_ASSERT_AT(lpGuiDriveThroughEvent != 0, "lpGuiDriveThroughEvent", CGS_ARTIST_FILE, 3098);
            if (lpGuiDriveThroughEvent->meDriveThroughType == GuiDriveThroughEvent::E_DRIVE_THROUGH_TYPE_BODY_SHOP)
            {
                if (mpProfile)
                {
                    CGS_ASSERT_AT(mGuiPlayerInfo.mOriginalCarId != 0, "mGuiPlayerInfo.mOriginalCarId != kCGSID_NULL", CGS_ARTIST_FILE, 3105);
                    CGS_ASSERT_AT(mpProfile->FindCar(mGuiPlayerInfo.mOriginalCarId) != 0,
                                  "mpProgressionProfile->FindCar( mGuiPlayerInfo.mOriginalCarId )", CGS_ARTIST_FILE, 3106);
                    if (mpProfile->FindCar(mGuiPlayerInfo.mOriginalCarId))
                        mGuiPlayerInfo.mbShowNearestBodyShop = mpProfile->FindCar(mGuiPlayerInfo.mOriginalCarId)->GetUnlockDeformationAmount() > 0.0f;
                    else
                        mGuiPlayerInfo.mbShowNearestBodyShop = true;
                }
            }
            break;
        }

        // GUI 273 GuiEventNetworkLeftGame: the mirror's game security back to public (0).
        case 273:
            mGameOptions.meSecurity = 0;                                          // stwx 0, +0xA9C0
            break;

        case 379:
            // [hud reveal gate 2026-08-25] X360 case 379 -- the IGNITION latch, and the
            // whole free-burn HUD reveal gate. The console arm is one store, and it is the
            // ONLY store to +0x4B20 in this entire ~180-case switch:
            //     0x8251017C  stw  r11, 0x4B20(r31)
            //     (Hex-Rays: `else if ( a3 == 379 ) *(a1 + 19232) = *a2;`)
            // The payload is GuiPlayerEngineEvent's single word -- 0 == E_ENGINE_OFF,
            // 1 == E_ENGINE_ON (BrnGuiDemangledEventTypes.h:267, id 379 size 4). The three
            // readers of the word are FBurnMainHudState::UpdateWFInit (compose visible vs
            // stay on the invisible transition frame), FBurnMainHudState::UpdateRunning
            // (the case-215 boost-bar arm) and RaceMainHudState::RevealHud.
            //
            // Note the console does NOT range-assert here -- it asserts at the CONSUMER
            // (UpdateWFInit's `< 2`, BrnFBurnMainHudState.cpp:1536). Reproduced as-is: adding
            // a producer-side assert would be an invented arm.
            mGuiPlayerInfo.meCurrentEngineState =
                static_cast<GuiPlayerEngineEvent::EEngineState>(*reinterpret_cast<const s32*>(lpEvent));              // +19232
            break;

        case 505:
            CGS_ASSERT_AT(lpEvent != 0, "lpPausedEvent", CGS_ARTIST_FILE, 1554);
            mbIsGamePaused = reinterpret_cast<const bool*>(lpEvent)[4];   // GuiGamePausedEvent + 4 (ARTIST 0x8251052C)
            break;

        // ================================================================================
        // ⭐⭐ [E1 event-status wave 2026-08-26] THE EVENT SCORE / TIMER FEED, consumer half.
        // Three arms of the console's third RecEvent sub-switch (`addi r11, r5, -0x17C` +
        // jpt_825101AC @0x8251018C, so jump-table case N == GUI event id 380 + N). Producer
        // for all three: BrnGameModule::BridgeGameStateToGui @0x823EE880, landed as the
        // stunt slice in GameSource/Game/GameBridgeGameStateToX_EventStatusGuiEvents.cpp.
        // Until this wave NOTHING wrote mfEventTime / miScoreCurrent / miScoreTarget /
        // miScoreCombo / miComboMultiplier, so every event readout rendered 0 / x1 / 0m00s.
        // ================================================================================
        case 492:
        {
            // ARTIST 82510540..10600: map the remaining checkpoint indices in every
            // mode; only a changed count in online Burning Home Run republishes the tracker.
            const GuiEventCurrentStatus* lpStatus =
                reinterpret_cast<const GuiEventCurrentStatus*>(lpEvent);
            const bool lbCountChanged =
                miNumTargetLandmarks != lpStatus->miNumRemainingCheckpoints;
            miNumTargetLandmarks = lpStatus->miNumRemainingCheckpoints;
            for (s32 liCheckpoint = 0; liCheckpoint < miNumTargetLandmarks; ++liCheckpoint)
                maTargetLandmarkIndices[liCheckpoint] =
                    mau16ActiveLandmarks[lpStatus->maiRemainingCheckpointIndexes[liCheckpoint]];
            mfDistanceDriven = lpStatus->mfDistanceDrivenInCurrentCar;
            for (s32 liCar = 0; liCar < 8; ++liCar)
                maCurrentPlayerTeam[liCar] = lpStatus->maePlayerTeam[liCar];
            if (meGameModeType == 13 && lbCountChanged)
                // DWARF cpp:3811 takes `const LandmarkIndex*`: the u16 array is viewed as it (see the declaration).
                UpdateTrackerInfo(reinterpret_cast<const BrnGameState::LandmarkIndex*>(maTargetLandmarkIndices),
                                  miNumTargetLandmarks);
            break;
        }

        case 548:   // ARTIST 0x82510610
            mu8GameFlowByte_4B34 = 1;
            break;

        case 380: // ARTIST0x82510624..28: player entered/left a shortcut.
            mbInShortcut = *reinterpret_cast<const bool*>(lpEvent);
            break;

        case 425:
        {
            const GuiRaceCheckpointReached* lpCheckpointReached = reinterpret_cast<const GuiRaceCheckpointReached*>(lpEvent);
            CGS_ASSERT_AT(static_cast<s32>(meGameModeType) < 18,   // ARTIST's E_MODE_COUNT (0x82510644 `cmpwi 0x12`)
                          "BrnGameState::GameStateModuleIO::E_MODE_COUNT > meGameModeType", CGS_ARTIST_FILE, 2189);
            if (meGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE)
            {
                CGS_ASSERT_AT(lpCheckpointReached->meGlobalRaceCarIndex > E_GLOBAL_RACE_CAR_INDEX_INVALID,
                              "lpCheckpointReached->meGlobalRaceCarIndex > E_GLOBAL_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 2200);
                CGS_ASSERT_AT(lpCheckpointReached->meGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "lpCheckpointReached->meGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2201);
                if (lpCheckpointReached->meGlobalRaceCarIndex == mGuiPlayerInfo.mePlayerGlobalRaceCarIndex)
                {
                    miCheckpointReached = lpCheckpointReached->miCheckpointIndex;
                    if (!mbOnlineStartInProgress && miCheckpointReached < muCheckpointsInEvent)
                    {
                        mEventDestinationLandmarkIndex = BrnGameState::LandmarkIndex(maCheckpointLandmarks[miCheckpointReached]);
                        mEventDestinationDistrict      = maCheckpointDistricts[miCheckpointReached];
                    }
                }
                maiCheckpointReached[lpCheckpointReached->meActiveRaceCarIndex] = lpCheckpointReached->miCheckpointIndex + 1;
                if (meGameModeType == 13)
                    UpdateTrackerInfo(reinterpret_cast<const BrnGameState::LandmarkIndex*>(maTargetLandmarkIndices),
                                      miNumTargetLandmarks);
            }
            break;
        }

        case 424:
            // X360 jpt_825101AC case 44 @0x82510780..0x82510884 -- GuiEventScoreUpdate.
            // THE EVENT TIMER. The two time words are gated on the record's mbTimerActive
            // byte (`lbz r11, 0x10(r30) ; cmplwi 0 ; beq` @0x82510804), so a stopped event
            // timer FREEZES the displayed value rather than zeroing it -- console behaviour,
            // not an oversight. The distance word carries a sentinel: FLT_MAX means "no
            // checkpoint distance this frame", and the console then only lifts a NEGATIVE
            // cached distance back to zero.
            {
                const BrnGui::GuiEventScoreUpdate* lpScoreUpdate =
                    reinterpret_cast<const BrnGui::GuiEventScoreUpdate*>(lpEvent);

                // @0x8251078C `cmpwi r11, 0x12 ; blt` -- the console streams
                // "Mode is " << meGameModeType << "\n" into the message before firing.
                // ⚠️ The literal is the ASM's (< 18). BrnGameStateSharedIO.h's committed
                // EGameModeType spells E_MODE_COUNT == 17 (aliased onto
                // E_MODE_ONLINE_MODE_END); the console's is 18, or this assert would fire
                // on its own last mode. Written as the asm's bound, not the enum's.
                CGS_ASSERT_STREAM_AT(static_cast<s32>(meGameModeType) < 18,
                                     "Mode is " << static_cast<s32>(meGameModeType) << "\n", CGS_ARTIST_FILE, 2227);   // ARTIST 0x825107E0

                meCurrentMedalTarget = lpScoreUpdate->meCurrentMedalTarget;        // stwx +0x9F28
                if (lpScoreUpdate->mbTimerActive)
                {
                    mfEventTime   = lpScoreUpdate->mfModeTime;                     // stfsx +0x9F2C
                    mfTargetTime  = lpScoreUpdate->mfCurrentTargetModeTime;        // stfsx +0x9F30
                }

                // flt_82F27EFC, read from the image rodata at VA 0x82F27EFC: 7F 7F FF FF
                // == FLT_MAX. The console compares the payload float against it for EQUALITY
                // (`fcmpu ; beq`), so it is a sentinel, not a clamp.
                const f32 KF_NO_CHECKPOINT_DISTANCE = 3.4028234663852886e+38f;
                const f32 lfDistance = lpScoreUpdate->mfDistanceToNextCheckpoint;
                if (lfDistance != KF_NO_CHECKPOINT_DISTANCE)
                {
                    mfDistanceInEvent = lfDistance;                                // stfsx +0x9F48
                }
                else if (mfDistanceInEvent < 0.0f)   // flt_82001CC0 == 0.0f (image.bin @0x82001CC0)
                {
                    mfDistanceInEvent = 0.0f;
                }
            }
            break;

        // ================================================================================
        // ⭐⭐ [road-rage wave 2026-09-02] THE ROAD RAGE TAKEDOWN FEED, consumer half.
        //
        // X360 jpt_825101AC case 46 @0x82510888..0x825108E4 -- GuiRoadRageScoreUpdate. The
        // third sub-switch rebases by 0x17C (380), so case 46 == GUI event id 426. Producer:
        // BridgeGameStateToGui's mode-3 arm @0x823EEDD8, landed in
        // GameSource/Game/GameBridgeGameStateToX_EventStatusGuiEvents.cpp.
        //
        // ⛔ THE ID IS 426, NOT THE DWARF'S 421 (see the type's banner in BrnGuiEventTypeDefs.h).
        //
        // Two stores, in the console's own order:
        //     lwz r11, 0(r30) ; ori r10, 0x9FBC ; stwx    -- miTakedownsCurrent
        //     lwz r11, 4(r30) ; ori r9,  0x9FC0 ; stwx    -- miTakedownTarget
        // These are the two words GetCurrentTakedownsInEvent / GetTargetTakedownsInEvent
        // (@0x8240F4B0 / @0x8240F550, below) hand the HUD.
        // ================================================================================
        case 426:
            {
                const BrnGui::GuiRoadRageScoreUpdate* lpRoadRageScore =
                    reinterpret_cast<const BrnGui::GuiRoadRageScoreUpdate*>(lpEvent);

                // @0x82510888..0x825108B8 -- `cmpwi r11, 3` on meGameModeType. Spelled as a
                // literal for the same reason every other assert in this switch is: this TU
                // cannot include BrnGameStateSharedIO.h (see the header note at the top of the
                // file). Non-gating, exactly like the console's: it fires and then stores anyway.
                CGS_ASSERT_AT(meGameModeType == 3,
                           "BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE == meGameModeType", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 2256); // cpp:2256

                miTakedownsCurrent = lpRoadRageScore->miCurrentTakedowns;   // stwx +0x9FBC
                miTakedownTarget   = lpRoadRageScore->miTargetTakedowns;    // stwx +0x9FC0
            }
            break;

        case 428:
            // X360 jpt_825101AC case 48 @0x825108E8..0x82510A3C -- GuiAttackScoreUpdate.
            // THE STUNT-RUN SCORE READOUT: current / target / banked combo / multiplier,
            // the stunt-count pair, the combo-warning timer and its two flag bytes, plus
            // the single "stunt to display" record. The tail latch (@0x82510A0C) mirrors the
            // live combo pair into the last-stunt pair ONLY while a combo is banked -- the
            // same +0x9FD4/+0x9FD8 words the case-132 flow-state change resets to -1.
            {
                const BrnGui::GuiAttackScoreUpdate* lpAttack =
                    reinterpret_cast<const BrnGui::GuiAttackScoreUpdate*>(lpEvent);

                // @0x825108F4..0x8251093C -- the console accepts E_MODE_TRAFFIC_ATTACK (9),
                // E_MODE_STUNT_ATTACK (7), the three IsOnlineStuntRun modes
                // E_MODE_ONLINE_FUGITIVE (12) / E_MODE_ONLINE_FREE_BURN (14) /
                // E_MODE_ONLINE_MODE_END (17), E_MODE_ONLINE_FREE_BURN_LOBBY (15) and
                // E_MODE_NONE (-1); anything else fires. Values are spelled as literals
                // because this TU cannot include BrnGameStateSharedIO.h (see the header
                // note at the top of this file) -- each one is read off the asm's `cmpwi`.
                CGS_ASSERT_AT(meGameModeType == 9 || meGameModeType == 7 ||
                           BrnGameState::GameStateModuleIO::IsOnlineStuntRun(meGameModeType) || meGameModeType == 15 || meGameModeType == -1,
                           "BrnGameState::GameStateModuleIO::E_MODE_TRAFFIC_ATTACK == meGameModeType"
                           " || BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK == meGameModeType"
                           " || GsmIO::IsOnlineStuntRun( meGameModeType )"
                           " || BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY == meGameModeType"
                           " || BrnGameState::GameStateModuleIO::E_MODE_NONE == meGameModeType", CGS_ARTIST_FILE, 2271); // cpp:2271

                miScoreCurrent    = lpAttack->miCurrentScore;             // stwx +0x9FC4
                miScoreTarget     = lpAttack->miTargetScore;              // stwx +0x9FC8
                miScoreCombo      = lpAttack->miComboScore;               // stw  +0x9FCC
                miComboMultiplier = lpAttack->miComboMultiplier;          // stw  +0x9FD0

                muCurrentStunts          = lpAttack->muCurrentStunts;          // stwx  +0xAC64
                muAllStunts              = lpAttack->muAllStunts;              // stwx  +0xAC68
                mfComboWarningTimeActive = lpAttack->mfComboWarningTimeActive; // stfsx +0xAC6C
                mbComboWarningActive     = lpAttack->mbComboWarningActive;     // stbx  +0xAC70
                mbComboInProgress        = lpAttack->mbComboInProgress;        // stbx  +0xAC71
        // ⭐⭐ [road-rage wave 2026-09-02] THE ROAD RAGE TAKEDOWN FEED, consumer half.
        //
        // X360 jpt_825101AC case 46 @0x82510888..0x825108E4 -- GuiRoadRageScoreUpdate. The
        // third sub-switch rebases by 0x17C (380), so case 46 == GUI event id 426. Producer:
        // BridgeGameStateToGui's mode-3 arm @0x823EEDD8, landed in
        // GameSource/Game/GameBridgeGameStateToX_EventStatusGuiEvents.cpp.
        //
        // ⛔ THE ID IS 426, NOT THE DWARF'S 421 (see the type's banner in BrnGuiEventTypeDefs.h).
        //
        // Two stores, in the console's own order:
        //     lwz r11, 0(r30) ; ori r10, 0x9FBC ; stwx    -- miTakedownsCurrent
        //     lwz r11, 4(r30) ; ori r9,  0x9FC0 ; stwx    -- miTakedownTarget
        // These are the two words GetCurrentTakedownsInEvent / GetTargetTakedownsInEvent
        // (@0x8240F4B0 / @0x8240F550, below) hand the HUD.
        // ================================================================================
        case 426:
            {
                const BrnGui::GuiRoadRageScoreUpdate* lpRoadRageScore =
                    reinterpret_cast<const BrnGui::GuiRoadRageScoreUpdate*>(lpEvent);
=======

                // the merged 8-byte ScoringOutputInterface::maStunts[0] pair
                maStuntToDisplay[0].miStuntId  = lpAttack->maStunts[0].meStuntType;   // stw +0xAC5C
                maStuntToDisplay[0].miField_04 = lpAttack->maStunts[0].miStuntScore;  // stw +0xAC60

                // @0x82510A0C: both words are RELOADED from the cache, not reused from the
                // payload -- reproduced as written.
                if (miScoreCombo != 0)
                {
                    miLastStuntScore         = miScoreCombo;        // stwx +0x9FD4
                    miLastStuntMultiplier = miComboMultiplier;   // stwx +0x9FD8
                }
            }
            break;

        case 432:   // DWARF cpp:2240 lpScoreUpdate; the payload word is the rival's damage.
            CGS_ASSERT_AT(meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_PURSUIT,
                          "BrnGameState::GameStateModuleIO::E_MODE_PURSUIT == meGameModeType", CGS_ARTIST_FILE, 2302);
            miPursuitRivalDamageLeft_9FE8 = miPursuitRivalTotalDamage - *reinterpret_cast<const s32*>(lpEvent);
            break;

        // ================================================================================
        // ⭐⭐⭐ [showtime score wave 2026-08-29] THE SHOWTIME SCORE FEED, consumer half.
        //
        // X360 jpt_825101AC case 54 @0x82510AA0..0x82510B28 -- GuiCrashScoreUpdate. The third
        // sub-switch rebases by 0x17C (380), so case 54 == GUI event id 434. Producer:
        // BridgeGameStateToGui's mode-{2,16} arm @0x823EEE18, landed in
        // GameSource/Game/GameBridgeGameStateToX_EventStatusGuiEvents.cpp.
        //
        // ⛔ THE ID IS 434, NOT THE DWARF'S 429 (see the type's banner in
        // BrnGuiEventTypeDefs.h). 429-380 == 49 lands in this switch's DEFAULT case list, so a
        // producer built from the DWARF id would post into silence.
        //
        // Three stores, in the console's own order (+0x04 first, then +0x00, then the float):
        //     lwz r11, 4(r30) ; ori r10, 0xA008 ; stwx    -- miShowTimeComboMultiplier
        //     lwz r11, 0(r30) ; ori r9,  0xA004 ; stwx    -- miShowTimeCarsCrashed
        //     lfs f0, 0xC(r30); ori r8,  0xA00C ; stfsx   -- mfShowTimeDistanceTravelled
        // ⚠️ The record's +0x08 (miScoreMultiplier) IS NOT CONSUMED. The console has no store
        // for it here and no cache member to store it in; that is transcribed, not an omission.
        // ================================================================================
        case 434:
            {
                const BrnGui::GuiCrashScoreUpdate* lpCrashScoreUpdate =
                    reinterpret_cast<const BrnGui::GuiCrashScoreUpdate*>(lpEvent);

                // @0x82510AA0..0x82510AEC -- GsmIO::IsShowtimeGameMode(meGameModeType), i.e.
                // `== 2 || == 0x10`. Spelled as literals for the same reason every other assert
                // in this switch is: this TU cannot include BrnGameStateSharedIO.h (see the
                // header note at the top of the file). Both values are read off the asm's cmpwi.
                // Non-gating, exactly like the console's: it fires and then stores anyway.
                CGS_ASSERT_AT(BrnGameState::GameStateModuleIO::IsShowtimeGameMode(meGameModeType),
                           "GsmIO::IsShowtimeGameMode(meGameModeType)", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 2312);   // cpp:2312

                miShowTimeComboMultiplier   = lpCrashScoreUpdate->miComboMultiplier;    // stwx  +0xA008
                miShowTimeCarsCrashed       = lpCrashScoreUpdate->miCarsCrashed;        // stwx  +0xA004
                mfShowTimeDistanceTravelled = lpCrashScoreUpdate->mfDistanceTravelled;  // stfsx +0xA00C
            }
            break;

        case 471:
            mu8EATraxChyronActive = *reinterpret_cast<const u8*>(lpEvent);
            break;

        case 451:   // the local player was eliminated
            maOnlinePlayerEliminated[mGuiPlayerInfo.mePlayerActiveRaceCarIndex] = true;
            break;

        case 450:   // DWARF cpp:2558 lpEliminated: the payload is the race car index.
            maOnlinePlayerEliminated[*reinterpret_cast<const EActiveRaceCarIndex*>(lpEvent)] = true;
            break;

        case 563:   // DWARF cpp:2602 GuiOnlineCarStatusEvent {race car index, in-car-select flag}
            CGS_ASSERT_AT(lpEvent != 0, "lpCarSelectStatusEvent", CGS_ARTIST_FILE, 2682);
            CGS_ASSERT_AT(*reinterpret_cast<const EActiveRaceCarIndex*>(lpEvent) >= E_ACTIVE_RACE_CAR_INDEX_0,
                          "lpCarSelectStatusEvent->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 2685);
            CGS_ASSERT_AT(*reinterpret_cast<const EActiveRaceCarIndex*>(lpEvent) < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                          "lpCarSelectStatusEvent->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2686);
            maOnlinePlayerInCarSelect[*reinterpret_cast<const EActiveRaceCarIndex*>(lpEvent)] = reinterpret_cast<const bool*>(lpEvent)[4];
            break;

        case 501:
        {
            const GuiPFXHookEnumeration* lpEnumeration = reinterpret_cast<const GuiPFXHookEnumeration*>(lpEvent);
            CGS_ASSERT_AT(lpEnumeration != 0, "lpEnumeration != NULL", CGS_ARTIST_FILE, 2694);
            mPFXHookEnumeration = *lpEnumeration;
            break;
        }

        case 524:   // the replay module's status: keep the reels in use (ARTIST 0x82510C48..0x82510CB8)
            mReplayStatusInterface = reinterpret_cast<const GuiReplayStatusEvent*>(lpEvent)->mInterface;
            miReplaySlotsUsed = 0;
            for (s32 liReel = 0; liReel < BrnReplays::ReplayIO::KI_NUMREELS; ++liReel)
            {
                maReplayReelForSlot[miReplaySlotsUsed] = mReplayStatusInterface.GetReel(liReel);
                if (maReplayReelForSlot[miReplaySlotsUsed]->mbUsed == true)
                    ++miReplaySlotsUsed;
            }
            break;

        case 442:
        {
            const GuiEventRivalryFullInfoResponse* lpRival = reinterpret_cast<const GuiEventRivalryFullInfoResponse*>(lpEvent);
            mRivalInfo = *lpRival;
            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                if (mGuiPlayerInfo.mePlayerActiveRaceCarIndex != leActiveRaceCarIndex)
                {
                    const CgsID lNetworkPlayerID = mRaceCarInfo.mauRivalID[leActiveRaceCarIndex];
                    for (s32 liRival = 0; liRival < lpRival->miRivalsReturned; ++liRival)
                    {
                        if (lpRival->maRivalIds[liRival] == lNetworkPlayerID)
                            maRivalryStatus[leActiveRaceCarIndex] = lpRival->maRivalryStatus[liRival];
                    }
                }
            }
            break;
        }

        case 506:   // DWARF cpp:2754 lpSystemUserProfileEvent
            CGS_ASSERT_AT(*reinterpret_cast<CgsGui::SystemUserProfile* const*>(lpEvent) != 0,
                          "lpSystemUserProfileEvent->mpSystemUserProfilePointer", CGS_ARTIST_FILE, 2850);
            mpSystemUserProfile = *reinterpret_cast<CgsGui::SystemUserProfile* const*>(lpEvent);
            break;

        case 396:
        {
            const GuiShowtimeScoreUpdate* lpUpdate = reinterpret_cast<const GuiShowtimeScoreUpdate*>(lpEvent);
            CGS_ASSERT_AT(lpUpdate->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                       "lpShowtimeUpdate->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 2887);
            CGS_ASSERT_AT(lpUpdate->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "lpShowtimeUpdate->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2888);
            maShowtimeScoreData[lpUpdate->meActiveRaceCarIndex] = *lpUpdate;
            break;
        }

        case 553:
            mbAutoSaveEnabled = *reinterpret_cast<const bool*>(lpEvent);
            break;

        // ---- X360 case 556 (GuiEventEventStateResponse): `memcpy(this + 79324, payload, 1404)` --
        // the game state's Array<ProfileEvent,175> of DISCOVERED events lands in mProfileEventState
        // (1400 bytes of records + the count word GetNumProfileEvents / GetProfileEvent read).
        // SatNavRenderer and CrashNavIconRenderer refresh their icon caches on the same event id.
        // LANDED 2026-09-10 -- see E_EVENT_EVENT_STATE_REQUEST for the whole chain.
        case 556:
            mProfileEventState = *reinterpret_cast<const BrnGui::GuiEventEventStateResponse*>(lpEvent);
            break;

        // ARTIST 0x82510E7C..0x82510EC0: player-car change, whole CgsID
        // stores to both cache members consumed by the map and minimap.
        case 415:
        {
            CGS_ASSERT_AT(*reinterpret_cast<const CgsID*>(lpEvent) != 0, "lpChangeCarEvent->mCarId != kCGSID_NULL", CGS_ARTIST_FILE, 3056);
            mGuiPlayerInfo.mSelectedCarId = *reinterpret_cast<const CgsID*>(lpEvent);
            mGuiPlayerInfo.mOriginalCarId = GetOriginalCarId(*reinterpret_cast<const CgsID*>(lpEvent));
            break;
        }

        case 570:
            miCamStatus = reinterpret_cast<const GuiEventCamStatus*>(lpEvent)->meCamStatus;
            break;

        case 445:   // an online team change restarts the burning home run's checkpoints
            if (meGameModeType == 13)
                miCheckpointReached = 0;
            break;

        case 592: // ARTIST 0x82510F1C: rendered replay car, indexed by the payload word.
            maReplayARCRendered[*reinterpret_cast<const s32*>(lpEvent)] = true;
            break;

        default:
            break;
        }
    }

    // @ 0x824F87B8 -- the hash-taking face.
    void GuiCache::AppendExpectedAptComponent(GuiFlow leFlow, u32 luComponentNameHash)
    {
        mStateLoadingHelper.AppendExpectedAptComponent(leFlow, luComponentNameHash);
    }

    // @ 0x824F87C0 -- the name-taking entry: walk the name to its NUL (the asm's
    // `while (*p++);` length measure), hash the bytes with the container CRC-32,
    // then register the hash. CalculateHash takes a mutable char*; the component
    // names are read-only ids so the cast is harmless (the hash never writes).
    void GuiCache::AppendExpectedAptComponent(GuiFlow leFlow, const char* lpacComponentName)
    {
        const u32 luComponentNameHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpacComponentName),
            static_cast<int>(std::strlen(lpacComponentName)));
        mStateLoadingHelper.AppendExpectedAptComponent(leFlow, luComponentNameHash);
    }

    // GetTimeStep -- no standalone X360 symbol (header-inline; the cache's leading
    // GuiEventTimeInfo delta word). Declared out-of-line in the committed header, so
    // the body lives here.
    // f32 GuiCache::GetTimeStep() const: header-inline (BrnGuiCache.h).




    // The per-frame time latch (see the header note). Copies GUI event 26's two words into
    // the cache's leading GuiEventTimeInfo pair.
    void GuiCache::RecTimeInfo(const CgsGui::GuiEventTimeInfo* lpTimeInfo)
    {
        CGS_ASSERT(lpTimeInfo != 0, "lpTimeInfo");
        if (lpTimeInfo == 0)
            return;

        mTimeInfo = *lpTimeInfo;
    }

    // @ X360 far member +0xB878 -- hand out the embedded player-options profile
    // block (the X360 callers inline the address computation; the accessor is the
    // named PC face of that far member). The block is reserved opaque in the
    // header (see the layout note there); it is typed here, in the one TU that
    // can safely see the profile header.
    // OptionsDataProfile* GuiCache::GetOptionsDataProfile(): header-inline (BrnGuiCache.h).




    // @ 0x824EC008. DWARF BrnGuiCache.h:399 luActualUnloadPendingCount / :400 luIndex, the stream
    // at :415; ARTIST asserts at :397 and fires the streamed count mismatch at :417.
    void StateLoadingHelper::IncrementUnloadPending()
    {
        ++muPendingUnloadCount;
        CGS_ASSERT_AT(muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH,
                      "muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH", CGS_ARTIST_BRNGUICACHE_FILE, 397);

        u32 luActualUnloadPendingCount = 0;
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState == E_STATE_UNLOADING
                || maResources[luIndex].meState == E_STATE_LOAD_CANCELLED
                || maResources[luIndex].meState == E_STATE_UNLOAD_REQUESTED)
            {
                ++luActualUnloadPendingCount;
            }
        }

        CGS_ASSERT_STREAM_AT(muPendingUnloadCount == luActualUnloadPendingCount,
                             "Pending Unload count does not equal real pending unload count. This is skipable but might crash with out of memory error. Expected unload count: "
                             << muPendingUnloadCount << " Actual unload count: " << luActualUnloadPendingCount << "\n",
                             CGS_ARTIST_BRNGUICACHE_FILE, 417);
        muPendingUnloadCount = luActualUnloadPendingCount;
    }

    // @ 0x824EC1E8. DWARF BrnGuiCache.h:441 / :442 locals, stream at :457; asserts at :439 and :459.
    void StateLoadingHelper::DecrementUnloadPending()
    {
        --muPendingUnloadCount;
        CGS_ASSERT_AT(muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH,
                      "muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH", CGS_ARTIST_BRNGUICACHE_FILE, 439);

        u32 luActualUnloadPendingCount = 0;
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState == E_STATE_UNLOADING
                || maResources[luIndex].meState == E_STATE_LOAD_CANCELLED
                || maResources[luIndex].meState == E_STATE_UNLOAD_REQUESTED)
            {
                ++luActualUnloadPendingCount;
            }
        }

        CGS_ASSERT_STREAM_AT(muPendingUnloadCount == luActualUnloadPendingCount,
                             "Pending Unload count does not equal real pending unload count. This is skipable but might crash with out of memory error. Expected unload count: "
                             << muPendingUnloadCount << " Actual unload count: " << luActualUnloadPendingCount << "\n",
                             CGS_ARTIST_BRNGUICACHE_FILE, 459);
        muPendingUnloadCount = luActualUnloadPendingCount;
    }

    // =====================================================================
    //  GuiCache scalar / pointer snapshot accessors.
    //
    //  Each is a thin read of one cached member, guarded by the game's debug
    //  assert (CGS_ASSERT is a no-op in this build, matching the X360 release
    //  assert machinery). Offsets / branch senses are taken straight from the
    //  X360 ARTIST asm; members are accessed BY NAME against the recovered
    //  GuiCache layout in BrnGuiCache.h.
    // =====================================================================

    // GetCurrentTimeInEvent is header-inline in BrnGuiCache.h.

    // GetTargetTimeInEvent is header-inline in BrnGuiCache.h.

    // GetOpponentsInEvent (@0x8240F450) is header-inline in BrnGuiCache.h.

    // GetEventDestinationDistrict is header-inline in BrnGuiCache.h.

    // GetCheckpointReached (@0x824EC468) is header-inline in BrnGuiCache.h.

    // GetCurrentTakedownsInEvent is header-inline in BrnGuiCache.h.

    // GetTargetTakedownsInEvent is header-inline in BrnGuiCache.h.

    // GetCurrentScoreInEvent is header-inline in BrnGuiCache.h.

    // GetTargetScoreInEvent is header-inline in BrnGuiCache.h.

    // GetCurrentComboInEvent is header-inline in BrnGuiCache.h.

    // GetMultiplierInEvent is header-inline in BrnGuiCache.h.

    // GetPursuitCarID is header-inline in BrnGuiCache.h.

    // GetShutdownCarID is header-inline in BrnGuiCache.h.

    // GetTrophyCarUnlockType is header-inline in BrnGuiCache.h.

    // GetActiveRoadRuleScoringMode (@0x8240FC28) is header-inline in BrnGuiCache.h (h:4210).

    // @ 0x82472E78 -- the per-score-type road-rule live flags (@0xAC44). [H2 wave
    // 2026-08-25: body landed with the FBurnMainHudState WFInit sweep -- the H2 link
    // round caught the declaration-only state.]
    // (IsRoadRuleActive: this TU's assert-less copy retired 2026-08-27 -- the faithful body
    // with the console's two "Invalid score type" asserts lives in BrnGuiCache_wB_08.cpp,
    // which mounted this wave for ZoomSatNavOut; two definitions were LNK2005.)

    // The sat-nav renderer's world-camera lane (@0x4AE0; header note). [H2 wave
    // 2026-08-25: same link round -- the header promised "body links from the GuiCache
    // TU" but none had landed.]
    // const Vector4& GuiCache::GetWorldCameraPosition() const: header-inline (BrnGuiCache.h).




    // GetFreeburnChallengeManager (@0x8240F168) is header-inline in BrnGuiCache.h.

    // ⭐ [stuntrace] X360-INLINED at BrnGuiCache.h:2374 -- BrnGui::GuiModule::Construct
    // @0x82518028 fires the "lpChallengeManager" assert then stores the module's own
    // FreeburnChallengeManager into the cache (`*(gm + 1021868) = gm + 309584`, i.e.
    // cache+0x406C). Sole writer of the member the accessor above asserts.
    void GuiCache::SetChallengeManager(FreeburnChallengeManager* lpChallengeManager)
    {
        CGS_ASSERT_AT(lpChallengeManager != 0, "lpChallengeManager", CGS_ARTIST_BRNGUICACHE_FILE, 2374);   // BrnGuiCache.h:2374
        mpChallengeManager = lpChallengeManager;
    }

    // GetHudMessageController is header-inline in BrnGuiCache.h.

    // GetHudMessageDirector (@0x82472D58) is header-inline in BrnGuiCache.h.

    // GetTime (@0x8240F0B0) is header-inline in BrnGuiCache.h (DWARF h:825).

    // GetWorldDataController is header-inline in BrnGuiCache.h.

    // X360-INLINED at BrnGuiCache.h:2310 -- BrnGui::GuiModule::Construct @0x82518028 fires
    // the "lpController" assert then stores the module's own WorldDataController into the
    // cache (`*(gm + 1021860) = gm + 307836`, i.e. cache+0x4064).
    void GuiCache::SetWorldDataController(WorldDataController* lpController)
    {
        CGS_ASSERT(lpController != 0, "lpController");   // BrnGuiCache.h:2310
        mpWorldDataController = lpController;
    }

    // @ (far member +40536) -- the active game-mode the GUI reads to pick mode-specific
    // apt key-frames. Plain read, no assert in the X360 path.
    // s32 GuiCache::GetCurrentGameModeType() const: header-inline (BrnGuiCache.h).




    // @ (far member +0xA9C8 / 43464) -- the online lobby's vehicle-choice / host-game state
    // word. Plain read, no assert in the X360 path (every reader inlines a bare `lwzx`).
    // First mounted caller: CarSelectVehicle::HandleLobbyPlayerList (BrnCarSelectVehicle_Input.cpp,
    // event 244); the other caller, BrnCarSelectOnlineEnd.cpp, is still unmounted.
    // s32 GuiCache::GetOnlineHostGameState() const: header-inline (BrnGuiCache.h).




    // @ (far member +0x13B58 / 80728) -- the latched BrnGui::GuiEventCamStatus word.
    // Every X360 reader inlines a bare `lwzx` of this slot and tests it against zero; there
    // is no out-of-line accessor in the image, so this one exists purely to keep the
    // component TUs off a raw offset. Plain read, no assert (none of the fifteen X360 read
    // sites guards it).
    // s32 GuiCache::GetCamStatus() const: header-inline (BrnGuiCache.h).




    // [gateui] @ (far member +0x405C / 16476) -- the player profile the cache latches.
    // Same situation as GetCamStatus: there is NO out-of-line X360 accessor (every reader
    // inlines the `lwz mpGuiCache+0x405C`, e.g. OdometerComponent::Construct @0x82415088
    // and HudMessageAnalyzer::Update's 100%-viewed gate @0x825275xx), so this exists purely
    // to keep those TUs off a raw offset. Plain read, no assert -- none of the X360 read
    // sites guards it. The header has declared it since the odometer wave; the body was
    // never landed, which left HudMessageAnalyzer::Update unlinkable.
    // const BrnProgression::Profile* GuiCache::GetProgressionProfile() const: header-inline (BrnGuiCache.h:1588).
    // DWARF has no non-const twin: the credits-cheat write at CrashNavSettings::HandleControllerInput
    // @0x824D916C is GuiCache::UnlockCredits (header-inline, BrnGuiCache.h:1610).




    // [H1] @ (far member +0x13B94 / 80788) -- the odometer's offline-distance readout
    // source (OdometerComponent::Update @0x82424160 is the attested reader; the header
    // member note carries the same cite). Same no-out-of-line-accessor situation as
    // GetProgressionProfile above: the header has declared it since the odometer wave, the body was
    // never landed, which left the odometer TU unlinkable the moment it was mounted.
    // f32 GuiCache::GetDistanceDriven() const: header-inline (BrnGuiCache.h).




    // ---- the player-name string ids -------------------------------------------------
    // Namespace-scope .data const char* pointers on X360 (off_82F278AC / off_82F278B0),
    // shared with BrnGuiModule.cpp's UpdatePlayerName -- which is the writer side: it
    // AddString()s the live gamertag into the language database under exactly these two
    // ids (and falls back to the "DEFAULTPLAYERNAME" / "DEFAULTPLAYERNAMEQUOTED" database
    // entries, off_82F278B4 / off_82F278B8, when XUserGetName fails). Literals read from
    // BURNOUT_X360_ARTIST.XEX. They live here because this TU owns the two accessors; the
    // GuiModule TU picks them up by declaration when it grows UpdatePlayerName.
    // Non-const pointers: ARTIST loads them from .data (lwz r3, off_82F278AC @0x824EE7B4).
    const char* KAPC_PLAYER_NAME_STRING_ID          = "PLAYER_NAME_STRING_ID";    // @0x8206E7DC
    const char* KAPC_PLAYER_NAME_QUOTED_STRING_ID   = "PLAYER_NAME_STRING_ID_Q";  // @0x8206E7C4

    // @ 0x824EE7B0 -- `lwz r3, off_82F278AC; blr`. No `this` access, no assert.
    const char* GuiCache::GetPlayerName() const
    {
        return KAPC_PLAYER_NAME_STRING_ID;
    }

    // @ 0x824EE7C0 -- `lwz r3, off_82F278B0; blr`. No `this` access, no assert.
    const char* GuiCache::GetPlayerNameInQuotes() const
    {
        return KAPC_PLAYER_NAME_QUOTED_STRING_ID;
    }

    // The GuiCache layout pin (GuiCache::_AssertLayout) now lives ONCE, inline in
    // BrnGuiCache.h, as the comprehensive GC_FAR block that pins every asm-attested far member
    // relative to mv4WorldCameraPosition (plus the pointer-invariant prefix). The former,
    // narrower copy that lived here was a redefinition of that inline (C2084) and pinned a
    // strict subset of the same offsets, so it has been removed -- the header version is
    // canonical and supersedes it.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_01.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Three GuiCache event-snapshot accessors,
// each a thin read of one cached member guarded by the game's debug assert (CGS_ASSERT is
// a no-op in this build, matching the X360 release assert machinery). Offsets / branch
// senses are taken straight from the X360 ARTIST asm; members are accessed BY NAME against
// the recovered GuiCache layout in BrnGuiCache.h.

namespace BrnGui
{
    // @ 0x8240F018 -- resolve the freeburn challenge list through the owned world-data
    // controller. Asserts the controller is present, forwards to its accessor, then asserts
    // the returned list is non-null. The X360 passes the controller pointer straight to
    // WorldDataController::GetFreeburnChallengeList and tail-returns its r3 unchanged.
    // [gateui r3] The reinterpret_cast that used to sit here is GONE: it only existed to
    // bridge BrnGuiWorldDataController.h's phantom `BrnGui::ChallengeList` forward
    // declaration (a type defined nowhere in the tree) to the real BrnResource::ChallengeList
    // this header already spells. That header now names the real type, so both sides agree
    // and the passthrough is a plain forward.
    const BrnResource::ChallengeList* GuiCache::GetFreeburnChallengeList() const
    {
        CGS_ASSERT_AT(mpWorldDataController != 0,
            "mpWorldDataController", CGS_ARTIST_BRNGUICACHE_FILE, 2133 /* ARTIST 0x8240F04C */);

        const BrnResource::ChallengeList* lpChallengeList =
            mpWorldDataController->GetFreeburnChallengeList();
        CGS_ASSERT_AT(lpChallengeList != 0,
            "lpChallengeList", CGS_ARTIST_BRNGUICACHE_FILE, 2136 /* ARTIST 0x8240F07C */);
        return lpChallengeList;
    }

    // GetCheckpointsInEvent is header-inline in BrnGuiCache.h.

    // GetDistanceInEvent is header-inline in BrnGuiCache.h.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_02.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Online-player / stunt-list accessors that
// index the cache's far member tables at their asm-proven offsets. CGS_ASSERT is a no-op
// in this build (CgsAssert.h), matching the project convention for the X360 assert
// machinery -- each getter fires the bounds assert on a bad index, then returns the raw
// table element the release build would have.

namespace BrnGui
{
    // GetStuntToDisplay is header-inline in BrnGuiCache.h.

    // GetOnlinePlayerInfoByIndex (@0x8240F890) is header-inline in BrnGuiCache.h.

    // GetCurrentOnlinePlayerTeam (@0x8240F910) is header-inline in BrnGuiCache.h.

    // GetActiveRaceCarFromNetworkId (DWARF h:785) is header-inline in BrnGuiCache.h.

    // The team modes (12 / 14) colour a car by its lobby
    // team (1..8 -> 2, 3, 1, 4, 5, 6, 7, 8); the other modes by its lobby colour index
    // (0..7 -> 1, 2, 3, 5, 4, 6, 7, 8). An out-of-range team reads as disconnected (11), an
    // out-of-range colour index as none (0).
    s32 GuiCache::GetOnlinePlayerColourFromARCI(EActiveRaceCarIndex leRequestedIndex)
    {
        const bool lbTeamMode =
            (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE) ||
            (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN);

        if (IsActiveRaceCarDisconnected(leRequestedIndex) == true)
            return 11;
        if (IsOnlinePlayerEliminated(leRequestedIndex) == true)
            return 10;

        for (s32 liPlayerIndex = 0; liPlayerIndex < mLobbyPlayerInfoList.miNumberOfPlayers; ++liPlayerIndex)
        {
            const BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData* lpLobbyData =
                &mLobbyPlayerInfoList.maPlayerLobbyInfo[liPlayerIndex];
            if (GetActiveRaceCarFromNetworkId(lpLobbyData->mPlayerID) != leRequestedIndex)
                continue;

            if (lbTeamMode == false)
            {
                switch (lpLobbyData->miPlayerColourIndex)
                {
                case 0: return 1;
                case 1: return 2;
                case 2: return 3;
                case 3: return 5;
                case 4: return 4;
                case 5: return 6;
                case 6: return 7;
                case 7: return 8;
                default:
                    CGS_FAIL_STREAM_AT("Colour index out of range: " << lpLobbyData->miPlayerColourIndex << "\n", CGS_ARTIST_FILE, 4313);
                    return 0;
                }
            }
            else
            {
                switch (lpLobbyData->mePlayerTeam)
                {
                // Case order matters to the XDK's merging of identical return blocks across the colour and team
                // switches: with case 2 first, ARTIST's layout results (the `return 3` block after the team table,
                // 0x824EEACC, shared with colour case 2; `return 2` kept in the colour arm, 0x824EE9D0).
                case 2: return 3;
                case 1: return 2;
                case 3: return 1;
                case 4: return 4;
                case 5: return 5;
                case 6: return 6;
                case 7: return 7;
                case 8: return 8;
                default:
                    CGS_FAIL_STREAM_AT("Team index out of range: " << lpLobbyData->mePlayerTeam << "\n", CGS_ARTIST_FILE, 4333);
                    return 11;
                }
            }
        }
        return 0;
    }
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_03.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Two ARCI-indexed online-player state
// accessors from the GuiCache online-lobby table span (@0xB84C..). Each bounds-checks
// the E_ACTIVE_RACE_CAR_INDEX argument via the debug assert front-end (a no-op through
// CgsAssert.h in this build) and then reads the corresponding bool lane. Store-for-store
// with the X360 asm; raw far offsets map to the frozen header's named members.

namespace BrnGui
{
    // GetOnlinePlayerDisconnected is header-inline in BrnGuiCache.h.

    // IsOnlinePlayerEliminated is header-inline in BrnGuiCache.h.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_05.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. GuiCache race-car-info accessors
// (mRaceCarInfo SoA, ARCI-indexed). Each reads one named lane at its asm-proven
// offset, guarded by the game's debug asserts (CGS_ASSERT is a no-op in this
// build, matching the X360 release assert machinery). Offsets / branch senses
// come straight from the X360 ARTIST asm; members are accessed BY NAME against
// the recovered GuiCache layout in BrnGuiCache.h.

namespace BrnGui
{
    // GetRaceCarPosition is header-inline in BrnGuiCache.h.

    // IsRaceCarCrashing is header-inline in BrnGuiCache.h.

    // IsActiveRaceCarIndexUsed is header-inline in BrnGuiCache.h.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_04.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. GuiCache online-mode accessors that index
// the cache's far member tables at their asm-proven offsets. CGS_ASSERT is a no-op in this
// build (CgsAssert.h), matching the project convention for the X360 assert machinery -- each
// getter fires its bounds/validity assert, then returns the raw table element the release
// build would have.

namespace BrnGui
{
    // GuiCache::GetNumPresetEvents (ARTIST COMDAT 0x8241E778) is header-inline in BrnGuiCache.h.

    // @ 0x8240FB50 -- landmark index for the given online checkpoint slot in the current
    // online round. Bounds-checks the checkpoint against KI_MAX_LANDMARKS_IN_MODE, asserts
    // the online game-mode options table (@0xA800) is present, then bounds-checks the live
    // round index (@0xA7FC) against KU_MAX_ONLINE_ROUNDS_IN_MODE and forwards to the round's
    // Event::GetLandmark (base + 44*miOnlineRoundIndex; sizeof(Event) == 44).
    BrnGameState::LandmarkIndex
        GuiCache::GetOnlineLandmarkIndex(s32 liCheckpointIndex) const
    {
        using namespace BrnGameState::GameStateModuleIO;
        CGS_ASSERT_AT(liCheckpointIndex >= 0 && liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE,
                      "( liCheckpointIndex >= 0 ) && ( liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE )",
                      CGS_ARTIST_BRNGUICACHE_FILE, 4138);
        CGS_ASSERT_AT(GetOnlineGameModeOptions() != 0, "GetOnlineGameModeOptions()", CGS_ARTIST_BRNGUICACHE_FILE, 4139);
        CGS_ASSERT_AT(miOnlineRoundIndex >= 0 && static_cast<u32>(miOnlineRoundIndex) < KU_MAX_ONLINE_ROUNDS_IN_MODE,
                      "( GetOnlineRoundIndex() >= 0 ) && ( static_cast<uint32_t>( GetOnlineRoundIndex() ) < "
                      "BrnGameState::GameStateModuleIO::KU_MAX_ONLINE_ROUNDS_IN_MODE )",
                      CGS_ARTIST_BRNGUICACHE_FILE, 4140);
        return GetOnlineGameModeOptions()->maEvents[miOnlineRoundIndex].GetLandmark(liCheckpointIndex);
    }

    // GetOnlinePlayerInCarSelect is header-inline in BrnGuiCache.h.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_07.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX (GuiCache accessor wave, part 07).
// Offline profile-event CgsArray accessors, each a thin read/index of one named far
// member guarded by the game's debug assert (CGS_ASSERT is a no-op in this build,
// matching the X360 release assert machinery). Offsets / branch senses are taken
// straight from the ARTIST asm; members are accessed BY NAME against the recovered
// GuiCache layout in BrnGuiCache.h.

namespace BrnGui
{
    // GetNumProfileEvents / GetProfileEvent are header-inline (BrnGuiCache.h, DWARF h:1386/1389).
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_09.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. GuiCache accessors/setters; each reads or
// writes one named member at its asm-proven offset, guarded by the game's debug assert
// (CGS_ASSERT is a no-op in this build, matching the X360 release assert machinery).

namespace BrnGui
{
    // GetPresetRace is header-inline in BrnGuiCache.h.

    // @ 0x824EC3C8 -- latch the map-icon manager pointer (v3[4120] = a2, i.e.
    // mpMapIconManager @0x4060). Asserts the incoming pointer is non-null.
    void GuiCache::SetMapIconManager(MapIconManager* lpMapIconManager)
    {
        CGS_ASSERT_STREAM_AT(lpMapIconManager != 0, "Invalid map icon manager", CGS_ARTIST_BRNGUICACHE_FILE, 2102);
        mpMapIconManager = lpMapIconManager;
    }

    // HasRaceCarFinished is header-inline in BrnGuiCache.h.
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_10.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. A trio of GuiCache leaves that walk
// the profile / replay tables: the car-unlock-pending determination, the GUI-slot ->
// replay-reel-index resolver, and the per-ARCI "replay actor rendered" flag read. Each
// mirrors the X360 ARTIST asm store-for-store; the debug asserts are the game's release
// CGS_ASSERT (a no-op in this build, matching the X360 assert machinery).


namespace BrnGui
{
    namespace
    {
        // XUserGetSigninState result for "signed in to the online service".
        const u32 KU_SIGNIN_STATE_LIVE = 2;

        // The privilege id the console passes for the multiplayer-sessions check.
        // FLAG: named after the platform privilege; only the value 254 is attested.
        const u32 KU_XPRIVILEGE_MULTIPLAYER_SESSIONS = 254;

        // The guest bit of the sign-in flags word (the same mask the login manager tests).
        const u32 KU_SIGNIN_INFO_GUEST_FLAG_MASK = 0x02;


    }

    // @ 0x824EC678 -- scan the player's profile car list for any unlocked car whose
    // unlock sequence has not yet been shown. Sets mbCarUnlockDetermined on entry, then
    // mbCarUnlockPending == true iff such a car exists (empty list -> pending == false).
    // DWARF BrnGuiCache.h:4953 (liProfileIndex) / :4959 (lpProfileCar); ARTIST's `lpProfileCar` assert names the
    // header at :5109, and its index assert is the inlined Profile::GetCarData's (BrnProfile.h:1923).
    void GuiCache::DetermineCarUnlockPending(const BrnProgression::Profile* lpProfile)
    {
        mbCarUnlockDetermined = true;

        for (s32 liProfileIndex = 0; liProfileIndex < lpProfile->GetCarCount(); ++liProfileIndex)
        {
            const BrnProgression::CarData* lpProfileCar = lpProfile->GetCarData(liProfileIndex);
            CGS_ASSERT_AT(lpProfileCar != 0, "lpProfileCar",
                          "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 5109);

            // CarData::mbUnlockSequenceAlreadyShown @+0x0A: 0 == unlock still to be shown.
            if (!lpProfileCar->WasUnlockSequenceAlreadyShown())
            {
                mbCarUnlockPending = true;
                return;
            }
        }

        mbCarUnlockPending = false;
    }

    // @ 0x824EEBE0 -- resolve a GUI replay slot index to the underlying reel index by
    // linear-searching the embedded ReplayStatusInterface's reels for the one matching the
    // slot's cached reel handle (maReplayReelForSlot). Bounds-asserts the slot, then asserts
    // the reel was located.
    s32 GuiCache::ReplayConvertGuiSlotIndexToReelIndex(s32 liSlotIndex) const
    {
        CGS_ASSERT_AT(liSlotIndex >= 0, "liSlotIndex >= 0", CGS_ARTIST_FILE, 4419);
        CGS_ASSERT_AT(liSlotIndex < 6, "liSlotIndex < BrnReplays::KI_MAX_REELS", CGS_ARTIST_FILE, 4420);
        CGS_ASSERT_AT(liSlotIndex < miReplaySlotsUsed, "liSlotIndex < miReplaySlotsUsed", CGS_ARTIST_FILE, 4421);

        // The cached slot->reel entry is the reel's address; find the reel index whose
        // StatusInterface::GetReel address matches it.
        const BrnReplays::Reel* lpReelForSlot = maReplayReelForSlot[liSlotIndex];
        s32 liReelIndex;
        for (liReelIndex = 0; liReelIndex < 6; ++liReelIndex)
        {
            if (lpReelForSlot == mReplayStatusInterface.GetReel(liReelIndex))
                break;
        }
        if (liReelIndex >= 6)
        {
            CGS_FAIL_STREAM_AT("Didn't find the reel thats requested : " << liSlotIndex << "\n",
                CGS_ARTIST_FILE, 4434);
        }
        return liReelIndex;
    }

    // @ 0x824EEDA8 -- has the replay actor for the given active-race-car index been rendered
    // (maReplayARCRendered @0x143E0). Range-asserts the ARCI.
    bool GuiCache::IsReplayARCRendered(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leARCI >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_FILE, 4443 /* ARTIST 0x824EEDD4 */);

        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leARCI < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE, 4444 /* ARTIST 0x824EEDF8 */);

        return maReplayARCRendered[leActiveRaceCarIndex];
    }

    // Is the active controller's profile allowed into multiplayer? Starts from "allowed", and
    // only a signed-in profile whose multiplayer-sessions privilege query succeeds narrows that
    // to the queried answer; a guest profile (the sign-in flags guest bit, read only when the
    // sign-in info query succeeds) is refused outright. A failed query leaves the running
    // answer alone -- so with no profile signed in the console answers "allowed".
    bool GuiCache::IsMultiplayerAllowed() const
    {
        const u32 luUserIndex = static_cast<u32>(miActiveControllerIndex);   // +0x4B38

        bool lbAllowed = true;
        BOOL lbPrivilegeResult;   // ARTIST 0x824EEB74: passed uninitialised (no store before the call)
        if (XUserGetSigninState(luUserIndex) == eXUserSigninState_SignedInToLive   // XDK enum: cmpwi
            && XUserCheckPrivilege(luUserIndex, XPRIVILEGE_MULTIPLAYER_SESSIONS,
                                   &lbPrivilegeResult) == 0)
        {
            lbAllowed = (lbPrivilegeResult == TRUE);
        }

        XUSER_SIGNIN_INFO lSigninInfo;
        if (XUserGetSigninInfo(luUserIndex, 0, &lSigninInfo) != 0
            || (lSigninInfo.dwInfoFlags & KU_SIGNIN_INFO_GUEST_FLAG_MASK)
                   != KU_SIGNIN_INFO_GUEST_FLAG_MASK)
        {
            return lbAllowed;
        }
        return false;
    }
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wH3b.cpp (wave H3b) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// BrnGuiCache_wH3b.cpp -- the sat-nav minimap slice's GuiCache leg (HUD H3b, 2026-08-25).
// The "bodies link from the GuiCache TU" rows the SatNavRenderer / MapIconManager mounts
// pulled onto the link closure:
//   GetEventStartInfoFromIndex/LightTriggerID/JunctionID/EventID @ 0x824F8830/8838/8988/8AF0
//   GetDriveThrough                  (X360-inlined; offsets from GetDriveThroughOrJunkyard-
//   GetNumberOfDriveThroughs          AtIndex @0x824FAC10: entries cache+0x7790 stride 0x30,
//                                     count cache+0x8030, bound assert BrnGuiCache.h:5164)
//   GetOnlineLandmarkInfoAtPositionInList
//   PresetEvent::GetPositionLookupId / GetEventId (word +0x20 / +0x28 of the 0x2C record)
//
// Recon: scratch h3b_dump8/9/10.txt (decomp + asm; the mCachedEventStarts stride-48 indexer
// @0x824F65E0 pins the display-record stride, the mEvents 7700-byte storage / 175 cap
// pins the preset stride 0x2C).

namespace BrnGui
{

// DWARF BrnGuiCache.cpp:3640..3731 (ARTIST asserts 3772 / 3801 / 3831). The four event-start lookups
// over mCachedEventStarts, in DWARF order: 0x824F8830 (index), 0x824F8838 (light trigger id),
// 0x824F8988 (junction id), 0x824F8AF0 (event id). Each loops `luIndex < GetNumEventStarts()` with
// the interface's GetNumEventStarts inlined (the CgsArray.h:336 guard repeats every iteration) and
// calls SetUpAllEventStartsInterface::GetEventStart 0x824F7688 out of line; a miss streams
// "Unable to find event start with <key>: " and returns NULL.
//
// The console's first two keys are compared the way their DWARF types are: LightTriggerId
// (+0x10) and the junction id (+0x14) unsigned (cmplw), the event id (+0x18) signed (cmpw). The
// light-trigger id is DWARF's LightTriggerId struct (BrnTraffic::LightTriggerId : BrnWorld::TriggerId,
// BrnTrafficLightTrigger.h:55); a miss prints its GetIndex(), the low 24 bits (`clrlwi r31, r28, 8`
// @0x824F8900), evaluated before the first operator<< call.
//
// On this build the table is filled by RecEvent's case 203 from the game state's
// SendSetUpAllEventStartsMessage, as on the console.
const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
GuiCache::GetEventStartInfoFromIndex(u32 luIndex) const
{
    return mCachedEventStarts.mEventStarts.GetEventStart(luIndex);
}

const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
GuiCache::GetEventStartInfoFromLightTriggerID(BrnTraffic::LightTriggerId lLightTriggerID) const
{
    for (u32 luIndex = 0; luIndex < mCachedEventStarts.mEventStarts.GetNumEventStarts(); ++luIndex)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mCachedEventStarts.mEventStarts.GetEventStart(luIndex);
        if (lpEventStart->GetLightTriggerID() == lLightTriggerID)
            return lpEventStart;
    }
    CGS_FAIL_STREAM_AT("Unable to find event start with light trigger id: "
                       << lLightTriggerID.GetIndex(), CGS_ARTIST_FILE, 3772);
    return 0;
}

const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
GuiCache::GetEventStartInfoFromJunctionID(u32 luJunctionID) const
{
    for (u32 luIndex = 0; luIndex < mCachedEventStarts.mEventStarts.GetNumEventStarts(); ++luIndex)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mCachedEventStarts.mEventStarts.GetEventStart(luIndex);
        if (lpEventStart->GetJunctionID() == luJunctionID)
            return lpEventStart;
    }
    CGS_FAIL_STREAM_AT("Unable to find event start with junction id: " << luJunctionID << "\n",
                       CGS_ARTIST_FILE, 3801);
    return 0;
}

const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
GuiCache::GetEventStartInfoFromEventID(s32 liEventID) const
{
    for (u32 luIndex = 0; luIndex < mCachedEventStarts.mEventStarts.GetNumEventStarts(); ++luIndex)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mCachedEventStarts.mEventStarts.GetEventStart(luIndex);
        if (lpEventStart->GetEventID() == liEventID)
            return lpEventStart;
    }
    CGS_FAIL_STREAM_AT("Unable to find event start with event id: " << liEventID << "\n",
                       CGS_ARTIST_FILE, 3831);
    return 0;
}

// GuiCache::GetDriveThrough: header-inline (BrnGuiCache.h, assert line 5164).

// s32 GuiCache::GetNumberOfDriveThroughs() const: header-inline (BrnGuiCache.h).




// Fill lpOutIconInfo with the online-landmark record at a position-in-list slot -- the
// ONLINE_CHECKPOINTS (display type 2) source for the sat-nav and crash-nav icon renderers.
// Forwards to WorldDataController::GetOnlineLandmarkInfoAtPositionInList (the trigger data's
// online-landmark table) and then packs the landmark into the icon record with exactly the
// same store sequence as GetLandmarkInfoAtPositionInList / GetLandmarkInfoFromIndex in
// BrnGuiCache_wJ_01.cpp: position lane, 0.0f rotation and speed, the whole 64-bit landmark
// id, district then county (county read back OFF the record), type 4, -1 in the
// active-race-car slot, design index, and the landmark's own region index @+0x20.
void GuiCache::GetOnlineLandmarkInfoAtPositionInList(
         s32 liIndex,
         GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const
{
    CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 3586);   // cpp:3586

    const BrnTrigger::Landmark* lpLandmark =
        mpWorldDataController->GetOnlineLandmarkInfoAtPositionInList(liIndex);
    CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_FILE, 3589);                         // cpp:3589

    const Vector3 lv3LandmarkPosition = lpLandmark->GetBoxRegion()->GetPosition();
    lpOutIconInfo->SetPositionLane(lv3LandmarkPosition);                // stvx128 -> +0x00
    lpOutIconInfo->SetCgsId(lpLandmark->GetId());                       // std     -> +0x10
    lpOutIconInfo->SetRotation(0.0f);                                   // stfs    -> +0x18
    lpOutIconInfo->SetSpeedMph(0.0f);                                   // stfs    -> +0x1C
    lpOutIconInfo->SetDistrict(
        static_cast<BrnWorld::EDistrict>(lpLandmark->GetDistrict()));   // -> +0x25
    lpOutIconInfo->SetCounty(
        BrnWorld::WorldRegion::DistrictToCounty(lpOutIconInfo->GetDistrict()));  // -> +0x24
    lpOutIconInfo->SetIconType(
        GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);   // -> +0x28
    lpOutIconInfo->SetLandmarkIndexHalf(
        static_cast<s16>(lpLandmark->GetRegionIndex()));                // -> +0x20
    lpOutIconInfo->SetDesignIndex(lpLandmark->GetDesignIndex());        // -> +0x22
    lpOutIconInfo->SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID); // -> +0x26
}

// GuiCache::GetPresetEvent (ARTIST 0x8241E520) is header-inline in BrnGuiCache.h (asserts h:4639/4640).

} // namespace BrnGui

// ============================================================================
// FOLDED FROM BrnGuiCache_wJ_01.cpp (wave J) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameSource/Gui/BrnGuiCache_wJ_01.cpp -- the GuiCache MAP-SIDE closure (wave J, 2026-08-29).
//
// This partfile retires the FIVE GuiCache stand-ins that GameSource/Gui/SatNav/
// BrnMainMapLinkGates.cpp has been carrying, plus the two GuiCache link holes the wave's
// census measured. Every body here is reconstructed store-for-store from
// .ida-exports/BURNOUT_X360_ARTIST.XEX; the assert texts and their BrnGuiCache.cpp line
// numbers are the console's own.
//
//   GuiCache::AppendExpectedAptComponentList          @0x824EE538  (+ the helper @0x824ED920)
//   GuiCache::ClearExpectedControlledAptComponentList @0x824EE798
//   GuiCache::GetLandmarkInfoFromIndex                @0x82506688
//   GuiCache::GetLandmarkInfoFromID                   @0x825067E0
//   GuiCache::GetEventDestinationLandmarkIndex        @0x8240FA88  (MOVED, see below)
//   GuiCache::HandleSetActiveLandmarksEvent           @0x824EE7D0
//   GuiCache::UpdateTrackerInfo                       @0x82506F28
//   GuiCache::UpdateTrackerInfo(const Event*)         @0x82507070  (un-named on X360)
//   GuiCache::RefreshMapState                         @0x82510F40
//   GuiCache::HACK_FindABetterPlaceForMe_SetActiveLandmarksByEventID @0x825071C8
//
// ⭐ MOUNT CONTRACT -- these MUST be one change with the mount of this file, or the link
// breaks with LNK2005 (a gate and its real body cannot coexist):
//   DELETE from GameSource/Gui/SatNav/BrnMainMapLinkGates.cpp:
//     GuiCache::GetLandmarkInfoFromIndex (:275), GuiCache::GetLandmarkInfoFromID (:302),
//     GuiCache::GetEventDestinationLandmarkIndex (:332), GuiCache::RefreshMapState (:354),
//     GuiCache::HACK_..._SetActiveLandmarksByEventID (:378), and the file-local
//     FillInertIconInfo helper (:118), whose only two callers were the first two.
//     ⚠️ The FOUR REMAINING gates in that file (MainMapComponent::Update / ::SetZoom,
//     MapManager::RecvEvent, MapTransform::CalculateZoomFactor) and the BrnProgression
//     block are NOT ours -- leave them and the file's bat line alone.
//   DELETE from GameSource/Gui/BrnGuiCache_wB_res.cpp: GetEventDestinationLandmarkIndex
//     (:69). That TU is UNMOUNTED so there is no link fault today, but leaving the body
//     there re-arms one the moment anybody mounts wB_res -- and the gate's own banner
//     already scheduled this move. (Done in this change; noted for the reviewer.)
//
// ⭐ THE TRACKER PUBLISH IS LIVE (park retired 2026-09-07). Three of the bodies below end by
// publishing a 3088-byte GuiEventSetTracker to the sat-nav tracker. The console's call is
// `RecEvent(cache->mpGuiTracker, &record, 232, 3088)` -- r3 the tracker off cache+0x4054, r4
// the stack record, `li r5, 0xE8`, `li r6, 0xC10` (@0x82507050, @0x825071A8, @0x82507378) --
// and all three now go straight through BrnGui::GuiTracker::RecEvent, whose real body lives at
// GameSource/Gui/SatNav/BrnGuiTracker.cpp (the five-arm switch; the case-232 arm adopts the
// record). The old GuiCacheTrackerBoundary::PublishSetTrackerEvent log-and-drop shim, and its
// `[guicache-tracker-boundary]` print, are DELETED -- there is no longer anything to attribute.
// The size argument is spelled `sizeof(lSetTrackerEvent)`, which the header pins to the
// console's own 0xC10 with a static_assert; RecEvent itself accepts and ignores it, exactly as
// the X360 body does.
// ⚠️ WHAT A TESTER SEES NOW: the tracker latches, so the sat-nav ROUTE LINE and the tracker
// icon come up on a set destination instead of staying empty.
//
// ⭐ CONSOLE BEHAVIOUR THAT WILL LOOK LIKE A REGRESSION AFTER THE MOUNT, pre-empted:
// GetLandmarkInfoFromIndex / GetLandmarkInfoFromID now FIRE the console's `lpLandmark`
// assert when the lookup misses, where the deleted gate silently filled a zeroed record.
// That is correct: WorldDataController::GetLandmarkInfoFrom{Index,ID} return NULL on a miss
// and already fire their own diagnostic, and the console asserts on top of it. The asserts
// are non-gating in this build; the callers' behaviour on a miss is unchanged (the record is
// left as the caller staged it), so nothing new is dereferenced.
// ⚠️ AND: HACK_..._SetActiveLandmarksByEventID returns **-1**, not 0, when the event id does
// not resolve -- the deleted gate returned 0. -1 is the console's own no-event answer
// (`li r3, -1` @0x82507230). On this build WorldDataController::GetEventInfoFromEventId
// answers NULL while mpProgressionData is an unbound ResourcePtr, so -1 is what the map will
// actually see, and PreRaceFlyByState::UpdateIconManager's `miPreviousIconCount <
// liNumActiveIcons` test stays false on -1 exactly as it did on 0 -- no spurious chirp.
// =================================================================================================

namespace BrnGui
{
    // =============================================================================================
    //  1. The apt-component watcher pair (the two GuiCache link holes the census measured)
    // =============================================================================================

    // X360 BrnGui::StateLoadingHelper::SetExpectedAptComponentList @0x824ED748 (DWARF cpp:723). Three asserts, in
    // ARTIST's order and all non-gating: the flow bound (:725, text "Invalid GuiFlow of " << flow), the layer must
    // be empty (:729) and the caller's count must fit (:731; the PS3 dump says :730), then the count is stored
    // (0x824ED8E8, before the loop test) and the ids copied (a count-down loop, 0x824ED8FC).
    void StateLoadingHelper::SetExpectedAptComponentList(GuiFlow leFlow,
                                                         const u32* lauExpectedComponentIds,
                                                         u32 luNumExpectedComponents)
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 725);

        ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];

        CGS_ASSERT_STREAM_AT(lpComponentsToWatch->muNumberOfComponentsToWatch == 0,
                             "Setting components to watch loading whilst they're already some loading. Use AppendExpectedAptComponentList instead",
                             CGS_ARTIST_FILE, 729);
        CGS_ASSERT_STREAM_AT(luNumExpectedComponents <= ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH,
                             "Too many components to watch in StateLoadingHelper::SetExpectedAptComponentList",
                             CGS_ARTIST_FILE, 731);

        lpComponentsToWatch->muNumberOfComponentsToWatch = luNumExpectedComponents;
        for (u32 luIndex = 0; luIndex < luNumExpectedComponents; ++luIndex)
        {
            lpComponentsToWatch->mauComponentsToWatchIds[luIndex] = lauExpectedComponentIds[luIndex];
        }
    }

    // X360 BrnGui::StateLoadingHelper::AppendExpectedAptComponentList @0x824ED920.
    // Store-for-store. The console's three asserts, in its order, all non-gating:
    //   * `cmplwi flow, 2 ; bls` -> "Invalid GuiFlow of " << flow   (BrnGuiCache.cpp:755)
    //   * `cmplwi count, 0xC0 ; blt` -> the list-full text          (BrnGuiCache.cpp:760)
    //   * `add existing,count ; cmplwi 0xC0 ; ble` -> the total text (BrnGuiCache.cpp:762)
    // The append loop is the X360's `v14[++*v14] = *v19++` -- the ids array starts one word
    // after the count, so writing at the PRE-increment count is an append at the old length.
    // ⚠️ The streamed flow value is dropped from the first message: CGS_ASSERT takes a plain
    // `const char*`, which is this tree's standing lowering for the StrStream asserts.
    void StateLoadingHelper::AppendExpectedAptComponentList(GuiFlow leFlow,
                                                            const u32* lpauComponentNameHashes,
                                                            u32 luCount)
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT),
                             "Invalid GuiFlow of " << leFlow << "\n", CGS_ARTIST_FILE, 755);

        ComponentsToWatch* lpComponentsToWatch = &maComponentsToWatch[leFlow];

        CGS_ASSERT_STREAM_AT(luCount < ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH,
                             "Component list is full. Consider increasing the size, or are we doing something silly?",
                             CGS_ARTIST_FILE, 760);
        CGS_ASSERT_STREAM_AT(lpComponentsToWatch->muNumberOfComponentsToWatch + luCount <= ComponentsToWatch::KU_MAX_COMPONENTS_TO_WATCH,
                             "Too many components to watch Consider increasing the size, or are we doing something silly?",
                             CGS_ARTIST_FILE, 762);

        for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
        {
            lpComponentsToWatch->mauComponentsToWatchIds[lpComponentsToWatch->muNumberOfComponentsToWatch] =
                lpauComponentNameHashes[luIndex];
            ++lpComponentsToWatch->muNumberOfComponentsToWatch;
        }
    }

    // X360 BrnGui::GuiCache::AppendExpectedAptComponentList @0x824EE538 -- a pure
    // `addi r3, r3, 8` + tail-branch into the helper, exactly like the Set / Clear faces
    // already in BrnGuiCache.cpp.
    void GuiCache::AppendExpectedAptComponentList(GuiFlow leFlow,
                                                  const u32* lpauComponentNameHashes,
                                                  u32 luCount)
    {
        mStateLoadingHelper.AppendExpectedAptComponentList(leFlow, lpauComponentNameHashes,
                                                           luCount);
    }

    // X360 BrnGui::GuiCache::ClearExpectedControlledAptComponentList @0x824EE798 -- the whole
    // body is `li r11, 0 ; stw r11, 0x404C(r3) ; blr`. cache+0x404C is the embedded helper's
    // muControlledComponentCount (helper base +0x8, its tail is count @+0x4044 /
    // pending-unload @+0x4048), so on the host it goes through the named face.
    // ⚠️ It clears the COUNT ONLY -- the mpaControlledComponents / muControlledComponentNameHash
    // slots keep their contents, to be overwritten by the next AppendExpectedControlledObject.
    // That is the console's behaviour, not an omission.
    void GuiCache::ClearExpectedControlledAptComponentList()
    {
        mStateLoadingHelper.ClearControlledComponentList();
    }

    // Both asserts are non-gating; the helper repeats them.
    void GuiCache::AppendExpectedControlledAptComponent(u32 luNameHash,
                                                        CgsGui::ObjectController* lpObjectController)
    {
        CGS_ASSERT_STREAM_AT(luNameHash != 0, "Invalid name hash", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3465);
        CGS_ASSERT_STREAM_AT(lpObjectController != 0, "Invalid ObjectController", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3466);

        mStateLoadingHelper.AppendExpectedControlledObject(luNameHash, lpObjectController);
    }

    // ARTIST 0x824EE658 (the export carries no name; DWARF cpp:3381, locals luNameHash :3385, the two asserts at
    // :3383 / :3384, which the X360 bakes as 3483 / 3484, li r5,0xD9B / 0xD9C). Hashes the whole name (the inline
    // strlen walk, then CalculateHash) and hands it to the helper directly.
    void GuiCache::AppendExpectedControlledAptComponent(const char* lpComponentName,
                                                        CgsGui::ObjectController* lpObjectController)
    {
        CGS_ASSERT_STREAM_AT(lpComponentName != 0, "Invalid name", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3483);
        CGS_ASSERT_STREAM_AT(lpObjectController != 0, "Invalid ObjectController", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3484);

        const u32 luNameHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpComponentName),
            static_cast<int>(std::strlen(lpComponentName)));
        mStateLoadingHelper.AppendExpectedControlledObject(luNameHash, lpObjectController);
    }

    // =============================================================================================
    //  2. The two landmark-info fills
    // =============================================================================================

    // X360 BrnGui::GuiCache::GetLandmarkInfoFromIndex @0x82506688. Store-for-store.
    //
    // The out-record fill, in the console's own order (offsets are SatNavIconInfo's):
    //   +0x00  the 16-byte lane  = { landmark position x, y, z, 0 }  (three `lfs` off the
    //          landmark's BoxRegion + a `stw 0` for the w lane, then one `stvx128`)
    //   +0x18  mfRotation  = 0.0f   } both from flt_82001CC0
    //   +0x1C  mfSpeedMph  = 0.0f   }
    //   +0x10  mCgsId      = sign-extended `lwz 0x24(landmark)`, i.e. TriggerRegion::GetId()
    //          stored WHOLE with an `std` (the Xenon ABI's 64-bit CgsID)
    //   +0x25  mu8District = `lbz 0x32(landmark)`, i.e. Landmark::GetDistrict()
    //   +0x24  mu8County   = DistrictToCounty(GetDistrict())   -- read back off the record
    //   +0x20  the landmark half = THE CALLER'S INDEX (`sth r27`), not the landmark's own
    //   +0x28  mi8IconType = 4 == E_SATNAVICON_LANDMARK
    //   +0x26  mi8ActiveRaceCarIndex = -1
    //   +0x22  mu8DesignIndex = `lbz 0x31(landmark)`
    // The two range asserts (`leDistrict >= 0` BrnGuiEventTypeDefs.h:1873, `leCounty >= 0`
    // :1857) are inside the SetDistrict / SetCounty faces, which is where the console inlines
    // them -- so they are reproduced by calling those setters rather than by hand.
    //
    // ⚠️ THE COUNTY IS DERIVED FROM THE RECORD, NOT FROM THE LOCAL. The console calls
    // SatNavIconInfo::GetDistrict(icon) AFTER storing the district byte and feeds THAT to
    // DistrictToCounty. Same value either way today, but the round-trip is the console's and
    // it is what makes the `leDistrict >= 0` assert load-bearing; kept verbatim.
    //
    // Returns lpOutIconInfo. ⚠️ The X360's r3 at return is the DistrictToCounty leftover -- a
    // decompiler artifact, not a result; the DWARF return is the out pointer.
    void GuiCache::GetLandmarkInfoFromIndex(BrnGameState::LandmarkIndex lLandmarkIndex,
                                            GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const
    {
        CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 3620);   // cpp:3620


        const BrnTrigger::Landmark* lpLandmark =
            mpWorldDataController->GetLandmarkInfoFromIndex(lLandmarkIndex);
        CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_FILE, 3623);                         // cpp:3623

        // The three `lfs` off the landmark's BoxRegion position + `stw 0` for the w lane,
        // then one `stvx128` -- the whole 16-byte lane in one store.
        const Vector3 lv3LandmarkPosition = lpLandmark->GetBoxRegion()->GetPosition();
        lpOutIconInfo->SetPositionLane(lv3LandmarkPosition);                // stvx128 -> +0x00
        lpOutIconInfo->SetCgsId(lpLandmark->GetId());                       // std     -> +0x10
        lpOutIconInfo->SetRotation(0.0f);                                   // stfs    -> +0x18
        lpOutIconInfo->SetSpeedMph(0.0f);                                   // stfs    -> +0x1C
        lpOutIconInfo->SetDistrict(
            static_cast<BrnWorld::EDistrict>(lpLandmark->GetDistrict()));   // stb     -> +0x25
        lpOutIconInfo->SetCounty(
            BrnWorld::WorldRegion::DistrictToCounty(lpOutIconInfo->GetDistrict()));  // -> +0x24
        lpOutIconInfo->SetIconType(
            GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);   // stb 4   -> +0x28
        lpOutIconInfo->SetLandmarkIndexHalf(
            static_cast<s16>(static_cast<s32>(lLandmarkIndex)));            // sth     -> +0x20
        lpOutIconInfo->SetDesignIndex(lpLandmark->GetDesignIndex());        // stb     -> +0x22
        lpOutIconInfo->SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID); // stb -1 -> +0x26
    }

    // X360 BrnGui::GuiCache::GetLandmarkInfoFromID @0x825067E0. The id sibling of the above:
    // byte-identical except for the two differences the asm shows --
    //   * the forwardee is WorldDataController::GetLandmarkInfoFromID (asserts at
    //     BrnGuiCache.cpp:3654 / :3657 instead of :3620 / :3623), and
    //   * the +0x20 half-word is `lhz 0x28(landmark)` -- the RESOLVED landmark's own
    //     TriggerRegion region index -- because the caller supplied an id, not an index.
    // Return type is `void` per DWARF (BrnGuiCache.h:798); r3 at return is the
    // DistrictToCounty leftover, NOT a result. Do not resurrect a return value.
    void GuiCache::GetLandmarkInfoFromID(CgsID lLandmarkID,
                                         GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const
    {
        CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 3654);   // cpp:3654


        const BrnTrigger::Landmark* lpLandmark =
            mpWorldDataController->GetLandmarkInfoFromID(lLandmarkID);
        CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_FILE, 3657);                         // cpp:3657

        const Vector3 lv3LandmarkPosition = lpLandmark->GetBoxRegion()->GetPosition();
        lpOutIconInfo->SetPositionLane(lv3LandmarkPosition);                // stvx128 -> +0x00
        lpOutIconInfo->SetCgsId(lpLandmark->GetId());                       // std     -> +0x10
        lpOutIconInfo->SetRotation(0.0f);                                   // stfs    -> +0x18
        lpOutIconInfo->SetSpeedMph(0.0f);                                   // stfs    -> +0x1C
        lpOutIconInfo->SetDistrict(
            static_cast<BrnWorld::EDistrict>(lpLandmark->GetDistrict()));
        lpOutIconInfo->SetCounty(
            BrnWorld::WorldRegion::DistrictToCounty(lpOutIconInfo->GetDistrict()));
        lpOutIconInfo->SetIconType(
            GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);
        lpOutIconInfo->SetLandmarkIndexHalf(
            static_cast<s16>(lpLandmark->GetRegionIndex()));               // lhz 0x28(lm) -> +0x20
        lpOutIconInfo->SetDesignIndex(lpLandmark->GetDesignIndex());
        lpOutIconInfo->SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID);
    }

    // =============================================================================================
    //  3. The event-destination accessor (MOVED here from the unmounted BrnGuiCache_wB_res.cpp:69)
    // =============================================================================================

    // GetEventDestinationLandmarkIndex is header-inline in BrnGuiCache.h.

    // =============================================================================================
    //  4. The active-landmark latch
    // =============================================================================================

    // X360 BrnGui::GuiCache::HandleSetActiveLandmarksEvent @0x824EE7D0. Store-for-store:
    // one non-gating bound assert (BrnGuiCache.cpp:4067), the copy loop into the +0x5288
    // table, then the count with a BYTE store into +0x5286.
    //
    // ⭐ THE COUNT STORE IS A BYTE ON PURPOSE (`stb r11, 0x5286`). A list longer than 255 is
    // TRUNCATED in the count while all its entries are written -- shipped console behaviour,
    // preserved deliberately (see the muNumActiveLandmarks note on BrnGuiCache.h). The copy
    // loop is `do { ... } while (++i < count)`, so a zero count copies nothing.
    void GuiCache::HandleSetActiveLandmarksEvent(
        const GuiEventSetActiveLandmarks* lpActiveLandmarksEvent)
    {
        CGS_ASSERT_AT(lpActiveLandmarksEvent->muNumLandmarks
                       <= GuiEventSetActiveLandmarks::KU_MAX_LANDMARKS_IN_GAME,
            "lpActiveLandmarksEvent->muNumLandmarks <= static_cast<uint32_t>( KI_MAX_LANDMARKS_IN_GAME )",
                CGS_ARTIST_FILE, 4067 /* ARTIST 0x824EE800 */);                           // cpp:4067


        for (u32 luIndex = 0; luIndex < lpActiveLandmarksEvent->muNumLandmarks; ++luIndex)
        {
            mau16ActiveLandmarks[luIndex] = static_cast<u16>(
                static_cast<s32>(lpActiveLandmarksEvent->maLandmarkIndices[luIndex]));
        }

        muNumActiveLandmarks =
            static_cast<u8>(lpActiveLandmarksEvent->muNumLandmarks);        // stb 0x5286
    }

    // =============================================================================================
    //  5. The two tracker publishers + RefreshMapState
    // =============================================================================================

    // X360 BrnGui::GuiCache::UpdateTrackerInfo @0x82506F28. Store-for-store.
    //
    // Builds a GuiEventSetTracker on the stack:
    //   mbIsEntireRoute       = true        (`stb 1` BEFORE the loop)
    //   miCurrentlyTrackedIndex = 0         (`stw 0`, likewise before the loop)
    //   per element i in [0, liCount):
    //       GetLandmarkInfoFromIndex(lpLandmarkIndices[i], &lIconInfo)
    //       item.meIconType           = 4   (`stw r27` where r27 == 4)
    //       item.mv3Position          = the icon record's 16-byte lane (lvx128/stvx128)
    //       item.mTargetLandmarkIndex = the icon record's +0x20 half-word
    //   miNumTrackedItems     = liCount     (`stw r25` AFTER the loop)
    // then asserts the tracker pointer and publishes with RecEvent(&record, 232, 3088).
    //
    // ⚠️ THE RECORD IS NOT ZEROED FIRST -- neither is the console's stack copy. Items beyond
    // miNumTrackedItems carry whatever the frame held, and that is safe because RecEvent's
    // case-232 arm copies EXACTLY miNumTrackedItems records. Faithfully reproduced (a
    // defensive memset here would be a divergence, not a fix); the local is left
    // default-initialised for the same reason the console leaves its frame alone.
    void GuiCache::UpdateTrackerInfo(const BrnGameState::LandmarkIndex* lpLandmarkIndices, u32 luNumLandmarks)
    {
        // DWARF cpp:3815..:3820: lSetTrackerEvent, lSatNavInfo, luIndex (the count is unsigned: ARTIST guards the
        // loop with `cmplwi r25, 0`).
        GuiEventSetTracker lSetTrackerEvent;
        GuiEventUpdateSatNav::SatNavIconInfo lSatNavInfo;
        u32 luIndex;

        CGS_ASSERT_AT(lpLandmarkIndices != 0, "lpLandmarkIndices", CGS_ARTIST_FILE, 3913);            // cpp:3913

        lSetTrackerEvent.miCurrentlyTrackedIndex = 0;
        lSetTrackerEvent.mbIsEntireRoute         = true;

        for (luIndex = 0; luIndex < luNumLandmarks; ++luIndex)
        {
            GetLandmarkInfoFromIndex(lpLandmarkIndices[luIndex], &lSatNavInfo);

            // DWARF's variable hints list lSetTrackerEvent, lSatNavInfo and luIndex only, so the item is indexed at each
            // store (no named reference). ARTIST's stores (0x82506FAC..0x82506FC4) land as the icon type
            // (`stw r27, -0x28(r31)`), the whole 16-byte lane (`stvx128 v0, r31, r28`), then the index half-word
            // (`sth r11, 0(r31)`); the source order type, index, position is the one the XDK schedules that way.
            lSetTrackerEvent.mTrackedDataInfo[luIndex].meIconType = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK;
            lSetTrackerEvent.mTrackedDataInfo[luIndex].mTargetLandmarkIndex =
                BrnGameState::LandmarkIndex(lSatNavInfo.GetLandmarkIndexHalf());
            // `lvx128 v0, r0, <icon> ; stvx128 v0, <item>, -0x18` -- the WHOLE 16-byte
            // lane, w included, not a three-component narrow.
            lSetTrackerEvent.mTrackedDataInfo[luIndex].mv3Position.mV = lSatNavInfo.GetPositionLane().mV;
        }

        lSetTrackerEvent.miNumTrackedItems = luNumLandmarks;

        // The assert reads the tracker through the header-inline accessor (ARTIST compares it with `cmpwi`, 0x82506FD8;
        // a direct member test compiles to `cmplwi`).
        CGS_ASSERT_STREAM_AT(GetGuiTracker() != 0, "Invalid tracker pointer", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3932);           // cpp:3932

        // X360 `lwz r3, 0x4054(cache) ; addi r4, r1, <record> ; li r5, 0xE8 ; li r6, 0xC10 ;
        // bl BrnGui__GuiTracker__RecEvent` @0x82507050: the deref follows the assert with no test of its own.
        mpGuiTracker->RecEvent(
            reinterpret_cast<const CgsModule::Event*>(&lSetTrackerEvent),
            lSetTrackerEvent.GetEventType(),                   // `li r5, 0xE8`  == 232
            static_cast<s32>(sizeof(lSetTrackerEvent)));       // `li r6, 0xC10` == 3088
    }

    // X360 sub_82507070 (an unnamed export; DWARF's overload `UpdateTrackerInfo(const Event*)`, cpp:3845).
    // The ONLINE twin of UpdateTrackerInfo: identical record, identical publish, but the landmark
    // indices come from a round's SpecificGameModeEventInterface::Event -- count from the event's
    // `lwz +0x24` (miNumLandmarks) and each index from Event::GetLandmark(i) @0x8240E7E0.
    // Asserts lpEvent (cpp:3947) and the tracker pointer (cpp:3967).
    void GuiCache::UpdateTrackerInfo(
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpEvent)
    {
        // DWARF's `UpdateTrackerInfo(const Event*)` (cpp:3845..:3867) lists luNumLandmarks, lSetTrackerEvent,
        // lSatNavInfo, luIndex (and the stream of the tracker assert). ARTIST tests lpEvent at 0x82507088 (line 3947)
        // and the tracker at 0x82507130 (line 3967), then publishes with no test of its own.
        u32 luNumLandmarks;
        GuiEventSetTracker lSetTrackerEvent;
        GuiEventUpdateSatNav::SatNavIconInfo lSatNavInfo;
        u32 luIndex;

        CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 3947);                // cpp:3947

        luNumLandmarks = static_cast<u32>(lpEvent->GetNumLandmarks());

        lSetTrackerEvent.miCurrentlyTrackedIndex = 0;
        lSetTrackerEvent.mbIsEntireRoute         = true;

        for (luIndex = 0; luIndex < luNumLandmarks; ++luIndex)
        {
            GetLandmarkInfoFromIndex(lpEvent->GetLandmark(static_cast<s32>(luIndex)),
                                     &lSatNavInfo);

            // No item reference is named in DWARF, so the item is indexed at each store, in the order that gave
            // UpdateTrackerInfo above its best score (type, index, position).
            lSetTrackerEvent.mTrackedDataInfo[luIndex].meIconType = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK;
            lSetTrackerEvent.mTrackedDataInfo[luIndex].mTargetLandmarkIndex =
                BrnGameState::LandmarkIndex(lSatNavInfo.GetLandmarkIndexHalf());
            // The whole 16-byte lane (lvx128/stvx128), w included.
            lSetTrackerEvent.mTrackedDataInfo[luIndex].mv3Position.mV = lSatNavInfo.GetPositionLane().mV;
        }

        lSetTrackerEvent.miNumTrackedItems = static_cast<s32>(luNumLandmarks);

        // The tracker is read through the header-inline accessor (ARTIST compares it with `cmpwi`, 0x82507130).
        CGS_ASSERT_STREAM_AT(GetGuiTracker() != 0, "Invalid tracker pointer", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3967);           // cpp:3967

        // The online twin of the publish above (X360 @0x825071A8, same four registers): the deref follows the
        // assert with no test of its own.
        mpGuiTracker->RecEvent(
            reinterpret_cast<const CgsModule::Event*>(&lSetTrackerEvent),
            lSetTrackerEvent.GetEventType(),                   // `li r5, 0xE8`  == 232
            static_cast<s32>(sizeof(lSetTrackerEvent)));       // `li r6, 0xC10` == 3088
    }

    // X360 BrnGui::GuiCache::RefreshMapState @0x82510F40. The whole body is the two-way
    // dispatch below -- eight pseudocode lines, three functions deep:
    //   if (mbOnlineStartInProgress)   // `lwz 0x4B4C`
    //       sub_82507070(this, &maOnlineGameModeOptions[miOnlineRoundIndex]);
    //                                  // `44 * *(this+0xA7FC) + this + 0xA800`
    //   else
    //       UpdateTrackerInfo(this, &maCheckpointLandmarks[0], muCheckpointsInEvent);
    //                                  // `this+0x9F54`, count `this+0x9FB8`
    // ⚠️ NO ASSERTS OF ITS OWN, and no gate on the count -- an event with zero checkpoints
    // legitimately publishes an EMPTY tracker record, which is how the console clears the
    // route line. Do not add an early-out.
    // ⚠️ The online arm's stride 44 is sizeof(SpecificGameModeEventInterface::Event); the
    // +0xA800 mirror is that Event array (see GetOnlineLandmarkIndex @0x8240FB50, which
    // indexes it identically).
    void GuiCache::RefreshMapState()
    {
        if (mbOnlineStartInProgress)
        {
            typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event
                OnlineModeEvent;
            const OnlineModeEvent* lpOnlineGameModeOptions =
                mGameOptions.maEvents;
            UpdateTrackerInfo(&lpOnlineGameModeOptions[miOnlineRoundIndex]);
        }
        else
        {
            // DWARF cpp:3811 takes `const LandmarkIndex*`: the u16 array is viewed as it (see the declaration).
            UpdateTrackerInfo(reinterpret_cast<const BrnGameState::LandmarkIndex*>(maCheckpointLandmarks),
                              static_cast<s32>(muCheckpointsInEvent));
        }
    }

    // =============================================================================================
    //  6. The HACK worker -- the map's active-landmark re-latch
    // =============================================================================================

    // X360 BrnGui::GuiCache::HACK_FindABetterPlaceForMe_SetActiveLandmarksByEventID @0x825071C8.
    // Store-for-store, in the console's order.
    //
    // ⭐ THE PPC FLOAT-ARG GPR SKIP IS WHY HEX-RAYS HIDES THE THIRD ARGUMENT (THE recurring
    // campaign bug, already flagged on the header): at the call site r4 = the event id,
    // f1 = the clamped animation t, r6 = the bool -- r5 is DEAD because the float skips its
    // GPR slot. The signature is `s32 (u32, f32, bool)` (DWARF BrnGuiCache.h:1476) and the
    // asm confirms it: `fmr f31, f1` @0x825071E0 and `mr r30, r6` @0x825071E8.
    //
    // Shape:
    //   assert mpWorldDataController                                (BrnGuiCache.h:2324)
    //   lpEventData = WorldDataController::GetEventInfoFromEventId(luEventID)
    //   if (!lpEventData) return -1;                                (`li r3, -1`)
    //   lSetTrackerEvent.mbIsEntireRoute = true
    //   miCurrentlyTrackedIndex = (lbFlag == 1) ? GetCheckpointReached() : 0
    //       with the console's `>= 0` assert on the former            (cpp:4204)
    //   liNumTracked = (s32)((f32)lpEventData->GetCheckpointCount() * lfT)
    //       -- fcfid/frsp/fmuls/fctiwz: a truncating conversion, and `t` is the fraction of
    //          the event's checkpoints to reveal
    //   if (liNumTracked == 0) both counts = 0
    //   else { both counts = liNumTracked; assert <= 64               (cpp:4227)
    //          for i: GetLandmarkInfoFromID(GetCheckpointData(i)->GetLandmarkId(), &info)
    //                 lActiveLandmarks.maLandmarkIndices[i] = info +0x20 half
    //                 item.meIconType = 4
    //                 item.mTargetLandmarkIndex             = the SAME half
    //                 item.mv3Position = info lane }
    //   HandleSetActiveLandmarksEvent(&lActiveLandmarks)
    //   mpGuiTracker->RecEvent(&lSetTrackerEvent, 232, 3088)
    //   return liNumTracked
    //
    // The `<= 64` assert is non-gating and ARTIST's loop (0x8250731C..0x82507368) is bounded by the count
    // alone: no clamp, no null test of the world-data controller or the tracker (the controller comes through the
    // header-inline accessor whose own assert is BrnGuiCache.h:2324, the tracker through `lwz r3, 0x4054(r25)`).
    // DWARF cpp:4074..:4079 names the locals: lSetTrackerEvent, lActiveLandmarks, lLandmarkInfo, lpRaceEventData,
    // liIndex, liNumCheckpoints; the parameters are luEventID, lfProgression, lbRestoreActiveTrackerPosition.
    // DEV BUG (x360 source follows the console): a >64-checkpoint event would run off the tracker record here
    // exactly as on the console; no shipped event does.
    s32 GuiCache::HACK_FindABetterPlaceForMe_SetActiveLandmarksByEventID(u32 luEventID, f32 lfProgression,
                                                                        bool lbRestoreActiveTrackerPosition)
    {
        GuiEventSetTracker lSetTrackerEvent;
        GuiEventSetActiveLandmarks lActiveLandmarks;
        GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
        const BrnProgression::RaceEventData* lpRaceEventData;
        s32 liIndex;
        s32 liNumCheckpoints;

        lpRaceEventData = GetWorldDataController()->GetEventInfoFromEventId(luEventID);
        if (lpRaceEventData == 0)
        {
            // `li r3, -1` @0x82507230 -- the console's own "no such event" answer.
            return -1;
        }

        lSetTrackerEvent.mbIsEntireRoute = true;                            // stb 1 (before all)
        if (lbRestoreActiveTrackerPosition == true)
        {
            lSetTrackerEvent.miCurrentlyTrackedIndex = GetCheckpointReached();
            CGS_ASSERT_AT(lSetTrackerEvent.miCurrentlyTrackedIndex >= 0,
                       "lSetTrackerEvent.miCurrentlyTrackedIndex >= 0", CGS_ARTIST_FILE, 4204);    // cpp:4204
        }
        else
        {
            lSetTrackerEvent.miCurrentlyTrackedIndex = 0;
        }

        // fcfid / frsp / fmuls / fctiwz -- the count scaled by the progression and truncated toward zero.
        liNumCheckpoints = static_cast<s32>(
            static_cast<f32>(lpRaceEventData->GetCheckpointCount()) * lfProgression);

        if (liNumCheckpoints == 0)
        {
            lActiveLandmarks.muNumLandmarks = 0;
            lSetTrackerEvent.miNumTrackedItems = 0;
        }
        else
        {
            lActiveLandmarks.muNumLandmarks = static_cast<u32>(liNumCheckpoints);
            lSetTrackerEvent.miNumTrackedItems = liNumCheckpoints;
            CGS_ASSERT_AT(lSetTrackerEvent.miNumTrackedItems <= GuiTracker::KI_TRACKER_STACK_SIZE,
                       "lSetTrackerEvent.miNumTrackedItems <= "
                       "GuiTracker::KI_TRACKER_STACK_SIZE", CGS_ARTIST_FILE, 4227);                // cpp:4227

            for (liIndex = 0; liIndex < liNumCheckpoints; ++liIndex)
            {
                GetLandmarkInfoFromID(static_cast<CgsID>(lpRaceEventData->GetCheckpointData(liIndex)->GetLandmarkId()),
                                      &lLandmarkInfo);

                // The store order is ARTIST's (0x8250731C..0x82507368): the active-landmark half-word first
                // (`sth r11, 0(r29)`), then the item's icon type, then the SAME half-word into the tracker item
                // (`sth r11, 0(r31)`), then the position. DWARF names no item reference here, so the item is indexed at
                // each store.
                lActiveLandmarks.maLandmarkIndices[liIndex] = BrnGameState::LandmarkIndex(lLandmarkInfo.GetLandmarkIndexHalf());
                lSetTrackerEvent.mTrackedDataInfo[liIndex].meIconType = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK;
                lSetTrackerEvent.mTrackedDataInfo[liIndex].mTargetLandmarkIndex = BrnGameState::LandmarkIndex(lLandmarkInfo.GetLandmarkIndexHalf());
                // The whole 16-byte lane (lvx128/stvx128), w included.
                lSetTrackerEvent.mTrackedDataInfo[liIndex].mv3Position.mV = lLandmarkInfo.GetPositionLane().mV;
            }
        }

        HandleSetActiveLandmarksEvent(&lActiveLandmarks);

        // The map/fly-by publish (X360 @0x82507378, same four registers).
        mpGuiTracker->RecEvent(
            reinterpret_cast<const CgsModule::Event*>(&lSetTrackerEvent),
            lSetTrackerEvent.GetEventType(),                       // `li r5, 0xE8`  == 232
            static_cast<s32>(sizeof(lSetTrackerEvent)));           // `li r6, 0xC10` == 3088

        return liNumCheckpoints;
    }

    // @0x8241E4C8 -- GuiCache::GetNumEventStarts (DWARF h:548): the live count of registered
    // event-start records, read by CrashNavIconRenderer::GetNumIcons @0x82456C68 and by
    // OnlineSelectRoute::UpdateAfterToggleChange @0x8249E558. ARTIST forms &mCachedEventStarts
    // (`addi r31, r3, 0x5690`), runs the interface's inlined GetNumEventStarts (the CgsArray.h:336
    // guard, then the count word at +0x20D0, re-loaded after the assert).
    u32 GuiCache::GetNumEventStarts() const
    {
        return mCachedEventStarts.mEventStarts.GetNumEventStarts();
    }

    // =============================================================================================
    // @0x8241E7D8 -- GuiCache::GetNumOnlineFinishPoints. Total set bits across the 256-bit
    // online finish-point bitmask (maOnlineFinishPointsMask @+0x7770, four doublewords loaded
    // by the console at 0x7770 / 0x7778 / 0x7780 / 0x7788). Each word gets the classic 5-step
    // 64-bit SWAR population count (`srdi 1 / and / subf`, `srdi 2 / and / and / add`,
    // `srdi 4 / add / and`, `mulld 0x0101010101010101 / srdi 56`) and the four counts are
    // summed. No assert, no branch -- the whole function is straight-line.
    //
    // The step-1 and step-2 masks the X360 materialises carry redundant HIGH bits set
    // (0xD555555555555555 and 0xF333333333333333 rather than 0x5555... / 0x3333...); those
    // extra bits only ever meet bits the shift has already zeroed, so each step is the
    // canonical popcount step exactly. Kept as the console's constants rather than tidied,
    // so the store-for-store reading is checkable against the asm.
    //
    // MOVED HERE this wave from the UNMOUNTED BrnGuiCache_wB_res.cpp (see the note left in
    // that file). The two cannot coexist -- LNK2005.
    // =============================================================================================
    u32 GuiCache::GetNumOnlineFinishPoints() const
    {
        u32 luFinishPointCount = 0;
        for (s32 liWord = 0; liWord < 4; ++liWord)
        {
            u64 luBits = mEventsWithUniqueFinishPoints.GetBitField(static_cast<u32>(liWord));
            luBits = luBits - ((luBits >> 1) & 0xD555555555555555ULL);
            luBits = ((luBits >> 2) & 0xF333333333333333ULL) + (luBits & 0x3333333333333333ULL);
            luBits = (luBits + (luBits >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
            luFinishPointCount += static_cast<u32>((luBits * 0x0101010101010101ULL) >> 56);
        }
        return luFinishPointCount;
    }
    // =============================================================================================
    // GuiCache::GetOnlineFinishPoint -- the ONLINE_FINISH_POINTS icon accessor. Its only
    // caller is CrashNavIconRenderer::GetIconInformation's ONLINE_FINISH_POINTS arm
    // (BrnCrashNavIconRenderer_wK_01.cpp), which iterates GetNumOnlineFinishPoints() -- the
    // popcount of the same mask -- and reads back the record's leading position lane and its
    // sign-extended landmark half-word @+0x20.
    //
    // The producer of the mask is GuiCache::HandleSpecificPreSetRacesEvent
    // (BrnGuiCache_wB_13.cpp): bit i is set for preset event i when event i's LAST landmark
    // (its finish point) is not already the last landmark of an earlier event. So slot
    // liIndexIn here means "the liIndexIn-th event with a distinct finish point", and the
    // walk below turns that slot back into an event index.
    //
    // Step for step:
    //   1. assert mpWorldDataController                                        (cpp:3695)
    //   2. assert the slot against the mask's own set-bit count                (cpp:3696)
    //      -- the recovered code inlines the SWAR popcount here; the named accessor next to
    //      this body IS that popcount, so it is called by name.
    //   3. first set bit, asserted valid                                       (cpp:3699)
    //   4. advance to the next set bit liIndexIn times, each one asserted      (cpp:3703)
    //   5. that bit indexes the adopted preset-event list; assert the record   (cpp:3708)
    //   6. the record's LAST landmark index -> WorldDataController lookup, asserted
    //                                                                          (cpp:3711)
    //   7. fill the out record from the landmark.
    //
    // The out-record fill is byte-for-byte the same sequence as
    // GetLandmarkInfoAtPositionInList / GetLandmarkInfoFromIndex above -- position lane,
    // 0.0f rotation and speed, the whole 64-bit landmark id, district then county (county
    // read back OFF the record, not off the local), type 4, -1 in the active-race-car slot,
    // design index -- with ONE difference: the landmark half-word @+0x20 is the landmark's
    // own region index, not the caller's slot.
    //
    // NOTE, deliberately not "fixed": step 6 reads landmark `count - 1` with no zero-count
    // test of its own. The producer never sets a bit for an event with zero landmarks, so
    // the count is >= 1 for every bit the walk can reach.
    // =============================================================================================
    void GuiCache::GetOnlineFinishPoint(s32 liIndexIn,
                                        GuiEventUpdateSatNav::SatNavIconInfo* lpLandmarkInfoOut) const
    {
        // DWARF cpp:3590..:3610: liSetBit, liCurrentIndex, lpEventWithUniqueFinish, lpLandmark. The set is walked
        // with its own CountSetBits / GetFirstNonZeroBit / GetNextNonZeroBit (DWARF lists the three on
        // BitArray<256u>); ARTIST expands them in place (the SWAR popcount at 0x82506998..), and has no null
        // return for the event or the landmark and no trigger-data guard.
        s32 liSetBit;
        s32 liCurrentIndex = liIndexIn;
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpEventWithUniqueFinish;
        const BrnTrigger::Landmark* lpLandmark;

        CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 3695);       // cpp:3695
        CGS_ASSERT_AT(static_cast<u32>(liIndexIn) < mEventsWithUniqueFinishPoints.CountSetBits(),
                   "((uint32_t)liIndexIn) < mEventsWithUniqueFinishPoints.CountSetBits()", CGS_ARTIST_FILE, 3696);
                                                                               // cpp:3696

        liSetBit = mEventsWithUniqueFinishPoints.GetFirstNonZeroBit();
        CGS_ASSERT_AT(liSetBit != CgsContainers::BitArray<256>::KI_INVALID_BITINDEX,
                   "liSetBit != CgsContainers::BitArray<KI_MAX_FINISH_POINTS>"
                   "::KI_INVALID_BITINDEX", CGS_ARTIST_FILE, 3699);                                   // cpp:3699

        for (; liCurrentIndex > 0; --liCurrentIndex)
        {
            liSetBit = mEventsWithUniqueFinishPoints.GetNextNonZeroBit(liSetBit);
            CGS_ASSERT_AT(liSetBit != CgsContainers::BitArray<256>::KI_INVALID_BITINDEX,
                       "liSetBit != CgsContainers::BitArray<KI_MAX_FINISH_POINTS>"
                       "::KI_INVALID_BITINDEX", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3703);                               // cpp:3703
        }

        // DWARF lists SpecificGameModeEventInterface::GetEvent here, not GuiCache::GetPresetEvent; ARTIST calls 0x8241E430 directly (0x82506DA8).
        lpEventWithUniqueFinish = mEvents.mEvents.GetEvent(liSetBit);
        CGS_ASSERT_AT(lpEventWithUniqueFinish != 0, "lpEventWithUniqueFinish", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3708);    // cpp:3708

        lpLandmark = mpWorldDataController->GetLandmarkInfoFromIndex(
            lpEventWithUniqueFinish->GetLandmark(lpEventWithUniqueFinish->GetNumLandmarks() - 1));
        CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 3711);                             // cpp:3711

        const Vector3 lv3LandmarkPosition = lpLandmark->GetBoxRegion()->GetPosition();
        lpLandmarkInfoOut->SetPositionLane(lv3LandmarkPosition);                // stvx128 -> +0x00
        lpLandmarkInfoOut->SetCgsId(lpLandmark->GetId());                       // std     -> +0x10
        lpLandmarkInfoOut->SetRotation(0.0f);                                   // stfs    -> +0x18
        lpLandmarkInfoOut->SetSpeedMph(0.0f);                                   // stfs    -> +0x1C
        lpLandmarkInfoOut->SetDistrict(
            static_cast<BrnWorld::EDistrict>(lpLandmark->GetDistrict()));   // -> +0x25
        lpLandmarkInfoOut->SetCounty(
            BrnWorld::WorldRegion::DistrictToCounty(lpLandmarkInfoOut->GetDistrict()));  // -> +0x24
        lpLandmarkInfoOut->SetIconType(
            GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);   // -> +0x28
        lpLandmarkInfoOut->SetLandmarkIndexHalf(
            static_cast<s16>(lpLandmark->GetRegionIndex()));                // -> +0x20
        lpLandmarkInfoOut->SetDesignIndex(lpLandmark->GetDesignIndex());        // -> +0x22
        lpLandmarkInfoOut->SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID); // -> +0x26
    }
}

namespace BrnGui
{
// ARTIST 0x825063C8. Unlike the index lookup, this stores the landmark's region index.
void GuiCache::GetLandmarkInfoAtPositionInList(s32 liIndex,
    GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const
{
    CGS_ASSERT_AT(mpWorldDataController != 0, "mpWorldDataController", CGS_ARTIST_FILE, 3551);
    const BrnTrigger::Landmark* lpLandmark =
        mpWorldDataController->GetLandmarkInfoAtPositionInList(liIndex);
    CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark", CGS_ARTIST_FILE, 3554);
        // The three `lfs` off the landmark's BoxRegion position + `stw 0` for the w lane,
        // then one `stvx128` -- the whole 16-byte lane in one store.
        const Vector3 lv3LandmarkPosition = lpLandmark->GetBoxRegion()->GetPosition();
        lpOutIconInfo->SetPositionLane(lv3LandmarkPosition);                // stvx128 -> +0x00
        lpOutIconInfo->SetCgsId(lpLandmark->GetId());                       // std     -> +0x10
        lpOutIconInfo->SetRotation(0.0f);                                   // stfs    -> +0x18
        lpOutIconInfo->SetSpeedMph(0.0f);                                   // stfs    -> +0x1C
        lpOutIconInfo->SetDistrict(
            static_cast<BrnWorld::EDistrict>(lpLandmark->GetDistrict()));   // stb     -> +0x25
        lpOutIconInfo->SetCounty(
            BrnWorld::WorldRegion::DistrictToCounty(lpOutIconInfo->GetDistrict()));  // -> +0x24
        lpOutIconInfo->SetIconType(
            GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);   // stb 4   -> +0x28
        lpOutIconInfo->SetLandmarkIndexHalf(
            static_cast<s16>(lpLandmark->GetRegionIndex()));            // sth     -> +0x20
        lpOutIconInfo->SetDesignIndex(lpLandmark->GetDesignIndex());        // stb     -> +0x22
        lpOutIconInfo->SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID); // stb -1 -> +0x26

}
}

namespace BrnGui
{
// ARTIST 0x824EC610: the final authored event checkpoint is the finish landmark.
BrnGameState::LandmarkIndex GuiCache::GetEventFinishLandmark() const
{
    const u8 lu8NumCheckpointsInEvent = GetCheckpointsInEvent();
    CGS_ASSERT_AT(lu8NumCheckpointsInEvent > 0,
        "lu8NumCheckpointsInEvent > 0", CGS_ARTIST_BRNGUICACHE_FILE, 4108 /* ARTIST 0x824EC640 */);

    return BrnGameState::LandmarkIndex(maCheckpointLandmarks[lu8NumCheckpointsInEvent - 1]);
}
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_13.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// GuiCache map-event partfile. Reconstructed from the shipped console image.
//
// One function: the map-event EXIT producer, the arm of GuiCache::RecEvent that adopts a
// whole per-mode preset-event interface and rebuilds the online finish-point bitmask the
// sat-nav / crash-nav map counts its finish icons from. CGS_ASSERT is a no-op in this
// build (CgsAssert.h), matching the project convention for the console assert machinery.
//
// Plus the two PresetEvent landmark reads this body needs. PresetEvent is the cache's
// minimal slice of the same record the game-state interface calls
// SpecificGameModeEventInterface::Event; the two offsets below (+0x24 count, +0x00 + 2*i
// half-word) are the ones this function reads and they agree field-for-field with that
// record's own maLandmarkIndices / miNumLandmarks.

namespace BrnGui
{
    // The map-event exit handler: RecEvent arm 194, BrnGui::GuiEventSpecificPresetRaces.
    // The queued payload is a verbatim 7704-byte copy of the game-state output buffer's own
    // SpecificGameModeEventInterface (the bridge copies and posts it whenever the buffer's
    // interface-is-valid flag is set), which is why it is spelled as that interface here.
    // Store-for-store:
    //
    //   1. assert the payload pointer (BrnGuiCache.cpp:4095 -- the console's own message
    //      still names the producer, OnlinePlay::HandleAllPreSetRacesEvent);
    //   2. adopt the WHOLE interface by value over mEvents.mEvents
    //      (one 7704-byte copy: the 175 x 44 element buffer AND the trailing count word,
    //      so the array's constructed-ness travels with the payload);
    //   3. zero the four doublewords of maOnlineFinishPointsMask;
    //   4. walk the adopted events and set bit i for each event whose LAST landmark --
    //      its finish point -- has not already been seen as the last landmark of an
    //      EARLIER event. That de-duplication is what makes the mask a set of distinct
    //      finish points rather than a set of events; GetNumOnlineFinishPoints popcounts
    //      it and GetOnlineFinishPoint turns a slot back into a landmark index.
    //
    // Faithful details that look like inefficiencies and are NOT: the live count is
    // re-read (with its array-constructed assert) on every iteration; the record for an
    // index is fetched TWICE, once for the count (kept for the last-landmark index) and once for the indexed landmark read;
    // and the inner scan re-fetches the earlier record twice per step as well. An event
    // with zero landmarks is skipped entirely and claims no bit.
    void GuiCache::HandleSpecificPreSetRacesEvent(
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface* lpEvent)
    {
        typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface
            PresetEventInterface;

        // The adopted block is exactly the cache's mEvents.mEvents (element buffer plus the
        // CgsArray count word that follows it).
        CGS_STATIC_ASSERT((sizeof(PresetEventInterface) == sizeof(mEvents.mEvents)),
                      "the preset-event payload is the cache's mEvents interface");

        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in OnlinePlay::HandleAllPreSetRacesEvent", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 4095);   // cpp:4095

        std::memcpy(&mEvents.mEvents, lpEvent, sizeof(mEvents.mEvents));

        // ARTIST 0x824FEC7C..0x824FECAC: one pointer to the mask, four doubleword zero stores through it (the
        // inlined 32-byte memset of CgsBitArray::UnSetAll), scheduled after the string-address setup.
        mEventsWithUniqueFinishPoints.UnSetAll();

        // DWARF BrnGuiCache.cpp:3989..:3992 lists liIndex1 / liIndex2 / lLandmarkIndex only. The inner scan has
        // no zero-landmark skip of its own (ARTIST 0x824FED58 reads GetNumLandmarks() - 1 straight), so an
        // earlier event with an empty landmark set is read at index -1; the read stays inside the cache.
        // A finish point already claimed by an earlier event ends the scan early: ARTIST tests the scan
        // index again after the loop (0x824FED90 `cmpw ; blt`) instead of keeping a flag.
        s32 liIndex1;
        s32 liIndex2;
        BrnGameState::LandmarkIndex lLandmarkIndex;
        for (liIndex1 = 0; liIndex1 < GetNumPresetEvents(); ++liIndex1)
        {
            // ARTIST 0x824FECF8..0x824FED10 reads the count once (cmpwi r11,0; then addi r31,r11,-1 from the same
            // register, no second GetPresetEvent call); liIndex2 (r31, also the inner index) carries it.
            liIndex2 = GetPresetEvent(liIndex1)->GetNumLandmarks();
            if (liIndex2 != 0)
            {
                lLandmarkIndex = GetPresetEvent(liIndex1)->GetLandmark(liIndex2 - 1);

                for (liIndex2 = 0; liIndex2 < liIndex1; ++liIndex2)
                {
                    if (lLandmarkIndex == GetPresetEvent(liIndex2)->GetLandmark(
                            GetPresetEvent(liIndex2)->GetNumLandmarks() - 1))
                    {
                        break;
                    }
                }

                if (liIndex2 >= liIndex1)
                {
                    mEventsWithUniqueFinishPoints.SetBit(static_cast<u32>(liIndex1));   // CgsBitArray.h:222
                }
            }
        }
    }
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_06.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Three GuiCache accessors over the
// per-active-race-car / scoring-traffic tables. Each reads ONE named member at its
// asm-proven offset, guarded by the game's debug assert (CGS_ASSERT is a no-op in this
// build, matching the X360 release assert machinery). The two ARCI-indexed accessors
// front-guard the index with the [0, E_ACTIVE_RACE_CAR_INDEX_COUNT) range check the
// X360 emits (it builds an "Invalid EActiveRaceCarIndex : <n>" message); GetScoring
// TrafficCount front-guards the CgsArray "used before Construct/Clear" sentinel.

namespace BrnGui
{
    // IsActiveRaceCarConnecting is header-inline in BrnGuiCache.h.

    // GetEventPositionOfRaceCar is header-inline in BrnGuiCache.h.

    // GetScoringTrafficCount is header-inline in BrnGuiCache.h (DWARF h:1211; ARTIST's out-of-line copy is 0x824497C0).

    // @0x82450718: the 32-byte VehicleScoreData element, by its original type.
    const BrnTraffic::BrnTrafficIO::VehicleScoreData* GuiCache::GetScoringTrafficData(u32 luIndex) const
    {
        // Header-inline on the console: the assert carries BrnGuiCache.h line 4020 (li r5 @0x82450778).
        CGS_ASSERT_AT(luIndex < mTrafficCarInfo.mScoreTargets.GetLength(),
                   "liIndex >= 0 && liIndex < mTrafficCarInfo.mScoreTargets.GetLength()",
                                             CGS_ARTIST_BRNGUICACHE_FILE, 4020 /* ARTIST 0x82450778 */);
        return &mTrafficCarInfo.mScoreTargets.GetItem(luIndex);
    }
}

// ============================================================================
// FOLDED FROM BrnGuiCache_wS1.cpp (wave S1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// BrnGuiCache_wS1.cpp -- the road-rule-shot slice's GuiCache leg (stunt-race UI wave,
// 2026-08-27). Mounting BrnRoadRuleShotComponent.cpp pulls exactly two "bodies link from the
// GuiCache TU" rows onto the link closure:
//     GuiCache::GetRoadRuleShotOpponentARCI      (BrnGuiCache.h:791)
//     GuiCache::GetRoadRuleShotCapturedLineGate  (BrnGuiCache.h:797)
// Neither is an exported X360 function -- the console inlines both into their one reader,
// RoadRuleShotComponent::Snap @0x82415620, which is also where the offsets in the header
// come from:
//     if ( *(v8 + 44122) )                                 <- mbRoadRuleShotCapturedLineGate
//     for ( i = (v8 + 44436); *i != *(v8 + 44104); ... )   <- meRoadRuleShotOpponentARCI
// (v8 == the GuiCache; 44122 == +0xAC5A, 44104 == +0xAC48; 44436 == the records at
// +0xAC80 plus the record's meActiveRaceCarIndex at +0x114.) The asm reads each member
// once, with no bounds test and no assert, so the bodies are the bare named-member reads
// -- unlike the indexed accessors in BrnGuiCache_wB_02.cpp / _wB_06.cpp, which do carry
// the X360's range guards. Both members are already NAMED in BrnGuiCache.h (h:1479 /
// h:1481); no pad carving was needed and no neighbour moved.
//
// Homed in this partfile rather than BrnGuiCache.cpp purely for wave hygiene (that file
// is another agent's hot file); there is no include clash to work around.

namespace BrnGui
{
    // X360-inlined at Snap @0x82415620 (`lwz` of cache+44104, compared against each
    // online record's meActiveRaceCarIndex). Returns the raw latch -- the caller's scan
    // is what tolerates a stale / unmatched value.
    // s32 GuiCache::GetRoadRuleShotOpponentARCI() const: header-inline (BrnGuiCache.h).




    // X360-inlined at Snap @0x82415620 (`lbz` of cache+44122, branch-if-zero straight to
    // the return). The whole "CAPTURED_FOR <ruler>" gamertag line hangs off this byte.
    // bool GuiCache::GetRoadRuleShotCapturedLineGate() const: header-inline (BrnGuiCache.h).



}

// ============================================================================
// FOLDED FROM BrnGuiCache_wB_08.cpp (wave B) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// Reconstructed from BURNOUT_X360_ARTIST.XEX (GuiCache accessor wave, part 08).
// Three snapshot/index accessors, each a thin read of one named far member guarded
// by the game's debug assert (CGS_ASSERT is a no-op in this build, matching the X360
// release assert machinery). Offsets / branch senses are taken straight from the ARTIST
// asm; members are accessed BY NAME against the recovered GuiCache layout in BrnGuiCache.h.

namespace BrnGui
{
    // IsRoadRuleActive is header-inline in BrnGuiCache.h.

    // @ 0x82472FD0 -- bump the sat-nav zoom level (miSatNavZoomLevel @0x803C / result[8207]),
    // assert it did not overrun E_SAT_NAV_ZOOM_COUNT (2), then clamp the stored value to a max
    // of 1. The X360 re-reads the member after the increment and writes back the clamped value.
    void GuiCache::ZoomSatNavOut()
    {
        ++miSatNavZoomLevel;
        CGS_ASSERT_AT(miSatNavZoomLevel <= 2, "leEnumIndex <= E_SAT_NAV_ZOOM_COUNT",
                      CGS_ARTIST_FILE_BRNGUISHARED_H, 495);
        miSatNavZoomLevel = (miSatNavZoomLevel < 1) ? miSatNavZoomLevel : 1;
    }

    // GetPreEventInfo is header-inline in BrnGuiCache.h.
}

namespace BrnGui
{
    const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*
    GuiCache::GetPresetEventFromEventID(s32 liEventID) const
    {
        typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event Event;

        // ARTIST sub_8241E5D0: an unsigned walk over mEvents' live count (the inlined GetNumEvents
        // re-read each pass) through the inlined GetEvent and Array::operator[] (their asserts
        // BrnGameStateSharedIO.h:2014, CgsArray.h:538/539).
        for (u32 luIndex = 0; luIndex < mEvents.mEvents.GetNumEvents(); ++luIndex)
        {
            const Event* lpEvent = mEvents.mEvents.GetEvent(luIndex);
            CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_BRNGUICACHE_FILE, 4664);

            if (lpEvent->GetEventID() == liEventID)
                return lpEvent;
        }

        // The local X360 StrStream starts in decimal mode. Preserve the original prefix,
        // signed event ID, newline, assert location, and null return after FireAssert.
        CGS_FAIL_STREAM_AT("Couldn't find preset event with ID " << liEventID << "\n", CGS_ARTIST_BRNGUICACHE_FILE, 4672);
        return 0;
    }
}

// FOLDED FROM BrnGuiCache_wB_11.cpp
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/BrnCgsPlayerName.h"   // CgsNetwork::PlayerName::Construct (append path)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. GuiCache replay-player-active table
// (maReplayPlayersActive @0x141E0, 16 entries of stride 32; per entry: lead
// CgsNetwork::PlayerName name @+0x00, a 64-bit value slot @+0x10 and the u32 hit
// count @+0x18). Accessed BY NAME against the ReplayPlayerActive record in BrnGuiCache.h.
// Guarded by the game's debug assert (CGS_ASSERT is a no-op in this build, matching the
// X360 release assert machinery).

// External DirtySDK lobby C-API name comparator (vendor SDK; not yet homed in vendor/).
// A not-yet-homed callee is satisfied by its declaration under cl /c; no body needed.
extern "C" s32 LobbyNameCmp(const char* pNameA, const char* pNameB);

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/BrnGuiCache.cpp".

namespace BrnGui
{
    // @ 0x824EEE28 -- reset the replay-player-active table. Clears mbReplayHasBeenSorted
    // (@0x143E8), then per entry (stride 32) zeroes the name's leading byte, the 64-bit
    // value slot @+0x10 (std) and the u32 count @+0x18 (stw); finally clears the per-ARCI
    // replay-rendered flags (@0x143E0).
    void GuiCache::ClearReplayPlayerActive()
    {
        mbReplayHasBeenSorted = false;

        for (s32 liEntry = 0; liEntry < 16; ++liEntry)
        {
            ReplayPlayerActive& lEntry = maReplayPlayersActive[liEntry];
            // ARTIST 0x824EEE54–0x824EEE5C clears count, value and name in that order.
            lEntry.muActiveCount = 0;
            lEntry.mValue = 0;
            lEntry.mName.Clear();
        }

        // ARTIST 0x824EEE88–0x824EEEB4 uses the checked enum increment.
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            maReplayARCRendered[leActiveRaceCarIndex] = false;
        }
    }

    // @ 0x824EEEC0 -- record one hit for lpcPlayerName in the replay-player-active table.
    // Only while the list is still unsorted (mbReplayHasBeenSorted != 1) and the name is
    // non-empty: scan the 16 entries; on a name match bump that entry's count; on the first
    // empty slot (count == 0) construct the name, seed the +0x10 value slot with luValue
    // (std) and set the count to 1. Runs off the end of the 16 slots with no change.
    void GuiCache::IncrementReplayPlayerActive(const char* lpcPlayerName, u64 luValue)
    {
        if (mbReplayHasBeenSorted != true && *lpcPlayerName != '\0')
        {
            for (u32 luEntry = 0; luEntry < 16; ++luEntry)
            {
                if (LobbyNameCmp(maReplayPlayersActive[luEntry].mName.GetPlayerName(), lpcPlayerName) == 0)
                {
                    ++maReplayPlayersActive[luEntry].muActiveCount;
                    return;
                }
                if (maReplayPlayersActive[luEntry].muActiveCount == 0)
                {
                    maReplayPlayersActive[luEntry].mName.Construct(lpcPlayerName);
                    maReplayPlayersActive[luEntry].mValue = luValue;
                    ++maReplayPlayersActive[luEntry].muActiveCount;
                    return;
                }
            }
        }
    }

    // @ 0x824EEFA0 -- index the sorted replay-player-active table. Asserts the table has
    // been sorted (mbReplayHasBeenSorted == true @0x143E8) and luIndex < 16, then returns
    // &maReplayPlayersActive[luIndex] (32*(luIndex+2575)+this == base+0x141E0+32*luIndex);
    // ReplayCredits::OnEnter reads both the name (+0x00) and the count (+0x18) off it.
    const ReplayPlayerActive* GuiCache::GetSortedReplayPlayerActive(u32 luIndex) const
    {
        CGS_ASSERT_AT(mbReplayHasBeenSorted == true,
            "mbReplayHasBeenSorted == true", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 4516 /* ARTIST 0x824EEFD8 */);

        CGS_ASSERT_AT(luIndex < 16,
            "luIndex < 16", CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 4517 /* ARTIST 0x824EEFFC */);
        return &maReplayPlayersActive[luIndex];
    }
}

// FOLDED FROM BrnGuiCache_wB_12.cpp
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include <cstdlib>   // qsort (replay-players-active sort)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. GuiCache replay-players-active sort +
// the field-init constructor. Faithful store-for-store to the X360 asm; named members
// per the frozen BrnGuiCache.h layout.

// LobbyNameCmp: the dirtysdk lobby name comparator (extern "C" vendor leaf, declared in
// the DirtySock server-interface TUs). The GuiCache TU reaches it as a global; links from
// the vendor TU. Used both as the qsort tie-break and by IncrementReplayPlayerActive.
extern "C" s32 LobbyNameCmp(const char* pNameA, const char* pNameB);

namespace BrnGui
{
    // @ 0x824EF028 -- qsort comparator over the 16 stride-32 replay-players-active entries.
    // Reads each entry's count word @+0x18 (un-homed within the raw entry storage; see
    // BrnGuiCache.h "count@+0x18") as unsigned and sorts DESCENDING by it; ties (equal
    // counts) fall back to LobbyNameCmp on the entry's lead CgsNetwork::PlayerName (entry
    // base). Returns 1 (a before b) when a's count is smaller, -1 when larger.
    s32 GuiCache::_SortReplayPlayersActiveByCount(const void* lpA, const void* lpB)
    {
        // qsort comparator over ReplayPlayerActive entries: descending muActiveCount, ties by
        // name (ARTIST: bge / ble chain, the tie tail-calls LobbyNameCmp @0x824EF04C).
        const ReplayPlayerActive* lpEntryA = static_cast<const ReplayPlayerActive*>(lpA);
        const ReplayPlayerActive* lpEntryB = static_cast<const ReplayPlayerActive*>(lpB);
        if (lpEntryA->muActiveCount < lpEntryB->muActiveCount)
        {
            return 1;
        }
        if (lpEntryA->muActiveCount > lpEntryB->muActiveCount)
        {
            return -1;
        }
        return LobbyNameCmp(lpEntryA->mName.macName, lpEntryB->mName.macName);
    }

    // @ 0x824F8C58 -- sort the replay-players-active table once. Asserts it has not already
    // been sorted, latches mbReplayHasBeenSorted (@0x143E8), then qsorts the 16 stride-32
    // entries of maReplayPlayersActive (@0x141E0) by _SortReplayPlayersActiveByCount.
    void GuiCache::SortReplayPlayersActive()
    {
        CGS_ASSERT_AT(!mbReplayHasBeenSorted,
            "mbReplayHasBeenSorted == false",
                CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE, 4501 /* ARTIST 0x824F8C8C */);

        mbReplayHasBeenSorted = true;
        qsort(maReplayPlayersActive, 16, 32, _SortReplayPlayersActiveByCount);
    }

    // GuiCache::GuiCache @0x827E05B8 is homed in mounted BrnGuiCache.cpp.

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_CGSARRAY_H_FILE
#undef CGS_ARTIST_BRNGUICACHE_FILE
#undef CGS_ARTIST_BRNGUICACHE_FILE_RELATIVE
#undef CGS_ARTIST_FILE__
#undef CGS_ARTIST_FILE_BRNGUISHARED_H
