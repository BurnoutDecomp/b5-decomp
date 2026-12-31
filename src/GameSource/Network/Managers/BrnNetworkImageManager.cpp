#include <xtl.h>
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
// ===================================================================================
// BrnNetwork::NetworkImageManager -- sibling .cpp
//   b5-decomp/src/GameSource/Network/Managers/BrnNetworkImageManager.cpp
//
// The online mugshot / photo-finish image relay. See BrnNetworkImageManager.h for the full
// subsystem note + the X360 member-offset map.
//
// SOURCE-OF-TRUTH: X360 ARTIST pseudocode + ASM (postmortem packet) is the spine; the DecFIGS
// DWARF supplies the declaration shape; committed siblings (BrnNetworkAggressiveDrivingManager,
// CgsNetworkTexture, BrnImageMessage, the debug component) supply style.
//
// FUNCTION OWNERSHIP for this TU:
//   BODIED: every console function of the class
//           (HandlePlayerStoppedMode, EnableMugshotOutput and GetImageDataToSend are header
//           inlines; IsThereEnoughBandwidthToSend is an inline in this file).
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkImageManager.cpp"
#include "GameSource/Network/Managers/BrnNetworkImageManager.h"

#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"   // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"   // CgsNetwork::NetworkPlayer + RegisterMessageType
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"               // CgsMemory::HeapMalloc
#include "GameSource/Network/BrnNetworkModule.h"                        // BrnNetworkModule::GetNetworkManager
#include "GameSource/Network/BrnNetworkManager.h"                       // BrnNetworkManager::GetLocalUserControllerPort
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"         // CgsInput::KU_NUMBER_OF_PADS
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"       // GetFirstEvent / GetNextEvent / AddEvent
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // IsLoggedIn
#include "GameSource/Network/BrnServerInterface.h"                      // GetConnectionComponent
#include "GameSource/Network/BrnNetworkModuleIO.h"                      // Output / PostSimulation buffers, NetworkEventQueue
#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"               // NetworkInPaybackMugshotEvent / NetworkInAbortMugshotCaptureEvent
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"              // NetworkOutPostEventScalps / NetworkOutAbortImageCaptureEvent
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h" // GameStateToNetworkInterface::GetActiveRaceCarIndex
#include "GameSource/Network/Managers/X360/BrnNetworkCameraX360.h"      // CameraX360::GetUserSetting
#include "GameSource/Network/Managers/X360/BrnNetworkGamerPictureManagerX360.h" // GetCompressedGamerPictureTexture
#include "GameSource/GameState/BrnGameActions.h"                        // OnlineRoundResults::GetWinner
#include "GameSource/GameState/BrnCgsPlayerName.h"                      // CgsNetwork::PlayerName
#include "GameShared/GameClasses/Development/CgsStrStream.h"           // CgsDev::StrStream (streamed assert messages)
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"        // TimeManager::GetU16FrameCount
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/X360/CgsServerInterfaceGamesX360.h" // GetPlayerXUIDByID
#include "GameShared/GameClasses/Network/Players/X360/CgsUniquePlayerIDX360.h" // NetworkOutMugshotToSaveEvent::mUniquePlayerID
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"           // PlayerParams (GetUniqueIDByPlayerID)
#include "rw/core/stdc/util.h"                                                    // rw::core::stdc::Min

// XMemCpy (xapilibi, ARTIST 0x82926BA0) is declared by <xtl.h> above; every copy in
// this file calls it, not the CRT memcpy (SendNextSegment, ReceiveImageMessage and both
// compressed-picture callbacks branch to 0x82926BA0).

// Vendor XDK privilege query used by CheckMugshotPrivilege. Declared extern "C" at file
// scope (the real prototype lives in the Xbox 360 XDK), mirroring the corpus convention.

// Vendor XDK mute-list query used by AreMugshotsDisabledForPlayer (same convention).


// Assert locations name ARTIST's file string through CGS_ARTIST_FILE (defined above).

namespace BrnNetwork
{
    // The reliable-message channel id for the ImageMessage type (X360 RegisterMessageType leType = 19).
    static const s32 KI_IMAGE_MESSAGE_TYPE = 19;
    // The X360 packed ImageMessage byte length passed to RegisterMessageType (liLength = 568).
    static const s32 KI_IMAGE_MESSAGE_PACKED_LENGTH = 568;

    // Xbox communications privilege ids (asm 0xF7 / 0xF6).
    static const u32 KU_XPRIVILEGE_COMMUNICATIONS              = 247; // 0xF7
    static const u32 KU_XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY = 246; // 0xF6
    // The camera user setting that restricts the feed to friends (CAMERA_USER_FRIENDS_ONLY).
    static const s32 KI_CAMERA_USER_FRIENDS_ONLY                = 2;

    // The inbound network event that arms the mugshot-data output (tag 21; the event type has
    // no named home).
    static const s32 KI_INEVENT_OUTPUT_MUGSHOT_DATA             = 21;

    // Image types that fall back to the gamer picture when the camera has no picture (only
    // the road-rule time mugshot does).
    static const bool KAB_IMAGE_TRANSMITS_GAMERPIC[BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT] =
    {
        false,  // E_IMAGE_TYPE_FREEBURN_MUGSHOT
        false,  // E_IMAGE_TYPE_MUGSHOT
        false,  // E_IMAGE_TYPE_PAYBACK_MUGSHOT
        true,   // E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT
        false,  // E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT
        false,  // E_IMAGE_TYPE_VICTORY_MUGSHOT
    };

