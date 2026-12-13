// GameSource/Gui/Flow/Screen/States/BrnOnlineCreateFreeburn.cpp
//
// BrnGui::OnlineCreateFreeburn -- the online "create freeburn" screen (ON_CREATE_FB): Easy
// Drive's Freeburn -> Create lands here after the sign-in screen. The eight bodies, read
// store for store off the console asm:
//
//   OnEnter / OnLeave / Update     the lifecycle
//   CheckForCompletedLoads         load ON_CREA + the route-info package, then post the
//                                  create-game request (GUI 256: a free-burn lobby, unranked)
//                                  behind the "entering game" overlay
//   HandleGuiCacheEvent            adopt the cache; leave when multiplayer is not allowed
//   HandleInGameEvent              GUI 50: finish the overlay wait and advance (game room)
//   HandleInGameFailedEvent        GUI 51: back out
//   HandleControllerInput          the screen takes no input (only the null-event assert)
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with host sizeof sizes (the committed OutputGuiEvent
// template does not use channel 40; see CgsGuiStateInterface.h). The sat-nav record goes
// through OutputViewState / OutputInternalState, which build the console's wrapped records.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineCreateFreeburn.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineCreateFreeburn.h"

#include <cstddef>                                                        // offsetof (wire records)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface / OutputViewState
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/GameState/BrnGameStateSharedIO.h"                    // GameStateModuleIO::EGameModeType
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventShowHideSatNav
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // overlay requests, GuiEventActivateCrashNav, GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"           // BrnGui::GuiEventNetworkCreateGame
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: 14, apt ONLOAD, controller press, gui cache,
    // disconnected, in-game, in-game failed.
    const s32 OnlineCreateFreeburn::maiEventToObserve[7] = { 14, 21, 6, 64, 44, 50, 51 };
    const s32 OnlineCreateFreeburn::miNumEventsObserved  = 7;

    // ON_CREA and the route-info package.
    const CgsGui::sResourceTuple OnlineCreateFreeburn::maResourceTuplesToLoad[] =
    {
        { 176, CgsGui::E_GUI_RESOURCETYPE_APT },
        { 191, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const s32 OnlineCreateFreeburn::miNumResourcesToLoad = 2;

    namespace
    {


        // The observed events Update dispatches on.


        // The "entering game" overlay the create request runs behind.


        // The create request's security word: the first option, open to all comers
        // (the network's E_GAMESECURITY_ALLCOMERS).


        // ---- out-queue wire records ------------------------------------------------------
        // { 480, 256, 12, the 480-byte request }, channel 40, 492 bytes.
        typedef CgsGui::GuiEventOut<GuiEventNetworkCreateGame> GuiEventNetworkCreateGameWire;



        // { 1, 533, 12 }, channel 40, 16 bytes -- the record the screens post when they hand the front end
        // back: the X360-only 533 record has no DWARF type and ARTIST never writes a payload (0x824A0984..0x824A09A0
        // store only the header words), so the struct is empty and its OutputGuiEvent is inlined.
        struct GuiEvent533Wire_OnlineCreateFreeburn : public CgsGui::GuiEvent<533>
        {
        };

        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkCreateGame) == 480), "create-game payload is 480 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkCreateGameWire) == 492), "create-game record is 492 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304), "overlay request record is 304 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayWaitFinishRequest>) == 24), "wait-finish record is 24 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEvent533Wire_OnlineCreateFreeburn>) == 16), "id-533 record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventActivateCrashNav>) == 20), "activate-crashnav record is 20 bytes");
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void OnlineCreateFreeburn::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        meSubState = E_SUBSTATE_LOADING_SCREEN;
        mpGuiCache = 0;

        // The create page owns the screen: CrashNav down, HUD hidden.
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
    void OnlineCreateFreeburn::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level ({ 8, 18, 12, name, level } on channel 41).
        mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);
    }

    // ================================================================================
    //  Update
    // ================================================================================
    void OnlineCreateFreeburn::Update()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:116
        s32 liEventSize;                   // :117
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :118
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInput(lpEvent);
                break;

            case KI_EVENT_OBSERVED_NO_ARM_14:
            case KI_EVENT_APT_ONLOAD:
                break;

            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(lpEvent);
                break;

            case KI_EVENT_NETWORK_DISCONNECTED:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 151);
                // A null event still latches (0).
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("DISCONNECT");
                break;

            case KI_EVENT_IN_GAME:
                HandleInGameEvent(lpEvent);
                break;

            case KI_EVENT_IN_GAME_FAILED:
                HandleInGameFailedEvent(lpEvent);
                break;

            default:
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "Unexpected event received : " << liEventId
                        << " in "
                        << "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineCreateFreeburn.cpp"
                        << " at line " << 172 << "\n";   // ARTIST 0x824AAD0C: li r5,0xac
                }
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mpInGuiEventQueue->Clear();

        CheckForCompletedLoads();
    }

    // ================================================================================
    //  CheckForCompletedLoads
    //
    //  Two sub-states: wait for the two apt packages, then for the apt components. Once both
    //  are in, the free-burn lobby is created behind the "entering game" overlay and the
    //  screen waits for the network's in-game answer.
    // ================================================================================
    void OnlineCreateFreeburn::CheckForCompletedLoads()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 221);

        if (meSubState == E_SUBSTATE_LOADING_SCREEN)
        {
            // DWARF local lbAllResourcesLoaded (cpp:219). ARTIST reads the movie name from the resource table
            // (`lwz r4,0x2C0(r11)` off 0x82F278E0 = gGuiResourceIdentifier[176] "ON_CREA").
            const bool lbAllResourcesLoaded = mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad,
                                                     static_cast<u32>(miNumResourcesToLoad));
            if (lbAllResourcesLoaded)
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_ONLINE_CREATE_GAME], KI_APT_MOVIE_LEVEL);
                meSubState = E_SUBSTATE_LOADING_COMPONENTS;
            }
        }
        else if (meSubState == E_SUBSTATE_LOADING_COMPONENTS)
        {
            // The console re-tests the cache after the assert (the assert does not stop).
            if (mpGuiCache != 0 && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

                // The default online game, turned into an unranked free-burn lobby open to
                // all comers. DWARF locals (cpp:242 / :243 / :268 / :275). ARTIST gives the create-game record
                // and the overlay request one stack slot (0x60, the later records 0x50), which the XDK only does
                // for locals of sibling scopes (declared together in one scope they get 0x60 and 0x240).
                {
                    GuiEventNetworkCreateGame lGameOptions;
                    lGameOptions.Construct();
                    lGameOptions.meGameMode = BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY;
                    lGameOptions.mbRanked   = false;
                    lGameOptions.meSecurity = KI_GAME_SECURITY_ALLCOMERS;

                    mpStateInterface->OutputGuiEvent(lGameOptions);
                }

                {
                    GuiOverlayRequest lEnterGameOverlayRequest;
                    lEnterGameOverlayRequest.Construct("CNOnlEntGame");
                    mpStateInterface->OutputGuiEvent(lEnterGameOverlayRequest);
                }

                meSubState = E_SUBSTATE_WAIT_IN_GAME;

                // Clear apt level 3, hide the main map on both the view and the internal
                // channels, raise the CrashNav flow again and hand the front end back.
                mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);

                GuiEventShowHideSatNav lShowHideSatNav;
                lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_MAIN, false, 0.0f);
                mpStateInterface->OutputViewState(lShowHideSatNav);
                mpStateInterface->OutputInternalState(lShowHideSatNav);

                GuiEventActivateCrashNav lActivateCrashNav;
                lActivateCrashNav.muActivate = 1u;
                lActivateCrashNav.muParam = 0;
                mpStateInterface->OutputGuiEvent(lActivateCrashNav);

                GuiEvent533Wire_OnlineCreateFreeburn lHandBack;
                mpStateInterface->OutputGuiEvent(lHandBack);
            }
        }
    }

    // ================================================================================
    //  CheckPrivileges -- inlined into HandleGuiCacheEvent on the console.
    // ================================================================================
    bool OnlineCreateFreeburn::CheckPrivileges()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 376);
        return mpGuiCache->IsMultiplayerAllowed();
    }

    // ================================================================================
    //  HandleGuiCacheEvent -- adopt the first cache offered; without multiplayer privileges
    //  the screen backs out.
    // ================================================================================
    void OnlineCreateFreeburn::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);

        // ARTIST 0x8248DE78: the streamed form at line 311 (0x137); the line-376 assert that follows the adoption
        // below is CheckPrivileges' own, inlined (0x8248DEAC).
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in HandleGuiCacheEvent::Update", CGS_ARTIST_FILE, 311);

        if (mpGuiCache != 0)
        {
            return;
        }

        mpGuiCache = lpCacheEvent->mpCachePointer;

        if (!CheckPrivileges())
        {
            SendStateEvent("GO_BACK");
        }
    }

    // ================================================================================
    //  HandleInGameEvent -- GUI 50: the lobby exists and the player is in it.
    // ================================================================================
    void OnlineCreateFreeburn::HandleInGameEvent(const CgsModule::Event* lpInGameEvent)
    {
        // Both asserts fire on a null event (the streamed one, then the plain one).
        CGS_ASSERT_STREAM_AT(lpInGameEvent != 0, "Invalid event sent to OnlineCreateFreeburn::HandleInGameEvent", CGS_ARTIST_FILE, 337);
        CGS_ASSERT_AT(lpInGameEvent != 0, "lpInGameEvent", CGS_ARTIST_FILE, 339);

        GuiOverlayWaitFinishRequest lWaitEnterGame;
        lWaitEnterGame.Construct("CNOnlEntGame");
        mpStateInterface->OutputGuiEvent(lWaitEnterGame);

        SendStateEvent("ADVANCE");
    }

    // ================================================================================
    //  HandleInGameFailedEvent -- GUI 51: the create failed; back out.
    // ================================================================================
    void OnlineCreateFreeburn::HandleInGameFailedEvent(const CgsModule::Event* lpEvent)
    {
        // The console's text names HandleInGameEvent (the same pooled string).
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event sent to OnlineCreateFreeburn::HandleInGameEvent", CGS_ARTIST_FILE, 361);

        SendStateEvent("GO_BACK");
    }

    // ================================================================================
    //  HandleControllerInput -- the screen reacts to no button; only the null-event assert.
    // ================================================================================
    void OnlineCreateFreeburn::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event sent to OnlineCreateFreeburn::HandleControllerInput", CGS_ARTIST_FILE, 297);
    }
}

#undef CGS_ARTIST_FILE
