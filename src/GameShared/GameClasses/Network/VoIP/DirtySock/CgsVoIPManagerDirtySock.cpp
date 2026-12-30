#include "GameShared/GameClasses/Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Network/CgsNetworkManager.h"
#include "GameShared/GameClasses/Network/CgsNetworkUtils.h"
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"   // mNetStreamLogChannelOutput (0x82F335C8)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/X360/CgsServerInterfaceGamesX360.h"
#include "GameSource/Resource/BrnResourceAllocator.h"   // BrnResource::GetAvailableMemory (Prepare's memory log)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::VoIPClient::operator=        @ 0x82893618
//   CgsNetwork::VoIPManager::GetRegisteredTalker    @ 0x8287E4D8
//   CgsNetwork::VoIPManager::DisableCommsWithPlayer @ 0x828937B8
//   CgsNetwork::VoIPManager::EnableAllComms         @ 0x82893868
//
// The Voip* entry points (voice ref, headset flags, speaker / microphone routing)
// come from voip.h through the manager's header. The mute-list query is a
// platform call: the XDK declares it, so there is no local extern "C" copy
// (a re-declaration with other parameter types collided with <xtl.h> once the
// network sources compile as CgsNetworkUnity).
#include <xtl.h>   // XUserMuteListQuery


// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.cpp".

namespace CgsNetwork
{
    // ---- VoIPClient::operator= @ 0x82893618 -----------------------------------
    //
    // The X360 codegen is the compiler-synthesised memberwise copy-assignment:
    // the scalar prefix (mPlayerID/miConnectionID/mbIsBlocked plus the +9 byte)
    // followed by the two HeadsetStatusMessage members copied field-for-field
    // through the Message base. The reconstruction assigns each member by name.
    VoIPClient& VoIPClient::operator=(const VoIPClient& arOther)
    {
        mPlayerID       = arOther.mPlayerID;
        miConnectionID  = arOther.miConnectionID;
        mbIsBlocked     = arOther.mbIsBlocked;
        mbCanTalk       = arOther.mbCanTalk;
        mHeadsetSendMsg = arOther.mHeadsetSendMsg;
        mHeadsetRecMsg  = arOther.mHeadsetRecMsg;
        return *this;
    }

    // ---- GetRegisteredTalker @ 0x8287E4D8 -------------------------------------
    //
    // Linear-scan the seven-entry maRegisteredTalkers array for the talker whose
    // mPlayerID matches liPlayerID. On a hit return &maRegisteredTalkers[i]; if
    // the scan exhausts all seven slots, fire the assert and return null.
    //
    // The X360 loop walks a raw pointer from (this+0x18) in 0x54-byte strides,
    // comparing the word at each slot's +0 (mPlayerID) against liPlayerID; the
    // matched address it returns is (this + 0x18 + 0x54*i), i.e. &maRegisteredTalkers[i].
    VoIPClient* VoIPManager::GetRegisteredTalker(VoIPNetworkPlayerID liPlayerID)
    {
        for (s32 liIndex = 0; liIndex < 7; ++liIndex)
        {
            if (maRegisteredTalkers[liIndex].mPlayerID == liPlayerID)
                return &maRegisteredTalkers[liIndex];
        }

        CGS_FAIL_STREAM_AT("Failed to find registered talker\n", CGS_ARTIST_FILE, 947);
        return 0;
    }

    // ---- DisableCommsWithPlayer @ 0x828937B8 ----------------------------------
    //
    // Find the talker for liPlayerID, clear its mbCanTalk flag, then mute the
    // player: route the speaker to their connection mask and mute the microphone
    // toward them (the mic is only fed the mask when the local player actually has
    // a headset, otherwise 0 -- i.e. we never transmit if we have no mic).
    //
    // The X360 code forwards this function's r4 (liPlayerID) straight into
    // GetRegisteredTalker; if no talker is found (or on the mpVoiceRef assert
    // path) it returns that null result unchanged.
    void VoIPManager::DisableCommsWithPlayer(VoIPNetworkPlayerID liPlayerID)
    {
        VoIPClient* lpTalker = GetRegisteredTalker(liPlayerID);
        if (lpTalker)
        {
            lpTalker->mbCanTalk = false;
            if (mpVoiceRef)
            {
                u32 lu32ConnectionMask = GetConnectionMask();
                CGS_ASSERT_AT(mpVoiceRef,
                    "mpVoiceRef",
                    CGS_ARTIST_FILE, 976 /* ARTIST 0x82893820 */);

                VoipSpeaker(mpVoiceRef, lu32ConnectionMask);

                // ARTIST 0x82893834..0x8289384C reads the headset flag, then the voice ref, after
                // VoipSpeaker (the same order as EnableAllComms 0x828938F0..0x82893908).
                const bool lbHasHeadset = mbLocalPlayerHasHeadset;
                VoipRefT* lpVoiceRef = mpVoiceRef;
                u32 lu32MicMask = 0;
                if (lbHasHeadset)
                    lu32MicMask = lu32ConnectionMask;
                VoipMicrophone(lpVoiceRef, lu32MicMask);
            }
        }
    }