    // ----------------------------------------------------------------------------------
    // Construct  @ 0x8255D7D0  (EXECUTED in goal trace)
    //   Stash the three collaborators, Construct the 7 ImageMessage send/recv pairs (clearing each
    //   slot's mPlayerID to -1), Construct the 8 mugshot NetworkTextures and clear their bookkeeping,
    //   then reset the manager scalars to the idle (E_..._STATE_COUNT) state and Construct the debug
    //   component. Mugshots default enabled.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::Construct(BrnNetworkModule* lpNetworkModule,
                                        CgsNetwork::PlayerManager* lpPlayerManager,
                                        CgsNetwork::TimeManager* lpTimeManager,
                                        CgsNetwork::NetworkTextureDXTCompress* lpTextureCompressor)
    {
        mpNetworkModule = lpNetworkModule;
        mpPlayerManager = lpPlayerManager;
        mpTimeManager   = lpTimeManager;

        for ( s32 liIndex = 0; liIndex < KI_MAX_IMAGE_PLAYERS; ++liIndex )
        {
            maImageData[liIndex].mPlayerID = -1;
            maImageData[liIndex].mImageMessageSend.Construct();
            maImageData[liIndex].mImageMessageRecv.Construct();
        }

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            // PS3 0x5E04F0 calls BitArray<50u>::Construct; both builds store the two flags before
            // the packet counters (ARTIST 0x8255D844, PS3 0x5E050C), as Prepare does.
            maMugshotData[liIndex].mPicture.Construct();
            maMugshotData[liIndex].mReceivedPhotoPackets.Construct();
            maMugshotData[liIndex].mTakedownAggressorPlayerID = -1;
            maMugshotData[liIndex].mTakedownVictimPlayerID    = -1;
            maMugshotData[liIndex].mbPictureValid             = false;
            maMugshotData[liIndex].mbPhotoFinishValid         = false;
            maMugshotData[liIndex].miLastPacketSent           = 0;
            maMugshotData[liIndex].miNumberOfPacketsToSend    = 0;
        }

        mTakedownAggressorPlayerID    = -1;
        mTakedownVictimPlayerID       = -1;
        mbOutputMugshotData           = false;
        mbBroadcastCurrentImage       = false;
        mbAbortCaptureThisFrame       = false;
        mbAbortShowThisFrame          = false;
        mRoadRuleBeatenID             = 0;
        meState                       = E_IMAGE_MANAGER_STATE_COUNT;
        meImageTypeToSend             = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        meImageTypeOfGamerPicToSave   = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        mbMugshotsEnabled             = true;

        mDebugComponent.Construct(this, lpTextureCompressor);
    }

    // ----------------------------------------------------------------------------------
    // Destruct  @ 0x8255D8B0
    //   Mirror of Construct: tear down the debug component, re-Construct the message pairs and
    //   Destruct the mugshot textures (clearing the same bookkeeping), reset the scalars.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::Destruct()
    {
        mDebugComponent.Destruct();

        for ( s32 liIndex = 0; liIndex < KI_MAX_IMAGE_PLAYERS; ++liIndex )
        {
            maImageData[liIndex].mPlayerID = -1;
            maImageData[liIndex].mImageMessageSend.Construct();
            maImageData[liIndex].mImageMessageRecv.Construct();
        }

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            // PS3 0x5E69F8 calls BitArray<50u>::Destruct; flags before counters (ARTIST 0x8255D91C).
            maMugshotData[liIndex].mPicture.Destruct();
            maMugshotData[liIndex].mReceivedPhotoPackets.Destruct();
            maMugshotData[liIndex].mTakedownAggressorPlayerID = -1;
            maMugshotData[liIndex].mTakedownVictimPlayerID    = -1;
            maMugshotData[liIndex].mbPictureValid             = false;
            maMugshotData[liIndex].mbPhotoFinishValid         = false;
            maMugshotData[liIndex].miLastPacketSent           = 0;
            maMugshotData[liIndex].miNumberOfPacketsToSend    = 0;
        }

        // ARTIST 0x8255D94C-54 (PS3 0x5E6A58-64) also clear the three per-frame flags.
        mTakedownAggressorPlayerID    = -1;
        mTakedownVictimPlayerID       = -1;
        mbOutputMugshotData           = false;
        mbBroadcastCurrentImage       = false;
        mbAbortCaptureThisFrame       = false;
        mbAbortShowThisFrame          = false;
        mRoadRuleBeatenID             = 0;
        meState                       = E_IMAGE_MANAGER_STATE_COUNT;
        meImageTypeToSend             = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        meImageTypeOfGamerPicToSave   = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        mbMugshotsEnabled             = true;
    }

    // ----------------------------------------------------------------------------------
    // Prepare  @ 0x8255D978
    //   Prepare the debug component first; if it fails, bail false. Otherwise allocate the 8 mugshot
    //   textures (160x120, the X360 pixel-format constant 438304850) from the supplied heap, clear
    //   their state, reset the takedown ids + output flag, return true.
    //   (DebugComponent::Prepare is the CgsSound::Playback::Content::DoOnPostLoad the X360 inlined.)
    // ----------------------------------------------------------------------------------
    bool NetworkImageManager::Prepare(CgsMemory::HeapMalloc* lpHeapMalloc)
    {
        if ( !mDebugComponent.Prepare(lpHeapMalloc) )
            return false;

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            maMugshotData[liIndex].mPicture.Prepare(lpHeapMalloc, 160, 120,
                                                    static_cast<renderengine::PixelFormat>(438304850));
            maMugshotData[liIndex].mReceivedPhotoPackets.UnSetAll();
            maMugshotData[liIndex].mTakedownAggressorPlayerID = -1;
            maMugshotData[liIndex].mTakedownVictimPlayerID    = -1;
            maMugshotData[liIndex].mbPictureValid             = false;
            maMugshotData[liIndex].mbPhotoFinishValid         = false;   // stb r30,0x11(r31)
            maMugshotData[liIndex].miLastPacketSent           = 0;
            maMugshotData[liIndex].miNumberOfPacketsToSend    = 0;       // stw r30,0xC(r31)
        }

        mTakedownAggressorPlayerID = -1;
        mTakedownVictimPlayerID    = -1;
        mbOutputMugshotData        = false;
        return true;
    }

    // ----------------------------------------------------------------------------------
    // Release  @ 0x8255DA20
    //   Release the debug component; if it fails, bail false. Otherwise Release the 8 mugshot
    //   textures, clear their state and the takedown ids + output flag, return true.
    // ----------------------------------------------------------------------------------
    bool NetworkImageManager::Release()
    {
        if ( !mDebugComponent.Release() )
            return false;

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            maMugshotData[liIndex].mPicture.Release();
            maMugshotData[liIndex].mReceivedPhotoPackets.UnSetAll();
            maMugshotData[liIndex].mTakedownAggressorPlayerID = -1;
            maMugshotData[liIndex].mTakedownVictimPlayerID    = -1;
            maMugshotData[liIndex].mbPictureValid             = false;
            maMugshotData[liIndex].mbPhotoFinishValid         = false;   // stb r30,0x11
            maMugshotData[liIndex].miLastPacketSent           = 0;
            maMugshotData[liIndex].miNumberOfPacketsToSend    = 0;       // stw r30,0xC
        }

        mTakedownAggressorPlayerID = -1;
        mTakedownVictimPlayerID    = -1;
        mbOutputMugshotData        = false;
        return true;
    }

    // ----------------------------------------------------------------------------------
    // OnRoundStart  @ 0x8255DC98
    //   Reset every mugshot slot's takedown ids + valid flags at the start of a round (the
    //   reassembled pictures themselves are left allocated).
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::OnRoundStart()
    {
        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            // asm @0x8255DC98: the aggressor field (+0x28) is NOT touched here.
            maMugshotData[liIndex].mReceivedPhotoPackets.UnSetAll();  // std 0,-0xC(r11) -> bitset +0x20
            maMugshotData[liIndex].mTakedownVictimPlayerID    = -1;   // stw -1,0(r11)   -> +0x2C
            maMugshotData[liIndex].mbPictureValid             = false;// stb 0,0xC       -> +0x38
            maMugshotData[liIndex].mbPhotoFinishValid         = false;// stb 0,0xD       -> +0x39
            maMugshotData[liIndex].miLastPacketSent           = 0;    // stw 0,4         -> +0x30
            maMugshotData[liIndex].miNumberOfPacketsToSend    = 0;    // stw 0,8         -> +0x34
        }
    }

    // ----------------------------------------------------------------------------------
    // AddPlayer  @ 0x82576110
    //   Initialise the joining player's mugshot slot (cleared), then -- if the PlayerManager knows
    //   the player -- register the ImageMessage reliable-message type on that NetworkPlayer (binding
    //   the slot's send/recv ImageMessage + the arrival/delivery callbacks) and record the id.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::AddPlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager", CGS_ARTIST_FILE, 1158 /* ARTIST 0x82576140 */);

        MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(-1);
        CGS_ASSERT_AT(lpMugshotDataEntry,
            "lpMugshotDataEntry", CGS_ARTIST_FILE, 1161 /* ARTIST 0x82576174 */);

        lpMugshotDataEntry->mReceivedPhotoPackets.UnSetAll();
        lpMugshotDataEntry->mTakedownAggressorPlayerID = lPlayerID;  // stw r28,0x28 -- slot KEY
        lpMugshotDataEntry->mTakedownVictimPlayerID    = -1;         // stw r10,0x2C
        lpMugshotDataEntry->mbPictureValid             = false;      // +0x38
        lpMugshotDataEntry->mbPhotoFinishValid         = false;      // stb r11,0x39
        lpMugshotDataEntry->miLastPacketSent           = 0;          // +0x30
        lpMugshotDataEntry->miNumberOfPacketsToSend    = 0;          // stw 0,0x34

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if ( lpNetworkPlayer )
        {
            ImageMessageData* lpDataEntry = GetImageMessageDataEntry(-1);
            CGS_ASSERT_AT(lpDataEntry,
                "lpDataEntry", CGS_ARTIST_FILE, 1176 /* ARTIST 0x825761E4 */);

            lpNetworkPlayer->RegisterMessageType(
                KI_IMAGE_MESSAGE_TYPE,
                static_cast<s32>(sizeof(ImageMessage)),
                reinterpret_cast<CgsNetwork::Message*>(&lpDataEntry->mImageMessageSend),
                reinterpret_cast<CgsNetwork::Message*>(&lpDataEntry->mImageMessageRecv),
                &NetworkImageManager::_ImageMessageArrivedCallback,
                &NetworkImageManager::_ImageMessageDeliveredCallback,
                this);
            lpDataEntry->mPlayerID = lPlayerID;
        }
    }

    // ----------------------------------------------------------------------------------
    // RemovePlayer  @ 0x8255DB40
    //   Unregister the ImageMessage type from the leaving player's NetworkPlayer (and clear that
    //   ImageMessageData slot's id), then clear the player's mugshot slot. If the player was the one
    //   we were mid-capture for and we are not idle, request a capture abort next frame.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::RemovePlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager", CGS_ARTIST_FILE, 1207 /* ARTIST 0x8255DB68 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if ( lpNetworkPlayer )
        {
            lpNetworkPlayer->UnRegisterMessageType(KI_IMAGE_MESSAGE_TYPE);
            GetImageMessageDataEntry(lPlayerID)->mPlayerID = -1;
        }

        MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(lPlayerID);
        lpMugshotDataEntry->mReceivedPhotoPackets.UnSetAll();
        lpMugshotDataEntry->mTakedownAggressorPlayerID = -1;
        lpMugshotDataEntry->mTakedownVictimPlayerID    = -1;
        lpMugshotDataEntry->mbPictureValid             = false;
        lpMugshotDataEntry->mbPhotoFinishValid         = false;
        lpMugshotDataEntry->miLastPacketSent           = 0;
        lpMugshotDataEntry->miNumberOfPacketsToSend    = 0;

        if ( lPlayerID == mTakedownAggressorPlayerID && meState != E_IMAGE_MANAGER_STATE_COUNT )
            mbAbortCaptureThisFrame = true;
    }

    // ----------------------------------------------------------------------------------
    // Disconnected  @ 0x8255DC08
    //   On a full disconnect, RemovePlayer every still-registered mugshot slot (asserting it cleared),
    //   then -- if we were not idle -- request a show abort next frame.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::Disconnected()
    {
        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            if ( maMugshotData[liIndex].mTakedownAggressorPlayerID != -1 )
            {
                RemovePlayer(maMugshotData[liIndex].mTakedownAggressorPlayerID);
                CGS_ASSERT_AT(maMugshotData[liIndex].mTakedownAggressorPlayerID == CgsNetwork::K_INVALID_PLAYER_ID,
                    "maMugshotData[liIndex].mTakedownAggressorPlayerID == CgsNetwork::K_INVALID_PLAYER_ID",
                        CGS_ARTIST_FILE, 1321 /* ARTIST 0x8255DC54 */);

            }
        }

        if ( meState != E_IMAGE_MANAGER_STATE_COUNT )
            mbAbortCaptureThisFrame = true;
    }

    // ----------------------------------------------------------------------------------
    // GetMugshotImageByAggressor  @ 0x8254AC28
    //   Look up the mugshot slot keyed by aggressor id; return the reassembled picture only if the
    //   slot has a known victim (mTakedownVictimPlayerID != -1) and a valid picture, else null.
    // ----------------------------------------------------------------------------------
    CgsNetwork::NetworkTexture* NetworkImageManager::GetMugshotImageByAggressor(NetworkPlayerID lTakedownAggressorID)
    {
        MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(lTakedownAggressorID);
        if ( !lpMugshotDataEntry )
        {
            CGS_ASSERT_AT(lpMugshotDataEntry,
                "lpMugshotDataEntry", CGS_ARTIST_FILE, 1825 /* ARTIST 0x8254AC48 */);

            return 0;
        }

        if ( lpMugshotDataEntry->mTakedownVictimPlayerID == -1 || !lpMugshotDataEntry->mbPictureValid )
            return 0;

        return &lpMugshotDataEntry->mPicture;
    }

    // ----------------------------------------------------------------------------------
    // GetMugshotVictimID  @ 0x8254AE10
    //   Return the victim id recorded in the mugshot slot keyed by aggressor id.
    // ----------------------------------------------------------------------------------
    NetworkPlayerID NetworkImageManager::GetMugshotVictimID(NetworkPlayerID lTakedownAggressorID)
    {
        MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(lTakedownAggressorID);
        CGS_ASSERT_AT(lpMugshotDataEntry,
            "lpMugshotDataEntry", CGS_ARTIST_FILE, 1951 /* ARTIST 0x8254AE38 */);
        return lpMugshotDataEntry->mTakedownVictimPlayerID;
    }

    // ----------------------------------------------------------------------------------
    // _ImageMessageArrivedCallback  @ 0x82573700
    //   Reliable-message arrival hook: assert the message, then forward to ReceiveImageMessage on the
    //   manager carried in the user-data. (The X360 asserts the message pointer twice.)
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::_ImageMessageArrivedCallback(CgsNetwork::ReliableMessage* lpMessage,
                                                           NetworkPlayerID liFromPlayerID, void* lpUserData)
    {
        CGS_ASSERT_AT(lpMessage,
            "lpImageMessage", CGS_ARTIST_FILE, 1721 /* ARTIST 0x82573728 */);
        CGS_ASSERT_AT(lpMessage,
            "lpImageMessage", CGS_ARTIST_FILE, 1722 /* ARTIST 0x8257374C */);

        NetworkImageManager* lpThis = static_cast<NetworkImageManager*>(lpUserData);
        lpThis->ReceiveImageMessage(liFromPlayerID, reinterpret_cast<ImageMessage*>(lpMessage));
    }

    // ----------------------------------------------------------------------------------
    // ProcessAfterSimulation
    //   While no capture is in progress the local player's received-packet set is kept clear.
    //   Service the abort requests raised last frame, then drain the inbound network events,
    //   the dirty-trick events and the next outgoing picture segment.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::ProcessAfterSimulation(const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule", CGS_ARTIST_FILE, 498 /* ARTIST 0x8256BB68 */);

        if ( mTakedownVictimPlayerID == -1 )
        {
            CGS_ASSERT_AT(mpPlayerManager,
                "mpPlayerManager", CGS_ARTIST_FILE, 507 /* ARTIST 0x8256BBA0 */);
            const NetworkPlayerID lLocalPlayerID = mpPlayerManager->GetLocalPlayerID();
            if ( lLocalPlayerID != -1 )
            {
                MugshotData* lpLocalMugshotData = GetMugshotDataEntry(lLocalPlayerID);
                if ( lpLocalMugshotData )
                    lpLocalMugshotData->mReceivedPhotoPackets.UnSetAll();
            }
        }

        if ( mbAbortCaptureThisFrame )
        {
            AbortMugshotCapture();
            mbAbortCaptureThisFrame = false;
        }

        if ( mbAbortShowThisFrame )
        {
            AbortMugshotShow();
            mbAbortShowThisFrame = false;
        }

        ProcessNetworkEvents(lpInput->GetNetworkEventQueue());
        ProcessDirtyTrickEvents();
        SendNextSegment();
    }

    // ----------------------------------------------------------------------------------
    // HandleRoundResults
    //   Online and with a round winner: when the winner's slot holds a photo-finish picture,
    //   save it as the victory mugshot; otherwise fetch the winner's gamer picture (compressed
    //   into the winner's slot texture) to stand in for it, recording the winner as the local
    //   slot's victim.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::HandleRoundResults(const BrnGameState::GameStateModuleIO::OnlineRoundResults* lpRoundResults)
    {
        NetworkPlayerID lRoundWinnerID;

        if ( !mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetConnectionComponent()->IsLoggedIn() )
            return;

        CGS_ASSERT_AT(lpRoundResults,
            "lpRoundResults",
            CGS_ARTIST_FILE, 2022 /* ARTIST 0x825737CC */);

        lRoundWinnerID = lpRoundResults->GetWinner();
        if ( lRoundWinnerID != CgsNetwork::K_INVALID_PLAYER_ID )
        {
            MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(lRoundWinnerID);
            CGS_ASSERT_AT(lpMugshotDataEntry,
                "lpMugshotDataEntry",
                CGS_ARTIST_FILE, 2031 /* ARTIST 0x8257380C */);

            if ( !lpMugshotDataEntry->mbPhotoFinishValid )
            {
                // DWARF BrnNetworkImageManager.cpp:2037..:2039.
                NetworkPlayerID          lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                MugshotData*             lpLocalMugshotData;
                GamerPictureManagerX360* lpGamerPicManager;

                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                    "mpNetworkModule->GetNetworkManager()",
                    CGS_ARTIST_FILE, 2041 /* ARTIST 0x82573844 */);
                lpGamerPicManager = mpNetworkModule->GetNetworkManager()->GetGamerPictureManager();
                CGS_ASSERT_AT(lpGamerPicManager,
                    "lpGamerPicManager",
                    CGS_ARTIST_FILE, 2043 /* ARTIST 0x82573878 */);

                CGS_ASSERT_AT(mpPlayerManager,
                    "mpPlayerManager",
                    CGS_ARTIST_FILE, 2047 /* ARTIST 0x825738A0 */);
                mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
                if ( lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID )
                {
                    lpLocalMugshotData = GetMugshotDataEntry(lLocalPlayerID);
                    CGS_ASSERT_AT(lpLocalMugshotData,
                        "lpLocalMugshotData",
                        CGS_ARTIST_FILE, 2055 /* ARTIST 0x825738E0 */);

                    lpLocalMugshotData->mTakedownVictimPlayerID = lRoundWinnerID;
                    meImageTypeOfGamerPicToSave = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT;
                    lpGamerPicManager->GetCompressedGamerPictureTexture(lRoundWinnerID, &lpMugshotDataEntry->mPicture,
                                                                        &NetworkImageManager::_GetCompressedGamerPicCallback, this);
                }
            }
            else
            {
                RequestMugshotSave(lpMugshotDataEntry, lRoundWinnerID,
                                   BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);
            }
        }
    }

    // ----------------------------------------------------------------------------------
    // ProcessNetworkEvents
    //   Walk the inbound network events: the output request arms the mugshot-data output, a
    //   payback mugshot starts a capture, an abort request aborts the capture next frame.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::ProcessNetworkEvents(const BrnNetworkModuleIO::NetworkEventQueue* lpQueue)
    {
        // DWARF BrnNetworkImageManager.cpp:555..:557 (lpEvent, liEventSize, liEventType); the next event is
        // read back into lpEvent itself (ARTIST 0x8255DB1C passes the same stack slot, no zeroed temporary).
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType;

        liEventType = lpQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while ( lpEvent != 0 )
        {
            switch ( liEventType )
            {
            case KI_INEVENT_OUTPUT_MUGSHOT_DATA:
                mbOutputMugshotData = true;
                break;

            case BrnNetworkModuleIO::NetworkInPaybackMugshotEvent::KI_EVENT_TYPE:
                HandleMugshotEvent(reinterpret_cast<const BrnNetworkModuleIO::NetworkInPaybackMugshotEvent*>(lpEvent));
                break;

            case BrnNetworkModuleIO::NetworkInAbortMugshotCaptureEvent::KI_EVENT_TYPE:
                mbAbortCaptureThisFrame = true;
                break;

            default:
                break;
            }

            liEventType = lpQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ----------------------------------------------------------------------------------
    // OutputMugshotData
    //   When armed, publish every slot that holds a takedown (aggressor -> victim) as the
    //   post-event scalps list, each player given as its active-race-car index.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::OutputMugshotData(BrnNetworkModuleIO::OutputBuffer* lpOutput)
    {
        if ( !mbOutputMugshotData )
            return;

        // Locals are DWARF's (lMugshotDataEvent, liIndex); the player ids go through the module's header-inline
        // GetActiveRaceCarIndex (DWARF BrnNetworkModule.h:545, which ARTIST inlines here and which calls the
        // out-of-line GameStateToNetworkInterface::GetActiveRaceCarIndex 0x82542190).
        BrnNetworkModuleIO::NetworkOutPostEventScalps lMugshotDataEvent;
        lMugshotDataEvent.miNumScalpsWon = 0;
        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            if ( maMugshotData[liIndex].mTakedownVictimPlayerID != -1 )
            {
                lMugshotDataEvent.maOnlineScalps[lMugshotDataEvent.miNumScalpsWon].miAggressorIndex =
                    mpNetworkModule->GetActiveRaceCarIndex(maMugshotData[liIndex].mTakedownAggressorPlayerID);
                lMugshotDataEvent.maOnlineScalps[lMugshotDataEvent.miNumScalpsWon].miVictimIndex =
                    mpNetworkModule->GetActiveRaceCarIndex(maMugshotData[liIndex].mTakedownVictimPlayerID);
                ++lMugshotDataEvent.miNumScalpsWon;
            }
        }

        lpOutput->GetNetworkEventQueue()->AddEvent(lMugshotDataEvent);
    }

    // ----------------------------------------------------------------------------------
    // AbortMugshotCapture / AbortMugshotShow
    //   Stop sending every slot's picture, tell the game the capture (or show) was aborted,
    //   clear the displayed image and drop back to the idle state.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::AbortMugshotCapture()
    {
        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
            maMugshotData[liIndex].miNumberOfPacketsToSend = 0;

        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 793 /* ARTIST 0x82564A00 */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue(),
            "mpNetworkModule->GetNetworkEventQueue()",
            CGS_ARTIST_FILE, 794 /* ARTIST 0x82564A2C */);

        BrnNetworkModuleIO::NetworkOutAbortImageCaptureEvent lAbortEvent;
        lAbortEvent.mbCapture = true;
        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lAbortEvent);

        mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(0, -1);

        mbBroadcastCurrentImage    = false;
        mRoadRuleBeatenID          = 0;
        mTakedownAggressorPlayerID = -1;
        mTakedownVictimPlayerID    = -1;
        meState                    = E_IMAGE_MANAGER_STATE_COUNT;
        meImageTypeToSend          = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }

    void NetworkImageManager::AbortMugshotShow()
    {
        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
            maMugshotData[liIndex].miNumberOfPacketsToSend = 0;

        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 831 /* ARTIST 0x82564AF0 */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue(),
            "mpNetworkModule->GetNetworkEventQueue()",
            CGS_ARTIST_FILE, 832 /* ARTIST 0x82564B1C */);

        BrnNetworkModuleIO::NetworkOutAbortImageCaptureEvent lAbortEvent;
        lAbortEvent.mbCapture = false;
        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lAbortEvent);

        mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(0, -1);

        mbBroadcastCurrentImage    = false;
        mRoadRuleBeatenID          = 0;
        mTakedownAggressorPlayerID = -1;
        mTakedownVictimPlayerID    = -1;
        meState                    = E_IMAGE_MANAGER_STATE_COUNT;
        meImageTypeToSend          = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }

    // ----------------------------------------------------------------------------------
    // HandleReceivedCameraPic
    //   A picture from lSenderID finished arriving in lpMugshotData: record the sender, then mark
    //   the picture valid (and a photo finish when it is a victory mugshot) unless the sender's
    //   mugshots are disabled, in which case both flags are cleared.
    // ----------------------------------------------------------------------------------
    // DWARF (BrnNetworkImageManager.cpp) lists no local: the call is tested directly. The photo
    // finish flag is a branch (ARTIST 0x82555B1C cmpwi/beq around one stb, PS3 0x61CD98 likewise).
    void NetworkImageManager::HandleReceivedCameraPic(NetworkPlayerID lSendingPlayerID, MugshotData* lpMugshotData,
                                                      BrnGameState::GameStateModuleIO::EImageType leReceivedImageType)
    {
        if ( AreMugshotsDisabledForPlayer(lSendingPlayerID) )
        {
            lpMugshotData->mTakedownVictimPlayerID = lSendingPlayerID;
            lpMugshotData->mbPictureValid          = false;
            lpMugshotData->mbPhotoFinishValid      = false;
        }
        else
        {
            lpMugshotData->mTakedownVictimPlayerID = lSendingPlayerID;
            lpMugshotData->mbPictureValid          = true;
            if ( leReceivedImageType == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT )
            {
                lpMugshotData->mbPhotoFinishValid = true;
            }
            else
            {
                lpMugshotData->mbPhotoFinishValid = false;
            }
        }
    }

    // ----------------------------------------------------------------------------------
    // _ImageMessageDeliveredCallback
    //   Delivery of an ImageMessage needs no bookkeeping. When the second flag is raised the
    //   console writes "WARNING: Fack Nack found in
    //   BrnNetwork::NetworkImageManager::_ImageMessageDeliveredCallback" to the network dev-log
    //   stream, which has no home in this tree.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::_ImageMessageDeliveredCallback(bool /*lbSuccess*/, bool lbFakeNack,
                                                             CgsNetwork::SignalMessage* /*lpAck*/,
                                                             NetworkPlayerID /*lRecvingPlayerID*/,
                                                             void* /*lpUserData*/)
    {
        if (lbFakeNack)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "WARNING: Fack Nack found in ";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << __FUNCTION__;
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";
        }
    }

    // ----------------------------------------------------------------------------------
    // ProcessBeforeSimulation
    //   Run one step of the capture/show state machine, publish the takedown list when it was
    //   asked for, then give the debug component its per-frame hook.
    //     CAPTURE_MUGSHOT:       turn the game camera on and preview the local camera picture
    //                            (or, for image types that fall back to it, the gamer picture).
    //     TAKE_MUGSHOT:          compress the camera picture into the aggressor's slot, or send
    //                            the gamer picture straight away when there is no camera.
    //     WAIT_COMPRESS_MUGSHOT: keep previewing the camera picture until the compress lands.
    //     SHOW_MY_MUGSHOT / SHOW_MUGSHOT: HandleShowingMugshot.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::ProcessBeforeSimulation(BrnNetworkModuleIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 273 /* ARTIST 0x8256F724 */);

        switch ( meState )
        {
        case E_IMAGE_MANAGER_STATE_CAPTURE_MUGSHOT:
        {
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                "mpNetworkModule->GetNetworkManager()",
                CGS_ARTIST_FILE, 287 /* ARTIST 0x8256F788 */);
            CameraX360* lpCamera = mpNetworkModule->GetNetworkManager()->GetCamera();
            GamerPictureManagerX360* lpGamerPicManager = mpNetworkModule->GetNetworkManager()->GetGamerPictureManager();
            CGS_ASSERT_AT(lpCamera,
                "lpCamera",
                CGS_ARTIST_FILE, 290 /* ARTIST 0x8256F7D0 */);
            CGS_ASSERT_AT(lpGamerPicManager,
                "lpGamerPicManager",
                CGS_ARTIST_FILE, 291 /* ARTIST 0x8256F7F4 */);

            lpCamera->SetGameEnabled(true);

            CGS_ASSERT_AT(mpPlayerManager,
                "mpPlayerManager",
                CGS_ARTIST_FILE, 297 /* ARTIST 0x8256F828 */);
            NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
            if ( lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID )   // the id, not the result (ARTIST 0x8256F834)
            {
                const CgsNetwork::NetworkTexture* lpTexture = lpCamera->GetCameraPicture(lLocalPlayerID);
                if ( lpTexture == 0 )
                {
                    CGS_ASSERT_AT(meImageTypeToSend != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT,
                        "meImageTypeToSend != GsmIO::E_IMAGE_TYPE_COUNT",
                        CGS_ARTIST_FILE, 310 /* ARTIST 0x8256F878 */);
                    if ( KAB_IMAGE_TRANSMITS_GAMERPIC[meImageTypeToSend] )
                    {
                        lpTexture = lpGamerPicManager->GetGamerPictureTexture(lLocalPlayerID);
                    }
                    else
                    {
                        mbAbortCaptureThisFrame = true;
                    }
                }
                mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(lpTexture, 0);
            }
            else
            {
                mbAbortCaptureThisFrame = true;
            }
            break;
        }

        case E_IMAGE_MANAGER_STATE_TAKE_MUGSHOT:
        {
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                "mpNetworkModule->GetNetworkManager()",
                CGS_ARTIST_FILE, 345 /* ARTIST 0x8256F8FC */);
            CameraX360* lpCamera = mpNetworkModule->GetNetworkManager()->GetCamera();
            GamerPictureManagerX360* lpGamerPicManager = mpNetworkModule->GetNetworkManager()->GetGamerPictureManager();
            CGS_ASSERT_AT(lpCamera,
                "lpCamera",
                CGS_ARTIST_FILE, 348 /* ARTIST 0x8256F944 */);
            CGS_ASSERT_AT(lpGamerPicManager,
                "lpGamerPicManager",
                CGS_ARTIST_FILE, 349 /* ARTIST 0x8256F968 */);

            lpCamera->SetGameEnabled(true);

            CGS_ASSERT_AT(mpPlayerManager,
                "mpPlayerManager",
                CGS_ARTIST_FILE, 356 /* ARTIST 0x8256F99C */);
            NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
            CGS_ASSERT_AT(CgsNetwork::K_INVALID_PLAYER_ID != lLocalPlayerID,
                "CgsNetwork::K_INVALID_PLAYER_ID != lLocalPlayerID",
                CGS_ARTIST_FILE, 359 /* ARTIST 0x8256F9D4 */);
            CGS_ASSERT_AT(meImageTypeToSend != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT,
                "meImageTypeToSend != GsmIO::E_IMAGE_TYPE_COUNT",
                CGS_ARTIST_FILE, 362 /* ARTIST 0x8256F9FC */);

            const CgsNetwork::NetworkTexture* lpTexture = lpCamera->GetCameraPicture(lLocalPlayerID);
            if ( lpTexture != 0 )
            {
                CGS_ASSERT_AT(mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                    "mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                    CGS_ARTIST_FILE, 374 /* ARTIST 0x8256FA38 */);
                MugshotData* lpMugshotData = GetMugshotDataEntry(mTakedownAggressorPlayerID);
                CGS_ASSERT_AT(lpMugshotData,
                    "lpMugshotData",
                    CGS_ARTIST_FILE, 387 /* ARTIST 0x8256FA6C */);

                GetCompressedTexture(&lpMugshotData->mPicture);
                meState = E_IMAGE_MANAGER_STATE_WAIT_COMPRESS_MUGSHOT;
            }
            else if ( KAB_IMAGE_TRANSMITS_GAMERPIC[meImageTypeToSend] && !mbBroadcastCurrentImage )
            {
                CGS_ASSERT_AT(mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                    "mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                    CGS_ARTIST_FILE, 404 /* ARTIST 0x8256FAD0 */);
                SendMugshotPicture(mTakedownAggressorPlayerID, mTakedownAggressorPlayerID, lLocalPlayerID);
                meState = E_IMAGE_MANAGER_STATE_SHOW_MY_MUGSHOT;
            }
            else
            {
                mbAbortCaptureThisFrame = true;
            }
            break;
        }

        case E_IMAGE_MANAGER_STATE_WAIT_COMPRESS_MUGSHOT:
        {
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                "mpNetworkModule->GetNetworkManager()",
                CGS_ARTIST_FILE, 433 /* ARTIST 0x8256FB1C */);
            CameraX360* lpCamera = mpNetworkModule->GetNetworkManager()->GetCamera();
            CGS_ASSERT_AT(lpCamera,
                "lpCamera",
                CGS_ARTIST_FILE, 435 /* ARTIST 0x8256FB50 */);

            CGS_ASSERT_AT(mpPlayerManager,
                "mpPlayerManager",
                CGS_ARTIST_FILE, 438 /* ARTIST 0x8256FB78 */);
            NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
            CGS_ASSERT_AT(CgsNetwork::K_INVALID_PLAYER_ID != lLocalPlayerID,
                "CgsNetwork::K_INVALID_PLAYER_ID != lLocalPlayerID",
                CGS_ARTIST_FILE, 442 /* ARTIST 0x8256FBA4 */);

            const CgsNetwork::NetworkTexture* lpTexture = lpCamera->GetCameraPicture(lLocalPlayerID);
            mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(lpTexture, 0);
            break;
        }

        case E_IMAGE_MANAGER_STATE_SHOW_MY_MUGSHOT:
            HandleShowingMugshot(true);
            break;

        case E_IMAGE_MANAGER_STATE_SHOW_MUGSHOT:
            HandleShowingMugshot(false);
            break;

        default:
            break;
        }

        if ( mbOutputMugshotData )
        {
            OutputMugshotData(lpOutput);
            mbOutputMugshotData = false;
        }

        mDebugComponent.PreWorldUpdate();
    }

    // ----------------------------------------------------------------------------------
    // GetPhotoFinishImageByRoundWinner
    //   Online only. Hand back the round winner's photo-finish picture when that slot holds
    //   one. While a capture or show is running it is checked against the photo finish: a
    //   capture that is not the local winner's victory mugshot, or any mugshot being shown, is
    //   aborted next frame. *lpbAlreadyShowingPhotoFinish reports that the machine is busy.
    //   Each abort also writes "[IMAGE MGR]: Aborting photo finish capture ..." / "... show ..."
    //   to the network log channel (ARTIST 0x8254AD90 / 0x8254ADB0).
    // ----------------------------------------------------------------------------------
    CgsNetwork::NetworkTexture* NetworkImageManager::GetPhotoFinishImageByRoundWinner(NetworkPlayerID lRoundWinnerID,
                                                                                      bool* lpbAlreadyShowingPhotoFinish)
    {
        if ( !mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetConnectionComponent()->IsLoggedIn() )
            return 0;

        MugshotData* lpMugshotDataEntry = GetMugshotDataEntry(lRoundWinnerID);
        CGS_ASSERT_AT(lpMugshotDataEntry,
            "lpMugshotDataEntry",
            CGS_ARTIST_FILE, 1860 /* ARTIST 0x8254AD08 */);

        if ( meState != E_IMAGE_MANAGER_STATE_COUNT )
        {
            CGS_ASSERT_AT(mpPlayerManager,
                "mpPlayerManager",
                CGS_ARTIST_FILE, 1868 /* ARTIST 0x8254AD3C */);
            NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
            CGS_ASSERT_AT(lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                "lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 1871 /* ARTIST 0x8254AD68 */);

            if ( lLocalPlayerID != lRoundWinnerID ||
                 meImageTypeToSend != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT )
            {
                mbAbortCaptureThisFrame = true;
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "[IMAGE MGR]: Aborting photo finish capture as we are not the round winner or are capturing the wrong mugshot type\n";
            }

            if ( meState == E_IMAGE_MANAGER_STATE_SHOW_MUGSHOT )
            {
                mbAbortShowThisFrame = true;
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "[IMAGE MGR]: Aborting photo finish show as we are showing the wrong mugshot type\n";
            }
        }

        *lpbAlreadyShowingPhotoFinish = ( meState != E_IMAGE_MANAGER_STATE_COUNT );

        if ( lpMugshotDataEntry == 0 ||
             lpMugshotDataEntry->mTakedownVictimPlayerID == -1 ||
             !lpMugshotDataEntry->mbPhotoFinishValid )
        {
            return 0;
        }

        return &lpMugshotDataEntry->mPicture;
    }

    // ----------------------------------------------------------------------------------
    // AreMugshotsDisabledForPlayer
    //   A remote player's mugshots are hidden when the local user has muted or blocked them;
    //   otherwise the local communications privilege decides: anyone, friends only (the
    //   player must be a full buddy) or no one.
    // ----------------------------------------------------------------------------------
    bool NetworkImageManager::AreMugshotsDisabledForPlayer(NetworkPlayerID lRemotePlayerID)
    {
        bool lbDisabled = false;

        const s32 liControllerPort = mpNetworkModule->GetNetworkManager()->GetLocalUserControllerPort();
        u64 lu64XUID;
        static_cast<CgsNetwork::ServerInterfaceGamesX360*>(
            mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetGameComponent())
            ->GetPlayerXUIDByID(lRemotePlayerID, &lu64XUID);

        s32 liRestricted;
        XUserMuteListQuery(static_cast<u32>(liControllerPort), lu64XUID, &liRestricted);

        if ( liRestricted == 1 )
        {
            return true;
        }
        else
        {
            CGS_ASSERT_AT(lRemotePlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lRemotePlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 2372);
            CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 2373);

            CgsNetwork::PlayerMenuData* lpPlayerMenuData = mpPlayerManager->GetMenuDataByID(lRemotePlayerID);
            CGS_ASSERT_AT(lpPlayerMenuData, "lpPlayerMenuData", CGS_ARTIST_FILE, 2376);

            CgsNetwork::PlayerName lPlayerName;
            lPlayerName.Construct(lpPlayerMenuData->macName);

            BuddyManagerX360* lpBuddyManager = mpNetworkModule->GetNetworkManager()->GetBuddyManager();
            CGS_ASSERT_AT(lpBuddyManager, "lpBuddyManager", CGS_ARTIST_FILE, 2380);

            if ( lpBuddyManager->IsBuddyBlocked(&lPlayerName) )
            {
                return true;
            }
            else
            {
                const EMugshotPrivilege leMugshotPrivilege = CheckMugshotPrivilege();
                switch ( leMugshotPrivilege )
                {
                case E_MUGSHOT_PRIVILEGE_ANYONE:
                    lbDisabled = false;
                    break;

                case E_MUGSHOT_PRIVILEGE_FRIENDS:
                    lbDisabled = !lpBuddyManager->IsFullBuddy(&lPlayerName);
                    break;

                case E_MUGSHOT_PRIVILEGE_NOONE:
                    lbDisabled = true;
                    break;

                default:
                    CGS_FAIL_STREAM_AT("Unknown mugshot privilege: " << static_cast<s32>(leMugshotPrivilege),
                        CGS_ARTIST_FILE, 2418);
                    break;
                }
            }
        }

        return lbDisabled;
    }

    // ----------------------------------------------------------------------------------
    // HandleMugshotEvent
    //   The game side drives the capture/show state machine with one response per event. The
    //   game camera is only wanted while a capture or take is in progress.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::HandleMugshotEvent(const BrnNetworkModuleIO::NetworkInPaybackMugshotEvent* lpMugshotEvent)
    {
        CGS_ASSERT_AT(lpMugshotEvent, "lpMugshotEvent", CGS_ARTIST_FILE, 610);

        mpNetworkModule->GetNetworkManager()->GetCamera()->SetGameEnabled(
            lpMugshotEvent->meMugshotResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE ||
            lpMugshotEvent->meMugshotResponse == BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_TAKE);

        switch ( lpMugshotEvent->meMugshotResponse )
        {
        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_PREPARE_CAPTURE:
            if ( !lpMugshotEvent->mbMugshotRequiresBroadcast )
            {
                MugshotData* lpMugshotData =
                    GetMugshotDataEntry(mpNetworkModule->GetNetworkPlayerID(lpMugshotEvent->meTakedownAggressorIndex));
                CGS_ASSERT_AT(lpMugshotData, "lpMugshotData", CGS_ARTIST_FILE, 628);

                lpMugshotData->mTakedownVictimPlayerID =
                    mpNetworkModule->GetNetworkPlayerID(lpMugshotEvent->meTakedownVictimIndex);
                CGS_ASSERT_AT(lpMugshotData->mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                           "lpMugshotData->mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 632);
            }
            mbBroadcastCurrentImage = lpMugshotEvent->mbMugshotRequiresBroadcast;
            mRoadRuleBeatenID       = lpMugshotEvent->mRoadRuleBeatenRoadID;
            break;

        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE:
            if ( !lpMugshotEvent->mbIsTakedownAggressorLocalPlayer )
            {
                CGS_ASSERT_AT(lpMugshotEvent->meTakedownAggressorIndex != CgsNetwork::K_INVALID_PLAYER_ID,
                           "lpMugshotEvent->meTakedownAggressorIndex != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 647);
                CGS_ASSERT_AT(lpMugshotEvent->meMugshotType != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT,
                           "lpMugshotEvent->meMugshotType != GsmIO::E_IMAGE_TYPE_COUNT", CGS_ARTIST_FILE, 648);

                mTakedownAggressorPlayerID = mpNetworkModule->GetNetworkPlayerID(lpMugshotEvent->meTakedownAggressorIndex);
                meImageTypeToSend          = lpMugshotEvent->meMugshotType;
                meState                    = E_IMAGE_MANAGER_STATE_CAPTURE_MUGSHOT;
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_TAKE:
            CGS_ASSERT_AT(mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                       "mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 661);
            meState = E_IMAGE_MANAGER_STATE_TAKE_MUGSHOT;
            break;

        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_SHOW:
            if ( meState == E_IMAGE_MANAGER_STATE_COUNT )
            {
                CGS_ASSERT_AT(mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                           "mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 678);
                if ( mbMugshotsEnabled )
                {
                    meState = E_IMAGE_MANAGER_STATE_SHOW_MUGSHOT;
                }
                else
                {
                    mbAbortShowThisFrame = true;
                }
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
            CGS_ASSERT_AT(E_IMAGE_MANAGER_STATE_SHOW_MY_MUGSHOT == meState,
                       "E_IMAGE_MANAGER_STATE_SHOW_MY_MUGSHOT == meState", CGS_ARTIST_FILE, 701);

            mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(0, -1);

            mTakedownAggressorPlayerID = -1;
            mTakedownVictimPlayerID    = -1;
            meState                    = E_IMAGE_MANAGER_STATE_COUNT;
            mbBroadcastCurrentImage    = false;
            mRoadRuleBeatenID          = 0;
            for ( s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_MUGSHOT_PLAYERS; ++liPlayerIndex )
                maMugshotData[liPlayerIndex].miNumberOfPacketsToSend = 0;
            break;

        case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
            if ( meState == E_IMAGE_MANAGER_STATE_SHOW_MUGSHOT || meState == E_IMAGE_MANAGER_STATE_COUNT )
            {
                mpNetworkModule->GetNetworkManager()->PackTextureAndSendDisplayEventToGui(0, -1);

                mTakedownAggressorPlayerID = -1;
                mTakedownVictimPlayerID    = -1;
                meState                    = E_IMAGE_MANAGER_STATE_COUNT;
                mbBroadcastCurrentImage    = false;
                mRoadRuleBeatenID          = 0;
                for ( s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_MUGSHOT_PLAYERS; ++liPlayerIndex )
                    maMugshotData[liPlayerIndex].miNumberOfPacketsToSend = 0;
            }
            break;

        default:
            CGS_FAIL_STREAM_AT("Unexpected mugshot response: " << static_cast<s32>(lpMugshotEvent->meMugshotResponse),
                CGS_ARTIST_FILE, 752);
            break;
        }
    }

    // ----------------------------------------------------------------------------------
    // ProcessDirtyTrickEvents
    //   For every dirty trick the game reported this frame that is still live, record its
    //   aggressor as the victim id of the slot keyed by its victim.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::ProcessDirtyTrickEvents()
    {
        const BrnNetworkModuleIO::GameStateToNetworkInterface::DirtyTrickQueue* lpDirtyTrickEventQueue =
            mpNetworkModule->GetGameStateToNetworkInterface()->GetDirtyTrickQueue();

        for ( s32 liIndex = 0; liIndex < lpDirtyTrickEventQueue->GetLength(); ++liIndex )
        {
            const BrnNetworkModuleIO::DirtyTrickEvent lDirtyTrickEvent = lpDirtyTrickEventQueue->GetEvent(liIndex);
            if ( lDirtyTrickEvent.meDirtyTrickStatus == E_DIRTY_TRICK_NONE )
            {
                MugshotData* lpMugshotData =
                    GetMugshotDataEntry(mpNetworkModule->GetNetworkPlayerID(lDirtyTrickEvent.meVictimActiveRaceCarIndex));
                CGS_ASSERT_AT(lpMugshotData,
                    "lpMugshotData",
                    CGS_ARTIST_FILE, 877 /* ARTIST 0x82555620 */);

                lpMugshotData->mTakedownVictimPlayerID =
                    mpNetworkModule->GetNetworkPlayerID(lDirtyTrickEvent.meAggressorActiveRaceCarIndex);
            }
        }
    }

    // ----------------------------------------------------------------------------------
    // SendNextSegment
    //   Pick the first slot still owed picture segments and, once its previous segment has
    //   gone out, send it the next KI_PHOTO_SEGMENT_SIZE bytes of the aggressor slot's picture.
    //   When the last slot has been served the image type to send is cleared.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::SendNextSegment()
    {
        MugshotData* lpRemoteMugshotData = GetImageDataToSend();
        if ( lpRemoteMugshotData == 0 )
            return;

        CGS_ASSERT_AT(mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 919 /* ARTIST 0x825556DC */);
        MugshotData* lpAggressorMugshotData = GetMugshotDataEntry(mTakedownAggressorPlayerID);
        CGS_ASSERT_AT(lpAggressorMugshotData,
            "lpAggressorMugshotData",
            CGS_ARTIST_FILE, 922 /* ARTIST 0x82555710 */);

        const NetworkPlayerID lRemotePlayerID = lpRemoteMugshotData->mTakedownAggressorPlayerID;
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 925 /* ARTIST 0x8255573C */);
        CGS_ASSERT_AT(!mpPlayerManager->IsLocalPlayer( lRemotePlayerID ),
            "!mpPlayerManager->IsLocalPlayer( lRemotePlayerID )",
            CGS_ARTIST_FILE, 926 /* ARTIST 0x82555784 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lRemotePlayerID);
        CGS_ASSERT_AT(lpNetworkPlayer,
            "lpNetworkPlayer",
            CGS_ARTIST_FILE, 928 /* ARTIST 0x825557B8 */);

        ImageMessage* lpImageMessage =
            static_cast<ImageMessage*>(lpNetworkPlayer->GetRegisteredSendMessage(KI_IMAGE_MESSAGE_TYPE));
        CGS_ASSERT_AT(lpImageMessage,
            "lpImageMessage",
            CGS_ARTIST_FILE, 931 /* ARTIST 0x825557EC */);

        // The previous segment is still queued: wait for it to go.
        if ( lpImageMessage->IsMessageValid() )
            return;

        char lacBuffer[ImageMessage::KI_PHOTO_SEGMENT_SIZE];
        const s32 liBytesSent    = lpRemoteMugshotData->miLastPacketSent * ImageMessage::KI_PHOTO_SEGMENT_SIZE;
        // DWARF's call list names rw::core::stdc::Min and lists no remaining-bytes local (:906-:912). ARTIST
        // 0x82555830..0x8255583C keeps the remaining count when it is <= 500 and loads 500 otherwise: Min(500, n).
        const s32 liBytesToWrite = rw::core::stdc::Min(ImageMessage::KI_PHOTO_SEGMENT_SIZE,
                                                       lpAggressorMugshotData->mPicture.GetTextureSize() - liBytesSent);
        CGS_ASSERT_AT(liBytesToWrite > 0,
            "liBytesToWrite > 0",
            CGS_ARTIST_FILE, 949 /* ARTIST 0x8255585C */);
        CGS_ASSERT_AT(liBytesToWrite <= ImageMessage::KI_PHOTO_SEGMENT_SIZE,
            "liBytesToWrite <= ImageMessage::KI_PHOTO_SEGMENT_SIZE",
            CGS_ARTIST_FILE, 950 /* ARTIST 0x82555880 */);

        const char* lpcReadPosition = lpAggressorMugshotData->mPicture.GetTexture() + liBytesSent;
        XMemCpy(lacBuffer, lpcReadPosition, liBytesToWrite);

        CGS_ASSERT_AT(lpAggressorMugshotData->mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lpAggressorMugshotData->mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 956 /* ARTIST 0x825558BC */);
        CGS_ASSERT_AT(lpAggressorMugshotData->mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lpAggressorMugshotData->mTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 957 /* ARTIST 0x825558E4 */);

        lpImageMessage->PrepareForSend(mpTimeManager->GetU16FrameCount(),
                                       lpAggressorMugshotData->mTakedownVictimPlayerID,
                                       lpAggressorMugshotData->mTakedownAggressorPlayerID,
                                       meImageTypeToSend,
                                       mRoadRuleBeatenID,
                                       static_cast<u16>(lpRemoteMugshotData->miLastPacketSent),
                                       static_cast<u16>(lpRemoteMugshotData->miNumberOfPacketsToSend),
                                       static_cast<u16>(liBytesToWrite),
                                       lacBuffer);

        ++lpRemoteMugshotData->miLastPacketSent;
        if ( lpRemoteMugshotData->miLastPacketSent == lpRemoteMugshotData->miNumberOfPacketsToSend )
        {
            lpRemoteMugshotData->miNumberOfPacketsToSend = 0;
            if ( GetImageDataToSend() == 0 )
                meImageTypeToSend = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        }
    }

    // ----------------------------------------------------------------------------------
    // IsThereEnoughBandwidthToSend
    //   Mugshots only go out while the reliable-message send buffer holds fewer than
    //   KI_MAX_BUFFERED_RELIABLE_MESSAGES_TO_SEND_MUGSHOT messages.
    // ----------------------------------------------------------------------------------
    // PS3 0x5E0610 (BrnNetworkImageManager.cpp:2434..2443, out of line there) returns !(n > 20); ARTIST
    // inlines it with the bool materialised, false on the taken branch (SendMugshotPicture 0x82564CD0):
    // the early return false.
    inline bool NetworkImageManager::IsThereEnoughBandwidthToSend()
    {
        if (mpPlayerManager->mReliableMessageManager.miNumBufferedReliableMessages
               >= KI_MAX_BUFFERED_RELIABLE_MESSAGES_TO_SEND_MUGSHOT)
        {
            return false;
        }
        return true;
    }

    // ----------------------------------------------------------------------------------
    // SendMugshotPicture
    //   Start sending the victim's picture (held in the aggressor's slot) to lRemotePlayerID
    //   segment by segment. When there is no picture, the remote player has mugshots off or
    //   the reliable channel is too busy, image types that fall back to the gamer picture send
    //   one empty image message instead. Either way the image type is consumed.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::SendMugshotPicture(NetworkPlayerID lRemotePlayerID,
                                                 NetworkPlayerID lTakedownAggressorPlayerID,
                                                 NetworkPlayerID lTakedownVictimPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 1035 /* ARTIST 0x82564BC4 */);
        CGS_ASSERT_AT(lRemotePlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lRemotePlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 1036 /* ARTIST 0x82564BE8 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lRemotePlayerID);
        CGS_ASSERT_AT(lpNetworkPlayer,
            "lpNetworkPlayer",
            CGS_ARTIST_FILE, 1038 /* ARTIST 0x82564C1C */);

        ImageMessage* lpImageMessage =
            static_cast<ImageMessage*>(lpNetworkPlayer->GetRegisteredSendMessage(KI_IMAGE_MESSAGE_TYPE));
        CGS_ASSERT_AT(lpImageMessage,
            "lpImageMessage",
            CGS_ARTIST_FILE, 1041 /* ARTIST 0x82564C50 */);

        const u16 lu16CurrentFrame = mpTimeManager->GetU16FrameCount();

        MugshotData* lpAggressorMugshotData = GetMugshotDataEntry(lTakedownAggressorPlayerID);
        MugshotData* lpRemoteMugshotData    = GetMugshotDataEntry(lRemotePlayerID);

        if ( lpAggressorMugshotData->mbPictureValid &&
             !AreMugshotsDisabledForPlayer(lRemotePlayerID) &&
             IsThereEnoughBandwidthToSend() )
        {
            // The packet count is computed before the zeroed send index: ARTIST 0x82564CEC..0x82564D00
            // loads the texture geometry before the +0x30 store, which the compiler could not hoist
            // over a store through another MugshotData pointer.
            lpRemoteMugshotData->miNumberOfPacketsToSend =
                ( lpAggressorMugshotData->mPicture.GetTextureSize() + ImageMessage::KI_PHOTO_SEGMENT_SIZE - 1 )
                / ImageMessage::KI_PHOTO_SEGMENT_SIZE;
            lpRemoteMugshotData->miLastPacketSent        = 0;

            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                "mpNetworkModule->GetNetworkManager()",
                CGS_ARTIST_FILE, 1062 /* ARTIST 0x82564D44 */);
            mpNetworkModule->GetNetworkManager()->CaptureTelemetryEvent(E_TELEMETRY_MUGSHOT_PHOTO, static_cast<const char*>(0));

            BrnNetworkModuleIO::NetworkOutSentMugshot lMugshotSentEvent;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lMugshotSentEvent);
            return;
        }

        CGS_ASSERT_AT(meImageTypeToSend != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT,
            "meImageTypeToSend != GsmIO::E_IMAGE_TYPE_COUNT",
            CGS_ARTIST_FILE, 1072 /* ARTIST 0x82564DA0 */);
        if ( KAB_IMAGE_TRANSMITS_GAMERPIC[meImageTypeToSend] )
        {
            lpImageMessage->PrepareForSend(lu16CurrentFrame, lTakedownVictimPlayerID, lTakedownAggressorPlayerID,
                                           meImageTypeToSend, mRoadRuleBeatenID, 0, 0, 0, 0);

            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                "mpNetworkModule->GetNetworkManager()",
                CGS_ARTIST_FILE, 1084 /* ARTIST 0x82564E0C */);
            mpNetworkModule->GetNetworkManager()->CaptureTelemetryEvent(E_TELEMETRY_MUGSHOT_GAMERPIC, static_cast<const char*>(0));
        }

        meImageTypeToSend = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }

    // ----------------------------------------------------------------------------------
    // BroadcastImage
    //   The local player's picture goes to everyone: the local player becomes the aggressor
    //   and every other slot is armed to receive the picture from segment 0, except players
    //   whose mugshots are disabled.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::BroadcastImage(MugshotData* lpMugshotData)
    {
        CGS_ASSERT_AT(mpPlayerManager,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 1109 /* ARTIST 0x82555A04 */);
        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        CGS_ASSERT_AT(lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 1112 /* ARTIST 0x82555A3C */);

        mTakedownAggressorPlayerID = lLocalPlayerID;

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            MugshotData& lrMugshotData = maMugshotData[liIndex];
            if ( lrMugshotData.mTakedownAggressorPlayerID != lLocalPlayerID )
            {
                if ( lrMugshotData.mTakedownAggressorPlayerID != -1 &&
                     AreMugshotsDisabledForPlayer(lrMugshotData.mTakedownAggressorPlayerID) )
                {
                    lrMugshotData.miNumberOfPacketsToSend = 0;
                }
                else
                {
                    lrMugshotData.miNumberOfPacketsToSend =
                        ( lpMugshotData->mPicture.GetTextureSize() + ImageMessage::KI_PHOTO_SEGMENT_SIZE - 1 )
                        / ImageMessage::KI_PHOTO_SEGMENT_SIZE;
                    lrMugshotData.miLastPacketSent        = 0;
                }
            }
            else
            {
                lrMugshotData.mTakedownVictimPlayerID = lLocalPlayerID;
            }
        }
    }

    // ----------------------------------------------------------------------------------
    // ReceiveImageMessage
    //   One segment of a remote picture arrived. An empty segment means the sender has no
    //   picture, and the game is told the image arrived straight away. Otherwise the segment
    //   is copied into the aggressor's slot (unless a mugshot is on screen or it belongs to a
    //   different victim). Once every segment is in, the picture is validated, saved when it
    //   is the local player's own mugshot, and announced to the game; the first segment of a
    //   picture reaching an idle manager tells the game that the sender is capturing.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::ReceiveImageMessage(NetworkPlayerID lSendingPlayerID, ImageMessage* lpImageMessageRecv)
    {
        char                                        lacPhotoBuffer[ImageMessage::KI_PHOTO_SEGMENT_SIZE];
        EActiveRaceCarIndex                         lePaybackAggressorRaceCarIndex;
        EActiveRaceCarIndex                         lePaybackVictimRaceCarIndex;
        BrnGameState::GameStateModuleIO::EImageType leReceivedImageType;
        s32                                         liBytesPositionFromStartOfPhoto;
        CgsID                                       lRoadRuleBeatenID;
        u16                                         lu16PhotoPacketNumber;
        u16                                         lu16TotalNumberOfPhotoPackets;
        u16                                         lu16PhotoBytes;
        NetworkPlayerID                             lTakedownVictimPlayerID;
        NetworkPlayerID                             lTakedownAggressorPlayerID;
        NetworkPlayerID                             lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        MugshotData*                                lpMugshotData;
        char*                                       lpcWritePosition;

        CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1359);
        CGS_ASSERT_AT(lpImageMessageRecv, "lpImageMessageRecv", CGS_ARTIST_FILE, 1360);

        lpImageMessageRecv->Retrieve(&lTakedownVictimPlayerID, &lTakedownAggressorPlayerID, &leReceivedImageType,
                                     &lRoadRuleBeatenID, &lu16PhotoPacketNumber, &lu16TotalNumberOfPhotoPackets,
                                     &lu16PhotoBytes, lacPhotoBuffer);

        CGS_ASSERT_AT(lTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                   "lTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1373);
        CGS_ASSERT_AT(lTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                   "lTakedownVictimPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1374);

        lpMugshotData = GetMugshotDataEntry(lTakedownAggressorPlayerID);
        CGS_ASSERT_AT(lpMugshotData, "lpMugshotData", CGS_ARTIST_FILE, 1376);

        CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 1380);
        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        CGS_ASSERT_AT(lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1383);

        if ( lu16PhotoBytes > 0 )
        {
            if ( meState == E_IMAGE_MANAGER_STATE_SHOW_MUGSHOT )
                return;

            if ( mTakedownVictimPlayerID != -1 && mTakedownVictimPlayerID != lTakedownVictimPlayerID )
                return;

            mTakedownVictimPlayerID = lTakedownVictimPlayerID;

            liBytesPositionFromStartOfPhoto = lu16PhotoPacketNumber * ImageMessage::KI_PHOTO_SEGMENT_SIZE;
            lpcWritePosition = lpMugshotData->mPicture.GetTexture() + liBytesPositionFromStartOfPhoto;
            XMemCpy(lpcWritePosition, lacPhotoBuffer, lu16PhotoBytes);

            lpMugshotData->mReceivedPhotoPackets.SetBit(lu16PhotoPacketNumber);

            if ( lpMugshotData->mReceivedPhotoPackets.GetFirstZeroBit() >= lu16TotalNumberOfPhotoPackets )
            {
                BrnNetworkModuleIO::NetworkOutImageReceivedEvent lImageReceivedEvent;
                BrnServerInterface*                              lpServerInterface;

                lpMugshotData->mReceivedPhotoPackets.UnSetAll();
                HandleReceivedCameraPic(lSendingPlayerID, lpMugshotData, leReceivedImageType);

                lpServerInterface = mpNetworkModule->GetNetworkManager()->GetServerInterface();
                CGS_ASSERT_AT(lpServerInterface, "lpServerInterface", CGS_ARTIST_FILE, 1420);

                if ( lLocalPlayerID == lpMugshotData->mTakedownAggressorPlayerID &&
                     lpMugshotData->mbPictureValid &&
                     leReceivedImageType != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT )
                {
                    RequestMugshotSave(lpMugshotData, lTakedownVictimPlayerID, leReceivedImageType);
                }

                lePaybackVictimRaceCarIndex    = mpNetworkModule->GetActiveRaceCarIndex(lTakedownVictimPlayerID);
                lePaybackAggressorRaceCarIndex = mpNetworkModule->GetActiveRaceCarIndex(lTakedownAggressorPlayerID);

                lImageReceivedEvent.meImageSenderRaceCarIndex = lePaybackVictimRaceCarIndex;
                lImageReceivedEvent.meReceivedImageType       = leReceivedImageType;
                lImageReceivedEvent.mRoadID                   = lRoadRuleBeatenID;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lImageReceivedEvent);
            }
            else if ( lu16PhotoPacketNumber == 0 &&
                      meState == E_IMAGE_MANAGER_STATE_COUNT &&
                      leReceivedImageType != BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT )
            {
                BrnNetworkModuleIO::NetworkOutCapturingTheirImageEvent lCapturingImageEvent;

                lCapturingImageEvent.mRoadId      = lRoadRuleBeatenID;
                lCapturingImageEvent.meImageType  = leReceivedImageType;
                lCapturingImageEvent.meVictimARCI = mpNetworkModule->GetActiveRaceCarIndex(lTakedownVictimPlayerID);
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lCapturingImageEvent);
            }
        }
        else
        {
            BrnNetworkModuleIO::NetworkOutImageReceivedEvent lImageReceivedEvent;

            mTakedownVictimPlayerID = lTakedownVictimPlayerID;

            lePaybackVictimRaceCarIndex    = mpNetworkModule->GetActiveRaceCarIndex(lTakedownVictimPlayerID);
            lePaybackAggressorRaceCarIndex = mpNetworkModule->GetActiveRaceCarIndex(lTakedownAggressorPlayerID);

            lImageReceivedEvent.meImageSenderRaceCarIndex = lePaybackVictimRaceCarIndex;
            lImageReceivedEvent.meReceivedImageType       = leReceivedImageType;
            lImageReceivedEvent.mRoadID                   = lRoadRuleBeatenID;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lImageReceivedEvent);
        }

    }

    // ----------------------------------------------------------------------------------
    // HandleShowingMugshot
    //   Put a mugshot on screen: for my own mugshot the picture in the aggressor's slot,
    //   otherwise the one received into the local player's slot. With no valid picture the
    //   matching gamer picture is shown instead (mine, or the victim's).
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::HandleShowingMugshot(bool lbShowMyMugshot)
    {
        CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1614);
        BrnNetworkManager* lpNetworkManager = mpNetworkModule->GetNetworkManager();
        CGS_ASSERT_AT(lpNetworkManager, "lpNetworkManager", CGS_ARTIST_FILE, 1616);

        NetworkPlayerID lMugshotDataPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        // ARTIST 0x82555BBC lays the lbShowMyMugshot arm out first and the local-player arm after the work
        // (0x82555C40), so the original's `if` tests the flag directly.
        if ( lbShowMyMugshot )
        {
            lMugshotDataPlayerID = mTakedownAggressorPlayerID;
            CGS_ASSERT_AT(lMugshotDataPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                       "lMugshotDataPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1645);
        }
        else
        {
            CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 1629);
            // The result is read back from the id (ARTIST 0x82555C64..0x82555C78 branches on the loaded id).
            mpPlayerManager->GetNextLocalPlayerID(&lMugshotDataPlayerID);
            if ( lMugshotDataPlayerID == CgsNetwork::K_INVALID_PLAYER_ID )
            {
                mbAbortCaptureThisFrame = true;
                return;
            }
        }

        MugshotData* lpMugshotData = GetMugshotDataEntry(lMugshotDataPlayerID);
        CGS_ASSERT_AT(lpMugshotData, "lpMugshotData", CGS_ARTIST_FILE, 1660);

        if ( lpMugshotData->mbPictureValid )
        {
            lpNetworkManager->PackTextureAndSendDisplayEventToGui(&lpMugshotData->mPicture, 0);
            return;
        }

        NetworkPlayerID lDisplayPictureID = CgsNetwork::K_INVALID_PLAYER_ID;
        if ( lbShowMyMugshot )
        {
            CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 1676);
            mpPlayerManager->GetNextLocalPlayerID(&lDisplayPictureID);
        }
        else
        {
            lDisplayPictureID = mTakedownVictimPlayerID;
        }
        CGS_ASSERT_AT(lDisplayPictureID != CgsNetwork::K_INVALID_PLAYER_ID, "lDisplayPictureID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1691);

        const CgsNetwork::NetworkTexture* lpGamerPicture =
            lpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(lDisplayPictureID);
        if ( lpGamerPicture )
        {
            lpNetworkManager->PackTextureAndSendDisplayEventToGui(lpGamerPicture, 0);
        }
    }

    // ----------------------------------------------------------------------------------
    // GetCompressedTexture
    //   Queue the local camera picture for compression into lpCompressedTexture (quality 0;
    //   _GetCompressedCameraPicCallback finishes the job) and hand the uncompressed picture to
    //   the debug component.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::GetCompressedTexture(CgsNetwork::NetworkTexture* lpCompressedTexture)
    {
        CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1773);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(), "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 1774);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetCamera(), "mpNetworkModule->GetNetworkManager()->GetCamera()", CGS_ARTIST_FILE, 1775);

        CameraX360* lpCamera = mpNetworkModule->GetNetworkManager()->GetCamera();
        lpCamera->GetCompressedLocalCameraPicture(lpCompressedTexture, 0,
                                                  &NetworkImageManager::_GetCompressedCameraPicCallback, this);

        CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 1790);
        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        CGS_ASSERT_AT(lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1795);

        const CgsNetwork::NetworkTexture* lpTexture = lpCamera->GetCameraPicture(lLocalPlayerID);
        if ( lpTexture )
        {
            mDebugComponent.SetImageToEncode(lpTexture->GetTexture());
        }
    }

    // ----------------------------------------------------------------------------------
    // RequestMugshotSave
    //   Ask the game to save lpLocalMugshotData's picture to the gallery under the sender's
    //   unique id.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::RequestMugshotSave(MugshotData* lpLocalMugshotData, NetworkPlayerID lImageSenderPlayerID,
                                                 BrnGameState::GameStateModuleIO::EImageType leMugshotType)
    {
        BrnNetworkModuleIO::NetworkOutMugshotToSaveEvent lMugshotToSaveEvent;

        CGS_ASSERT_AT(lpLocalMugshotData,
            "lpLocalMugshotData",
            CGS_ARTIST_FILE, 2152 /* ARTIST 0x8256FC58 */);
        CGS_ASSERT_AT(lImageSenderPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lImageSenderPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 2153 /* ARTIST 0x8256FC7C */);
        CGS_ASSERT_AT(lpLocalMugshotData->mPicture.GetTexture() != NULL,
            "lpLocalMugshotData->mPicture.GetTexture() != NULL",
            CGS_ARTIST_FILE, 2154 /* ARTIST 0x8256FCA4 */);

        // The constants stand first: the other way round HandleRoundResults expands its call, which ARTIST makes (0x82573928).
        if ( BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_FREEBURN_MUGSHOT == leMugshotType ||
             BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_MUGSHOT == leMugshotType ||
             BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT == leMugshotType ||
             BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT == leMugshotType ||
             BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT == leMugshotType ||
             BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT == leMugshotType )
        {
            CGS_ASSERT_AT(mpNetworkModule,
                "mpNetworkModule",
                CGS_ARTIST_FILE, 2165 /* ARTIST 0x8256FCFC */);
            GetUniqueIDByPlayerID(lImageSenderPlayerID, &lMugshotToSaveEvent.mUniquePlayerID);
            lMugshotToSaveEvent.mpTexture          = &lpLocalMugshotData->mPicture;
            lMugshotToSaveEvent.meImageGalleryType = leMugshotType;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lMugshotToSaveEvent);
        }
    }

    // ----------------------------------------------------------------------------------
    // _GetCompressedCameraPicCallback
    //   The compressed camera picture is ready: copy it into the aggressor's slot, mark it
    //   valid (and a photo finish for a victory mugshot), then send it (to everyone for a
    //   broadcast, otherwise to the aggressor) and show it. Without a local player or an
    //   aggressor the capture is aborted next frame.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::_GetCompressedCameraPicCallback(void* lpPixels, void* lpUserData)
    {
        // DWARF BrnNetworkImageManager.cpp:2212..:2216: the five locals, declared at the top in this order.
        NetworkPlayerID lLocalPlayerID;
        NetworkPlayerID lTakedownAggressorPlayerID;
        MugshotData* lpMugshotData;
        NetworkImageManager* lpImageManager;
        CgsNetwork::PlayerManager* lpPlayerManager;

        CGS_ASSERT_AT(lpPixels,
            "lpPixels",
            CGS_ARTIST_FILE, 2218 /* ARTIST 0x82564F30 */);
        CGS_ASSERT_AT(lpUserData,
            "lpUserData",
            CGS_ARTIST_FILE, 2219 /* ARTIST 0x82564F54 */);
        lpImageManager = static_cast<NetworkImageManager*>(lpUserData);
        CGS_ASSERT_AT(lpImageManager,
            "lpImageManager",
            CGS_ARTIST_FILE, 2221 /* ARTIST 0x82564F70 */);

        lTakedownAggressorPlayerID = lpImageManager->mTakedownAggressorPlayerID;
        lpMugshotData = lpImageManager->GetMugshotDataEntry(lTakedownAggressorPlayerID);
        CGS_ASSERT_AT(lpMugshotData,
            "lpMugshotData",
            CGS_ARTIST_FILE, 2237 /* ARTIST 0x82564FA4 */);

        XMemCpy(lpMugshotData->mPicture.GetTexture(), lpPixels, lpMugshotData->mPicture.GetTextureSize());
        lpMugshotData->mbPictureValid = true;
        if ( lpImageManager->meImageTypeToSend == BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT )
        {
            lpMugshotData->mbPhotoFinishValid = true;
        }

        lpPlayerManager = lpImageManager->mpPlayerManager;
        CGS_ASSERT_AT(lpPlayerManager,
            "lpPlayerManager",
            CGS_ARTIST_FILE, 2249 /* ARTIST 0x82565010 */);

        lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        lpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        if ( lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID &&
             lpImageManager->mTakedownAggressorPlayerID != CgsNetwork::K_INVALID_PLAYER_ID )
        {
            lTakedownAggressorPlayerID = lpImageManager->mTakedownAggressorPlayerID;
            if ( lpImageManager->mbBroadcastCurrentImage )
            {
                lpImageManager->BroadcastImage(lpMugshotData);
            }
            else
            {
                lpImageManager->SendMugshotPicture(lTakedownAggressorPlayerID, lTakedownAggressorPlayerID, lLocalPlayerID);
            }
            lpImageManager->meState                 = E_IMAGE_MANAGER_STATE_SHOW_MY_MUGSHOT;
            lpImageManager->mbBroadcastCurrentImage = false;
        }
        else
        {
            lpImageManager->mbAbortCaptureThisFrame = true;
        }
    }

    // ----------------------------------------------------------------------------------
    // _GetCompressedGamerPicCallback
    //   The compressed gamer picture is ready: copy it into the local player's slot and ask
    //   for it to be saved under the slot's victim as the pending gamer-picture image type,
    //   which is then cleared.
    // ----------------------------------------------------------------------------------
    void NetworkImageManager::_GetCompressedGamerPicCallback(void* lpPixels, void* lpUserData)
    {
        CGS_ASSERT_AT(lpPixels,
            "lpPixels", CGS_ARTIST_FILE, 2304 /* ARTIST 0x8256FD6C */);
        CGS_ASSERT_AT(lpUserData,
            "lpUserData", CGS_ARTIST_FILE, 2305 /* ARTIST 0x8256FD90 */);
        NetworkImageManager* lpImageManager = static_cast<NetworkImageManager*>(lpUserData);
        CGS_ASSERT_AT(lpImageManager,
            "lpImageManager", CGS_ARTIST_FILE, 2307 /* ARTIST 0x8256FDAC */);

        CgsNetwork::PlayerManager* lpPlayerManager = lpImageManager->mpPlayerManager;
        CGS_ASSERT_AT(lpPlayerManager,
            "lpPlayerManager", CGS_ARTIST_FILE, 2311 /* ARTIST 0x8256FDD4 */);

        // The walk's id is tested, not its result (ARTIST 0x8256FDE8: the loaded local id against -1).
        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        lpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        if ( lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID )
        {
            MugshotData* lpMugshotData = lpImageManager->GetMugshotDataEntry(lLocalPlayerID);
            CGS_ASSERT_AT(lpMugshotData,
                "lpMugshotData", CGS_ARTIST_FILE, 2320 /* ARTIST 0x8256FE10 */);

            XMemCpy(lpMugshotData->mPicture.GetTexture(), lpPixels, lpMugshotData->mPicture.GetTextureSize());
            lpImageManager->RequestMugshotSave(lpMugshotData, lpMugshotData->mTakedownVictimPlayerID,
                                               lpImageManager->meImageTypeOfGamerPicToSave);
        }

        lpImageManager->meImageTypeOfGamerPicToSave = BrnGameState::GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }

    // ----------------------------------------------------------------------------------
    // GetImageMessageDataEntry  @ 0x8254A8B8  (DWARF spells the X360 callee GetImageMes)
    //   Linear-scan the in-flight ImageMessage send/recv table for the slot keyed by lPlayerID
    //   (mPlayerID, the entry's first field). Passing -1 finds the first free slot. Asserts +
    //   returns the (possibly null) entry on miss.
    // ----------------------------------------------------------------------------------
    NetworkImageManager::ImageMessageData* NetworkImageManager::GetImageMessageDataEntry(NetworkPlayerID lPlayerID)
    {
        ImageMessageData* lpEntry = 0;

        for ( s32 liIndex = 0; liIndex < KI_MAX_IMAGE_PLAYERS; ++liIndex )
        {
            if ( maImageData[liIndex].mPlayerID == lPlayerID )
            {
                lpEntry = &maImageData[liIndex];
                if ( lpEntry )
                    return lpEntry;
                break;
            }
        }

        CGS_ASSERT_AT(lpEntry,
            "lpEntry", CGS_ARTIST_FILE, 1264 /* ARTIST 0x8254A910 */);
        return lpEntry;
    }

    // ----------------------------------------------------------------------------------
    // GetMugshotDataEntry  @ 0x8254A940  (DWARF spells the X360 callee GetMugshotDataEn)
    //   Linear-scan the per-player mugshot table for the slot keyed by aggressor id
    //   (mTakedownAggressorPlayerID). Passing -1 finds the first free slot. Asserts + returns the
    //   (possibly null) entry on miss.
    // ----------------------------------------------------------------------------------
    NetworkImageManager::MugshotData* NetworkImageManager::GetMugshotDataEntry(NetworkPlayerID lPlayerID)
    {
        MugshotData* lpEntry = 0;

        for ( s32 liIndex = 0; liIndex < KI_MAX_MUGSHOT_PLAYERS; ++liIndex )
        {
            if ( maMugshotData[liIndex].mTakedownAggressorPlayerID == lPlayerID )
            {
                lpEntry = &maMugshotData[liIndex];
                if ( lpEntry )
                    return lpEntry;
                break;
            }
        }

        CGS_ASSERT_AT(lpEntry,
            "lpEntry", CGS_ARTIST_FILE, 1296 /* ARTIST 0x8254A994 */);
        return lpEntry;
    }

    // ----------------------------------------------------------------------------------
    // CheckMugshotPrivilege  @ 0x8254A9C8
    //   Resolve the local player's communications privilege for mugshot exchange. Reads the
    //   signed-in local controller index off the network manager, then queries the Xbox-LIVE
    //   communications privilege (XPRIVILEGE_COMMUNICATIONS == 247, then the friends-only variant
    //   246). If communications are allowed at all, the answer is taken from the camera manager's
    //   published privilege field (E_MUGSHOT_PRIVILEGE_FRIENDS when that field reads 2, else
    //   E_MUGSHOT_PRIVILEGE_ANYONE). Otherwise it is FRIENDS when the restricted query resolved a
    //   friends-only grant (pfResult == 1) and NOONE when it is fully blocked.
    // ----------------------------------------------------------------------------------
    NetworkImageManager::EMugshotPrivilege NetworkImageManager::CheckMugshotPrivilege()
    {
        EMugshotPrivilege leMugshotPrivilege = E_MUGSHOT_PRIVILEGE_ANYONE;

        CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1542 /* ARTIST 0x8254A9FC */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(), "mpNetworkModule->GetNetworkManager()",
                      CGS_ARTIST_FILE, 1543 /* ARTIST 0x8254AA2C */);

        const s32 liActiveUserIndex = mpNetworkModule->GetNetworkManager()->GetLocalUserControllerPort();
        CGS_ASSERT_AT(liActiveUserIndex >= 0, "liActiveUserIndex >= 0",
                      CGS_ARTIST_FILE, 1545 /* ARTIST 0x8254AA5C */);
        CGS_ASSERT_AT(liActiveUserIndex < CgsInput::KU_NUMBER_OF_PADS,
                      "liActiveUserIndex < CgsInput::KU_NUMBER_OF_PADS",
                      CGS_ARTIST_FILE, 1546 /* ARTIST 0x8254AA80 */);

        BOOL lbPrivilegeResult;   // X360 [sp+50h] pfResult BYREF (only [0] is read)

        // ARTIST 0x8254AA94..0x8254AB94: a failed communications query (non-zero) and a granted one
        // (result == 1) both fall to the camera block; only a successful query that grants nothing
        // asks the friends-only privilege, and that answer returns at once. The friends-only query
        // sits after the camera block in ARTIST's layout (0x8254AB60).
        if ( XUserCheckPrivilege(liActiveUserIndex, static_cast<XPRIVILEGE_TYPE>(KU_XPRIVILEGE_COMMUNICATIONS), &lbPrivilegeResult) == 0 )
        {
            if ( lbPrivilegeResult == 1 )
            {
                leMugshotPrivilege = E_MUGSHOT_PRIVILEGE_ANYONE;
            }
            else if ( XUserCheckPrivilege(liActiveUserIndex, static_cast<XPRIVILEGE_TYPE>(KU_XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY), &lbPrivilegeResult) == 0 )
            {
                if ( lbPrivilegeResult == 1 )
                {
                    leMugshotPrivilege = E_MUGSHOT_PRIVILEGE_FRIENDS;
                }
                else
                {
                    leMugshotPrivilege = E_MUGSHOT_PRIVILEGE_NOONE;
                }
            }
        }

        // Only an unrestricted privilege asks the camera (DWARF :1578, the block of lpCamera): ARTIST threads the
        // restricted results past this block to the one return (0x8254AB3C..0x8254AB54, 0x8254AB78).
        if ( leMugshotPrivilege == E_MUGSHOT_PRIVILEGE_ANYONE )
        {
            CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1580 /* ARTIST 0x8254AACC */);
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(), "mpNetworkModule->GetNetworkManager()",
                          CGS_ARTIST_FILE, 1581 /* ARTIST 0x8254AAF4 */);

            CameraX360* lpCamera = mpNetworkModule->GetNetworkManager()->GetCamera();
            CGS_ASSERT_AT(lpCamera, "lpCamera", CGS_ARTIST_FILE, 1586 /* ARTIST 0x8254AB28 */);

            // The camera's user setting decides: friends-only restricts mugshots to friends.
            if ( lpCamera->GetUserSetting() == KI_CAMERA_USER_FRIENDS_ONLY )
            {
                leMugshotPrivilege = E_MUGSHOT_PRIVILEGE_FRIENDS;
            }
        }

        return leMugshotPrivilege;
    }

    // Build the unique id (name + XUID) of lNetworkPlayerID from its lobby player parameters.
    void NetworkImageManager::GetUniqueIDByPlayerID(NetworkPlayerID lNetworkPlayerID,
                                                    CgsNetwork::UniquePlayerIDX360* lpUniqueID)
    {
        PlayerParams lPlayerParams;

        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 2188 /* ARTIST 0x8256BDD4 */);
        BrnNetworkManager* lpNetworkManager = mpNetworkModule->GetNetworkManager();
        CGS_ASSERT_AT(lpNetworkManager,
            "lpNetworkManager",
            CGS_ARTIST_FILE, 2190 /* ARTIST 0x8256BE04 */);
        BrnServerInterface* lpServerInterface = lpNetworkManager->GetServerInterface();
        CGS_ASSERT_AT(lpServerInterface,
            "lpServerInterface",
            CGS_ARTIST_FILE, 2192 /* ARTIST 0x8256BE2C */);

        lPlayerParams.Prepare();
        lpServerInterface->GetGameComponent()->GetPlayerParametersByPlayerID(lNetworkPlayerID, &lPlayerParams);
        lpUniqueID->Construct(&lPlayerParams);
    }
} // namespace BrnNetwork
