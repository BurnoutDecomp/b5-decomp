// GameSource/Gui/Flow/Screen/States/BrnCarSelectOnlineEnd.cpp
//
// BrnGui::CarSelectOnlineEnd -- the online car-select "ready / countdown" screen. The nine
// bodies, read off the console asm:
//
//   OnEnter / OnLeave / Update          the lifecycle and the internal-state chain; entry and
//                                       exit post the online car-select action (GUI 192)
//   UpdateLoadResources / UpdateWFInit  load BrnCarSelectOnlineEnd + its package; a client of
//                                       a host-chooses game shows the "host choosing" clip
//   UpdateRunning                       the countdown (GUI 82) and the lobby roster (GUI 244)
//   UpdatePermanent                     apt ONLOAD, disconnected (GUI 44), advance (GUI 280)
//   HandleLobbyPlayerList               the player table; a client follows the host's pick,
//                                       and keeps its own if the host has dropped
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with host sizeof sizes.

#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectOnlineEnd.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiCarSelectOnlineTimeLeftEvent
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCarSelectOnlineEnd.cpp"
#include <cstddef>                                                        // offsetof (wire records)
#include <cstring>                                                        // std::strstr
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStreamBase (debug print)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"      // InGamePlayerStatusData
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h" // LobbyPlayerStatusData
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: apt ONLOAD, disconnected, gui cache, the countdown,
    // advance (280) and the lobby roster.
    const s32 CarSelectOnlineEnd::maiEventToObserve[6] = { 21, 44, 64, 82, 280, 244 };
    const s32 CarSelectOnlineEnd::miNumEventsObserved  = 6;

    // BrnCarSelectOnlineEnd and the online car-select components package.
    const CgsGui::sResourceTuple CarSelectOnlineEnd::maResourcesToLoad[] =
    {
        { 151, CgsGui::E_GUI_RESOURCETYPE_APT },
        {  94, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const u32 CarSelectOnlineEnd::muNumResourcesToLoad = 2;

    const char CarSelectOnlineEnd::KAC_ONLINE_COUNTDOWN_NAME[13]       = "Countdown_mc";
    const char CarSelectOnlineEnd::KAC_ONLINE_PLAYER_LIST[15]          = "PlayerTable_mc";
    const char CarSelectOnlineEnd::KAC_HOST_CHOOSING_ANIMATOR_NAME[16] = "HostChoice_anim";

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type


        const s32 KI_EVENT_ADVANCE              = 280;

        // The movie UpdateLoadResources plays: the screen's own package.
        const u32 KU_CAR_SELECT_ONLINE_END_MOVIE_RESOURCE = 151;

        // The online-host-game state (GuiCache::GetOnlineHostGameState) of a game whose host
        // picks the car for everyone.
        const s32 KI_ONLINE_HOST_GAME_HOST_CHOOSES = 1;


        // Event 244: the eight lobby rows then the player count (+0x1C0).
        struct GuiEventNetworkLobbyPlayerListPayload
        {
            BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData
                maPlayers[CarSelectOnlinePlayerList::KI_MAX_PLAYERS];   // +0x000
            s32 miNumPlayers;                                           // +0x1C0
        };

        // The change-car request is DWARF's GuiChangeCarEvent (BrnGuiEventTypeDefs.h:4672, id 415 on the X360):
        // { 8, 415, 16, <pad>, the car id } on channel 40, 24 bytes.
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiChangeCarEvent>) == 24), "change-car record is 24 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiEventNetworkLobbyPlayerListPayload) >= 0x1C4),
                      "lobby roster count sits at +0x1C0");
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void CarSelectOnlineEnd::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "RG :: CSE : Entering Car Select - "
                                       << mpGuiCache->GetCurrentCarSelectType() << "\n";
        }

        mOnlineCountdown.Construct(KAC_ONLINE_COUNTDOWN_NAME, mpStateInterface, 0);
        mOnlinePlayerList.Construct(KAC_ONLINE_PLAYER_LIST, mpStateInterface, 0);
        mHostChoosingAnimator.Construct(KAC_HOST_CHOOSING_ANIMATOR_NAME, mpStateInterface, 0);

        // DWARF local GuiEventActivateCarSelect lActivateCarSelect (cpp:82); ARTIST stores the
        // type word (+0x54) before the state word (+0x50) @0x824966EC.
        GuiEventActivateCarSelect lActivateCarSelect;
        lActivateCarSelect.meCarSelectType = BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_ONLINE_EVENT_START;
        lActivateCarSelect.meState         = BrnGameState::GameStateModuleIO::E_CAR_SELECT_STATE_ACCEPT_CAR;
        mpStateInterface->OutputGuiEvent(lActivateCarSelect);

        meInternalState = E_INTERNALSTATE_LOADRESOURCES;
        mLastHostCarID  = 0;
    }

    // ================================================================================
    //  OnLeave
    // ================================================================================
    void CarSelectOnlineEnd::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level.
        mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);

        // DWARF local GuiEventActivateCarSelect lActivateEvent (cpp:175).
        GuiEventActivateCarSelect lActivateEvent;
        lActivateEvent.meCarSelectType = BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_ONLINE_EVENT_START;
        lActivateEvent.meState         = BrnGameState::GameStateModuleIO::E_CAR_SELECT_STATE_EXIT;
        mpStateInterface->OutputGuiEvent(lActivateEvent);

        meInternalState = E_INTERNALSTATE_LEFT;
    }

    // ================================================================================
    //  Update -- each step stores its state on entry and drops into the next one once it
    //  completes; the permanent handlers then run and the in-queue is cleared.
    // ================================================================================
    void CarSelectOnlineEnd::Update()
    {
        switch (meInternalState)
        {
        case E_INTERNALSTATE_LOADRESOURCES:
            meInternalState = E_INTERNALSTATE_LOADRESOURCES;
            if (!UpdateLoadResources())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_WFINIT:
            meInternalState = E_INTERNALSTATE_WFINIT;
            if (!UpdateWFInit())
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

        default:
            // Streamed in place, as ARTIST builds it (cpp:144).
            CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                 CGS_ARTIST_FILE, 144);
            break;
        }

        UpdatePermanent();

        mpInGuiEventQueue->Clear();
    }

    // ================================================================================
    //  UpdateLoadResources -- load the packages, play the screen, expect the host clip.
    // ================================================================================
    bool CarSelectOnlineEnd::UpdateLoadResources()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 195);

        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpStateInterface->PlayAptMovie(
                gGuiResourceIdentifier[KU_CAR_SELECT_ONLINE_END_MOVIE_RESOURCE], KI_APT_MOVIE_LEVEL);

            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mHostChoosingAnimator.GetName());
            return true;
        }
        return false;
    }

    // ================================================================================
    //  UpdateWFInit -- once the clip is up, a client of a host-chooses game shows it.
    // ================================================================================
    bool CarSelectOnlineEnd::UpdateWFInit()
    {
        if (!mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            return false;
        }

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

        if (mpGuiCache->GetOnlineHostGameState() == KI_ONLINE_HOST_GAME_HOST_CHOOSES)
        {
            mHostChoosingAnimator.AddOutputAptViewState("apt_Transition", "visible",
                                                        false);
        }

        return true;
    }

    // ================================================================================
    //  UpdateRunning -- the countdown and the lobby roster.
    // ================================================================================
    void CarSelectOnlineEnd::UpdateRunning()
    {


        // DWARF BrnCarSelectOnlineEnd.cpp:250..:252 (lpEvent, liEventSize, liEventId) and :263 (lpTimeLeft);
        // the PS3 table (:259) shows a switch on the event id.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId;
        for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventId)
            {
            case KI_EVENT_COUNTDOWN_TIME:
            {
                // GetFirstEvent / GetNextEvent hand back the untyped record (const CgsModule::Event*, DWARF
                // lpEvent :250); DWARF's lpTimeLeft (:263) is the typed pointer (PS3 :264 reads the float
                // through it, ARTIST 0x824A3460 `lfs f1,0(r31)`).
                const GuiCarSelectOnlineTimeLeftEvent* lpTimeLeft =
                    reinterpret_cast<const GuiCarSelectOnlineTimeLeftEvent*>(lpEvent);
                mOnlineCountdown.SetTimeLeft(lpTimeLeft->mfTimeLeft);
                break;
            }
            case KI_EVENT_LOBBY_PLAYER_LIST:
                HandleLobbyPlayerList(reinterpret_cast<const GuiEventNetworkLobbyPlayerList*>(lpEvent));
                break;
            }
        }
    }

    // ================================================================================
    //  UpdatePermanent
    // ================================================================================
    void CarSelectOnlineEnd::UpdatePermanent()
    {


        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            // ARTIST 0x8248FC10..0x8248FC28 compares 0x15, 0x2C, 0x118 in turn and lays the arms out 0x118, 0x2C,
            // 0x15: the switch, its cases in the layout order (an if / else-if chain is laid out the other way).
            switch (liEventId)
            {
            case KI_EVENT_ADVANCE:
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "RG :: CSE : SendStateEvent( \"ADVANCE\" )\n";
                }
                SendStateEvent("ADVANCE");
                break;

            case KI_EVENT_NETWORK_DISCONNECTED:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 318);
                mpGuiCache->SetDoDisconnectPopup(lpEvent);

                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "RG :: CSE : SendStateEvent( \"DISCONNECT\" )\n";
                }
                SendStateEvent("DISCONNECT");
                break;

            case KI_EVENT_APT_TRIGGER:
            {
                // A player-table row finished loading: let the table re-push it.
                const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
                if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD
                    && std::strstr(lpTrigger->mpacComponentName, mOnlinePlayerList.GetName()) != 0)
                {
                    mOnlinePlayerList.HandleLoadNotification(lpTrigger->mpacComponentName);
                }
                break;
            }
            }
        }
    }

    // ================================================================================
    //  HandleLobbyPlayerList -- bring the player table in line with the roster. In a game
    //  whose host picks the car, a client follows the host's pick once it is final; if the
    //  host has dropped out, the client keeps its own car.
    // ================================================================================
    void CarSelectOnlineEnd::HandleLobbyPlayerList(const GuiEventNetworkLobbyPlayerList* lpEvent)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache != NULL", CGS_ARTIST_FILE, 361);

        const GuiEventNetworkLobbyPlayerListPayload* lpPlayerList =
            reinterpret_cast<const GuiEventNetworkLobbyPlayerListPayload*>(lpEvent);

        CgsID lLocalPlayerCarID   = 0;
        bool  lbHostDisconnected  = false;

        s32 liPlayer = 0;
        for (; liPlayer < lpPlayerList->miNumPlayers; ++liPlayer)
        {
            const BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData& lrPlayer =
                lpPlayerList->maPlayers[liPlayer];

            if (!mOnlinePlayerList.IsShowing(liPlayer))
            {
                mOnlinePlayerList.Show(liPlayer);

                // ARTIST looks the player up twice (0x824969A8 for the assert, 0x824969D4 for the name): no local.
                CGS_ASSERT_AT(mpGuiCache->GetOnlinePlayerInfo(lrPlayer.mPlayerID) != 0,
                           "Trying to show the name of a player who isn't in our game", CGS_ARTIST_FILE, 375);
                mOnlinePlayerList.SetPlayerName(liPlayer,
                    mpGuiCache->GetOnlinePlayerInfo(lrPlayer.mPlayerID)->mPlayerName.GetPlayerName());
            }

            if (lrPlayer.mbLocalPlayer)
            {
                lLocalPlayerCarID = lrPlayer.mSelectedCarID;
            }
            else if (mpGuiCache->GetOnlineHostGameState() == KI_ONLINE_HOST_GAME_HOST_CHOOSES
                     && lrPlayer.mbIsHost)
            {
                if (mpGuiCache->GetOnlinePlayerDisconnected(
                        mpGuiCache->GetActiveRaceCarFromNetworkId(lrPlayer.mPlayerID)))
                {
                    lbHostDisconnected = true;
                }
                else
                {
                    if (lrPlayer.mSelectedCarID != mLastHostCarID)
                    {
                        mLastHostCarID = lrPlayer.mSelectedCarID;
                    }

                    if (lrPlayer.mbFinalSelection)
                    {
                        GuiChangeCarEvent lChangeEvent;   // DWARF cpp:404
                        lChangeEvent.mCarId = mLastHostCarID;   // stored before the assert stream (0x82496A9C)
                        CGS_ASSERT_STREAM_AT(mLastHostCarID != 0, "Trying to select a car will null id", CGS_ARTIST_FILE, 406);
                        mpStateInterface->OutputGuiEvent(lChangeEvent);
                    }
                }
            }

            mOnlinePlayerList.SetFinalSelection(liPlayer, lrPlayer.mbFinalSelection);
            mOnlinePlayerList.SetPlayerCar(liPlayer, lrPlayer.mSelectedCarID);
        }

        if (lbHostDisconnected)
        {
            CGS_ASSERT_STREAM_AT(lLocalPlayerCarID != 0, "Trying to select a car will null id", CGS_ARTIST_FILE, 422);
            GuiChangeCarEvent lChangeEvent;   // DWARF cpp:420
            lChangeEvent.mCarId = lLocalPlayerCarID;
            mpStateInterface->OutputGuiEvent(lChangeEvent);
        }

        // Take down the tail, from the first row the roster did not fill up to the first
        // row already hidden.
        for (; liPlayer < CarSelectOnlinePlayerList::KI_MAX_PLAYERS
               && mOnlinePlayerList.IsShowing(liPlayer); ++liPlayer)
        {
            mOnlinePlayerList.Hide(liPlayer);
        }
    }
}
