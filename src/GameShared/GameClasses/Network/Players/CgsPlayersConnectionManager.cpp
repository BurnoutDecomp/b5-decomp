#include "CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Players\\CgsPlayersConnectionManager.cpp"

namespace CgsNetwork
{
// The console ctor only seeds the embedded members of the seven entries: the test-connection
// and connection-status message objects and the test timestamp (CgsSystem::Time's own ctor).
PlayersConnectionManager::PlayersConnectionManager()
{
}
}

// FOLDED FROM CgsPlayersConnectionManager_wN2_01.cpp
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                  // GetNextLocalPlayerID
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"        // GetConnAPIRef
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                            // CgsDev::Log::gpDebugPrint

#include "connapi.h"                                                             // ConnApiGetClientList

// CgsNetwork::PlayersConnectionManager -- the per-frame pump and the connection-state
// queries the lobby and launch flow poll.

namespace CgsNetwork
{

// ---- Update --------------------------------------------------------------------------
// While ConnAPI has a client list: sync the game id, reconcile the player list, advance the
// test-connection handshakes and broadcast our connection status.
void PlayersConnectionManager::Update(const CgsSystem::TimerStatus* lpTimerStatus,
                                      u16 lu16CurrentFrame)
{
    DirtySock::ConnApiRefT* lpConnApi = mpServerInterface->GetConnAPIRef();
    if (lpConnApi == 0)
    {
        return;
    }

    const DirtySock::ConnApiClientListT* lpClientList = ConnApiGetClientList(lpConnApi);
    if (lpClientList == 0)
    {
        return;
    }

    CheckAndUpdateGameID();
    UpdatePlayerList(lpClientList, lpTimerStatus, lu16CurrentFrame);
    CheckTestConnectionMessageStatus(lpTimerStatus, lu16CurrentFrame);
    SendConnectionStatusMessages(lu16CurrentFrame);
}

// ---- GetConnectionStatus -------------------------------------------------------------
// The handshake state of a remote player (never ask about ourselves).
EConnectionStatus PlayersConnectionManager::GetConnectionStatus(NetworkPlayerID lPlayerID) const
{
    NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
    mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);

    CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID, "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1574);
    CGS_ASSERT_AT(lPlayerID != lLocalPlayerID, "lPlayerID != lLocalPlayerID", CGS_ARTIST_FILE, 1575);

    const ConnectionDataEntry* lpEntry = GetEntry(lPlayerID);
    CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 1580);
    return lpEntry->mPlayerConnectionData.meConnectionStatus;
}

