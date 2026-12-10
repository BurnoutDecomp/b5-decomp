// ===================================================================================
// BrnGui::OnlinePlay -- out-of-line bodies for the online-play main-menu screen state.
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   OnEnter                     @0x8249BC18   OnLeave                 @0x8249BDA8
//   HandleControllerInput       @0x824AD6A0   HandleControllerInputMainMenu @0x824A7488
//   HandleGuiCacheEvent         @0x824858A0   CheckPrivileges         @0x82485968
//   SelectOnlineMenuOption      @0x8249C090   ShowMainMenuOptions     @0x8249BF58
//   ShowMainMenuScreen   Update
//   CheckForCompletedLoads   HandlePlayerStatsEvent
//   ShowFriendsMenu
//
// The event-post / expected-component / cache-boundary wiring mirrors the committed
// OnlineQuickCustomCreate / OnlineNews / OnlineMarkMan twins.
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlinePlay.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePlay.h"

#include <xtl.h>
#include <cstddef>                                                        // offsetof (overlay wire)
#include <cstring>                                                        // std::strncpy
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsModule::Event, GuiEventQueueLarge
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface, GuiEventNetworkSuspension
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameShared/GameClasses/System/CgsHardwareInit.h"               // CgsSystem::HardwareInit::IsHardDiskAvailable
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache, GuiFlow
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiOverlayRequest, GuiEventActivateCrashNav
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"                      // OptionsDataProfile::IsThereUnreadNews
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
namespace
{
    // The state in-queue concrete type (GuiEventQueue is its pointer-only face).
    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

    // The in-queue event ids Update routes.

    // The GUI out-queue channel.

    // XNotify ids and the sign-in state Update / ShowFriendsMenu test.
    const u32 KU_SIGNIN_UI_ONLINE_ENABLED          = 2;

    // The disconnect reason that has its own popup.
    const s32 KI_DISCONNECT_REASON_DEDICATED_POPUP = 19;



    // { 4, 266, 12, <request> }, channel 40, 16 bytes: the news / terms-of-service request.
    struct GuiEventNetworkNewsAndTOSWire : public CgsGui::GuiEvent<266>
    {
        u32 muEventType;   // +0x0C

        explicit GuiEventNetworkNewsAndTOSWire(u32 luEventType)
            : muEventType(luEventType)
        {
        }
        GuiEventNetworkNewsAndTOSWire() {}
    };

    // GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RELEASE.
    const u32 KU_NEWS_AND_TOS_RELEASE = 6;

}   // anonymous namespace

// ---- statics ------------------------------------------------------------------------
// The eight GUI event ids observed by this state (X360 dword_8205EF64, count 8; the count cell
// @0x8205EF84 == 8). Values dumped from the ARTIST rodata (headless IDA, 2026-08-04);
// corroborated by the committed siblings' recovered lists (BrnDebug observes {14, 6},
// Credits {6, 21}).
const s32 OnlinePlay::maiEventToObserve[] = { 14, 21, 6, 44, 248, 64, 189, 493 };   // @0x8205EF64 (XEX-attested)
const s32 OnlinePlay::miNumEventsObserved = 8;

// The state's static resource list (X360 .rdata @0x8205EF88; count cell @0x8205EFA0 == 3).
// Tuples dumped from the ARTIST rodata (headless IDA, 2026-08-04): three {apt-id,
// E_GUI_RESOURCETYPE_APT(4)} pairs, matching the sibling states' single-APT pattern.
const CgsGui::sResourceTuple OnlinePlay::maResourceTuplesToLoad[] =
{
    { 172u, CgsGui::E_GUI_RESOURCETYPE_APT },   // @0x8205EF88 (XEX-attested)
    { 190u, CgsGui::E_GUI_RESOURCETYPE_APT },   // @0x8205EF90 (XEX-attested)
    { 189u, CgsGui::E_GUI_RESOURCETYPE_APT },   // @0x8205EF98 (XEX-attested)
};
const s32 OnlinePlay::miNumResourcesToLoad = 3;

