// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeNetworkToX.cpp
//
// The BrnGame::BrnGameModule network-bridge family. Each per-frame bridge reads the
// network module's OUTPUT buffer (BrnNetwork::BrnNetworkModuleIO::OutputBuffer /
// its NetworkToGuiInterface + NetworkEventQueue + InGamePlayerStatusInterface, the
// committed homes) and republishes its contents into the GUI + game-state subsystems --
// the mirror image of the controller bridges in GameBridgeControllerToX.cpp and the
// replay bridges in GameBridgeReplayToX.cpp.
//
// Reconstructed store-for-store from the console build:
//   TranslateNetworkInterfaceToGuiEvents, TranslateNetworkEventsToGameEvents,
//   TranslateNetworkEventsToGuiEvents (with its scoreboard-response arm) and
//   BridgeNetworkToGui.
//
// WHAT IS NAMED AND WHAT IS NOT:
//   * The network side is reached only through the real OutputBuffer accessors
//     (GetNetworkEventQueue / GetNetworkToGuiInterface / GetInGamePlayerStatusInterface /
//     GetOnlineLobbyPlayerStatusInterface / GetGuiEventQueue / IsPlaying / IsConnected /
//     GetPlayerActiveRaceCarIndex) and the interfaces' own members. Nothing is read at a
//     console offset of the IO buffer, whose host layout is pointer-widened.
//   * The records drained from the NetworkEventQueue are the network OUT events of
//     BrnNetworkOutEventTypeDefs.h (and the homes it pulls in) and are read by member.
//   * The game-state events are built through their members and posted with AddGameEvent.
//   * The GUI events are built through their members and posted with GuiModule::AddGuiEvent.
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeNetworkToX.cpp"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeNetworkToX.h"
#include "GameSource/Game/GameBridgeGameStateToX.h"    // BrnGame::PushGuiEvent (the shared GUI event push)

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"    // VariableEventQueue<14000/1536/32768/4096,16>
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                 // CgsGui::GuiEvent<N> (tag-only GUI events)
#include "GameShared/GameClasses/Development/CgsStrStream.h"        // CgsDev::StrStreamBase (mugshot debug spew)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"          // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameSource/Resource/BrnGameDataModuleIO.h"                // GameDataIO::InputBuffer (BridgeNetworkToGameDataModule)
#include "GameSource/Network/BrnNetworkModuleIO.h"                  // BrnNetwork::BrnNetworkModuleIO::OutputBuffer + interfaces
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"          // the network OUT-event records
#include "GameSource/GameState/BrnGameStateModuleIO.h"              // BrnGameState::GameStateModuleIO::PreWorldInputBuffer + events
#include "GameSource/GameState/BrnCgsPlayerName.h"                  // CgsNetwork::PlayerName (Mole4Avril debug roster)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"             // CgsCore::StrnCpy
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"           // CgsCore::MemCpy
#include "GameShared/GameClasses/Core/CgsID.h"                      // CgsIDCompress (the overlay wait-finish record)
#include "GameSource/GameState/BrnGameEvents.h"                     // the game-state network events (OnlinePlayerAddedEvent ...)
#include "GameSource/GameState/MugshotManager/BrnMugshotManager.h"  // OnlineImageReceivedEvent (136), OnlineImageCaptureAbortedEvent (138)
#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h" // BrnGameState::ImageToSaveEvent (event 156)
#include "GameSource/Network/SharedIO/BrnNetworkToGuiIOInterfaces.h" // NetworkToGuiInterface (live-revenge update queue)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"     // InGamePlayerStatusInterface / Data
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h" // OnlineLobbyPlayerStatusInterface / LobbyPlayerStatusData
#include <cstddef>   // offsetof (record layout pins)
#include <cstring>   // std::memcpy / std::strncpy

namespace
{
    // Layout pins for the game-state records this TU builds by member and posts with sizeof.
    typedef BrnGameState::GameStateModuleIO::OnlinePlayerAddedEvent               PinAdded;
    typedef BrnGameState::GameStateModuleIO::OnlinePlayerRemovedEvent             PinRemoved;
    typedef BrnGameState::GameStateModuleIO::OnlinePlayerFinalisedEvent           PinFinalised;
    typedef BrnGameState::GameStateModuleIO::ChangeNetworkCarEvent                PinChangeCar;
    typedef BrnGameState::GameStateModuleIO::RemotePlayerDisconnectedEvent        PinDisconnected;
    typedef BrnGameState::GameStateModuleIO::BuddyRemovedEvent                    PinBuddyRemoved;
    typedef BrnGameState::GameStateModuleIO::OnlineRoadRulesPersonalBestRecvEvent PinRoadRulesPB;
    typedef BrnGameState::GameStateModuleIO::OnlineRoadRulesUploadedEvent         PinRoadRulesUploaded;
    typedef BrnGameState::GameStateModuleIO::OnlineRoadRulesDownloadedEvent       PinRoadRulesDownloaded;
    typedef BrnGameState::GameStateModuleIO::OnlineRoadRulesConnectInfoEvent      PinRoadRulesConnect;
    typedef BrnGameState::GameStateModuleIO::FreeburnChallengeActionSuccessEvent  PinActionSuccess;
    typedef BrnGameState::GameStateModuleIO::FreeburnChallengeResetEvent          PinReset;
    typedef BrnGameState::GameStateModuleIO::ActiveFburnChallengeEvent            PinActiveChallenge;
    typedef BrnGameState::GameStateModuleIO::FburnChallengeSuccessUpdateEvent     PinSuccessUpdate;
    typedef BrnGameState::GameStateModuleIO::FburnChallengeSuccessEvent           PinSuccess;
    typedef BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData                PinStatus;
    CGS_STATIC_ASSERT((offsetof(PinAdded, mModelID)               == 0x00), "OnlinePlayerAddedEvent mModelID @ +0x00");
    CGS_STATIC_ASSERT((offsetof(PinAdded, mWheelID)               == 0x08), "OnlinePlayerAddedEvent mWheelID @ +0x08");
    CGS_STATIC_ASSERT((offsetof(PinAdded, mNetworkPlayerID)       == 0x10), "OnlinePlayerAddedEvent mNetworkPlayerID @ +0x10");
    CGS_STATIC_ASSERT((sizeof(PinAdded)        == 40), "event 127 is posted as 40 bytes");
    CGS_STATIC_ASSERT((sizeof(PinRemoved)      == 8),  "event 129 is posted as 8 bytes");
    CGS_STATIC_ASSERT((sizeof(PinFinalised)    == 4),  "event 128 is posted as 4 bytes");
    CGS_STATIC_ASSERT((sizeof(PinChangeCar)    == 32), "event 7 is posted as 32 bytes");
    CGS_STATIC_ASSERT((sizeof(PinDisconnected) == 4),  "event 121 is posted as 4 bytes");
    CGS_STATIC_ASSERT((sizeof(PinBuddyRemoved) == 16), "event 150 is posted as 16 bytes");
    CGS_STATIC_ASSERT((offsetof(PinRoadRulesPB, mPersonalBestPlayerID)       == 0x38), "event 130 player id @ +0x38");
    CGS_STATIC_ASSERT((offsetof(PinRoadRulesPB, mPersonalBestChallengeIndex) == 0x3C), "event 130 challenge index @ +0x3C");
    CGS_STATIC_ASSERT((offsetof(PinRoadRulesPB, mbWasPBByFriend)             == 0x40), "event 130 friend flag @ +0x40");
    CGS_STATIC_ASSERT((sizeof(PinRoadRulesPB)         == 72), "event 130 is posted as 72 bytes");
    CGS_STATIC_ASSERT((sizeof(PinRoadRulesUploaded)   == 8),  "event 131 is posted as 8 bytes");
    CGS_STATIC_ASSERT((sizeof(PinRoadRulesDownloaded) == 4),  "event 132 is posted as 4 bytes");
    CGS_STATIC_ASSERT((sizeof(PinRoadRulesConnect)    == 4),  "event 133 is posted as 4 bytes");
    CGS_STATIC_ASSERT((sizeof(PinActionSuccess)       == 16), "event 165 is posted as 16 bytes");
    CGS_STATIC_ASSERT((sizeof(PinReset)               == 16), "events 166 / 167 are posted as 16 bytes");
    CGS_STATIC_ASSERT((sizeof(PinActiveChallenge)     == 48), "event 173 is posted as 48 bytes");
    CGS_STATIC_ASSERT((sizeof(PinSuccessUpdate)       == 24), "event 171 is posted as 24 bytes");
    CGS_STATIC_ASSERT((sizeof(PinSuccess)             == 20), "event 172 is posted as 20 bytes");
    CGS_STATIC_ASSERT((sizeof(BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams) == 0x9C), "event 57 is posted as 156 bytes");
    CGS_STATIC_ASSERT((sizeof(PinStatus) == 312), "InGamePlayerStatusData record stride (0x138)");
    CGS_STATIC_ASSERT((offsetof(PinStatus, mPlayerName)          == 0x100), "mPlayerName @ +0x100");
    CGS_STATIC_ASSERT((offsetof(PinStatus, mNetworkPlayerID)     == 0x110), "mNetworkPlayerID @ +0x110");
    CGS_STATIC_ASSERT((offsetof(PinStatus, meActiveRaceCarIndex) == 0x114), "meActiveRaceCarIndex @ +0x114");
    CGS_STATIC_ASSERT((offsetof(PinStatus, mbIsInLocalGameWorld) == 0x12F), "mbIsInLocalGameWorld @ +0x12F");
    CGS_STATIC_ASSERT((sizeof(BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData) == 56), "LobbyPlayerStatusData record stride (0x38)");
}

namespace BrnGame
{
    using BrnNetwork::BrnNetworkModuleIO::OutputBuffer;
    using BrnNetwork::BrnNetworkModuleIO::NetworkEventQueue;
    using BrnNetwork::BrnNetworkModuleIO::NetworkToGuiInterface;
    using BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface;
    using BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData;
    using BrnNetwork::BrnNetworkModuleIO::OnlineLobbyPlayerStatusInterface;
    using BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData;