// ---- HavePlayersFailedToConnect ------------------------------------------------------
// True when either side of the (lPlayerID1, lPlayerID2) pair reports E_CONNECTION_FAILURE:
// our own entry for the other player when one of them is us, else what each player last
// told us about the other.
bool PlayersConnectionManager::HavePlayersFailedToConnect(NetworkPlayerID lPlayerID1,
                                                          NetworkPlayerID lPlayerID2) const
{
    // DWARF (CgsPlayersConnectionManager.cpp:730) declares one function-scope `i` that all four
    // searches share; the found entry is re-read through it after each loop.
    s32 i;

    CGS_ASSERT_AT(lPlayerID1 != K_INVALID_PLAYER_ID,
        "lPlayerID1 != K_INVALID_PLAYER_ID",
        CGS_ARTIST_FILE, 732 /* ARTIST 0x82884B4C */);
    CGS_ASSERT_AT(lPlayerID2 != K_INVALID_PLAYER_ID,
        "lPlayerID2 != K_INVALID_PLAYER_ID",
        CGS_ARTIST_FILE, 733 /* ARTIST 0x82884B70 */);

    NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
    mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);

    // Player 1's view of player 2.
    if (lPlayerID1 == lLocalPlayerID)
    {
        for (i = 0; i < KI_MAX_CONNECTION_ENTRIES; ++i)
        {
            if (maConnectionDataEntry[i].mPlayerConnectionData.mPlayerID == lPlayerID2)
            {
                if (maConnectionDataEntry[i].mPlayerConnectionData.meConnectionStatus == E_CONNECTION_FAILURE)
                {
                    return true;
                }
                break;
            }
        }
    }
    else
    {
        const ConnectionDataEntry* lpPlayer1Entry = GetEntry(lPlayerID1);
        CGS_ASSERT_AT(lpPlayer1Entry,
            "lpPlayer1Entry",
            CGS_ARTIST_FILE, 758 /* ARTIST 0x82884C0C */);
        for (i = 0; i < KI_CONNECTION_STATUS_PLAYER_COUNT; ++i)
        {
            if (lpPlayer1Entry->maLastFinaliseStateRecvd[i].mPlayerID == lPlayerID2)
            {
                if (lpPlayer1Entry->maLastFinaliseStateRecvd[i].meConnectionStatus == E_CONNECTION_FAILURE)
                {
                    return true;
                }
                break;
            }
        }
    }

    // Player 2's view of player 1.
    if (lPlayerID2 == lLocalPlayerID)
    {
        for (i = 0; i < KI_MAX_CONNECTION_ENTRIES; ++i)
        {
            if (maConnectionDataEntry[i].mPlayerConnectionData.mPlayerID == lPlayerID1)
            {
                if (maConnectionDataEntry[i].mPlayerConnectionData.meConnectionStatus == E_CONNECTION_FAILURE)
                {
                    return true;
                }
                break;
            }
        }
    }
    else
    {
        const ConnectionDataEntry* lpPlayer2Entry = GetEntry(lPlayerID2);
        CGS_ASSERT_AT(lpPlayer2Entry,
            "lpPlayer2Entry",
            CGS_ARTIST_FILE, 795 /* ARTIST 0x82884CD4 */);
        for (i = 0; i < KI_CONNECTION_STATUS_PLAYER_COUNT; ++i)
        {
            if (lpPlayer2Entry->maLastFinaliseStateRecvd[i].mPlayerID == lPlayerID1)
            {
                if (lpPlayer2Entry->maLastFinaliseStateRecvd[i].meConnectionStatus == E_CONNECTION_FAILURE)
                {
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

// ---- AreAllConnectionsSuccessful -----------------------------------------------------
// Every known player must be E_CONNECTION_SUCCESS from our side, and every known player's
// last reported state for every other known player must be E_CONNECTION_SUCCESS too. The
// first gap is logged and fails the check. (The console also looks up each id's NetworkPlayer
// in the inner loop, DWARF :973 lpNetPlayer; the result is never used but the XDK keeps the
// inlined registry scan, ARTIST 0x82874524.)
bool PlayersConnectionManager::AreAllConnectionsSuccessful() const
{
    // Locals as DWARF CgsPlayersConnectionManager.cpp:931-942 declares them.
    s32             liPlayer1;
    s32             liPlayersInGame = 0;
    NetworkPlayerID laPlayerID[KI_MAX_CONNECTION_ENTRIES];
    s32             laEntryIndex[KI_MAX_CONNECTION_ENTRIES];
    s32&            liNumPlayers = liPlayersInGame;

    for (liPlayer1 = 0; liPlayer1 < KI_MAX_CONNECTION_ENTRIES; ++liPlayer1)
    {
        const NetworkPlayerID lPlayerID = maConnectionDataEntry[liPlayer1].mPlayerConnectionData.mPlayerID;
        if (lPlayerID != K_INVALID_PLAYER_ID)
        {
            laPlayerID[liPlayersInGame]   = lPlayerID;
            laEntryIndex[liPlayersInGame] = liPlayer1;
            ++liPlayersInGame;

            if (maConnectionDataEntry[liPlayer1].mPlayerConnectionData.meConnectionStatus != E_CONNECTION_SUCCESS)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "PlayersConnectionManager::AreAllConnectionsSuccessful: We haven't connected to player "
                    << laPlayerID[liPlayersInGame - 1] << "\n";
                return false;
            }
        }
    }

    for (s32 liPlayerA = 0; liPlayerA < liNumPlayers; ++liPlayerA)
    {
        // DWARF :963 lpConnData1: the player's last-reported state table (the array decays to a pointer).
        const PlayerConnectionData* lpConnData1 = maConnectionDataEntry[laEntryIndex[liPlayerA]].maLastFinaliseStateRecvd;
        for (s32 liPlayerB = 0; liPlayerB < liNumPlayers; ++liPlayerB)
        {
            // DWARF CgsPlayersConnectionManager.cpp:973 lpNetPlayer: ARTIST inlines the registry scan
            // here (0x82874524..0x82874544); its result is never used.
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(laPlayerID[liPlayerB]);
            (void)lpNetPlayer;

            if (laPlayerID[liPlayerB] == maConnectionDataEntry[laEntryIndex[liPlayerA]].mPlayerConnectionData.mPlayerID)
            {
                continue;
            }

            s32 liIndex = 0;
            for (; liIndex < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liIndex)
            {
                if (lpConnData1[liIndex].mPlayerID == laPlayerID[liPlayerB])
                {
                    if (lpConnData1[liIndex].meConnectionStatus != E_CONNECTION_SUCCESS)
                    {
                        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                            << "PlayersConnectionManager::AreAllConnectionsSuccessful: "
                            << laPlayerID[liPlayerA] << " hasn't connected to player "
                            << laPlayerID[liPlayerB] << "\n";
                        return false;
                    }
                    break;
                }
            }

            if (liIndex == KI_CONNECTION_STATUS_PLAYER_COUNT)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "PlayersConnectionManager::AreAllConnectionsSuccessful: Couldn't find connection entry for "
                    << laPlayerID[liPlayerB] << " in player " << laPlayerID[liPlayerA]
                    << "'s connection list\n";
                return false;
            }
        }
    }

    return true;
}

}

// FOLDED FROM CgsPlayersConnectionManager_wN2_02.cpp
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                  // GetPlayerByID / AddPlayer / RemovePlayer
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                  // RegisterMessageType / UnRegisterMessageType
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"        // GetGameComponent
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"              // TimerStatus::GetTime
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// CgsNetwork::PlayersConnectionManager -- the connection-entry bookkeeping (add / remove a
// peer, register its two message types), the test-connection handshake, the connection
// status broadcast and the message callbacks the network players invoke.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\Players\\CgsPlayersConnectionManager.cpp".

namespace CgsNetwork
{

// How long a peer may take to acknowledge our test-connection message before the connection
// is declared failed.
const CgsSystem::Time K_TEST_PACKET_TIMEOUT_SECONDS(30.0f);

// The two shared message types this manager registers with every remote network player.
static const s32 KI_E_MESSAGE_TYPE_TEST_CONNECTION   = 4;
static const s32 KI_E_MESSAGE_TYPE_CONNECTION_STATUS = 5;

// ---- CheckAndUpdateGameID ------------------------------------------------------------
// Push the lobby game id (0 when we are not in a game) into the player registry when it
// has changed.
void PlayersConnectionManager::CheckAndUpdateGameID()
{
    ServerInterfaceGames* lpGames =
        static_cast<ServerInterfaceGames*>(mpServerInterface->GetGameComponent());

    u8 lu8GameID = static_cast<u8>(lpGames->GetGameID());
    if (lu8GameID == KU8_INVALID_GAME_ID)
    {
        lu8GameID = 0;
    }

    if (lu8GameID != mpPlayerManager->GetGameID())
    {
        mpPlayerManager->SetGameID(lu8GameID);
    }
}

// ---- AddPlayer -----------------------------------------------------------------------
// A remote player takes the first free connection entry, which is reset for a fresh
// handshake before the registry adds the player and its message types are registered. A
// local player only goes into the registry (no entry, null result).
PlayersConnectionManager::ConnectionDataEntry*
PlayersConnectionManager::AddPlayer(const CgsSystem::TimerStatus* lpTimerStatus,
                                    const char* lpcName, NetworkPlayerID lPlayerID,
                                    s32 liConnectionIndex, bool lbLocal)
{
    ConnectionDataEntry* lpEntry = 0;

    if (!lbLocal)
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_CONNECTION_ENTRIES; ++liIndex)
        {
            if (maConnectionDataEntry[liIndex].mPlayerConnectionData.mPlayerID == K_INVALID_PLAYER_ID)
            {
                lpEntry = &maConnectionDataEntry[liIndex];
                break;
            }
        }
        // ARTIST's own copy of AddPlayer (0x82890718, called from UpdatePlayerList 0x82895DEC / 0x82895EFC) loads
        // line 1048 for this assert (li r5,0x418 at 0x82890794); 1115 belongs to RemovePlayer's.
        CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 1048);

        lpEntry->mPlayerConnectionData.mPlayerID          = lPlayerID;
        lpEntry->mPlayerConnectionData.meConnectionStatus = E_NOT_STARTED;
        for (s32 liIndex = 0; liIndex < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liIndex)
        {
            lpEntry->maLastFinaliseStateRecvd[liIndex].mPlayerID          = K_INVALID_PLAYER_ID;
            lpEntry->maLastFinaliseStateRecvd[liIndex].meConnectionStatus = E_NOT_STARTED;
            lpEntry->maLastFinaliseStateSent[liIndex].mPlayerID           = K_INVALID_PLAYER_ID;
            lpEntry->maLastFinaliseStateSent[liIndex].meConnectionStatus  = E_NOT_STARTED;
        }

        lpEntry->mConnectionData.Clear();
        lpEntry->mTestConnectionMessageSend.Construct();
        lpEntry->mTimeTestConnectionSent            = lpTimerStatus->GetTime();
        lpEntry->mbHaveReceivedTestPacketFromPlayer = false;
        lpEntry->mbTestConnectionPacketDelivered    = false;
        lpEntry->mbTestConnectionPacketNacked       = false;
        lpEntry->mConnectionStatusMessageSend.Construct();
    }

    mpPlayerManager->AddPlayer(lpTimerStatus, lpcName, lPlayerID, liConnectionIndex,
                               CgsSystem::E_FRAMERATE_UNKNOWN, lbLocal);

    if (!lbLocal)
    {
        RegisterMessageTypes(lpEntry);
    }

    return lpEntry;
}