// The main-menu row localisation-key table (X360 off_82F267E4, 7 entries). Every pointer
// chased to its string in the ARTIST rodata (headless IDA dump, 2026-08-04). The table is
// bounded on both sides by foreign objects (the OnlinePause option keys before it, the
// actions table at +0x1C after it), confirming exactly 7 entries.
const char* OnlinePlay::KAPC_MAIN_MENU_TEXT[E_MAIN_MENU_OPTIONS_COUNT] =
{
    "$ONLINE_MAIN_MENU_OPTION_FREEBURN",         // [0] @0x82F267E4 -> 0x8205CB3C (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_IMAGE_GALLERY",    // [1] -> 0x8205CB14 (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_VIEW_CHALLENGES",  // [2] -> 0x8205CAE8 (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_UNRANKED",         // [3] -> 0x8205CAC4 (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_RANKED",           // [4] -> 0x8205CAA4 (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_SCOREBOARDS",      // [5] -> 0x8205CA7C (XEX-attested)
    "$ONLINE_MAIN_MENU_OPTION_NEWS",             // [6] -> 0x8205CA5C (XEX-attested)
};

// Picked-option -> state-event name table SelectOnlineMenuOption indexes (X360 off_82F26800).
// Every pointer chased to its string in the ARTIST rodata (headless IDA dump, 2026-08-04).
// Bound check: [7] onward (off_82F2681C/off_82F26820 = "Visible"/"Invisible") are separate
// named objects used by other screens -- the table is exactly 7 entries. The only readers of
// 0x82F26800 are this TU's ShowMainMenuOptions (loop bound) + SelectOnlineMenuOption (index);
// TO_IMG_GAL / TO_VIW_CHL / TO_SCOREB / TO_NEWS are additionally shared by a second screen's
// action table @0x82F272B0.., corroborating the exact spellings.
const char* OnlinePlay::KAPC_MAIN_MENU_STATE_ACTIONS_TEXT[E_MAIN_MENU_OPTIONS_COUNT] =
{
    "TO_FBURN",     // [0] FREEBURN        @0x82F26800 -> 0x8205CA50 (XEX-attested)
    "TO_IMG_GAL",   // [1] IMAGE_GALLERY   -> 0x8205CA44 (XEX-attested)
    "TO_VIW_CHL",   // [2] VIEW_CHALLENGES -> 0x8205CA38 (XEX-attested)
    "TO_UNRANKED",  // [3] UNRANKED        -> 0x8205CA2C (XEX-attested)
    "TO_RANKED",    // [4] RANKED          -> 0x8205CA20 (XEX-attested)
    "TO_SCOREB",    // [5] SCOREBOARDS     -> 0x8205CA14 (XEX-attested)
    "TO_NEWS",      // [6] NEWS            -> 0x8205CA0C (XEX-attested)
};

const char* OnlinePlay::KAPC_ANIMATION_STATES[2] =
{
    "Visible",      // @0x82F2681C -> 0x8205C31C
    "Invisible",    // @0x82F26820 -> 0x8204B13C
};

