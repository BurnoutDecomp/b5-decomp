#include "GameShared/GameClasses/Network/Time/CgsSyncTimeBase.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Time\\CgsSyncTimeBase.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (CgsNetwork::SyncTimeMessageManager -- the host/client clock-sync message pool).
//
//   Construct                    @ 0x8288A6A0
//   GetPlayerMessageIndex        @ 0x8287D138
//   RegisterMessages             @ 0x8288A830
//   UnregisterMessages           @ 0x8288A9F0
//   PrepareSyncTimeMessageToSend @ 0x8288AAE8
//   SwitchMode                   @ 0x8288AC18
//
// Owning header: CgsSyncTimeBase.h. Every member is touched by name; the X360 byte
// offsets in the asm (e.g. the 0x38-byte SyncTimeMessage stride, meMessageMode @ +0x32C)
// are the platform layout the natively-laid-out C++ struct stands in for.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\Time\\CgsSyncTimeBase.cpp".

namespace CgsNetwork
{
    // -------------------------------------------------------------------------------
    // Only the embedded messages' own constructors run (vtable, zeroed times); Construct
    // seeds the rest.
    SyncTimeMessageManager::SyncTimeMessageManager()
    {
    }

    // -------------------------------------------------------------------------------
    // Reset both messages of every slot, free the slot and put the manager in the idle
    // mode. Each message's Construct is inline in the loop.
    void SyncTimeMessageManager::Construct()
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            mSyncMessageToSend[liPlayerIndex].Construct();
            mSyncMessageToReceive[liPlayerIndex].Construct();
            mNetworkPlayerID[liPlayerIndex] = KI_INVALID_PLAYER_ID;
        }

        meMessageMode = E_MESSAGE_MODE_NONE;
    }

    // -------------------------------------------------------------------------------
    // The same reset as Construct.
    void SyncTimeMessageManager::Destruct()
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            mSyncMessageToSend[liPlayerIndex].Construct();
            mSyncMessageToReceive[liPlayerIndex].Construct();
            mNetworkPlayerID[liPlayerIndex] = KI_INVALID_PLAYER_ID;
        }

        meMessageMode = E_MESSAGE_MODE_NONE;
    }

    // -------------------------------------------------------------------------------
    // Hand out the first receive slot whose message is pending. Retrieve consumes it,
    // so the callers' drain loops terminate.
    bool SyncTimeMessageManager::GetNextRecievedMessage(SyncTimeMessage** lppMessage)
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            if (mSyncMessageToReceive[liPlayerIndex].IsMessageValid())
            {
                *lppMessage = &mSyncMessageToReceive[liPlayerIndex];
                return true;
            }
        }

        *lppMessage = 0;
        return false;
    }

    // -------------------------------------------------------------------------------
    // Find the slot a given player id occupies, or -1 if the player is not registered.
    s32 SyncTimeMessageManager::GetPlayerMessageIndex(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(lPlayerID != KI_INVALID_PLAYER_ID,
            "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 246 /* ARTIST 0x8287D164 */);


        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            if (mNetworkPlayerID[liPlayerIndex] == lPlayerID)
            {
                return liPlayerIndex;
            }
        }

        return -1;
    }

    // -------------------------------------------------------------------------------
    // Claim a free slot for a newly-connecting player. Returns the slot index, or -1 if
    // the pool is exhausted.
    s32 SyncTimeMessageManager::AddNewPlayer(NetworkPlayerID lPlayerID)
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            if (mNetworkPlayerID[liPlayerIndex] == KI_INVALID_PLAYER_ID)
            {
                mNetworkPlayerID[liPlayerIndex] = lPlayerID;
                return liPlayerIndex;
            }
        }

        return -1;
    }

    // -------------------------------------------------------------------------------
    // Register this manager's sync-time send/receive messages for a player and claim a
    // slot for it.
    bool SyncTimeMessageManager::RegisterMessages(NetworkPlayer* lpPlayer)
    {
        if (lpPlayer != 0)
        {
            s32 liMessageIndex;     // DWARF CgsSyncTimeBase.cpp:102
            CGS_ASSERT_AT(!lpPlayer->IsMessageTypeRegistered(KI_E_MESSAGE_TYPE_SYNC_TIME),
                       "!lpPlayer->IsMessageTypeRegistered( E_MESSAGE_TYPE_SYNC_TIME )", CGS_ARTIST_FILE, 105);
            CGS_ASSERT_AT(GetPlayerMessageIndex(lpPlayer->GetPlayerID()) == -1,
                       "GetPlayerMessageIndex( lpPlayer->GetPlayerID() ) == -1", CGS_ARTIST_FILE, 106);

            // AddNewPlayer is inlined (the slot scan and the store sit in the body); both asserts
            // survive in the code (0x8288A914 `bge`, 0x8288A968 `blt`), lines 109 / 110 (0x6D / 0x6E).
            liMessageIndex = AddNewPlayer(lpPlayer->GetPlayerID());
            CGS_ASSERT_STREAM_AT(liMessageIndex >= 0, "Ran out of sync time messages to use\n", CGS_ARTIST_FILE, 109);
            CGS_ASSERT_STREAM_AT(liMessageIndex < KI_MAX_SYNC_PLAYERS, "Got too many messages?\n", CGS_ARTIST_FILE, 110);

            lpPlayer->RegisterMessageType(KI_E_MESSAGE_TYPE_SYNC_TIME,
                                          sizeof(SyncTimeMessage),
                                          &mSyncMessageToSend[liMessageIndex],
                                          &mSyncMessageToReceive[liMessageIndex],
                                          0,
                                          0,
                                          0);
        }

        return true;
    }

    // -------------------------------------------------------------------------------
    // Tear down a player's sync-time registration and free its slot.
    bool SyncTimeMessageManager::UnregisterMessages(NetworkPlayer* lpPlayer)
    {
        if (lpPlayer != 0)
        {
            CGS_ASSERT_STREAM_AT(lpPlayer->IsMessageTypeRegistered(KI_E_MESSAGE_TYPE_SYNC_TIME),
                "Trying to unregister sync time message that's not registered\n", CGS_ARTIST_FILE, 138);

            lpPlayer->UnRegisterMessageType(KI_E_MESSAGE_TYPE_SYNC_TIME);

            const s32 liPlayerIndex = GetPlayerMessageIndex(lpPlayer->GetPlayerID());

            mSyncMessageToSend[liPlayerIndex].SetMessageInvalid();
            mSyncMessageToReceive[liPlayerIndex].SetMessageInvalid();
            mNetworkPlayerID[liPlayerIndex] = KI_INVALID_PLAYER_ID;
        }

        return true;
    }

    // -------------------------------------------------------------------------------
    // Fill in and queue the outgoing sync-time message for the appropriate slot. When
    // acting as host the slot is keyed by the client id; as a client it is keyed by the
    // host id.
    void SyncTimeMessageManager::PrepareSyncTimeMessageToSend(u16 lu16FrameNum,
                                                              CgsSystem::Time lClientSendTime,
                                                              CgsSystem::Time lHostTime,
                                                              NetworkPlayerID  lHostPlayerID,
                                                              NetworkPlayerID  lClientPlayerID)
    {
        // DWARF lists only liMessageIndex (CgsSyncTimeBase.cpp:171): the slot is indexed afresh at each use
        // (ARTIST 0x8288AB34 / 0x8288AB4C), and the mode test is a compare chain (0x8288AB10 / 0x8288AB20).
        NetworkPlayerID lLookupPlayerID;
        if (meMessageMode == E_MESSAGE_MODE_HOST)
        {
            lLookupPlayerID = lClientPlayerID;
        }
        else if (meMessageMode == E_MESSAGE_MODE_CLIENT)
        {
            lLookupPlayerID = lHostPlayerID;
        }
        else
        {
            CGS_FAIL_STREAM_AT("Sync time Message Manager in state none", CGS_ARTIST_FILE, 183);
            return;
        }

        const s32 liMessageIndex = GetPlayerMessageIndex(lLookupPlayerID);

        if (!mSyncMessageToSend[liMessageIndex].IsMessageValid())
        {
            mSyncMessageToSend[liMessageIndex].Prepare(lClientPlayerID, lClientSendTime, lHostPlayerID, lHostTime);
            mSyncMessageToSend[liMessageIndex].PrepareForSend(KI_E_MESSAGE_TYPE_SYNC_TIME, lu16FrameNum);
        }
    }

    // -------------------------------------------------------------------------------
    // Move this manager into a new host/client/none mode and clear the queued/valid
    // state on every live slot so nothing stale is sent under the new role.
    void SyncTimeMessageManager::SwitchMode(EMessageMode leMessageMode)
    {
        CGS_ASSERT_AT(leMessageMode >= 0,
            "leMessageMode >= 0", CGS_ARTIST_FILE, 305 /* ARTIST 0x8288AC44 */);
        CGS_ASSERT_AT(leMessageMode <= E_MESSAGE_MODE_NONE,
            "leMessageMode <= E_MESSAGE_MODE_NONE", CGS_ARTIST_FILE, 306 /* ARTIST 0x8288AC68 */);


        meMessageMode = leMessageMode;

        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_SYNC_PLAYERS; ++liPlayerIndex)
        {
            if (mNetworkPlayerID[liPlayerIndex] != KI_INVALID_PLAYER_ID)
            {
                mSyncMessageToSend[liPlayerIndex].SetMessageInvalid();
                mSyncMessageToReceive[liPlayerIndex].SetMessageInvalid();
            }
        }
    }
} // namespace CgsNetwork