// ---- RemovePlayer --------------------------------------------------------------------
// Removing ourselves only drops the registry player and forgets our address; a remote
// player also loses its message types and frees its connection entry.
void PlayersConnectionManager::RemovePlayer(NetworkPlayerID lPlayerID)
{
    NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
    mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);

    if (lPlayerID == lLocalPlayerID)
    {
        mpPlayerManager->RemovePlayer(lPlayerID);
        muLocalPlayerIPAddress = 0;
    }
    else
    {
        ConnectionDataEntry* lpEntry = GetEntry(lPlayerID);
        CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 1115);

        UnRegisterMessageTypes(lpEntry);
        mpPlayerManager->RemovePlayer(lPlayerID);
        lpEntry->mPlayerConnectionData.mPlayerID = K_INVALID_PLAYER_ID;
    }
}

// ---- RegisterMessageTypes ------------------------------------------------------------
// The entry's send / receive message pairs go onto the peer's network player, with this
// manager as the callbacks' user data.
void PlayersConnectionManager::RegisterMessageTypes(ConnectionDataEntry* lpEntry)
{
    NetworkPlayer* lpNetPlayer = mpPlayerManager->FindActiveNetworkPlayer(lpEntry->mPlayerConnectionData.mPlayerID);
    CGS_ASSERT_AT(lpNetPlayer, "lpNetPlayer", CGS_ARTIST_FILE, 1352);

    // Registered lengths are 0x28 and 0x60 console bytes.
    lpNetPlayer->RegisterMessageType(KI_E_MESSAGE_TYPE_TEST_CONNECTION, sizeof(TestConnectionMessage),
                                     &lpEntry->mTestConnectionMessageSend,
                                     &lpEntry->mTestConnectionMessageRecv,
                                     TestConnectionMessageArrivedCallback,
                                     TestConnectionMessageDeliveredCallback,
                                     this);
    lpNetPlayer->RegisterMessageType(KI_E_MESSAGE_TYPE_CONNECTION_STATUS, sizeof(ConnectionStatusMessage),
                                     &lpEntry->mConnectionStatusMessageSend,
                                     &lpEntry->mConnectionStatusMessageRecv,
                                     ConnectionStatusMessageArrivedCallback,
                                     ConnectionStatusMessageDeliveredCallback,
                                     this);
}

// ---- UnRegisterMessageTypes ----------------------------------------------------------
void PlayersConnectionManager::UnRegisterMessageTypes(ConnectionDataEntry* lpEntry)
{
    NetworkPlayer* lpNetPlayer = mpPlayerManager->FindActiveNetworkPlayer(lpEntry->mPlayerConnectionData.mPlayerID);
    CGS_ASSERT_AT(lpNetPlayer, "lpNetPlayer", CGS_ARTIST_FILE, 1387);

    lpNetPlayer->UnRegisterMessageType(KI_E_MESSAGE_TYPE_TEST_CONNECTION);
    lpNetPlayer->UnRegisterMessageType(KI_E_MESSAGE_TYPE_CONNECTION_STATUS);
}