// ------------------------------------------------ OnEnter @ 0x8249BC18
void OnlinePlay::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // "New news" transition component + the network player-stats panel (virtual Construct, no
    // parent name); then the main-menu component (7 rows, no parent name, apt-id 0xFFFFFFFF).
    mNewNewsAnimation.Construct("NewNewsTransition", mpStateInterface, 0);
    mPlayerStatsDisplay.Construct("PlayerStats", mpStateInterface, 0);
    mMainMenuComponent.Construct("MenuItem", mpStateInterface, E_MAIN_MENU_OPTIONS_COUNT, 0,
                                 0xFFFFFFFFull);

    meSubState = E_SUBSTATE_LOADING_SCREEN;   // +0x2414 = 0

    // The copy source is the empty string, so the name buffer is zero-filled.
    std::strncpy(mPlayerStatsEvent.macPlayerName, "", KI_PLAYER_NAME_LENGTH);

    mPlayerStatsEvent.miWorldRank = 0;   // +0x2400
    mPlayerStatsEvent.mPlayerID   = 0;   // +0x23FC
    mpGuiCache              = 0;    // +0x241C
    mbInviteInProgress      = false;
    mbPerformingInvite      = false;

    mPlayerStatsEvent.Construct();   // NetworkPlayerStats::Construct on the +0x2378 record

    mpNotifyListenerHandle = XNotifyCreateListener(1);   // +0x2420 (XNOTIFY_SYSTEM areas)

    // DWARF locals cpp:143 / :148 / :153: show the local player's picture, put the CrashNav
    // flow to sleep and take the HUD down.
    GuiEventNetworkOutputPlayerTexture lOutputPlayerTexture;
    lOutputPlayerTexture.meOutput          = GuiEventNetworkOutputPlayerTexture::E_OUTPUT_PLAYER_IMAGE;
    lOutputPlayerTexture.mPlayerIDToOutput = -1;
    mpStateInterface->OutputGuiEvent(lOutputPlayerTexture);

    GuiEventActivateCrashNav lActivateCrashNav;
    lActivateCrashNav.muActivate = 0u;
    lActivateCrashNav.muParam = 0;
    mpStateInterface->OutputGuiEvent(lActivateCrashNav);

    GuiEventShowHideHud lShowHideHudEvent;
    lShowHideHudEvent.mbShow = false;
    mpStateInterface->OutputGuiEvent(lShowHideHudEvent);
}

// ------------------------------------------------ OnLeave @ 0x8249BDA8
void OnlinePlay::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // Inlined GuiEventPlayAptMovie (type 18, channel 41, size 20): the movie name is the empty
    // rodata sentinel (&unk_820046A7), level 3.
    mpStateInterface->PlayAptMovie("", 3);

    meSubState = E_SUBSTATE_LEFT_SCREEN;   // +0x2414 = 3
    mMainMenuComponent.Clear();            // component vtable slot 6
    mPlayerStatsDisplay.Destruct();

    // DWARF local cpp:328: stop outputting the player picture.
    GuiEventNetworkOutputPlayerTexture lOutputPlayerTexture;
    lOutputPlayerTexture.meOutput          = GuiEventNetworkOutputPlayerTexture::E_OUTPUT_OFF;
    lOutputPlayerTexture.mPlayerIDToOutput = -1;
    mpStateInterface->OutputGuiEvent(lOutputPlayerTexture);

    if (mpNotifyListenerHandle != 0)
    {
        CloseHandle(mpNotifyListenerHandle);
        mpNotifyListenerHandle = 0;
    }
}

// ------------------------------------------------ HandleControllerInput @ 0x824AD6A0
void OnlinePlay::HandleControllerInput(const CgsModule::Event* lpEvent)
{
    CGS_ASSERT_STREAM_AT(lpEvent != NULL, "Invalid event sent to OnlinePlay::HandleControllerInput", CGS_ARTIST_FILE, 487);

    if (meSubState == E_SUBSTATE_MAIN)
        HandleControllerInputMainMenu(
            reinterpret_cast<const GuiEventControllerInputPressed*>(lpEvent));
}

