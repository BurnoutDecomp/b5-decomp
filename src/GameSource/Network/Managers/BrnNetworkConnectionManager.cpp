#include "GameSource/Network/Managers/BrnNetworkConnectionManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkConnectionManager.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                  // CGS_ASSERT
#include "GameSource/Network/BrnNetworkManager.h"                                   // BrnNetworkManager, GetTime/GetServerInterface/GetPlayerManager
#include "GameSource/Network/BrnServerInterface.h"                                  // BrnServerInterface (GetGameComponent/GetUsersetsComponent/GetStatus)
#include "GameSource/Network/BrnNetworkPlayer.h"                                    // BrnNetwork::BrnNetworkPlayer (base paused flag / name)
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"              // BrnNetwork::PlayerParams
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"     // CgsNetwork::PlayersConnectionManager
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // EComponents / EKickReason
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"    // ServerInterfaceGames
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceUsersets.h" // ServerInterfaceUsersets

// ===========================================================================
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::ConnectionManager::Construct           @ 0x82544510
//   BrnNetwork::ConnectionManager::KickUnNATablePlayer @ 0x82566860
//   BrnNetwork::ConnectionManager::UpdateNATData       @ 0x8256CFF0
//   BrnNetwork::ConnectionManager::Destruct            @ 0x822D8C38 (folded)
// Prepare, Release and Update retain their trivial bodies.
//
// The NAT-kick policy: on a host that has not yet started the game, once at least
// KF_UN_NAT_KICK_TIMEOUT seconds have elapsed since the last kick, walk the player
// registry and evict the player that cannot NAT-traverse to its peers. The kick is
// issued through whichever server-interface component (game or userset) the local
// player is in.
//
// The X360 streams a couple of diagnostic lines through an un-homed global debug
// stream (off_82F335C8) on the "component busy, not kicking" branches; that logging
// is a pure side-channel with no observable contract, so it is dropped here (the
// same treatment CgsMessage.cpp gives off_82F335C8). The observable behaviour --
// simply NOT issuing the kick that frame -- is preserved.
// ===========================================================================

namespace BrnNetwork
{
    // X360 UpdateNATData builds a Time(2.0f) from this (flt_8207C624, resolved by
    // Hex-Rays to 2.0) and proceeds only once currentTime - mLastKickTime >= it.
    const f32 ConnectionManager::KF_UN_NAT_KICK_TIMEOUT = 2.0f;

    // ---- Construct @ 0x82544510 -----------------------------------------------
    // `stw r4, 8(r3)` -- stash the owning manager; nothing else.
    void ConnectionManager::Construct(BrnNetworkManager* lpNetworkManager)
    {
        mpNetworkManager = lpNetworkManager;
    }

    // ---- lifecycle no-ops (no recovered body) ---------------------------------
    bool ConnectionManager::Prepare()
    {
        return true;
    }

    bool ConnectionManager::Release()
    {
        return true;
    }

    void ConnectionManager::Destruct()
    {
        // BrnNetworkManager::Destruct 0x8258E414 calls 0x822D8C38 with this subobject.
        // That leaf clears the manager pointer at +0x08.
        mpNetworkManager = 0;
    }

    void ConnectionManager::Update()
    {
    }

