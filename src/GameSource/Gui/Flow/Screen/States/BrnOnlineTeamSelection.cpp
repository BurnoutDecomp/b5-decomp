// BrnGui::OnlineTeamSelection -- the "ON_TEAMS" online team-selection screen state,
// reconstructed from the console build.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineTeamSelection.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineTeamSelection.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                        // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"    // StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // VariableEventQueue<18432,16>
#include "GameSource/Gui/BrnGuiCache.h"                                     // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiAudioTriggerEvent / GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                    // gGuiResourceIdentifier
#include "GameSource/Input/GameInputActions.h"                              // EGameInputActions
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"   // InGamePlayerStatusData
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h" // LobbyPlayerStatusData

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineTeamSelection.cpp".

namespace BrnGui
{
namespace
{
    typedef CgsModule::VariableEventQueue<18432, 16> InGuiEventQueue;
    typedef BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData InGamePlayerStatusData;
    typedef BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData  LobbyPlayerStatusData;

    const s32 KI_CHANNEL_GUI_OUT = 40;

    const s32 KI_EVENT_CONTROLLER_PRESSED = 6;
    const s32 KI_EVENT_APT_TRIGGER        = 21;
    const s32 KI_EVENT_DISCONNECT         = 44;
    const s32 KI_EVENT_GUI_CACHE          = 64;
    const s32 KI_EVENT_LOBBY_PLAYER_LIST  = 244;

    // gGuiResourceIdentifier[179] == "ON_TEAMS", played on level 3.
    const u32 KU_ON_TEAMS_RESOURCE = 179;
    const s32 KI_SCREEN_MOVIE_LEVEL = 3;

    const s32 KI_MAX_PLAYERS = 8;   // the player-name menu rows / the lobby table size

    // The audio action and sound the highlight move plays.
    const s32 KI_AUDIO_ACTION_MENU_TOGGLE = 7;
    const u32 KU_AUDIO_TRIGGER_EVENT_ID   = 457;   // the console's queued id for the audio record



    // Event 244: the eight lobby rows, then the live count (+0x1C0).
    struct GuiEventNetworkLobbyPlayerListPayload
    {
        LobbyPlayerStatusData maPlayers[KI_MAX_PLAYERS];   // +0x000
        s32                   miNumPlayers;                // +0x1C0
    };
}

const s32 OnlineTeamSelection::maiEventToObserve[5] =
{
    KI_EVENT_CONTROLLER_PRESSED, KI_EVENT_APT_TRIGGER, KI_EVENT_DISCONNECT,
    KI_EVENT_GUI_CACHE, KI_EVENT_LOBBY_PLAYER_LIST,
};
const s32 OnlineTeamSelection::miNumEventsObserved = 5;

const CgsGui::sResourceTuple OnlineTeamSelection::maResourcesToLoad[1] =
{
    { KU_ON_TEAMS_RESOURCE, CgsGui::E_GUI_RESOURCETYPE_APT },
};

OnlineTeamSelection::OnlineTeamSelection()
{
}

void OnlineTeamSelection::Construct(CgsID liId, CgsFsm::ScriptedFsm* lpFsm)
{
    CGS_ASSERT_AT(lpFsm != 0,
        "lpFsm", CGS_ARTIST_FILE, 90 /* ARTIST 0x82487850 */);
    CgsGui::State::Construct(liId, lpFsm);
}

void OnlineTeamSelection::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mPlayerNameComponent.Construct("PlayerName", mpStateInterface, KI_MAX_PLAYERS, 0,
                                   Selectable::K_INVALID_ID);
    mpGuiCache        = 0;
    mSelectedPlayerID = -1;
    meSubState        = E_SUBSTATE_LOADING_SCREEN;
}

void OnlineTeamSelection::OnLeave()
{
    mpStateInterface->PlayAptMovie("", KI_SCREEN_MOVIE_LEVEL);
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

    mSelectedPlayerID = -1;
    if (mpGuiCache != 0)
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

    UnloadLobbyResources();
}