// ------------------------------------------------ HandleControllerInputMainMenu @ 0x824A7488
void OnlinePlay::HandleControllerInputMainMenu(const GuiEventControllerInputPressed* lpEvent)
{
    CGS_ASSERT_STREAM_AT(lpEvent != NULL,
    "Invalid event sent to OnlinePlay::HandleControllerInputMainMenu", CGS_ARTIST_FILE, 519);

    // The controller action id rides in the event's second word (raw payload view).
    const s32 liAction =
        *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(lpEvent) + 4);

    switch (liAction)
    {
        case ')':   // 0x29 -- component nav virtual, vtable slot +0x38.
            // MEASURED (headless-IDA vtable dump, 2026-08-04): the MenuComponent vptr is
            // off_82074068; slot +0x38 = 0x824E4DE8 = MenuComponent::HighlightPrevious
            // (li r4,0 + b SelectableGroup::HighlightPrevious).
            mMainMenuComponent.HighlightPrevious();
            break;

        case '*':   // 0x2A -- component nav virtual, vtable slot +0x34.
            // MEASURED: slot +0x34 = 0x824E4DE0 = HighlightNext (the folded
            // li r4,0 + b SelectableGroup::HighlightNext forwarder).
            mMainMenuComponent.HighlightNext();
            break;

        case '-':   // 0x2D
        case '2':   // 0x32 -- back out: suspend network, activate CrashNav, GO_BACK, post the leave cmd.
        {
            CgsGui::GuiEventNetworkSuspension lSuspend;
            lSuspend.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
            mpStateInterface->OutputGuiEvent(lSuspend);

            GuiEventActivateCrashNav lActivateCrashNav;
            lActivateCrashNav.muActivate = 1u;
            lActivateCrashNav.muParam = 0;
            // ARTIST's {8,191,12} + payload record on channel 40.
            mpStateInterface->OutputGuiEvent(lActivateCrashNav);

            SendStateEvent("GO_BACK");

            CgsGui::GuiStackEventQueue::GuiEventQueueLarge* lpOutQueue =
                mpStateInterface->GetOutputEventQueue();
            // GuiEvent<533> { 1, 533, 12, payload=0 } -- channel 40, 16 bytes.
            u32 lauRecord[4] = { 1u, 533u, 12u, 0u };
            lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(lauRecord), 40, 16);
            break;
        }

        case '1':   // 0x31 -- confirm/select the highlighted option.
        {
            const EMainMenuOptions leOption =
                static_cast<EMainMenuOptions>(mMainMenuComponent.miHighlightedIndex);

            if (!CheckPrivileges(leOption))
            {
                // OutputGuiEvent<GuiOverlayRequest> @0x824A76D0: wire {288, 184, 16, request},
                // channel 40, 304 bytes.
                GuiOverlayRequest lRequest;
                lRequest.Construct("CNOnlPrivErr");
                mpStateInterface->OutputGuiEvent(lRequest);
                break;
            }

            CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 561);

            // The offline options select immediately; the online-start options (freeburn / unranked /
            // ranked) show the "start online?" confirmation first, unless a start is already in
            // progress or there is no active game mode.
            if (leOption == E_MAIN_MENU_OPTIONS_FREEBURN ||
                leOption == E_MAIN_MENU_OPTIONS_UNRANKED ||
                leOption == E_MAIN_MENU_OPTIONS_RANKED)
            {
                const bool lbConfirm =
                    (!mpGuiCache->IsOnlineStartInProgress() && mpGuiCache->GetGameMode() != -1);
                if (lbConfirm)
                {
                    // OutputGuiEvent<GuiOverlayRequest> @0x824A7698: wire {288, 184, 16, request},
                    // channel 40, 304 bytes.
                    GuiOverlayRequest lRequest;
                    lRequest.Construct("CNOnlStrtQn");
                    mpStateInterface->OutputGuiEvent(lRequest);
                }
                else
                {
                    SelectOnlineMenuOption(leOption);
                }
            }
            else
            {
                SelectOnlineMenuOption(leOption);
            }
            break;
        }

        case '4':   // 0x34 -- open the friends menu.
            ShowFriendsMenu();
            break;

        case '6':   // 0x36
            SendStateEvent("TOGGLE_LEFT");
            break;

        case '7':   // 0x37
            SendStateEvent("TOGGLE_RIGHT");
            break;

        default:
            break;
    }
}