    // ---- KickUnNATablePlayer @ 0x82566860 -------------------------------------
    void ConnectionManager::KickUnNATablePlayer(NetworkPlayerID liPlayerID)
    {
        // Declared first: ARTIST 0x82566880 stores the PlayerParams vftable before anything else.
        PlayerParams lPlayerParams;

        // Stamp the time of this kick attempt (asm: read the manager time, store into
        // mLastKickTime's seconds@+0 / fraction@+4).
        mLastKickTime = mpNetworkManager->GetTime();

        CgsNetwork::ServerInterfaceGames* lpGames =
            reinterpret_cast<CgsNetwork::ServerInterfaceGames*>(mpNetworkManager->GetServerInterface()->GetGameComponent());
        CgsNetwork::ServerInterfaceUsersets* lpUsersets =
            reinterpret_cast<CgsNetwork::ServerInterfaceUsersets*>(mpNetworkManager->GetServerInterface()->GetUsersetsComponent());

        CGS_ASSERT_AT(lpGames,
            "lpGames",
            CGS_ARTIST_FILE, 226 /* ARTIST 0x825668C8 */);
        CGS_ASSERT_AT(lpUsersets,
            "lpUsersets",
            CGS_ARTIST_FILE, 227 /* ARTIST 0x825668EC */);

        // Fetch the target player's lobby parameters (fills the name we kick by).
        lPlayerParams.Prepare();
        lpGames->GetPlayerParametersByPlayerID(liPlayerID, &lPlayerParams);

        CGS_ASSERT_AT(lpGames->IsLocalPlayerInGame(),
            "Natting when not in a game or a userset!",
            CGS_ARTIST_FILE, 232 /* ARTIST 0x82566934 */);

        if (lpGames->IsLocalPlayerInGame())
        {
            // No name local: ARTIST re-reads the name word (0x94(r1)) at each of the three uses.
            if (lpUsersets->IsPlayerInOurUserset(lPlayerParams.GetName()))
            {
                // The player is in our userset -- kick through the userset component, or say so
                // when it is busy (ARTIST 0x82566970..0x82566994: the busy arm is laid out first).
                if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_USERSETS)
                        == BrnServerInterface::E_STATUS_BUSY)
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Not kicking because userset server interface component is busy\n";
                }
                else
                {
                    lpUsersets->KickPlayer(lPlayerParams.GetName(), CgsNetwork::E_KICKREASON_UNNATABLE);
                }
            }
            else
            {
                // The player is in the game (not our userset) -- kick through the game component,
                // or say so when it is busy (ARTIST 0x825669B4..0x825669F0).
                if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                        == BrnServerInterface::E_STATUS_BUSY)
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Not kicking because game server interface component is busy\n";
                }
                else
                {
                    lpGames->KickPlayer(lPlayerParams.GetName(), CgsNetwork::E_KICKREASON_UNNATABLE, 0);
                }
            }
        }
    }

    // ---- UpdateNATData @ 0x8256CFF0 -------------------------------------------
    void ConnectionManager::UpdateNATData()
    {
        // DWARF (BrnNetworkConnectionManager.cpp:121..:128) declares these six at function scope and
        // no other local: the pair scan kicks inside its loop, there is no connection-manager pointer or
        // elapsed-time local, and the connection manager is PlayerManager::mConnectionManager (CgsPlayerManager.h:341,
        // a public member at +0): ARTIST 0x8256D0D4 passes one register, this+0x78, to every call on both.
        NetworkPlayerID                    lPlayerID;
        NetworkPlayerID                    lPlayerID2;
        NetworkPlayerID                    lPlayerIDToKick;
        CgsNetwork::PlayerManager*         lpPlayerManager;
        CgsNetwork::ServerInterfaceGames*  lpGames;
        BrnNetworkPlayer*                  lpPlayer;

        lpGames = reinterpret_cast<CgsNetwork::ServerInterfaceGames*>(mpNetworkManager->GetServerInterface()->GetGameComponent());

        // Rate-limit: do nothing until KF_UN_NAT_KICK_TIMEOUT has elapsed since the last kick.
        const CgsSystem::Time lTimeout(KF_UN_NAT_KICK_TIMEOUT);
        if (mpNetworkManager->GetTime() - mLastKickTime < lTimeout)
        {
            return;
        }

        // Host-only NAT policy, and only before the game has started.
        if (!lpGames->IsLocalPlayerInGame())
        {
            return;
        }
        if (!lpGames->IsLocalPlayerHost())
        {
            return;
        }
        if (lpGames->IsGameStarted())
        {
            return;
        }

        lpPlayerManager = mpNetworkManager->GetPlayerManager();

        if (lpPlayerManager->mConnectionManager.AreAllConnectionsSuccessful())
        {
            // Everyone else is linked: kick any player that has finished a peer connection but
            // whose own game-component state is idle yet still flagged un-NATable.
            lPlayerID = -1;
            while (lpPlayerManager->GetNextPlayerID(&lPlayerID,
                                                    CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
            {
                lpPlayer = static_cast<BrnNetworkPlayer*>(lpPlayerManager->GetPlayerByID(lPlayerID));
                if (lpPlayer
                    && lpPlayer->HasConnectionFailed()
                    && mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                           == BrnServerInterface::E_STATUS_IDLE)
                {
                    lpGames->KickPlayer(lpPlayer->GetName(),
                                        CgsNetwork::E_KICKREASON_LOST_CONNECTION, 0);
                    mLastKickTime = mpNetworkManager->GetTime();
                }
            }
        }
        else
        {
            // Some peers are still connecting: find the first pair that has failed to connect
            // to each other and kick the player the connection table nominates.
            lPlayerID = -1;
            if (!lpPlayerManager->GetNextPlayerID(&lPlayerID,
                                                  CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
            {
                return;
            }

            do
            {
                lPlayerID2 = -1;
                if (lpPlayerManager->GetNextPlayerID(&lPlayerID2,
                                                     CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
                {
                    // Scan the remaining players for one that lPlayerID has failed to connect to.
                    do
                    {
                        if (lPlayerID != lPlayerID2
                            && lpPlayerManager->mConnectionManager.HavePlayersFailedToConnect(lPlayerID, lPlayerID2))
                        {
                            lPlayerIDToKick = lpPlayerManager->mConnectionManager.GetIDOfPlayerToKick(lPlayerID, lPlayerID2);
                            KickUnNATablePlayer(lPlayerIDToKick);
                            return;
                        }
                    }
                    while (lpPlayerManager->GetNextPlayerID(
                               &lPlayerID2, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS));
                }
            }
            while (lpPlayerManager->GetNextPlayerID(
                       &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS));
        }
    }
}