    // ---- EnableAllComms @ 0x82893868 ------------------------------------------
    //
    // Re-enable voice for every registered talker: set mbCanTalk on all seven
    // slots, then (if voice is up) restore full speaker + headset-gated microphone
    // routing to the current connection mask.
    void VoIPManager::EnableAllComms()
    {
        for (s32 liIndex = 0; liIndex < 7; ++liIndex)
            maRegisteredTalkers[liIndex].mbCanTalk = true;

        if (mpVoiceRef)
        {
            u32 lu32ConnectionMask = GetConnectionMask();
            CGS_ASSERT_AT(mpVoiceRef,
                "mpVoiceRef",
                CGS_ARTIST_FILE, 1041 /* ARTIST 0x828938DC */);

            VoipSpeaker(mpVoiceRef, lu32ConnectionMask);

            // ARTIST 0x828938F0..0x82893908 reads both inputs after VoipSpeaker.
            const bool lbHasHeadset = mbLocalPlayerHasHeadset;
            VoipRefT* lpVoiceRef = mpVoiceRef;
            u32 lu32MicMask = 0;
            if (lbHasHeadset)
                lu32MicMask = lu32ConnectionMask;
            VoipMicrophone(lpVoiceRef, lu32MicMask);
        }
    }

    // ---------------------------------------------------------------------------
    // The talker slots, the headset-status message type registered with each remote
    // player, the two VoipControl selectors ('port' and 'plvl' as four-character
    // codes). The VoipLocal flag bits are the SDK's VOIP_LOCAL_HEADSETOK / VOIP_LOCAL_TALKING
    // (voip.h, int constants: UpdateLocalPlayer's tests are signed, ARTIST cmpwi 0x82899158).
    static const s32 KI_NUM_TALKERS                   = 7;
    // (message type: EMessageType's E_MESSAGE_TYPE_HEADSET_STATUS, MessageTypes.h)
    static const s32 KI_VOIP_CONTROL_PORT             = 0x706F7274;
    static const s32 KI_VOIP_CONTROL_VOLUME           = 0x706C766C;

    // ---- Construct / Destruct (DWARF :71, :94) ----------------------------------
    // Inline on the console (the network manager's Construct and Destruct carry the
    // copies). Construct latches the owner, clears the service pointers and the controller
    // port, sets the volume to 100 percent, then resets the talkers.
    void VoIPManager::Construct(NetworkManager* lpNetworkManager)
    {
        mpNetworkManager              = lpNetworkManager;
        miControllerPort              = 0;
        mpTimeManager                 = 0;
        mpPlayerManager               = 0;
        miVoipVolumePercent           = 100;
        mbGameIsHandlingHeadsetStatus = false;
        ClearData();
    }

    void VoIPManager::Destruct()
    {
        mbGameIsHandlingHeadsetStatus = false;
        ClearData();
    }

