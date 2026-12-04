// GameSource/Gui/Flow/Screen/States/BrnOnlineGameOptionsSummary.cpp
//
// BrnGui::OnlineGameOptionsSummary -- the online game-options summary screen (ON_CRSUM). The
// seventeen bodies, read off the console asm:
//
//   OnEnter / OnLeave / Update          the lifecycle
//   CheckForCompletedLoads              ON_CRSUM + the route-info package, then the components
//   HandleGuiCacheEvent                 adopt the cache, register the components
//   HandleControllerInput(+CreateGame/+SaveOptions)
//                                       the summary page (rounds, done, save) and the save page
//                                       (slots, overwrite question)
//   ShowGameOptionsScreen / ShowSaveScreen / SetupSaveMenuText / SetupHelpBar
//   FinishedCreatingGame                create the game (or set the free-burn lobby's params)
//                                       behind the "entering game" overlay
//   HandleInGameEvent / HandleInGameFailedEvent / HandleOverlayComplete
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with host sizeof sizes.

#include "GameSource/Gui/Flow/Screen/States/BrnOnlineGameOptionsSummary.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineGameOptionsSummary.cpp"
#include <cstring>                                                        // std::memcpy
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // CgsLanguage::LanguageManager
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventShowHideSatNav / GuiChallengeSelectedEvent
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventActivateCrashNav / overlay requests / GuiAudioTriggerEvent
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"                // FreeburnChallengeManager
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"                      // OptionsDataProfile (the saved routes)
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"           // GuiEventNetworkCreateGame
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"           // GuiEventNetworkGameParams
#include "GameSource/Input/GameInputActions.h"                            // EGameInputActions
#include "SharedClasses/DataLists/ChallengeListEntry.h"                   // BrnResource::ChallengeListEntry

namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: 14, apt ONLOAD, controller press, gui cache,
    // disconnected, in-game, in-game failed, the satnav record and overlay complete.
    const s32 OnlineGameOptionsSummary::maiEventToObserve[9] = { 14, 21, 6, 64, 44, 50, 51, 213, 189 };
    const s32 OnlineGameOptionsSummary::miNumEventsObserved  = 9;

    // ON_CRSUM and the route-info package.
    const CgsGui::sResourceTuple OnlineGameOptionsSummary::maResourceTuplesToLoad[] =
    {
        { 177, CgsGui::E_GUI_RESOURCETYPE_APT },
        { 191, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const s32 OnlineGameOptionsSummary::miNumResourcesToLoad = 2;

    const char OnlineGameOptionsSummary::KAC_TITLE_TEXT_COMPONENT[11]   = "Title_text";
    const char OnlineGameOptionsSummary::KAC_MENU_OPTIONS_COMPONENT[9]  = "MenuItem";
    const char OnlineGameOptionsSummary::KAC_ROUTE_INFO_NAME[10]        = "RouteInfo";
    const char OnlineGameOptionsSummary::KAC_UP_ARROW_COMPONENT[13]     = "ArrowUp_anim";
    const char OnlineGameOptionsSummary::KAC_DOWN_ARROW_COMPONENT[15]   = "ArrowDown_anim";
    const char OnlineGameOptionsSummary::KAC_HELP_BAR_COMPONENT[7]      = "Button";

    const char* OnlineGameOptionsSummary::KPC_ARROW_ANIMATION_STATES[3] =
    {
        "invisible", "visible", "animate"
    };

    const char OnlineGameOptionsSummary::KAC_SUMMARY_TITLE_STRING_ID[34]      = "$PAGE_HEADING_GAME_OPTION_SUMMARY";
    const char OnlineGameOptionsSummary::KAC_SAVE_OPTIONS_TITLE_STRING_ID[32] = "$PAGE_HEADING_SAVE_GAME_OPTIONS";

    const char* OnlineGameOptionsSummary::KPC_MAIN_MENU_OPTION_STRING_IDS[KI_NUM_MAIN_MENU_OPTIONS] =
    {
        "$ONLINE_GAME_OPTION_DONE", "$ONLINE_GAME_OPTION_SAVE_DONE"
    };

    const char OnlineGameOptionsSummary::KPC_EMPTY_SLOT_STRING_IDS[30] = "ONLINE_GAME_OPTION_EMPTY_SLOT";
    const char OnlineGameOptionsSummary::KPC_SLOT_STRING_FORMAT_ID[24] = "ONLINE_GAME_OPTION_SLOT";
    const char OnlineGameOptionsSummary::KPC_SLOT_STRING_ID[28]        = "$ONLINE_GAME_OPTION_SLOT_%d";

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type

        // ARTIST 0x82060BE8 records this source path from the original unity build.
        const char KAC_ARTIST_ASSERT_FILE[] = "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineGameOptionsSummary.cpp";

        const s32 KI_CHANNEL_GUI_OUT = 40;

        const s32 KI_EVENT_CONTROLLER_INPUT     = 6;
        const s32 KI_EVENT_OBSERVED_NO_ARM_14   = 14;
        const s32 KI_EVENT_APT_ONLOAD           = 21;    // observed, no arm
        const s32 KI_EVENT_NETWORK_DISCONNECTED = 44;
        const s32 KI_EVENT_IN_GAME              = 50;
        const s32 KI_EVENT_IN_GAME_FAILED       = 51;
        const s32 KI_EVENT_GUI_CACHE            = 64;
        const s32 KI_EVENT_OVERLAY_COMPLETE     = 189;
        const s32 KI_EVENT_SHOW_HIDE_SATNAV     = 213;   // observed, no arm

        // The movie CheckForCompletedLoads plays: the screen's own package.
        const u32 KU_SUMMARY_MOVIE_RESOURCE = 177;
        const s32 KI_APT_MOVIE_LEVEL        = 3;
        const char* const KPC_EMPTY_STRING  = "";

        // The route info here shows the round's map.
        const s32 KI_ROUTE_INFO_MAP_TYPE = 0;

        const u64 KU64_NO_APT_ID = 0xFFFFFFFFull;   // the menu's "no apt id" (32-bit -1, zero-extended)

        // The arrow states (KPC_ARROW_ANIMATION_STATES).
        const s32 KI_ARROW_INVISIBLE = 0;
        const s32 KI_ARROW_VISIBLE   = 1;
        const s32 KI_ARROW_ANIMATE   = 2;

        // The save page has one slot more than the saved routes, up to the table size.
        const s32 KI_MAX_SAVED_ROUTES = OptionsDataProfile::KI_MAX_CREATED_ONLINE_GAME_OPTIONS;

        // The menu-text buffers.
        const u32 KU_SLOT_TEXT_LENGTH = 128;

        // The "save over this slot?" overlay, and the "entering game" overlay.

        // The menu click cues.
        const s32  KI_AUDIO_ACTION_MENU_CUE   = 7;

        // The challenge-selected record's action word when a game is created mid-challenge.
        const s32 KI_CHALLENGE_SELECTOR_ACTION_CREATE = 1;


        // ---- in-queue payload views (the queue hands out the header-stripped payload) ----
        struct ControllerButtonPayload : public CgsModule::Event
        {
            s32 miPadId;      // +0x00
            s32 miButtonId;   // +0x04 (the input action id)
        };


        struct OverlayCompletePayload : public CgsModule::Event
        {
            CgsID mOverlayId;                                   // +0x00
            GuiOverlayCompleteEvent::LeaveMethod meLeaveMethod; // +0x08
        };

        // ---- out-queue wire records ------------------------------------------------------
        // { 1, N, 12, <one byte> }, channel 40, 16 bytes: the one-byte command records. The
        // console never writes the payload byte.
        template <s32 TI_EVENT_ID>
        // No data: the 1-byte record payload is the empty GuiEvent<TI_EVENT_ID> tag itself;
        // ARTIST copies it without writing it.
        struct GuiCommandWire16 : public CgsGui::GuiEvent<TI_EVENT_ID>
        {
        };


        // { 288, 184, 16, <pad>, the 288-byte request }, channel 40, 304 bytes.
        struct GuiOverlayRequestWire
        {
            GuiOverlayRequest mRequest;   // the OutputGuiEvent payload

            GuiOverlayRequestWire()
            {
            }
        };

        // { 8, 188, 16, <pad>, the compressed overlay id }, channel 40, 24 bytes.
        struct GuiOverlayWaitFinishWire
        {
            GuiOverlayWaitFinishRequest mRequest;   // the OutputGuiEvent payload

            explicit GuiOverlayWaitFinishWire(const char* lpcOverlayName)
            {
                mRequest.Construct(lpcOverlayName);
            }
        };

        // The channel-40 records OutputGuiEvent's GuiEventOut<T> builds around these payloads.
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiCommandWire16<175> >) == 16), "command record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiAutosaveRequestEvent>) == 16), "autosave record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiAudioTriggerEvent>) == 112), "audio trigger record is 112 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304), "overlay request record is 304 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayWaitFinishRequest>) == 24), "wait-finish record is 24 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventNetworkCreateGame>) == 492), "create-game record is 492 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventNetworkGameParams>) == 492), "game-params record is 492 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiChallengeSelectedEvent>) == 32), "challenge-selected record is 32 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventActivateCrashNav>) == 20), "activate-crashnav record is 20 bytes");

        // Publish one payload through OutputGuiEvent (channel 40), which takes the event by
        // non-const reference: the boxed copy is the record ARTIST builds inline.
        template <typename TEvent>
        void PostWire(CgsGui::StateInterface* lpStateInterface, const TEvent& lrEvent)
        {
            TEvent lEvent = lrEvent;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // The menu click: the audio trigger record with the cue's label.
        void PostMenuAudio(CgsGui::StateInterface* lpStateInterface, const char* lpacLabel)
        {
            GuiAudioTriggerEvent lAudio;
            lAudio.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, lpacLabel, KPC_EMPTY_STRING);
            lpStateInterface->OutputGuiEvent(lAudio);   // {100, 457, 12} + 100 on channel 40
        }

        // Show / hide the main map on both the view and the internal channels.
        void ShowHideMainMap(CgsGui::StateInterface* lpStateInterface, bool lbShow)
        {
            GuiEventShowHideSatNav lSatNav;
            lSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_MAIN, lbShow, 0.0f);
            lpStateInterface->OutputViewState(lSatNav);
            lpStateInterface->OutputInternalState(lSatNav);
        }
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void OnlineGameOptionsSummary::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mMenuOptions.Construct(KAC_MENU_OPTIONS_COMPONENT, mpStateInterface, KI_MAX_CREATE_GAME_OPTIONS,
                               0, KU64_NO_APT_ID);
        mRouteInfoDisplay.Construct(KAC_ROUTE_INFO_NAME, KI_ROUTE_INFO_MAP_TYPE, mpStateInterface, 0);
        mUpArrowAnimator.Construct(KAC_UP_ARROW_COMPONENT, mpStateInterface, 0);
        mDownArrowAnimator.Construct(KAC_DOWN_ARROW_COMPONENT, mpStateInterface, 0);
        mTitleText.Construct(KAC_TITLE_TEXT_COMPONENT, mpStateInterface, 0);
        mHelpBar.Construct(KAC_HELP_BAR_COMPONENT, KI_MAX_HELP_BAR_ITEMS, mpStateInterface, 0);

        meSubState     = E_SUBSTATE_LOADING_SCREEN;
        mpGuiCache     = 0;
        miCurrentRound = 0;

        // The summary owns the screen: CrashNav down, HUD hidden.
        GuiEventActivateCrashNav lActivateCrashNav;
        lActivateCrashNav.muActivate = 0u;
        lActivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivateCrashNav);

        GuiEventShowHideHud lShowHideHudEvent;
        lShowHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lShowHideHudEvent);

        miStartSaveItem = 0;
    }

    // ================================================================================
    //  OnLeave
    // ================================================================================
    void OnlineGameOptionsSummary::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level.
        mpStateInterface->PlayAptMovie(KPC_EMPTY_STRING, KI_APT_MOVIE_LEVEL);

        mMenuOptions.Clear();
        mRouteInfoDisplay.Destruct();
        ShowHideMainMap(mpStateInterface, false);
        mHelpBar.Destruct();
    }

    // ================================================================================
    //  Update
    // ================================================================================
    void OnlineGameOptionsSummary::Update()
    {


        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT:
                HandleControllerInput(lpEvent);
                break;

            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(lpEvent);
                break;

            case KI_EVENT_OBSERVED_NO_ARM_14:
            case KI_EVENT_APT_ONLOAD:
            case KI_EVENT_SHOW_HIDE_SATNAV:
                break;

            case KI_EVENT_NETWORK_DISCONNECTED:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 182);
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("DISCONNECT");
                break;

            case KI_EVENT_IN_GAME:
                HandleInGameEvent(lpEvent);
                break;

            case KI_EVENT_IN_GAME_FAILED:
                HandleInGameFailedEvent(lpEvent);
                break;

            case KI_EVENT_OVERLAY_COMPLETE:
                HandleOverlayComplete(lpEvent);
                break;

            default:
                // The console's streamed "Unexpected event received : <id> in <file> at
                // line 215" assert (DWARF local lStrStream, cpp:215).
                CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE << " at line " << 215 << "\n", CGS_ARTIST_FILE, 215);
                break;
            }
        }

        mRouteInfoDisplay.Update(mpInGuiEventQueue);

        mpInGuiEventQueue->Clear();

        CheckForCompletedLoads();

        mMenuOptions.Update();

        if (meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            mHelpBar.Update(mpGuiCache->GetTime());
        }
    }

    // ================================================================================
    //  CheckForCompletedLoads -- the packages, then the components; then the summary page.
    // ================================================================================
    void OnlineGameOptionsSummary::CheckForCompletedLoads()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", KAC_ARTIST_ASSERT_FILE, 286 /* ARTIST 0x824A8938 */);

        if (meSubState == E_SUBSTATE_LOADING_SCREEN)
        {
            if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad,
                                                     static_cast<u32>(miNumResourcesToLoad)))
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_SUMMARY_MOVIE_RESOURCE],
                                               KI_APT_MOVIE_LEVEL);
                meSubState = E_SUBSTATE_LOADING_COMPONENTS;
            }
        }
        else if (meSubState == E_SUBSTATE_LOADING_COMPONENTS)
        {
            // The console re-tests the cache after the assert (the assert does not stop).
            if (mpGuiCache != 0 && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                mRouteInfoDisplay.miNumComponentsLoaded = GuiNetworkRouteInfo::KI_NUM_COMPONENTS_TO_LOAD;
                ShowGameOptionsScreen();
                mHelpBar.SetupComponent();
            }
        }
    }

    // ================================================================================
    //  HandleGuiCacheEvent -- adopt the first cache offered and register the components.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);

        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in HandleGuiCacheEvent::Update", KAC_ARTIST_ASSERT_FILE, 688);

        if (mpGuiCache == 0)
        {
            mpGuiCache = lpCacheEvent->mpCachePointer;
            mMenuOptions.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mRouteInfoDisplay.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mHelpBar.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mUpArrowAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mDownArrowAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleText.GetName());
        }
    }

    // ================================================================================
    //  SetupHelpBar -- select (or save, on the save page) and back.
    // ================================================================================
    void OnlineGameOptionsSummary::SetupHelpBar(bool /*lbUnused*/)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", KAC_ARTIST_ASSERT_FILE, 714 /* ARTIST 0x82485F2C */);

        const ButtonIconComponent::EPadButton laeButtons[KI_MAX_HELP_BAR_ITEMS] =
        {
            ButtonIconComponent::E_PADBUTTON_SELECT, ButtonIconComponent::E_PADBUTTON_BACK
        };
        const char* lapacText[KI_MAX_HELP_BAR_ITEMS] =
        {
            (meSubState != E_SUBSTATE_SELECTING_PARAMS && meSubState == E_SUBSTATE_SAVE_OPTIONS)
                ? "$CAPS_BUTTON_SAVE" : "$CAPS_BUTTON_SELECT",
            "$CAPS_BUTTON_BACK_UP"
        };

        mHelpBar.Clear();
        for (s32 liItem = 0; liItem < KI_MAX_HELP_BAR_ITEMS; ++liItem)
        {
            mHelpBar.AppendHelpBarItem(lapacText[liItem], laeButtons[liItem],
                                       ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        }
    }

    // ================================================================================
    //  ShowGameOptionsScreen -- the summary page: done / save, round 0 of the options.
    // ================================================================================
    void OnlineGameOptionsSummary::ShowGameOptionsScreen()
    {
        meSubState = E_SUBSTATE_SELECTING_PARAMS;

        mMenuOptions.SetupMenu(KI_NUM_MAIN_MENU_OPTIONS, true);
        for (s32 liOption = 0; liOption < KI_NUM_MAIN_MENU_OPTIONS; ++liOption)
        {
            mMenuOptions.SetText(liOption, KPC_MAIN_MENU_OPTION_STRING_IDS[liOption]);
        }

        SetupHelpBar(false);

        miCurrentRound = 0;
        mTitleText.SetText(KAC_SUMMARY_TITLE_STRING_ID);

        mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_VISIBLE);
        mRouteInfoDisplay.SetInfo(miCurrentRound,
                                  mpGuiCache->GetOnlineGameModeOptions());

        ShowHideMainMap(mpStateInterface, true);

        mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                 KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
        mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                               KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
    }

    // ================================================================================
    //  ShowSaveScreen -- the save page: the saved slots plus the next empty one, the
    //  highlight on the first free slot (or on slot 0 with its route when the table is full).
    // ================================================================================
    void OnlineGameOptionsSummary::ShowSaveScreen()
    {
        meSubState = E_SUBSTATE_SAVE_OPTIONS;

        mMenuOptions.SetupMenu(KI_MAX_CREATE_GAME_OPTIONS, false);
        miCurrentRound  = 0;
        miStartSaveItem = 0;
        SetupSaveMenuText();

        OptionsDataProfile* lpProfile = mpGuiCache->GetMenuOptionsData();
        const s32 liNumSaved = lpProfile->GetNumCreatedOnlineGameOptions();

        if (liNumSaved < KI_MAX_SAVED_ROUTES)
        {
            if (!(liNumSaved < KI_MAX_CREATE_GAME_OPTIONS))
            {
                miStartSaveItem = liNumSaved - (KI_MAX_CREATE_GAME_OPTIONS - 1);
                SetupSaveMenuText();
            }

            mMenuOptions.HighlightIndex(lpProfile->GetNumCreatedOnlineGameOptions() - miStartSaveItem);
            mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_INVISIBLE);

            const s32 liArrowState = (lpProfile->GetNumCreatedOnlineGameOptions() == 0)
                                         ? KI_ARROW_INVISIBLE : KI_ARROW_VISIBLE;
            mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                     KPC_ARROW_ANIMATION_STATES[liArrowState], false);
            mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                   KPC_ARROW_ANIMATION_STATES[liArrowState], false);
        }
        else
        {
            mMenuOptions.HighlightIndex(0);
            mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_VISIBLE);

            GuiEventNetworkGameParams lSavedParams;
            lpProfile->GetCreatedOnlineGameOptions(0, mpGuiCache, &lSavedParams);
            mRouteInfoDisplay.SetInfo(miCurrentRound, &lSavedParams);

            mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                     KPC_ARROW_ANIMATION_STATES[KI_ARROW_VISIBLE], false);
            mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                   KPC_ARROW_ANIMATION_STATES[KI_ARROW_VISIBLE], false);
        }

        SetupHelpBar(false);
        mTitleText.SetText(KAC_SAVE_OPTIONS_TITLE_STRING_ID);
        ShowHideMainMap(mpStateInterface, true);
    }

    // ================================================================================
    //  SetupSaveMenuText -- name the seven rows from miStartSaveItem: "slot N" for a saved
    //  route, "empty slot" for the next one, blank past it; a row is selectable up to the
    //  empty slot (all ten when the table is full).
    // ================================================================================
    void OnlineGameOptionsSummary::SetupSaveMenuText()
    {
        const s32 liNumSaved = mpGuiCache->GetMenuOptionsData()->GetNumCreatedOnlineGameOptions();

        for (s32 liRow = 0; liRow < KI_MAX_CREATE_GAME_OPTIONS; ++liRow)
        {
            const s32 liSlot = miStartSaveItem + liRow;

            // The row's text id is "$ONLINE_GAME_OPTION_SLOT_<row>"; its localised text is
            // added under the same id without the '$'.
            char lacRowText[KU_SLOT_TEXT_LENGTH];
            CgsCore::SPrintf(lacRowText, KU_SLOT_TEXT_LENGTH, KPC_SLOT_STRING_ID, liRow);

            const s32 liNumSavedNow = mpGuiCache->GetMenuOptionsData()->GetNumCreatedOnlineGameOptions();
            if (liSlot < liNumSavedNow)
            {
                char lacSlotNumber[KU_SLOT_TEXT_LENGTH];
                CgsCore::SPrintf(lacSlotNumber, KU_SLOT_TEXT_LENGTH, "%d", liSlot + 1);
                mpStateInterface->GetLanguageManager()->FormatAndAddText(
                    lacRowText + 1, KPC_SLOT_STRING_FORMAT_ID,
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 1,
                    lacSlotNumber, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            }
            else if (liSlot == liNumSavedNow)
            {
                mpStateInterface->GetLanguageManager()->FormatAndAddText(lacRowText + 1,
                                                                         KPC_EMPTY_SLOT_STRING_IDS);
            }
            else
            {
                mpStateInterface->GetLanguageManager()->FormatAndAddText(
                    lacRowText + 1, " ", CgsLanguage::LanguageManager::E_FORMAT_TEXT);
            }

            mMenuOptions.SetText(liRow, lacRowText);

            if ((liNumSaved < KI_MAX_SAVED_ROUTES && liSlot <= liNumSaved)
                || (liNumSaved == KI_MAX_SAVED_ROUTES && liSlot < KI_MAX_SAVED_ROUTES))
            {
                mMenuOptions.Enable(liRow);
            }
            else
            {
                mMenuOptions.Disable(liRow);
            }
        }
    }

    // ================================================================================
    //  FinishedCreatingGame -- create the game from the options (a free-burn lobby or
    //  showtime only sends its new params), behind the "entering game" overlay; hand the
    //  front end back; and re-announce a running free-burn challenge.
    // ================================================================================
    void OnlineGameOptionsSummary::FinishedCreatingGame()
    {
        const s32 leGameMode = mpGuiCache->GetGameMode();
        const bool lbInLobby = leGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY
                            || leGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME;

        const GuiEventNetworkGameParams* lpParams =
            mpGuiCache->GetOnlineGameModeOptions();

        if (!lbInLobby)
        {
            GuiEventNetworkCreateGame lCreateGame;
            lCreateGame.SetFromGameParams(lpParams);
            mpStateInterface->OutputGuiEvent(lCreateGame);

            GuiOverlayRequestWire lEnterGameOverlay;
            lEnterGameOverlay.mRequest.Construct("CNOnlEntGame");
            mpStateInterface->OutputGuiEvent(lEnterGameOverlay.mRequest);
        }
        else
        {
            GuiEventNetworkGameParams lGameParams = *lpParams;
            mpStateInterface->OutputGuiEvent(lGameParams);
        }

        meSubState = E_SUBSTATE_WAIT_IN_GAME;

        // Clear apt level 3, hide the main map, raise the CrashNav flow again and hand the
        // front end back.
        mpStateInterface->PlayAptMovie(KPC_EMPTY_STRING, KI_APT_MOVIE_LEVEL);
        ShowHideMainMap(mpStateInterface, false);
        {
            GuiEventActivateCrashNav lActivate;
            lActivate.muActivate = 1u;
            lActivate.muParam = 0;
            mpStateInterface->OutputGuiEvent(lActivate);
        }
        PostWire(mpStateInterface, GuiCommandWire16<533>());

        const FreeburnChallengeManager* lpChallengeManager = mpGuiCache->GetFreeburnChallengeManager();
        if (lpChallengeManager->IsRunning())
        {
            const BrnResource::ChallengeListEntry* lpChallenge =
                mpGuiCache->GetFreeburnChallengeManager()->GetCurrentChallenge();

            GuiChallengeSelectedEvent lChallengeSelected;
            lChallengeSelected.meAction = KI_CHALLENGE_SELECTOR_ACTION_CREATE;
            lChallengeSelected.mChallengeID     = lpChallenge->GetChallengeID();
            lChallengeSelected.meFreeburnChallengeStyle          = static_cast<s32>(lpChallenge->GetChallengeStyle());
            mpStateInterface->OutputGuiEvent(lChallengeSelected);
        }
    }

    // ================================================================================
    //  HandleInGameEvent -- GUI 50: the game exists; drop the overlay and advance.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleInGameEvent(const CgsModule::Event* lpInGameEvent)
    {
        // The console's text names OnlineSelectRoute (the same pooled string).
        CGS_ASSERT_STREAM_AT(lpInGameEvent != 0, "Invalid event sent to OnlineSelectRoute::HandleInGameEvent", CGS_ARTIST_FILE, 1028);
        CGS_ASSERT_AT(lpInGameEvent != 0, "lpInGameEvent", CGS_ARTIST_FILE, 1030);

        PostWire(mpStateInterface, GuiOverlayWaitFinishWire("CNOnlEntGame").mRequest);
        SendStateEvent("ADVANCE");
        PostWire(mpStateInterface, GuiCommandWire16<175>());
    }

    // ================================================================================
    //  HandleInGameFailedEvent -- GUI 51: start the screen over.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleInGameFailedEvent(const CgsModule::Event* lpEvent)
    {
        // The console's text names OnlineSelectRoute::HandleInGameEvent (the same pooled string),
        // streamed at cpp:1055 (ARTIST 0x8249D924..0x8249D994: StrStream over the message buffer).
        CGS_ASSERT_STREAM_AT(lpEvent, "Invalid event sent to OnlineSelectRoute::HandleInGameEvent",
                             CGS_ARTIST_FILE, 1055);

        meSubState     = E_SUBSTATE_LOADING_SCREEN;
        miCurrentRound = 0;

        mMenuOptions.Clear();
        mRouteInfoDisplay.Destruct();
        mHelpBar.Destruct();

        mMenuOptions.Construct(KAC_MENU_OPTIONS_COMPONENT, mpStateInterface, KI_MAX_CREATE_GAME_OPTIONS,
                               0, KU64_NO_APT_ID);
        mRouteInfoDisplay.Construct(KAC_ROUTE_INFO_NAME, KI_ROUTE_INFO_MAP_TYPE, mpStateInterface, 0);
        mUpArrowAnimator.Construct(KAC_UP_ARROW_COMPONENT, mpStateInterface, 0);
        mDownArrowAnimator.Construct(KAC_DOWN_ARROW_COMPONENT, mpStateInterface, 0);
        mTitleText.Construct(KAC_TITLE_TEXT_COMPONENT, mpStateInterface, 0);
        mHelpBar.Construct(KAC_HELP_BAR_COMPONENT, KI_MAX_HELP_BAR_ITEMS, mpStateInterface, 0);

        mMenuOptions.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
        mRouteInfoDisplay.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
        mHelpBar.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mUpArrowAnimator.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mDownArrowAnimator.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleText.GetName());

        GuiEventActivateCrashNav lActivateCrashNav;
        lActivateCrashNav.muActivate = 0u;
        lActivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivateCrashNav);

        GuiEventShowHideHud lShowHideHudEvent;
        lShowHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lShowHideHudEvent);

        miStartSaveItem = 0;
    }

    // ================================================================================
    //  HandleOverlayComplete -- "yes" to the overwrite question saves over the highlighted
    //  row's slot and returns to the summary page.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleOverlayComplete(const CgsModule::Event* lpOverlayCompleteEvent)
    {
        CGS_ASSERT_AT(lpOverlayCompleteEvent != 0, "lpOverlayCompleteEvent", KAC_ARTIST_ASSERT_FILE, 1104 /* ARTIST 0x8249DBA4 */);

        const OverlayCompletePayload* lpOverlayComplete =
            static_cast<const OverlayCompletePayload*>(lpOverlayCompleteEvent);
        if (lpOverlayComplete->mOverlayId == CgsIDCompress("CNOnlOvGOQn")
            && lpOverlayComplete->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK
            && meSubState == E_SUBSTATE_SAVE_OPTIONS)
        {
            mpGuiCache->GetMenuOptionsData()->SetCreatedOnlineGameOptions(
                mMenuOptions.GetHighlightedIndex(), mpGuiCache,
                mpGuiCache->GetOnlineGameModeOptions());
            GuiAutosaveRequestEvent lAutosaveRequest;   // OutputGuiEvent<GuiAutosaveRequestEvent> 0x824937E0
            lAutosaveRequest.mbForceAutosave = false;
            mpStateInterface->OutputGuiEvent(lAutosaveRequest);
            ShowGameOptionsScreen();
        }
    }

    // ================================================================================
    //  HandleControllerInput -- the summary page or the save page.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event sent to OnlineGameOptionsSummary::HandleControllerInput", CGS_ARTIST_FILE, 328);

        if (meSubState == E_SUBSTATE_SELECTING_PARAMS)
        {
            HandleControllerInputCreateGame(lpEvent);
        }
        else if (meSubState == E_SUBSTATE_SAVE_OPTIONS)
        {
            HandleControllerInputSaveOptions(lpEvent);
        }
    }

    // ================================================================================
    //  HandleControllerInputCreateGame -- up / down between done and save, left / right
    //  through the rounds (two at a time in road rage), select, back.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleControllerInputCreateGame(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event sent to OnlineGameOptionsSummary::HandleControllerInputCreateGame", CGS_ARTIST_FILE, 365);

        const ControllerButtonPayload* lpInput = static_cast<const ControllerButtonPayload*>(lpEvent);
        switch (lpInput->miButtonId)
        {

        case E_GAMEINPUTACTIONS_GUI_SELECT:
            if (mMenuOptions.GetHighlightedIndex() == 0)
            {
                FinishedCreatingGame();
            }
            else
            {
                ShowSaveScreen();
            }
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "Accept", KPC_EMPTY_STRING);
                mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            SendStateEvent("GO_BACK");
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "GO_BACK", KPC_EMPTY_STRING);
                mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_LEFT:
            if (miCurrentRound > 0)
            {
                const GuiEventNetworkGameParams* lpGameOptions =   // DWARF local cpp:402
                    mpGuiCache->GetOnlineGameModeOptions();
                if (lpGameOptions->meGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    miCurrentRound = miCurrentRound - 2;
                }
                else
                {
                    miCurrentRound = miCurrentRound - 1;
                }
                mRouteInfoDisplay.SetInfo(miCurrentRound, lpGameOptions);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_RIGHT:
        {
            const GuiEventNetworkGameParams* lpGameOptions =   // DWARF local cpp:422
                mpGuiCache->GetOnlineGameModeOptions();
            s32 liOffset = 1;   // DWARF local cpp:423
            if (lpGameOptions->meGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
            {
                liOffset = 2;
            }
            if (miCurrentRound < lpGameOptions->miNumRounds - liOffset)
            {
                miCurrentRound = miCurrentRound + liOffset;
                mRouteInfoDisplay.SetInfo(miCurrentRound, lpGameOptions);
            }
            break;
        }
        case E_GAMEINPUTACTIONS_GUI_UP:
            if (mMenuOptions.HighlightPrevious())
            {
                {
                    GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                    lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "MenuToggleDefault", KPC_EMPTY_STRING);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
                }
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            if (mMenuOptions.HighlightNext())
            {
                {
                    GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                    lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "MenuToggleDefault", KPC_EMPTY_STRING);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
                }
            }
            break;

        default:
            break;
        }
    }

    // ================================================================================
    //  HandleControllerInputSaveOptions -- up / down through the slots (scrolling the
    //  seven-row window, wrapping at the ends), select a slot (asking first when it is
    //  taken), back to the summary page.
    // ================================================================================
    void OnlineGameOptionsSummary::HandleControllerInputSaveOptions(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event sent to OnlineGameOptionsSummary::HandleControllerInputSaveOptions", CGS_ARTIST_FILE, 484);

        OptionsDataProfile* lpProfile = mpGuiCache->GetMenuOptionsData();
        const s32 liHighlightedSlot = mMenuOptions.GetHighlightedIndex() + miStartSaveItem;

        const ControllerButtonPayload* lpInput = static_cast<const ControllerButtonPayload*>(lpEvent);
        switch (lpInput->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
            if (liHighlightedSlot < lpProfile->GetNumCreatedOnlineGameOptions())
            {
                GuiOverlayRequestWire lOverwriteQuestion;
                lOverwriteQuestion.mRequest.Construct("CNOnlOvGOQn");
                mpStateInterface->OutputGuiEvent(lOverwriteQuestion.mRequest);
            }
            else
            {
                lpProfile->SetCreatedOnlineGameOptions(
                    liHighlightedSlot, mpGuiCache,
                    mpGuiCache->GetOnlineGameModeOptions());
                GuiAutosaveRequestEvent lAutosaveRequest;   // OutputGuiEvent<GuiAutosaveRequestEvent> 0x824937E0
                lAutosaveRequest.mbForceAutosave = false;
                mpStateInterface->OutputGuiEvent(lAutosaveRequest);
                ShowGameOptionsScreen();
            }
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "Accept", KPC_EMPTY_STRING);
                mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            ShowGameOptionsScreen();
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "GO_BACK", KPC_EMPTY_STRING);
                mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_UP:
        {
            bool lbChanged = false;
            const s32 liNumSaved = lpProfile->GetNumCreatedOnlineGameOptions();
            const s32 liNumRows  = (liNumSaved < KI_MAX_SAVED_ROUTES) ? liNumSaved + 1 : liNumSaved;

            if (mMenuOptions.HighlightPrevious())
            {
                const s32 liSlot = mMenuOptions.GetHighlightedIndex() + miStartSaveItem;
                miCurrentRound = 0;
                lbChanged = true;

                mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_VISIBLE);
                GuiEventNetworkGameParams lSavedParams;
                lpProfile->GetCreatedOnlineGameOptions(liSlot, mpGuiCache, &lSavedParams);
                mRouteInfoDisplay.SetInfo(miCurrentRound, &lSavedParams);

                {
                    GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                    lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "MenuToggleDefault", KPC_EMPTY_STRING);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
                }
            }
            else if (miStartSaveItem > 0)
            {
                miStartSaveItem = miStartSaveItem - 1;
                lbChanged = true;
                SetupSaveMenuText();
            }
            else if (liNumRows > 1)
            {
                // Wrap to the last row.
                s32 liStart = liNumRows - KI_MAX_CREATE_GAME_OPTIONS;
                if (liStart < 0)
                {
                    liStart = 0;
                }
                miStartSaveItem = liStart;
                lbChanged = true;
                SetupSaveMenuText();
                mMenuOptions.HighlightIndex(liNumRows - miStartSaveItem - 1);
            }

            if (lbChanged)
            {
                if (liNumRows > 1)
                {
                    mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                           KPC_ARROW_ANIMATION_STATES[KI_ARROW_ANIMATE], false);
                    mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                             KPC_ARROW_ANIMATION_STATES[KI_ARROW_VISIBLE], false);
                }
                else
                {
                    mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                           KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
                    mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                             KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
                }
            }
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_DOWN:
        {
            bool lbChanged = false;
            const s32 liNumSaved = lpProfile->GetNumCreatedOnlineGameOptions();
            const s32 liNumRows  = (liNumSaved < KI_MAX_SAVED_ROUTES) ? liNumSaved + 1 : liNumSaved;

            if (mMenuOptions.HighlightNext())
            {
                const s32 liSlot = mMenuOptions.GetHighlightedIndex() + miStartSaveItem;
                miCurrentRound = 0;
                lbChanged = true;

                if (!(liSlot < lpProfile->GetNumCreatedOnlineGameOptions()))
                {
                    mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_INVISIBLE);
                }
                else
                {
                    mRouteInfoDisplay.SetState(GuiNetworkRouteInfo::E_STATE_VISIBLE);
                    GuiEventNetworkGameParams lSavedParams;
                    lpProfile->GetCreatedOnlineGameOptions(liSlot, mpGuiCache, &lSavedParams);
                    mRouteInfoDisplay.SetInfo(miCurrentRound, &lSavedParams);
                }

                {
                    GuiAudioTriggerEvent lAudioTrigger;   // DWARF local (one per site)
                    lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY_STRING, "MenuToggleDefault", KPC_EMPTY_STRING);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);   // {100, 457, 12} + 100 on channel 40
                }
            }
            else
            {
                const s32 liNumSavedNow = lpProfile->GetNumCreatedOnlineGameOptions();
                if ((liNumSavedNow < KI_MAX_SAVED_ROUTES
                     && miStartSaveItem + KI_MAX_CREATE_GAME_OPTIONS < liNumSavedNow + 1)
                    || miStartSaveItem + KI_MAX_CREATE_GAME_OPTIONS < liNumSavedNow)
                {
                    miStartSaveItem = miStartSaveItem + 1;
                    lbChanged = true;
                    SetupSaveMenuText();
                }
                else if (liNumRows > 1)
                {
                    // Wrap to the first row.
                    miStartSaveItem = 0;
                    lbChanged = true;
                    SetupSaveMenuText();
                    mMenuOptions.HighlightIndex(0);
                }
            }

            if (lbChanged)
            {
                if (liNumRows > 1)
                {
                    mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                           KPC_ARROW_ANIMATION_STATES[KI_ARROW_VISIBLE], false);
                    mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                             KPC_ARROW_ANIMATION_STATES[KI_ARROW_ANIMATE], false);
                }
                else
                {
                    mUpArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                           KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
                    mDownArrowAnimator.AddOutputAptViewState("apt_Transition",
                                                             KPC_ARROW_ANIMATION_STATES[KI_ARROW_INVISIBLE], false);
                }
            }
            break;
        }

        default:
            break;
        }
    }
}