// ---- CheckTestConnectionMessageStatus ------------------------------------------------
// For every peer still checking its connection: a delivered test message finalises it as a
// success, a nacked one is sent again, and a test outstanding for longer than the timeout
// finalises it as a failure. Both edges report through the finalised callback.
void PlayersConnectionManager::CheckTestConnectionMessageStatus(const CgsSystem::TimerStatus* lpTimerStatus,
                                                                u16 lu16CurrentFrame)
{
    // DWARF (CgsPlayersConnectionManager.cpp:621 / :625 / :632) lists the loop index `i` and, inside the loop,
    // lPlayerID and lpNetPlayer: no entry-pointer local (ARTIST re-forms the entry address from the array base).
    s32 i;
    for (i = 0; i < KI_MAX_CONNECTION_ENTRIES; ++i)
    {
        const NetworkPlayerID lPlayerID = maConnectionDataEntry[i].mPlayerConnectionData.mPlayerID;
        if (lPlayerID == K_INVALID_PLAYER_ID)
        {
            continue;
        }

        NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        CGS_ASSERT_AT(lpNetPlayer, "lpNetPlayer", CGS_ARTIST_FILE, 634);

        if (maConnectionDataEntry[i].mPlayerConnectionData.meConnectionStatus != E_CHECKING_CONNECTION)
        {
            continue;
        }

        if (maConnectionDataEntry[i].mbTestConnectionPacketDelivered)
        {
            maConnectionDataEntry[i].mPlayerConnectionData.meConnectionStatus = E_CONNECTION_SUCCESS;
            if (mpfConnectionFinalisedCallback)
            {
                mpfConnectionFinalisedCallback(true, lPlayerID, maConnectionDataEntry[i].mConnectionData,
                                               mpConnectionFinalisedUserData);
            }
        }

        if (maConnectionDataEntry[i].mbTestConnectionPacketNacked)
        {
            SendTestConnectionMessage(&maConnectionDataEntry[i], lpTimerStatus, lu16CurrentFrame);
        }

        if (lpTimerStatus->GetTime() - maConnectionDataEntry[i].mTimeTestConnectionSent > K_TEST_PACKET_TIMEOUT_SECONDS)
        {
            maConnectionDataEntry[i].mPlayerConnectionData.meConnectionStatus = E_CONNECTION_FAILURE;
            if (mpfConnectionFinalisedCallback)
            {
                mpfConnectionFinalisedCallback(false, lPlayerID, maConnectionDataEntry[i].mConnectionData,
                                               mpConnectionFinalisedUserData);
            }
        }
    }
}

// ---- SendTestConnectionMessage -------------------------------------------------------
void PlayersConnectionManager::SendTestConnectionMessage(ConnectionDataEntry* lpEntry,
                                                         const CgsSystem::TimerStatus* lpTimerStatus,
                                                         u16 lu16CurrentFrame)
{
    CGS_ASSERT_AT(lpEntry->mPlayerConnectionData.meConnectionStatus == E_CHECKING_CONNECTION,
        "lpEntry->mPlayerConnectionData.meConnectionStatus == E_CHECKING_CONNECTION",
            CGS_ARTIST_FILE, 693 /* ARTIST 0x82884ACC */);


    lpEntry->mbTestConnectionPacketNacked = false;
    lpEntry->mTestConnectionMessageSend.PrepareForSend(lu16CurrentFrame);
    lpEntry->mTimeTestConnectionSent = lpTimerStatus->GetTime();
}

// ---- SendConnectionStatusMessages ----------------------------------------------------
// On its round-robin turn, every connected peer is sent our view of all the entries when
// it differs from the view we last sent it.
void PlayersConnectionManager::SendConnectionStatusMessages(u16 lu16CurrentFrame)
{
    PlayerConnectionData laConnectionData[KI_CONNECTION_STATUS_PLAYER_COUNT];
    for (s32 liIndex = 0; liIndex < KI_MAX_CONNECTION_ENTRIES; ++liIndex)
    {
        laConnectionData[liIndex] = maConnectionDataEntry[liIndex].mPlayerConnectionData;
    }

    for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_CONNECTION_ENTRIES; ++liPlayerIndex)
    {
        ConnectionDataEntry* lpEntry = &maConnectionDataEntry[liPlayerIndex];
        bool lbConnectionStatusIsUpToDate = true;

        if (lpEntry->mPlayerConnectionData.mPlayerID == K_INVALID_PLAYER_ID)
        {
            continue;
        }
        if (!mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lpEntry->mPlayerConnectionData.mPlayerID,
                                                                  true, 0))
        {
            continue;
        }
        if (lpEntry->mPlayerConnectionData.meConnectionStatus != E_CONNECTION_SUCCESS)
        {
            continue;
        }

        for (s32 liArrayIndex = 0; liArrayIndex < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liArrayIndex)
        {
            if (lpEntry->maLastFinaliseStateSent[liArrayIndex].mPlayerID != laConnectionData[liArrayIndex].mPlayerID
                || lpEntry->maLastFinaliseStateSent[liArrayIndex].meConnectionStatus
                       != laConnectionData[liArrayIndex].meConnectionStatus)
            {
                lbConnectionStatusIsUpToDate = false;
                break;
            }
        }

        if (!lbConnectionStatusIsUpToDate)
        {
            lpEntry->mConnectionStatusMessageSend.PrepareForSend(laConnectionData, lu16CurrentFrame);
            for (s32 liArrayIndex = 0; liArrayIndex < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liArrayIndex)
            {
                lpEntry->maLastFinaliseStateSent[liArrayIndex] = laConnectionData[liArrayIndex];
            }
        }
    }
}

// ---- TestConnectionMessageDeliveredCallback ------------------------------------------
// An ack marks the test message delivered; a real nack (not a faked one) asks for a resend.
void PlayersConnectionManager::TestConnectionMessageDeliveredCallback(bool lbSuccess, bool lbFakeNack,
                                                                      SignalMessage* lpAck,
                                                                      NetworkPlayerID lRecvingPlayerID,
                                                                      void* lpUserData)
{
    PlayersConnectionManager* lpConnMgr = static_cast<PlayersConnectionManager*>(lpUserData);
    ConnectionDataEntry*      lpEntry   = lpConnMgr->GetEntry(lRecvingPlayerID);
    if (lpEntry == 0)
    {
        return;
    }

    if (lbSuccess)
    {
        lpEntry->mbTestConnectionPacketDelivered = true;
    }
    else if (!lbFakeNack)
    {
        lpEntry->mbTestConnectionPacketNacked = true;
    }
}