    // ---- ClearData --------------------------------------------------------------
    // No voice ref, no local headset state, unprepared, and every talker slot free
    // with both headset messages reset. The blocked flag is left alone.
    // DWARF lists only liIndex, and the PS3 build indexes the array anew for each member (0xBE1524).
    // `inline`: ARTIST's NetworkManager::Construct (0x8289B340) keeps its zero in r30 across the call (0x8289B434)
    // although this body, compiled before it, leaves r4 alone; the compiler does that when the linker may pick
    // another copy. The PS3 build holds inline functions among ordinary ones, so its place there (0xBE14C0) is no objection.
    inline void VoIPManager::ClearData()
    {
        mpVoiceRef              = 0;
        mbIsVoiceAllowed        = false;
        mbLocalPlayerHasHeadset = false;
        mbIsLocalPlayerInGame   = false;
        mbIsChatRestricted      = false;
        meVoIPOutput            = E_NETWORK_HEADSET_OUTPUT_MODE_COUNT;
        mu8HeadsetStatus        = E_NETWORK_HEADSET_PLAYER_STATUS_NONE;
        meStatus                = E_VOIP_MANAGER_STATUS_UNPREPARED;

        s32 liIndex;   // DWARF CgsVoIPManagerDirtySock.cpp:113
        for (liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            maRegisteredTalkers[liIndex].mPlayerID      = K_INVALID_PLAYER_ID;
            maRegisteredTalkers[liIndex].miConnectionID = -1;
            maRegisteredTalkers[liIndex].mHeadsetSendMsg.Construct();
            maRegisteredTalkers[liIndex].mHeadsetRecMsg.Construct();
            maRegisteredTalkers[liIndex].mbCanTalk      = true;
        }
    }

    // ---- Prepare ----------------------------------------------------------------
    // Latch the session services, fetch the voice ref once, and hand it the active
    // controller port. Ready only when the voice layer accepts the port.
    bool VoIPManager::Prepare(PlayerManager* lpPlayerManager, TimeManager* lpTimeManager,
                              ServerInterface* lpServerInterface, BuddyManagerBase* lpBuddyManager,
                              bool lbIsVoiceAllowed)
    {
        mpPlayerManager               = lpPlayerManager;
        mpTimeManager                 = lpTimeManager;
        mpServerInterface             = lpServerInterface;
        mpBuddyManager                = lpBuddyManager;
        mbIsVoiceAllowed              = lbIsVoiceAllowed;
        mbIsLocalPlayerInGame         = false;
        mbGameIsHandlingHeadsetStatus = false;

        if (mpVoiceRef == 0)
        {
            // ARTIST 0x8287E0AC..0x8287E144: the available memory goes to the network log channel
            // before and after the voice ref is fetched.
            ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "(0) Available memory = "
                << BrnResource::GetAvailableMemory() << "\n";
            mpVoiceRef = VoipGetRef();
            ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "(1) Available memory = "
                << BrnResource::GetAvailableMemory() << "\n";
        }

        if (VoipControl(mpVoiceRef, KI_VOIP_CONTROL_PORT, mpNetworkManager->GetActiveControllerPort()) == 0)
        {
            return false;
        }

        meStatus = E_VOIP_MANAGER_STATUS_READY;
        return true;
    }

    // ---- Release ----------------------------------------------------------------
    // Disconnect and unregister every talker, shut the voice layer down and go back
    // to unprepared.
    bool VoIPManager::Release()
    {
        for (s32 liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            if (maRegisteredTalkers[liIndex].mPlayerID == K_INVALID_PLAYER_ID)
            {
                continue;
            }

            if (maRegisteredTalkers[liIndex].miConnectionID != -1)
            {
                VoipDisconnect(mpVoiceRef, maRegisteredTalkers[liIndex].miConnectionID);
            }

            UnregisterMessage(maRegisteredTalkers[liIndex].mPlayerID);
            maRegisteredTalkers[liIndex].miConnectionID = -1;
            maRegisteredTalkers[liIndex].mPlayerID      = K_INVALID_PLAYER_ID;
            maRegisteredTalkers[liIndex].mbCanTalk      = true;

        }

        if (mpVoiceRef != 0)
        {
            VoipShutdown(mpVoiceRef);
            mpVoiceRef = 0;
        }

        meStatus                      = E_VOIP_MANAGER_STATUS_UNPREPARED;
        mbIsLocalPlayerInGame         = false;
        mbGameIsHandlingHeadsetStatus = false;
        return true;
    }

    // ---- Update -----------------------------------------------------------------
    void VoIPManager::Update(bool lbAreWePlaying)
    {
        if (meStatus == E_VOIP_MANAGER_STATUS_UNPREPARED)
        {
            return;
        }

        CGS_ASSERT_AT(mpVoiceRef,
            "mpVoiceRef", CGS_ARTIST_FILE, 269 /* ARTIST 0x8289B2F4 */);

        UpdateLocalPlayer();
        UpdateHeadsetStatusMessages(lbAreWePlaying);
    }

