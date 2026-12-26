// GameSource/Gui/Flow/Screen/States/BrnOnlineQuickMatch.cpp
//
// BrnGui::OnlineQuickMatch -- the online "quick match" screen (ON_QWK_MAT): Easy Drive's
// Freeburn -> Quick Match lands here after the sign-in screen. The twelve bodies, read
// store for store off the console asm:
//
//   OnEnter / OnLeave / Update               the lifecycle
//   CheckForCompletedLoads                   load ON_QWKM, then post the quick-match request
//                                            (GUI 251) and show "searching"
//   HandleGuiCacheEvent                      adopt the cache; leave when multiplayer is not
//                                            allowed, else register the expected components
//   HandleSearchResultsEvent                 the search found nothing: "no games found"
//   HandleControllerInput(+NoGames/+InGame)  the "search again?" / OK pages
//   ShowMessage / ShowNoGamesFound(+InGame)  the message-panel dressings
//
// The network answers GUI 50 once the quick match has put the player in a game; the
// screen then raises the CrashNav flow again and advances (the FSM edge goes to the game
// room). GUI 44 (disconnected) latches the error for the popup and takes the DISCONNECT edge.
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with host sizeof sizes (the committed OutputGuiEvent
// template does not use channel 40; see CgsGuiStateInterface.h).

#include "GameSource/Gui/Flow/Screen/States/BrnOnlineQuickMatch.h"

#include <cstddef>                                                        // offsetof (wire records)
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventWrapper
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"               // GuiEventControllerInputPressed
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface / GuiEventNetworkSuspension
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiShared.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineQuickMatch.cpp"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventNetworkQuickMatch / GuiEventNetworkCustomMatchResults
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventActivateCrashNav, GuiFlow
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: 14, apt ONLOAD, controller press, gui cache, the
    // search results, in-game, disconnected.
    const s32 OnlineQuickMatch::maiEventToObserve[7] = { 14, 21, 6, 64, 254, 50, 44 };
    const s32 OnlineQuickMatch::miNumEventsObserved  = 7;

    // The one apt package the screen loads (ON_QWKM).
    const CgsGui::sResourceTuple OnlineQuickMatch::maResourceTuplesToLoad[] =
    {
        { 174, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const s32 OnlineQuickMatch::miNumResourcesToLoad = 1;

    const char OnlineQuickMatch::KAC_MESSAGE_BUTTONS_COMPONENT[7]            = "Button";
    const char OnlineQuickMatch::KAC_MESSAGE_TEXT_COMPONENT[12]              = "MessageText";
    const char OnlineQuickMatch::KAC_MESSAGE_ANIMATION_COMPONENT[22]         = "MessageTextTransition";
    const char OnlineQuickMatch::KAC_MESSAGE_BUTTONS_ANIMATION_COMPONENT[24] = "ButtonPromptsTransition";
    const char OnlineQuickMatch::KAC_NO_GAMES_FOUND_STRING_ID[29]            = "$ONLINE_GAME_SEARCH_NO_GAMES";
    const char OnlineQuickMatch::KAC_SEARCHING_STRING_ID[30]                 = "$ONLINE_GAME_SEARCH_SEARCHING";

    const char* OnlineQuickMatch::KAPC_ANIMATION_STATES[2] =
    {
        "Visible", "Invisible"
    };
    const char* OnlineQuickMatch::KAPC_YES_NO_BUTTON_STRING_ID[2] =
    {
        "$GENERAL_OPTION_YES", "$GENERAL_OPTION_NO"
    };
    const char* OnlineQuickMatch::KAPC_OK_BUTTON_STRING_ID[1] =
    {
        "$GENERAL_OPTION_OK"
    };

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type


        // The observed events Update dispatches on.

        // The controller actions the two message pages react to (the press payload's
        // second word).

        // Row 0 of the two message menus: YES on the "search again?" page, OK on the
        // in-game page (the assert text names it E_OK_BUTTON_OK).

        const s32 KI_NUM_MESSAGE_BUTTONS = 2;
        // The "no apt id" value the button menu is constructed with (the 32-bit -1,
        // zero-extended).






        // { 1, 533, 12, <one byte> }, channel 40, 16 bytes -- the record the screens post
        // when they hand the front end back (the pause screen and the online play screen
        // post the same one). X360-only id with no DWARF type (the other screens post a bare CgsGui::GuiEvent<533>);
        // the console never writes the payload byte.
        typedef CgsGui::GuiEvent<533> GuiEvent533Wire;

        // { 2, 251, 12, ranked, freeburn }, channel 40, 16 bytes: the quick-match request.
        typedef CgsGui::GuiEventOut<GuiEventNetworkQuickMatch> GuiEventNetworkQuickMatchWire;

        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEvent533Wire>) == 16), "id-533 record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkQuickMatchWire) == 16), "quick-match record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventActivateCrashNav>) == 20), "activate-crashnav record is 20 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<CgsGui::GuiEventNetworkSuspension>) == 16), "suspension record is 16 bytes");
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void OnlineQuickMatch::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mMessageAnimation.Construct(KAC_MESSAGE_ANIMATION_COMPONENT, mpStateInterface, 0);
        mMessageButtonsAnimation.Construct(KAC_MESSAGE_BUTTONS_ANIMATION_COMPONENT, mpStateInterface, 0);
        mMessageButtons.Construct(KAC_MESSAGE_BUTTONS_COMPONENT, mpStateInterface,
                                  KI_NUM_MESSAGE_BUTTONS, 0, SelectableGroup::KU64_NO_ID);
        mMessageText.Construct(KAC_MESSAGE_TEXT_COMPONENT, mpStateInterface, 0);

        meSubState = E_SUBSTATE_LOADING_SCREEN;
        mpGuiCache = 0;
        mMessageText.SetAutoSize(true);

        // The quick-match page owns the screen: CrashNav down, HUD hidden.
        GuiEventActivateCrashNav lDeactivateCrashNav;
        lDeactivateCrashNav.muActivate = 0u;
        lDeactivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lDeactivateCrashNav);

        GuiEventShowHideHud lShowHideHudEvent;
        lShowHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lShowHideHudEvent);
    }

    // ================================================================================
    //  OnLeave
    // ================================================================================
    void OnlineQuickMatch::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level ({ 8, 18, 12, name, level } on channel 41).
        mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);

        // Stop any search still in flight.
        GuiEventNetworkCancelSearch lCancelSearch;
        mpStateInterface->OutputGuiEvent(lCancelSearch);

        if (mpGuiCache != 0)
        {
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        }
    }

    // ================================================================================
    //  Update
    // ================================================================================
    void OnlineQuickMatch::Update()
    {
        // DWARF lpEvent / liEventSize / liEventId: plain locals, the queue read through mpInGuiEventQueue at every use.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInput(reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent));
                break;

            case KI_EVENT_OBSERVED_NO_ARM_14:
            case KI_EVENT_APT_ONLOAD:
                break;

            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(lpEvent);
                break;

            case KI_EVENT_ENTER_GAME:
            {
                // The quick match put the player in a game: raise the CrashNav flow again,
                // hand the front end back and take the ADVANCE edge.
                GuiEventActivateCrashNav lActivateCrashNav;
                lActivateCrashNav.muActivate = 1u;
                lActivateCrashNav.muParam = 0;
                mpStateInterface->OutputGuiEvent(lActivateCrashNav);

                GuiEvent533Wire lHandBack;
                mpStateInterface->OutputGuiEvent(lHandBack);

                SendStateEvent("ADVANCE");
                break;
            }

            case KI_EVENT_CUSTOM_MATCH_RESULTS:
                // The results record is headerless: the payload IS the record.
                HandleSearchResultsEvent(reinterpret_cast<const GuiEventNetworkCustomMatchResults*>(lpEvent));
                break;

            case KI_EVENT_NETWORK_DISCONNECTED:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 199);
                // A null event still latches (0).
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("DISCONNECT");
                break;

            default:
                // The console streams the event id and the source location after the text
                // (DWARF local lStrStream, cpp:208).
                CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE << " at line " << 208 << "\n", CGS_ARTIST_FILE, 208);
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mpInGuiEventQueue->Clear();

        CheckForCompletedLoads();

        // Component vtable slot 5 on the button menu.
        mMessageButtons.Update();
    }

    // ================================================================================
    //  CheckForCompletedLoads
    //
    //  Two sub-states: wait for the apt package, then for the components HandleGuiCacheEvent
    //  registered. Once both are in, the quick-match request goes out and the "searching"
    //  message goes up.
    // ================================================================================
    void OnlineQuickMatch::CheckForCompletedLoads()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 267);

        if (meSubState == E_SUBSTATE_LOADING_SCREEN)
        {
            if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad,
                                                     static_cast<u32>(miNumResourcesToLoad)))
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[maResourceTuplesToLoad[0].muId],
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

                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 293);

                // Both flags go out clear when the player is already online (the byte the
                // cache keeps at +0x4B4C); otherwise they are the flags the online menu set.
                GuiEventNetworkQuickMatch lQuickMatch;
                lQuickMatch.mbRanked   = !mpGuiCache->IsOnline() && mpGuiCache->GetDoJoinOnlineRankedGame();
                lQuickMatch.mbFreeburn = !mpGuiCache->IsOnline() && mpGuiCache->GetDoJoinOnlineFreeburnGame();

                mpStateInterface->OutputGuiEvent(lQuickMatch);

                meSubState = E_SUBSTATE_SEARCHING;
                ShowMessage(KAC_SEARCHING_STRING_ID);
            }
        }
    }

    // ================================================================================
    //  CheckPrivileges -- inlined into HandleGuiCacheEvent on the console.
    // ================================================================================
    bool OnlineQuickMatch::CheckPrivileges()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 655);
        return mpGuiCache->IsMultiplayerAllowed();
    }

    // ================================================================================
    //  HandleGuiCacheEvent
    //
    //  The first cache offered is adopted. Without multiplayer privileges the screen backs
    //  straight out (lifting the network suspension a pending online start put in place);
    //  otherwise it registers the apt components it will wait for.
    // ================================================================================
    void OnlineQuickMatch::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);

        // ARTIST 0x824A0070: the streamed form at line 535 (0x217), non-fatal (the adoption below runs either way); the
        // line-655 assert after it is CheckPrivileges' own, inlined (0x824A00A4).
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in HandleGuiCacheEvent::Update", CGS_ARTIST_FILE, 535);

        if (mpGuiCache != 0)
        {
            return;
        }

        mpGuiCache = lpCacheEvent->mpCachePointer;

        if (!CheckPrivileges())
        {
            if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
            {
                CgsGui::GuiEventNetworkSuspension lNetworkSuspension;
                lNetworkSuspension.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                mpStateInterface->OutputGuiEvent(lNetworkSuspension);

                mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                SendStateEvent("GO_BACK_EASY");
            }
            else
            {
                SendStateEvent("GO_BACK");
            }
            return;
        }

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        mMessageButtons.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mMessageText.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mMessageAnimation.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mMessageButtonsAnimation.GetName());
    }

    // ================================================================================
    //  HandleSearchResultsEvent
    //
    //  A quick match that joined a game answers with GUI 50, so results only arrive here
    //  when the search found nothing.
    // ================================================================================
    void OnlineQuickMatch::HandleSearchResultsEvent(const GuiEventNetworkCustomMatchResults* lpSearchResults)
    {
        CGS_ASSERT_STREAM_AT(lpSearchResults != 0, "Invalid event in HandleSearchResultsEvent", CGS_ARTIST_FILE, 511);
        CGS_ASSERT_AT(lpSearchResults->miNumGames == 0,
                   "Should only get this in quickmatch if the search failed!", CGS_ARTIST_FILE, 512);

        if (mpGuiCache->IsOnline())
        {
            ShowNoGamesFoundInGame();
        }
        else
        {
            ShowNoGamesFound();
        }
    }

    // ================================================================================
    //  HandleControllerInput -- only the two "no games found" pages take presses.
    // ================================================================================
    void OnlineQuickMatch::HandleControllerInput(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0, "Invalid event sent to OnlineQuickMatch::HandleControllerInput", CGS_ARTIST_FILE, 316);

        switch (meSubState)
        {
        case E_SUBSTATE_NO_GAMES_FOUND:
            HandleControllerInputNoGames(lpControllerEvent);
            break;

        case E_SUBSTATE_NO_GAMES_FOUND_IN_GAME:
            HandleControllerInputNoGamesInGame(lpControllerEvent);
            break;
        }
    }

    // ================================================================================
    //  HandleControllerInputNoGames -- "no games found, search again?" (YES / NO).
    //
    //  YES goes to the game options screen; NO and cancel both back out.
    // ================================================================================
    void OnlineQuickMatch::HandleControllerInputNoGames(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0, "Invalid event sent to OnlineQuickMatch::HandleControllerInputNoGames", CGS_ARTIST_FILE, 352);

        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
            if (mMessageButtons.GetHighlightedIndex() == KI_MESSAGE_BUTTON_AFFIRMATIVE)
            {
                SendStateEvent("TO_GAME_OPT");
            }
            else
            {
                // NO leaves the way cancel does, written out again: the PS3 lines leave the same 25 lines between :356 and :381, and
                // the compiler merges the two copies (0x8249FDB8); `this` keeps r29 only with both of them in the source.
                if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
                {
                    CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
                    lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                    mpStateInterface->OutputGuiEvent(lSuspensionEvent);

                    mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                    SendStateEvent("GO_BACK_EASY");
                }
                else
                {
                    SendStateEvent("GO_BACK");
                }
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
            {
                CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
                lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                mpStateInterface->OutputGuiEvent(lSuspensionEvent);

                mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                SendStateEvent("GO_BACK_EASY");
            }
            else
            {
                SendStateEvent("GO_BACK");
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_UP:
            mMessageButtons.HighlightPrevious();   // virtual slot +0x38
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            mMessageButtons.HighlightNext();       // virtual slot +0x34
            break;

        default:
            break;
        }
    }

    // ================================================================================
    //  HandleControllerInputNoGamesInGame -- "no games found" with a single OK button.
    //
    //  Select asserts that OK is highlighted and leaves exactly the way cancel does. The
    //  assert texts are the console's own, the first one naming the custom-match screen.
    // ================================================================================
    void OnlineQuickMatch::HandleControllerInputNoGamesInGame(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0,
    "Invalid event sent to OnlineCustomMatch::HandleControllerInputNoGamesInGame", CGS_ARTIST_FILE, 434);

        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
            CGS_ASSERT_AT(mMessageButtons.GetHighlightedIndex() == KI_MESSAGE_BUTTON_AFFIRMATIVE,
                       "mMessageButtons.GetHighlightedIndex() == E_OK_BUTTON_OK", CGS_ARTIST_FILE, 440);
            // The cancel body again, merged by the compiler as in HandleControllerInputNoGames.
            if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
            {
                CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
                lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                mpStateInterface->OutputGuiEvent(lSuspensionEvent);

                mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                SendStateEvent("GO_BACK_EASY");
            }
            else
            {
                SendStateEvent("GO_BACK");
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
            {
                CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
                lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                mpStateInterface->OutputGuiEvent(lSuspensionEvent);

                mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                SendStateEvent("GO_BACK_EASY");
            }
            else
            {
                SendStateEvent("GO_BACK");
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_UP:
            mMessageButtons.HighlightPrevious();   // virtual slot +0x38
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            mMessageButtons.HighlightNext();       // virtual slot +0x34
            break;

        default:
            break;
        }
    }

    // ================================================================================
    //  ShowMessage -- the message text alone: the button prompts go away.
    // ================================================================================
    void OnlineQuickMatch::ShowMessage(const char* lpacMessage)
    {
        mMessageButtonsAnimation.AddOutputAptViewState("apt_Transition",
                                                       KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_INVISIBLE], false);
        mMessageAnimation.AddOutputAptViewState("apt_Transition",
                                                KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_VISIBLE], false);
        mMessageText.SetText(lpacMessage);
    }

    // ================================================================================
    //  ShowNoGamesFound -- "no games found" with the YES / NO pair.
    // ================================================================================
    void OnlineQuickMatch::ShowNoGamesFound()
    {
        mMessageAnimation.AddOutputAptViewState("apt_Transition",
                                                KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_VISIBLE], false);
        mMessageButtonsAnimation.AddOutputAptViewState("apt_Transition",
                                                       KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_VISIBLE], false);
        mMessageText.SetText(KAC_NO_GAMES_FOUND_STRING_ID);

        mMessageButtons.SetupMenu(KI_NUM_MESSAGE_BUTTONS, false);
        for (s32 li = 0; li < KI_NUM_MESSAGE_BUTTONS; ++li)
        {
            mMessageButtons.SetText(li, KAPC_YES_NO_BUTTON_STRING_ID[li]);
        }

        meSubState = E_SUBSTATE_NO_GAMES_FOUND;
    }

    // ================================================================================
    //  ShowNoGamesFoundInGame -- "no games found" with a single OK button.
    // ================================================================================
    void OnlineQuickMatch::ShowNoGamesFoundInGame()
    {
        mMessageAnimation.AddOutputAptViewState("apt_Transition",
                                                KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_VISIBLE], false);
        mMessageButtonsAnimation.AddOutputAptViewState("apt_Transition",
                                                       KAPC_ANIMATION_STATES[KI_ANIMATION_STATE_VISIBLE], false);
        mMessageText.SetText(KAC_NO_GAMES_FOUND_STRING_ID);

        mMessageButtons.SetupMenu(1, false);
        mMessageButtons.SetText(0, KAPC_OK_BUTTON_STRING_ID[0]);

        meSubState = E_SUBSTATE_NO_GAMES_FOUND_IN_GAME;
    }
}

#undef CGS_ARTIST_FILE