// ------------------------------------------------ HandleGuiCacheEvent @ 0x824858A0
void OnlinePlay::HandleGuiCacheEvent(const GuiEventCache* lpEvent)
{
    // GuiEventCache::mpCachePointer (DWARF BrnGuiEventTypeDefs.h:826), read at each use: ARTIST holds no local.
    CGS_ASSERT_STREAM_AT(lpEvent->mpCachePointer != NULL, "Invalid cache in OnlinePlay::HandleGuiCacheEvent", CGS_ARTIST_FILE, 745);

    if (mpGuiCache == NULL)
        mpGuiCache = lpEvent->mpCachePointer;

    mbInviteInProgress = mpGuiCache->IsInviteInProgress();     // cache +0x4B4D
    mbPerformingInvite = mpGuiCache->IsPerformingInvite();     // cache +0x4B4F
}

// ------------------------------------------------ CheckPrivileges @ 0x82485968
bool OnlinePlay::CheckPrivileges(EMainMenuOptions leOption)
{
    const bool lbMultiplayerAllowed = mpGuiCache->IsMultiplayerAllowed();

    switch (leOption)
    {
        case E_MAIN_MENU_OPTIONS_FREEBURN:
        case E_MAIN_MENU_OPTIONS_UNRANKED:
        case E_MAIN_MENU_OPTIONS_RANKED:
            return lbMultiplayerAllowed;

        case E_MAIN_MENU_OPTIONS_IMAGE_GALLERY:
        case E_MAIN_MENU_OPTIONS_VIEW_CHALLENGES:
        case E_MAIN_MENU_OPTIONS_SCOREBOARDS:
        case E_MAIN_MENU_OPTIONS_NEWS:
            return true;

        default:
            CGS_FAIL_AT("Invalid menu option", CGS_ARTIST_FILE, 872 /* ARTIST 0x824859F0 */);
            return false;
    }
}

// ------------------------------------------------ SelectOnlineMenuOption @ 0x8249C090
void OnlinePlay::SelectOnlineMenuOption(EMainMenuOptions leOption)
{
    SendStateEvent(KAPC_MAIN_MENU_STATE_ACTIONS_TEXT[leOption]);

    if (leOption == E_MAIN_MENU_OPTIONS_FREEBURN ||
        leOption == E_MAIN_MENU_OPTIONS_UNRANKED ||
        leOption == E_MAIN_MENU_OPTIONS_RANKED)
    {
        CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 898);

        // The cache's ranked / freeburn join intent (DWARF BrnGuiCache.h:967 / :980; +0x4B51 / +0x4B52): ARTIST
        // 0x8249C100..0x8249C148 tests the options one by one and shares the freeburn reset of the last two.
        if (leOption == E_MAIN_MENU_OPTIONS_FREEBURN)
        {
            mpGuiCache->SetDoJoinOnlineRankedGame(false);
            mpGuiCache->SetDoJoinOnlineFreeburnGame(true);
        }
        else if (leOption == E_MAIN_MENU_OPTIONS_UNRANKED)
        {
            mpGuiCache->SetDoJoinOnlineRankedGame(false);
            mpGuiCache->SetDoJoinOnlineFreeburnGame(false);
        }
        else if (leOption == E_MAIN_MENU_OPTIONS_RANKED)
        {
            mpGuiCache->SetDoJoinOnlineRankedGame(true);
            mpGuiCache->SetDoJoinOnlineFreeburnGame(false);
        }

        // GuiEvent<268> { 1, 268, 12 } -- channel 40, 16 bytes (ARTIST 0x8249C14C..0x8249C174).
        GuiNetworkPrepareGameEvent lEvent;   // DWARF cpp:912
        mpStateInterface->OutputGuiEvent(lEvent);
    }

    mpGuiCache->SetEnteredOnlineViaEasyDrive(false);   // +0x4B53 (cleared for every option)
}