// ---- TestConnectionMessageArrivedCallback --------------------------------------------
void PlayersConnectionManager::TestConnectionMessageArrivedCallback(ReliableMessage* lpMessage,
                                                                    NetworkPlayerID lSendingPlayerID,
                                                                    void* lpUserData)
{
    PlayersConnectionManager* lpConnMgr = static_cast<PlayersConnectionManager*>(lpUserData);
    ConnectionDataEntry*      lpEntry   = lpConnMgr->GetEntry(lSendingPlayerID);
    if (lpEntry)
    {
        lpEntry->mbHaveReceivedTestPacketFromPlayer = true;
    }
}

// ---- ConnectionStatusMessageDeliveredCallback ----------------------------------------
// A lost status message forgets what we last sent that peer, so the next turn resends it.
void PlayersConnectionManager::ConnectionStatusMessageDeliveredCallback(bool lbSuccess, bool lbFakeNack,
                                                                        SignalMessage* lpAck,
                                                                        NetworkPlayerID lRecvingPlayerID,
                                                                        void* lpUserData)
{
    if (lbSuccess)
    {
        return;
    }

    PlayersConnectionManager* lpConnMgr = static_cast<PlayersConnectionManager*>(lpUserData);
    ConnectionDataEntry*      lpEntry   = lpConnMgr->GetEntry(lRecvingPlayerID);
    if (lpEntry == 0)
    {
        return;
    }

    for (s32 liIndex = 0; liIndex < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liIndex)
    {
        lpEntry->maLastFinaliseStateSent[liIndex].mPlayerID          = K_INVALID_PLAYER_ID;
        lpEntry->maLastFinaliseStateSent[liIndex].meConnectionStatus = E_NOT_STARTED;
    }
}

// ---- ConnectionStatusMessageArrivedCallback ------------------------------------------
// Store the sender's view of every connection as its last received finalise state.
void PlayersConnectionManager::ConnectionStatusMessageArrivedCallback(ReliableMessage* lpMessage,
                                                                      NetworkPlayerID lSendingPlayerID,
                                                                      void* lpUserData)
{
    CGS_ASSERT_AT(lpMessage,
        "lpMessage", CGS_ARTIST_FILE, 1305 /* ARTIST 0x82884E00 */);
    CGS_ASSERT_AT(lSendingPlayerID != K_INVALID_PLAYER_ID,
        "lSendingPlayerID != K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 1306 /* ARTIST 0x82884E24 */);

    CGS_ASSERT_AT(lpUserData,
        "lpUserData", CGS_ARTIST_FILE, 1307 /* ARTIST 0x82884E48 */);

    PlayersConnectionManager* lpConnMgr = static_cast<PlayersConnectionManager*>(lpUserData);
    ConnectionDataEntry*      lpEntry   = lpConnMgr->GetEntry(lSendingPlayerID);
    if (lpEntry)
    {
        ConnectionStatusMessage* lpConnStatMsg = static_cast<ConnectionStatusMessage*>(lpMessage);
        lpConnStatMsg->Retrieve(lpEntry->maLastFinaliseStateRecvd);
    }
}

}

// FOLDED FROM CgsPlayersConnectionManager_wN2_03.cpp
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                  // registry lookups / AddPlayer / RemovePlayer
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                  // SetConnectionData / GetName
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "connapi.h"     // ConnApiGetClientList, ConnApiClientListT
#include "lobbyname.h"   // LobbyNameCmp

// CgsNetwork::PlayersConnectionManager -- the kick choice and the ConnApi status callback.

namespace CgsNetwork
{

// ---- GetIDOfPlayerToKick -------------------------------------------------------------
// Of two players who cannot reach each other, the one to drop: never the host; otherwise
// whichever of the two appears later in the ConnApi member list, falling back to the higher
// id when the list does not settle it.
NetworkPlayerID PlayersConnectionManager::GetIDOfPlayerToKick(NetworkPlayerID lPlayerID1,
                                                              NetworkPlayerID lPlayerID2) const
{
    CGS_ASSERT_AT(lPlayerID1 != lPlayerID2, "Don't call with the same Player IDs", CGS_ARTIST_FILE, 865);

    const NetworkPlayerID lHostPlayerID = mpPlayerManager->mHostPlayerID;
    if (lPlayerID1 == lHostPlayerID)
    {
        return lPlayerID2;
    }
    if (lPlayerID2 == lHostPlayerID)
    {
        return lPlayerID1;
    }

    const char* lpcName1 = GetPlayerName(lPlayerID1);
    const char* lpcName2 = GetPlayerName(lPlayerID2);

    DirtySock::ConnApiRefT* lpConnApi = mpServerInterface->GetConnAPIRef();
    if (lpConnApi != 0)
    {
        const DirtySock::ConnApiClientListT* lpClientList = ConnApiGetClientList(lpConnApi);
        if (lpClientList != 0 && lpcName1 != 0 && lpcName2 != 0)
        {
            for (s32 liIndex = lpClientList->iNumClients - 1; liIndex >= 0; --liIndex)
            {
                const char* lpcClientName = lpClientList->Clients[liIndex].UserInfo.strName;
                if (LobbyNameCmp(lpcName1, lpcClientName) == 0)
                {
                    return lPlayerID1;
                }
                if (LobbyNameCmp(lpcName2, lpcClientName) == 0)
                {
                    return lPlayerID2;
                }
            }
        }
    }

    if (lPlayerID1 > lPlayerID2)
    {
        return lPlayerID1;
    }
    return lPlayerID2;
}

// ---- ConnApiStatusChangeCallback -----------------------------------------------------
// A member's game connection went away: clear its player's connection block and report the
// player disconnected. (User data = the manager.)
void PlayersConnectionManager::ConnApiStatusChangeCallback(DirtySock::ConnApiRefT* lpConnApi,
                                                           DirtySock::ConnApiCbInfoT* lpCbInfo,
                                                           void* lpUserData)
{
    PlayersConnectionManager* lpSelf = static_cast<PlayersConnectionManager*>(lpUserData);

    const DirtySock::ConnApiClientListT* lpClientList = ConnApiGetClientList(lpConnApi);
    CGS_ASSERT_AT(lpClientList,
        "lpClientList",
        CGS_ARTIST_FILE, 1509 /* ARTIST 0x82874CAC */);

    const bool lbDisconnected = (lpCbInfo->eNewStatus == DirtySock::CONNAPI_STATUS_DISC) ||
                                (lpCbInfo->eNewStatus == DirtySock::CONNAPI_STATUS_DEST);
    if (!lbDisconnected || lpCbInfo->eType != DirtySock::CONNAPI_CBTYPE_GAMEEVENT)
    {
        return;
    }

    const DirtySock::ConnApiClientT* lpClient = &lpClientList->Clients[lpCbInfo->iClientId];
    NetworkPlayer* lpPlayer = lpSelf->mpPlayerManager->GetPlayerByName(lpClient->UserInfo.strName);
    if (lpPlayer == 0)
    {
        return;
    }

    ConnectionData lConnectionData;
    lConnectionData.Clear();
    lpPlayer->SetConnectionData(lConnectionData);

    if (lpSelf->mpfPlayerDisconnectedCallback != 0)
    {
        lpSelf->mpfPlayerDisconnectedCallback(lpPlayer->GetPlayerID(), lpSelf->mpPlayerDisconnectedCallbackData);
    }
}

}