    // =========================================================================
    // TranslateNetworkInterfaceToGuiEvents
    // Walk the NetworkToGuiInterface's live-revenge update queue (the length is read once,
    // before the loop) and post one BrnGui::GuiLiveRevengeUpdateEvent per update.
    // =========================================================================
    void BrnGameModule::TranslateNetworkInterfaceToGuiEvents(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput, const NetworkToGuiInterface* lpInterface)
    {
        // The queue accessor is inlined on the console: the length is its miLength, and each
        // element is fetched through BaseEventQueue::GetEvent(index) (with its three asserts).
        const NetworkToGuiInterface::LiveRevengeUpdateQueue* lpLiveRevengeUpdateQueue =
            lpInterface->GetLiveRevengeUpdateQueue();
        const s32 liLiveRevengeUpdateQueueLength = lpLiveRevengeUpdateQueue->GetLength();

        for (s32 liIndex = 0; liIndex < liLiveRevengeUpdateQueueLength; ++liIndex)
        {
            const BrnNetwork::NetworkToGuiLiveRevengeUpdate lLiveRevengeUpdate =
                lpLiveRevengeUpdateQueue->GetEvent(liIndex);

            // The GUI record orders the four fields differently from the network update.
            BrnGui::GuiLiveRevengeUpdateEvent lGuiLiveRevengeUpdateEvent;
            lGuiLiveRevengeUpdateEvent.meNewStatus = lLiveRevengeUpdate.meNewStatus;
            lGuiLiveRevengeUpdateEvent.miDifference = lLiveRevengeUpdate.miDifference;
            lGuiLiveRevengeUpdateEvent.meAggressorActiveRaceCarIndex = lLiveRevengeUpdate.meAggressorActiveRaceCarIndex;
            lGuiLiveRevengeUpdateEvent.meVictimActiveRaceCarIndex = lLiveRevengeUpdate.meVictimActiveRaceCarIndex;
            mGuiModule.AddGuiEvent(lGuiLiveRevengeUpdateEvent, lpGuiInput);
        }
    }

    // =========================================================================
    // TranslateNetworkEventsToGameEvents
    // Drain the network OUTPUT buffer's NetworkEventQueue and translate each game-state-bound
    // network event into the matching game-state event, AddEvent'd into the PreWorld input
    // buffer's game-event queue under the console's event id and record size.
    // =========================================================================
    void BrnGameModule::TranslateNetworkEventsToGameEvents(
        BrnGameState::GameStateModuleIO::PreWorldInputBuffer* lpGameStateInput, const OutputBuffer* lpNetworkOutput)
    {
        namespace NetIO = BrnNetwork::BrnNetworkModuleIO;
        namespace GsIO  = BrnGameState::GameStateModuleIO;

        const CgsModule::Event*  lpEvent;
        const NetworkEventQueue* lpNetworkEventQueue;
        s32                      liEventSize;
        s32                      liEventType;

        lpNetworkEventQueue = lpNetworkOutput->GetNetworkEventQueue();
        CGS_ASSERT_AT(lpNetworkEventQueue != 0, "lpNetworkEventQueue", CGS_ARTIST_FILE, 465);

        liEventType = lpNetworkEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
                case NetIO::NetworkPlayerDisconnectedEvent::KI_EVENT_TYPE:  // 23
                {
                    const NetIO::NetworkPlayerDisconnectedEvent* lpPlayerDisconnectedEvent =
                        static_cast<const NetIO::NetworkPlayerDisconnectedEvent*>(lpEvent);
                    GsIO::RemotePlayerDisconnectedEvent lPlayerDisconnectedEvent;
                    CGS_ASSERT_AT(lpPlayerDisconnectedEvent != 0, "lpPlayerDisconnectedEvent", CGS_ARTIST_FILE, 482);
                    if (lpPlayerDisconnectedEvent->GetDisconnectStatus() ==
                        NetIO::NetworkPlayerDisconnectedEvent::E_DISCONNECT_STATUS_DISCONNECTED)
                    {
                        lPlayerDisconnectedEvent.SetNetworkPlayerID(lpPlayerDisconnectedEvent->GetNetworkPlayerID());
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerDisconnectedEvent);
                    }
                    break;
                }