void OnlineTeamSelection::Update()
{
    // The screen is the X360 build's alone. A while loop: with a for loop the compiler calls the second GetAccessPointers() and
    // GetGuiCache() of the disconnect case, which ARTIST expands (0x824AEAD8..0x824AEB28).
    const CgsModule::Event* lpEvent;
    s32 liSize;
    s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent != 0)
    {
        switch (liEventId)
        {
        case KI_EVENT_GUI_CACHE:
            HandleGuiCacheEvent(lpEvent);
            CheckForCompletedLoads();
            break;

        case KI_EVENT_CONTROLLER_PRESSED:
            HandleControllerInputPressed(lpEvent);
            break;

        case KI_EVENT_LOBBY_PLAYER_LIST:
        {
            const GuiEventNetworkLobbyPlayerListPayload* lpPlayerList =
                reinterpret_cast<const GuiEventNetworkLobbyPlayerListPayload*>(lpEvent);

            s32 liSelectedPlayerID = -1;
            if (lpPlayerList->miNumPlayers > 0)
            {
                const s32 liHighlightedIndex = mPlayerNameComponent.GetHighlightedIndex();
                if (liHighlightedIndex > -1)
                    liSelectedPlayerID = lpPlayerList->maPlayers[liHighlightedIndex].mPlayerID;
            }
            if (meSubState != E_SUBSTATE_LOADING_SCREEN && meSubState != E_SUBSTATE_LOADING_COMPONENTS)
                ShowPlayerList(liSelectedPlayerID);
            break;
        }

        case KI_EVENT_DISCONNECT:
        {
            // The console re-reads the cache through the access pointers here (not the
            // latched mpGuiCache): a disconnect can arrive before the cache event.
            if (!mpStateInterface->GetAccessPointers()->GetGuiCache()->IsPerformInviteReceived())
                mpStateInterface->GetAccessPointers()->GetGuiCache()->SetDoDisconnectPopup(lpEvent);
            SendStateEvent("DISCONNECT");
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE << " at line " << 188 << "\n", CGS_ARTIST_FILE, 188);
            break;

        case KI_EVENT_APT_TRIGGER:   // nothing to do: ARTIST sends it to the end of the switch (0x824AEC88)
            break;
        }

        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }

    if (meSubState == E_SUBSTATE_MAIN)
        mPlayerNameComponent.Update();

    mpInGuiEventQueue->Clear();
}

void OnlineTeamSelection::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
{
    const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in HandleGuiCacheEvent::Update", CGS_ARTIST_FILE, 248);

    if (mpGuiCache == 0)
    {
        mpGuiCache = lpCacheEvent->mpCachePointer;
        SendStateEvent("TO_ON_CARSEL");
    }
}

void OnlineTeamSelection::CheckForCompletedLoads()
{
    CGS_ASSERT_AT(mpGuiCache != 0,
        "mpGuiCache", CGS_ARTIST_FILE, 273 /* ARTIST 0x824A1B08 */);

    switch (meSubState)
    {
    case E_SUBSTATE_LOADING_SCREEN:
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, 1))
        {
            SetExpectedLobbyComponents();
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_ON_TEAMS_RESOURCE],
                                           KI_SCREEN_MOVIE_LEVEL);
            meSubState = E_SUBSTATE_LOADING_COMPONENTS;
        }
        break;

    case E_SUBSTATE_LOADING_COMPONENTS:
        if (mpGuiCache != 0 && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            meSubState = E_SUBSTATE_MAIN;
            CGS_ASSERT_AT(mpGuiCache != 0,
                "mpGuiCache", CGS_ARTIST_FILE, 305 /* ARTIST 0x824A1B70 */);
            mSelectedPlayerID           = -1;
            mbHighlightOnSelectedPlayer = false;
        }
        break;

    default:
        break;
    }
}

void OnlineTeamSelection::SetExpectedLobbyComponents()
{
    CGS_ASSERT_AT(mpGuiCache != 0,
        "mpGuiCache", CGS_ARTIST_FILE, 538 /* ARTIST 0x824879E8 */);
    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    mPlayerNameComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
}