// FOLDED FROM CgsPlayersConnectionManager_wN2_04.cpp
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                  // registry lookups / AddPlayer / RemovePlayer
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                  // SetConnectionData / GetName
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceDefaultPlayerInfoData.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceDefaultPlayerParameters.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "connapi.h"     // ConnApiGetClientList, ConnApiClientListT
#include "lobbyapi.h"    // LobbyApiStatus, LobbyApiUserT
#include "lobbyname.h"   // LobbyNameCmp

// CgsNetwork::PlayersConnectionManager -- reconciling the registry with the ConnApi member
// list, and the local-player name lookup.

namespace CgsNetwork
{

// ---- GetPlayerName -------------------------------------------------------------------
// A registered player's name; the local player's comes from the player-info component.
const char* PlayersConnectionManager::GetPlayerName(NetworkPlayerID lPlayerID) const
{
    // Locals are DWARF's (CgsPlayersConnectionManager.cpp:826 / :827). The local player's name is returned as the
    // address inside the function's own stack copy of the record, as ARTIST does (0x828905A0: addi r3,r1,0x54).
    DefaultPlayerInfoData lLocalPlayerInfo;
    NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
    if (lpNetPlayer != 0)
    {
        return lpNetPlayer->GetName();
    }

    CGS_ASSERT_AT(mpServerInterface,
        "mpServerInterface",
        CGS_ARTIST_FILE, 836 /* ARTIST 0x8289057C */);
    static_cast<ServerInterfacePlayerInfo*>(mpServerInterface->GetComponent(E_COMPONENTS_PLAYER_INFO))
        ->GetLocalPlayerInfo(&lLocalPlayerInfo);
    if (lLocalPlayerInfo.GetID() == lPlayerID)
    {
        return lLocalPlayerInfo.GetName();
    }

    CGS_FAIL_AT(
        "Could not find name of player",
        CGS_ARTIST_FILE, 844 /* ARTIST 0x828905E8 */);
    return 0;
}

// ---- UpdatePlayerList ----------------------------------------------------------------
// Bring the registry in line with the ConnApi member list. In a game: add every member not yet
// known (the local player through the lobby's 'self' record, a remote one with the id its
// lobby parameters carry), then follow each remote member's game connection -- demangling
// marks the handshake started, an active link fills the player's connection block and starts
// the test-connection exchange, a lost one finalises the connection as failed. Out of a game
// only presence is tracked. Every registered player no longer in the list is removed.
// Locals are DWARF's (CgsPlayersConnectionManager.cpp:342..349, :364..:427, :555..:575, :586); the lobby
// 'self' read is ServerInterfacePlayerInfo::GetLocalPlayerInfo, which the unity inlines here
// (ARTIST 0x82895CB4..0x82895CEC: the LobbyApi load through the component, then the virtual
// SerialiseFromUser call at vtable slot 7 on the pointer parameter). Both AddPlayer calls pass the
// lbLocalPlayer variable (ARTIST 0x82895DD4 / 0x82895EE4: mr r8,r27), the status tests read
// PROTOMANGLING first (0x82895FC4, 0x828960A8), and the connection block is filled in the PS3
// line table's order (lines 470..479: the link, both addresses, the four ConnApi ports, then the
// two user ports), with no Clear() (the console copies the stack block's untouched tail as is).
void PlayersConnectionManager::UpdatePlayerList(const DirtySock::ConnApiClientListT* lpClientList,
                                                const CgsSystem::TimerStatus* lpTimerStatus,
                                                u16 lu16CurrentFrame)
{
    DefaultPlayerInfoData   lLocalPlayerInfo;
    DefaultPlayerParameters lNetworkPlayerParameters;
    const char*             lpcLocalPlayerName;
    bool                    labPlayerStillInClientList[KI_MAX_CONNECTION_ENTRIES];
    bool                    lbLocalPlayerFound = false;
    s32                     liPlayerIndex;

    for (liPlayerIndex = 0; liPlayerIndex < KI_MAX_CONNECTION_ENTRIES; ++liPlayerIndex)
    {
        labPlayerStillInClientList[liPlayerIndex] = false;
    }

    static_cast<ServerInterfacePlayerInfo*>(mpServerInterface->GetComponent(E_COMPONENTS_PLAYER_INFO))
        ->GetLocalPlayerInfo(&lLocalPlayerInfo);
    lpcLocalPlayerName = lLocalPlayerInfo.GetName();

    if (static_cast<ServerInterfaceGames*>(mpServerInterface->GetGameComponent())->IsLocalPlayerInGame())
    {
        for (liPlayerIndex = 0; liPlayerIndex < lpClientList->iNumClients; ++liPlayerIndex)
        {
            const DirtySock::ConnApiClientT* lpClient = &lpClientList->Clients[liPlayerIndex];
            bool lbLocalPlayer = (LobbyNameCmp(lpcLocalPlayerName, lpClient->UserInfo.strName) == 0);

            if (lbLocalPlayer)
            {
                lbLocalPlayerFound = true;
                NetworkPlayerID lLocalPlayerID = lLocalPlayerInfo.GetID();
                NetworkPlayerID lPMLocalPlayerID = K_INVALID_PLAYER_ID;
                mpPlayerManager->GetNextLocalPlayerID(&lPMLocalPlayerID);
                if (lPMLocalPlayerID != lLocalPlayerID)
                {
                    CGS_ASSERT_AT(lPMLocalPlayerID == K_INVALID_PLAYER_ID, "lPMLocalPlayerID == K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 384);
                    AddPlayer(lpTimerStatus, lpClient->UserInfo.strName, lLocalPlayerID, liPlayerIndex, lbLocalPlayer);
                    muLocalPlayerIPAddress = lpClient->UserInfo.uAddr;
                }
            }
            else
            {
                NetworkPlayer*       lpNetPlayer;
                ConnectionDataEntry* lpEntry;

                lpNetPlayer = mpPlayerManager->GetPlayerByName(lpClient->UserInfo.strName);
                if (lpNetPlayer != 0)
                {
                    lpEntry = GetEntry(lpNetPlayer->GetPlayerID());
                    CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 400);
                }
                else
                {
                    if (lpClient->GameInfo.eStatus == DirtySock::CONNAPI_STATUS_DISC ||
                        lpClient->GameInfo.eStatus == DirtySock::CONNAPI_STATUS_DEST)
                    {
                        continue;
                    }

                    NetworkPlayerID lNewPlayerID;
                    NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
                    mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
                    lNetworkPlayerParameters.Prepare();
                    static_cast<ServerInterfaceGames*>(mpServerInterface->GetGameComponent())
                        ->GetPlayerParametersByPlayerName(lpClient->UserInfo.strName, &lNetworkPlayerParameters);
                    lNewPlayerID = lNetworkPlayerParameters.GetID();
                    CGS_ASSERT_AT(lNewPlayerID != lLocalPlayerID, "lNewPlayerID != lLocalPlayerID", CGS_ARTIST_FILE, 419);
                    CGS_ASSERT_AT(lNewPlayerID != K_INVALID_PLAYER_ID, "lNewPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 420);

                    lpEntry = AddPlayer(lpTimerStatus, lpClient->UserInfo.strName, lNewPlayerID, liPlayerIndex, lbLocalPlayer);
                    CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 424);
                }

                s32 liEntryOffset = static_cast<s32>(lpEntry - maConnectionDataEntry);
                CGS_ASSERT_AT(liEntryOffset >= 0, "liEntryOffset >= 0", CGS_ARTIST_FILE, 429);
                CGS_ASSERT_AT(liEntryOffset < KI_MAX_CONNECTION_ENTRIES, "liEntryOffset < KI_MAX_NETWORK_PLAYERS", CGS_ARTIST_FILE, 430);
                labPlayerStillInClientList[liEntryOffset] = true;

                switch (lpClient->GameInfo.eStatus)
                {
                    case DirtySock::CONNAPI_STATUS_INIT:
                    case DirtySock::CONNAPI_STATUS_CONN:
                    case DirtySock::CONNAPI_STATUS_CLSE:
                        break;

                    case DirtySock::CONNAPI_STATUS_MNGL:
                        lpEntry->mPlayerConnectionData.meConnectionStatus = E_CONNAPI_PROTOMANGLING;
                        break;

                    case DirtySock::CONNAPI_STATUS_ACTV:
                        if (lpEntry->mPlayerConnectionData.meConnectionStatus == E_CONNAPI_PROTOMANGLING ||
                            lpEntry->mPlayerConnectionData.meConnectionStatus == E_NOT_STARTED)
                        {
                            lpEntry->mPlayerConnectionData.meConnectionStatus = E_CHECKING_CONNECTION;

                            ConnectionData lConnData;
                            lConnData.mpNetGameLink         = lpClient->pGameLinkRef;
                            lConnData.miIPAddress           = static_cast<s32>(lpClient->UserInfo.uAddr);
                            lConnData.miLocalIPAddress      = static_cast<s32>(lpClient->UserInfo.uLocalAddr);
                            lConnData.muLocalGamePort       = lpClient->GameInfo.uLocalPort;
                            lConnData.muMnglGamePort        = lpClient->GameInfo.uMnglPort;
                            lConnData.muLocalVoipPort       = lpClient->VoipInfo.uLocalPort;
                            lConnData.muMnglVoipPort        = lpClient->VoipInfo.uMnglPort;
                            lConnData.muGamePort            = lpClient->UserInfo.uLocalGamePort;
                            lConnData.muVoipPort            = lpClient->UserInfo.uLocalVoipPort;
                            lConnData.muConnApiClientId     = lpClient->UserInfo.uClientId;
                            lConnData.meGameConnectionType  = (lpClient->GameInfo.uConnFlags >> 1) & 1;
                            lConnData.meVoipConnectionType  = (lpClient->VoipInfo.uConnFlags >> 1) & 1;
                            lpEntry->mConnectionData = lConnData;

                            NetworkPlayer* lpNetworkPlayer =
                                mpPlayerManager->GetPlayerByID(lpEntry->mPlayerConnectionData.mPlayerID);
                            lpNetworkPlayer->SetConnectionData(lConnData);
                            lpNetworkPlayer->SendDirtySockConnectionTelemetry(lpClient->GameInfo.uConnFlags,
                                                                              lpClient->VoipInfo.uConnFlags);
                            SendTestConnectionMessage(lpEntry, lpTimerStatus, lu16CurrentFrame);
                        }
                        break;

                    case DirtySock::CONNAPI_STATUS_DISC:
                    case DirtySock::CONNAPI_STATUS_DEST:
                        if (lpEntry->mPlayerConnectionData.meConnectionStatus == E_CONNAPI_PROTOMANGLING ||
                            lpEntry->mPlayerConnectionData.meConnectionStatus == E_NOT_STARTED)
                        {
                            lpEntry->mPlayerConnectionData.meConnectionStatus = E_CONNECTION_FAILURE;
                            if (mpfConnectionFinalisedCallback != 0)
                            {
                                mpfConnectionFinalisedCallback(false, lpEntry->mPlayerConnectionData.mPlayerID,
                                                               lpEntry->mConnectionData,
                                                               mpConnectionFinalisedUserData);
                            }
                        }
                        break;

                    default:
                        CGS_FAIL_AT("Unknown connapi status", CGS_ARTIST_FILE, 540);
                        break;
                }
            }
        }
    }
    else
    {
        for (liPlayerIndex = 0; liPlayerIndex < lpClientList->iNumClients; ++liPlayerIndex)
        {
            const DirtySock::ConnApiClientT* lpClient = &lpClientList->Clients[liPlayerIndex];
            bool lbLocalPlayer = (LobbyNameCmp(lpcLocalPlayerName, lpClient->UserInfo.strName) == 0);
            if (lbLocalPlayer)
            {
                lbLocalPlayerFound = true;
            }
            else
            {
                NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByName(lpClient->UserInfo.strName);
                if (lpNetPlayer != 0)
                {
                    ConnectionDataEntry* lpEntry = GetEntry(lpNetPlayer->GetPlayerID());
                    CGS_ASSERT_AT(lpEntry, "lpEntry", CGS_ARTIST_FILE, 573);
                    s32 liEntryOffset = static_cast<s32>(lpEntry - maConnectionDataEntry);
                    CGS_ASSERT_AT(liEntryOffset >= 0, "liEntryOffset >= 0", CGS_ARTIST_FILE, 577);
                    CGS_ASSERT_AT(liEntryOffset < KI_MAX_CONNECTION_ENTRIES, "liEntryOffset < KI_MAX_NETWORK_PLAYERS", CGS_ARTIST_FILE, 578);
                    labPlayerStillInClientList[liEntryOffset] = true;
                }
            }
        }
    }

    NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
    mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
    if (!lbLocalPlayerFound && lLocalPlayerID != K_INVALID_PLAYER_ID)
    {
        RemovePlayer(lLocalPlayerID);
    }

    for (liPlayerIndex = 0; liPlayerIndex < KI_MAX_CONNECTION_ENTRIES; ++liPlayerIndex)
    {
        if (!labPlayerStillInClientList[liPlayerIndex])
        {
            if (maConnectionDataEntry[liPlayerIndex].mPlayerConnectionData.mPlayerID != K_INVALID_PLAYER_ID)
            {
                RemovePlayer(maConnectionDataEntry[liPlayerIndex].mPlayerConnectionData.mPlayerID);
            }
        }
    }
}

}