    // ---- UpdateLocalPlayer ------------------------------------------------------
    // Derive our headset status from the voice layer (none while chat is
    // restricted), publish a change to our menu entry while in game, and re-route the
    // microphone when the headset comes or goes.
    void VoIPManager::UpdateLocalPlayer()
    {
        // DWARF CgsVoIPManagerDirtySock.cpp:287-289: s32 liFlags (ARTIST tests its bits with cmpwi,
        // 0x82899158), leNewHeadsetStatus and lbHasHeadset, declared before the assert.
        s32 liFlags;
        ENetworkHeadsetPlayerStatus leNewHeadsetStatus;
        bool lbHasHeadset;

        CGS_ASSERT_AT(mpVoiceRef,
            "mpVoiceRef",
            CGS_ARTIST_FILE, 293 /* ARTIST 0x82899138 */);

        liFlags = VoipLocal(mpVoiceRef);

        if (!mbIsChatRestricted && (liFlags & VOIP_LOCAL_HEADSETOK) != 0)
        {
            leNewHeadsetStatus = (liFlags & VOIP_LOCAL_TALKING) != 0
                                     ? E_NETWORK_HEADSET_PLAYER_STATUS_TALKING
                                     : E_NETWORK_HEADSET_PLAYER_STATUS_HAS_HEADSET;
        }
        else
        {
            leNewHeadsetStatus = E_NETWORK_HEADSET_PLAYER_STATUS_NONE;
        }

        if (mu8HeadsetStatus != leNewHeadsetStatus)
        {
            mu8HeadsetStatus = static_cast<u8>(leNewHeadsetStatus);

            if (mbIsLocalPlayerInGame)
            {
                NetworkPlayerID lLocalPlayerID = K_INVALID_PLAYER_ID;
                CGS_ASSERT_AT(mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID),
                    "mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID)",
                    CGS_ARTIST_FILE, 329 /* ARTIST 0x828991DC */);
                mpPlayerManager->GetMenuDataByID(lLocalPlayerID)->mu8HeadsetStatus = mu8HeadsetStatus;
            }
        }

