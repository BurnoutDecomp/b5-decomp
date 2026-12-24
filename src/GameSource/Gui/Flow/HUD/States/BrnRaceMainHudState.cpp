#include "GameSource/Gui/Flow/HUD/States/BrnRaceMainHudState.h"
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnRaceMainHudState.cpp"
#define CGS_ARTIST_FILE_BRNCHALLENGEDATA_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\streetdata\\BrnChallengeData.h"
#define CGS_ARTIST_RACEMAINHUDSTATE_H "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnRaceMainHudState.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                          // CgsID / CgsIDCompress
#include "GameShared/GameClasses/Containers/CgsHash.h"                  // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                    // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"        // the state in-queue
#include "GameShared/GameClasses/Development/Log/CgsLog.h"              // native filter-gated mugshot messages
#include "GameSource/Gui/BrnGuiCache.h"                                 // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                         // GuiOverlayRequest / E_GUIFLOW_HUD
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"                       // BrnFlapt::FlaptManager
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                       // BrnFlapt::FileRef
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"             // MovieClipInstance::ResetTimeline
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h" // AttachToTextFieldComponent
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData


// includes folded in from the BrnRaceMainHudState_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStream (the two streamed asserts)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // Start/StopMonitor
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / CgsModule::Event
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // the ShowHide / ticker / overlay records
#include "GameSource/Gui/Events/BrnGuiChallengeEvents.h"                // GuiChallengeStartEvent
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"                // FreeburnChallengeManager (state + host reads)
#include "GameSource/Gui/BrnGuiPerfmons.h"                                // GuiPerfmons::miHudStateUpdate
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SnPrintf
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload (event 21, typed)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // CgsLanguage::LanguageManager
#include "SharedClasses/DataLists/ChallengeList.h"                        // BrnResource::ChallengeList
#include "SharedClasses/DataLists/ChallengeListEntry.h"                   // BrnResource::ChallengeListEntry(Action)
#include <cstring>   // std::strstr / std::strcmp / std::strncpy / std::memset
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX -- BrnGui::RaceMainHudState, the RACE_MAIN
// slot of the BrnHudFlow 14-state pool (the in-event main HUD). Landed here:
//   RaceMainHudState::SetExpectedComponent(const char*)  @ 0x82473698
//   the .rdata resource-tuple table + its count           @ 0x82F25F88 / @ 0x82F25F84
//
// E1 WAVE 2026-08-26 -- THE ODR FORK IS RETIRED. This TU used to declare its own
// `struct RaceMainHudState { u8 maHeadReserved[0x3C]; u32 maExpectedComponents[64];
// u32 muExpectedComponentCount; u8 maBodyReserved[0x7910-0x140]; }` in namespace BrnGui
// while BrnHudFlow.cpp compiled against a header that declared no members at all -- two
// definitions of one class, and the fork's constructor zero-filled 0x7910 bytes into a
// State-sized NewPoolState<RaceMainHudState> allocation. The fork is deleted; the one
// definition is BrnRaceMainHudState.h, grown onto the DecFIGS DWARF member set, and the
// bodies below address the real members by name.
//
// The constructor @0x82508110 moved to the header as an inline body: it is the compiler's
// own sub-object-vtable chain (no RaceMainHudState POD is written on console) and
// BrnHudFlow.cpp -- which IS on the build -- placement-news the state, so its definition
// has to be visible whether or not this TU is mounted. See the header for the citation.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnRaceMainHudState.cpp".

namespace BrnGui
{
    namespace
    {

        // (Both UpdateSetupState arms build the GuiEventShowHideSatNav record {E_MAPTYPE_GPS(1), 0.0f, false}:
        // `stw r30(=1)` at payload+0, `stfs flt_82001CC0(=0.0f)` at payload+4, `stb r29(=0)` at payload+8,
        // @0x8247A108..0x8247A114 and @0x8247A148..0x8247A15C.)



        // The pre-event overlay's district message-parameter ids (@0x82F27718, image-read;
        // 18 entries, then a second "_LC" table follows at index 18). Kept file-local: the
        // X360 asserts never name this table, and it is NOT BrnWorld::KAPC_DISTRICT_NAMES
        // (which carries debug names, not localisation ids).
        const char* const KAPC_DISTRICT_OVERLAY_MESSAGE_IDS[18] =
        {
            "NHD_OV",  "NHD_WA", "NHD_TB", "NHD_BS", "NHD_ES", "NHD_HP",
            "NHD_HH",  "NHD_RRC","NHD_SB", "NHD_PV", "NHD_PW", "NHD_CS",
            "NHD_LP",  "NHD_SV", "NHD_DT", "NHD_RC", "NHD_MC", "NHD_WF",
        };


    }