// FOLDED FROM CgsPlayersConnectionManager_wN2_05.cpp
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"   // AddConnectionStatusChangeCallback

// CgsNetwork::PlayersConnectionManager -- binding the manager to its registry and server
// interface, and hooking the ConnApi status changes.

namespace CgsNetwork
{

// ---- Prepare -------------------------------------------------------------------------
// Latch the registry, the server interface and both callbacks, free every connection entry
// and take the server interface's connection-status callback.
bool PlayersConnectionManager::Prepare(PlayerManager* lpPlayerManager, ServerInterface* lpServerInterface,
                                       ConnMgrConnectionFinalisedCallback lpfConnectionFinalisedCallback,
                                       void* lpConnectionFinalisedUserData,
                                       ConnMgrPlayerDisconnectedCallback lpfPlayerDisconnectedCallback,
                                       void* lpPlayerDisconnectedCallbackData)
{
    mpPlayerManager                  = lpPlayerManager;
    mpfPlayerDisconnectedCallback    = lpfPlayerDisconnectedCallback;
    mpPlayerDisconnectedCallbackData = lpPlayerDisconnectedCallbackData;
    mpfConnectionFinalisedCallback   = lpfConnectionFinalisedCallback;
    mpConnectionFinalisedUserData    = lpConnectionFinalisedUserData;
    mpServerInterface                = lpServerInterface;
    muLocalPlayerIPAddress           = 0;

    for (s32 liIndex = 0; liIndex < KI_MAX_CONNECTION_ENTRIES; ++liIndex)
    {
        maConnectionDataEntry[liIndex].mPlayerConnectionData.mPlayerID = K_INVALID_PLAYER_ID;
    }

    mpServerInterface->AddConnectionStatusChangeCallback(&ConnApiStatusChangeCallback, this);
    return true;
}

// ---- OnLobbyApiCreated ---------------------------------------------------------------
// A new lobby (and ConnApi) came up: take the connection-status callback again.
void PlayersConnectionManager::OnLobbyApiCreated()
{
    mpServerInterface->AddConnectionStatusChangeCallback(&ConnApiStatusChangeCallback, this);
}

}