                case NetIO::NetworkOutInviteRequest::KI_EVENT_TYPE:  // 6
                {
                    GsIO::RequestInviteEvent lRequestInviteEvent;
                    const NetIO::NetworkOutInviteRequest* lpInviteRequestEvent =
                        static_cast<const NetIO::NetworkOutInviteRequest*>(lpEvent);
                    CGS_ASSERT_AT(lpInviteRequestEvent != 0, "lpInviteRequestEvent", CGS_ARTIST_FILE, 502);
                    lRequestInviteEvent.mInviteParams = lpInviteRequestEvent->mInviteParams;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRequestInviteEvent);
                    break;
                }

                case NetIO::NetworkOutGameParamsChanged::KI_EVENT_TYPE:  // 15
                {
                    GsIO::OnlineGameParamsChanged lParamsChangedEvent;
                    const NetIO::NetworkOutGameParamsChanged* lpNetworkEvent =
                        static_cast<const NetIO::NetworkOutGameParamsChanged*>(lpEvent);
                    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 516);
                    lParamsChangedEvent.mbIsRanked = lpNetworkEvent->mbRanked;
                    lParamsChangedEvent.meGameMode = static_cast<GsIO::EGameModeType>(lpNetworkEvent->meGameMode);
                    CGS_ASSERT_AT(lpGameStateInput != 0, "lpGameStateInput", CGS_ARTIST_FILE, 521);
                    CGS_ASSERT_AT(lpGameStateInput->GetGameEventQueue() != 0, "lpGameStateInput->GetGameEventQueue()", CGS_ARTIST_FILE, 522);
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lParamsChangedEvent);
                    break;
                }

                case NetIO::NetworkOutPlayerLeftGame::KI_EVENT_TYPE:  // 24
                {
                    GsIO::LocalPlayerLeftLobby lEvent;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lEvent);
                    break;
                }

                case NetIO::NetworkOutLaunchedEvent::KI_EVENT_TYPE:  // 27
                {
                    GsIO::OnlineGameLaunchedEvent lLaunchedEvent;
                    const NetIO::NetworkOutLaunchedEvent* lpLaunchedEvent =
                        static_cast<const NetIO::NetworkOutLaunchedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpLaunchedEvent != 0, "lpLaunchedEvent", CGS_ARTIST_FILE, 540);
                    lLaunchedEvent.mbSuccessfulLaunch = lpLaunchedEvent->mbSuccessfulLaunch;
                    lLaunchedEvent.miVehicleClassLimit = lpLaunchedEvent->miVehicleClassLimit;
                    lLaunchedEvent.mbHostChoiceCarAndNotHost = lpLaunchedEvent->mbHostChoiceCarAndNotHost;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lLaunchedEvent);
                    break;
                }

                case NetIO::NetworkOutPlayerAddedEvent::KI_EVENT_TYPE:  // 16
                {
                    const NetIO::NetworkOutPlayerAddedEvent* lpPlayerAddedEvent =
                        static_cast<const NetIO::NetworkOutPlayerAddedEvent*>(lpEvent);
                    GsIO::OnlinePlayerAddedEvent lPlayerAdded;
                    lPlayerAdded.SetNetworkPlayerID(lpPlayerAddedEvent->GetNetworkPlayerID());
                    lPlayerAdded.SetModelID(lpPlayerAddedEvent->GetModelID());
                    lPlayerAdded.mf18 = lpPlayerAddedEvent->mf18;
                    lPlayerAdded.SetWheelID(lpPlayerAddedEvent->GetWheelID());
                    lPlayerAdded.SetTeam(lpPlayerAddedEvent->GetTeam());
                    lPlayerAdded.SetLocalPlayer(lpPlayerAddedEvent->IsLocalPlayer());
                    lPlayerAdded.SetCarColourIndex(lpPlayerAddedEvent->GetCarColourIndex());
                    lPlayerAdded.SetCarPaintFinishIndex(lpPlayerAddedEvent->GetCarPaintFinishIndex());
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerAdded);
                    break;
                }

                case NetIO::NetworkOutPlayerFinalisedEvent::KI_EVENT_TYPE:  // 20
                {
                    const NetIO::NetworkOutPlayerFinalisedEvent* lpPlayerFinalisedEvent =
                        static_cast<const NetIO::NetworkOutPlayerFinalisedEvent*>(lpEvent);
                    GsIO::OnlinePlayerFinalisedEvent lPlayerFinalised;
                    lPlayerFinalised.SetNetworkPlayerID(lpPlayerFinalisedEvent->GetNetworkPlayerID());
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerFinalised);
                    break;
                }

                case NetIO::NetworkOutPlayerRemovedEvent::KI_EVENT_TYPE:  // 17
                {
                    const NetIO::NetworkOutPlayerRemovedEvent* lpPlayerRemovedEvent =
                        static_cast<const NetIO::NetworkOutPlayerRemovedEvent*>(lpEvent);
                    GsIO::OnlinePlayerRemovedEvent lPlayerRemoved;
                    lPlayerRemoved.SetNetworkPlayerID(lpPlayerRemovedEvent->GetNetworkPlayerID());
                    lPlayerRemoved.SetIsLocalPlayerInGame(lpPlayerRemovedEvent->IsLocalPlayerInGame());
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerRemoved);
                    break;
                }

                case NetIO::NetworkOutRecvRoadRulesPBEvent::KI_EVENT_TYPE:  // 35
                {
                    GsIO::OnlineRoadRulesPersonalBestRecvEvent lRoadRulesPBEvent;
                    const NetIO::NetworkOutRecvRoadRulesPBEvent* lpRoadRulesPersonalBest =
                        static_cast<const NetIO::NetworkOutRecvRoadRulesPBEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpRoadRulesPersonalBest != 0, "lpRoadRulesPersonalBest", CGS_ARTIST_FILE, 602);
                    CgsCore::MemCpy(&lRoadRulesPBEvent.mPersonalBestScore, &lpRoadRulesPersonalBest->mPersonalBestScore, sizeof(lRoadRulesPBEvent.mPersonalBestScore));
                    lRoadRulesPBEvent.mPersonalBestPlayerID = lpRoadRulesPersonalBest->mPersonalBestPlayerID;
                    lRoadRulesPBEvent.mPersonalBestChallengeIndex = lpRoadRulesPersonalBest->mPersonalBestChallengeIndex;
                    lRoadRulesPBEvent.mbWasPBByFriend = lpRoadRulesPersonalBest->mbWasPBByFriend;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRoadRulesPBEvent);
                    break;
                }

                case NetIO::NetworkOutRecvRoadRulesUploadedEvent::KI_EVENT_TYPE:  // 36
                {
                    GsIO::OnlineRoadRulesUploadedEvent lRoadRulesUploadedEvent;
                    const NetIO::NetworkOutRecvRoadRulesUploadedEvent* lpRoadRulesUploadedEvent =
                        static_cast<const NetIO::NetworkOutRecvRoadRulesUploadedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpRoadRulesUploadedEvent != 0, "lpRoadRulesUploadedEvent", CGS_ARTIST_FILE, 624);
                    lRoadRulesUploadedEvent.mStartUploadIndex = lpRoadRulesUploadedEvent->mStartUploadIndex;
                    lRoadRulesUploadedEvent.mEndUploadIndex = lpRoadRulesUploadedEvent->mEndUploadIndex;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRoadRulesUploadedEvent);
                    break;
                }

                case NetIO::NetworkOutRoadRulesDownloadedEvent::KI_EVENT_TYPE:  // 37
                {
                    GsIO::OnlineRoadRulesDownloadedEvent lRoadRulesDownloadedEvent;
                    const NetIO::NetworkOutRoadRulesDownloadedEvent* lpRoadRulesDownloadedEvent =
                        static_cast<const NetIO::NetworkOutRoadRulesDownloadedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpRoadRulesDownloadedEvent != 0, "lpRoadRulesDownloadedEvent", CGS_ARTIST_FILE, 642);
                    lRoadRulesDownloadedEvent.muTimestampOfDownload = lpRoadRulesDownloadedEvent->muTimestampOfDownload;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRoadRulesDownloadedEvent);
                    break;
                }

                case NetIO::NetworkOutPlayerChangedCarEvent::KI_EVENT_TYPE:  // 18
                {
                    const NetIO::NetworkOutPlayerChangedCarEvent* lpPlayerChangedCarEvent =
                        static_cast<const NetIO::NetworkOutPlayerChangedCarEvent*>(lpEvent);
                    GsIO::ChangeNetworkCarEvent lPlayerChangedCarEvent;
                    lPlayerChangedCarEvent.SetNetworkPlayerID(lpPlayerChangedCarEvent->GetNetworkPlayerID());
                    lPlayerChangedCarEvent.SetModelID(lpPlayerChangedCarEvent->GetModelID());
                    lPlayerChangedCarEvent.mf18 = lpPlayerChangedCarEvent->mf10;
                    lPlayerChangedCarEvent.SetWheelID(lpPlayerChangedCarEvent->GetWheelID());
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerChangedCarEvent);
                    break;
                }

                case NetIO::NetworkOutLocalPlayerConnected::KI_EVENT_TYPE:  // 39
                {
                    const NetIO::NetworkOutLocalPlayerConnected* lpPlayerConnectedEvent =
                        static_cast<const NetIO::NetworkOutLocalPlayerConnected*>(lpEvent);
                    CGS_ASSERT_AT(lpPlayerConnectedEvent != 0, "lpPlayerConnectedEvent", CGS_ARTIST_FILE, 674);
                    GsIO::LocalPlayerConnectedEvent lPlayerConnectedEvent;
                    lPlayerConnectedEvent.mNetworkPlayerID = lpPlayerConnectedEvent->mPlayerID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lPlayerConnectedEvent);
                    break;
                }

                case NetIO::NetworkOutNetworkPlayerCollectableEvent::KI_EVENT_TYPE:  // 44
                {
                    GsIO::OnlineNetworkPlayerCollectableEvent lNetworkPlayerCollectableEvent;
                    const NetIO::NetworkOutNetworkPlayerCollectableEvent* lpCollectableEvent =
                        static_cast<const NetIO::NetworkOutNetworkPlayerCollectableEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpCollectableEvent != 0, "lpCollectableEvent", CGS_ARTIST_FILE, 687);
                    lNetworkPlayerCollectableEvent.mID = lpCollectableEvent->mID;
                    lNetworkPlayerCollectableEvent.meType = lpCollectableEvent->meType;
                    lNetworkPlayerCollectableEvent.mNetworkPlayerID = lpCollectableEvent->mNetworkPlayerID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lNetworkPlayerCollectableEvent);
                    break;
                }

                case NetIO::NetworkOutGetOfflineProgression::KI_EVENT_TYPE:  // 55
                {
                    GsIO::GameStatsRequestEvent lEvent;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lEvent);
                    break;
                }

                case NetIO::NetworkOutImageReceivedEvent::KI_EVENT_TYPE:  // 57
                {
                    BrnGameState::OnlineImageReceivedEvent lImageReceievedEvent;
                    const NetIO::NetworkOutImageReceivedEvent* lpImageReceivedEvent =
                        static_cast<const NetIO::NetworkOutImageReceivedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpImageReceivedEvent != 0, "lpImageReceivedEvent", CGS_ARTIST_FILE, 710);
                    lImageReceievedEvent.miCaptureCarWord = lpImageReceivedEvent->meImageSenderRaceCarIndex;
                    lImageReceievedEvent.meImageType = lpImageReceivedEvent->meReceivedImageType;
                    lImageReceievedEvent.mImageId = lpImageReceivedEvent->mRoadID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lImageReceievedEvent);
                    break;
                }

                case NetIO::NetworkOutMugshotToSaveEvent::KI_EVENT_TYPE:  // 58
                {
                    BrnGameState::ImageToSaveEvent lImageToSaveEvent;
                    const NetIO::NetworkOutMugshotToSaveEvent* lpMugshotToSaveEvent =
                        static_cast<const NetIO::NetworkOutMugshotToSaveEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpMugshotToSaveEvent != 0, "lpMugshotToSaveEvent", CGS_ARTIST_FILE, 728);
                    lImageToSaveEvent.meImageType = lpMugshotToSaveEvent->meImageGalleryType;
                    lImageToSaveEvent.mUniquePlayerID = lpMugshotToSaveEvent->mUniquePlayerID;
                    lImageToSaveEvent.mpTexture = lpMugshotToSaveEvent->mpTexture;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lImageToSaveEvent);
                    break;
                }

                case NetIO::NetworkOutSwitchBurningHomeRunRunner::KI_EVENT_TYPE:  // 61
                {
                    GsIO::BurningHomeRunSwitchRunnerEvent lGameStateSwitchRunnerEvent;
                    const NetIO::NetworkOutSwitchBurningHomeRunRunner* lpNetworkSwitchRunnerEvent =
                        static_cast<const NetIO::NetworkOutSwitchBurningHomeRunRunner*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkSwitchRunnerEvent != 0, "lpNetworkSwitchRunnerEvent", CGS_ARTIST_FILE, 744);
                    lGameStateSwitchRunnerEvent.mNewRunnerPlayerID = lpNetworkSwitchRunnerEvent->mNewRunnerID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lGameStateSwitchRunnerEvent);
                    break;
                }

                case NetIO::NetworkOutRoadRulesConnectedOnlineEvent::KI_EVENT_TYPE:  // 38
                {
                    GsIO::OnlineRoadRulesConnectInfoEvent lRoadRulesConnectEvent;
                    const NetIO::NetworkOutRoadRulesConnectedOnlineEvent* lpNetworkRRConnectEvent =
                        static_cast<const NetIO::NetworkOutRoadRulesConnectedOnlineEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkRRConnectEvent != 0, "lpNetworkRRConnectEvent", CGS_ARTIST_FILE, 759);
                    lRoadRulesConnectEvent.muLastRoadRulesResetTime = lpNetworkRRConnectEvent->muLastRoadRulesResetTime;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRoadRulesConnectEvent);
                    break;
                }

                case NetIO::NetworkOutBurnoutSkillzChanged::KI_EVENT_TYPE:  // 62
                {
                    GsIO::NewRemoteBurnoutSkillzEvent lGamestateSkillzEvent;
                    const NetIO::NetworkOutBurnoutSkillzChanged* lpBurnoutSkillzNetworkEvent =
                        static_cast<const NetIO::NetworkOutBurnoutSkillzChanged*>(lpEvent);
                    CGS_ASSERT_AT(lpBurnoutSkillzNetworkEvent != 0, "lpBurnoutSkillzNetworkEvent", CGS_ARTIST_FILE, 774);
                    lGamestateSkillzEvent.mPlayerID = lpBurnoutSkillzNetworkEvent->mPlayerID;
                    lGamestateSkillzEvent.mNewSkillzData = lpBurnoutSkillzNetworkEvent->mNewSkillzData;
                    lGamestateSkillzEvent.mbInitialData = lpBurnoutSkillzNetworkEvent->mbInitialData;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lGamestateSkillzEvent);
                    break;
                }

                case NetIO::NetworkOutShowtimeUpdate::KI_EVENT_TYPE:  // 63
                {
                    GsIO::ShowtimeUpdateEvent lShowtimeUpdateEvent;
                    const NetIO::NetworkOutShowtimeUpdate* lpShowtimeUpdateNetworkEvent =
                        static_cast<const NetIO::NetworkOutShowtimeUpdate*>(lpEvent);
                    CGS_ASSERT_AT(lpShowtimeUpdateNetworkEvent != 0, "lpShowtimeUpdateNetworkEvent", CGS_ARTIST_FILE, 790);
                    lShowtimeUpdateEvent.mPlayerID = lpShowtimeUpdateNetworkEvent->mPlayerID;
                    lShowtimeUpdateEvent.miShowtimeScore = lpShowtimeUpdateNetworkEvent->miShowtimeScore;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lShowtimeUpdateEvent);
                    break;
                }

                case NetIO::NetworkOutShowtimeSwitch::KI_EVENT_TYPE:  // 64
                {
                    GsIO::ShowtimeModeSwitchEvent lShowtimeModeSwitchEvent;
                    const NetIO::NetworkOutShowtimeSwitch* lpShowtimeModeSwitchNetworkEvent =
                        static_cast<const NetIO::NetworkOutShowtimeSwitch*>(lpEvent);
                    CGS_ASSERT_AT(lpShowtimeModeSwitchNetworkEvent != 0, "lpShowtimeModeSwitchNetworkEvent", CGS_ARTIST_FILE, 806);
                    lShowtimeModeSwitchEvent.mPlayerID = lpShowtimeModeSwitchNetworkEvent->mPlayerID;
                    lShowtimeModeSwitchEvent.miFinalScore = lpShowtimeModeSwitchNetworkEvent->miFinalShowtimeScore;
                    lShowtimeModeSwitchEvent.mbEnteringShowtime = lpShowtimeModeSwitchNetworkEvent->mbEnteringShowtime;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lShowtimeModeSwitchEvent);
                    break;
                }

                case NetIO::NetworkOutFreeburnChallenge::KI_EVENT_TYPE:  // 65
                {
                    const NetIO::NetworkOutFreeburnChallenge* lpFreeburnChallengeNetworkEvent =
                        static_cast<const NetIO::NetworkOutFreeburnChallenge*>(lpEvent);
                    CGS_ASSERT_AT(lpFreeburnChallengeNetworkEvent != 0, "lpFreeburnChallengeNetworkEvent", CGS_ARTIST_FILE, 821);
                    // EChallengeEventType: SELECTED (0), TRIGGERED (1), ACTION_SUCCESS (2), RESET (3), reset every action (4).
                    if (lpFreeburnChallengeNetworkEvent->meEventType == 0)
                    {
                        GsIO::FreeburnChallengeSelectedRemotelyEvent lChallengeEvent;
                        lChallengeEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lChallengeEvent);
                    }
                    else if (lpFreeburnChallengeNetworkEvent->meEventType == 1)
                    {
                        GsIO::FreeburnChallengeTriggeredRemotelyEvent lChallengeTriggeredRemotelyEvent;
                        lChallengeTriggeredRemotelyEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lChallengeTriggeredRemotelyEvent);
                    }
                    else if (lpFreeburnChallengeNetworkEvent->meEventType == 3)
                    {
                        GsIO::FreeburnChallengeResetEvent lChallengeResetEvent;
                        lChallengeResetEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lChallengeResetEvent.miActionIndex = lpFreeburnChallengeNetworkEvent->miActionIndex;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lChallengeResetEvent);
                    }
                    else if (lpFreeburnChallengeNetworkEvent->meEventType == 4)
                    {
                        GsIO::FreeburnChallengeResetAllActionsEvent lChallengeResetEvent;
                        lChallengeResetEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lChallengeResetEvent.miActionIndex = lpFreeburnChallengeNetworkEvent->miActionIndex;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lChallengeResetEvent);
                    }
                    else if (lpFreeburnChallengeNetworkEvent->meEventType == 2)
                    {
                        GsIO::FreeburnChallengeActionSuccessEvent lActionSuccessEvent;
                        lActionSuccessEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lActionSuccessEvent.miActionIndex = lpFreeburnChallengeNetworkEvent->miActionIndex;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lActionSuccessEvent);
                    }
                    else
                    {
                        GsIO::FreeburnChallengeEndedEvent lEndChallengeEvent;
                        lEndChallengeEvent.mChallengeID = lpFreeburnChallengeNetworkEvent->mChallengeID;
                        lEndChallengeEvent.meChallengeStatus = lpFreeburnChallengeNetworkEvent->meChallengeStatus;
                        lpGameStateInput->GetGameEventQueue()->AddGameEvent(lEndChallengeEvent);
                    }
                    break;
                }

                case NetIO::NetworkOutHostChangedEvent::KI_EVENT_TYPE:  // 45
                {
                    GsIO::OnlineNewHostEvent lGameStateNewHostEvent;
                    const NetIO::NetworkOutHostChangedEvent* lpNetworkNewHostEvent =
                        static_cast<const NetIO::NetworkOutHostChangedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkNewHostEvent != 0, "lpNetworkNewHostEvent", CGS_ARTIST_FILE, 878);
                    lGameStateNewHostEvent.mbIsLocalPlayerNowHost = lpNetworkNewHostEvent->mbIsLocalPlayerNowHost;
                    lGameStateNewHostEvent.mbIsFirstHost = lpNetworkNewHostEvent->mbIsFirstHost;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lGameStateNewHostEvent);
                    break;
                }

                case NetIO::NetworkOutAbortImageCaptureEvent::KI_EVENT_TYPE:  // 59
                {
                    BrnGameState::OnlineImageCaptureAbortedEvent lAbortDisplayEvent;
                    const NetIO::NetworkOutAbortImageCaptureEvent* lpAbortCaptureEvent =
                        static_cast<const NetIO::NetworkOutAbortImageCaptureEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpAbortCaptureEvent != 0, "lpAbortCaptureEvent", CGS_ARTIST_FILE, 893);
                    lAbortDisplayEvent.mbAbortCaptureMachine = lpAbortCaptureEvent->mbCapture;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lAbortDisplayEvent);
                    break;
                }

                case NetIO::NetworkOutFburnChallengeSuccessUpdateEvent::KI_EVENT_TYPE:  // 67
                {
                    GsIO::FburnChallengeSuccessUpdateEvent lFburnChallengeSuccessUpdateEvent;
                    const NetIO::NetworkOutFburnChallengeSuccessUpdateEvent* lpFburnChallengeSuccessUpdateEvent =
                        static_cast<const NetIO::NetworkOutFburnChallengeSuccessUpdateEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpFburnChallengeSuccessUpdateEvent != 0, "lpFburnChallengeSuccessUpdateEvent", CGS_ARTIST_FILE, 908);
                    lFburnChallengeSuccessUpdateEvent.mChallengeSuccessUpdate = lpFburnChallengeSuccessUpdateEvent->mChallengeSuccessUpdate;
                    lFburnChallengeSuccessUpdateEvent.meActiveRaceCarIndex = lpFburnChallengeSuccessUpdateEvent->meActiveRaceCarIndex;
                    lFburnChallengeSuccessUpdateEvent.miChallengeUpdateFrame = lpFburnChallengeSuccessUpdateEvent->miChallengeUpdateFrame;
                    lFburnChallengeSuccessUpdateEvent.miActionIndex = lpFburnChallengeSuccessUpdateEvent->miActionIndex;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lFburnChallengeSuccessUpdateEvent);
                    break;
                }

                case NetIO::NetworkOutFburnChallengeSuccessEvent::KI_EVENT_TYPE:  // 68
                {
                    GsIO::FburnChallengeSuccessEvent lFburnChallengeSuccessEvent;
                    const NetIO::NetworkOutFburnChallengeSuccessEvent* lpFburnChallengeSuccessEvent =
                        static_cast<const NetIO::NetworkOutFburnChallengeSuccessEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpFburnChallengeSuccessEvent != 0, "lpFburnChallengeSuccessEvent", CGS_ARTIST_FILE, 927);
                    lFburnChallengeSuccessEvent.miChallengeUpdateFrame = lpFburnChallengeSuccessEvent->miFramesSinceNetworkStart;
                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mafActionScores, lpFburnChallengeSuccessEvent->mafActionScores, sizeof(lFburnChallengeSuccessEvent.mafActionScores));
                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mabSuccessfulActions, lpFburnChallengeSuccessEvent->mabSuccessfulActions, sizeof(lFburnChallengeSuccessEvent.mabSuccessfulActions));
                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mabAccumulationThisFrame, lpFburnChallengeSuccessEvent->mabAccumulationThisFrame, sizeof(lFburnChallengeSuccessEvent.mabAccumulationThisFrame));
                    lFburnChallengeSuccessEvent.meActiveRaceCarIndex = lpFburnChallengeSuccessEvent->meActiveRaceCarIndex;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lFburnChallengeSuccessEvent);
                    break;
                }

                case NetIO::NetworkOutActiveFburnChallengeEvent::KI_EVENT_TYPE:  // 66
                {
                    GsIO::ActiveFburnChallengeEvent lActiveFBurnChallengeEvent;
                    const NetIO::NetworkOutActiveFburnChallengeEvent* lpActiveFreeburnChallengeEvent =
                        static_cast<const NetIO::NetworkOutActiveFburnChallengeEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpActiveFreeburnChallengeEvent != 0, "lpActiveFreeburnChallengeEvent", CGS_ARTIST_FILE, 955);
                    lActiveFBurnChallengeEvent.mChallengeID = lpActiveFreeburnChallengeEvent->mChallengeID;
                    lActiveFBurnChallengeEvent.miNumPlayersInChallenge = lpActiveFreeburnChallengeEvent->miNumPlayersInChallenge;
                    CgsCore::MemCpy(lActiveFBurnChallengeEvent.maePlayersInChallengeARCI, lpActiveFreeburnChallengeEvent->maePlayersInChallengeARCI,
                                    sizeof(lActiveFBurnChallengeEvent.maePlayersInChallengeARCI));
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lActiveFBurnChallengeEvent);
                    break;
                }

                case NetIO::NetworkOutRemotePlayerHitCheckpoint::KI_EVENT_TYPE:  // 46
                {
                    const NetIO::NetworkOutRemotePlayerHitCheckpoint* lpNetworkCheckpointEvent =
                        static_cast<const NetIO::NetworkOutRemotePlayerHitCheckpoint*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkCheckpointEvent != 0, "lpNetworkCheckpointEvent", CGS_ARTIST_FILE, 975);
                    GsIO::RemotePlayerTriggeredCheckpoint lGameStateCheckpointEvent;
                    lGameStateCheckpointEvent.miCheckpointIndex = lpNetworkCheckpointEvent->miCheckpointIndex;
                    lGameStateCheckpointEvent.mNetworkPlayerID = lpNetworkCheckpointEvent->mNetworkPlayerID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lGameStateCheckpointEvent);
                    break;
                }

                case NetIO::NetworkOutStuntScoreUpdatedEvent::KI_EVENT_TYPE:  // 47
                {
                    const NetIO::NetworkOutStuntScoreUpdatedEvent* lpNetworkStuntScoreUpdatedEvent =
                        static_cast<const NetIO::NetworkOutStuntScoreUpdatedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkStuntScoreUpdatedEvent != 0, "lpNetworkStuntScoreUpdatedEvent", CGS_ARTIST_FILE, 990);
                    GsIO::StuntScoreUpdatedEvent lStuntScoreUpdatedEvent;
                    lStuntScoreUpdatedEvent.miStuntScore = lpNetworkStuntScoreUpdatedEvent->miStuntScore;
                    lStuntScoreUpdatedEvent.mNetworkPlayerID = lpNetworkStuntScoreUpdatedEvent->mNetworkPlayerID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lStuntScoreUpdatedEvent);
                    break;
                }

                case NetIO::NetworkOutRivalCount::KI_EVENT_TYPE:  // 49
                {
                    const NetIO::NetworkOutRivalCount* lpNetworkRivalCountEvent =
                        static_cast<const NetIO::NetworkOutRivalCount*>(lpEvent);
                    CGS_ASSERT_AT(lpNetworkRivalCountEvent != 0, "lpNetworkRivalCountEvent", CGS_ARTIST_FILE, 1005);
                    GsIO::OnlineRivalCount lOnlineRivalCountEvent;
                    lOnlineRivalCountEvent.miRivalCount = lpNetworkRivalCountEvent->miNumberOfRivals;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lOnlineRivalCountEvent);
                    break;
                }

                case NetIO::NetworkOutCaughtFever::KI_EVENT_TYPE:  // 50
                {
                    GsIO::OnlineCaughtFever lOnlineCaughtFeverEvent;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lOnlineCaughtFeverEvent);
                    break;
                }

                case NetIO::NetworkOutSentMugshot::KI_EVENT_TYPE:  // 60
                {
                    GsIO::OnlineMugshotSent lOnlineMugshotSentEvent;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lOnlineMugshotSentEvent);
                    break;
                }

                case NetIO::NetworkOutBuddyRemovedEvent::KI_EVENT_TYPE:  // 14
                {
                    GsIO::BuddyRemovedEvent lBuddyRemovedEvent;
                    const NetIO::NetworkOutBuddyRemovedEvent* lpBuddyRemovedEvent =
                        static_cast<const NetIO::NetworkOutBuddyRemovedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpBuddyRemovedEvent != 0, "lpBuddyRemovedEvent", CGS_ARTIST_FILE, 1036);
                    lBuddyRemovedEvent.mRemovedBuddyName = lpBuddyRemovedEvent->mRemovedBuddyName;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lBuddyRemovedEvent);
                    break;
                }

                case NetIO::NetworkOutInstantFreeburnEvent::KI_EVENT_TYPE:  // 12
                {
                    GsIO::InstantFreeburnEvent lInstantFreeburnEvent;
                    const NetIO::NetworkOutInstantFreeburnEvent* lpInstantFreeburnEvent =
                        static_cast<const NetIO::NetworkOutInstantFreeburnEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpInstantFreeburnEvent != 0, "lpInstantFreeburnEvent", CGS_ARTIST_FILE, 1053);
                    lInstantFreeburnEvent.mbIsDoingInstantFreeburn = lpInstantFreeburnEvent->mbIsDoingInstantFreeburn;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lInstantFreeburnEvent);
                    break;
                }

                case NetIO::NetworkOutTargetScoreEvent::KI_EVENT_TYPE:  // 53
                {
                    GsIO::TargetEventScoreEvent lTargetEventScore;
                    const NetIO::NetworkOutTargetScoreEvent* lpTargetScoreEvent =
                        static_cast<const NetIO::NetworkOutTargetScoreEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpTargetScoreEvent != 0, "lpTargetScoreEvent", CGS_ARTIST_FILE, 1068);
                    lTargetEventScore.mHead = reinterpret_cast<const GsIO::TargetEventScore::OpaqueHead&>(lpTargetScoreEvent->mPlayerID);
                    lTargetEventScore.mEventId = lpTargetScoreEvent->mScoreboardSlot;
                    lTargetEventScore.miScore = lpTargetScoreEvent->miValue;
                    lTargetEventScore.mbRemove = lpTargetScoreEvent->mbRemove;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lTargetEventScore);
                    break;
                }

                case NetIO::NetworkOutDldChallengeableEvent::KI_EVENT_TYPE:  // 54
                {
                    GsIO::DldScoreboardEvent lDldScoreboardEvent;
                    const NetIO::NetworkOutDldChallengeableEvent* lpDldChallengeableEvent =
                        static_cast<const NetIO::NetworkOutDldChallengeableEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpDldChallengeableEvent != 0, "lpDldChallengeableEvent", CGS_ARTIST_FILE, 1088);
                    lDldScoreboardEvent.mEventId = lpDldChallengeableEvent->mID;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lDldScoreboardEvent);
                    break;
                }

                case NetIO::NetworkOutUploadedModeScoresEvent::KI_EVENT_TYPE:  // 74
                {
                    GsIO::UploadedModeScoresEvent lUploadedModeScoresEvent;
                    const NetIO::NetworkOutUploadedModeScoresEvent* lpUploadedModeScoresEvent =
                        static_cast<const NetIO::NetworkOutUploadedModeScoresEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpUploadedModeScoresEvent != 0, "lpUploadedModeScoresEvent", CGS_ARTIST_FILE, 1105);
                    lUploadedModeScoresEvent.maEventIds = lpUploadedModeScoresEvent->maUploadedModeScores;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lUploadedModeScoresEvent);
                    break;
                }

                case NetIO::NetworkOutStuntMultiplierEvent::KI_EVENT_TYPE:  // 34
                {
                    GsIO::StuntMultiplierEvent lStuntMultiplierEvent;
                    const NetIO::NetworkOutStuntMultiplierEvent* lpStuntMultiplierEvent =
                        static_cast<const NetIO::NetworkOutStuntMultiplierEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpStuntMultiplierEvent != 0, "lpStuntMultiplierEvent", CGS_ARTIST_FILE, 1122);
                    lStuntMultiplierEvent.mNetworkPlayerID = lpStuntMultiplierEvent->mNetworkPlayerID;
                    lStuntMultiplierEvent.miStuntMultiplier = lpStuntMultiplierEvent->miStuntMultiplier;
                    lStuntMultiplierEvent.mi64MultiplierData = lpStuntMultiplierEvent->mi64MultiplierData;
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lStuntMultiplierEvent);
                    break;
                }

                case NetIO::NetworkOutTeamSelectionEvent::KI_EVENT_TYPE:  // 21
                {
                    GsIO::TeamSelectionEvent lTeamSelectionEvent;
                    const NetIO::NetworkOutTeamSelectionEvent* lpTeamSelectionEvent =
                        static_cast<const NetIO::NetworkOutTeamSelectionEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpTeamSelectionEvent != 0, "lpTeamSelectionEvent", CGS_ARTIST_FILE, 1141);
                    CgsCore::MemCpy(lTeamSelectionEvent.maePlayerTeam, lpTeamSelectionEvent->maePlayerTeam, sizeof(lTeamSelectionEvent.maePlayerTeam));
                    lpGameStateInput->GetGameEventQueue()->AddGameEvent(lTeamSelectionEvent);
                    break;
                }

                default:
                    break;
            }

            liEventType = lpNetworkEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // =========================================================================
    // TranslateNetworkEventsToGuiEvents
    // Drain the network event queue and translate each GUI-bound network event into the matching GUI event.
    // =========================================================================
    void BrnGameModule::TranslateNetworkEventsToGuiEvents(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput, const OutputBuffer* lpNetworkOutput)
    {
        namespace NetIO = BrnNetwork::BrnNetworkModuleIO;

        const CgsModule::Event*  lpEvent;
        const NetworkEventQueue* lpNetworkEventQueue;
        s32                      liEventSize;
        s32                      liEventType;

        lpNetworkEventQueue = lpNetworkOutput->GetNetworkEventQueue();
        CGS_ASSERT_AT(lpNetworkEventQueue != 0, "lpNetworkEventQueue", CGS_ARTIST_FILE, 1182);

        liEventType = lpNetworkEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
                case NetIO::NetworkOutBuddyNotification::KI_EVENT_TYPE:  // 9
                {
                    BrnGui::GuiEventBuddyNotification lGuiBuddyNotificationEvent;
                    const NetIO::NetworkOutBuddyNotification* lpBuddyNotificationEvent =
                        static_cast<const NetIO::NetworkOutBuddyNotification*>(lpEvent);
                    lGuiBuddyNotificationEvent.mBuddyName = lpBuddyNotificationEvent->mBuddyName;
                    lGuiBuddyNotificationEvent.meBuddyNotification = static_cast<BrnNetwork::EBuddyNotification>(lpBuddyNotificationEvent->meBuddyNotification);
                    lGuiBuddyNotificationEvent.miNumBuddies = lpBuddyNotificationEvent->miNumBuddies;
                    mGuiModule.AddGuiEvent(lGuiBuddyNotificationEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutInviteFailed::KI_EVENT_TYPE:  // 8
                {
                    BrnGui::GuiEventInviteFailed lGuiInviteFailedEvent;
                    const NetIO::NetworkOutInviteFailed* lpInviteFailedEvent =
                        static_cast<const NetIO::NetworkOutInviteFailed*>(lpEvent);
                    lGuiInviteFailedEvent.meInviteFailedReason = lpInviteFailedEvent->meFailReason;
                    mGuiModule.AddGuiEvent(lGuiInviteFailedEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutPostEventScalps::KI_EVENT_TYPE:  // 22
                {
                    const NetIO::NetworkOutPostEventScalps* lpScalpsEvent =
                        static_cast<const NetIO::NetworkOutPostEventScalps*>(lpEvent);
                    BrnGui::GuiEventOnlinePostEventScalps lScalpEvent;
                    lScalpEvent.miNumScalpsWon = lpScalpsEvent->miNumScalpsWon;
                    CgsCore::MemCpy(lScalpEvent.maOnlineScalps, lpScalpsEvent->maOnlineScalps, sizeof(lScalpEvent.maOnlineScalps));
                    mGuiModule.AddGuiEvent(lScalpEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutBuddyListChanged::KI_EVENT_TYPE:  // 10
                {
                    BrnGui::GuiEventOnlineFriendListChanged lFriendsChanged;
                    mGuiModule.AddGuiEvent(lFriendsChanged, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutBuddyCount::KI_EVENT_TYPE:  // 1
                {
                    const NetIO::NetworkOutBuddyCount* lpNtWkBuddyCount =
                        static_cast<const NetIO::NetworkOutBuddyCount*>(lpEvent);
                    BrnGui::GuiEventOnlineNumFriendsCount lFriendsCount;
                    lFriendsCount.miFriendCount = lpNtWkBuddyCount->miBuddyCount;
                    mGuiModule.AddGuiEvent(lFriendsCount, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutBuddyInformation::KI_EVENT_TYPE:  // 2
                {
                    const NetIO::NetworkOutBuddyInformation* lpNtWkBuddyInfo =
                        static_cast<const NetIO::NetworkOutBuddyInformation*>(lpEvent);
                    BrnGui::GuiEventOnlineReceiveFriendInfo lIncomingFriendInfo;
                    lIncomingFriendInfo.miNumberOfBuddiesInEvent = lpNtWkBuddyInfo->miNumberOfBuddiesInEvent;
                    lIncomingFriendInfo.miIndexOfFirstBuddyInFullBuddyList = lpNtWkBuddyInfo->miIndexOfFirstBuddyInFullBuddyList;
                    lIncomingFriendInfo.mbConnected = lpNtWkBuddyInfo->mbConnected;
                    CgsCore::MemCpy(lIncomingFriendInfo.mBuddyInformation, lpNtWkBuddyInfo->mBuddyInformation, sizeof(lIncomingFriendInfo.mBuddyInformation));
                    mGuiModule.AddGuiEvent(lIncomingFriendInfo, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutGameParamsChanged::KI_EVENT_TYPE:  // 15
                {
                    const NetIO::NetworkOutGameParamsChanged* lpParamsChangedEvent =
                        static_cast<const NetIO::NetworkOutGameParamsChanged*>(lpEvent);
                    CGS_ASSERT_AT(lpParamsChangedEvent != 0, "lpParamsChangedEvent", CGS_ARTIST_FILE, 1275);
                    BrnGui::GuiEventNetworkGameParams lGameParamsChangedEvent;
                    lGameParamsChangedEvent.mbInfiniteBoost = lpParamsChangedEvent->mbInfiniteBoost;
                    lGameParamsChangedEvent.miVehicleClass = lpParamsChangedEvent->miVehicleClass;
                    lGameParamsChangedEvent.mbRanked = lpParamsChangedEvent->mbRanked;
                    lGameParamsChangedEvent.meSecurity = lpParamsChangedEvent->meSecurity;
                    lGameParamsChangedEvent.meGameMode = lpParamsChangedEvent->meGameMode;
                    lGameParamsChangedEvent.mePreviousGameMode = lpParamsChangedEvent->mePreviousGameMode;
                    lGameParamsChangedEvent.miNumRounds = lpParamsChangedEvent->miNumRounds;
                    lGameParamsChangedEvent.mbTrafficOn = lpParamsChangedEvent->mbTrafficOn;
                    lGameParamsChangedEvent.meBoostType = lpParamsChangedEvent->meBoostType;
                    lGameParamsChangedEvent.miNumRunnerCrashes = lpParamsChangedEvent->miNumRunnerCrashes;
                    lGameParamsChangedEvent.mbTrafficCheckingOn = lpParamsChangedEvent->mbTrafficCheckingOn;
                    lGameParamsChangedEvent.meVehicleChoice = lpParamsChangedEvent->meVehicleChoice;
                    lGameParamsChangedEvent.miTimeLimit = lpParamsChangedEvent->miTimeLimit;
                    CgsCore::MemCpy(lGameParamsChangedEvent.maEvents, lpParamsChangedEvent->maEvents, sizeof(lGameParamsChangedEvent.maEvents));
                    mGuiModule.AddGuiEvent(lGameParamsChangedEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutPlayerLeftGame::KI_EVENT_TYPE:  // 24
                {
                    BrnGui::GuiEventNetworkLeftGame lEvent;
                    const NetIO::NetworkOutPlayerLeftGame* lpPlayerLeftGameEvent =
                        static_cast<const NetIO::NetworkOutPlayerLeftGame*>(lpEvent);
                    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 1303);
                    lEvent.meLeftGameReason = lpPlayerLeftGameEvent->meLeftGameReason;
                    lEvent.meKickReason = lpPlayerLeftGameEvent->meKickReason;
                    mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutPostGameProcessingFinished::KI_EVENT_TYPE:  // 25
                {
                    BrnGui::GuiEventNetworkPostGameProcessingFinished lEvent;
                    const NetIO::NetworkOutPostGameProcessingFinished* lpPostGameProcessingFinished =
                        static_cast<const NetIO::NetworkOutPostGameProcessingFinished*>(lpEvent);
                    CGS_ASSERT_AT(lpPostGameProcessingFinished != 0, "lpPostGameProcessingFinished", CGS_ARTIST_FILE, 1317);
                    lEvent.mbIsStillInGame = lpPostGameProcessingFinished->mbIsStillInGame;
                    mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutLaunchEvent::KI_EVENT_TYPE:  // 26
                {
                    const NetIO::NetworkOutLaunchEvent* lpLaunchEvent =
                        static_cast<const NetIO::NetworkOutLaunchEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpLaunchEvent != 0, "lpLaunchEvent", CGS_ARTIST_FILE, 1332);
                    CgsGui::GuiEventNetworkLaunching lEvent;
                    lEvent.miGameModeType = lpLaunchEvent->meGameModeType;
                    lEvent.mHostPlayerID = lpLaunchEvent->mHostPlayerID;
                    mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutLaunchedEvent::KI_EVENT_TYPE:  // 27
                {
                    BrnGui::GuiOverlayWaitFinishRequest lLaunchGameOverlayFinished;
                    lLaunchGameOverlayFinished.Construct("CNOnlLchGame");
                    mGuiModule.AddGuiEvent(lLaunchGameOverlayFinished, lpGuiInput);

                    lLaunchGameOverlayFinished.Construct("CNOnlLchGmH");
                    mGuiModule.AddGuiEvent(lLaunchGameOverlayFinished, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutShowSignInGui::KI_EVENT_TYPE:  // 28
                {
                    BrnGui::GuiEventNetworkShowSignInGui lShowSignInGui;
                    mGuiModule.AddGuiEvent(lShowSignInGui, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutScoreboardHeadingList::KI_EVENT_TYPE:  // 52
                {
                    const NetIO::NetworkOutScoreboardHeadingList* lpScoreboardHeadingEvent =
                        static_cast<const NetIO::NetworkOutScoreboardHeadingList*>(lpEvent);
                    switch (lpScoreboardHeadingEvent->GetHeadingType())
                    {
                        case NetIO::E_HEADING_CATEGORY:
                        {
                            BrnGui::GuiEventScoreboardResponseCategoryEvent lCategoryEvent;
                            lCategoryEvent.miNumberOfCategories = lpScoreboardHeadingEvent->GetNumberOfHeadings();
                            CGS_ASSERT_AT(lCategoryEvent.miNumberOfCategories <= BrnGui::GuiEventScoreboardResponseCategoryEvent::KI_MAX_CATEGORIES,
                                          "lCategoryEvent.miNumberOfCategories <= BrnGui::GuiEventScoreboardResponseCategoryEvent::KI_MAX_CATEGORIES",
                                          CGS_ARTIST_FILE, 1379);
                            for (s8 liCounter = 0; liCounter < lCategoryEvent.miNumberOfCategories; ++liCounter)
                            {
                                CgsCore::StrnCpy(lCategoryEvent.maacCategories[liCounter], lpScoreboardHeadingEvent->GetHeading(liCounter),
                                                 sizeof(lCategoryEvent.maacCategories[liCounter]));
                            }
                            mGuiModule.AddGuiEvent(lCategoryEvent, lpGuiInput);
                            break;
                        }

                        case NetIO::E_HEADING_INDEX:
                        {
                            BrnGui::GuiEventScoreboardResponseIndexEvent lIndexEvent;
                            lIndexEvent.miNumberOfIndexes = lpScoreboardHeadingEvent->GetNumberOfHeadings();
                            CGS_ASSERT_AT(lIndexEvent.miNumberOfIndexes <= BrnGui::GuiEventScoreboardResponseIndexEvent::KI_MAX_INDEXES,
                                          "lIndexEvent.miNumberOfIndexes <= BrnGui::GuiEventScoreboardResponseIndexEvent::KI_MAX_INDEXES",
                                          CGS_ARTIST_FILE, 1396);
                            for (s8 liCounter = 0; liCounter < lIndexEvent.miNumberOfIndexes; ++liCounter)
                            {
                                CgsCore::StrnCpy(lIndexEvent.maacIndexes[liCounter], lpScoreboardHeadingEvent->GetHeading(liCounter),
                                                 sizeof(lIndexEvent.maacIndexes[liCounter]));
                            }
                            mGuiModule.AddGuiEvent(lIndexEvent, lpGuiInput);
                            break;
                        }

                        case NetIO::E_HEADING_VARIATION:
                        {
                            BrnGui::GuiEventScoreboardResponseVariationEvent lVariationEvent;
                            lVariationEvent.miNumberOfVariations = lpScoreboardHeadingEvent->GetNumberOfHeadings();
                            CGS_ASSERT_AT(lVariationEvent.miNumberOfVariations <= BrnGui::GuiEventScoreboardResponseVariationEvent::KI_MAX_VARIATIONS,
                                          "lVariationEvent.miNumberOfVariations <= BrnGui::GuiEventScoreboardResponseVariationEvent::KI_MAX_VARIATIONS",
                                          CGS_ARTIST_FILE, 1413);
                            for (s8 liCounter = 0; liCounter < lVariationEvent.miNumberOfVariations; ++liCounter)
                            {
                                CgsCore::StrnCpy(lVariationEvent.maacVariations[liCounter], lpScoreboardHeadingEvent->GetHeading(liCounter),
                                                 sizeof(lVariationEvent.maacVariations[liCounter]));
                            }
                            lVariationEvent.mbPerRoadLeaderboard = lpScoreboardHeadingEvent->IsPerRoad();
                            lVariationEvent.mb803 = lpScoreboardHeadingEvent->mb807;
                            mGuiModule.AddGuiEvent(lVariationEvent, lpGuiInput);
                            break;
                        }

                        default:
                            CGS_FAIL_STREAM_AT("Invalid heading type : " << lpScoreboardHeadingEvent->GetHeadingType() << "\n",
                                               CGS_ARTIST_FILE, 1428);
                            break;
                    }
                    break;
                }

                case NetIO::NetworkOutScoreboardEvent::KI_EVENT_TYPE:  // 51
                {
                    BrnGui::GuiEventScoreboardResponseTableEvent lScoreboardReceivedEvent;
                    const NetIO::NetworkOutScoreboardEvent* lpScoreboardChangedEvent =
                        static_cast<const NetIO::NetworkOutScoreboardEvent*>(lpEvent);
                    CgsCore::MemCpy(&lScoreboardReceivedEvent.mScoreboard, lpScoreboardChangedEvent->GetScoreboard(), sizeof(lScoreboardReceivedEvent.mScoreboard));
                    mGuiModule.AddGuiEvent(lScoreboardReceivedEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutLiveRevengeProfileData::KI_EVENT_TYPE:  // 29
                {
                    BrnGui::GuiEventLiveRevengeProfileData lLiveRevengeProfileEvent;
                    const NetIO::NetworkOutLiveRevengeProfileData* lpLiveRevengeProfileEvent =
                        static_cast<const NetIO::NetworkOutLiveRevengeProfileData*>(lpEvent);
                    lLiveRevengeProfileEvent.mpLiveRevengeProfile = lpLiveRevengeProfileEvent->mpLiveRevengeProfile;
                    mGuiModule.AddGuiEvent(lLiveRevengeProfileEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutShowLoadingScreen::KI_EVENT_TYPE:  // 30
                {
                    BrnGui::GuiEventNetworkShowLoadingScreen lShowOnlineloadingScreenEvent;
                    mGuiModule.AddGuiEvent(lShowOnlineloadingScreenEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutEventTimeRemaining::KI_EVENT_TYPE:  // 31
                {
                    const NetIO::NetworkOutEventTimeRemaining* lpTimeRemainingEvent =
                        static_cast<const NetIO::NetworkOutEventTimeRemaining*>(lpEvent);
                    BrnGui::GuiEventOnlineTimeout lTimeoutEvent;
                    lTimeoutEvent.mfTimeLeft = lpTimeRemainingEvent->mTimeRemaining.GetFloatVal();
                    mGuiModule.AddGuiEvent(lTimeoutEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutAutosaveProfile::KI_EVENT_TYPE:  // 32
                {
                    BrnGui::GuiAutosaveRequestEvent lAutosaveRequestEvent;
                    mGuiModule.AddGuiEvent(lAutosaveRequestEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutInviteSent::KI_EVENT_TYPE:  // 11
                {
                    BrnGui::GuiFriendListWaitEndEvent lInviteSentEvent;
                    mGuiModule.AddGuiEvent(lInviteSentEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutAccountUpdateComplete::KI_EVENT_TYPE:  // 71
                {
                    BrnGui::GuiEventOnlineAccountUpdateComplete lAccountUpdateComplete;
                    mGuiModule.AddGuiEvent(lAccountUpdateComplete, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutInstantFreeburnComplete::KI_EVENT_TYPE:  // 13
                {
                    const NetIO::NetworkOutInstantFreeburnComplete* lpFreeburnComplete =
                        static_cast<const NetIO::NetworkOutInstantFreeburnComplete*>(lpEvent);
                    CGS_ASSERT_AT(lpFreeburnComplete != 0, "lpFreeburnComplete", CGS_ARTIST_FILE, 1506);
                    if (!lpFreeburnComplete->mbSuccess)
                    {
                        BrnGui::GuiEventInstantFreeburnSearchFailed lSearchFailedEvent;
                        mGuiModule.AddGuiEvent(lSearchFailedEvent, lpGuiInput);
                    }

                    BrnGui::GuiFriendListWaitEndEvent lFriendListWaitEndEvent;
                    mGuiModule.AddGuiEvent(lFriendListWaitEndEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutAccountSettings::KI_EVENT_TYPE:  // 70
                {
                    BrnGui::GuiEventOnlineAccountSettings lAccountSettings;
                    const NetIO::NetworkOutAccountSettings* lpAccountSettings =
                        static_cast<const NetIO::NetworkOutAccountSettings*>(lpEvent);
                    CGS_ASSERT_AT(lpAccountSettings != 0, "lpAccountSettings", CGS_ARTIST_FILE, 1526);
                    lAccountSettings.mbAgreeToShareInfoEA = lpAccountSettings->mbAgreeToShareInfoEA;
                    lAccountSettings.mbAgreeToShareInfoPartners = lpAccountSettings->mbAgreeToShareInfoPartners;
                    lAccountSettings.mbTelemetryEnable = lpAccountSettings->mbTelemetryEnable;
                    mGuiModule.AddGuiEvent(lAccountSettings, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutCamPicCompressedEvent::KI_EVENT_TYPE:  // 72
                {
                    BrnGui::GuiEventCamPicCompressed lCamPicCompressedEvent;
                    const NetIO::NetworkOutCamPicCompressedEvent* lpCamPicCompressedEvent =
                        static_cast<const NetIO::NetworkOutCamPicCompressedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpCamPicCompressedEvent != 0, "lpCamPicCompressedEvent", CGS_ARTIST_FILE, 1543);
                    lCamPicCompressedEvent.meCompressedFormat = lpCamPicCompressedEvent->meCompressedFormat;
                    lCamPicCompressedEvent.miCompressedPixelSize = lpCamPicCompressedEvent->miCompressedPixelSize;
                    lCamPicCompressedEvent.mpcCompressedPixels = lpCamPicCompressedEvent->mpcCompressedPixels;
                    mGuiModule.AddGuiEvent(lCamPicCompressedEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutPlayerRemovedEvent::KI_EVENT_TYPE:  // 17
                {
                    BrnGui::GuiEventNetworkPlayerLeftLobby lPlayerLeftLobbyEvent;
                    const NetIO::NetworkOutPlayerRemovedEvent* lpPlayerRemovedEvent =
                        static_cast<const NetIO::NetworkOutPlayerRemovedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpPlayerRemovedEvent != 0, "lpPlayerRemovedEvent", CGS_ARTIST_FILE, 1561);
                    if (!lpPlayerRemovedEvent->IsLocalPlayerLeavingGame())
                    {
                        lPlayerLeftLobbyEvent.mNetworkPlayerID = lpPlayerRemovedEvent->GetNetworkPlayerID();
                        lPlayerLeftLobbyEvent.mbIsLocalPlayerInGame = lpPlayerRemovedEvent->IsLocalPlayerInGame();
                        lPlayerLeftLobbyEvent.mPlayerName = *lpPlayerRemovedEvent->GetPlayerName();
                        mGuiModule.AddGuiEvent(lPlayerLeftLobbyEvent, lpGuiInput);
                    }
                    break;
                }

                case NetIO::NetworkOutCapturingTheirImageEvent::KI_EVENT_TYPE:  // 56
                {
                    BrnGui::GuiMugshotControlEvent lMugshotEvent;
                    const NetIO::NetworkOutCapturingTheirImageEvent* lpCapturingImageEvent =
                        static_cast<const NetIO::NetworkOutCapturingTheirImageEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpCapturingImageEvent != 0, "lpCapturingImageEvent", CGS_ARTIST_FILE, 1582);
                    lMugshotEvent.meResponse = BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE;
                    lMugshotEvent.meImageType = lpCapturingImageEvent->meImageType;
                    lMugshotEvent.mbLocalAggressor = true;
                    lMugshotEvent.mRoadId = lpCapturingImageEvent->mRoadId;
                    lMugshotEvent.meOpponentARCI = lpCapturingImageEvent->meVictimARCI;

                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "MUGSHOT EVENT : BRIDGE NETWORK TO X (1)\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "IMAGE TYPE : " << lMugshotEvent.meImageType << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "LOCAL AGG  : " << lMugshotEvent.mbLocalAggressor << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "AGG ARCI   : " << lMugshotEvent.meOpponentARCI << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "RESPONSE   : " << lMugshotEvent.meResponse << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "ROAD?      : " << lMugshotEvent.mRoadId << "\n";
                    }

                    mGuiModule.AddGuiEvent(lMugshotEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutAbortImageCaptureEvent::KI_EVENT_TYPE:  // 59
                {
                    BrnGui::GuiMugshotControlEvent lMugshotEvent;
                    const NetIO::NetworkOutAbortImageCaptureEvent* lpAbortCaptureEvent =
                        static_cast<const NetIO::NetworkOutAbortImageCaptureEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 1610);
                    if (lpAbortCaptureEvent->mbCapture)
                    {
                        lMugshotEvent.meResponse = BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT;
                    }
                    else
                    {
                        lMugshotEvent.meResponse = BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT;
                    }
                    lMugshotEvent.meImageType = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_MUGSHOT;
                    lMugshotEvent.mbLocalAggressor = false;
                    lMugshotEvent.mRoadId = 0;
                    lMugshotEvent.meOpponentARCI = E_ACTIVE_RACE_CAR_INDEX_INVALID;

                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "MUGSHOT EVENT : BRIDGE NETWORK TO X (2)\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "IMAGE TYPE : " << lMugshotEvent.meImageType << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "LOCAL AGG  : " << lMugshotEvent.mbLocalAggressor << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "AGG ARCI   : " << lMugshotEvent.meOpponentARCI << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "RESPONSE   : " << lMugshotEvent.meResponse << "\n";
                    }
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "ROAD?      : " << lMugshotEvent.mRoadId << "\n";
                    }

                    mGuiModule.AddGuiEvent(lMugshotEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutActiveFburnChallengeEvent::KI_EVENT_TYPE:  // 66
                {
                    const NetIO::NetworkOutActiveFburnChallengeEvent* lpActiveFreeburnChallengeEvent =
                        static_cast<const NetIO::NetworkOutActiveFburnChallengeEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpActiveFreeburnChallengeEvent != 0, "lpActiveFreeburnChallengeEvent", CGS_ARTIST_FILE, 1643);
                    BrnGui::GuiChallengeNotActiveStartEvent lAlreadyActiveEvent;
                    lAlreadyActiveEvent.mChallengeID = lpActiveFreeburnChallengeEvent->mChallengeID;
                    lAlreadyActiveEvent.miNumPlayersInChallenge = lpActiveFreeburnChallengeEvent->miNumPlayersInChallenge;
                    CgsCore::MemCpy(lAlreadyActiveEvent.maePlayersInChallengeARCI, lpActiveFreeburnChallengeEvent->maePlayersInChallengeARCI,
                                    sizeof(lAlreadyActiveEvent.maePlayersInChallengeARCI));
                    mGuiModule.AddGuiEvent(lAlreadyActiveEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutPlayerCarSelectStatus::KI_EVENT_TYPE:  // 48
                {
                    BrnGui::GuiOnlineCarStatusEvent lCarSelectStatusEvent;
                    const NetIO::NetworkOutPlayerCarSelectStatus* lpPlayerCarSelectStatus =
                        static_cast<const NetIO::NetworkOutPlayerCarSelectStatus*>(lpEvent);
                    CGS_ASSERT_AT(lpPlayerCarSelectStatus != 0, "lpPlayerCarSelectStatus", CGS_ARTIST_FILE, 1664);
                    lCarSelectStatusEvent.meActiveRaceCarIndex = lpPlayerCarSelectStatus->meActiveRaceCarIndex;
                    lCarSelectStatusEvent.mbInCarSelect = lpPlayerCarSelectStatus->mbInCarSelect;
                    mGuiModule.AddGuiEvent(lCarSelectStatusEvent, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutStartingGameDueToPlayerJoin::KI_EVENT_TYPE:  // 42
                {
                    BrnGui::GuiOnlineStartGameDueToPlayerJoinEvent lStartGameDueToPlayerJoin;
                    mGuiModule.AddGuiEvent(lStartGameDueToPlayerJoin, lpGuiInput);
                    break;
                }

                case NetIO::NetworkOutNoPhotoBoothGamerPic::KI_EVENT_TYPE:  // 73
                {
                    BrnGui::GuiEventNoPhotoBoothGamerPic lNoPhotoBoothGamerPicEvent;
                    mGuiModule.AddGuiEvent(lNoPhotoBoothGamerPicEvent, lpGuiInput);
                    break;
                }

                default:
                    break;
            }

            liEventType = lpNetworkEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // =========================================================================
    // BridgeNetworkToGui
    // Top-level per-frame network->GUI bridge: run both translators, bulk-append the network
    // GUI event queue into the GUI input queue, then synthesise the three player-snapshot GUI
    // events (player-list / player-status / lobby-player-list). Called by DoUpdate_GUI /
    // LoadingScriptedState::Update.
    // =========================================================================
    void BrnGameModule::BridgeNetworkToGui(CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
                                           const OutputBuffer* lpNetworkOutput)
    {
        s32 liIndex;
        s32 liNumPlayers;
        const NetworkToGuiInterface*       lpNetworkToGuiInterface = lpNetworkOutput->GetNetworkToGuiInterface();
        const InGamePlayerStatusInterface* lpPlayerStatusInterface = lpNetworkOutput->GetInGamePlayerStatusInterface();

        CGS_ASSERT_AT(lpNetworkOutput->GetInGamePlayerStatusInterface() != 0,
                   "lpNetworkOutput->GetInGamePlayerStatusInterface()", CGS_ARTIST_FILE, 59);
        CGS_ASSERT_AT(lpNetworkToGuiInterface != 0, "lpNetworkToGuiInterface", CGS_ARTIST_FILE, 60);
        CGS_ASSERT_AT(lpNetworkOutput->GetGuiEventQueue() != 0, "lpNetworkOutput->GetGuiEventQueue()", CGS_ARTIST_FILE, 61);

        TranslateNetworkInterfaceToGuiEvents(lpGuiInput, lpNetworkToGuiInterface);
        TranslateNetworkEventsToGuiEvents(lpGuiInput, lpNetworkOutput);

        // Bulk-append the network output's GUI event queue into the GUI input buffer's queue.
        lpGuiInput->GetGuiEvents()->AppendGuiQueue(*lpNetworkOutput->GetGuiEventQueue());

        // Read once; the debug roster below replaces it for all three snapshots.
        liNumPlayers = lpPlayerStatusInterface->GetNumPlayers();

        if (BrnGui::GuiEventNetworkPlayerList::msbWorstCaseHudActive)
        {
            BrnGui::GuiEventNetworkPlayerList lGuiNetworkPlayerListEvent;
            liNumPlayers = 8;
            CgsNetwork::PlayerName lPlayerName;
            lPlayerName.Construct("Mole4Avril");
            for (liIndex = 0; liIndex < 8; ++liIndex)
            {
                lGuiNetworkPlayerListEvent.maPlayerNameInfo[liIndex].mPlayerName = lPlayerName;
                lGuiNetworkPlayerListEvent.maPlayerNameInfo[liIndex].mNetworkPlayerID = liIndex;
            }
            lGuiNetworkPlayerListEvent.miNumPlayers = 8;
            lGuiNetworkPlayerListEvent.miTotalNumberPlayers = 8;
            mGuiModule.AddGuiEvent(lGuiNetworkPlayerListEvent, lpGuiInput);
        }
        else if (!lpNetworkOutput->IsPlaying() && lpNetworkOutput->IsConnected())
        {
            BrnGui::GuiEventNetworkPlayerList lGuiNetworkPlayerListEvent;
            for (liIndex = 0; liIndex < liNumPlayers; ++liIndex)
            {
                const InGamePlayerStatusData* lpPlayerStatusData = lpPlayerStatusInterface->GetPlayerStatusData(liIndex);
                lGuiNetworkPlayerListEvent.maPlayerNameInfo[liIndex].mPlayerName = lpPlayerStatusData->mPlayerName;
                lGuiNetworkPlayerListEvent.maPlayerNameInfo[liIndex].mNetworkPlayerID = lpPlayerStatusData->mNetworkPlayerID;
            }
            for (; liIndex < 8; ++liIndex)
            {
                lGuiNetworkPlayerListEvent.maPlayerNameInfo[liIndex].mNetworkPlayerID = -1;
            }
            lGuiNetworkPlayerListEvent.miNumPlayers = liNumPlayers;
            lGuiNetworkPlayerListEvent.miTotalNumberPlayers = lpPlayerStatusInterface->GetTotalNumberPlayers();
            mGuiModule.AddGuiEvent(lGuiNetworkPlayerListEvent, lpGuiInput);
        }

        BrnGui::GuiEventNetworkPlayerStatus lGuiPlayerStatusEvent;
        lGuiPlayerStatusEvent.Clear();

        if (BrnGui::GuiEventNetworkPlayerStatus::msbWorstCaseHudActive)
        {
            CgsNetwork::PlayerName lPlayerName;
            lPlayerName.Construct("Mole4Avril");
            for (liIndex = 0; liIndex < liNumPlayers; ++liIndex)
            {
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meActiveRaceCarIndex = static_cast<BrnNetwork::EActiveRaceCarIndex>(liIndex);
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mPlayerName = lPlayerName;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mNetworkPlayerID = liIndex;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meVOIPStatus = BrnGui::GuiEventNetworkPlayerStatus::msbStatusSwitch;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meCameraStatus = static_cast<BrnNetwork::ECameraStatus>(BrnGui::GuiEventNetworkPlayerStatus::msbStatusSwitch);
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meDistrict = 8;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mMarkedManPlayerID = -1;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meMarkedManActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbMarkedMan = false;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbIsHost = false;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbIsLocalPlayer = false;
                lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbIsInLocalGameWorld = true;
                if (liIndex == lpNetworkOutput->GetPlayerActiveRaceCarIndex())
                {
                    lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbIsHost = true;
                    lGuiPlayerStatusEvent.maPlayerInfo[liIndex].mbIsLocalPlayer = true;
                }
            }
        }
        else
        {
            for (liIndex = 0; liIndex < liNumPlayers; ++liIndex)
            {
                CgsCore::MemCpy(&lGuiPlayerStatusEvent.maPlayerInfo[liIndex], lpPlayerStatusInterface->GetPlayerStatusData(liIndex),
                                sizeof(InGamePlayerStatusData));
            }
        }

        for (; liIndex < 8; ++liIndex)
        {
            lGuiPlayerStatusEvent.maPlayerInfo[liIndex].meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        }

        CgsCore::StrnCpy(lGuiPlayerStatusEvent.macGameName, lpPlayerStatusInterface->GetGameName(),
                         sizeof(lGuiPlayerStatusEvent.macGameName));
        lGuiPlayerStatusEvent.mbLocalPlayerIsHost = lpPlayerStatusInterface->GetLocalPlayerIsHost();
        lGuiPlayerStatusEvent.miNumPlayers = liNumPlayers;
        mGuiModule.AddGuiEvent(lGuiPlayerStatusEvent, lpGuiInput);

        BrnGui::GuiEventNetworkLobbyPlayerList lGuiNetworkLobbyPlayerList;
        for (liIndex = 0; liIndex < liNumPlayers; ++liIndex)
        {
            CgsCore::MemCpy(&lGuiNetworkLobbyPlayerList.maPlayerLobbyInfo[liIndex],
                            lpNetworkOutput->GetOnlineLobbyPlayerStatusInterface()->GetPlayerLobbyData(liIndex),
                            sizeof(LobbyPlayerStatusData));
        }
        for (; liIndex < 8; ++liIndex)
        {
            lGuiNetworkLobbyPlayerList.maPlayerLobbyInfo[liIndex].Clear();
        }
        lGuiNetworkLobbyPlayerList.miNumberOfPlayers = liNumPlayers;
        mGuiModule.AddGuiEvent(lGuiNetworkLobbyPlayerList, lpGuiInput);
    }

    // DWARF GameBridgeNetworkToX.cpp:285. ARTIST holds no standalone copy: LoadNetworkModule @0x823EF590 expands it
    // (0x823EF64C..0x823EF65C) with the input write-locked and the network output read-locked.
    void BrnGameModule::BridgeNetworkToGameDataModule(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                                      const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput)
    {
        lpGDMInput->AppendRequestInterface(lpNetworkOutput->GetGameDataRequestInterface());
    }
}

#undef CGS_ARTIST_FILE