// ------------------------------------------------ ShowMainMenuOptions @ 0x8249BF58
void OnlinePlay::ShowMainMenuOptions()
{
    // DWARF locals liIndex / lpStats (cpp:652/653; lpStats starts NULL, ARTIST 0x8249BF78) and
    // lLocalPlayerStatsRequest (cpp:689).
    int32_t liIndex;
    const BrnNetwork::NetworkPlayerStats* lpStats = NULL;

    mMainMenuComponent.SetupMenu(E_MAIN_MENU_OPTIONS_COUNT, true);
    for (liIndex = 0; liIndex < E_MAIN_MENU_OPTIONS_COUNT; ++liIndex)
        mMainMenuComponent.SetText(liIndex, KAPC_MAIN_MENU_TEXT[liIndex]);

    // With no hard disk the online / gallery / challenge / (un)ranked options are unavailable.
    if (!CgsSystem::HardwareInit::IsHardDiskAvailable())
    {
        mMainMenuComponent.DisableSelectable(E_MAIN_MENU_OPTIONS_FREEBURN);
        mMainMenuComponent.DisableSelectable(E_MAIN_MENU_OPTIONS_IMAGE_GALLERY);
        mMainMenuComponent.DisableSelectable(E_MAIN_MENU_OPTIONS_VIEW_CHALLENGES);
        mMainMenuComponent.DisableSelectable(E_MAIN_MENU_OPTIONS_UNRANKED);
        mMainMenuComponent.DisableSelectable(E_MAIN_MENU_OPTIONS_RANKED);
        // Re-settle the highlight onto a still-enabled row (component nav virtual, slot +0x34).
        // MEASURED (headless-IDA vtable dump, 2026-08-04): slot +0x34 = 0x824E4DE0 =
        // HighlightNext -- walk FORWARD to the first enabled row (SCOREBOARDS/NEWS).
        mMainMenuComponent.HighlightNext();
    }

    mPlayerStatsDisplay.SetState(GuiNetworkPlayerStats::E_STATE_VISIBLE);

    // Show the local player's own record only once a name has been set.
    if (mPlayerStatsEvent.macPlayerName[0] != '\0')
        lpStats = &mPlayerStatsEvent;
    mPlayerStatsDisplay.SetInfo(mPlayerStatsEvent.macPlayerName, mPlayerStatsEvent.miWorldRank,
                                lpStats, 0, false, mpGuiCache);

    // The empty GuiEventNetworkLocalPlayerStatsRequest (DWARF GuiEvent<257> typedef, X360 id 259):
    // the inlined OutputGuiEvent queues {1, 259, 12} on channel 40 with no payload store
    // (ARTIST 0x8249C058..0x8249C080).
    GuiEventNetworkLocalPlayerStatsRequest lLocalPlayerStatsRequest;
    mpStateInterface->OutputGuiEvent(lLocalPlayerStatsRequest);
}