void OnlineTeamSelection::UnloadLobbyResources()
{
    mpStateInterface->PlayAptMovie("", KI_SCREEN_MOVIE_LEVEL);

    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 558);
    if (mpGuiCache != 0)
        mpGuiCache->UnloadResources(maResourcesToLoad, 1);
}

void OnlineTeamSelection::ShowPlayerList(s32 liSelectedPlayerID)
{
    s32 liPreviousIndex = mPlayerNameComponent.GetHighlightedIndex();
    if (liPreviousIndex == -1)
        liPreviousIndex = 0;

    mPlayerNameComponent.SetupMenu(mpGuiCache->miOnlinePlayerCount, false);

    // GetOnlinePlayerInfo is inlined by the console (its two bounds asserts included); the
    // row label is the player's online name.
    for (s32 liPlayerIndex = 0;
         liPlayerIndex < mpGuiCache->miOnlinePlayerCount;
         ++liPlayerIndex)
    {
        const InGamePlayerStatusData* lpPlayerInfo = mpGuiCache->GetOnlinePlayerInfoByIndex(liPlayerIndex);
        mPlayerNameComponent.SetText(liPlayerIndex, lpPlayerInfo->mPlayerName.macName);
    }

    // Find the lobby row of the selected player and highlight it.
    const s32 liNumPlayers = mpGuiCache->miOnlinePlayerCount;
    s32 liFoundIndex = 0;
    if (liNumPlayers > 0)
    {
        for (; liFoundIndex < liNumPlayers; ++liFoundIndex)
        {
            const LobbyPlayerStatusData* lpLobbyPlayer =
                &mpGuiCache->GetLobbyPlayerList()->maPlayerLobbyInfo[liFoundIndex];
            if (lpLobbyPlayer->mPlayerID == liSelectedPlayerID)
            {
                mPlayerNameComponent.HighlightIndex(liFoundIndex);
                break;
            }
        }
    }

    // Not found (or not following the selection): keep the previous row, clamped.
    const s32 liNumRows = mpGuiCache->miOnlinePlayerCount;
    if (liNumRows > 0 && (liFoundIndex == liNumRows || !mbHighlightOnSelectedPlayer))
    {
        if (liPreviousIndex >= liNumRows)
            liPreviousIndex = liNumRows - 1;
        mPlayerNameComponent.HighlightIndex(liPreviousIndex);
    }
}

void OnlineTeamSelection::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event sent to OnlineTeamSelection::HandleControllerInputPressed", CGS_ARTIST_FILE, 333);

    if (meSubState == E_SUBSTATE_MAIN)
        HandleControllerInputMainSubState(lpEvent);
}

void OnlineTeamSelection::HandleControllerInputMainSubState(const CgsModule::Event* lpEvent)
{
    const CgsGui::GuiEventControllerInputPressed* lpPress = static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);

    // A switch on the action: the UP case is tested first and placed last (ARTIST
    // 0x824A1C08 beq to 0x824A1C34), any other action returns.
    bool lbMoved;
    switch (lpPress->miButtonId)
    {
    case E_GAMEINPUTACTIONS_GUI_UP:
        if (mPlayerNameComponent.GetHighlightedIndex() <= -1)
            return;
        lbMoved = mPlayerNameComponent.HighlightPrevious();
        break;
    case E_GAMEINPUTACTIONS_GUI_DOWN:
        if (mPlayerNameComponent.GetHighlightedIndex() <= -1)
            return;
        lbMoved = mPlayerNameComponent.HighlightNext();
        break;
    default:
        return;
    }

    if (lbMoved)
    {
        // OutputGuiEvent<GuiAudioTriggerEvent>: { 100, 457, 12, the 100-byte record },
        // 112 bytes on channel 40.
        GuiAudioTriggerEvent lAudio;
        lAudio.Construct(KI_AUDIO_ACTION_MENU_TOGGLE, "", "MenuItemToggleDefault", "");
        mpStateInterface->OutputGuiEvent(lAudio);
    }
}
}

#undef CGS_ARTIST_FILE