        lbHasHeadset = DoesLocalPlayerHaveHeadset();
        if (lbHasHeadset != mbLocalPlayerHasHeadset)
        {
            mbLocalPlayerHasHeadset = lbHasHeadset;

            const u32 luMask = GetConnectionMask();
            // ARTIST 0x82899220..0x82899230 reads both inputs after GetConnectionMask.
            const bool lbHasHeadsetNow = mbLocalPlayerHasHeadset;
            VoipRefT* lpVoiceRef = mpVoiceRef;
            VoipMicrophone(lpVoiceRef, lbHasHeadsetNow ? luMask : 0);
        }
    }

    // ---- UpdateHeadsetStatusMessages --------------------------------------------
    // Unless the game sends headset status itself, queue our status to each player
    // whose round-robin turn it is. Then consume every received status.
    void VoIPManager::UpdateHeadsetStatusMessages(bool lbAreWePlaying)
    {
        s32 liIndex;            // DWARF CgsVoIPManagerDirtySock.cpp:386, :387
        u8  lu8HeadsetStatus;
        if (!mbGameIsHandlingHeadsetStatus)
        {
            CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 396);
            CGS_ASSERT_AT(mpTimeManager, "mpTimeManager", CGS_ARTIST_FILE, 397);

            const u16 lu16FrameCount = mpTimeManager->GetU16FrameCount();

            NetworkPlayerID lPlayerID = K_INVALID_PLAYER_ID;
            while (mpPlayerManager->GetNextPlayerID(&lPlayerID, PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
            {
                if (mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lPlayerID, lbAreWePlaying, 0))
                {
                    liIndex = GetIndexFromID(lPlayerID);
                    maRegisteredTalkers[liIndex].mHeadsetSendMsg.PrepareForSend(lu16FrameCount, mu8HeadsetStatus);
                }
            }
        }

        for (liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            if (maRegisteredTalkers[liIndex].mPlayerID != K_INVALID_PLAYER_ID)
            {
                if (maRegisteredTalkers[liIndex].mHeadsetRecMsg.Retrieve(&lu8HeadsetStatus))
                {
                    HandleReceivedHeadsetStatus(maRegisteredTalkers[liIndex].mPlayerID,
                                                static_cast<ENetworkHeadsetPlayerStatus>(lu8HeadsetStatus));
                }
            }
        }
    }

    // ---- HandleReceivedHeadsetStatus --------------------------------------------
    // Show a remote player's headset status on their menu entry. A talking player we
    // have muted (or any talker while chat is restricted) shows as merely having a
    // headset.
    void VoIPManager::HandleReceivedHeadsetStatus(VoIPNetworkPlayerID lPlayerID,
                                                  ENetworkHeadsetPlayerStatus leHeadsetStatus)
    {
        NetworkPlayer* lpNetPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetPlayer == 0)
        {
            return;
        }

        if (leHeadsetStatus == E_NETWORK_HEADSET_PLAYER_STATUS_TALKING)
        {
            const s32 liControllerPort = mpNetworkManager->GetActiveControllerPort();

            u64 luXUID;
            static_cast<ServerInterfaceGamesX360*>(mpServerInterface->GetGameComponent())
                ->GetPlayerXUIDByID(lPlayerID, &luXUID);

            s32 lbIsMuted;
            XUserMuteListQuery(static_cast<u32>(liControllerPort), luXUID, &lbIsMuted);

            if (lbIsMuted != 0 || mbIsChatRestricted)
            {
                leHeadsetStatus = E_NETWORK_HEADSET_PLAYER_STATUS_HAS_HEADSET;
            }
        }

        mpPlayerManager->GetMenuDataByID(lPlayerID)->mu8HeadsetStatus = static_cast<u8>(leHeadsetStatus);
    }

    // ---- AddPlayer --------------------------------------------------------------
    // Our own player only marks us in game. A remote player takes a free talker slot
    // (once) and gets its headset-status messages registered.
    bool VoIPManager::AddPlayer(VoIPNetworkPlayerID lPlayerID)
    {
        // DWARF CgsVoIPManagerDirtySock.cpp:495..: the one local is liIndex (:498), shared by both slot scans.
        s32 liIndex;

        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID,
            "lPlayerID != K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 502 /* ARTIST 0x828934E0 */);
        CGS_ASSERT_AT(meStatus != E_VOIP_MANAGER_STATUS_UNPREPARED,
            "meStatus != E_VOIP_MANAGER_STATUS_UNPREPARED",
            CGS_ARTIST_FILE, 503 /* ARTIST 0x82893508 */);
        CGS_ASSERT_AT(mpVoiceRef,
            "mpVoiceRef",
            CGS_ARTIST_FILE, 504 /* ARTIST 0x82893530 */);

        if (!mpPlayerManager->IsLocalPlayer(lPlayerID))
        {
            for (liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
            {
                if (maRegisteredTalkers[liIndex].mPlayerID == lPlayerID)
                    return true;
            }

            for (liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
            {
                if (maRegisteredTalkers[liIndex].mPlayerID == K_INVALID_PLAYER_ID)
                {
                    maRegisteredTalkers[liIndex].mPlayerID      = lPlayerID;
                    maRegisteredTalkers[liIndex].miConnectionID = -1;
                    maRegisteredTalkers[liIndex].mbCanTalk      = true;
                    break;
                }
            }
            CGS_ASSERT_AT(liIndex < KI_NUM_TALKERS,
                "liIndex < KI_MAX_NETWORK_PLAYERS",
                CGS_ARTIST_FILE, 530 /* ARTIST 0x828935E8 */);

            RegisterMessage(lPlayerID);
        }
        else
        {
            mbIsLocalPlayerInGame = true;
        }
        return true;
    }

    // ---- RemotePlayerFinalised --------------------------------------------------
    // A remote connection completed: refresh the voice connection ids and masks.
    void VoIPManager::RemotePlayerFinalised(ServerInterface* lpServerInterface, VoIPNetworkPlayerID)
    {
        UpdateConnectionIDsAndSendMask(lpServerInterface);
    }

    // ---- RemovePlayer -----------------------------------------------------------
    // Our own player only marks us out of game. A registered remote player frees its
    // slot and the voice masks are refreshed. False when unprepared or not found.
    bool VoIPManager::RemovePlayer(ServerInterface* lpServerInterface, VoIPNetworkPlayerID lPlayerID)
    {
        VoIPClient lClient;

        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID,
            "lPlayerID != K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 647 /* ARTIST 0x828996BC */);

        if (meStatus == E_VOIP_MANAGER_STATUS_UNPREPARED)
        {
            return false;
        }

        CGS_ASSERT_AT(mpVoiceRef,
            "mpVoiceRef",
            CGS_ARTIST_FILE, 655 /* ARTIST 0x828996F0 */);

        if (mpPlayerManager->IsLocalPlayer(lPlayerID))
        {
            mbIsLocalPlayerInGame = false;
            return true;
        }

        for (s32 liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            lClient = maRegisteredTalkers[liIndex];
            if (lPlayerID == lClient.mPlayerID)
            {
                UnregisterMessage(lClient.mPlayerID);

                maRegisteredTalkers[liIndex].miConnectionID = -1;
                maRegisteredTalkers[liIndex].mPlayerID      = K_INVALID_PLAYER_ID;
                maRegisteredTalkers[liIndex].mbCanTalk      = true;

                UpdateConnectionIDsAndSendMask(lpServerInterface);
                return true;
            }
        }

        return false;
    }

    // ---- SetVoipVolume ----------------------------------------------------------
    void VoIPManager::SetVoipVolume(s32 liVoipVolumePercent)
    {
        miVoipVolumePercent = liVoipVolumePercent;

        if (mpVoiceRef != 0)
        {
            VoipControl(mpVoiceRef, KI_VOIP_CONTROL_VOLUME, liVoipVolumePercent);
        }
    }

    // ---- GetConnectionMask ------------------------------------------------------
    // One bit per voice connection of every registered, connected, unblocked talker
    // we may talk to. Nothing when voice is not allowed.
    u32 VoIPManager::GetConnectionMask()
    {
        VoIPClient lClient;
        u32        luMask = 0;

        if (!mbIsVoiceAllowed)
        {
            return 0;
        }

        for (s32 liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            lClient = maRegisteredTalkers[liIndex];
            if (lClient.mPlayerID != K_INVALID_PLAYER_ID
                && lClient.miConnectionID != -1
                && !lClient.mbIsBlocked
                && lClient.mbCanTalk)
            {
                luMask |= 1u << lClient.miConnectionID;
            }
        }

        return luMask;
    }

    // ---- RegisterMessage --------------------------------------------------------
    // Register the talker's two headset-status messages with the player (no
    // callbacks).
    void VoIPManager::RegisterMessage(VoIPNetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 703 /* ARTIST 0x8288B844 */);
        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID,
            "lPlayerID != K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 704 /* ARTIST 0x8288B868 */);

        NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer == 0)
        {
            return;
        }

        const s32 liIndex = GetIndexFromID(lPlayerID);
        lpNetworkPlayer->RegisterMessageType(E_MESSAGE_TYPE_HEADSET_STATUS, sizeof(HeadsetStatusMessage),
                                             &maRegisteredTalkers[liIndex].mHeadsetSendMsg,
                                             &maRegisteredTalkers[liIndex].mHeadsetRecMsg,
                                             0, 0, 0);
    }

    // ---- UnregisterMessage ------------------------------------------------------
    void VoIPManager::UnregisterMessage(VoIPNetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 734 /* ARTIST 0x8287E1C8 */);

        NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer != 0)
        {
            lpNetworkPlayer->UnRegisterMessageType(E_MESSAGE_TYPE_HEADSET_STATUS);
        }
    }

    // ---- DoesLocalPlayerHaveHeadset ---------------------------------------------
    // Never while voice is not allowed; otherwise the voice layer's headset bit.
    bool VoIPManager::DoesLocalPlayerHaveHeadset()
    {
        CGS_ASSERT_AT(mpVoiceRef,
            "mpVoiceRef", CGS_ARTIST_FILE, 758 /* ARTIST 0x8287E270 */);

        if (!mbIsVoiceAllowed)
        {
            return false;
        }

        return (VoipLocal(mpVoiceRef) & VOIP_LOCAL_HEADSETOK) != 0;
    }

    // ---- GetIndexFromID ---------------------------------------------------------
    // The talker slot holding the player. Slot 0 (after the assert) when missing.
    s32 VoIPManager::GetIndexFromID(VoIPNetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID, "lPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 847);

        for (s32 liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            if (maRegisteredTalkers[liIndex].mPlayerID == lPlayerID)
            {
                return liIndex;
            }
        }

        // ARTIST 0x8287E334: two stream pieces, __FUNCTION__ then the text.
        CGS_FAIL_STREAM_AT(__FUNCTION__ << ": PlayerID not found in VoIPManager", CGS_ARTIST_FILE, 856);
        return 0;
    }

    // ---- GetIndexFromPlayerName -------------------------------------------------
    // The talker slot whose player has the given name, or -1.
    s32 VoIPManager::GetIndexFromPlayerName(const char* lpcPlayerName) const
    {
        CGS_ASSERT_AT(lpcPlayerName,
            "lpcPlayerName",
            CGS_ARTIST_FILE, 874 /* ARTIST 0x8287E404 */);

        for (s32 liIndex = 0; liIndex < KI_NUM_TALKERS; ++liIndex)
        {
            const VoIPNetworkPlayerID lPlayerID = maRegisteredTalkers[liIndex].mPlayerID;
            if (lPlayerID == K_INVALID_PLAYER_ID)
            {
                continue;
            }

            const char* lpcName = mpPlayerManager->GetPlayerByID(lPlayerID)->GetName();
            if (UsernameCompare(lpcPlayerName, lpcName) == 0)
            {
                return liIndex;
            }
        }

        return -1;
    }
}