    // =======================================================================
    //  The static .rdata resource table (values read from the XEX image at
    //  0x82F25F88, count at 0x82F25F84; the name after each id is
    //  off_82F278E0[id] from the same image -- the table the FBurnMainHudState
    //  42-entry recovery used).
    // =======================================================================
    // 21 entries: the B5RaceHud apt movie plus the aux component imports the in-event HUD
    // mounts. Type 7 == E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE, type 11 ==
    // E_GUI_RESOURCETYPE_LOCALISED_TEXT. Against the freeburn state's 42-entry list this
    // one adds B5CompassComponent (24) and B5ShowtimeComponents (88) and drops the whole
    // freeburn menu/ticker/mugshot block -- the in-event HUD's own surface.
    CgsGui::sResourceTuple       RaceMainHudState::maResourcesToLoad[] =
    {
        { 192u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RaceHud
        {  32u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // Timer
        {  23u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5NorthIndicatorComponent
        {  24u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CompassComponent
        {  37u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HudMessage
        {  27u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // CountdownIcon
        { 200u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5SatNavComponent
        {  25u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // SatNavDistance
        {  26u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // SatNavStatic
        { 199u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT   },  // SatNavMap
        { 201u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT   },  // SatNavMask
        {  60u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // BoostMessage
        {  56u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5Triggers
        {  62u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PositionIndicatorComponent
        {  64u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // DistrictIcon
        {  65u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // DistrictMarker
        {  73u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RaceEventInfo
        {  75u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PositionTableComponent
        {  33u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RoadRuleComponent
        {  88u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ShowtimeComponents
        {  90u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5VersionTextComponent
    };
    u32       RaceMainHudState::muNumResourcesToLoad = 21;

    const char* RaceMainHudState::KAAPC_MUGSHOT_FRAME_LABELS[6][6] =
    {
        { 0, "TdAggStart", 0, "TdAggClick", "invisible", "invisible" },
        { 0, "EMAggStart", 0, "EMAggClick", "invisible", "invisible" },
        { 0, "PbVicStart", "PbVicClick", "PbAggClick", "invisible", "invisible" },
        { 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0 },
    };
    const char* RaceMainHudState::KAPC_MUGSHOT_STRING_IDS_CAPTURING[6] =
    { "MUGSHOT_RECEIVING_FROM", "EVENT_MUGSHOT_RECEIVING_FROM", "", "", "", "" };
    const char* RaceMainHudState::KAPC_MUGSHOT_STRING_IDS_SHOW[6] =
    { "IN_LINEUP", "IN_LINEUP", "", "", "", "" };

    // ARTIST82474B20: the native frame-table selection and filter-gated messages.
    void RaceMainHudState::DoMugshot(const GuiMugshotControlEvent* lpEvent)
    {
        const char* lpcState = KAAPC_MUGSHOT_FRAME_LABELS[lpEvent->meImageType][lpEvent->meResponse];
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "Setting a mugshot state (event hud)\nImage type : "
                << static_cast<s32>(lpEvent->meImageType)
                << "\nMugshot response : " << static_cast<s32>(lpEvent->meResponse) << "\n";
        }
        if (lpcState == 0)
            return;

        mMugShotComponent.SetState(lpcState);
        switch (lpEvent->meResponse)
        {
        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE:
        {
            mMugshotDIARRHiderComponent.Run("invisible");
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponent =
                mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
            mMugshotOpponentGamertag.SetLocalisedText(
                KAPC_MUGSHOT_STRING_IDS_CAPTURING[lpEvent->meImageType], 9, 1,
                lpOpponent->mPlayerName.GetPlayerName(), 0);
            break;
        }
        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_SHOW:
            mMugshotOpponentGamertag.SetLocalisedText(
                KAPC_MUGSHOT_STRING_IDS_SHOW[lpEvent->meImageType], 9);
            break;
        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
            mMugshotDIARRHiderComponent.Run("visible");
            mMugshotOpponentGamertag.ClearText();
            break;
        default:
            mMugshotOpponentGamertag.ClearText();
            break;
        }
    }

    // ARTIST82474D10: absent opponents leave the existing component untouched.
    void RaceMainHudState::DoRoadRuleShot(const GuiMugshotControlEvent* lpEvent)
    {
        using namespace BrnGameState::GameStateModuleIO;
        switch (lpEvent->meResponse)
        {
        case E_MUGSHOT_RESPONSE_CAPTURE:
        {
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
                mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
            if (lpOpponentStatusData != 0)
            {
                mRoadRuleShotComponent.SetupComponent(
                    RoadRuleShotComponent::E_PLAYER_STATE_RACING, !lpEvent->mbLocalAggressor,
                    lpOpponentStatusData->mPlayerName.GetPlayerName(), lpEvent->mRoadId,
                    lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT);
                mRoadRuleShotComponent.Show(false);
            }
            break;
        }
        case E_MUGSHOT_RESPONSE_TAKE:
            mRoadRuleShotComponent.Snap(false);
            break;
        case E_MUGSHOT_RESPONSE_SHOW:
        {
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
                mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
            if (lpOpponentStatusData != 0)
            {
                mRoadRuleShotComponent.SetupComponent(
                    RoadRuleShotComponent::E_PLAYER_STATE_RACING, !lpEvent->mbLocalAggressor,
                    lpOpponentStatusData->mPlayerName.GetPlayerName(), lpEvent->mRoadId,
                    lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT);
                mRoadRuleShotComponent.Snap(false);
            }
            break;
        }
        case E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
        case E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
            mRoadRuleShotComponent.Hide();
            break;
        default:
            break;
        }
    }

    // ARTIST82475CD0; the response shutdown runs after the image-specific handler.
    void RaceMainHudState::HandleMugshotEvent(const GuiMugshotControlEvent* lpEvent)
    {
        using namespace BrnGameState::GameStateModuleIO;
        if (lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT ||
            lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT)
            DoRoadRuleShot(lpEvent);
        else
            DoMugshot(lpEvent);

        CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 3844 /* ARTIST 0x82475D38 */);
        if (BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpCache->GetGameMode()) &&
            (lpEvent->meResponse == E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT ||
             lpEvent->meResponse == E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT))
        {
            mMugShotComponent.SetState("invisible");
            mMugshotOpponentGamertag.ClearText();
            mRoadRuleShotComponent.Hide();
        }
    }

    // =======================================================================
    //  SetExpectedComponent  @ 0x82473698
    // =======================================================================
    // Append the hash of an expected APT-component name to the table. Asserts there is
    // room (count < 0x40 -- BrnRaceMainHudState.h:634, the assert's line argument
    // r5 = 0x27A), hashes the NUL-terminated name (length excludes the NUL), stores at
    // this[15 + count] (byte +0x3C + count*4 == mauExpectedComponentIds[count]) and
    // increments the count. The hash stays in r3 at return.
    u32 RaceMainHudState::SetExpectedComponent(const char* lpcName)
    {
        CGS_ASSERT_STREAM_AT(muNumExpectedComponents < KU_MAX_INIT_COMPONENTS_NUM,
                   "No space for new expected component", CGS_ARTIST_RACEMAINHUDSTATE_H, 634);

        // strlen: the XDK expands it to the console's while(*p++) walk (length excludes the NUL).
        u32 luHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpcName), static_cast<int>(strlen(lpcName)));

        mauExpectedComponentIds[muNumExpectedComponents] = luHash;
        ++muNumExpectedComponents;
        return luHash;
    }

    // =======================================================================
    //  The remaining .rdata tables + constants (A3 wave 2026-08-27)
    // =======================================================================
    // The 76 observed event ids @0x8205AC08 (read straight out of the XEX image; the run
    // ends exactly where maIconIdentifiers begins at 0x8205AD38, i.e. 76 words wide --
    // which independently confirms the `li r5, 0x4C` count both Register/UnRegister pass).
    // See the header for why this is 76 and not the DWARF's 77.
    const s32 RaceMainHudState::maiEventToObserve[] =
    {
          6,   7,  21, 199, 200, 154, 156, 234,
        177, 179, 180, 224, 205, 148, 158, 226,
        227,  64, 206, 108, 377, 365, 239, 403,
        379, 218, 367, 368, 382, 383, 384, 385,
        386, 387, 388, 389, 390, 391, 364, 394,
        401, 400, 398, 320, 291, 333, 338, 339,
        335, 336, 340, 341, 343, 347, 325, 101,
        102, 103, 104,  94,  95, 106, 283, 582,
        583, 584, 221, 222, 182, 183, 574, 576,
        578, 573, 579, 581,
    };
    const s32 RaceMainHudState::miNumEventsObserved = 76;

    // The apt/flapt component names OnEnter hands to each embedded component. Every string
    // below is the X360 literal at its call site, and every one of them fits its DWARF
    // array bound EXACTLY (13/21/11/15/10/13/9/21/23/11/20/18/12/11/18/12/15/15/24/11/21/
    // 15/15) -- which is itself a check that the header's static block is the right shape.
    const char  RaceMainHudState::macEventInfoName[13]                    = "EventInfo_mc";
    const char  RaceMainHudState::KAC_SAT_NAV_ANIMATOR_NAME[21]           = "SatNavComponent_anim";
    const char  RaceMainHudState::macPaybackName[11]                      = "Payback_mc";
    const char  RaceMainHudState::macHudMessagesName[15]                  = "hudMessages_mc";
    const char  RaceMainHudState::macDistrictMarkerName[10]               = "marker_mc";
    const char  RaceMainHudState::macBoostManagerComponentName[13]        = "BoostManager";
    const char  RaceMainHudState::macEventCountdownName[9]                = "event_mc";
    const char  RaceMainHudState::macPositionIndicatorName[21]            = "PositionIndicator_mc";
    const char  RaceMainHudState::macPlayerPositionTableName[23]          = "PlayerPositionTable_mc";
    const char  RaceMainHudState::macFriendListName[11]                   = "friendList";
    const char  RaceMainHudState::macFriendsListChangeIconName[20]        = "FriendListChange_mc";
    const char  RaceMainHudState::macGeneralTransitionComponentName[18]   = "EventHud_Animator";
    const char  RaceMainHudState::macRoadRuleComponentName[12]            = "RoadRule_mc";
    const char  RaceMainHudState::macMugShotComponentName[11]             = "MugShot_mc";
    const char  RaceMainHudState::macMugshotDIARRHiderComponentName[18]   = "MugshotDIARR_anim";
    const char  RaceMainHudState::KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME[12] = "Gamertag_mc";
    const char  RaceMainHudState::KAC_BOUNCE_BOOST_NAME[15]               = "ShowtimeButton";
    const char  RaceMainHudState::KAC_IDENT_ANIMATOR_NAME[15]             = "Ident_Animator";
    const char  RaceMainHudState::KAC_ONLINE_TIMEOUT_TIMER_NAME[24]       = "OnlineEventTimeout_anim";
    const char  RaceMainHudState::KAC_COMPASS_COMPONENT_NAME[11]          = "Compass_mc";
    const char  RaceMainHudState::KAC_CHALLENGE_COMPONENT_NAME[21]        = "FreeburnChallenge_mc";
    const char  RaceMainHudState::KAC_CHALLENGE_SELECTOR_COMPONENT_NAME[15] = "FBChallenge_mc";
    const char  RaceMainHudState::KAC_CHALLENGE_ON_COMPONENT_NAME[15]     = "ChallengeOn_mc";

    // @0x82F26228 -- a POINTER constant, not an array (OnEnter loads it with
    // `lwz r4, off_82F26228@l(r27)` @0x824795E4). Image-read: "RaceRoadRuleShot_mc".
    const char* RaceMainHudState::KPC_ROAD_RULE_SHOT_COMPONENT_NAME = "RaceRoadRuleShot_mc";

    // @0x8205AD38 -- the countdown icon frame labels, indexed by EventCountdownState
    // (DONE/GO/ONE/TWO/THREE/IDLE). Image-read.
    const char* RaceMainHudState::maIconIdentifiers[6] =
    {
        "invisible",   // E_EVENT_COUNTDOWN_STATE_DONE
        "go",          // E_EVENT_COUNTDOWN_STATE_GO
        "one",         // E_EVENT_COUNTDOWN_STATE_ONE
        "two",         // E_EVENT_COUNTDOWN_STATE_TWO
        "three",       // E_EVENT_COUNTDOWN_STATE_THREE
        "invisible",   // E_EVENT_COUNTDOWN_STATE_IDLE
    };

    // @0x82F261E0 -- 18 entries indexed by GsmIO::EGameModeType. Image-read: only the five
    // offline race-style modes (0 RACE, 1 FACE_OFF, 5 BURNING_ROUTE, 6 ELIMINATOR,
    // 8 MARKED_MAN) carry "OffSplshRace"; mode 7 (STUNT_ATTACK) carries the EMPTY string
    // (0x820046A7, the same "" every SetItem clear uses) and the remaining twelve are NULL
    // -- which is why both call sites assert the entry before using it.
    const char* RaceMainHudState::KAPC_PRE_EVENT_OVERLAYS[18] =
    {
        "OffSplshRace",   //  0 E_MODE_RACE
        "OffSplshRace",   //  1 E_MODE_FACE_OFF
        0,                //  2 E_MODE_OFFLINE_SHOWTIME
        0,                //  3 E_MODE_ROAD_RAGE
        0,                //  4 E_MODE_PURSUIT
        "OffSplshRace",   //  5 E_MODE_BURNING_ROUTE
        "OffSplshRace",   //  6 E_MODE_ELIMINATOR
        "",               //  7 E_MODE_STUNT_ATTACK
        "OffSplshRace",   //  8 E_MODE_MARKED_MAN
        0, 0, 0, 0, 0, 0, 0, 0, 0,   //  9..17 (online + traffic attack)
    };

    // The two debug component-override statics (DWARF .cpp:346/:347; X360 byte_82FB3C94 /
    // off_82FB3C98). Both live in .bss -- ForceReenter is their only writer -- so they
    // start cleared until the actual ForceReenter debug override is requested.
    bool        RaceMainHudState::msbDEBUG_OverrideNormalCptStates = false;
    const bool* RaceMainHudState::mspbDEBUG_ComponentEnabledStates = 0;

    // ARTIST82474F00: only a currently entered race HUD is reentered.
    // Keep virtual leave/enter calls before publishing the two original override statics.
    void RaceMainHudState::ForceReenter(bool lbOverride, const bool* lpbComponentEnabledStates)
    {
        if (mbInRaceHud == true)   // ARTIST 0x82474F1C cmplwi r11,1 / bne
        {
            OnLeave();
            OnEnter();
            msbDEBUG_OverrideNormalCptStates = lbOverride;
            mspbDEBUG_ComponentEnabledStates = lpbComponentEnabledStates;
        }
    }

    // =======================================================================
    //  OnEnter  @ 0x82478EF8
    // =======================================================================
    // Reset the phase machine + the cache pointer, resolve and show the FLAPT persistent
    // HUD's "RaceMainHUD_mc" clip, clear the whole 25-flag block (plus the countdown /
    // overlay / mugshot / black-bar scalars that live between the components), register the
    // 76 observed events, then Construct+Prepare EVERY embedded component unconditionally
    // -- the flags only decide what gets DRIVEN later, never what gets built. Finally raise
    // mbFirstFrame / mbInRaceHud and post the three entry records
    // ({1,94,12,false} ch40 -> {1,580,12,false} ch40 -> {1,96,12,true} ch40).
    //
    // Unlike the FBurn sibling, RACE_MAIN does NOT post 215 or 308 here: it defers 214/215
    // to UpdateSetupState and the 215 show to RevealHud.
    void RaceMainHudState::OnEnter()
    {
        meInternalState = E_RACEINTERNALSTATE_SETUPSTATE;   // stw r30, 0x38(r31)
        mpCache         = 0;                                // stw r30, 0x140(r31)

        CgsGui::GuiAccessPointers* lpAccessPointers = mpStateInterface->GetAccessPointers();
        BrnFlapt::FlaptManager* lpFlaptManager = lpAccessPointers->GetFlaptManager();

        BrnFlapt::FileRef lFile = lpFlaptManager->GetFile(BrnFlapt::E_FLAPTFILE_HUD);
        mMainHUDMovieclip = lFile.GetRootMovieClip().FindChildMovieClip("RaceMainHUD_mc");
        mMainHUDMovieclip.SetVisible(true);
        mMainHUDMovieclip.ResetTimeline();

        // The reset run @0x8247901C..0x82479090: one `stb r30(=0)` per flag byte across
        // +0x150..+0x168 (exactly 25 -- see the header's FLAG), with mbHudVisible (+0x5F54)
        // and mfEventCountdownTimer (+0x1220, `stfs flt_82001CC0` == 0.0f) interleaved by
        // the scheduler. The console emits +0x15A/+0x15B/+0x15C and +0x167/+0x168 out of
        // ascending order; every store writes 0 to a distinct byte with no intervening
        // read, so they are listed in offset order here.
        mbHudVisible                   = false;   // +0x5F54
        mbSatNav                       = false;   // +0x150
        mbSatNavStatic                 = false;   // +0x151
        mbHudMessages                  = false;   // +0x152
        mfEventCountdownTimer          = 0.0f;    // +0x1220
        mbBoostBar                     = false;   // +0x153
        mbBoostMessages                = false;   // +0x154
        mbPreRaceCountdown             = false;   // +0x155
        mbPreRaceCountdownRenders      = false;   // +0x156
        mbEventInfo                    = false;   // +0x157
        mbDistrictMarker               = false;   // +0x158
        mbPlayerPositionTable          = false;   // +0x159
        mbAboveCarIcons                = false;   // +0x15B
        mbRoadRuleComponent            = false;   // +0x15C
        mbFriendsList                  = false;   // +0x15A
        mbPreEventOverlay              = false;   // +0x15D
        mbMugShotComponent             = false;   // +0x15E
        mbPaybackComponent             = false;   // +0x15F
        mbShowTimeBar                  = false;   // +0x160
        mbB5Ident                      = false;   // +0x161
        mbBurnoutSkillz                = false;   // +0x162
        mbOnlineTimeoutTimer           = false;   // +0x163
        mbCompass                      = false;   // +0x164
        mbFreeburnChallengeButtonStart = false;   // +0x165
        mbFreeburnChallengeSelector    = false;   // +0x166
        mbFreeburnChallengeOnComponent = false;   // +0x168
        mbFreeburnChallengeTicker      = false;   // +0x167

        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->EndMessage();

        // ---- component construction, in X360 call order ------------------------------
        // EventInfoComponent::Construct @0x82421160 / ::Prepare @0x82412C00 -- the DERIVED
        // pair, exactly as the console calls them (OnEnter pcode:
        // `EventInfoComponent::Construct(this+368, "EventInfo_mc", iface, 0);
        //  EventInfoComponent::Prepare(this+368, "EventInfo_mc", file);`). Both are bodied
        // in BrnEventInfo.cpp (2026-08-27 EI wave), which is therefore a mandatory paired
        // mount with this TU.
        mEventInfoComponent.Construct(macEventInfoName, mpStateInterface, 0);
        mEventInfoComponent.Prepare(macEventInfoName, lFile);

        mSatNavAnimationComponent.Construct(KAC_SAT_NAV_ANIMATOR_NAME, mpStateInterface, 0);
        // X360 @0x8247915C: Construct(this+0x6A0, iface, 0, 0) -- track-player mode, no
        // parent name (the same shape the FBurn sibling uses).
        mSatNavComponent.Construct(mpStateInterface, 0,
                                   SatNavComponent::E_SAT_NAV_MODE_TRACK_PLAYER);

        mPaybackComponent.Construct(macPaybackName, mpStateInterface, 0);

        mHudMessageComponent.Construct(macHudMessagesName, mpStateInterface, 0);
        {
            // X360 @0x824791A4..0x82479204: the asserting access chain, then the by-value
            // queue at cache+0x4080 handed to the component.
            CgsGui::GuiAccessPointers* lpQueueAccess = mpStateInterface->GetAccessPointers();
            GuiCache* lpQueueCache = lpQueueAccess->GetGuiCache();
            mHudMessageComponent.SetInGameMessagesQueue(lpQueueCache->GetInGameMessagesQueue());
        }
        mHudMessageComponent.Prepare(macHudMessagesName, lFile);

        mDistrictMarker.Construct(macDistrictMarkerName, mpStateInterface, 0);
        mDistrictMarker.Prepare(macDistrictMarkerName, lFile);

        mbFirstFrame = true;   // stb r29(=1), 0x1074(r31) @0x82479268 -- TRUE, not false
        mBoostMessageManager.Construct(macBoostManagerComponentName, mpStateInterface, 0);
        mBoostMessageManager.Prepare(macBoostManagerComponentName, lFile);

        meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_IDLE;   // stw 5, 0x121C(r31)
        // The ONLY non-null parent-name argument in the whole function: `addi r6, r11,
        // off_8205AD38@l` @0x8247928C passes the ADDRESS of maIconIdentifiers (the array),
        // not its first element. FlaptIconComponent::Construct ignores the argument.
        mEventCountdownIcon.Construct(macEventCountdownName, mpStateInterface, maIconIdentifiers);
        mEventCountdownIcon.Prepare(macEventCountdownName, lFile, 0);

        mPositionIndicatorComponent.Construct(macPositionIndicatorName, mpStateInterface, 0);

        // Called unconditionally (not flag-gated); the table is only ticked on online modes.
        mPlayerPositionTable.Construct(macPlayerPositionTableName, mpStateInterface, 0);
        mPlayerPositionTable.Prepare(macPlayerPositionTableName, lFile);

        mFriendsList.Construct(macFriendListName, mpStateInterface, 0);
        mFriendsListChangeIcon.FriendsListChangeIconComponent::Construct(macFriendsListChangeIconName, mpStateInterface, 0);
        mFriendsListChangeIcon.Prepare(macFriendsListChangeIconName, lFile);
        mFriendsList.Prepare(macFriendListName, lFile);

        {
            GuiEventFriendListShowing lFriendListShowingEvent;
            lFriendListShowingEvent.mbNowShowing = false;
            mpStateInterface->OutputGuiEvent(lFriendListShowingEvent);
        }

        // The two "EventHud_Animator" halves. NOTE the divergence from the FBurn sibling,
        // which passes 0 as the flapt animator's debug name: RACE_MAIN passes the string to
        // BOTH (`addi r4, r11, aEventhudAnimat@l` feeds both vcalls).
        mGeneralTransitionComponentApt.Construct(macGeneralTransitionComponentName,
                                                 mpStateInterface, 0);
        mGeneralTransitionComponentFlapt.Construct(macGeneralTransitionComponentName,
                                                   mpStateInterface, 0);
        mGeneralTransitionComponentFlapt.Prepare(macGeneralTransitionComponentName, lFile, 0);

        // The 5th argument is 1 -- the B5RaceHud apt mount level (FBurn passes 1 too).
        mRoadRuleComponent.Construct(macRoadRuleComponentName, mpStateInterface, 0, 1);
        mRoadRuleComponent.Prepare(macRoadRuleComponentName, lFile);

        mfOverlayRemovalTime   = 0.0f;   // stfs f31(=0.0f), 0x6490(r31)
        mbOverlayInProgress    = false;  // stb  r30(=0),    0x6494(r31)
        meModeOverlayDisplayed = -1;     // stw  r11(=-1),   0x6498(r31)

        mMugShotComponent.Construct(macMugShotComponentName, mpStateInterface, 0);
        mMugShotComponent.Prepare(macMugShotComponentName, lFile, 0);

        // X360 @0x824794BC..0x82479524: the three gamertag handle words are cleared, then
        // AttachToTextFieldComponent resolves "MugShot_mc"/"Gamertag_mc" -> "Gamertag_txt"
        // and its three words are copied back over them. ("Gamertag_txt" is a bare literal:
        // KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME is the 12-byte "Gamertag_mc".)
        mMugshotOpponentGamertag.SetInvalid();
        {
            mMugshotOpponentGamertag = AttachToTextFieldComponent(
                "Gamertag_txt", KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME,
                macMugShotComponentName, lFile);
        }

        mMugshotDIARRHiderComponent.Construct(macMugshotDIARRHiderComponentName,
                                              mpStateInterface, 0);
        mMugshotDIARRHiderComponent.Prepare(macMugshotDIARRHiderComponentName, lFile, 0);

        mShowtimeBounceBoostButton.Construct(KAC_BOUNCE_BOOST_NAME, mpStateInterface, 0);
        mShowtimeBounceBoostButton.Prepare(KAC_BOUNCE_BOOST_NAME, lFile);

        mIdentAnimator.Construct(KAC_IDENT_ANIMATOR_NAME, mpStateInterface, 0);
        mIdentAnimator.Prepare(KAC_IDENT_ANIMATOR_NAME, lFile, 0);

        mfBlackBarsCurrentValue = 0.0f;   // stfs f31(=0.0f), 0x6578(r31)

        mRoadRuleShotComponent.RoadRuleShotComponent::Construct(KPC_ROAD_RULE_SHOT_COMPONENT_NAME, mpStateInterface, 0);
        mRoadRuleShotComponent.Prepare(KPC_ROAD_RULE_SHOT_COMPONENT_NAME, lFile);

        // Unconditional on the console: Construct, then the virtual Prepare (no parent).
        mOnlineTimeoutTimer.Construct(KAC_ONLINE_TIMEOUT_TIMER_NAME, mpStateInterface, 0);
        mOnlineTimeoutTimer.Prepare(KAC_ONLINE_TIMEOUT_TIMER_NAME, lFile, 0);

        // The 4th argument is -1 -- the compass's parent apt layer.
        mCompass.Construct(KAC_COMPASS_COMPONENT_NAME, mpStateInterface, 0, -1);
        mCompass.Prepare(KAC_COMPASS_COMPONENT_NAME, lFile);

        mChallengeComponent.Construct(KAC_CHALLENGE_COMPONENT_NAME, mpStateInterface, 0);
        mChallengeSelectorComponent.Construct(KAC_CHALLENGE_SELECTOR_COMPONENT_NAME,
                                              mpStateInterface, 0);
        mChallengeOnComponent.Construct(KAC_CHALLENGE_ON_COMPONENT_NAME, mpStateInterface, 0);
        mChallengeOnComponent.Prepare(KAC_CHALLENGE_ON_COMPONENT_NAME, lFile, 0);

        mbChallengeOnShowing = false;   // stb r30(=0), 0x7908(r31)
        {
            GuiEventFreeburnChallengeRequestEveryPlayerStatus lRequestCompletionStatus;
            mpStateInterface->OutputGuiEvent(lRequestCompletionStatus);
        }

        mbInRaceHud = true;             // stb 1, 0x144(r31)
        {
            GuiSetEasyDriveNotAllowedEvent lAllow;
            lAllow.mbAllowed = true;
            mpStateInterface->OutputGuiEvent(lAllow);
        }
    }

    // =======================================================================
    //  OnLeave  @ 0x82479770
    // =======================================================================
    // Park the phase machine in IDLE first, close the friends list, finish any pre-event
    // overlay handshake, unregister the 76 events, hide the persistent HUD clip, run the
    // transition/district-marker "transout" set, then post the teardown record chain
    // (PlayAptMovie("",1) -> the 24-byte id-213 hide -> 214 -> 94 -> 536) and clear the
    // expected-apt-component list.
    void RaceMainHudState::OnLeave()
    {
        const bool lbFriendsList = mbFriendsList;   // lbz 0x15A BEFORE the state store
        meInternalState = E_RACEINTERNALSTATE_IDLE;

        if (lbFriendsList)
        {
            // The two inline accessors carry their asserts (CgsGuiStateInterface.h:344,
            // CgsGuiShared.h:201; ARTIST 0x824797AC / 0x824797DC).
            if (mpStateInterface->GetAccessPointers()->GetGuiCache()->IsFriendsListOpen())   // `ori r10,r10,0xB86C ; lbzx`
            {
                mFriendsList.Close();
            }
        }

        if (mbPreEventOverlay && mbOverlayInProgress)
        {
            const s32 leMode = meModeOverlayDisplayed;
            mbOverlayInProgress = false;
            CGS_ASSERT_AT(KAPC_PRE_EVENT_OVERLAYS[leMode] != 0,
                       "KAPC_PRE_EVENT_OVERLAYS[meModeOverlayDisplayed]", CGS_ARTIST_FILE, 1668);   // cpp:1668 (non-gating)

            // The record is { 8, 188, 16, <pad>, id } posted on the gui-out channel at
            // 24 bytes; Construct compresses the name into the id word.
            GuiOverlayWaitFinishRequest lWaitFinishRequest;   // DWARF cpp:1651
            lWaitFinishRequest.Construct(KAPC_PRE_EVENT_OVERLAYS[meModeOverlayDisplayed]);
            mpStateInterface->OutputGuiEvent(lWaitFinishRequest);
        }

        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        mMainHUDMovieclip.SetVisible(false);

        mGeneralTransitionComponentFlapt.Run("transout");
        mDistrictMarker.TransOut();
        mEventInfoComponent.ResetTimeline();

        mCompass.SetVisibility(false, false);
        mbBounceBoostPromptVisible = false;   // stb r27(=0), 0x653C(r31)
        // The empty-string clear (unk_820046A7 == ""); 15 == the "no button" glyph id on
        // both flanks, remap off.
        mShowtimeBounceBoostButton.SetItem(
            "",
            static_cast<FlaptButtonIconComponent::EPadButton>(15),
            static_cast<FlaptButtonIconComponent::EPadButton>(15),
            false);

        // Unmount the HUD apt movie at level 1 (name "", level 1). The X360 stack-builds
        // GuiEventPlayAptMovie by hand -- `stw r30(=&"")` at +0x0C then `stw r29(=1)` at
        // +0x10 -- i.e. name then level, exactly what PlayAptMovie writes. (Hex-Rays prints
        // the pair swapped; the asm at 0x824799A8/0x824799B8 is unambiguous.) Posted through
        // the interface so the 8-byte host name pointer is not truncated.
        mpStateInterface->PlayAptMovie("", 1);

        // The 24-byte id-213 hide, then the same 12-byte payload handed to the component.
        {
            GuiEventShowHideSatNav lShowHideSatNav;   // DWARF OnLeave local
            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
            mpStateInterface->OutputViewState(lShowHideSatNav);
            if (mbSatNav)
            {
                mSatNavComponent.RecvEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lShowHideSatNav), 213);
                mSatNavComponent.Destruct();
            }
        }

        {
            GuiEventShowHideBoostBar lShowHideBoostBar;
            lShowHideBoostBar.mbShow = false;
            mpStateInterface->OutputViewState(lShowHideBoostBar);
        }
        GuiEventFriendListShowing lFriendListShowing;   // DWARF cpp:1732
        lFriendListShowing.mbNowShowing = false;
        mpStateInterface->OutputGuiEvent(lFriendListShowing);
        {
            GuiEventTickerClearMessages lClearTicker;   // DWARF cpp:1736
            lClearTicker.mbForceFadeOut = false;
            lClearTicker.mbDeleteChallengeMessages = true;
            mpStateInterface->OutputGuiEvent(lClearTicker);
        }

        if (mbRoadRuleComponent)
        {
            mRoadRuleComponent.EndTimers();   // lbz 0x15C @0x82479AF4 -- see the header FLAG
        }

        if (mpCache != 0)
        {
            mpCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
        }
        for (u32 lu = 0; lu < KU_MAX_INIT_COMPONENTS_NUM; ++lu)
        {
            mauExpectedComponentIds[lu] = 0;
        }
        muNumExpectedComponents = 0;
        mbInRaceHud             = false;
    }

    // =======================================================================
    //  SetExpectedAptComponentList  @ 0x824749B0
    // =======================================================================
    // Clear the flow-1 watcher, wipe the 64-slot hash table, then install EXACTLY ONE
    // expected component: `addi r4, r31, 0x5E94` @0x824749F4 == this + 24212 ==
    // mGeneralTransitionComponentApt.macName (CgsGui::GuiComponent: vptr +0x00,
    // macName[128] +0x04, so the apt animator at +0x5E90 puts its name at +0x5E94), i.e.
    // the hash of "EventHud_Animator".
    //
    // THIS IS THE ONE BEHAVIOURAL DIFFERENCE FROM THE FBURN SIBLING, whose list is empty:
    // RACE_MAIN's WF_INIT phase blocks until the apt reports EventHud_Animator initialised.
    // If GuiCache::AreAllAptComponentsInitialised(E_GUIFLOW_HUD) never clears with a
    // one-entry list, the HUD loads and never reveals -- check that before blaming a
    // black screen on anything else.
    void RaceMainHudState::SetExpectedAptComponentList()
    {
        mpCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);

        for (u32 lu = 0; lu < KU_MAX_INIT_COMPONENTS_NUM; ++lu)
        {
            mauExpectedComponentIds[lu] = 0;
        }
        muNumExpectedComponents = 0;

        SetExpectedComponent(mGeneralTransitionComponentApt.GetName());

        CGS_ASSERT_AT(muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM,
            "muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM",
                CGS_ARTIST_FILE, 3527 /* ARTIST 0x82474A18 */);   // cpp:3527


        mpCache->SetExpectedAptComponentList(E_GUIFLOW_HUD, mauExpectedComponentIds,
                                             muNumExpectedComponents);
    }

    // =======================================================================
    //  UpdateSetupState  @ 0x82479B48
    // =======================================================================
    // Drain the in-queue for the cache hand-off (event 64) and idle in SETUP until it
    // arrives; then drive the whole 25-flag block from the game mode, apply the debug
    // override, and push the per-flag setup (sat-nav, hud messages, position table, road
    // rules, the pre-event overlay and the road-rule-shot panel).
    bool RaceMainHudState::UpdateSetupState()
    {
        CGS_ASSERT_AT(mpCache == 0, "mpCache == NULL", CGS_ARTIST_FILE, 1886);   // cpp:1886 (non-gating)

        // DWARF lpEvent / liEventSize / liEventId: plain locals, the queue read through mpInGuiEventQueue at every use.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventId == 64)
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);   // DWARF lpCacheEvent
                CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
    "Invalid cache in RaceMainHudState::UpdateSetupState", CGS_ARTIST_FILE, 1897);   // cpp:1897
                mpCache = lpCacheEvent->mpCachePointer;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        if (mpCache == 0)
            return false;   // RACE_MAIN idles in SETUP until the cache event arrives

        // DWARF cpp:1901.
        BrnGameState::GameStateModuleIO::EGameModeType leGameModeType =
            static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpCache->GetGameMode());   // cache +0x9E58

        // Every arm writes the whole flag block, in one order (PS3 lines 1949..2440: 31 lines per arm, the stores
        // in the same sequence); ARTIST's compiler merges the arms' common tails (0x82479CE4..0x82479F98).
        // The arms stand in the PS3 line table's order; the console's freeburn arm follows the lobby arm, where
        // its block is (0x82479EB4).
        switch (leGameModeType)
        {
        default:
            CGS_FAIL_STREAM_AT("Invalid game mode ( " << leGameModeType << " ) for this state - should be an on or offline race \n",
                CGS_ARTIST_FILE, 1925);
            // fall through
        case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = false;
            mbSatNav                       = false;
            mbSatNavStatic                 = false;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = false;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = true;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = false;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = false;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = true;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_FACE_OFF:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_BURNING_ROUTE:
        case BrnGameState::GameStateModuleIO::E_MODE_ELIMINATOR:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = false;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_TRAFFIC_ATTACK:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = true;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = true;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = false;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = false;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_PURSUIT:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = false;
            mbFriendsList                  = true;
            mbAboveCarIcons                = false;
            mbOnlineTimeoutTimer           = false;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = false;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = true;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = false;
            mbPreRaceCountdownRenders      = false;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = true;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = true;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = true;
            mbFreeburnChallengeOnComponent = true;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = false;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = false;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = false;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = false;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            mbHudMessages                  = true;
            mbBoostBar                     = true;
            mbBoostMessages                = true;
            mbPreRaceCountdown             = true;
            mbPreRaceCountdownRenders      = true;
            mbEventInfo                    = true;
            mbDistrictMarker               = true;
            mbSatNav                       = true;
            mbSatNavStatic                 = true;
            mbPlayerPositionTable          = true;
            mbFriendsList                  = true;
            mbAboveCarIcons                = true;
            mbOnlineTimeoutTimer           = true;
            mbRoadRuleComponent            = true;
            mbPreEventOverlay              = false;
            mbMugShotComponent             = true;
            mbPaybackComponent             = true;
            mbB5Ident                      = true;
            mbShowTimeBar                  = false;
            mbBurnoutSkillz                = false;
            mbCompass                      = false;
            mbFreeburnChallengeButtonStart = false;
            mbFreeburnChallengeSelector    = false;
            mbFreeburnChallengeTicker      = false;
            mbFreeburnChallengeOnComponent = false;
            break;
        }

        // The ForceReenter debug override (byte_82FB3C94 / off_82FB3C98). The index order is
        // the console's, not the member order; indices 0 and 18 are unused.
        if (msbDEBUG_OverrideNormalCptStates)
        {
            mbHudMessages                  = mspbDEBUG_ComponentEnabledStates[1];
            mbBoostBar                     = mspbDEBUG_ComponentEnabledStates[2];
            mbBoostMessages                = mspbDEBUG_ComponentEnabledStates[3];
            mbPreRaceCountdown             = mspbDEBUG_ComponentEnabledStates[4];
            mbPreRaceCountdownRenders      = mspbDEBUG_ComponentEnabledStates[5];
            mbEventInfo                    = mspbDEBUG_ComponentEnabledStates[6];
            mbDistrictMarker               = mspbDEBUG_ComponentEnabledStates[7];
            mbSatNav                       = mspbDEBUG_ComponentEnabledStates[8];
            mbSatNavStatic                 = mspbDEBUG_ComponentEnabledStates[9];
            mbPlayerPositionTable          = mspbDEBUG_ComponentEnabledStates[10];
            mbFriendsList                  = mspbDEBUG_ComponentEnabledStates[11];
            mbAboveCarIcons                = mspbDEBUG_ComponentEnabledStates[12];
            mbOnlineTimeoutTimer           = mspbDEBUG_ComponentEnabledStates[13];
            mbRoadRuleComponent            = mspbDEBUG_ComponentEnabledStates[14];
            mbPreEventOverlay              = mspbDEBUG_ComponentEnabledStates[15];
            mbMugShotComponent             = mspbDEBUG_ComponentEnabledStates[16];
            mbPaybackComponent             = mspbDEBUG_ComponentEnabledStates[17];
            mbShowTimeBar                  = mspbDEBUG_ComponentEnabledStates[19];
            mbCompass                      = mspbDEBUG_ComponentEnabledStates[20];
        }

        if (!mbSatNav)
            mbSatNavStatic = false;
        if (!mbPreRaceCountdown)
            mbPreRaceCountdownRenders = false;

        // Both arms post the same record (E_MAPTYPE_GPS, hidden, no fade); the sat-nav arm also binds the
        // component and hands it the record.
        if (mbSatNav)
        {
            mSatNavComponent.SetEventType(
                static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpCache->GetGameMode()));
            mSatNavComponent.SetCachePointer(mpCache);

            GuiEventShowHideSatNav lShowHideSatNav;   // DWARF cpp:2517
            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
            mpStateInterface->OutputViewState(lShowHideSatNav);
            mSatNavComponent.RecvEvent(
                reinterpret_cast<const CgsModule::Event*>(&lShowHideSatNav), 213);

            mpCache->GetMapIconManager()->SetIconFilter(MapIconManager::E_ICONFILTER_ALL);   // 0x8247A12C..0x8247A13C
        }
        else
        {
            GuiEventShowHideSatNav lShowHideSatNav;   // DWARF cpp:2530
            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
            mpStateInterface->OutputViewState(lShowHideSatNav);
        }

        if (mbHudMessages)
        {
            mHudMessageComponent.SetController(mpCache->GetHudMessageController());
            mHudMessageComponent.SetDirector(mpCache->GetHudMessageDirector());
            mHudMessageComponent.SetGameMode(leGameModeType);
        }

        {
            GuiEventShowHideBoostBar lShowHideBoostBar;
            lShowHideBoostBar.mbShow = false;
            mpStateInterface->OutputViewState(lShowHideBoostBar);
        }
        if (mbPlayerPositionTable)
        {
            mPlayerPositionTable.SetCache(mpCache);
        }
        {
            GuiEventShowHideAboveCar lShowHideAboveCar;
            lShowHideAboveCar.mbShow = false;
            mpStateInterface->OutputViewState(lShowHideAboveCar);
        }

        if (mbRoadRuleComponent)
        {
            mRoadRuleComponent.SetCachePointer(mpCache);
            mRoadRuleComponent.InitialiseMode();
        }

        // The pre-event overlay arm. Retail-dead (LABEL_33 always clears the flag);
        // transcribed for the override path. Gate byte = cache +0xA014, named 2026-08-27.
        if (mbPreEventOverlay && mpCache->IsEventPreparedForModeStart())
        {
            // DWARF cpp:2641 / :2649.
            BrnWorld::EDistrict leDistrict = static_cast<BrnWorld::EDistrict>(mpCache->GetEventDestinationDistrict());
            CGS_ASSERT_AT(KAPC_PRE_EVENT_OVERLAYS[leGameModeType] != 0,
                       "KAPC_PRE_EVENT_OVERLAYS[leGameModeType]", CGS_ARTIST_FILE, 2615);

            GuiOverlayRequest lOverlayRequest;
            lOverlayRequest.Construct(KAPC_PRE_EVENT_OVERLAYS[leGameModeType]);
            // ARTIST adds the same district parameter twice (0x8247A2CC / 0x8247A2DC).
            lOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, KAPC_DISTRICT_OVERLAY_MESSAGE_IDS[leDistrict]);
            lOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, KAPC_DISTRICT_OVERLAY_MESSAGE_IDS[leDistrict]);
            mpStateInterface->OutputGuiEvent(lOverlayRequest);

            mbOverlayInProgress    = true;
            mfOverlayRemovalTime   = mpCache->GetTime() + 2.0f;   // flt_8205AE74 == 2.0f
            meModeOverlayDisplayed = leGameModeType;
        }

        // The road-rule-shot panel. Gated on a CACHE byte (+0xAC59), NOT on a component
        // flag -- which is why RoadRuleShotComponent cannot be flag-deferred at the mount.
        if (mpCache->mbRoadRuleShotActive)
        {
            // DWARF cpp:2667; GetOnlinePlayerInfo's scan is inlined (0x8247A324..0x8247A374).
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
                mpCache->GetOnlinePlayerInfo(static_cast< ::EActiveRaceCarIndex>(mpCache->GetRoadRuleShotOpponentARCI()));
            CGS_ASSERT_AT(lpOpponentStatusData != 0, "lpOpponentStatusData != NULL", CGS_ARTIST_FILE, 2636);

            mRoadRuleShotComponent.SetupComponent(
                RoadRuleShotComponent::E_PLAYER_STATE_RACING,
                mpCache->mbRoadRuleShotLocalPlayerNewRuler,
                lpOpponentStatusData->mPlayerName.GetPlayerName(), mpCache->mRoadRuleShotRoadId,
                mpCache->mbIsRoadRuleShotTime);
            if (mpCache->mbRoadRuleShotTaken)
                mRoadRuleShotComponent.Snap(true);
            else
                mRoadRuleShotComponent.Show(true);

        }

        return true;
    }
}

// ============================================================================
// FOLDED FROM BrnRaceMainHudState_wS2.cpp (wave S2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ===================================================================================
// wave-S2 partfile 01 of BrnRaceMainHudState.cpp -- the RACE_MAIN phase machine
//
//   BrnGui::RaceMainHudState::Update          @0x82481898 (cpp:1855)
//   BrnGui::RaceMainHudState::UpdateLoading   @0x8247A410
//   BrnGui::RaceMainHudState::UpdateWFInit    @0x82480200 (cpp:2819)
//   BrnGui::RaceMainHudState::UpdatePermenant @0x824806E8 (cpp:3620 / 3702 / 3737)
//   BrnGui::RaceMainHudState::RevealHud       @0x8247A4E0
//
// Every one of the five was re-verified against
// .ida-exports/BURNOUT_X360_ARTIST.XEX/0x<ADDR>.json -- the `name` field of each JSON
// matches the symbol claimed above -- and every body below is transcribed from the raw
// DISASSEMBLY, arbitrated over Hex-Rays wherever the two disagree (they disagree three
// times; each is called out at its site).
//
// The sibling BrnRaceMainHudState.cpp keeps the class's other bodies (OnEnter, OnLeave,
// UpdateSetupState, UpdateRunning, SetExpectedComponent/SetExpectedAptComponentList,
// SetupEventInfo, the countdown pair, the freeburn tickers) and the static .rdata
// resource table. Nothing in this partfile redeclares any of that; the shared class
// definition is GameSource/Gui/Flow/HUD/States/BrnRaceMainHudState.h.
//
// WHAT THIS PARTFILE IS FOR. RACE_MAIN's phase machine is NOT a copy of the freeburn
// one. Three differences are load-bearing and each is preserved verbatim:
//   1. Update CASCADES. FBurnMainHudState::Update advances at most one phase per frame
//      (BrnFBurnMainHudState.cpp:542). RACE_MAIN's switch FALLS THROUGH -- SETUPSTATE ->
//      LOADING -> WF_INIT -> RUNNING can all execute in a single frame (the console's own
//      `goto LABEL_3/4/5` chain @0x824818EC..0x8248194C). Copying the freeburn shape here
//      would change the reveal timing by up to three frames.
//   2. UpdatePermenant is GATED (`if (meInternalState != IDLE)`, @0x824819E8); the
//      freeburn state calls its own unconditionally.
//   3. UpdateWFInit blocks on a NON-EMPTY expected-apt-component list. RACE_MAIN's
//      SetExpectedAptComponentList installs exactly one hash -- "EventHud_Animator" --
//      where the freeburn state installs an empty list, so AreAllAptComponentsInitialised
//      here is a real handshake, not a formality. If the apt side never reports that
//      component the HUD loads and never reveals; that is what the [hud-reveal] diagnostic
//      below exists to distinguish from a black screen.
// ===================================================================================

namespace BrnGui
{
    namespace
    {

        // The 24-byte road-rule bring-up record { 8, 327, 16 } + a zeroed 8-byte tail.
        // X360 @0x82480460..0x82480490: `li r11,8 -> var_70`, `li r11,0x147 -> var_6C`,
        // `li r11,0x10 -> var_68`, `std r23(==0) -> var_60`, size 0x18, channel 0x28.
        // var_64 (record +12) is the wrapper's alignment gap, never written; the payload is
        // GuiEventRoadRuleDataRequest's 8-aligned CgsID (DWARF BrnGuiEventTypeDefs.h:1291
        // mRoadId), the `std r23` zero at record +16 -- as in BrnFBurnMainHudState.cpp.
        struct GuiEvent327 : public CgsGui::GuiEvent<327>
        {
            CgsID mRoadId;
            GuiEvent327() : mRoadId(0) {}
        };

        // (2026-08-27 verify round: the TU-local KAPC_PRE_EVENT_OVERLAYS[18] copy that stood
        // here is DELETED -- it was DEAD by name lookup: inside a RaceMainHudState member,
        // the unqualified name binds the CLASS STATIC declared in BrnRaceMainHudState.h:257
        // and defined in BrnRaceMainHudState.cpp:~340, so an edit here would silently have
        // had no effect. One definition now, the class-static one; both copies held the same
        // image-verified data @0x82F261E0.)

        // The freeburn-challenge selector actions UpdatePermenant's case-573 arm switches on
        // (`lwz r11, 8(r28)`, switch 4 cases @0x824808A0). Only action 2 does anything here.
        const s32 KI_SELECTOR_ACTION_START_TICKER = 2;
    }

    // =======================================================================
    //  Update  @ 0x82481898
    // =======================================================================
    // The cascading phase machine, bracketed by the "HUD state Update" CPU monitor.
    //
    // dword_82F27640 is GuiPerfmons::miHudStateUpdate, not a bare global: GuiPerfmons::
    // Initialise @0x824EF050 stores AddMonitor's handle to 0x82F2763C right after loading
    // "        Gui - HudFlow Update" (@0x824EF19C/0x824EF1C4) and to 0x82F27640 right after
    // loading "          HUD state Update" (@0x824EF1CC/0x824EF1F0) -- so +0x82F27640 is the
    // second of that pair. BrnGuiPerfmons.cpp:90 registers the same monitor.
    //
    // ⭐ THE FALLTHROUGH IS THE POINT. Each case re-stores its own enum value FIRST and then
    // falls into the next case on a true return, so one Update() call can walk the whole
    // ladder. Written as C++ fallthrough because that is literally the console's control
    // flow (`beq loc_824819E4` on false, straight-line otherwise); an if/else chain would
    // read the same but hide why the re-stores exist -- they are what lands the new phase.
    void RaceMainHudState::Update()
    {
        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miHudStateUpdate);

        switch (meInternalState)
        {
        case E_RACEINTERNALSTATE_SETUPSTATE:
            meInternalState = E_RACEINTERNALSTATE_SETUPSTATE;   // @0x824818EC/F4
            if (!UpdateSetupState())
                break;
            // fall through -- @0x82481904 `beq` only on false
        case E_RACEINTERNALSTATE_LOADING:
            meInternalState = E_RACEINTERNALSTATE_LOADING;      // @0x82481908/10
            if (!UpdateLoading())
                break;
            // fall through -- @0x82481920
        case E_RACEINTERNALSTATE_WF_INIT:
            meInternalState = E_RACEINTERNALSTATE_WF_INIT;      // @0x82481924/2C
            if (!UpdateWFInit())
                break;
            // fall through -- @0x8248193C
        case E_RACEINTERNALSTATE_RUNNING:
            meInternalState = E_RACEINTERNALSTATE_RUNNING;      // @0x82481940/48
            UpdateRunning();
            break;
        case E_RACEINTERNALSTATE_IDLE:
            meInternalState = E_RACEINTERNALSTATE_IDLE;         // @0x82481954/58
            break;
        default:
            {
                // The streamed assert @0x82481960..0x824819E0: the message text, then the
                // offending enum value, then FireAssert at cpp:1855 (`li r5, 0x73F`).
                CGS_FAIL_STREAM_AT("Should never call update in the following state" << static_cast<s32>(meInternalState), CGS_ARTIST_FILE, 1855);
            }
            break;
        }

        // GATED, unlike the freeburn state's unconditional call (@0x824819E4..0x824819F4).
        if (meInternalState != E_RACEINTERNALSTATE_IDLE)
            UpdatePermenant();

        // The pumps read without consuming; the state clears its in-queue at frame end
        // (`lwz r3, 0x18(r29)` == mpInGuiEventQueue, @0x824819F8).
        // ARTIST 0x824819F8..0x824819FC reads the pointer and calls Clear with no null test.
        mpInGuiEventQueue->Clear();

        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miHudStateUpdate);
    }

    // =======================================================================
    //  UpdateLoading  @ 0x8247A410
    // =======================================================================
    // Four statements, and the console asserts NOTHING here (unlike the freeburn twin at
    // BrnFBurnMainHudState.cpp:674, which does assert its cache) -- UpdateSetupState has
    // already refused to advance until mpCache is non-null, so this phase cannot run without
    // one. Kept assert-free to match.
    bool RaceMainHudState::UpdateLoading()
    {
        // @0x8247A424..0x8247A440: r4 = &maResourcesToLoad (unk_82F25F88),
        // r5 = muNumResourcesToLoad (dword_82F25F84 == 21). Hex-Rays drops both operands and
        // prints a one-argument call; the asm is authoritative.
        bool lbReturnValue = false;

        if (mpCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            if (mbSatNav)
                mSatNavComponent.LoadResources();   // @0x8247A45C (this + 0x6A0)

            // Mount the HUD apt movie at level 1. The console builds the 20-byte { 8, 18, 12,
            // name, 1 } record by hand (@0x8247A464..0x8247A4B0, channel 0x29) with the name
            // taken from off_82F27BE0[0]; that pointer is verified as "B5RaceHud" both by IDA's
            // own operand comment here and by an image read of 0x82F27BE0. Posted through
            // StateInterface::PlayAptMovie rather than a hand-rolled record for the reason
            // BrnFBurnMainHudState.cpp:684 documents: the record's name field is an 8-byte
            // pointer on x64, so a hardcoded 20-byte post truncates the trailing level number.
            //
            // ⚠️ SEAM: the freeburn state mounts the SAME movie at the SAME level. The HUD flow
            // must have left FBURN_MAIN before RACE_MAIN gets here or the level-1 mount collides.
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_HUD_RACE], 1);

            SetExpectedAptComponentList();   // @0x8247A4B8 -- installs the "EventHud_Animator" hash
            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // =======================================================================
    //  UpdateWFInit  @ 0x82480200
    // =======================================================================
    // Locals follow DWARF's list (BrnRaceMainHudState.cpp:2736..:2889): lbReturnValue is the
    // `li r23,0` / `mr r30,r23` pair at 0x82480210 / 0x82480218, and the whole body sits inside
    // the first test (0x8248022C `beq` straight to the return at 0x824806D8).
    bool RaceMainHudState::UpdateWFInit()
    {
        bool lbReturnValue = false;

        // THE gate. One hash in the list ("EventHud_Animator"), so this really does wait.
        if (mpCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
        {
            if (mbPaybackComponent)
                mPaybackComponent.Initialize(mpCache);                       // @0x82480244

            // The sat-nav animator is parked visible/invisible UNCONDITIONALLY -- the flag only
            // picks which label, it does not gate the call (@0x82480248..0x8248027C).
            // AnimationComponent::Run is header-inline (BrnAnimationComponent.h:64, DWARF's call list).
            if (mbSatNav)
                mSatNavAnimationComponent.Run("visible");
            else
                mSatNavAnimationComponent.Run("invisible");

            if (mbPlayerPositionTable)
                mPlayerPositionTable.SetupGameMode();                        // @0x82480290

            if (mbOnlineTimeoutTimer && mpCache->IsOnlineTimeoutPending())   // @0x824802A8 (+0x13B5C)
                mOnlineTimeoutTimer.Show();

            if (mbFreeburnChallengeButtonStart)
            {
                // @0x824802D0..0x82480320. Hex-Rays renders GetFreeburnChallengeManager with no
                // `this`; the asm passes mpCache in r3. The three reads off the returned manager
                // are `lwz r10, 4(r3)` (meInternalState, tested against the {2,3,4} set) and
                // `lbz r11, 0x18(r3)` (mbIsLocalHost, tested == 1, 0x82480314). The START button
                // shows only when the manager is active (tested == 1, 0x82480300), NOT already
                // running, and this machine is the host.
                const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();
                if (lpChallengeManager->IsActive() == true && !lpChallengeManager->IsRunning()
                    && lpChallengeManager->IsLocalHost() == true)
                    mChallengeComponent.Show();
            }

            if (mbFreeburnChallengeSelector)
            {
                // @0x82480338 `stw r3, 0x78FC(r31)` -- +0x78FC is mChallengeSelectorComponent
                // (+0x67A0) + 0x115C, i.e. ChallengeSelector::mpChallengeList. The console
                // inlined SetChallengeList; restored here as the real call.
                mChallengeSelectorComponent.SetChallengeList(mpCache->GetFreeburnChallengeList());
            }

            if (mbFreeburnChallengeTicker)
            {
                // @0x8248034C..0x82480398 -- same manager state word, three-way (IsActive tested
                // == 1 at 0x82480378).
                const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();
                if (lpChallengeManager->IsActive() == true)
                    StartFreeburnChallengeTicker();
                else if (lpChallengeManager->IsNotActive())
                    StartFreeburnChallengeNotActiveTicker();
            }

            if (mbEventInfo)
                SetupEventInfo();                                            // @0x824803AC

            // ---- THE REVEAL LADDER (@0x824803B0..0x82480448) --------------------------------
            // mpCache+0xA014 == mbEventPreparedForModeStart, read as a byte through the
            // materialised offset pair `ori r26, r10, 0xA014 ; lbzx r10, r11, r26`. The three arms
            // reach one shared RevealHud call (0x82480444) with r4 set by each arm (`li r4,1`
            // 0x82480440 for the first and third, `li r4,0` 0x8248042C for the second).
            if (!mpCache->IsEventPreparedForModeStart())
            {
                // Not in an event: the countdown is over before it started.
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_DONE;   // @0x824803D0
                if (mbPreRaceCountdownRenders)
                    mEventCountdownIcon.SetState("invisible");                 // vslot +0xC @0x824803E8
                RevealHud(true);
            }
            else if (!mbPreRaceCountdown)
            {
                // In an event with no countdown widget: tell the view the countdown is finished
                // ({ 1, 236, 12 }, 16 bytes, channel 0x28 @0x82480404..0x82480428) and transition
                // the HUD in rather than snapping it on.
                //
                // FLAG (console-uninitialised byte): the console writes only the three header
                // words of that record -- its flag byte at +12 is left holding whatever the frame
                // had. Sent as 0 here; the record's consumer reads the id, not the flag.
                GuiEventStarted lEventStarted;   // DWARF cpp:2823
                mpStateInterface->OutputGuiEvent(lEventStarted);
                RevealHud(false);
            }
            else if (mpCache->IsOnlineStartInProgress())                       // @0x82480434 (+0x4B4C)
            {
                RevealHud(true);
            }
            // else: in an event, countdown armed, offline start -- NO reveal here. The HUD waits
            // for UpdateEventCountdown's "GO" arm to call RevealHud(false).

            if (mbRoadRuleComponent)
            {
                // The road-rule bring-up post, then the show-time latch, then the replay of any
                // rule the cache already has live (@0x82480460..0x82480518).
                GuiEvent327 lRRRequest;   // DWARF cpp:2840 GuiEventRoadRuleDataRequest (record { 8, 327, 16 })
                mpStateInterface->OutputGuiEvent(lRRRequest);

                // @0x82480494..0x824804B4: `stb r11, 0x646C(r31)` -- +0x646C is
                // mRoadRuleComponent (+0x5F60) + 0x50C == RoadRuleComponent::mbInShowTime, with
                // r11 == 1 only for game modes 2 (offline showtime) and 16 (online showtime).
                // The console inlined SetIfInShowTime; restored here as the real call. DWARF's call list names
                // GameStateModuleIO::IsShowtimeGameMode (modes 2 and 16) and lists no mode local.
                mRoadRuleComponent.SetIfInShowTime(
                    BrnGameState::GameStateModuleIO::IsShowtimeGameMode(mpCache->GetGameMode()));

                // The replay sweep (DWARF cpp:2845 leScoreType, `BrnStreetData::operator++`). The
                // console runs it as a do/while with the bound assert INSIDE the loop and the
                // `< 2` re-test after it (@0x824804CC..0x82480518): the assert is the inlined
                // operator++(ScoreType&, int) of BrnChallengeData.h:56 (ARTIST 0x8230EBB8).
                for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                     leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT;
                     leScoreType++)
                {
                    if (mpCache->IsRoadRuleActive(leScoreType) == true)        // 0x824804DC
                    {
                        mRoadRuleComponent.HandleRoadRuleBegin(leScoreType);
                    }
                }
            }

            // @0x8248051C..0x8248054C: assert the cache, then store the gameplay-HUD gate byte
            // through it REGARDLESS (the assert is non-gating on console).
            CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 2819);                               // cpp:2819
            mpCache->SetHudMessagingActive(true);                               // stb 1 @cache+0x407C

            // @0x82480550..0x82480590: in an event (byte == 1) AND mode 4 (E_MODE_PURSUIT) ->
            // post { 1, 433, 12 } on channel 0x28. Same console-uninitialised flag byte as the
            // 236 post above.
            if (mpCache->IsEventPreparedForModeStart() == true && mpCache->GetGameMode() == 4)
            {
                GuiEventStartPursuitEvent lPursuitIntroMessage;   // DWARF cpp:2863
                mpStateInterface->OutputGuiEvent(lPursuitIntroMessage);
            }

            if (mbFriendsList)
            {
                mFriendsList.SetGuiCachePointer(mpCache);                      // @0x824805AC
                if (mpCache->IsFriendsListChangePending() == true)                     // @0x824805BC (+0xB86D, == 1)
                    mFriendsListChangeIcon.ShowNow();
                mFriendsList.AttemptStateRestore();                            // @0x824805D4
            }

            if (mbDistrictMarker)
            {
                // @0x824805E4..0x824805EC: `lbz r11, 0x4B4C(cache) ; stb r11, 0x1062(r31)` --
                // +0x1062 is mDistrictMarker (+0xFFC) + 0x66 == DistrictMarkerComponent::mbOnline.
                // The console inlined SetOnline; restored here as the real call.
                mDistrictMarker.SetOnline(mpCache->IsOnlineStartInProgress());
            }

            if (mbPaybackComponent)
            {
                // @0x824805FC..0x82480620. Gate byte first, then the two argument words; a type
                // word of 3 is skipped outright (that arm never calls).
                // DWARF cpp:2888 / :2889: the victim index and the payback type, in that declaration order.
                ::EActiveRaceCarIndex leVictimIndex;
                BrnNetwork::EPaybackType lePaybackType = mpCache->GetAvailablePayback(leVictimIndex);
                if (lePaybackType != BrnNetwork::E_PAYBACK_TYPE_COUNT)
                    mPaybackComponent.ShowAvailableInstantly(lePaybackType, leVictimIndex);
            }

            // @0x82480624..0x82480640 -- clear the showtime bounce-boost prompt. unk_820046A7 is
            // the shared empty string (image read at 0x820046A7 == ""), and both glyph arguments
            // are 15 == FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE.
            mbBounceBoostPromptVisible = false;
            mShowtimeBounceBoostButton.SetItem("",
                                               FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                               FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                               false);

            if (mbCompass)
            {
                // @0x82480658..0x82480690. The "lpGuiCache" assert at BrnCompassComponent.h:208
                // belongs to the INLINED CompassComponent::SetGuiCachePointer, not to this
                // function -- its file/line argument names the compass header. Restored as the
                // real call (the assert travels with it).
                mCompass.SetGuiCachePointer(mpCache);
                mCompass.SetVisibility(true, false);
            }

            if (mbFreeburnChallengeSelector)
            {
                // @0x824806A0..0x824806C8. Same shape: the "lpGuiCache" assert at
                // BrnChallengeSelector.h:277 is the inlined ChallengeSelector::
                // SetGuiCachePointer's own, and +0x7900 is that component's mpGuiCache (+0x1160).
                mChallengeSelectorComponent.SetGuiCachePointer(mpCache);
            }

            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // =======================================================================
    //  RevealHud  @ 0x8247A4E0
    // =======================================================================
    // One-shot on mbHudVisible. The parameter is the DWARF's `lbReveal`, but every use is
    // "snap rather than transition", so it is spelled lbImmediate at the definition: it
    // picks "visible" over "transin" and nothing else.
    void RaceMainHudState::RevealHud(bool lbImmediate)
    {
        if (mbHudVisible)                                  // @0x8247A4F0 (+0x5F54)
            return;
        mbHudVisible = true;

        // THE ENGINE GATE -- the same cache word (+0x4B20) the freeburn state documents at
        // BrnFBurnMainHudState.cpp:735. 0 == E_ENGINE_OFF, 1 == E_ENGINE_ON. With the engine
        // off the whole compose block is skipped and the HUD stays on its invisible frame;
        // note that mbHudVisible has ALREADY been latched by then, so this state never
        // re-tries the compose. That is the console's behaviour, not an oversight to fix.
        if (mpCache->GetPlayerEngineState() == 1)
        {
            // BOTH halves of the "EventHud_Animator" pair: the apt view-state write the
            // movie's ActionScript polls, and the FLAPT goto-and-play.
            if (lbImmediate)
            {
                mGeneralTransitionComponentApt.AddOutputAptViewState(
                    "apt_Transition", "visible", false);                    // @0x8247A548
                mGeneralTransitionComponentFlapt.Run("visible");            // @0x8247A554
            }
            else
            {
                mGeneralTransitionComponentApt.AddOutputAptViewState(
                    "apt_Transition", "transin", false);
                mGeneralTransitionComponentFlapt.Run("transin");
            }

            if (mbBoostBar)
            {
                // @0x8247A564..0x8247A570 -- a single show byte, wrapped onto channel 41.
                GuiEventShowHideBoostBar lShowBoostBar;
                lShowBoostBar.mbShow = true;
                mpStateInterface->OutputViewState(lShowBoostBar);
            }

            if (mbSatNav)
            {
                // @0x8247A580..0x8247A5B8. The 12-byte payload is { 1, flt_82001CC0, 1 }:
                // map type 1 (E_MAPTYPE_GPS), fade time 0.0f -- flt_82001CC0 read out of the
                // image, NOT assumed -- and show 1. One record, three consumers: the view
                // channel, the internal-state mirror, and the component itself.
                GuiEventShowHideSatNav lShowSatNav;
                lShowSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                mpStateInterface->OutputViewState(lShowSatNav);
                mpStateInterface->OutputInternalState(lShowSatNav);
                mSatNavComponent.RecvEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lShowSatNav), 213);
            }
        }

        // OUTSIDE the engine gate (@0x8247A5BC) -- { 1, 215, 12, 1 }, 16 bytes, channel 0x29.
        // ⭐ [A3 SEAM] +0x15B. This is the ONE consumer of the flag the E1 header carried
        // twice (mbTemporaryReplayIndicator / mbAboveCarIcons at +0x15B/+0x15C, where the
        // console has exactly 25 flag bytes and OnEnter @0x82478EF8 zeroes only
        // +0x150..+0x168). Agent A3 owns that deletion; at the time this partfile was
        // written A3's in-flight edit had already dropped mbTemporaryReplayIndicator from the
        // constructor's initialiser list and kept mbAboveCarIcons, which is also what the s2
        // scout dossier concluded from the flag's mode profile (ON for showtime / road rage /
        // every online mode, OFF for race / face-off / pursuit / burning route / eliminator /
        // stunt attack / marked man / traffic attack). If A3 lands the other name instead,
        // this identifier is the single token that has to change.
        if (mbAboveCarIcons)
            {
                GuiEventShowHideAboveCar lShowHideAboveCar;
                lShowHideAboveCar.mbShow = true;
                mpStateInterface->OutputViewState(lShowHideAboveCar);
            }
    }

    // =======================================================================
    //  UpdatePermenant  @ 0x824806E8
    // =======================================================================
    // The SECOND pass over the same in-queue each frame (Update's own phase bodies made the
    // first). Runs in every phase except IDLE. The locals are DWARF's (_compile/BrnGuiHUDUnity.cpp, cpp:3577..:3762):
    // lpEvent / liEventSize / liEventId, then one typed pointer per arm: lpPlayerCrashingStateChangeEvent :3596,
    // lpHideHudMsg :3626 with lAudioTrigger :3630, lpChallengeEvent :3641, lpChallengeManager :3682, lpSelectEvent :3693
    // (and its streamed assert :3726), lClearTicker :3737 and lWaitFinishRequest :3762. The queue is read through
    // mpInGuiEventQueue at every use, with no null guard (ARTIST 0x82480700 calls GetFirstEvent straight away).
    void RaceMainHudState::UpdatePermenant()
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {

            case 21:
                ProcessAptEvents(lpEvent);                                  // @0x824807DC
                break;

            case 377:
            {
                // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                // itself (cpp:3596), and ARTIST reads its member straight from the cursor (0x824807F4 lwz).
                const GuiPlayerCrashingStateChangeEvent* lpPlayerCrashingStateChangeEvent =
                    reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);   // :3596
                // @0x824807F4 `lwz r11, 0(r28)`: START_CRASHED (0) or START_TAKEDOWN (2).
                if (lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED ||
                    lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN)
                {
                    if (mbFriendsList)
                        mFriendsList.SaveCurrentState();                    // @0x82480818
                    // @0x8248081C..0x82480898: switch on the game mode - 7, 11 cases; the
                    // jumptable's cases 0/5/7/10 (== modes 7, 12, 14, 17) take START_CSTNT,
                    // every other mode takes START_CRASH.
                    switch (mpCache->GetGameMode())
                    {
                    case 7:    // E_MODE_STUNT_ATTACK
                    case 12:
                    case 14:
                    case 17:
                        SendStateEvent("START_CSTNT");
                        break;
                    default:
                        SendStateEvent("START_CRASH");
                        break;
                    }
                }
                break;
            }

            case 148:
            {
                // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                // itself (cpp:3626), and ARTIST reads its member straight from the cursor (0x8248079C lbz).
                const GuiEventShowHideHud* lpHideHudMsg = reinterpret_cast<const GuiEventShowHideHud*>(lpEvent);   // :3626
                // @0x8248079C `lbz r11, 0(r28)` -- a BYTE test. A hide (0) audio-cues and then pauses;
                // anything else is ignored entirely.
                if (lpHideHudMsg->mbShow == false)
                {
                    // ARTIST 0x824807A8..0x824807C0: the audio cue {2, 0, -1} (no HUD message), then PAUSE.
                    GuiAudioEvent lAudioTrigger;   // :3630
                    lAudioTrigger.Construct(2, 0, -1);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                    SendStateEvent("PAUSE");
                }
                break;
            }

            case 291:
            case 320:
                SendStateEvent("PAUSE");                                    // @0x824807C4 (shared arm)
                break;

            case 574:
            {
                // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                // itself (cpp:3641), and ARTIST reads its member straight from the cursor (0x824809D4 lbz).
                const GuiChallengeStartEvent* lpChallengeEvent = reinterpret_cast<const GuiChallengeStartEvent*>(lpEvent);   // :3641
                CGS_ASSERT_AT(lpChallengeEvent != 0, "lpChallengeEvent", CGS_ARTIST_FILE, 3620);               // cpp:3620 (li r5, 0xE24)
                // @0x824809D4 `lbz r11, 8(r28)` -- the host flag; only a ZERO byte starts the ticker.
                if (lpChallengeEvent->mbIsLocalHost == false && mbFreeburnChallengeTicker)
                    StartFreeburnChallengeTicker();
                break;
            }

            case 576:
                if (mbFreeburnChallengeTicker)                              // @0x824809E0
                    StartFreeburnChallengeTicker();
                break;

            case 578:
                // @0x824809F8 builds the ticker-clear record { 0, 1 } at 0x50(r1) and shares the post
                // at 0x82480A84 with case 579's copy at 0x52(r1).
                if (mbFreeburnChallengeTicker)
                {
                    GuiEventTickerClearMessages lClearTicker;               // :3737
                    lClearTicker.mbForceFadeOut = false;
                    lClearTicker.mbDeleteChallengeMessages = true;
                    mpStateInterface->OutputGuiEvent(lClearTicker);
                }
                break;

            case 581:
                // @0x82480A18..0x82480A64 -- the manager's own state has to be active too.
                if (mbFreeburnChallengeTicker)
                {
                    const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();   // :3682
                    if (lpChallengeManager->IsActive() == true)
                        StartFreeburnChallengeTicker();
                }
                break;

            case 579:
                if (mbFreeburnChallengeTicker)                              // @0x82480A68
                {
                    GuiEventTickerClearMessages lClearTicker;
                    lClearTicker.mbForceFadeOut = false;
                    lClearTicker.mbDeleteChallengeMessages = true;
                    mpStateInterface->OutputGuiEvent(lClearTicker);
                }
                break;

            case 573:
            {
                // The queue hands the record out as a CgsModule::Event byte cursor; DWARF types the local as the record
                // itself (cpp:3693), and ARTIST reads its member straight from the cursor (0x8248089C lwz).
                const GuiChallengeSelectedEvent* lpSelectEvent = reinterpret_cast<const GuiChallengeSelectedEvent*>(lpEvent);   // :3693
                // @0x8248089C `lwz r11, 8(r28)` -- the selector action word, a 4-entry jump table: CHOSEN,
                // CANCELED and HIDDEN do nothing, SHOWN shares the 576 arm; anything else asserts with
                // the value streamed.
                switch (lpSelectEvent->meAction)
                {
                case GuiChallengeSelectedEvent::E_ACTION_CHOSEN:
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_CANCELED:
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_SHOWN:
                    if (mbFreeburnChallengeTicker)
                        StartFreeburnChallengeTicker();
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_HIDDEN:
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unknown freeburn challenge selector action " << lpSelectEvent->meAction, CGS_ARTIST_FILE, 3702);   // :3726, li r5,0xE76
                    break;
                }
                break;
            }

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // ---- the pre-event overlay expiry (@0x82480AAC..0x82480B30) ---------------------
        // Retail-dead as shipped: UpdateSetupState clears mbPreEventOverlay on EVERY mode
        // path, so this arm only runs under the debug component-override table. Transcribed
        // anyway -- it is the only recovered consumer of KAPC_PRE_EVENT_OVERLAYS.
        if (mbPreEventOverlay && mbOverlayInProgress
            && mpCache->GetTime() > mfOverlayRemovalTime)
        {
            mbOverlayInProgress = false;                                    // @0x82480AE0
            CGS_ASSERT_AT(KAPC_PRE_EVENT_OVERLAYS[meModeOverlayDisplayed] != 0,
                       "KAPC_PRE_EVENT_OVERLAYS[meModeOverlayDisplayed]", CGS_ARTIST_FILE, 3737);   // cpp:3737 (li r5, 0xE99)

            GuiOverlayWaitFinishRequest lWaitFinishRequest;                 // :3762
            lWaitFinishRequest.Construct(KAPC_PRE_EVENT_OVERLAYS[meModeOverlayDisplayed]);
            mpStateInterface->OutputGuiEvent(lWaitFinishRequest);
        }

        if (mbFriendsList)
        {
            // @0x82480B40..0x82480B70: the byte store at +0x25F1 is the header-inline
            // FriendsListComponent::SetCanSendInvites (DWARF BrnFriendsList.h:258), set for game modes 15 and 16 only.
            if (mpCache != 0)
                mFriendsList.SetCanSendInvites(mpCache->GetGameMode() == 15 || mpCache->GetGameMode() == 16);
            mFriendsList.UpdateAptVariables();                              // @0x82480B78
        }
    }
}

// ============================================================================
// FOLDED FROM BrnRaceMainHudState_wS3.cpp (wave S3) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// BrnRaceMainHudState_wS3.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX -- part-file 2 of the BrnRaceMainHudState TU.
// The sibling part-files are BrnRaceMainHudState.cpp (the .rdata resource table +
// SetExpectedComponent) and the other _wS* part-files of the same wave; NONE of the four
// bodies below is defined anywhere else.
//
//   BrnGui::RaceMainHudState::UpdateRunning            @ 0x8247E898  (781 pseudocode lines)
//   BrnGui::RaceMainHudState::SetupEventInfo           @ 0x82474A60
//   BrnGui::RaceMainHudState::UpdateEventCountdown     @ 0x8247A608
//   BrnGui::RaceMainHudState::ConcludeEventCountdown   @ 0x824748F0
//
// Every offset in the X360 pseudocode below was resolved against BrnRaceMainHudState.h's
// member map (a1+320 == mpCache, a1+368 == mEventInfoComponent, a1+4616 == mEventCountdownIcon,
// a1+4636 == meCurrentEventCountdownState, a1+4640 == mfEventCountdownTimer, ...). Access is
// BY NAME throughout.
//
// ⭐ THE FLAG-BLOCK SHIFT (s2 scout, 2026-08-26). The retail X360 object carries TWENTY-FIVE
// enable bytes at +0x150..+0x168, not the 26 the committed header spells: OnEnter @0x82478EF8
// emits exactly 25 consecutive `stb r30, 0x150(r31)` .. `stb r30, 0x168(r31)`, and this
// function pins three of them at instruction level -- `lbz r11, 0x15C(r31)` gates
// `addi r3,r31,0x5F60 ; bl RoadRuleComponent__HandleLeaveRoadEvent` (so +0x15C IS
// mbRoadRuleComponent, not mbAboveCarIcons), `lbz 0x15F` gates PaybackComponent and
// `lbz 0x163/0x164/0x165/0x166/0x167/0x168` gate OnlineTimeout / Compass / the three
// freeburn-challenge widgets / the challenge-on component. This file therefore spells the
// flags with the CORRECTED names from the scout's table. It compiles against the header
// either way (every name used here exists in both spellings); the byte a flag lands on only
// matters once the header drops the 26th entry, which is the conductor's paired edit --
// see the request list returned with this file.
//
// ⭐ (f) THERE IS EXACTLY ONE EventInfoComponent CALL IN THIS FUNCTION. The whole 63-case
// switch carries NO arm for GuiEventCurrentStatus(492), GuiAttackScoreUpdate(428),
// GuiEventScoreUpdate(424) or GuiEventTimeInfo: the stunt score / multiplier / combo / timer
// readout is PULLED out of GuiCache by EventInfoComponent::Update @0x82435430 (whose only
// xref to UpdateStuntAttack @0x82429C08 is itself), never pushed through this state's GUI
// event queue. The single call is the per-frame tick at 0x8247FFCC:
//     lbz  r11, 0x157(r31)                ; mbEventInfo
//     addi r3, r31, 0x170                 ; &mEventInfoComponent
//     lwz  r4, 0x140(r31)                 ; mpCache
//     bl   BrnGui__EventInfoComponent__Update
//

namespace BrnGui
{
    // =======================================================================
    //  UpdateRunning  @ 0x8247E898 -- the RUNNING per-frame event dispatch + tick tail
    // =======================================================================
    // The locals are DWARF's (_compile/BrnGuiHUDUnity.cpp, UpdateRunning, cpp:697..:1605): lpEvent / liEventSize /
    // liEventId at :697..:699, then one typed pointer per arm. The queue is read through mpInGuiEventQueue at every use,
    // with no null guard (ARTIST 0x8247E8B8 calls GetFirstEvent straight away). The arms follow the order of the PS3
    // line table (ps3_lineinfo_extract.py, BrnRaceMainHudState.cpp:716..:1478), which agrees with ARTIST's own layout:
    // the jump-table bodies of 0x8247ED78..0x8247F2C0 (ids <= 234), 0x8247F508..0x8247F81C (ids 239..379) and
    // 0x8247FB6C..0x8247FD70 (ids >= 382) each sit in that source order.
    void RaceMainHudState::UpdateRunning()
    {
        const CgsModule::Event* lpEvent;   // :697
        s32 liEventSize;                   // :698
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :699

        // X360 head @0x8247E8CC..0x8247E8E4 -- the per-frame sat-nav pre-pass: SatNavComponent::ClearIconInfo, header-inline
        // (BrnSatNav.h:303; PS3 line table BrnSatNav.h:305 / :307 and BrnMapIconManager.h:537).
        if (mbSatNav)
            mSatNavComponent.ClearIconInfo();

        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case 154:
                if (mbHudMessages)
                    mHudMessageComponent.AddMessage(lpEvent);                  // @0x8247ED8C
                break;
            case 156:
                if (mbHudMessages)
                    mHudMessageComponent.TerminateMessages();                  // @0x8247EDA4
                break;
            case 177:   // GuiDirtyTrickNewEvent
                if (mbPaybackComponent)
                {
                    // DWARF cpp:743; ARTIST 0x8247EDBC / 0x8247EDC0 read the victim at 4(r29) and the trick type at 8(r29).
                    const GuiDirtyTrickNewEvent* lpDirtyTrickNewEvent =
                        reinterpret_cast<const GuiDirtyTrickNewEvent*>(lpEvent);
                    mPaybackComponent.BeginAwardAnimation(lpDirtyTrickNewEvent->meTrickType,
                                                          lpDirtyTrickNewEvent->meVictimActiveRaceCarIndex);
                }
                break;
            case 179:
            case 180:
                if (mbPaybackComponent)
                    mPaybackComponent.BecomeInvisible();                       // @0x8247EDDC
                break;
            case 199:
            case 200:
                UpdateSatNav(lpEvent, liEventId);                              // @0x8247EDF0
                break;
            case 234:
                UpdateEventCountdown(lpEvent);                                 // @0x8247F2C8
                break;
            case 205:   // GuiEventMiniMapSwitch -> the satnav show / hide record + the satnav mirror
            {
                // DWARF cpp:777; ARTIST 0x8247EDF8 reads the visible byte at 0(r29).
                const GuiEventMiniMapSwitch* lpMiniMapSwitch = reinterpret_cast<const GuiEventMiniMapSwitch*>(lpEvent);
                GuiEventShowHideSatNav lShowHideSatNav;   // :780
                lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, lpMiniMapSwitch->mbVisible, 0.0f);
                mpStateInterface->OutputViewState(lShowHideSatNav);
                if (mbSatNav)
                {
                    mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                }
                break;
            }
            case 206:
                ProcessBoostInfo(lpEvent);                                     // @0x8247EE3C
                break;
            case 108:
                if (mbOnlineTimeoutTimer)
                {
                    // DWARF cpp:806; ARTIST 0x8247EE54 loads the time with `lfs f1, 0(r29)`.
                    const GuiEventOnlineTimeout* lpTimeoutEvent = reinterpret_cast<const GuiEventOnlineTimeout*>(lpEvent);
                    mOnlineTimeoutTimer.SetTime(lpTimeoutEvent->mfTimeLeft);
                }
                break;
            case 239:
                if (mbPlayerPositionTable)
                {
                    // DWARF cpp:816; ARTIST 0x8247F514 passes the record cursor itself in r4.
                    const GuiEventRaceDistanceRemaining* lpDistanceLeft =
                        reinterpret_cast<const GuiEventRaceDistanceRemaining*>(lpEvent);
                    mPlayerPositionTable.UpdatePositionDetails(lpDistanceLeft);
                }
                break;
            case 218:
            case 364: case 365: case 367: case 368:
            case 382: case 383: case 384: case 385: case 386: case 387:
            case 388: case 389: case 390: case 391: case 394:
            case 400: case 401:
                // X360 0x8247FB6C -- the whole boost-message event family routes through the
                // manager with the LIVE event id. Note there is NO mbBoostMessages gate here;
                // only the per-frame Update below is gated.
                CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 839);   // cpp:839 (non-gating)
                mBoostMessageManager.RecvEvent(lpEvent, liEventId, mpCache);
                break;
            case 583:
                if (mbFreeburnChallengeTicker)
                    StartFreeburnChallengeNotActiveTicker();                   // @0x8247FBB8
                break;
            case 584:
                // The 16-byte {2,536,12}+{0,1} record on channel 40: OutputGuiEvent<GuiEventTickerClearMessages>.
                if (mbFreeburnChallengeTicker)
                {
                    GuiEventTickerClearMessages lClearTicker;                  // :859
                    lClearTicker.mbForceFadeOut = false;
                    lClearTicker.mbDeleteChallengeMessages = true;
                    mpStateInterface->OutputGuiEvent(lClearTicker);
                }
                break;
            case 582:
                if (mbFreeburnChallengeSelector)
                {
                    mChallengeSelectorComponent.SetAvailableChallenges(mpCache->miTotalNumberPlayers);
                    if (mChallengeSelectorComponent.GetAvailableChallengeCount() > 0)
                    {
                        // DWARF cpp:886; ARTIST 0x8247FC3C reads the challenge id with `ld r4, 0(r29)`.
                        const GuiEventShowFreeburnChallenge* lpShowChallengeSelectorEvent =
                            reinterpret_cast<const GuiEventShowFreeburnChallenge*>(lpEvent);
                        CGS_ASSERT_AT(lpShowChallengeSelectorEvent != 0, "lpShowChallengeSelectorEvent", CGS_ARTIST_FILE, 887);   // cpp:887 (non-gating)
                        mChallengeSelectorComponent.Show();
                        // A zero id selects the first available challenge instead (the PS3 line table calls
                        // SelectAvailableChallenge at :897 ahead of SelectAvailableChallengeByID at :902).
                        if (lpShowChallengeSelectorEvent->mChallengeID == 0)
                            mChallengeSelectorComponent.SelectAvailableChallenge(0, true);
                        else
                            mChallengeSelectorComponent.SelectAvailableChallengeByID(
                                lpShowChallengeSelectorEvent->mChallengeID, true);
                    }
                }
                break;
            case 6:      // controller input pressed
            {
                // DWARF cpp:911; ARTIST 0x8247EE84 reads the button at 4(r29) (the queue hands out the payload).
                const CgsGui::GuiEventControllerInputPressed* lpPressedEvent =
                    reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
                if (mbFriendsList)
                {
                    mFriendsList.HandleControllerInput(lpPressedEvent);
                }
                if (mbBurnoutSkillz && lpPressedEvent->miButtonId == 38 &&
                    !mpCache->IsFriendsListOpen())
                {
                    // No PS3 line posts the pair by name (the PS3 unit has no such post); the types are the tags the ids'
                    // PS3 neighbours GuiEvent<528> / <326> name, at the +15 / 0 offsets of ids 541..575.
                    GuiNewBurnoutSkillzSelectNextCategory lNextCategory;           // :923
                    mpStateInterface->OutputGuiEvent(lNextCategory);
                    GuiEventRoadRuleModeRequest lRoadRuleOffRequest;               // :926
                    lRoadRuleOffRequest.mbRoadRulesOn = false;
                    lRoadRuleOffRequest.meNewMode = BrnStreetData::E_SCORE_TYPE_TIME;
                    typedef CgsGui::GuiEventOut<GuiEventRoadRuleModeRequest> RoadRuleModeOutRecord;
                    CGS_STATIC_ASSERT((sizeof(RoadRuleModeOutRecord) == 20),
                                  "ARTIST channel-40 event 326 is {8,326,12}+8");
                    mpStateInterface->OutputGuiEvent(lRoadRuleOffRequest);
                }
                if (mbFreeburnChallengeButtonStart)
                    mChallengeComponent.HandleButtonPress(lpPressedEvent->miButtonId);   // :935
                {
                    // X360 @0x8247EF04: `lwz r11, 4(GetFreeburnChallengeManager(mpCache))` tested against 3 and 4 --
                    // the manager's own IsStarted (IsRunning || IsShowingResults), folded inline.
                    const FreeburnChallengeManager* lpChallengeManager =
                        mpCache->GetFreeburnChallengeManager();   // :938
                    if (lpChallengeManager->IsStarted() && !mpCache->IsFriendsListOpen() &&
                        lpPressedEvent->miButtonId == 38)
                    {
                        GuiFreeburnChallengeTargetSelectNextCategory lSelectNextEvent;   // :943 (PS3 GuiEvent<529>)
                        mpStateInterface->OutputGuiEvent(lSelectNextEvent);
                    }
                }
                if (lpPressedEvent->miButtonId == 53)
                {
                    // The sat-nav zoom toggle, live only in E_MODE_ONLINE_BURNING_HOME_RUN(13).
                    if (mpCache->GetGameMode() == 13)
                    {
                        if (mpCache->GetSatNavZoomLevel() == 1)
                            mpCache->miSatNavZoomLevel = 0;
                        else
                            mpCache->ZoomSatNavOut();   // X360 renders this `this`-less (hazard 4)
                    }
                }
                break;
            }
            case 7:      // controller input released
            {
                // DWARF cpp:953; ARTIST 0x8247EFD0 reads the button at 4(r29).
                const CgsGui::GuiEventControllerInputReleased* lpReleasedEvent =
                    reinterpret_cast<const CgsGui::GuiEventControllerInputReleased*>(lpEvent);
                if (mbFreeburnChallengeButtonStart)
                    mChallengeComponent.HandleButtonRelease(lpReleasedEvent->miButtonId);   // :954
                break;
            }
            case 226:
                {
                    GuiViewEventFontRotateDefault lEvent;                      // :967
                    mpStateInterface->OutputViewState(lEvent);
                }
                break;
            case 227:
                {
                    GuiViewEventFontEffectRotateDefault lEvent;                // :974
                    mpStateInterface->OutputViewState(lEvent);
                }
                break;
            case 333:   // GuiEventRoadRuleEnter
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:993; ARTIST 0x8247F530 passes the record cursor in r4.
                    const GuiEventRoadRuleEnter* lpRREvent = reinterpret_cast<const GuiEventRoadRuleEnter*>(lpEvent);
                    mRoadRuleComponent.HandleEnterRoadEvent(lpRREvent);
                }
                break;
            case 339:   // GuiEventRoadRuleUpdateTargetScores
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:1003; ARTIST 0x8247F54C tests the cursor, 0x8247F56C passes it in r4.
                    const GuiEventRoadRuleUpdateTargetScores* lpRRTargetUpdate =
                        reinterpret_cast<const GuiEventRoadRuleUpdateTargetScores*>(lpEvent);
                    CGS_ASSERT_AT(lpRRTargetUpdate != 0, "lpRRTargetUpdate", CGS_ARTIST_FILE, 1018);   // cpp:1018 (non-gating)
                    mRoadRuleComponent.HandleRoadRuleTargetUpdate(lpRRTargetUpdate);
                }
                break;
            case 335:   // road-rule begin { ScoreType }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:1017; ARTIST 0x8247F58C reads the score type at 0(r29).
                    const GuiEventRoadRuleBegin* lpRRBeginEvent = reinterpret_cast<const GuiEventRoadRuleBegin*>(lpEvent);
                    mRoadRuleComponent.HandleRoadRuleBegin(lpRRBeginEvent->meRuleType);
                }
                mbBounceBoostPromptNeeded = false;   // X360: the store is OUTSIDE the gate
                break;
            case 336:   // GuiEventRoadRuleEnd
                if (mbRoadRuleComponent)
                    mRoadRuleComponent.HandleRoadRuleEnd(
                        reinterpret_cast<const GuiEventRoadRuleEnd*>(lpEvent));
                mbBounceBoostPromptNeeded = false;
                break;
            case 338:   // rule-time update
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:1041; ARTIST 0x8247F5CC / 0x8247F5D8 / 0x8247F5E0 read the time at 0, the multiplier at
                    // 0x10 and the crash score at 0xC of the record.
                    const GuiEventRoadRuleUpdate* lpRREvent = reinterpret_cast<const GuiEventRoadRuleUpdate*>(lpEvent);
                    mRoadRuleComponent.UpdateCurrentTime(lpRREvent->mfCurrentTimeElapsed);
                    mRoadRuleComponent.UpdateCurrentCrash(lpRREvent->mfCurrentCrash, lpRREvent->miCrashMultiplier);
                }
                break;
            case 340:   // road-rule leave { CgsID }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:1052; ARTIST 0x8247F610 loads the road id with one `ld r4, 0(r29)`.
                    const GuiEventRoadRuleLeave* lpRREvent = reinterpret_cast<const GuiEventRoadRuleLeave*>(lpEvent);
                    mRoadRuleComponent.HandleLeaveRoadEvent(lpRREvent->mRoadId);
                }
                mbBounceBoostPromptNeeded = false;
                break;
            case 341:   // GuiEventRoadRuleUpcomingRoads
                if (mbRoadRuleComponent)
                    mRoadRuleComponent.HandleUpcomingRoadEvent(
                        reinterpret_cast<const GuiEventRoadRuleUpcomingRoads*>(lpEvent));
                break;
            case 343:   // road-rule mode change { EActiveRoadRule }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:1073; ARTIST 0x8247F64C reads the rule at 0(r29).
                    const GuiEventRoadRuleChangeMode* lpRRChangeMode =
                        reinterpret_cast<const GuiEventRoadRuleChangeMode*>(lpEvent);
                    mRoadRuleComponent.SwitchModes(lpRRChangeMode->meScoreType);
                }
                break;
            case 101:
                if (mbFriendsList)
                {
                    // DWARF cpp:1083; ARTIST 0x8247F044 reads the count at 0(r29).
                    const GuiEventOnlineNumFriendsCount* lpFriendCount =
                        reinterpret_cast<const GuiEventOnlineNumFriendsCount*>(lpEvent);
                    mFriendsList.SetTotalFriends(lpFriendCount->miFriendCount);
                }
                break;
            case 103:
                if (mbFriendsList)
                    mFriendsList.RequestRefreshedData();                       // @0x8247F060
                break;
            case 104:
                if (mbFriendsList && mpCache->IsOnlineStartInProgress() &&
                    mpCache->IsLocalPlayerHost())
                {
                    mFriendsList.ReshowShortcuts();                            // @0x8247F094
                }
                break;
            case 102:
                if (mbFriendsList)
                {
                    mFriendsList.ProcessNewEntryData(reinterpret_cast<const GuiEventOnlineReceiveFriendInfo*>(lpEvent));
                }
                break;
            case 94:
                if (mbFriendsList)
                    mFriendsListChangeIcon.Hide();                             // @0x8247F0C8
                break;
            case 95:
                if (mbFriendsList)
                {
                    mFriendsList.EndWait();                                    // @0x8247F0E0
                }
                break;
            case 106:
                if (mbFriendsList && !mpCache->IsFriendsListOpen())
                    mFriendsListChangeIcon.AnimateIn();                        // @0x8247F110
                break;
            case 325:
                if (mbMugShotComponent)
                {
                    HandleMugshotEvent(reinterpret_cast<const GuiMugshotControlEvent*>(lpEvent));
                }
                break;
            case 379:   // the HUD transin / transout pair (player engine state)
            {
                // DWARF cpp:1142; ARTIST 0x8247F674 reads the engine state at 0(r29).
                // The compares are written constant-first, as the assert's own text is (ARTIST 0x8247F688 message
                // "( GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState ) || ..."); the
                // XDK then keeps ARTIST's branch to the reloaded test (0x8247F67C -> 0x8247F6A0).
                const GuiPlayerEngineEvent* lpEngineChange = reinterpret_cast<const GuiPlayerEngineEvent*>(lpEvent);
                GuiEventShowHideSatNav lShowHideSatNav;   // :1143
                CGS_ASSERT_AT(GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState ||
                              GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState,
                              "( GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState )"
                              " || ( GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState )",
                              CGS_ARTIST_FILE, 1159);   // cpp:1159
                if (GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState)
                {
                    mGeneralTransitionComponentApt.Run("transout");
                    mGeneralTransitionComponentFlapt.Run("transout");
                    {
                        GuiEventShowHideBoostBar lShowHideBoostBar;   // :1157
                        lShowHideBoostBar.mbShow = false;
                        mpStateInterface->OutputViewState(lShowHideBoostBar);
                    }
                    lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
                    mpStateInterface->OutputViewState(lShowHideSatNav);
                    mpStateInterface->OutputInternalState(lShowHideSatNav);
                }
                else if (GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState)
                {
                    mGeneralTransitionComponentApt.Run("transin");
                    mGeneralTransitionComponentFlapt.Run("transin");
                    {
                        GuiEventShowHideBoostBar lShowHideBoostBar;   // :1177
                        lShowHideBoostBar.mbShow = true;
                        mpStateInterface->OutputViewState(lShowHideBoostBar);
                    }
                    lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                    mpStateInterface->OutputViewState(lShowHideSatNav);
                    mpStateInterface->OutputInternalState(lShowHideSatNav);
                }
                // X360 @0x8247F7FC: the satnav mirror is OUTSIDE the if/else.
                if (mbSatNav)
                {
                    mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                }
                break;
            }
            case 221:   // the black-bars / letterbox amount (f32)
            {
                // X360 @0x8247F118: the whole arm is gated on NOT being in an event.
                if (!mpCache->IsEventPreparedForModeStart())
                {
                    // DWARF cpp:1227; ARTIST 0x8247F130 loads the bar size with `lfs f0, 0(r29)`.
                    const GuiEventSetBlackBars* lpGuiEventSetBlackBarsEvent =
                        reinterpret_cast<const GuiEventSetBlackBars*>(lpEvent);
                    if (mfBlackBarsCurrentValue != lpGuiEventSetBlackBarsEvent->lfSingleBarSize)
                    {
                        GuiEventShowHideSatNav lShowHideSatNav;   // :1230
                        // DWARF's two blocks :1242 and :1260 each hold the full call set (AnimationComponent::Run, both
                        // OutputViewState calls, Construct, OutputInternalState): each arm writes the whole pair itself.
                        // ARTIST 0x8247F150 falls through into the "visible" arm and branches (`bge`) to "invisible".
                        if (lpGuiEventSetBlackBarsEvent->lfSingleBarSize < 0.0099999998f)   // 0x82002138
                        {
                            mGeneralTransitionComponentApt.Run("visible");
                            mGeneralTransitionComponentFlapt.Run("visible");
                            GuiEventShowHideBoostBar lShowHideBoostBar;   // :1242
                            lShowHideBoostBar.mbShow = true;
                            mpStateInterface->OutputViewState(lShowHideBoostBar);
                            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                            mpStateInterface->OutputViewState(lShowHideSatNav);
                            mpStateInterface->OutputInternalState(lShowHideSatNav);
                        }
                        else
                        {
                            mGeneralTransitionComponentApt.Run("invisible");
                            mGeneralTransitionComponentFlapt.Run("invisible");
                            GuiEventShowHideBoostBar lShowHideBoostBar;   // :1260
                            lShowHideBoostBar.mbShow = false;
                            mpStateInterface->OutputViewState(lShowHideBoostBar);
                            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
                            mpStateInterface->OutputViewState(lShowHideSatNav);
                            mpStateInterface->OutputInternalState(lShowHideSatNav);
                        }
                        if (mbSatNav)
                        {
                            mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                        }
                        mfBlackBarsCurrentValue = lpGuiEventSetBlackBarsEvent->lfSingleBarSize;
                    }
                }
                break;
            }
            case 222:   // the PP toggle
                if (mbB5Ident)
                {
                    // DWARF cpp:1287; ARTIST 0x8247F200 tests the cursor, 0x8247F220 reads the show byte at 0(r29).
                    const GuiEventTogglePictureParadise* lpPPToggle =
                        reinterpret_cast<const GuiEventTogglePictureParadise*>(lpEvent);
                    CGS_ASSERT_AT(lpPPToggle != 0, "lpPPToggle", CGS_ARTIST_FILE, 1301);   // cpp:1301 (non-gating)
                    if (lpPPToggle->mbShow == true)
                        mIdentAnimator.Run("transIn");
                    else
                        mIdentAnimator.Run("invisible");
                }
                break;
            case 182:   // hide the event HUD
            {
                // DWARF cpp:1305; ARTIST 0x8247F26C reads the trick type at 0(r29) (BOOST_LOCK keeps the boost bar).
                const GuiPaybackReceivedEvent* lpPayback = reinterpret_cast<const GuiPaybackReceivedEvent*>(lpEvent);
                mGeneralTransitionComponentApt.Run("invisible");
                mGeneralTransitionComponentFlapt.Run("invisible");
                if (lpPayback->meTrickType != BrnNetwork::E_PAYBACK_TYPE_BOOST_LOCK)
                {
                    GuiEventShowHideBoostBar lShowHideBoostBar;   // :1315
                    lShowHideBoostBar.mbShow = false;
                    mpStateInterface->OutputViewState(lShowHideBoostBar);
                }
                break;
            }
            case 183:   // show the event HUD
            {
                mGeneralTransitionComponentApt.Run("visible");
                mGeneralTransitionComponentFlapt.Run("visible");
                GuiEventShowHideBoostBar lShowHideBoostBar;   // :1330
                lShowHideBoostBar.mbShow = true;
                mpStateInterface->OutputViewState(lShowHideBoostBar);
                break;
            }
            case 398:
            {
                // DWARF cpp:1338; ARTIST 0x8247FC5C copies the prompt byte at 0(r29).
                const GuiShowtimeBouncePrompt* lpPromptEvent = reinterpret_cast<const GuiShowtimeBouncePrompt*>(lpEvent);
                mbBounceBoostPromptNeeded = lpPromptEvent->mbPromptNeeded;
                break;
            }
            case 574:
            {
                // DWARF cpp:1346; ARTIST 0x8247FC88 reads the host byte at 8(r29).
                const GuiChallengeStartEvent* lpChallengeEvent = reinterpret_cast<const GuiChallengeStartEvent*>(lpEvent);
                CGS_ASSERT_AT(lpChallengeEvent != 0, "lpChallengeEvent", CGS_ARTIST_FILE, 1361);   // cpp:1361 (non-gating)
                if (lpChallengeEvent->mbIsLocalHost)
                {
                    if (mbFreeburnChallengeButtonStart)
                        mChallengeComponent.Show();
                }
                else if (mbFreeburnChallengeSelector)
                {
                    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 1379);   // cpp:1379 (non-gating)
                    mChallengeSelectorComponent.SetAvailableChallenges(mpCache->miTotalNumberPlayers);
                    // The payload opens with the challenge's full 64-bit CgsID.
                    mChallengeSelectorComponent.SelectAvailableChallengeByID(lpChallengeEvent->mChallengeID, false);
                }
                break;
            }
            case 576:
                if (mbFreeburnChallengeButtonStart)
                    mChallengeComponent.Hide();
                if (mbFreeburnChallengeSelector && mChallengeSelectorComponent.IsVisible())
                {
                    mChallengeSelectorComponent.Hide();
                }
                break;
            case 578:
            {
                // DWARF cpp:1407 (its block holds the ChallengeSelector::Hide call); ARTIST reads nothing of the record.
                const GuiChallengeEndEvent* lpChallengeEndEvent = reinterpret_cast<const GuiChallengeEndEvent*>(lpEvent);
                if (!mpCache->IsLocalPlayerHost() && mbFreeburnChallengeSelector &&
                    mChallengeSelectorComponent.IsVisible())
                {
                    mChallengeSelectorComponent.Hide();
                }
                break;
            }
            case 573:   // GuiChallengeSelectedEvent: the selector action picks the arm
            {
                // DWARF cpp:1425; ARTIST 0x8247FD70 reads the selector action at 8(r29).
                // The selector gate (+0x166) is cleared on every UpdateSetupState path, so on
                // the console these arms never pass their gate.
                const GuiChallengeSelectedEvent* lpSelectEvent =
                    reinterpret_cast<const GuiChallengeSelectedEvent*>(lpEvent);
                switch (lpSelectEvent->meAction)
                {
                case GuiChallengeSelectedEvent::E_ACTION_CHOSEN:
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_CANCELED:
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_SHOWN:
                    if (mbFreeburnChallengeSelector)
                    {
                        mChallengeSelectorComponent.SetAvailableChallenges(mpCache->miTotalNumberPlayers);
                        mChallengeSelectorComponent.SelectAvailableChallengeByID(lpSelectEvent->mChallengeID, false);
                    }
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_HIDDEN:
                    if (mbFreeburnChallengeSelector)
                    {
                        mChallengeSelectorComponent.Hide();
                    }
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unknown freeburn challenge selector action " << lpSelectEvent->meAction, CGS_ARTIST_FILE, 1478);   // cpp:1478 (streamed)
                    break;
                }
                break;
            }
            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // ---- the per-frame component ticks (X360 @0x8247FE54..0x824801EC) --------------
        if (mbDistrictMarker)
        {
            // The marker's own per-frame method: an ICF fold of an EMPTY body on console
            // (the pseudocode's BaseCollisionGenerator::Destruct @0x8284CB38 decompiles to
            // `{ ; }`) -- hazard 6, do NOT reconstruct a collision call here.
            mDistrictMarker.Update();

            GuiEventChangeDistrict lDistrictChange = mpCache->GetDistrictEvent();   // :1488
            if (!lDistrictChange.mu8Consumed ||
                (mbFirstFrame && lDistrictChange.meDistrict != BrnWorld::E_DISTRICT_INVALID))
            {
                mDistrictMarker.SetCounty(static_cast<BrnWorld::ECounty>(lDistrictChange.meCounty));
                mDistrictMarker.SetDistrict(static_cast<BrnWorld::EDistrict>(lDistrictChange.meDistrict));
                lDistrictChange.mu8Consumed = 1;
                mpCache->RecEvent(&lDistrictChange, 169, static_cast<s32>(sizeof(lDistrictChange)));
                mbFirstFrame = false;
            }
        }

        // The position indicator (X360 @0x8247FEE0..0x8247FF40). r4 carries the cache's
        // position byte into BOTH calls: the zero-position path falls straight through to
        // SetVisible(false), and the loaded path re-reads the component's own pending
        // trans-in latch between SetPosition and SetVisible(true).
        // ⚠ PAIRED EDIT: mPositionIndicatorComponent.mbFirstFrame is private -- needs
        // `friend struct RaceMainHudState;` in BrnPositionIndicator.h (the class has no
        // friend list yet; add one beside the member block).
        if (mpCache->GetPlayerRacePosition() == 0)
        {
            mPositionIndicatorComponent.SetVisible(false);
        }
        else if (mpCache->IsPlayerRacePositionOverridden() ||
                 (mPositionIndicatorComponent.mbFirstFrame && mpCache->GetPlayerRacePosition() > 0 &&
                  mpCache->GetPlayerRacePosition() <= 8))
        {
            mPositionIndicatorComponent.SetPosition(mpCache->GetPlayerRacePosition());
            if (mPositionIndicatorComponent.mbFirstFrame)
                mPositionIndicatorComponent.SetVisible(true);
        }

        // The showtime bounce-boost help item (X360 @0x8247FF44..0x8247FFC0).
        // ARTIST 0x8247FF50..0x8247FF94 re-tests the needed byte on the visible path (`cmplwi r11 ; bne` at 0x8247FF8C) and
        // enters the second condition past its needed test from the not-needed path: two flat conditions.
        if (mbShowTimeBar)
        {
            if (mbBounceBoostPromptNeeded && !mbBounceBoostPromptVisible)
            {
                mShowtimeBounceBoostButton.SetItem(
                    "$HINT_SHOWTIME_GROUND_BREAK",
                    FlaptButtonIconComponent::E_PADBUTTON_SELECT,
                    FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE,
                    false);
                mbBounceBoostPromptVisible = true;
            }
            else if (!mbBounceBoostPromptNeeded && mbBounceBoostPromptVisible)
            {
                // X360 &unk_820046A7 -- the empty string (image byte 0x00), the "clear it" call.
                mShowtimeBounceBoostButton.SetItem(
                    "",
                    FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE,
                    FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE,
                    false);
                mbBounceBoostPromptVisible = false;
            }
        }

        // ⭐ THE ONE EventInfoComponent CALL (X360 @0x8247FFCC). The stunt-run score /
        // multiplier / banked-combo / event-timer readout rides this single per-frame tick;
        // there is no event-switch arm feeding it.
        if (mbEventInfo)
            mEventInfoComponent.Update(mpCache);

        if (mbOnlineTimeoutTimer)
            mOnlineTimeoutTimer.Update();
        if (mbSatNav)
            mSatNavComponent.Update();
        if (mbBoostMessages)
        {
            // X360 @0x8248000C: `lfs f1, 0(mpCache)` == GuiCache::mfTimeStep (GetTimeStep),
            // and `lbz r5, 0x160(this)` == mbShowTimeBar -- the showtime flag IS the second
            // argument, so in showtime the manager runs only its showtime ticker.
            mBoostMessageManager.Update(mpCache->GetTimeStep(), mbShowTimeBar);
        }
        if (mbHudMessages)
            mHudMessageComponent.Update();
        if (mbFriendsList)
        {
            mFriendsList.Update();
        }
        if (mbRoadRuleComponent)
        {
            mRoadRuleComponent.Update(mpCache->GetTime());
            // Hazard 5: the operand is an `lvx128 v1, mpCache, 0x4AE0` that Hex-Rays drops
            // entirely -- the world-camera position. Same recipe as
            // BrnFBurnMainHudState.cpp:1290.
            const Vector3& lv4Camera = mpCache->GetPlayerInfo()->mv3PlayerCarPosition;
            const Vector3 lv3Camera(lv4Camera.mV);
            mRoadRuleComponent.UpdateRoadSignDistances(lv3Camera);

            // DWARF cpp:1579 lAudioEventResults: the 20-byte GuiEvent<465> record { 8, 465, 12 } + {0, crash score}
            // (ARTIST 0x82480080..0x824800AC builds the payload pair on the stack and copies it with one `std`).
            GuiAudioEventResults lAudioEventResults;
            lAudioEventResults.miStuntDisplayedResultScore = 0;
            lAudioEventResults.mfShowtimeDisplayedScore = mRoadRuleComponent.mfCurrentCrashScore;
            mpStateInterface->OutputGuiEvent(lAudioEventResults);
        }
        if (mbPaybackComponent)
        {
            mPaybackComponent.Update(mpCache->GetTime());
        }
        if (mbCompass)
        {
            mCompass.Update();
        }
        if (mbFreeburnChallengeOnComponent)
        {
            // The challenge-on marker: while a challenge is running or showing results it is
            // shown exactly when the current action has no time limit; otherwise it is hidden.
            // SetState only runs on a change of mbChallengeOnShowing.
            const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();   // :1596
            if (lpChallengeManager->IsStarted())
            {
                const BrnResource::ChallengeListEntryAction* lpAction = lpChallengeManager->GetCurrentAction();   // :1599
                if (mbChallengeOnShowing != !lpAction->HasTimeLimit())
                {
                    mbChallengeOnShowing = !lpAction->HasTimeLimit();
                    // The PS3 line table has two SetState calls here (:1605 "transin", :1609 "invisible"), the store at :1602.
                    if (mbChallengeOnShowing)
                        mChallengeOnComponent.SetState("transin");
                    else
                        mChallengeOnComponent.SetState("invisible");
                }
            }
            else if (mbChallengeOnShowing)
            {
                mbChallengeOnShowing = false;
                mChallengeOnComponent.SetState("invisible");
            }
        }

        ConcludeEventCountdown();
    }

    // =======================================================================
    //  SetupEventInfo  @ 0x82474A60
    // =======================================================================
    // Ten lines: assert the cache and the enable flag, publish the live game mode to the
    // event-info panel and -- for every mode except 15 (the freeburn lobby) -- run its
    // "transin". The mode word is GuiCache::meGameModeType (X360 cache+40536).
    void RaceMainHudState::SetupEventInfo()
    {
        CGS_ASSERT_AT(mpCache != 0,
            "mpCache", CGS_ARTIST_FILE, 3804 /* ARTIST 0x82474A94 */);           // cpp:3804 (non-gating)
        CGS_ASSERT_AT(mbEventInfo,
            "mbEventInfo", CGS_ARTIST_FILE, 3805 /* ARTIST 0x82474ABC */);        // cpp:3805 (non-gating)

        const s32 liGameMode = mpCache->GetGameMode();
        mEventInfoComponent.SetEventType(
            static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(liGameMode));
        if (liGameMode != 15)
            mEventInfoComponent.MoveAnimation("transin");
    }

    // =======================================================================
    //  UpdateEventCountdown  @ 0x8247A608
    // =======================================================================
    // The pre-event 3 / 2 / 1 / GO ladder. The WHOLE body is gated on mbPreRaceCountdown, so
    // for E_MODE_STUNT_ATTACK (mode 7, where UpdateSetupState clears the flag) this is a
    // no-op. meCurrentEventCountdownState is a strictly DESCENDING ratchet: each arm runs only
    // while the state is still above the value it is about to write, so a repeated or
    // out-of-order countdown event cannot walk the icon backwards.
    void RaceMainHudState::UpdateEventCountdown(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event passed to RaceMainHudState::UpdateEventCountdown", CGS_ARTIST_FILE, 3252);   // cpp:3252 (streamed; non-gating)

        if (!mbPreRaceCountdown)
            return;

        const s32* lpiPayload = reinterpret_cast<const s32*>(lpEvent);
        switch (lpiPayload[0])
        {
        case 3:
            if (meCurrentEventCountdownState > E_EVENT_COUNTDOWN_STATE_THREE)
            {
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_THREE;
                if (mbPreRaceCountdownRenders)
                    mEventCountdownIcon.SetState("three");
                {
                    GuiAudioEvent lAudioTrigger;   // DWARF cpp:3328
                    lAudioTrigger.Construct(0, 6, 3);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                }
            }
            break;
        case 2:
            if (meCurrentEventCountdownState > E_EVENT_COUNTDOWN_STATE_TWO)
            {
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_TWO;
                if (mbPreRaceCountdownRenders)
                    mEventCountdownIcon.SetState("two");
                {
                    GuiAudioEvent lAudioTrigger;   // DWARF cpp:3351
                    lAudioTrigger.Construct(0, 6, 2);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                }
            }
            break;
        case 1:
            if (meCurrentEventCountdownState > E_EVENT_COUNTDOWN_STATE_ONE)
            {
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_ONE;
                if (mbPreRaceCountdownRenders)
                    mEventCountdownIcon.SetState("one");
                CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 3336);   // cpp:3336 (non-gating)
                mfEventCountdownTimer = mpCache->GetTime();
                {
                    GuiAudioEvent lAudioTrigger;   // DWARF cpp:3377
                    lAudioTrigger.Construct(0, 6, 1);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                }
            }
            break;
        case 0:
            if (meCurrentEventCountdownState > E_EVENT_COUNTDOWN_STATE_GO)
            {
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_GO;
                if (mbPreRaceCountdownRenders)
                    mEventCountdownIcon.SetState("go");

                // ⭐ HAZARD 7 -- an EXACT float sentinel, deliberately not epsilon'd. OnEnter
                // leaves mfEventCountdownTimer at 0.0f, and 0.0f is the "the ONE step never
                // arrived" marker: in that case the timer is back-dated by one second so the
                // reflection below still yields a sane GO deadline. Then the timer is
                // REFLECTED about now (`fmsubs f0, f1, 2.0, f13` == now*2 - then), turning
                // "the moment the countdown reached ONE" into "the moment the GO banner should
                // retire" -- ConcludeEventCountdown waits for it. Do not "fix" either line.
                if (mfEventCountdownTimer == 0.0f)
                    mfEventCountdownTimer = mpCache->GetTime() - 1.0f;
                CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 3369);   // cpp:3369 (non-gating)
                mfEventCountdownTimer = (mpCache->GetTime() * 2.0f) - mfEventCountdownTimer;

                {
                    GuiAudioEvent lAudioTrigger;   // DWARF cpp:3410
                    lAudioTrigger.Construct(0, 6, 0);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                }
                RevealHud(false);
                GuiEventStarted lEventStarted;   // DWARF cpp:3418
                mpStateInterface->OutputGuiEvent(lEventStarted);
                CgsGui::GuiEvent<533> lScreenFlowEvent;   // X360-only: no DWARF type (PS3 ids stop at 518 / 521 here)
                mpStateInterface->OutputGuiEvent(lScreenFlowEvent);
            }
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
            break;
        default:
            CGS_FAIL_AT(
                       "Unexpected Countdown State in RaceMainHudState::UpdateEventCountdown", CGS_ARTIST_FILE, 3392);   // cpp:3392
            break;
        }
    }

    // =======================================================================
    //  ConcludeEventCountdown  @ 0x824748F0
    // =======================================================================
    // Called unconditionally at the end of every UpdateRunning frame. Once the GO banner's
    // reflected deadline passes, retire the icon and disarm the timer with -1.0f (the console's
    // "already concluded" value -- distinct from the 0.0f OnEnter sentinel the GO arm reads).
    void RaceMainHudState::ConcludeEventCountdown()
    {
        if (mbPreRaceCountdown && meCurrentEventCountdownState == E_EVENT_COUNTDOWN_STATE_GO)
        {
            CGS_ASSERT_AT(mpCache != 0,
                "mpCache", CGS_ARTIST_FILE, 3423 /* ARTIST 0x82474930 */);   // cpp:3423 (non-gating)
            if (mpCache->GetTime() >= mfEventCountdownTimer)
            {
                const bool lbRenders = mbPreRaceCountdownRenders;
                meCurrentEventCountdownState = E_EVENT_COUNTDOWN_STATE_DONE;
                if (lbRenders)
                    mEventCountdownIcon.SetState("invisible");
                mfEventCountdownTimer = -1.0f;
            }
        }
    }
}