// ------------------------------------------------ ShowMainMenuScreen @ 0x8249BE98
void OnlinePlay::ShowMainMenuScreen()
{
    // Inlined GuiEventPlayAptMovie (type 18, channel 41, size 20): play this screen's apt movie.
    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[maResourceTuplesToLoad[0].muId], 3);

    meSubState = E_SUBSTATE_LOADING_COMPONENTS;   // +0x2414 = 1

    // X360: GuiCache::ClearExpectedAptComponentList(cache, 0) -> the committed per-flow clear;
    // MenuComponent::AppendExpectedAptComponent(&menu, 0, cache) @0x824E2DE0;
    // GuiNetworkPlayerStats::AppendExpectedAptComponent(&stats, 0, cache);
    // sub_824F87C0(cache, 0, name) == GuiCache::AppendExpectedAptComponent(GuiFlow, const char*)
    // (the name-taking entry, X360-attested @0x824F87C0 in BrnGuiCache.h).
    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    mMainMenuComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
    mPlayerStatsDisplay.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
    mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mNewNewsAnimation.GetName());
}
// ------------------------------------------------ Update
void OnlinePlay::Update()
{


    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize); lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                // No menu input while an invite is being set up or carried out.
                if (!mbInviteInProgress && !mbPerformingInvite)
                    HandleControllerInput(lpEvent);
                break;

            case 14:
            case 21:
            case 44:
                break;

            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(reinterpret_cast<const GuiEventCache*>(lpEvent));
                break;

            case KI_EVENT_OVERLAY_COMPLETE:
            {
                // The "start online?" question was answered: OK selects the highlighted option.
                const EMainMenuOptions leOption =
                    static_cast<EMainMenuOptions>(mMainMenuComponent.GetHighlightedIndex());
                CGS_ASSERT_AT(lpEvent != NULL, "lpOverlayCompleteEvent", CGS_ARTIST_FILE, 770);

                const GuiOverlayCompletePayload* lpComplete =
                    static_cast<const GuiOverlayCompletePayload*>(lpEvent);
                if (lpComplete->mOverlayId == CgsIDCompress("CNOnlStrtQn") &&
                    lpComplete->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
                {
                    SelectOnlineMenuOption(leOption);
                }
                break;
            }

            case KI_EVENT_PLAYER_STATS:
                HandlePlayerStatsEvent(lpEvent);
                break;

            case 493:
                CGS_ASSERT_AT(lpEvent != NULL, "lpEvent", CGS_ARTIST_FILE, 794);
                break;

            default:
                CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE << " at line " << 235 << "\n", CGS_ARTIST_FILE, 235);
                break;
        }
    }
    mpInGuiEventQueue->Clear();

    CheckForCompletedLoads();
    mMainMenuComponent.Update();
    mPlayerStatsDisplay.Update();

    // Waiting on the sign-in guide ShowFriendsMenu opened.
    if (meSubState == E_SUBSTATE_WAIT_SIGN_IN_FINISH)
    {
        DWORD luNotificationId    = 0;
        ULONG_PTR luNotificationParam = 0;
        if (XNotifyGetNext(mpNotifyListenerHandle, 0, &luNotificationId, &luNotificationParam))
        {
            if (luNotificationId == XN_SYS_UI)
            {
                if (luNotificationParam == 0)
                {
                    CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 266);
                    if (XUserGetSigninState(mpGuiCache->GetActiveControllerIndex()) ==
                        eXUserSigninState_SignedInToLive)
                    {
                        XShowFriendsUI(mpGuiCache->GetActiveControllerIndex());
                    }
                    meSubState = E_SUBSTATE_MAIN;
                }
            }
            else if (luNotificationId == XN_LIVE_INVITE_ACCEPTED)
            {
                CGS_FAIL_STREAM_AT("Invite notification processed by Online main menu screen. This could break cross game invites\n",
    CGS_ARTIST_FILE, 279);
            }
        }
    }
}