// FOLDED FROM CgsVoIPManagerDirtySock_wN2_01.cpp
#include "GameShared/GameClasses/Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"          // GetConnAPIRef
#include "GameShared/GameClasses/Network/Buddies/DirtySock/CgsBuddyManagerDirtySock.h"  // BuddyManagerBase::IsBuddyBlocked
#include "GameSource/GameState/BrnCgsPlayerName.h"                                    // PlayerName
#include "connapi.h"                                                                    // ConnApiGetClientList
#include "voip.h"                                                                       // VoipSpeaker / VoipMicrophone

// CgsNetwork::VoIPManager -- refresh each registered talker's voice connection id and
// blocked flag from the ConnApi member list, then re-route speakers and microphones.

namespace CgsNetwork
{

void VoIPManager::SetBroadcastClients(u32 luActiveConnections)
{
    if (!mbLocalPlayerHasHeadset)
        VoipMicrophone(mpVoiceRef, 0);
    else
        VoipMicrophone(mpVoiceRef, luActiveConnections);
}

void VoIPManager::UpdateConnectionIDsAndSendMask(ServerInterface* lpServerInterface)
{
    DirtySock::ConnApiRefT* lpConnApi;
    const DirtySock::ConnApiClientListT* lpClientList;
    const DirtySock::ConnApiClientT* lpClient;
    s32 liIndex;
    s32 liVoipConnID;   // no line of the PS3 build writes it
    u32 luMask;

    CGS_ASSERT_AT(lpServerInterface,
        "lpServerInterface",
        CGS_ARTIST_FILE, 584 /* ARTIST 0x828994E8 */);
    CGS_ASSERT_AT(meStatus != E_VOIP_MANAGER_STATUS_UNPREPARED,
        "meStatus != E_VOIP_MANAGER_STATUS_UNPREPARED",
        CGS_ARTIST_FILE, 586 /* ARTIST 0x82899510 */);

    lpConnApi = lpServerInterface->GetConnAPIRef();
    CGS_ASSERT_AT(lpConnApi,
        "lpConnApi",
        CGS_ARTIST_FILE, 589 /* ARTIST 0x82899538 */);

    lpClientList = ConnApiGetClientList(lpConnApi);
    CGS_ASSERT_AT(lpClientList,
        "lpClientList",
        CGS_ARTIST_FILE, 592 /* ARTIST 0x82899568 */);

    for (liIndex = 0; liIndex < lpClientList->iNumClients; ++liIndex)
    {
        lpClient = &lpClientList->Clients[liIndex];
        s32 liEntryIndex = GetIndexFromPlayerName(lpClient->UserInfo.strName);
        if (liEntryIndex >= 0)
        {
            PlayerName lPlayerName;
            CGS_ASSERT_AT(liEntryIndex < static_cast<s32>(sizeof(maRegisteredTalkers) / sizeof(maRegisteredTalkers[0])),
                "liEntryIndex < KI_MAX_NETWORK_PLAYERS",
                CGS_ARTIST_FILE, 607 /* ARTIST 0x828995BC */);

            maRegisteredTalkers[liEntryIndex].miConnectionID = lpClient->iVoipConnId;

            lPlayerName.Construct(lpClient->UserInfo.strName);
            maRegisteredTalkers[liEntryIndex].mbIsBlocked = mpBuddyManager->IsBuddyBlocked(&lPlayerName);
        }
    }

    luMask = GetConnectionMask();
    VoipSpeaker(mpVoiceRef, luMask);
    SetBroadcastClients(luMask);
}

}

#undef CGS_ARTIST_FILE