// ============================================================================
// FOLDED FROM BrnRaceMainHudState_wS4.cpp (wave S4) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ===================================================================================
// wave-S4 partfile of BrnRaceMainHudState.cpp -- the five RACE_MAIN helper bodies the
// mounted sibling part-files CALL but that were bodied NOWHERE in the tree (the RMH
// verifier's link list). Every one is declared in BrnRaceMainHudState.h:200/201/205/210/211.
//
//   BrnGui::RaceMainHudState::ProcessBoostInfo                      @0x82474550 (DWARF .cpp:2937)
//   BrnGui::RaceMainHudState::ProcessAptEvents                      @0x82474638 (DWARF .cpp:2964)
//   BrnGui::RaceMainHudState::UpdateSatNav                          @0x82474830 (DWARF .cpp:3261)
//   BrnGui::RaceMainHudState::StartFreeburnChallengeTicker          @0x8247A9C0 (DWARF .cpp:4085)
//   BrnGui::RaceMainHudState::StartFreeburnChallengeNotActiveTicker @0x8247AF38 (DWARF .cpp:4185)
//
// Each JSON's `name` field was checked against the symbol claimed above before a line was
// written, and every body is transcribed from the raw DISASSEMBLY -- Hex-Rays is arbitrated
// against wherever the two disagree. It disagrees three times here and each is called out
// at its site:
//   (1) UpdateSatNav / ProcessAptEvents: Hex-Rays renders the SatNavComponent receiver as
//       `v3 + 424` in one function and `v4 + 1696` in the other for the SAME member. The asm
//       is `addi r3, r<this>, 0x6A0` in BOTH -- 424 is the dropped `(_DWORD *)` cast. The
//       member is mSatNavComponent (header PINNED +0x6A0) either way.
//   (2) ProcessAptEvents' mbEventInfo arm calls a function IDA names
//       `CgsSceneManager::CgsCollision::BaseCollisionGenerator::Destruct`. That address
//       (0x8284CB38) is a bare `blr` with hundreds of xrefs -- the linker's ICF pool for
//       every empty method in the image. The RECEIVER is `this + 0x170` == mEventInfoComponent
//       and the asm sets THREE argument registers (r3 = &mEventInfoComponent, r4 = lpEvent,
//       r5 = mpCache @0x824747C4), so the call is EventInfoComponent::HandleTrigger
//       (DWARF BrnEventInfo.h:429), folded to empty in retail. See its site.
//   (3) The two tickers: Hex-Rays renders the four identical post blocks as straight-line
//       code and hides the `for` they came from; the asm is four byte-identical
//       memcpy+AddEvent groups (0x8247AE58..0x8247AF2C / 0x8247B004..0x8247B0D8).
//
// THE TICKER WIRE. Both tickers post through OutputGuiEvent<T>, whose X360 body stack-builds
// a GuiEventWrapper<T,40> -- { sizeof(T), T's id, 12 } then a byte copy of T -- and queues
// THAT on channel 40. The in-tree StateInterface::OutputGuiEvent template still direct-passes
// (the divergence FLAGged at CgsGuiStateInterface.h:131), so both records are built here and
// posted through GetOutputEventQueue()->AddEvent at their true wire size. That is the
// standing accommodation for this family and it is what the two closest siblings already do:
// BrnRaceMainHudState.cpp:113 (its OnLeave GuiEvent536) and BrnJunctionInfoComponent.cpp:41
// (the 2072-byte id-537 custom-message payload, whose layout attestation -- AddString
// @0x823A6940, types stride 4 @+0, strings stride 512 @+0x10, count @+0x810 -- this file
// reuses verbatim).
// ⚠ NOTE for the conductor: the sibling wS2.cpp:630 / wS3.cpp:658 ticker-CLEAR arms post the
// same id-536 record through `mpStateInterface->OutputGuiEvent(lClear)` instead, which lands
// it on channel 536 at 2 bytes rather than channel 40 at 16. Not edited here (not this file's
// partfile) -- reported instead.
//
// COMPONENT DEFERRALS. Same rule and same one-shot helper as the sibling
// BrnRaceMainHudState_wS3.cpp:183 / BrnFBurnMainHudState.cpp:216: a call whose callee is not
// reachable from the build keeps the console's gate and control flow verbatim and logs the
// gap once instead of inventing a body. ONE here, named at its site:
//   * EventInfoComponent::HandleTrigger -- undeclared on the component, and ICF-folded EMPTY
//     in retail, so the deferral costs no behaviour at all.
// ===================================================================================

