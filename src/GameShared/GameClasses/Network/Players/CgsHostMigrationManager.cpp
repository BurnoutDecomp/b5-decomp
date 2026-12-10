#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Players\\CgsHostMigrationManager.cpp"
// ===================================================================================
// CgsNetwork::HostMigrationManager -- peer-to-peer host migration.
//   b5-decomp/src/GameShared/GameClasses/Network/Players/CgsHostMigrationManager.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (the ARTIST pseudocode/asm is the spine;
// DecFIGS DWARF gives the declaration shape; LegacySrc partial has nothing for this TU).
//
// The decompiler inlined every PlayerManager registry walk into raw record-table offset
// arithmetic (+0x2378 record stride, +0x2398 host id, +0x239C local id, ...). Those are
// de-inlined here back into the PlayerManager API the X360 source actually called:
//   GetNextPlayerID / GetPlayerByID / GetNextLocalPlayerID / SetHostPlayerID.
// Every member of this class is accessed BY NAME against the frozen layout in the header.
//
// IsHostAlive lives in CgsMessageSubclasses.cpp (its own ledger TU); it is only called
// here. NewHostMessage / HostKeepAliveMessage (de)serialise via their own TUs.
// ===================================================================================

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"   // UInt16IsLargerWrapped, flag accessors
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

#include <cstdlib>   // qsort
#include <cstring>   // memmove
#define CGS_ARTIST_CGSHOSTKEEPALIVEMESSAGE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsHostKeepAliveMessage.h"
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\Players\\CgsHostMigrationManager.cpp".

namespace CgsSystem { class TimerStatus; }

namespace CgsNetwork
{
    // -------------------------------------------------------------------------------
    // Frame-rate-keyed keep-alive tunables (DWARF CgsHostMigrationManager.cpp:26-36: the three float
    // constants at :26-28, then the six u16 ones). ARTIST keeps the six u16 values as .data words at
    // 0x82F335DC..0x82F335F0 (4 bytes apart, declaration order) that SetFrameRate loads: a const
    // initialised from another constant through a cast is not folded (D18). The 50Hz and 60Hz sets
    // are the timeouts in seconds times the frame rate (20/24 = 0.4 s, 150/180 = 3 s, 500/600 = 10 s).
    static const f32 KF_HOSTKEEPALIVE_SEND_TIMEOUT    = 0.4f;
    static const f32 KF_HOSTKEEPALIVE_TIMEOUT         = 3.0f;
    static const f32 KF_HOSTKEEPALIVE_INITIAL_TIMEOUT = 10.0f;
    static const u16 KU16_HOSTKEEPALIVE_SEND_TIMEOUT50    = static_cast<u16>(KF_HOSTKEEPALIVE_SEND_TIMEOUT * 50.0f);
    static const u16 KU16_HOSTKEEPALIVE_TIMEOUT50         = static_cast<u16>(KF_HOSTKEEPALIVE_TIMEOUT * 50.0f);
    static const u16 KU16_HOSTKEEPALIVE_INITIAL_TIMEOUT50 = static_cast<u16>(KF_HOSTKEEPALIVE_INITIAL_TIMEOUT * 50.0f);
    static const u16 KU16_HOSTKEEPALIVE_SEND_TIMEOUT60    = static_cast<u16>(KF_HOSTKEEPALIVE_SEND_TIMEOUT * 60.0f);
    static const u16 KU16_HOSTKEEPALIVE_TIMEOUT60         = static_cast<u16>(KF_HOSTKEEPALIVE_TIMEOUT * 60.0f);
    static const u16 KU16_HOSTKEEPALIVE_INITIAL_TIMEOUT60 = static_cast<u16>(KF_HOSTKEEPALIVE_INITIAL_TIMEOUT * 60.0f);

    // The "no player" sentinel (CgsNetwork::KI_INVALID_PLAYER_ID from CgsNetworkPlayer.h) and
    // the "no frame" sentinel (CgsNetwork::KU16_INVALID_FRAME from CgsMessage.h) are reused by
    // name -- they are already declared in the included headers.

    // Registered message-type ids for the two host-migration messages (per RegisterMessages).
    static const s32 KI_MESSAGE_TYPE_HOST_KEEP_ALIVE = 8;
    static const s32 KI_MESSAGE_TYPE_NEW_HOST        = 9;

    // QSortCallback runs through the C qsort with no user-data channel, so the comparator's
    // reference host id is published through this file-scope global (set/cleared around the
    // qsort call in Enable). DWARF CgsHostMigrationManager.cpp:49.
    // ARTIST 0x8307A198 is zero-initialized, then bracketed around qsort by Enable.
    static HostMigrationManager::NetworkPlayerID gQuickSortHostPlayerID;

