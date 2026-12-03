// GameSource/Gui/Flow/Screen/States/BrnOnlineQuickCustomCreate.cpp
//
// BrnGui::OnlineQuickCustomCreate -- the online main menu (ON_QK_CST_CR: quick / custom /
// create match). The twelve bodies, read off the console asm:
//
//   OnEnter / OnLeave / Update          the lifecycle and the internal-state chain
//   UpdateGetCache                      adopt the cache, flag the game options for reset
//                                       and post the online ticker (GUI 537)
//   UpdateLoadResources                 load ON_QMCMCM + its package, register components
//   UpdateLoadComponents                fill the three menu rows
//   UpdateRunning                       controller presses
//   UpdatePermanent                     disconnected (GUI 44) latches the error and goes back
//   HandleControllerInputPressed        up / down / select / back / friends
//   ProcessSelectedMenuOption           the picked row's state event
//   ShowFriendsMenu                     the guide's friends list (sign-in first if needed)
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with the native record sizes.

#include "GameSource/Gui/Flow/Screen/States/BrnOnlineQuickCustomCreate.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineQuickCustomCreate.cpp"
#include <xtl.h>
#include <cstddef>                                                        // offsetof (wire records)
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventTickerCustomMessage / GuiEventTickerClearMessages
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventActivateCrashNav, GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Input/GameInputActions.h"                            // EGameInputActions

namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: controller press, disconnected, gui cache, 493.
    const s32 OnlineQuickCustomCreate::maiEventToObserve[4] = { 6, 44, 64, 493 };
    const s32 OnlineQuickCustomCreate::miNumEventsObserved  = 4;

    // ON_QMCMCM and the matchmaking package.
    const CgsGui::sResourceTuple OnlineQuickCustomCreate::maResourcesToLoad[] =
    {
        { 173, CgsGui::E_GUI_RESOURCETYPE_APT },
        { 190, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const u32 OnlineQuickCustomCreate::muNumResourcesToLoad = 2;

    const char OnlineQuickCustomCreate::KAC_NEW_NEWS_ANIMATION_COMPONENT[18] = "NewNewsTransition";
    const char OnlineQuickCustomCreate::KAC_MAIN_MENU_COMPONENT[9]           = "MenuItem";

    const char* OnlineQuickCustomCreate::KAPC_MAIN_MENU_TEXT[E_MAIN_MENU_OPTIONS_COUNT] =
    {
        "$ONLINE_MAIN_MENU_OPTION_QUICK_MATCH",
        "$ONLINE_MAIN_MENU_OPTION_CUSTOM_MATCH",
        "$ONLINE_MAIN_MENU_OPTION_CREATE_MATCH"
    };

    const char* OnlineQuickCustomCreate::KAPC_MAIN_MENU_STATE_ACTIONS_TEXT[E_MAIN_MENU_OPTIONS_COUNT] =
    {
        "TO_QWK_MAT", "TO_CUST_MAT", "TO_GAME_OPT"
    };

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type

        const s32 KI_CHANNEL_GUI_OUT = 40;

        const s32 KI_EVENT_CONTROLLER_INPUT       = 6;
        const s32 KI_EVENT_NETWORK_DISCONNECTED   = 44;
        const s32 KI_EVENT_GUI_CACHE              = 64;
        const s32 KI_EVENT_COLLISION_WORLD        = 493;

        // The movie UpdateLoadResources plays: the screen's own package.
        const u32 KU_MAIN_MENU_MOVIE_RESOURCE = 173;
        const s32 KI_APT_MOVIE_LEVEL          = 3;
        const char* const KPC_EMPTY_STRING    = "";

        const u64 KU64_NO_APT_ID = 0xFFFFFFFFull;   // the menu's "no apt id" (32-bit -1, zero-extended)



        // The ticker line, by the kind of online game being joined; ticker string type 2.
        const s32  KI_TICKER_STRING_TYPE      = 2;

        // The guide: system notification areas, the sign-in states, the "UI closed" notice
        // and the invite-accepted notice; the sign-in panel shows one pane, online-enabled
        // profiles only.
        const unsigned long long KU64_NOTIFY_AREA_SYSTEM = 1;
        const u32 KU_SIGNIN_UI_PANES                     = 1;
        const u32 KU_SIGNIN_UI_ONLINE_ENABLED_ONLY       = 2;

        // ---- in-queue payload views (the queue hands out the header-stripped payload) ----
        struct ControllerButtonPayload : public CgsModule::Event
        {
            s32 miPadId;      // +0x00
            s32 miButtonId;   // +0x04 (the input action id)
        };

        // The gui-cache event (the assert text names its field mpCachePointer).
        struct GuiEventCachePayload : public CgsModule::Event
        {
            GuiCache* mpCachePointer;   // +0x00
        };

        // { 2072, 537, 12, the ticker message }, channel 40, 2084 bytes.
        typedef CgsGui::GuiEventOut<GuiEventTickerCustomMessage> GuiEventTickerCustomMessageWire;
        // { 2, 536, 12, <two zero bytes> }, channel 40, 16 bytes.
        typedef CgsGui::GuiEventOut<GuiEventTickerClearMessages> GuiEventTickerClearMessagesWire;

        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventActivateCrashNav>) == 20), "activate-crashnav record is 20 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventTickerCustomMessageWire) == 2084), "ticker record is 2084 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventTickerClearMessagesWire) == 16), "ticker-clear record is 16 bytes");
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void OnlineQuickCustomCreate::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mMainMenuComponent.Construct(KAC_MAIN_MENU_COMPONENT, mpStateInterface,
                                     E_MAIN_MENU_OPTIONS_COUNT, 0, KU64_NO_APT_ID);
        mNewNewsAnimation.Construct(KAC_NEW_NEWS_ANIMATION_COMPONENT, mpStateInterface, 0);

        mpGuiCache      = 0;
        meInternalState = E_INTERNALSTATE_GETCACHE;

        // The menu owns the screen: CrashNav down, HUD hidden.
        GuiEventActivateCrashNav lDeactivateCrashNav;
        lDeactivateCrashNav.muActivate = 0u;
        lDeactivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lDeactivateCrashNav);

        GuiEventShowHideHud lShowHideHudEvent;
        lShowHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lShowHideHudEvent);

        mhNotifyListener = XNotifyCreateListener(KU64_NOTIFY_AREA_SYSTEM);
    }

    // ================================================================================
    //  OnLeave
    // ================================================================================
    void OnlineQuickCustomCreate::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level.
        mpStateInterface->PlayAptMovie(KPC_EMPTY_STRING, KI_APT_MOVIE_LEVEL);

        meInternalState = E_INTERNALSTATE_LEFT;
        mMainMenuComponent.Clear();

        GuiEventTickerClearMessages lClearTicker;
        lClearTicker.mbForceFadeOut = false;
        lClearTicker.mbDeleteChallengeMessages = false;
        mpStateInterface->OutputGuiEvent(lClearTicker);

        if (mhNotifyListener != 0)
        {
            CloseHandle(mhNotifyListener);
            mhNotifyListener = 0;
        }
    }

    // ================================================================================
    //  Update -- each step stores its state on entry and drops into the next one once it
    //  completes. The sign-in wait polls the guide. The permanent handlers then run, the
    //  in-queue is cleared and the menu updates.
    // ================================================================================
    void OnlineQuickCustomCreate::Update()
    {
        switch (meInternalState)
        {
        case E_INTERNALSTATE_GETCACHE:
            UpdateGetCache();
            // fall through

        case E_INTERNALSTATE_LOADSCREEN:
            meInternalState = E_INTERNALSTATE_LOADSCREEN;
            if (!UpdateLoadResources())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_LOADCOMPONENTS:
            meInternalState = E_INTERNALSTATE_LOADCOMPONENTS;
            if (!UpdateLoadComponents())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_RUNNING:
            meInternalState = E_INTERNALSTATE_RUNNING;
            UpdateRunning();
            break;

        case E_INTERNALSTATE_LEFT:
            break;

        case E_SUBSTATE_WAIT_SIGN_IN_FINISH:
        {
            // Uninitialised: XNotifyGetNext fills both (ARTIST stores nothing before 0x824AB0F0).
            DWORD luNotificationId;
            ULONG_PTR luNotificationParam;
            if (XNotifyGetNext(mhNotifyListener, 0, &luNotificationId, &luNotificationParam) != 0)
            {
                // A switch on the notification: XN_SYS_UI is tested first and placed last
                // (ARTIST 0x824AB100 beq to 0x824AB150).
                switch (luNotificationId)
                {
                case XN_SYS_UI:
                    // The sign-in panel closed: open the friends list if the profile is now
                    // on the service, and go back to the menu either way.
                    if (luNotificationParam == 0)
                    {
                        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 183);
                        if (XUserGetSigninState(static_cast<u32>(mpGuiCache->GetActiveControllerIndex())) ==
                            eXUserSigninState_SignedInToLive)
                        {
                            XShowFriendsUI(static_cast<u32>(mpGuiCache->GetActiveControllerIndex()));
                        }
                        meInternalState = E_INTERNALSTATE_RUNNING;
                    }
                    break;
                case XN_LIVE_INVITE_ACCEPTED:
                    CGS_FAIL_STREAM_AT("Invite notification processed by Online main menu screen. "
                                                "This could break cross game invites\n",
                                         CGS_ARTIST_FILE, 196);
                    break;
                }
            }
            break;
        }

        default:
            // Streamed in place, as ARTIST builds it (cpp:218).
            CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                 CGS_ARTIST_FILE, 218);
            break;
        }

        UpdatePermanent();

        mpInGuiEventQueue->Clear();

        mMainMenuComponent.Update();
    }

    // ================================================================================
    //  UpdateGetCache -- take the cache from the first gui-cache event in the in-queue,
    //  flag the online game options for a reset and post the ticker line.
    // ================================================================================
    void OnlineQuickCustomCreate::UpdateGetCache()
    {
        CGS_ASSERT_AT(0 == mpGuiCache, "NULL == mpGuiCache", CGS_ARTIST_FILE, 308);



        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCachePayload* lpCacheEvent =
                    static_cast<const GuiEventCachePayload*>(lpEvent);
                CGS_ASSERT_AT(0 != lpCacheEvent->mpCachePointer,
                           "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 318);

                mpGuiCache = lpCacheEvent->mpCachePointer;
                mpGuiCache->SetResetOnlineGameOptions(true);

                GuiEventTickerCustomMessage lTicker;
                lTicker.Construct(true, false, true, false);

                const char* lpacTickerText = "ONLINE_UNRANKED_TICKER_TEXT";
                if (mpGuiCache->GetDoJoinOnlineRankedGame())
                {
                    lpacTickerText = "ONLINE_RANKED_TICKER_TEXT";
                }
                else if (mpGuiCache->GetDoJoinOnlineFreeburnGame())
                {
                    lpacTickerText = "ONLINE_FREEBURN_TICKER_TEXT";
                }
                lTicker.AddString(lpacTickerText, KI_TICKER_STRING_TYPE);

                mpStateInterface->OutputGuiEvent(lTicker);
                break;
            }
        }

        CGS_ASSERT_AT(0 != mpGuiCache, "NULL != mpGuiCache", CGS_ARTIST_FILE, 346);
    }

    // ================================================================================
    //  UpdateLoadResources -- load the packages, play the menu and register its components.
    // ================================================================================
    bool OnlineQuickCustomCreate::UpdateLoadResources()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 361);

        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_MAIN_MENU_MOVIE_RESOURCE],
                                           KI_APT_MOVIE_LEVEL);

            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mMainMenuComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mNewNewsAnimation.GetName());
            return true;
        }
        return false;
    }

    // ================================================================================
    //  UpdateLoadComponents -- once every component is up, fill the three menu rows.
    // ================================================================================
    bool OnlineQuickCustomCreate::UpdateLoadComponents()
    {
        if (mpGuiCache == 0 || !mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            return false;
        }

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

        mMainMenuComponent.SetupMenu(E_MAIN_MENU_OPTIONS_COUNT, true);
        for (s32 liRow = 0; liRow < E_MAIN_MENU_OPTIONS_COUNT; ++liRow)
        {
            mMainMenuComponent.SetText(liRow, KAPC_MAIN_MENU_TEXT[liRow]);
        }

        mNewNewsAnimation.AddOutputAptViewState("apt_Transition", "Invisible", false);
        return true;
    }

    // ================================================================================
    //  UpdateRunning -- controller presses.
    // ================================================================================
    void OnlineQuickCustomCreate::UpdateRunning()
    {


        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liEventId == KI_EVENT_CONTROLLER_INPUT)
            {
                HandleControllerInputPressed(lpEvent);
            }
        }
    }

    // ================================================================================
    //  UpdatePermanent -- disconnected latches the error for the popup and goes back.
    // ================================================================================
    void OnlineQuickCustomCreate::UpdatePermanent()
    {


        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liEventId == KI_EVENT_NETWORK_DISCONNECTED)
            {
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 543);
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("GO_BACK");
            }
            else if (liEventId == KI_EVENT_COLLISION_WORLD)
            {
                // The collision-world request handler, inlined: only its event assert remains.
                CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 597);
            }
        }
    }

    // ================================================================================
    //  HandleControllerInputPressed -- only the running menu takes input.
    // ================================================================================
    void OnlineQuickCustomCreate::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
    {
        if (meInternalState != E_INTERNALSTATE_RUNNING)
        {
            return;
        }

        const ControllerButtonPayload* lpInput = static_cast<const ControllerButtonPayload*>(lpEvent);
        switch (lpInput->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_UP:
            mMainMenuComponent.HighlightPrevious();
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            mMainMenuComponent.HighlightNext();
            break;

        case E_GAMEINPUTACTIONS_GUI_SELECT:
            ProcessSelectedMenuOption(
                static_cast<EMainMenuOptions>(mMainMenuComponent.GetHighlightedIndex()));
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            SendStateEvent("GO_BACK");
            break;

        case E_GAMEINPUTACTIONS_GUI_OPTION1:
            ShowFriendsMenu();
            break;

        default:
            break;
        }
    }

    // ================================================================================
    //  ProcessSelectedMenuOption -- the picked row's state event.
    // ================================================================================
    void OnlineQuickCustomCreate::ProcessSelectedMenuOption(EMainMenuOptions leOption)
    {
        SendStateEvent(KAPC_MAIN_MENU_STATE_ACTIONS_TEXT[leOption]);
    }

    // ================================================================================
    //  ShowFriendsMenu -- the friends list needs a profile on the service; without one the
    //  sign-in panel goes up first and the sign-in wait takes over.
    // ================================================================================
    void OnlineQuickCustomCreate::ShowFriendsMenu()
    {
        if (mpGuiCache == 0)
        {
            return;
        }

        if (XUserGetSigninState(static_cast<u32>(mpGuiCache->GetActiveControllerIndex())) !=
            eXUserSigninState_SignedInToLive)
        {
            XShowSigninUI(KU_SIGNIN_UI_PANES, KU_SIGNIN_UI_ONLINE_ENABLED_ONLY);
            meInternalState = E_SUBSTATE_WAIT_SIGN_IN_FINISH;
            return;
        }

        XShowFriendsUI(static_cast<u32>(mpGuiCache->GetActiveControllerIndex()));
    }
}