namespace BrnGui
{
    // =======================================================================
    //  ProcessBoostInfo  @ 0x82474550
    // =======================================================================
    // UpdateRunning's case-206 arm (BrnRaceMainHudState_wS3.cpp:396): hand the boost-type
    // record to the boost-message manager under its own id, which is the latch that tints
    // every message the manager subsequently posts. The mpCache assert is NON-GATING on
    // console (@0x824745FC the store falls through to the call either way).
    void RaceMainHudState::ProcessBoostInfo(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event", CGS_ARTIST_FILE, 2902);                          // cpp:2902

        if (mbBoostMessages)                                                // lbz 0x154
        {
            CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 2910);                    // cpp:2910
            // @0x8247461C: `li r5, 0xCE` == 206, `addi r3, r27, 0x1078` == &mBoostMessageManager.
            mBoostMessageManager.RecvEvent(lpEvent, 206, mpCache);
        }
    }

    // =======================================================================
    //  ProcessAptEvents  @ 0x82474638
    // =======================================================================
    // UpdatePermenant's case-21 arm (BrnRaceMainHudState_wS2.cpp:531): the apt trigger fan-out.
    // Two typed arms (ONLOAD == 1, TRANSITION_COMPLETE == 4) and then an UNCONDITIONAL tail
    // that runs for EVERY apt event type -- including a SECOND mSatNavComponent.RecvEvent(21)
    // for the type-1 case. That double post is not a transcription slip: the asm issues the
    // identical three-argument call twice, at 0x8247474C (inside the type-1 arm) and again at
    // 0x824747B4 (the tail). Preserved verbatim.
    void RaceMainHudState::ProcessAptEvents(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event passed to RaceMainHudState::ProcessAptEvents", CGS_ARTIST_FILE, 2930);   // cpp:2930

        const CgsGui::GuiEventAptTriggerPayload* lpAptTrigger =
            reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);   // DWARF cpp:2969

        switch (lpAptTrigger->meEventType)
        {
        case CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD:
            if (mbSatNav)
            {
                mSatNavComponent.RecvEvent(lpEvent, 21);
            }

            // Substring tests, not compares: the apt name arrives parent-qualified (strstr, 0x8247475C / 0x82474784).
            if (std::strstr(lpAptTrigger->mpacComponentName, macPositionIndicatorName) != 0)
            {
                mPositionIndicatorComponent.SetLoaded();
            }

            if (mbFreeburnChallengeSelector)
            {
                if (std::strstr(lpAptTrigger->mpacComponentName, mChallengeSelectorComponent.GetName()) != 0)
                {
                    mChallengeSelectorComponent.HandleLoadNotification(lpAptTrigger->mpacComponentName);
                }
            }
            break;

        case CgsGui::GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE:
            if (mbPaybackComponent)
            {
                if (std::strcmp(lpAptTrigger->mpacComponentName, macPaybackName) == 0)
                {
                    mPaybackComponent.RespondToTransitionComplete();
                }
            }
            break;

        default:
            break;
        }

        // ---- the unconditional tail (@0x8247479C..0x82474820) --------------------------
        if (mbSatNav)                                                       // lbz 0x150
            mSatNavComponent.RecvEvent(lpEvent, 21);

        if (mbEventInfo && mpCache != 0)                                    // lbz 0x157 / lwz 0x140
        {
            mEventInfoComponent.HandleTrigger(
                reinterpret_cast<const CgsGui::GuiEventAptTrigger*>(lpEvent), mpCache);

        }

        if (mbBoostMessages)                                                // lbz 0x154
        {
            CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 3134);                    // cpp:3134
            // @0x82474810: `li r5, 0x15` == 21. Id 21 is the apt-trigger record the manager's
            // switch deliberately ignores (its jump table starts at 206) -- the call is made
            // and falls through to default, exactly as shipped.
            mBoostMessageManager.RecvEvent(lpEvent, 21, mpCache);
        }
    }

    // =======================================================================
    //  UpdateSatNav  @ 0x82474830
    // =======================================================================
    // UpdateRunning's shared cases 199/200 arm (BrnRaceMainHudState_wS3.cpp:380): forward the
    // record to the sat-nav component under the ORIGINAL event id, so one body serves both.
    void RaceMainHudState::UpdateSatNav(const CgsModule::Event* lpEvent, s32 liEventId)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, " invalid event passed ", CGS_ARTIST_FILE, 3226);                 // cpp:3226
        // (the assert string's leading and trailing spaces are the console's, verbatim)

        if (mbSatNav)                                                       // lbz 0x150
            mSatNavComponent.RecvEvent(lpEvent, liEventId);                 // addi r3, +0x6A0
    }

    // =======================================================================
    //  StartFreeburnChallengeTicker  @ 0x8247A9C0
    // =======================================================================
    // Publish the ACTIVE freeburn challenge as a scrolling ticker line: clear whatever the
    // ticker is showing, build the challenge's localised description under the
    // "CHALLENGE_TICKER_STRING_DESCRIPTION" dynamic-string id (its %1..%N positional markers
    // filled with the challenge's player count and each action's target value), then queue a
    // two-part custom message -- "<title>: <description>" -- four times.
    //
    // Callers: UpdateWFInit @0x82480200 (wS2.cpp:271) and UpdateRunning/UpdatePermenant
    // cases 573/574/576/581 (wS2.cpp:591/613/618/642).
    void RaceMainHudState::StartFreeburnChallengeTicker()
    {
        CGS_ASSERT_AT(mbFreeburnChallengeTicker == true,
                   "mbFreeburnChallengeTicker == true", CGS_ARTIST_FILE, 4038);                    // cpp:4038 (lbz 0x167)

        {
            GuiEventTickerClearMessages lClearTicker;
            lClearTicker.mbForceFadeOut = false;
            lClearTicker.mbDeleteChallengeMessages = true;
            mpStateInterface->OutputGuiEvent(lClearTicker);
        }

        // Both asserts below belong to the INLINED accessors, not to this function:
        // "mpChallengeManager" is GuiCache::GetFreeburnChallengeManager's (BrnGuiCache.h:2390)
        // and "meInternalState != E_INTERNAL_STATE_OFF" is GetCurrentChallenge's
        // (BrnGuiFreeburnChallengeManager.h:235). Restored as the calls they came from.
        const FreeburnChallengeManager* lpManager = mpCache->GetFreeburnChallengeManager();
        const BrnResource::ChallengeListEntry* lpChallenge = lpManager->GetCurrentChallenge();

        // ---- the positional parameters (@0x8247AAA8..0x8247AB94) -----------------------
        // DWARF cpp:4102 / :4103. ARTIST leaves the arrays uninitialised (no store before the first SnPrintf,
        // 0x8247AAA8..0x8247AB94): FormatAndAddText below receives all four pairs but reads only liNumParams.
        char lacParamBuffers[4][64];
        CgsLanguage::LanguageManager::ParameterFormatType
             laeParamTypes[4];

        // Parameter 0 is always the challenge's player count. @0x8247AAC0 reads the byte at
        // +0xD3 and masks it with `clrlwi r6, r11, 28` (== & 0xF) -- that mask IS
        // GetNumPlayers()'s body (muNumPlayers packs the current count in the low nibble;
        // BrnChallengeManager_wB_03.cpp:118 records the same read).
        CgsCore::SnPrintf(lacParamBuffers[0], sizeof(lacParamBuffers[0]), "%d",
                          lpChallenge->GetNumPlayers());
        lacParamBuffers[0][sizeof(lacParamBuffers[0]) - 1] = 0;
        laeParamTypes[0] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;   // `li r23, 0xB`

        s32 liNumParams = 1;
        for (s32 liActionIndex = 0;
             liActionIndex < lpChallenge->GetNumActions();                  // lbz 0xD4, re-read each pass
             ++liActionIndex)
        {
            // The two loop-body asserts (ChallengeListEntry.h:941/:942) are GetAction's own,
            // inlined; the receiver walks `entry + 0x50 * index` == &maAction[index].
            const BrnResource::ChallengeListEntryAction* lpAction =
                lpChallenge->GetAction(liActionIndex);
            if (lpAction->GetNumTargets() != 0)                             // lbz action+0x30
            {
                CgsCore::SnPrintf(lacParamBuffers[liNumParams], sizeof(lacParamBuffers[0]), "%d",
                                  lpAction->GetTargetValue(0));             // lwz action+0x34
                lacParamBuffers[liNumParams][sizeof(lacParamBuffers[0]) - 1] = 0;
                laeParamTypes[liNumParams] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
                ++liNumParams;
            }
        }

        // @0x8247ABF8 -- the function IDA leaves as sub_82866450 is
        // LanguageManager::FormatAndAddText(id, source, format, count, ...) (its body is
        // FormatTextV into a 1KB local followed by AddString under the id; the tree already
        // homes it at CgsLanguageManager.h:222). r6 == 9 == E_FORMAT_ID_LOOKUP, i.e. the
        // source is resolved as a loc-string id first. All four (text, format) pairs are
        // pushed; only liNumParams of them are read.
        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "CHALLENGE_TICKER_STRING_DESCRIPTION",
            lpChallenge->GetDescriptionStringID(),                          // entry + 0xA0
            CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
            liNumParams,
            lacParamBuffers[0], laeParamTypes[0],
            lacParamBuffers[1], laeParamTypes[1],
            lacParamBuffers[2], laeParamTypes[2],
            lacParamBuffers[3], laeParamTypes[3]);

        // @0x8247ABFC: `ld r31, 0xC0(r20)` -- a FULL 64-bit CgsID load (mChallengeID), then
        // the list lookup that turns it into a dense challenge index.
        const CgsID lChallengeID = lpChallenge->GetChallengeID();
        const s32   liChallengeIndex =
            mpCache->GetFreeburnChallengeList()->GetChallengeIndex(lChallengeID);

        GuiEventTickerCustomMessage lMessage;
        // @0x8247AC14..0x8247AC48: {loop, training, allowDuplicates, isChallengeMessage} ==
        // {1, 0, 1, 1} -- this one IS a challenge message (contrast the not-active twin).
        lMessage.Construct(true, false, true, true);

        // @0x8247AC40..0x8247ADC4 -- the console inlines
        // CgsContainers::FastBitArray<2000>::IsBitSet over the manager's completed-challenge
        // bit store (`addi r26, r19, 0x7F0` == the LOCAL player's CompletedFburnChallenges
        // inside mCompletedData; `srawi 6 / slwi 3 / ldx` then `1ULL << (index & 63)`),
        // including that template's own range assert -- "Index <n> is out of range (max bits:
        // 2000)", CgsFastBitArray.h:396. The range test is a SIGNED compare against 2000, and
        // the assert does not gate the read. A set bit means the local player has ALREADY
        // completed this challenge, and the ticker then prefixes the line with "[~]".
        const bool lbAlreadyCompleted =
            lpManager->GetCompletedChallengesData()->GetLocalPlayerCompletionStatus()->IsBitSet(liChallengeIndex);

        // @0x8247ADC8..0x8247AE34 -- the separator format. FRENCH (ELanguage 10) puts a space
        // BEFORE the colon; every other language does not. The "[~]" prefix marks a challenge
        // the local player has already completed.
        // ARTIST reads the language inside each arm (two GetLanguageManager calls, 0x8247ADD8 / 0x8247AE08).
        // Four AddString calls in the source (one per format); the XDK cross-jumps their common call tail.
        if (lbAlreadyCompleted)
        {
            if (mpStateInterface->GetLanguageManager()->GetCurrentLanguage()
                    != static_cast<s32>(CgsLanguage::E_LANGUAGE_FRENCH))
                lMessage.AddString("[~] %1: %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);   // li r5, 1
            else
                lMessage.AddString("[~] %1 : %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);
        }
        else
        {
            if (mpStateInterface->GetLanguageManager()->GetCurrentLanguage()
                    != static_cast<s32>(CgsLanguage::E_LANGUAGE_FRENCH))
                lMessage.AddString("%1: %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);
            else
                lMessage.AddString("%1 : %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);
        }
        lMessage.AddString(lpChallenge->GetTitleStringID(),                           // entry + 0xB0
                           GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);  // li r5, 2
        lMessage.AddString("CHALLENGE_TICKER_STRING_DESCRIPTION",
                           GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);

        // Both tickers queue the SAME finished record FOUR times (DWARF lists four consecutive
        // OutputGuiEvent<GuiEventTickerCustomMessage> calls; ARTIST 0x8247AE58..0x8247AF2C /
        // 0x8247B004..0x8247B0D8 carries four memcpy + AddEvent groups, no loop).
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
    }

    // =======================================================================
    //  StartFreeburnChallengeNotActiveTicker  @ 0x8247AF38
    // =======================================================================
    // The twin of the body above for the "a challenge is running but this machine is not in
    // it" case: clear the ticker, then queue the single fixed "CHALLENGE_IN_PROGRESS" line
    // four times. No challenge record is read, so no manager/list lookup and no parameters.
    //
    // Callers: UpdateWFInit @0x82480200 (wS2.cpp:273) and UpdateRunning case 583
    // (wS3.cpp:653).
    void RaceMainHudState::StartFreeburnChallengeNotActiveTicker()
    {
        CGS_ASSERT_AT(mbFreeburnChallengeTicker == true,
                   "mbFreeburnChallengeTicker == true", CGS_ARTIST_FILE, 4138);                    // cpp:4138 (lbz 0x167)

        {
            GuiEventTickerClearMessages lClearTicker;
            lClearTicker.mbForceFadeOut = false;
            lClearTicker.mbDeleteChallengeMessages = true;
            mpStateInterface->OutputGuiEvent(lClearTicker);
        }

        GuiEventTickerCustomMessage lMessage;
        // @0x8247AFC4..0x8247AFDC: {loop, training, allowDuplicates, isChallengeMessage} ==
        // {1, 0, 1, 0}. The ONLY difference from the active ticker's seed is the last flag --
        // this generic line is not tied to a challenge, so a ticker clear that deletes
        // challenge messages must not delete it.
        lMessage.Construct(true, false, true, false);
        lMessage.AddString("CHALLENGE_IN_PROGRESS",
                           GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);  // li r5, 2

        // Both tickers queue the SAME finished record FOUR times (DWARF lists four consecutive
        // OutputGuiEvent<GuiEventTickerCustomMessage> calls; ARTIST 0x8247AE58..0x8247AF2C /
        // 0x8247B004..0x8247B0D8 carries four memcpy + AddEvent groups, no loop).
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
        mpStateInterface->OutputGuiEvent(lMessage);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNCHALLENGEDATA_H