    // -------------------------------------------------------------------------------
    void HostMigrationManager::Construct()
    {
        mHostPlayerID                     = KI_INVALID_PLAYER_ID;
        mu16LastHostKeepAliveSendTime     = KU16_INVALID_FRAME;
        mu16LastHostKeepAliveReceivedTime = KU16_INVALID_FRAME;
        mu16HostKeepAliveSendTimeout      = KU16_INVALID_FRAME;
        mu16HostKeepAliveTimeout          = KU16_INVALID_FRAME;
        mu16HostKeepAliveInitialTimeout   = KU16_INVALID_FRAME;
        mpPlayerManager                   = 0;
        meFrameRate                       = static_cast<CgsSystem::EFrameRate>(-1);

        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
            maHostMigrationPlayerIDs[liIndex] = KI_INVALID_PLAYER_ID;

        for (s32 liIndex = 0; liIndex < KI_MAX_HOST_MIGRATION_CALLBACKS; ++liIndex)
        {
            mapHostMigrationCallback[liIndex]     = 0;
            mapHostMigrationCallbackData[liIndex] = 0;
        }

        mHostMigrationDebugComponent.Construct(this);
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::SetFrameRate(CgsSystem::EFrameRate leFrameRate)
    {
        meFrameRate = leFrameRate;

        switch (leFrameRate)
        {
        case static_cast<CgsSystem::EFrameRate>(-1):
            mu16HostKeepAliveSendTimeout    = KU16_INVALID_FRAME;
            mu16HostKeepAliveTimeout        = KU16_INVALID_FRAME;
            mu16HostKeepAliveInitialTimeout = KU16_INVALID_FRAME;
            break;

        case CgsSystem::E_FRAMERATE_50HZ:
            mu16HostKeepAliveSendTimeout    = KU16_HOSTKEEPALIVE_SEND_TIMEOUT50;
            mu16HostKeepAliveTimeout        = KU16_HOSTKEEPALIVE_TIMEOUT50;
            mu16HostKeepAliveInitialTimeout = KU16_HOSTKEEPALIVE_INITIAL_TIMEOUT50;
            break;

        case CgsSystem::E_FRAMERATE_60HZ:
            mu16HostKeepAliveSendTimeout    = KU16_HOSTKEEPALIVE_SEND_TIMEOUT60;
            mu16HostKeepAliveTimeout        = KU16_HOSTKEEPALIVE_TIMEOUT60;
            mu16HostKeepAliveInitialTimeout = KU16_HOSTKEEPALIVE_INITIAL_TIMEOUT60;
            break;

        default:
            CGS_FAIL_STREAM_AT("Invalid frame rate " << meFrameRate,
                               CGS_ARTIST_FILE, 129 /* ARTIST 0x82871C24 */);
            break;
        }
    }

    // -------------------------------------------------------------------------------
    bool HostMigrationManager::Prepare(PlayerManager* lpPlayerManager,
                                       CgsSystem::EFrameRate leLocalConsoleFrameRate,
                                       u16 lu16CurrentFrame)
    {
        mpPlayerManager = lpPlayerManager;
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
                "..\\..\\..\\GameShared\\GameClasses\\Network\\Players\\CgsHostMigrationManager.cpp", 180 /* ARTIST 0x828834CC */);


        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
            maHostMigrationPlayerIDs[liIndex] = KI_INVALID_PLAYER_ID;

        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_NETWORK_PLAYERS; ++liPlayerIndex)
            maMessageData[liPlayerIndex].mOwnerPlayer = KI_INVALID_PLAYER_ID;

        mHostPlayerID                     = KI_INVALID_PLAYER_ID;
        mu16LastHostKeepAliveSendTime     = KU16_INVALID_FRAME;
        mu16LastHostKeepAliveReceivedTime = KU16_INVALID_FRAME;
        mu16HostKeepAliveSendTimeout      = KU16_INVALID_FRAME;
        mu16HostKeepAliveTimeout          = KU16_INVALID_FRAME;
        mu16HostKeepAliveInitialTimeout   = KU16_INVALID_FRAME;

        SetFrameRate(leLocalConsoleFrameRate);

        // Seed the "last received" frame an initial-timeout window into the future so a
        // freshly prepared session does not immediately fail the alive check.
        mu16LastHostKeepAliveReceivedTime =
            static_cast<u16>(mu16HostKeepAliveInitialTimeout + lu16CurrentFrame);
        if (mu16LastHostKeepAliveReceivedTime == KU16_INVALID_FRAME)
            mu16LastHostKeepAliveReceivedTime = 0;