// ------------------------------------------------ CheckForCompletedLoads
void OnlinePlay::CheckForCompletedLoads()
{
    CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 362);

    if (meSubState == E_SUBSTATE_LOADING_SCREEN)
    {
        const bool lbAllResourcesLoaded = mpGuiCache->EnsureResourcesAreLoaded(   // DWARF cpp:360
            maResourceTuplesToLoad, static_cast<u32>(miNumResourcesToLoad));
        if (lbAllResourcesLoaded)
        {
            ShowMainMenuScreen();
        }
    }
    else if (meSubState == E_SUBSTATE_LOADING_COMPONENTS)
    {
        if (mpGuiCache == NULL || !mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            return;

        // The overlay waits finished once the screen is up: eight straight-line requests in ARTIST
        // (0x824A7298..0x824A7370, each string its own literal; the DWARF local is lOverlayFinished, cpp:379).
        GuiOverlayWaitFinishRequest lOverlayFinished;
        lOverlayFinished.Construct("CNOnlLvgGame");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("CNOnlEntGame");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("CNOnlLchGame");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("CNOnlLchGmH");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("OnHReturnOn");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("OnCReturnOn");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("OnHEnterOn");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);
        lOverlayFinished.Construct("OnCEnterOn");
        mpStateInterface->OutputGuiEvent(lOverlayFinished);

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        meSubState = E_SUBSTATE_MAIN;
        mPlayerStatsDisplay.SetComponentLoaded();

        // One call per arm (ARTIST 0x824A7394..: `li r6,0` / the animation address are set before the test).
        if (mpGuiCache->GetMenuOptionsData()->IsThereUnreadNews())
            mNewNewsAnimation.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[0], false);
        else
            mNewNewsAnimation.AddOutputAptViewState("apt_Transition", KAPC_ANIMATION_STATES[1], false);

        // A lobby disconnect latched while away: show its popup now, then forget it.
        // DWARF local lDisconnnectOverlayRequest (cpp:422); ARTIST reads the error twice off the cache (no local).
        const s32 liDisconnectReason = mpGuiCache->GetDoDisconnectPopupError();
        if (liDisconnectReason != 0)
        {
            GuiOverlayRequest lDisconnnectOverlayRequest;
            if (liDisconnectReason == KI_DISCONNECT_REASON_DEDICATED_POPUP)
                lDisconnnectOverlayRequest.Construct("CNLobbyDiscD");
            else
                lDisconnnectOverlayRequest.Construct("CNLobbyDisc");
            mpStateInterface->OutputGuiEvent(lDisconnnectOverlayRequest);
            mpGuiCache->SetDoDisconnectPopup(NULL);
        }

        // The hard-disk request builds its record through the inlined Construct(CgsID) (ARTIST 0x824A7430..0x824A744C:
        // CgsIDCompress("OnReqHDD"), then the id store and the three zeroing stores in the slot the popup used).
        if (!CgsSystem::HardwareInit::IsHardDiskAvailable())
        {
            GuiOverlayRequest lHardDiskOverlayRequest;
            lHardDiskOverlayRequest.Construct(CgsIDCompress("OnReqHDD"));
            mpStateInterface->OutputGuiEvent(lHardDiskOverlayRequest);
        }

        ShowMainMenuOptions();

        GuiEventNetworkNewsAndTOS lNewsAndTOSEvent;
        lNewsAndTOSEvent.meEventType = GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RELEASE;
        mpStateInterface->OutputGuiEvent(lNewsAndTOSEvent);
    }
}

// ------------------------------------------------ HandlePlayerStatsEvent
void OnlinePlay::HandlePlayerStatsEvent(const CgsModule::Event* lpEvent)
{
    CGS_ASSERT_STREAM_AT(lpEvent != NULL, "Invalid event sent to OnlinePlay::HandlePlayerStatsEvent", CGS_ARTIST_FILE, 708);

    if (!CgsSystem::HardwareInit::IsHardDiskAvailable())
        return;

    mPlayerStatsEvent = *reinterpret_cast<const GuiEventNetworkPlayerStats*>(lpEvent);
    if (mPlayerStatsDisplay.IsComponentLoaded())
    {
        mPlayerStatsDisplay.SetInfo(mPlayerStatsEvent.macPlayerName, mPlayerStatsEvent.miWorldRank,
                                    &mPlayerStatsEvent, 0, false, mpGuiCache);
    }
}

// ------------------------------------------------ ShowFriendsMenu
void OnlinePlay::ShowFriendsMenu()
{
    if (mpGuiCache == NULL)
        return;

    // ARTIST falls into the sign-in arm (0x82485A3C `beq` jumps to the friends UI).
    if (XUserGetSigninState(mpGuiCache->GetActiveControllerIndex()) !=
        eXUserSigninState_SignedInToLive)
    {
        XShowSigninUI(KU_SIGNIN_UI_PANES, KU_SIGNIN_UI_ONLINE_ENABLED);
        meSubState = E_SUBSTATE_WAIT_SIGN_IN_FINISH;
    }
    else
    {
        XShowFriendsUI(mpGuiCache->GetActiveControllerIndex());
    }
}
}   // namespace BrnGui

#undef CGS_ARTIST_FILE
