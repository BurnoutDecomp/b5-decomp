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
    void HostMigrationManager::RemovePlayer(NetworkPlayerID lPlayerID)
    {
        // DWARF CgsHostMigrationManager.cpp:780..: locals liArrayIndex (:782), liNumEntriesToMove (:793),
        // lLocalPlayerID (:817).
        s32 liArrayIndex;
        CGS_ASSERT_AT(lPlayerID != KI_INVALID_PLAYER_ID, "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 784);

        // Find the player in the election list and compact the gap. A player missing from
        // the list still has its messages unregistered below.
        for (liArrayIndex = 0; liArrayIndex < KI_MAX_PLAYERS; ++liArrayIndex)
        {
            if (maHostMigrationPlayerIDs[liArrayIndex] == lPlayerID)
            {
                if (liArrayIndex < KI_MAX_PLAYERS - 1)
                {
                    s32 liNumEntriesToMove = (KI_MAX_PLAYERS - 1) - liArrayIndex;
                    CGS_ASSERT_AT(liNumEntriesToMove > 0, "liNumEntriesToMove > 0", CGS_ARTIST_FILE, 794);
                    memmove(&maHostMigrationPlayerIDs[liArrayIndex],
                            &maHostMigrationPlayerIDs[liArrayIndex + 1],
                            sizeof(NetworkPlayerID) * static_cast<size_t>(liNumEntriesToMove));
                }

                if (mHostPlayerID == lPlayerID)
                {
                    mHostPlayerID = KI_INVALID_PLAYER_ID;
                    mpPlayerManager->SetHostPlayerID(KI_INVALID_PLAYER_ID);
                }
                maHostMigrationPlayerIDs[KI_MAX_PLAYERS - 1] = KI_INVALID_PLAYER_ID;
                break;
            }
        }
        CGS_ASSERT_AT(liArrayIndex < KI_MAX_PLAYERS, "liArrayIndex < KI_MAX_PLAYERS", CGS_ARTIST_FILE, 815);

        // Only unregister the per-player messages for remote players (the local player never
        // registered any).
        NetworkPlayerID lLocalPlayerID = KI_INVALID_PLAYER_ID;
        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        if (lPlayerID != lLocalPlayerID)
            UnregisterMessages(lPlayerID);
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
    // DWARF CgsHostMigrationManager.cpp:401 (local lpMessage :403). The PS3 build keeps it out of line (DecFIGS
    // 0xC02F7C, called from FindNextHostAndSend and SendNewHostMessageIfRequired); ARTIST's unity inlines it at both
    // callers and keeps no standalone copy. Its assert (PS3 line 405) is dropped there with the caller's null test.
    void HostMigrationManager::SendNewHostMessage(NetworkPlayer* lpNetPlayer, u16 lu16CurrentFrame,
                                                  NetworkPlayerID lNewHostPlayerID,
                                                  NetworkPlayerID* laClientIDs)
    {
        CGS_ASSERT_AT(lpNetPlayer != 0,
            "lpNetPlayer", CGS_ARTIST_FILE, 405);

        Message* lpMessage = lpNetPlayer->GetRegisteredSendMessage(KI_MESSAGE_TYPE_NEW_HOST);
        static_cast<NewHostMessage*>(lpMessage)->PrepareForSend(lu16CurrentFrame, lNewHostPlayerID, laClientIDs);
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
                                               NetworkPlayerID* laBestReceivedClientsIDs)
    {
        // DWARF CgsHostMigrationManager.cpp:287..: function-scope locals laReceivedClientsIDs, lBestKeepAliveHostID,
        // lBestNewHostID, lFoundHostID, lpHostKeepAliveMessage, lpNewHostMessage, liIndex2, lPlayerID; lpNetPlayer in
        // the player block (:306); lnCheck1 / lnCheck2 (:336 / :337); lLocalPlayerID (:360).
        NetworkPlayerID laReceivedClientsIDs[KI_MAX_PLAYERS];
        NetworkPlayerID lBestKeepAliveHostID = mHostPlayerID;
        NetworkPlayerID lBestNewHostID       = mHostPlayerID;
        NetworkPlayerID lFoundHostID         = KI_INVALID_PLAYER_ID;
        HostKeepAliveMessage* lpHostKeepAliveMessage;
        NewHostMessage* lpNewHostMessage;
        s32 liIndex2;
        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;

        if (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            do
            {
                NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
                if (lpNetPlayer != 0)
                {
                    lpHostKeepAliveMessage = static_cast<HostKeepAliveMessage*>(
                        lpNetPlayer->GetRegisteredRecvMessage(KI_MESSAGE_TYPE_HOST_KEEP_ALIVE));
                    lpNewHostMessage = static_cast<NewHostMessage*>(
                        lpNetPlayer->GetRegisteredRecvMessage(KI_MESSAGE_TYPE_NEW_HOST));

                    // A received-and-valid keep-alive nominates the sending player (ARTIST 0x828947CC: the
                    // NetworkPlayer's own id, DWARF's inlined NetworkPlayer::GetPlayerID).
                    // Retrieve is header-inline in DWARF (CgsHostKeepAliveMessage.h:120); its own assert (header line
                    // 128, ARTIST 0x8289479C) fires once inside it, so no copy of it stands here.
                    if (lpHostKeepAliveMessage->Retrieve())
                    {
                        lFoundHostID = lpNetPlayer->GetPlayerID();
                        CGS_ASSERT_AT(lFoundHostID != KI_INVALID_PLAYER_ID, "lFoundHostID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 322);
                        if (ABecomesHostBeforeB(lBestKeepAliveHostID, lFoundHostID))
                            lBestKeepAliveHostID = lFoundHostID;
                    }

                    // A received new-host vote nominates its new host + received-clients set.
                    if (lpNewHostMessage->Retrieve(&lFoundHostID, laReceivedClientsIDs))
                    {
                        for (s32 lnCheck1 = 0; lnCheck1 < KI_MAX_PLAYERS - 1; ++lnCheck1)
                        {
                            for (s32 lnCheck2 = lnCheck1 + 1; lnCheck2 < KI_MAX_PLAYERS; ++lnCheck2)
                            {
                                CGS_ASSERT_AT(laReceivedClientsIDs[lnCheck2] == KI_INVALID_PLAYER_ID ||
                                               laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2],
                                           "laReceivedClientsIDs[lnCheck2] == K_INVALID_PLAYER_ID || "
                                           "laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2]", CGS_ARTIST_FILE, 344);
                            }
                        }

                        if (ABecomesHostBeforeB(lBestNewHostID, lFoundHostID))
                        {
                            lBestNewHostID = lFoundHostID;

                            // Copy the received-clients list into the running-best list up to its terminator, put
                            // our own local player id in the terminator's place, then pad the remainder with the
                            // invalid id (DWARF :355..:371).
                            for (liIndex2 = 0; liIndex2 < KI_MAX_PLAYERS; ++liIndex2)
                            {
                                laBestReceivedClientsIDs[liIndex2] = laReceivedClientsIDs[liIndex2];
                                // The terminator test reads the element just stored (ARTIST 0x828948D4 loads the
                                // received id once, compares it and stores it; the loop steps the best-list pointer).
                                if (laBestReceivedClientsIDs[liIndex2] == KI_INVALID_PLAYER_ID)
                                {
                                    NetworkPlayerID lLocalPlayerID = KI_INVALID_PLAYER_ID;
                                    CGS_ASSERT_AT(mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID), "mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID)", CGS_ARTIST_FILE, 361);
                                    laBestReceivedClientsIDs[liIndex2] = lLocalPlayerID;
                                    break;
                                }
                            }
                            CGS_ASSERT_AT(liIndex2 < KI_MAX_PLAYERS, "liIndex2 < KI_MAX_PLAYERS", CGS_ARTIST_FILE, 366);
                            for (; liIndex2 < KI_MAX_PLAYERS; ++liIndex2)
                            {
                                CGS_ASSERT_AT(laReceivedClientsIDs[liIndex2] == KI_INVALID_PLAYER_ID,
                                           "laReceivedClientsIDs[liIndex2] == K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 370);
                                laBestReceivedClientsIDs[liIndex2] = KI_INVALID_PLAYER_ID;
                            }
                        }
                    }
                }
            }
            while (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED));
        }

        *lpBestNewHostPlayerID       = lBestNewHostID;
        *lpBestHostKeepAlivePlayerID = lBestKeepAliveHostID;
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

            SendNewHostMessage(lpNetPlayer, lu16CurrentFrame, liNewHostID, lpaReceivedClientsIDs);
        }
    }

    // -------------------------------------------------------------------------------
    // The current host is silent: pick the next host in the election list (or ourselves if we
    // are last), broadcast a NewHostMessage naming it, and adopt it as the new host.
    void HostMigrationManager::FindNextHostAndSend(const CgsSystem::TimerStatus* lpTimerStatus,
                                                   u16 lu16CurrentFrame)
    {
        // DWARF CgsHostMigrationManager.cpp:517..: function-scope locals laReceivedClientsIDs, lNewHostIDToSet,
        // lpClientPlayer, i, liIndex, lLocalPlayerID, lPlayerID; lpNetworkPlayer in the scan block (:543);
        // lnCheck1 / lnCheck2 in the assert loops (:597 / :598).
        NetworkPlayerID laReceivedClientsIDs[KI_MAX_PLAYERS];
        NetworkPlayerID lNewHostIDToSet;
        NetworkPlayer*  lpClientPlayer;
        s32             i;
        s32             liIndex;
        NetworkPlayerID lLocalPlayerID = KI_INVALID_PLAYER_ID;
        NetworkPlayerID lPlayerID;

        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);

        // Locate the current host in the election list.
        for (i = 0; i < KI_MAX_PLAYERS; ++i)
        {
            if (maHostMigrationPlayerIDs[i] == mHostPlayerID)
                break;
        }

        // Scan forward from the host for the first candidate that is us or is still connected.
        for (liIndex = i + 1; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            if (maHostMigrationPlayerIDs[liIndex] == lLocalPlayerID)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "We are the next player in the list of host migration IDs\n";
                break;
            }

            NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(maHostMigrationPlayerIDs[liIndex]);
            if (lpNetworkPlayer != 0)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Network player "
                                           << lpNetworkPlayer->GetName()
                                           << " is the next player in the list of host migration IDs\n";
                break;
            }
        }

        if (liIndex < KI_MAX_PLAYERS)
        {
            CGS_ASSERT_AT(liIndex >= 0,
                "i >= 0",
                CGS_ARTIST_FILE, 562 /* ARTIST 0x82894D90 */);
            lNewHostIDToSet = maHostMigrationPlayerIDs[liIndex];
        }
        else
        {
            // No connected successor: migrate the host to ourselves.
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Current host is the last choice - migrating host to me ("
                                       << static_cast<s32>(lLocalPlayerID) << ")\n";
            lNewHostIDToSet = lLocalPlayerID;
        }

        // Broadcast the new-host decision to every connected player. The received-clients list
        // starts with just our local id; everyone else is pending acknowledgement.
        laReceivedClientsIDs[0] = lLocalPlayerID;
        for (i = 1; i < KI_MAX_PLAYERS; ++i)
            laReceivedClientsIDs[i] = KI_INVALID_PLAYER_ID;

        lPlayerID = KI_INVALID_PLAYER_ID;
        if (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            do
            {
                lpClientPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
                if (lpClientPlayer != 0)
                {
                    // The outer index starts at 0 (ARTIST 0x82894E98: the pair test begins with element 0).
                    for (s32 lnCheck1 = 0; lnCheck1 < KI_MAX_PLAYERS - 1; ++lnCheck1)
                    {
                        for (s32 lnCheck2 = lnCheck1 + 1; lnCheck2 < KI_MAX_PLAYERS; ++lnCheck2)
                        {
                            CGS_ASSERT_AT(laReceivedClientsIDs[lnCheck2] == KI_INVALID_PLAYER_ID || laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2],
                                "laReceivedClientsIDs[lnCheck2] == K_INVALID_PLAYER_ID || " "laReceivedClientsIDs[lnCheck1] != laReceivedClientsIDs[lnCheck2]",
                                CGS_ARTIST_FILE, 605 /* ARTIST 0x82894ED4 */);
                        }
                    }

                    SendNewHostMessage(lpClientPlayer, lu16CurrentFrame, lNewHostIDToSet, laReceivedClientsIDs);
                }
            }
            while (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED));
        }

        SetNewHost(lNewHostIDToSet, lpTimerStatus, lu16CurrentFrame);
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