        return true;
    }

    // -------------------------------------------------------------------------------
    bool HostMigrationManager::Release()
    {
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 225 /* ARTIST 0x828998B0 */);

        UnregisterMessages();   // ARTIST 0x828998BC

        for (s32 liDataCount = 0; liDataCount < KI_MAX_NETWORK_PLAYERS; ++liDataCount)
        {
            HostMigrationNetworkPlayerData& lData = maMessageData[liDataCount];
            lData.mOwnerPlayer = KI_INVALID_PLAYER_ID;
            lData.mHostKeepAliveMessageSend.Construct();
            lData.mHostKeepAliveMessageRecv.Construct();
            lData.mNewHostMessageSend.Construct();
            lData.mNewHostMessageRecv.Construct();
        }

        mpPlayerManager                 = 0;
        meFrameRate                     = static_cast<CgsSystem::EFrameRate>(-1);
        mu16HostKeepAliveSendTimeout    = KU16_INVALID_FRAME;
        mu16HostKeepAliveTimeout        = KU16_INVALID_FRAME;
        mu16HostKeepAliveInitialTimeout = KU16_INVALID_FRAME;

        return true;
    }

    // ClearAllCallbacks @ CgsHostMigrationManager.cpp:1348 -- Destruct's (the X360 build inlines
    // it there, 0x82883474). Clears the registered host-migration callback table.
    void HostMigrationManager::ClearAllCallbacks()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_HOST_MIGRATION_CALLBACKS; ++liIndex)
        {
            mapHostMigrationCallback[liIndex]     = 0;
            mapHostMigrationCallbackData[liIndex] = 0;
        }
    }

    // -------------------------------------------------------------------------------
    // ARTIST 0x82883440 (unnamed in the export set; NetworkManager::Destruct calls it at
    // 0x82899844 with this = &mHostMigrationManager): reset the frame rate, the keep-alive
    // timeouts and the callbacks, then destruct the debug component.
    void HostMigrationManager::Destruct()
    {
        meFrameRate                     = static_cast<CgsSystem::EFrameRate>(-1);
        mu16HostKeepAliveSendTimeout    = KU16_INVALID_FRAME;
        mu16HostKeepAliveTimeout        = KU16_INVALID_FRAME;
        mu16HostKeepAliveInitialTimeout = KU16_INVALID_FRAME;
        ClearAllCallbacks();
        mHostMigrationDebugComponent.Destruct();
    }

    // -------------------------------------------------------------------------------
    HostMigrationManager::NetworkPlayerID HostMigrationManager::GetHostPlayerID()
    {
        return mHostPlayerID;
    }

    // -------------------------------------------------------------------------------
    // Deterministic election comparator over maHostMigrationPlayerIDs, from ARTIST 0x82871CF0: the current host
    // (gQuickSortHostPlayerID) sorts first; then every id above the host's sorts before every id below it (a wrapped
    // order starting after the host); otherwise the lower id sorts first. Locals are DWARF's (:1006 / :1007).
    s32 HostMigrationManager::QSortCallback(const void* lpData1, const void* lpData2)
    {
        const s32* lpResultsData1 = static_cast<const s32*>(lpData1);
        const s32* lpResultsData2 = static_cast<const s32*>(lpData2);

        CGS_ASSERT_AT(gQuickSortHostPlayerID >= 0,
            "gQuickSortHostPlayerID >= 0",
            CGS_ARTIST_FILE, 1009 /* ARTIST 0x82871D2C */);

        if (*lpResultsData1 == gQuickSortHostPlayerID)
            return -1;
        if (*lpResultsData2 == gQuickSortHostPlayerID)
            return 1;
        if (*lpResultsData1 > gQuickSortHostPlayerID && *lpResultsData2 < gQuickSortHostPlayerID)
            return -1;
        if (*lpResultsData1 < gQuickSortHostPlayerID && *lpResultsData2 > gQuickSortHostPlayerID)
            return 1;
        if (*lpResultsData1 < *lpResultsData2)
            return -1;
        return (*lpResultsData1 > *lpResultsData2) ? 1 : 0;
    }

    // -------------------------------------------------------------------------------
    // Election rule: does player A become host before player B? The player that appears first in
    // maHostMigrationPlayerIDs (the sorted election list) wins; B is tested before A at each slot,
    // so an id listed twice or equal ids resolve to B. ARTIST 0x82871F48 (DWARF
    // CgsHostMigrationManager.cpp:1184, liIndex :1186, the assert :1210). Neither id in the list
    // dumps both ids and the list to the network log channel and fails the assert, then returns true.
    // (This was a stub that returned liIndexA < liIndexB with invented KI_INVALID_PLAYER_ID tests.)
    bool HostMigrationManager::ABecomesHostBeforeB(NetworkPlayerID liPlayerIDa,
                                                   NetworkPlayerID liPlayerIDb)
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            if (maHostMigrationPlayerIDs[liIndex] == liPlayerIDb)
                return false;
            if (maHostMigrationPlayerIDs[liIndex] == liPlayerIDa)
                return true;
        }

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "ABecomesHostBeforeB() hasn't found either of the player IDs!\n";
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "lPlayerIDa=" << liPlayerIDa << "\n";
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "lPlayerIDb=" << liPlayerIDb << "\n";
        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "maHostMigrationPlayerIDs[" << liIndex << "]=" << maHostMigrationPlayerIDs[liIndex] << "\n";
        }
        CGS_FAIL_STREAM_AT("ABecomesHostBeforeB() failed to find player IDs", CGS_ARTIST_FILE, 1210);
        return true;
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::Enable(NetworkPlayerID liGameRoomHostID,
                                      const CgsSystem::TimerStatus* lpTimerStatus,
                                      u16 lu16CurrentFrame)
    {
        s32 liNumPlayers = 0;
        SetNewHost(liGameRoomHostID, lpTimerStatus, lu16CurrentFrame);

        // Snapshot the current player set into the election list, then sort it.
        NetworkPlayerID liPlayerID = KI_INVALID_PLAYER_ID;
        if (mpPlayerManager->GetNextPlayerID(&liPlayerID,
                                             PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            do
            {
                maHostMigrationPlayerIDs[liNumPlayers] = liPlayerID;
                ++liNumPlayers;
            }
            while (mpPlayerManager->GetNextPlayerID(&liPlayerID,
                                                    PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED));
        }

        gQuickSortHostPlayerID = mHostPlayerID;
        qsort(maHostMigrationPlayerIDs, static_cast<size_t>(liNumPlayers),
              sizeof(NetworkPlayerID), &HostMigrationManager::QSortCallback);
        gQuickSortHostPlayerID = KI_INVALID_PLAYER_ID;

        for (s32 liIndex = liNumPlayers; liIndex < KI_MAX_PLAYERS; ++liIndex)
            maHostMigrationPlayerIDs[liIndex] = KI_INVALID_PLAYER_ID;
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::Disable(NetworkPlayerID liGameRoomHostID,
                                       const CgsSystem::TimerStatus* lpTimerStatus,
                                       u16 lu16CurrentFrame)
    {
        SetNewHost(liGameRoomHostID, lpTimerStatus, lu16CurrentFrame);
    }

    // -------------------------------------------------------------------------------
    // Register the per-player messages for a remote player (the local player has no network
    // player to carry them) and append the player to the election list.
    void HostMigrationManager::AddPlayer(NetworkPlayerID liPlayerID)
    {
        // DWARF CgsHostMigrationManager.cpp:741 liArrayIndex, :747 lLocalPlayerID.
        s32 liArrayIndex;

        CGS_ASSERT_AT(liPlayerID != KI_INVALID_PLAYER_ID, "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 743);

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "CgsNetwork::HostMigrationManager::AddPlayer"
                                   << ": id " << static_cast<s32>(liPlayerID) << "\n";

        NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        if (liPlayerID != lLocalPlayerID)
        {
            RegisterMessages(liPlayerID);
        }

        for (liArrayIndex = 0; liArrayIndex < KI_MAX_PLAYERS; ++liArrayIndex)
        {
            if (maHostMigrationPlayerIDs[liArrayIndex] == KI_INVALID_PLAYER_ID)
            {
                break;
            }
        }
        CGS_ASSERT_AT(liArrayIndex < KI_MAX_PLAYERS, "liArrayIndex < KI_MAX_PLAYERS", CGS_ARTIST_FILE, 764);
        maHostMigrationPlayerIDs[liArrayIndex] = liPlayerID;
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::RemovePlayer(NetworkPlayerID liPlayerID)
    {
        CGS_ASSERT_AT(liPlayerID != KI_INVALID_PLAYER_ID, "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 784);

        // Find the player in the election list and compact the gap. A player missing from
        // the list still has its messages unregistered below.
        s32 liArrayIndex = 0;
        bool lbFound = true;
        while (maHostMigrationPlayerIDs[liArrayIndex] != liPlayerID)
        {
            ++liArrayIndex;
            if (liArrayIndex >= KI_MAX_PLAYERS)
            {
                CGS_FAIL_AT("liArrayIndex < KI_MAX_PLAYERS", CGS_ARTIST_FILE, 815);
                lbFound = false;
                break;
            }
        }

        if (lbFound)
        {
            if (liArrayIndex < KI_MAX_PLAYERS - 1)
            {
                const s32 liNumEntriesToMove = (KI_MAX_PLAYERS - 1) - liArrayIndex;
                CGS_ASSERT_AT(liNumEntriesToMove > 0, "liNumEntriesToMove > 0", CGS_ARTIST_FILE, 794);
                memmove(&maHostMigrationPlayerIDs[liArrayIndex],
                        &maHostMigrationPlayerIDs[liArrayIndex + 1],
                        sizeof(NetworkPlayerID) * static_cast<size_t>(liNumEntriesToMove));
            }

            if (mHostPlayerID == liPlayerID)
            {
                mHostPlayerID = KI_INVALID_PLAYER_ID;
                mpPlayerManager->SetHostPlayerID(KI_INVALID_PLAYER_ID);
            }
            maHostMigrationPlayerIDs[KI_MAX_PLAYERS - 1] = KI_INVALID_PLAYER_ID;
        }

        // Only unregister the per-player messages for remote players (the local player never
        // registered any).
        if (liPlayerID != mpPlayerManager->GetLocalPlayerID())
            UnregisterMessages(liPlayerID);
    }

    // -------------------------------------------------------------------------------
    // ARTIST 0x82894F58 (unnamed in the export set; Release calls it): unregister the
    // host-migration messages of every player that still has a network player.
    void HostMigrationManager::UnregisterMessages()
    {
        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;
        while (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_ALL_PLAYERS))
        {
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
            if (lpNetPlayer)
            {
                UnregisterMessages(lPlayerID);
            }
        }
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::Disconnected()
    {
        for (s32 liArrayIndex = KI_MAX_PLAYERS - 1; liArrayIndex >= 0; --liArrayIndex)
        {
            if (maHostMigrationPlayerIDs[liArrayIndex] != KI_INVALID_PLAYER_ID)
            {
                RemovePlayer(maHostMigrationPlayerIDs[liArrayIndex]);
                CGS_ASSERT_AT(maHostMigrationPlayerIDs[liArrayIndex] == KI_INVALID_PLAYER_ID,
                    "maHostMigrationPlayerIDs[liArrayIndex] == K_INVALID_PLAYER_ID",
                        CGS_ARTIST_FILE, 849 /* ARTIST 0x8288F8AC */);

            }
        }
        mHostPlayerID = KI_INVALID_PLAYER_ID;
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::RegisterHostMigrationCallback(HostMigrationCallback lpfCallback,
                                                             void* lpUserData)
    {
        s32 liIndex;
        for (liIndex = 0; liIndex < KI_MAX_HOST_MIGRATION_CALLBACKS; ++liIndex)
        {
            if (mapHostMigrationCallback[liIndex] == 0)
            {
                mapHostMigrationCallback[liIndex]     = lpfCallback;
                mapHostMigrationCallbackData[liIndex] = lpUserData;
                return;
            }
        }
        CGS_FAIL_STREAM_AT("Failed to register host migration callback.\n", CGS_ARTIST_FILE, 1140);
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::UnregisterHostMigrationCallback(HostMigrationCallback lpfCallback)
    {
        s32 liIndex;
        for (liIndex = 0; liIndex < KI_MAX_HOST_MIGRATION_CALLBACKS; ++liIndex)
        {
            if (mapHostMigrationCallback[liIndex] == lpfCallback)
            {
                mapHostMigrationCallback[liIndex]     = 0;
                mapHostMigrationCallbackData[liIndex] = 0;
                return;
            }
        }
        CGS_FAIL_STREAM_AT("Callback was not registered so hence could not be called.\n", CGS_ARTIST_FILE, 1169);
    }

    // -------------------------------------------------------------------------------
    // Re-point the session host and fire the registered host-migration callbacks.
    void HostMigrationManager::SetNewHost(NetworkPlayerID liNewHostID,
                                          const CgsSystem::TimerStatus* lpTimerStatus,
                                          u16 lu16CurrentFrame)
    {
        const NetworkPlayerID liOldHostID = mHostPlayerID;

        mu16LastHostKeepAliveReceivedTime = lu16CurrentFrame;
        mHostPlayerID                     = liNewHostID;
        mu16LastHostKeepAliveSendTime     = KU16_INVALID_FRAME;
        mpPlayerManager->SetHostPlayerID(liNewHostID);

        for (s32 liCallbackIndex = 0; liCallbackIndex < KI_MAX_HOST_MIGRATION_CALLBACKS; ++liCallbackIndex)
        {
            if (mapHostMigrationCallback[liCallbackIndex] != 0)
            {
                mapHostMigrationCallback[liCallbackIndex](lpTimerStatus, liOldHostID, liNewHostID,
                                                          mapHostMigrationCallbackData[liCallbackIndex]);
            }
        }
    }

    // -------------------------------------------------------------------------------
    // Register the two host-migration messages (keep-alive + new-host) for a player slot.
    void HostMigrationManager::RegisterMessages(NetworkPlayerID liPlayerID)
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "CgsNetwork::HostMigrationManager::RegisterMessages"
                                   << ": id " << static_cast<s32>(liPlayerID) << "\n";

        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            CGS_ASSERT_AT(maMessageData[liIndex].mOwnerPlayer != liPlayerID,
                "maMessageData[liIndex].mOwnerPlayer != lPlayerID",
                CGS_ARTIST_FILE, 879 /* ARTIST 0x828836AC */);
        }

        // DWARF CgsHostMigrationManager.cpp:869 liFreeEntry: a search loop, then the bound asserted
        // (ARTIST 0x828836F0 re-tests it after the loop).
        s32 liFreeEntry;
        for (liFreeEntry = 0; liFreeEntry < KI_MAX_NETWORK_PLAYERS; ++liFreeEntry)
        {
            if (maMessageData[liFreeEntry].mOwnerPlayer == KI_INVALID_PLAYER_ID)
            {
                break;
            }
        }
        CGS_ASSERT_AT(liFreeEntry < KI_MAX_NETWORK_PLAYERS, "liFreeEntry<KI_MAX_NETWORK_PLAYERS",
                      CGS_ARTIST_FILE, 892 /* ARTIST 0x8288370C */);

        HostMigrationNetworkPlayerData& lData = maMessageData[liFreeEntry];
        lData.mOwnerPlayer = liPlayerID;
        lData.mHostKeepAliveMessageSend.Construct();
        lData.mHostKeepAliveMessageRecv.Construct();
        lData.mNewHostMessageSend.Construct();
        lData.mNewHostMessageRecv.Construct();

        NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
        CGS_ASSERT_AT(lpNetPlayer != 0,
            "lpNetPlayer",
            CGS_ARTIST_FILE, 901 /* ARTIST 0x82883824 */);

        // The lengths are the message sizes (console 0x20 / 0x44). Both messages are
        // unreliable, so the length is only range-checked; it is the byte count the reliable
        // resend buffer would copy, hence the host size.
        lpNetPlayer->RegisterMessageType(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE,
                                         static_cast<s32>(sizeof(HostKeepAliveMessage)),
                                         &lData.mHostKeepAliveMessageSend,
                                         &lData.mHostKeepAliveMessageRecv, 0, 0, 0);
        lpNetPlayer->RegisterMessageType(KI_MESSAGE_TYPE_NEW_HOST, static_cast<s32>(sizeof(NewHostMessage)),
                                         &lData.mNewHostMessageSend,
                                         &lData.mNewHostMessageRecv, 0, 0, 0);
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::UnregisterMessages(NetworkPlayerID liPlayerID)
    {
        NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
        CGS_ASSERT_AT(lpNetPlayer != 0,
            "lpNetPlayer",
            CGS_ARTIST_FILE, 937 /* ARTIST 0x82883908 */);

        // DWARF CgsHostMigrationManager.cpp:934 liEntry: the work is done inside the search loop
        // and the bound asserted after it (ARTIST 0x82883988 re-tests liEntry after the store; no
        // null test of lpNetPlayer beyond the assert).
        s32 liEntry;
        for (liEntry = 0; liEntry < KI_MAX_NETWORK_PLAYERS; ++liEntry)
        {
            if (maMessageData[liEntry].mOwnerPlayer == liPlayerID)
            {
                if (lpNetPlayer->IsMessageTypeRegistered(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE))
                    lpNetPlayer->UnRegisterMessageType(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE);
                if (lpNetPlayer->IsMessageTypeRegistered(KI_MESSAGE_TYPE_NEW_HOST))
                    lpNetPlayer->UnRegisterMessageType(KI_MESSAGE_TYPE_NEW_HOST);

                maMessageData[liEntry].mOwnerPlayer = KI_INVALID_PLAYER_ID;
                break;
            }
        }
        CGS_ASSERT_AT(liEntry < KI_MAX_NETWORK_PLAYERS, "liEntry<KI_MAX_NETWORK_PLAYERS",
                      CGS_ARTIST_FILE, 957 /* ARTIST 0x828839A8 */);
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::SendHostKeepAliveMessage(NetworkPlayer* lpNetPlayer, u16 lu16CurrentFrame)
    {
        CGS_ASSERT_AT(lpNetPlayer != 0,
            "lpNetPlayer", CGS_ARTIST_FILE, 430 /* ARTIST 0x828835A8 */);
        CGS_ASSERT_AT(mHostPlayerID != KI_INVALID_PLAYER_ID,
            "mHostPlayerID != K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 432 /* ARTIST 0x828835D0 */);


        Message* lpMessage = lpNetPlayer->GetRegisteredSendMessage(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE);
        static_cast<HostKeepAliveMessage*>(lpMessage)->PrepareForSend(lu16CurrentFrame);
    }

    // -------------------------------------------------------------------------------
    // Send the host keep-alive heartbeat to every player whose round-robin turn it is.
    void HostMigrationManager::UpdateSendingOfHostKeepAliveMessage(u16 lu16CurrentFrame)
    {
        if (mu16LastHostKeepAliveSendTime != KU16_INVALID_FRAME)
        {
            CGS_ASSERT_AT(!UInt16IsLargerWrapped(mu16LastHostKeepAliveSendTime, lu16CurrentFrame),
                "!UInt16IsLargerWrapped( mu16LastHostKeepAliveSendTime, lu16CurrentFrame )",
                CGS_ARTIST_FILE, 1261 /* ARTIST 0x82895144 */);
            if (UInt16IsLargerWrapped(mu16LastHostKeepAliveSendTime, lu16CurrentFrame))
                return;
        }

        CGS_ASSERT_AT(lu16CurrentFrame != KU16_INVALID_FRAME,
            "lu16CurrentFrame != KU16_INVALID_FRAME",
            CGS_ARTIST_FILE, 1278 /* ARTIST 0x82895184 */);
        mu16LastHostKeepAliveSendTime = lu16CurrentFrame;

        NetworkPlayerID liPlayerID = KI_INVALID_PLAYER_ID;
        for (bool lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
             lbHasPlayer;
             lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
            if (lpNetPlayer != 0 && !lpNetPlayer->HasConnectionFailed() &&
                mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(liPlayerID, true, 0))
            {
                SendHostKeepAliveMessage(lpNetPlayer, lu16CurrentFrame);
            }
        }
    }

    // -------------------------------------------------------------------------------
    // Walk every player's received host-migration messages and elect:
    //   lpBestHostKeepAlivePlayerID -- the best host according to received keep-alives, and
    //   lpBestNewHostPlayerID       -- the best new host according to received new-host votes,
    // accumulating that winner's received-clients list into lpaBestReceivedClientsIDs.
    void HostMigrationManager::FindBestHostIDs(NetworkPlayerID* lpBestHostKeepAlivePlayerID,
                                               NetworkPlayerID* lpBestNewHostPlayerID,
                                               NetworkPlayerID* lpaBestReceivedClientsIDs)
    {
        NetworkPlayerID liBestHostKeepAliveID = mHostPlayerID;
        NetworkPlayerID liBestNewHostID       = mHostPlayerID;

        NetworkPlayerID liPlayerID = KI_INVALID_PLAYER_ID;
        for (bool lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
             lbHasPlayer;
             lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
            if (lpNetPlayer == 0)
                continue;

            HostKeepAliveMessage* lpKeepAlive = static_cast<HostKeepAliveMessage*>(
                lpNetPlayer->GetRegisteredRecvMessage(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE));
            NewHostMessage* lpNewHost = static_cast<NewHostMessage*>(
                lpNetPlayer->GetRegisteredRecvMessage(KI_MESSAGE_TYPE_NEW_HOST));

            // A received-and-valid keep-alive nominates this player's reported host.
            bool lbGotKeepAlive = false;
            if (lpKeepAlive->IsMessageValid())
            {
                lpKeepAlive->SetMessageInvalid();
                CGS_ASSERT_AT(!lpKeepAlive->IsMessageValid(), "!IsMessageValid()", CGS_ARTIST_CGSHOSTKEEPALIVEMESSAGE_H_FILE, 128);
                lbGotKeepAlive = true;
            }
            if (lbGotKeepAlive)
            {
                // The keep-alive nominates the SENDING player's own id (X360 reads
                // NetworkPlayer+0x008 = mPlayerID), not a field off the NewHost message.
                const NetworkPlayerID liFoundHostID = liPlayerID;
                CGS_ASSERT_AT(liFoundHostID != KI_INVALID_PLAYER_ID, "lFoundHostID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 322);
                if (ABecomesHostBeforeB(liBestHostKeepAliveID, liFoundHostID))
                    liBestHostKeepAliveID = liFoundHostID;
            }

            // A received new-host vote nominates its new host + received-clients set.
            NetworkPlayerID liReceivedNewHostID = KI_INVALID_PLAYER_ID;
            NetworkPlayerID laReceivedClientsIDs[KI_MAX_PLAYERS];
            if (lpNewHost->Retrieve(&liReceivedNewHostID, laReceivedClientsIDs))
            {
                for (s32 liCheck1 = 1; liCheck1 < KI_MAX_PLAYERS; ++liCheck1)
                {
                    for (s32 liCheck2 = liCheck1 + 1; liCheck2 < KI_MAX_PLAYERS; ++liCheck2)
                    {
                        CGS_ASSERT_AT(laReceivedClientsIDs[liCheck2] == KI_INVALID_PLAYER_ID ||
                                       laReceivedClientsIDs[liCheck1] != laReceivedClientsIDs[liCheck2],
                                   "laReceivedClientsIDs[lnCheck2] == K_INVALID_PLAYER_ID || "
                                   "laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2]", CGS_ARTIST_FILE, 344);
                    }
                }

                if (ABecomesHostBeforeB(liBestNewHostID, liReceivedNewHostID))
                {
                    liBestNewHostID = liReceivedNewHostID;

                    // Copy the received-clients list into the running-best list, appending our
                    // own local player id, then pad the remainder with the invalid sentinel.
                    s32 liIndex2 = 0;
                    while (laReceivedClientsIDs[liIndex2] != KI_INVALID_PLAYER_ID)
                    {
                        lpaBestReceivedClientsIDs[liIndex2] = laReceivedClientsIDs[liIndex2];
                        ++liIndex2;
                        if (liIndex2 >= KI_MAX_PLAYERS)
                        {
                            CGS_FAIL_AT("liIndex2 < KI_MAX_PLAYERS", CGS_ARTIST_FILE, 366);
                            break;
                        }
                    }
                    lpaBestReceivedClientsIDs[liIndex2] = KI_INVALID_PLAYER_ID;

                    NetworkPlayerID liLocalPlayerID = KI_INVALID_PLAYER_ID;
                    const bool lbHasLocal = mpPlayerManager->GetNextLocalPlayerID(&liLocalPlayerID);
                    CGS_ASSERT_AT(lbHasLocal, "mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID)", CGS_ARTIST_FILE, 361);

                    lpaBestReceivedClientsIDs[liIndex2] = liLocalPlayerID;
                    for (s32 liPad = liIndex2 + 1; liPad < KI_MAX_PLAYERS; ++liPad)
                    {
                        CGS_ASSERT_AT(laReceivedClientsIDs[liPad] == KI_INVALID_PLAYER_ID,
                                   "laReceivedClientsIDs[liIndex2] == K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 370);
                        lpaBestReceivedClientsIDs[liPad] = KI_INVALID_PLAYER_ID;
                    }
                }
            }
        }

        *lpBestNewHostPlayerID       = liBestNewHostID;
        *lpBestHostKeepAlivePlayerID = liBestHostKeepAliveID;
        CGS_ASSERT_AT(*lpBestNewHostPlayerID != KI_INVALID_PLAYER_ID,
                   "*lpBestNewHostPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 380);
        CGS_ASSERT_AT(*lpBestHostKeepAlivePlayerID != KI_INVALID_PLAYER_ID,
                   "*lpBestHostKeepAlivePlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 381);
    }

    // -------------------------------------------------------------------------------
    // If the elected new host differs from the current host, broadcast a NewHostMessage to
    // every player that is not already in the elected received-clients set.
    void HostMigrationManager::SendNewHostMessageIfRequired(u16 lu16CurrentFrame,
                                                            NetworkPlayerID liNewHostID,
                                                            NetworkPlayerID* lpaReceivedClientsIDs)
    {
        if (liNewHostID == mHostPlayerID)
            return;

        NetworkPlayerID liPlayerID = KI_INVALID_PLAYER_ID;
        for (bool lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
             lbHasPlayer;
             lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
            if (lpNetPlayer == 0)
                continue;

            // Skip players already in the received-clients set.
            s32 liIndex = 0;
            while (liIndex < KI_MAX_PLAYERS && lpaReceivedClientsIDs[liIndex] != liPlayerID)
                ++liIndex;
            if (liIndex != KI_MAX_PLAYERS)
                continue;

            // DWARF lnCheck1/lnCheck2 (CgsHostMigrationManager.cpp:485/486); every pair is
            // checked (ARTIST 0x82894B18: the outer index starts at 0).
            for (s32 lnCheck1 = 0; lnCheck1 < KI_MAX_PLAYERS - 1; ++lnCheck1)
            {
                for (s32 lnCheck2 = lnCheck1 + 1; lnCheck2 < KI_MAX_PLAYERS; ++lnCheck2)
                {
                    CGS_ASSERT_AT(lpaReceivedClientsIDs[lnCheck2] == KI_INVALID_PLAYER_ID || lpaReceivedClientsIDs[lnCheck1] != lpaReceivedClientsIDs[lnCheck2],
                        "laBestReceivedClientsIDs[lnCheck2] == K_INVALID_PLAYER_ID || " "laBestReceivedClientsIDs[lnCheck1] != laBestReceivedClientsIDs[lnCheck2]",
                        CGS_ARTIST_FILE, 493 /* ARTIST 0x82894B5C */);
                }
            }

            Message* lpMessage = lpNetPlayer->GetRegisteredSendMessage(KI_MESSAGE_TYPE_NEW_HOST);
            static_cast<NewHostMessage*>(lpMessage)->PrepareForSend(lu16CurrentFrame, liNewHostID,
                                                                    lpaReceivedClientsIDs);
        }
    }

    // -------------------------------------------------------------------------------
    // The current host is silent: pick the next host in the election list (or ourselves if we
    // are last), broadcast a NewHostMessage naming it, and adopt it as the new host.
    void HostMigrationManager::FindNextHostAndSend(const CgsSystem::TimerStatus* lpTimerStatus,
                                                   u16 lu16CurrentFrame)
    {
        NetworkPlayerID liLocalPlayerID = KI_INVALID_PLAYER_ID;
        mpPlayerManager->GetNextLocalPlayerID(&liLocalPlayerID);

        // Locate the current host in the election list.
        s32 liHostIndex = 0;
        while (liHostIndex < KI_MAX_PLAYERS && maHostMigrationPlayerIDs[liHostIndex] != mHostPlayerID)
            ++liHostIndex;

        // Scan forward from the host for the first still-connected candidate.
        NetworkPlayerID liNextHostID = mHostPlayerID;
        s32 liIndex = liHostIndex + 1;
        bool lbFoundCandidate = false;
        for (; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            const NetworkPlayerID liCandidate = maHostMigrationPlayerIDs[liIndex];
            if (liCandidate == liLocalPlayerID)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "We are the next player in the list of host migration IDs\n";
                lbFoundCandidate = true;
                liNextHostID = liCandidate;
                break;
            }

            NetworkPlayer* lpCandidate = mpPlayerManager->GetPlayerByID(liCandidate);
            if (lpCandidate != 0)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Network player " << static_cast<s32>(liCandidate)
                                           << " is the next player in the list of host migration IDs\n";
                lbFoundCandidate = true;
                liNextHostID = liCandidate;
                break;
            }
        }

        if (!lbFoundCandidate)
        {
            // No connected successor: migrate the host to ourselves.
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Current host is the last choice - migrating host to me ("
                                       << static_cast<s32>(liLocalPlayerID) << ")\n";
            liNextHostID = liLocalPlayerID;
        }
        else
        {
            CGS_ASSERT_AT(liIndex >= 0,
                "i >= 0",
                CGS_ARTIST_FILE, 562 /* ARTIST 0x82894DA4 */);
        }

        // Broadcast the new-host decision to every connected player. The received-clients list
        // starts with just our local id; everyone else is pending acknowledgement.
        NetworkPlayerID laReceivedClientsIDs[KI_MAX_PLAYERS];
        laReceivedClientsIDs[0] = liLocalPlayerID;
        for (s32 liInit = 1; liInit < KI_MAX_PLAYERS; ++liInit)
            laReceivedClientsIDs[liInit] = KI_INVALID_PLAYER_ID;

        NetworkPlayerID liPlayerID = KI_INVALID_PLAYER_ID;
        for (bool lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
             lbHasPlayer;
             lbHasPlayer = mpPlayerManager->GetNextPlayerID(
                 &liPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(liPlayerID);
            if (lpNetPlayer == 0)
                continue;

            for (s32 liCheck1 = 1; liCheck1 < KI_MAX_PLAYERS; ++liCheck1)
            {
                for (s32 liCheck2 = liCheck1 + 1; liCheck2 < KI_MAX_PLAYERS; ++liCheck2)
                {
                    CGS_ASSERT_AT(laReceivedClientsIDs[liCheck2] == KI_INVALID_PLAYER_ID || laReceivedClientsIDs[liCheck1] != laReceivedClientsIDs[liCheck2],
                        "laReceivedClientsIDs[lnCheck2] == K_INVALID_PLAYER_ID || " "laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2]",
                        CGS_ARTIST_FILE, 605 /* ARTIST 0x82894ED4 */);
                }
            }

            Message* lpMessage = lpNetPlayer->GetRegisteredSendMessage(KI_MESSAGE_TYPE_NEW_HOST);
            static_cast<NewHostMessage*>(lpMessage)->PrepareForSend(lu16CurrentFrame, liNextHostID,
                                                                    laReceivedClientsIDs);
        }

        SetNewHost(liNextHostID, lpTimerStatus, lu16CurrentFrame);
    }

    // -------------------------------------------------------------------------------
    void HostMigrationManager::Update(const CgsSystem::TimerStatus* lpTimerStatus, u16 lu16CurrentFrame)
    {
        // DWARF CgsHostMigrationManager.cpp:634..639: `void Update`, six function-scope locals (the three ids
        // are not initialised: ARTIST stores nothing before FindBestHostIDs; `li r26, 0` for lbChangedHost
        // sits before the host-known test at 0x828999B0).
        NetworkPlayerID laBestReceivedClientsIDs[KI_MAX_PLAYERS];
        NetworkPlayerID lBestKeepAliveHostID;
        NetworkPlayerID lBestNewHostID;
        NetworkPlayerID lNewHostIDToSet;
        NetworkPlayer*  lpHostPlayer;
        bool            lbChangedHost = false;

        if (mHostPlayerID != KI_INVALID_PLAYER_ID)
        {
            // Consume any host keep-alive we received this frame.
            lpHostPlayer = mpPlayerManager->GetPlayerByID(mHostPlayerID);
            if (lpHostPlayer != 0)
            {
                HostKeepAliveMessage* lpHostKeepAliveMsg = static_cast<HostKeepAliveMessage*>(
                    lpHostPlayer->GetRegisteredRecvMessage(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE));
                if (lpHostKeepAliveMsg->Retrieve())
                    mu16LastHostKeepAliveReceivedTime = lu16CurrentFrame;
            }

            // Elect the best host from all received messages.
            FindBestHostIDs(&lBestKeepAliveHostID, &lBestNewHostID, laBestReceivedClientsIDs);

            CGS_ASSERT_AT(lBestKeepAliveHostID != KI_INVALID_PLAYER_ID,
                "lBestKeepAliveHostID != K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 669 /* ARTIST 0x82899A2C */);
            CGS_ASSERT_AT(lBestNewHostID != KI_INVALID_PLAYER_ID,
                "lBestNewHostID != K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 670 /* ARTIST 0x82899A54 */);

            SendNewHostMessageIfRequired(lu16CurrentFrame, lBestNewHostID, laBestReceivedClientsIDs);

            // The keep-alive winner overrides the new-host winner if it ranks earlier.
            lNewHostIDToSet = lBestNewHostID;
            if (ABecomesHostBeforeB(lBestNewHostID, lBestKeepAliveHostID))
                lNewHostIDToSet = lBestKeepAliveHostID;

            if (ABecomesHostBeforeB(mHostPlayerID, lNewHostIDToSet))
            {
                lbChangedHost = true;
                SetNewHost(lNewHostIDToSet, lpTimerStatus, lu16CurrentFrame);
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "[HOST MIGRATION] Set host to "
                                           << static_cast<s32>(lNewHostIDToSet) << "\n";
            }

            if (lpHostPlayer != 0)
            {
                if (!lbChangedHost)
                {
                    if (!IsHostAlive(lu16CurrentFrame))
                        FindNextHostAndSend(lpTimerStatus, lu16CurrentFrame);
                }
            }
            else
            {
                // We are the host: keep broadcasting our heartbeat.
                UpdateSendingOfHostKeepAliveMessage(lu16CurrentFrame);
            }
        }
    }
} // namespace CgsNetwork
