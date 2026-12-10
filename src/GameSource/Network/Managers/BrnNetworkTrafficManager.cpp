// ============================================================================
// b5-decomp/src/GameSource/Network/Managers/BrnNetworkTrafficManager.cpp
// ============================================================================
// BrnNetwork::TrafficManager -- lifecycle, session hooks, restart-traffic handshake,
// hull-sync send/receive, crashing-traffic buffering and traffic-hash divergence
// detection. Layout and member map: BrnNetworkTrafficManager.h.
//
// Lines the console build writes to the shared network debug stream (the "NWTRAF:",
// "DIVERGENCE:" and "WARNING:" progress lines) have no sink in this tree; they are
// dropped at their call sites, which keep every value computation and call the
// console performs around them.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkTrafficManager.cpp"
#include "GameSource/Network/Managers/BrnNetworkTrafficManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations

#include <cstring>                                                                        // std::memcpy / std::memset
#include <xtl.h>                                                                          // XMemSet
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"                                   // CgsCore::MemSet / MemCpy (ARTIST calls XMemSet / XMemCpy)

#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"                       // CgsNumeric::Max
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // CgsDev::DebugInterface
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"                 // UInt16IsLarger(OrEqual)Wrapped
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessageWithPlayerIDs.h"    // GetSendingPlayerID
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                      // CgsNetwork::NetworkPlayer
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                      // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"                           // CgsNetwork::TimeManager
#include "GameSource/Network/BrnNetworkModule.h"                                          // BrnNetworkModule accessors
#include "GameSource/Network/BrnNetworkManager.h"                                         // GetLocalConsoleFrameRate / GetPlayerManager
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"  // traffic network IO
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"        // BrnTraffic::KU_INVALID_HULL
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"      // crash network IO
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                // NetworkOutRestartTrafficEvent
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                    // CgsCore::SnPrintf
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"          // Draw2DText
#include "GameShared/GameClasses/Network/StartTime/CgsStartTimeManager.h"                   // AreWeSyncingTime
#include "GameShared/GameClasses/Development/CgsStrStream.h"                             // CgsDev::StrStream (streamed assert)
namespace BrnNetwork
{
    namespace
    {
        // Message-type slots the traffic manager registers with every network player.
        const s32 KI_HULL_SYNC_MESSAGE_TYPE         = 13;
        const s32 KI_TRAFFIC_HASH_MESSAGE_TYPE      = 14;
        const s32 KI_CRASHING_TRAFFIC_MESSAGE_TYPE  = 16;
        const s32 KI_RESTART_TRAFFIC_MESSAGE_TYPE   = 28;

        // A restart is scheduled this many seconds ahead of the local frame (the frame-rate
        // enumerators are the literal Hz values, so the product is a frame count).
        const s32 KI_RESTART_TRAFFIC_DELAY_SECONDS  = 5;

        // Frames after a traffic reset during which messages are still compared against it.
        const u16 KU16_RESET_FRAME_LIFETIME         = 2000;

    }

    // The debug overlay's file-scope constants, under DWARF's names (BrnNetworkTrafficManager.cpp:45..64; the
    // dump prints them without `extern`, so they have internal linkage). ARTIST keeps each text size and string in
    // .rdata in this order (0x8207C62C size, 0x8207C630 "Traffic Divergence", 0x8207C644 size, 0x8207C648
    // "Traffic running %.01fs in the past", 0x8207C66C size, 0x8207C670 "Network Traffic restart pending, frame %u"),
    // the colours as .data words (0x82F2998C / 0x82F29998 / 0x82F299A4) and the positions as .bss vectors
    // (0x82FB6D00 / 0x82FB6C00 / 0x82FB6C10) built at start-up (0x82C58800.., 0x82C588..) from the X / Y words ARTIST
    // holds in .data (0x82F29990.. : 251.3, 158.0, 586.9, 158.0, 536.85, 133.0). The original's initialisers for
    // those six words are not recovered (the XDK emits a .data word for a const float only when its initialiser
    // names another constant; a literal folds to .rdata), so the values are written as literals. Remaining
    // difference: the X / Y reads of the start-up vector initialisers.
    static const rw::RGBA KU_TRAFFIC_DIVERGED_TEXT_COLOUR(230, 0, 0, 255);   // ARTIST 0x82F2998C
    static const f32      KF_TRAFFIC_DIVERGED_TEXT_SIZE = 22.0f;             // ARTIST 0x8207C62C
    static const char     KAC_TRAFFIC_DIVERGED_TEXT[19] = "Traffic Divergence";   // ARTIST 0x8207C630
    static const f32      KF_TRAFFIC_DIVERGED_TEXT_POS_X = 251.3f;           // ARTIST 0x82F29990
    static const f32      KF_TRAFFIC_DIVERGED_TEXT_POS_Y = 158.0f;           // ARTIST 0x82F29994
    static const Vector2  K_TRAFFIC_DIVERGED_TEXT_POS(KF_TRAFFIC_DIVERGED_TEXT_POS_X, KF_TRAFFIC_DIVERGED_TEXT_POS_Y);

    static const rw::RGBA KU_TRAFFIC_IN_PAST_TEXT_COLOUR(200, 100, 0, 255);  // ARTIST 0x82F29998
    static const f32      KF_TRAFFIC_IN_PAST_TEXT_SIZE = 22.0f;              // ARTIST 0x8207C644
    static const char     KAC_TRAFFIC_IN_PAST_TEXT[35] = "Traffic running %.01fs in the past";   // ARTIST 0x8207C648
    static const f32      KF_TRAFFIC_IN_PAST_TEXT_POS_X = 586.9f;            // ARTIST 0x82F2999C
    static const f32      KF_TRAFFIC_IN_PAST_TEXT_POS_Y = 158.0f;            // ARTIST 0x82F299A0
    static const Vector2  K_TRAFFIC_IN_PAST_TEXT_POS(KF_TRAFFIC_IN_PAST_TEXT_POS_X, KF_TRAFFIC_IN_PAST_TEXT_POS_Y);

    static const rw::RGBA KU_TRAFFIC_RESTART_PENDING_TEXT_COLOUR(0, 100, 200, 255);   // ARTIST 0x82F299A4
    static const f32      KF_TRAFFIC_RESTART_PENDING_TEXT_SIZE = 22.0f;      // ARTIST 0x8207C66C
    static const char     KAC_TRAFFIC_RESTART_PENDING_TEXT[42] = "Network Traffic restart pending, frame %u";   // ARTIST 0x8207C670
    static const f32      KF_TRAFFIC_RESTART_PENDING_TEXT_POS_X = 536.85004f;   // ARTIST 0x82F299A8 (word 0x44063667)
    static const f32      KF_TRAFFIC_RESTART_PENDING_TEXT_POS_Y = 133.0f;    // ARTIST 0x82F299AC
    static const Vector2  K_TRAFFIC_RESTART_PENDING_TEXT_POS(KF_TRAFFIC_RESTART_PENDING_TEXT_POS_X, KF_TRAFFIC_RESTART_PENDING_TEXT_POS_Y);

    // =========================================================================
    // BufferedMessage::operator=
    // A plain whole-object copy: the head (frame, owner, count) then all 24 records.
    // =========================================================================
    TrafficManager::BufferedMessage& TrafficManager::BufferedMessage::operator=(const BufferedMessage& lOther)
    {
        mu16FramesSinceRoundStart  = lOther.mu16FramesSinceRoundStart;
        mOwningNetworkPlayerID     = lOther.mOwningNetworkPlayerID;
        miCrashingTrafficDataCount = lOther.miCrashingTrafficDataCount;

        for (s32 liIndex = 0; liIndex < KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE; ++liIndex)
        {
            maCrashingTrafficData[liIndex].mu16VehicleID = lOther.maCrashingTrafficData[liIndex].mu16VehicleID;
            maCrashingTrafficData[liIndex].mMatrix       = lOther.maCrashingTrafficData[liIndex].mMatrix;
        }
        return *this;
    }

    // =========================================================================
    // Constructor
    // Per slot the console installs the message vtables, marks the two hull-sync arrays and
    // the slot's own buffered-hull array unconstructed (-1) and default-constructs the two
    // 24-record CrashingTrafficData arrays, all in the member constructors of one loop
    // (ARTIST 0x827E2B6C..0x827E2BD4); the -1 stores are CgsContainers::Array's own
    // constructor, so the body adds nothing (a second MarkUnconstructed pass is not there).
    // =========================================================================
    TrafficManager::TrafficManager()
    {
    }

    // =========================================================================
    // Construct
    // =========================================================================
    void TrafficManager::Construct(BrnNetworkModule* lpNetworkModule,
                                   CgsNetwork::PlayerManager* lpPlayerManager,
                                   CgsNetwork::TimeManager* lpTimeManager)
    {
        s32 liIndex;   // DWARF BrnNetworkTrafficManager.cpp:104

        mpNetworkModule = lpNetworkModule;
        mpPlayerManager = lpPlayerManager;
        mpTimeManager   = lpTimeManager;

        miNumMessagesBuffered   = 0;
        mu16LastBufferReadFrame = CgsNetwork::KU16_INVALID_FRAME;

        mbHasRoundStarted        = false;
        mbSuppressTrafficRestart = false;
        mbRestartNetworkTraffic  = false;
        // ARTIST stores the single 64-bit zero twice back to back (0x82558FA8, 0x82559100): the source
        // clears the array twice.
        mPendingTrafficResetBitArray.UnSetAll();
        mPendingTrafficResetBitArray.UnSetAll();
        mbSuppressingHullSyncsUntilReset = false;

        ClearCrashingTraffic();
        ResetData();

        for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            maTrafficData[liIndex].mPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
            maTrafficData[liIndex].mHullSyncMessageSend.Construct();
            maTrafficData[liIndex].mHullSyncMessageRecv.Construct();
            maTrafficData[liIndex].mCrashingTrafficMessageSend.Construct();
            maTrafficData[liIndex].mCrashingTrafficMessageRecv.Construct();
            maTrafficData[liIndex].mRestartTrafficMessageSend.Construct();
            maTrafficData[liIndex].mRestartTrafficMessageRecv.Construct();
            maTrafficData[liIndex].mBufferedHullActivates.Construct();
            maTrafficData[liIndex].mTrafficHashMessageSend.Construct();
            maTrafficData[liIndex].mTrafficHashMessageRecv.Construct();
            maTrafficData[liIndex].mbIsThereCrashingTrafficToSend = false;
        }

        mbLastHashDataValid      = false;
        mbShowTrafficDivergence  = true;
        mbHasTrafficDiverged     = false;
        mbIsThisMachineInThePast = false;
        miInThePastAmount        = 0;
        maStoredTrafficHashes.Construct();
        muCurrentTrafficUpdateFrame = 0;
        mbSyncingTime = false;
    }

    // =========================================================================
    // Prepare -- registers the divergence overlay toggle with the debug menu.
    // =========================================================================
    bool TrafficManager::Prepare()
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.RegisterVariable(&mbShowTrafficDivergence, "Network", "Show Traffic Divergence");
        return true;
    }

    // =========================================================================
    // Release -- nothing to release (the console body is a shared `return true` leaf).
    // =========================================================================
    bool TrafficManager::Release()
    {
        return true;
    }

    // =========================================================================
    // Destruct -- the Construct reset without re-binding the collaborators.
    // =========================================================================
    void TrafficManager::Destruct()
    {
        s32 liIndex;   // DWARF BrnNetworkTrafficManager.cpp:165

        miNumMessagesBuffered   = 0;
        mu16LastBufferReadFrame = CgsNetwork::KU16_INVALID_FRAME;
        mbHasRoundStarted        = false;
        mbSuppressTrafficRestart = false;
        // ARTIST stores the single 64-bit zero twice back to back (0x82558FA8, 0x82559100): the source
        // clears the array twice.
        mPendingTrafficResetBitArray.UnSetAll();
        mPendingTrafficResetBitArray.UnSetAll();

        ClearCrashingTraffic();
        ResetData();

        for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            maTrafficData[liIndex].mPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
            maTrafficData[liIndex].mHullSyncMessageSend.Construct();
            maTrafficData[liIndex].mHullSyncMessageRecv.Construct();
            maTrafficData[liIndex].mCrashingTrafficMessageSend.Construct();
            maTrafficData[liIndex].mCrashingTrafficMessageRecv.Construct();
            maTrafficData[liIndex].mRestartTrafficMessageSend.Construct();
            maTrafficData[liIndex].mRestartTrafficMessageRecv.Construct();
            maTrafficData[liIndex].mBufferedHullActivates.Construct();
            maTrafficData[liIndex].mTrafficHashMessageSend.Construct();
            maTrafficData[liIndex].mTrafficHashMessageRecv.Construct();
            maTrafficData[liIndex].mbIsThereCrashingTrafficToSend = false;
        }

        mbSyncingTime = false;
    }

    // =========================================================================
    // ClearCrashingTraffic -- empties the buffered crashing-traffic messages.
    // =========================================================================
    void TrafficManager::ClearCrashingTraffic()
    {
        s32 liIndex;   // DWARF :461

        miNumMessagesBuffered   = 0;
        mu16LastBufferReadFrame = CgsNetwork::KU16_INVALID_FRAME;

        for (liIndex = 0; liIndex < KI_MAX_BUFFERED_CRASHING_TRAFFIC_MESSAGES; ++liIndex)
        {
            maBufferedCrashingTrafficMessages[liIndex].mu16FramesSinceRoundStart  = CgsNetwork::KU16_INVALID_FRAME;
            maBufferedCrashingTrafficMessages[liIndex].mOwningNetworkPlayerID     = CgsNetwork::KI_INVALID_PLAYER_ID;
            maBufferedCrashingTrafficMessages[liIndex].miCrashingTrafficDataCount = -1;
            CgsCore::MemSet(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData, 0,
                            sizeof(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData));
        }
    }

    // =========================================================================
    // ResetData -- forgets the pending restart and the stored traffic hashes.
    // =========================================================================
    void TrafficManager::ResetData()
    {
        miNumRestartMessagesBuffered = 0;
        mu16LastTrafficResetFrame   = CgsNetwork::KU16_INVALID_FRAME;
        mu16NumFramesSinceLastReset = CgsNetwork::KU16_INVALID_FRAME;
        mBufferedRestartTrafficMessage.mu16RestartFrame = CgsNetwork::KU16_INVALID_FRAME;
        CgsCore::MemSet(mBufferedRestartTrafficMessage.mau16ActiveHulls, -1,
                        sizeof(mBufferedRestartTrafficMessage.mau16ActiveHulls));

        mbLastHashDataValid      = false;
        mbHasTrafficDiverged     = false;
        mbIsThisMachineInThePast = false;
        miInThePastAmount        = 0;
        maStoredTrafficHashes.Clear();
        muCurrentTrafficUpdateFrame = 0;
    }

    // =========================================================================
    // GetTrafficSyncDataEntry -- the slot owned by lPlayerID (asserts when none is).
    // =========================================================================
    TrafficManager::TrafficSyncData* TrafficManager::GetTrafficSyncDataEntry(NetworkPlayerID lPlayerID)
    {
        const char* const lpcFile = "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkTrafficManager.cpp";
        CGS_ASSERT_AT(lPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID,
            "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", lpcFile, 659 /* ARTIST 0x82545A70 */);

        for (s32 liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            if (maTrafficData[liIndex].mPlayerID == lPlayerID)
            {
                return &maTrafficData[liIndex];
            }
        }

        // ARTIST 0x82545AA8 streams the signed player ID and a newline on lookup failure.
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer,
                                     CgsDev::Assert::giMessageBufferSize);
        lStrStream << "No entry for this player: ";
        lStrStream << lPlayerID << "\n";
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(lpcFile, 669));
        CgsDev::Assert::EndAssert();
        return 0;
    }

    // =========================================================================
    // AddPlayer -- claims a free slot and registers the four traffic message types.
    // =========================================================================
    void TrafficManager::AddPlayer(NetworkPlayerID lPlayerID)
    {
        // DWARF BrnNetworkTrafficManager.cpp:358-360 declares the three locals up front;
        // ARTIST 0x82561B68 clears lpDataEntry before the first assert.
        s32                        liIndex;
        TrafficSyncData*           lpDataEntry = 0;
        CgsNetwork::NetworkPlayer* lpNetworkPlayer;

        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 362 /* ARTIST 0x82561B98 */);

        lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer != 0)
        {
            for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
            {
                if (maTrafficData[liIndex].mPlayerID == CgsNetwork::KI_INVALID_PLAYER_ID)
                {
                    lpDataEntry = &maTrafficData[liIndex];
                    break;
                }
            }
            CGS_ASSERT_AT(lpDataEntry != 0,
                "lpDataEntry",
                CGS_ARTIST_FILE, 376 /* ARTIST 0x82561C10 */);

            lpDataEntry->mPlayerID = lPlayerID;
            lpDataEntry->mBufferedHullActivates.Clear();
            lpDataEntry->mHullSyncMessageRecv.Construct();
            lpDataEntry->mHullSyncMessageSend.Construct();

            RegisterMessages(lpNetworkPlayer, lpDataEntry);
        }
    }

    // =========================================================================
    // RemovePlayer -- unregisters the message types and frees the player's slot.
    // =========================================================================
    void TrafficManager::RemovePlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 403 /* ARTIST 0x82550E78 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer == 0)
        {
            return;
        }

        lpNetworkPlayer->UnRegisterMessageType(KI_HULL_SYNC_MESSAGE_TYPE);
        lpNetworkPlayer->UnRegisterMessageType(KI_CRASHING_TRAFFIC_MESSAGE_TYPE);
        lpNetworkPlayer->UnRegisterMessageType(KI_RESTART_TRAFFIC_MESSAGE_TYPE);
        lpNetworkPlayer->UnRegisterMessageType(KI_TRAFFIC_HASH_MESSAGE_TYPE);

        TrafficSyncData* lpDataEntry = GetTrafficSyncDataEntry(lPlayerID);
        lpDataEntry->mPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        lpDataEntry->mBufferedHullActivates.Clear();
        lpDataEntry->mHullSyncMessageRecv.Release();
        lpDataEntry->mHullSyncMessageSend.Release();
    }

    // =========================================================================
    // RegisterMessages -- hull sync and restart traffic are reliable (callbacks with this
    // manager as user data); crashing traffic and the traffic hash are unreliable.
    // =========================================================================
    void TrafficManager::RegisterMessages(CgsNetwork::NetworkPlayer* lpNetworkPlayer, TrafficSyncData* lpDataEntry)
    {
        lpNetworkPlayer->RegisterMessageType(KI_HULL_SYNC_MESSAGE_TYPE,
                                             sizeof(HullSyncMessage),
                                             &lpDataEntry->mHullSyncMessageSend,
                                             &lpDataEntry->mHullSyncMessageRecv,
                                             &TrafficManager::_HullSyncMessageArrivedCallback,
                                             &TrafficManager::_HullSyncMessageDeliveredCallback,
                                             this);
        lpNetworkPlayer->RegisterMessageType(KI_CRASHING_TRAFFIC_MESSAGE_TYPE,
                                             sizeof(CrashingTrafficMessage),
                                             &lpDataEntry->mCrashingTrafficMessageSend,
                                             &lpDataEntry->mCrashingTrafficMessageRecv,
                                             0, 0, 0);
        lpNetworkPlayer->RegisterMessageType(KI_RESTART_TRAFFIC_MESSAGE_TYPE,
                                             sizeof(RestartTrafficMessage),
                                             &lpDataEntry->mRestartTrafficMessageSend,
                                             &lpDataEntry->mRestartTrafficMessageRecv,
                                             &TrafficManager::_RestartTrafficMessageArrivedCallback,
                                             &TrafficManager::_RestartTrafficMessageDeliveredCallback,
                                             this);
        lpNetworkPlayer->RegisterMessageType(KI_TRAFFIC_HASH_MESSAGE_TYPE,
                                             sizeof(TrafficHashMessage),
                                             &lpDataEntry->mTrafficHashMessageSend,
                                             &lpDataEntry->mTrafficHashMessageRecv,
                                             0, 0, 0);
    }

    // =========================================================================
    // Disconnected -- ends the round and removes every remaining player.
    // =========================================================================
    void TrafficManager::Disconnected()
    {
        OnRoundFinish();

        for (s32 liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            if (maTrafficData[liIndex].mPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID)
            {
                RemovePlayer(maTrafficData[liIndex].mPlayerID);
                CGS_ASSERT_AT(maTrafficData[liIndex].mPlayerID == CgsNetwork::KI_INVALID_PLAYER_ID,
                    "maTrafficData[liIndex].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID",
                    CGS_ARTIST_FILE, 447 /* ARTIST 0x825591F8 */);
            }
        }
    }

    // =========================================================================
    // Session hooks
    // =========================================================================
    // DWARF BrnNetworkTrafficManager.cpp:503 lists liIndex as this function's own local and its call list
    // names CgsCore::MemSet (an inlined callee), not ClearCrashingTraffic: the buffered-message loop is
    // written out here (ARTIST 0x82550F34..0x82550F68 holds it inline while keeping ClearCrashingTraffic
    // 0x82545978 as a function of its own), then ResetData is called (0x82550F70).
    void TrafficManager::OnGameLaunching()
    {
        s32 liIndex;

        miNumMessagesBuffered   = 0;
        mu16LastBufferReadFrame = CgsNetwork::KU16_INVALID_FRAME;
        for (liIndex = 0; liIndex < KI_MAX_BUFFERED_CRASHING_TRAFFIC_MESSAGES; ++liIndex)
        {
            maBufferedCrashingTrafficMessages[liIndex].mu16FramesSinceRoundStart  = CgsNetwork::KU16_INVALID_FRAME;
            maBufferedCrashingTrafficMessages[liIndex].mOwningNetworkPlayerID     = CgsNetwork::KI_INVALID_PLAYER_ID;
            maBufferedCrashingTrafficMessages[liIndex].miCrashingTrafficDataCount = -1;
            CgsCore::MemSet(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData, 0,
                            sizeof(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData));
        }
        ResetData();
    }

    void TrafficManager::OnGameStart()
    {
        ClearCrashingTraffic();
        mu16LastTrafficResetFrame   = CgsNetwork::KU16_INVALID_FRAME;
        mu16NumFramesSinceLastReset = CgsNetwork::KU16_INVALID_FRAME;
    }

    void TrafficManager::OnRoundStart(bool lbSuppressHullSyncsUntilReset)
    {
        mbHasRoundStarted        = true;
        mbLastHashDataValid      = false;
        mbHasTrafficDiverged     = false;
        mbIsThisMachineInThePast = false;
        miInThePastAmount        = 0;
        maStoredTrafficHashes.Clear();
        muCurrentTrafficUpdateFrame      = 0;
        mbSuppressingHullSyncsUntilReset = false;

        ClearCrashingTraffic();

        if (lbSuppressHullSyncsUntilReset)
        {
            mbSuppressingHullSyncsUntilReset = true;
        }

        mu16LastTrafficResetFrame   = CgsNetwork::KU16_INVALID_FRAME;
        mu16NumFramesSinceLastReset = CgsNetwork::KU16_INVALID_FRAME;
        mPendingTrafficResetBitArray.UnSetAll();
    }

    // DWARF :574 lists liIndex and its call list names CgsCore::MemSet and BitArray<7>::UnSetAll only: the
    // buffered-message loop is this function's own text (ARTIST 0x82550FB8..0x82550FF4), ResetData stays a
    // call (0x82550FFC); the callers OnLeaveGame (a 4-byte tail branch, 0x82551018) and Disconnected
    // (0x825591A8) call it out of line.
    void TrafficManager::OnRoundFinish()
    {
        s32 liIndex;

        mbHasRoundStarted = false;
        miNumMessagesBuffered   = 0;
        mu16LastBufferReadFrame = CgsNetwork::KU16_INVALID_FRAME;
        for (liIndex = 0; liIndex < KI_MAX_BUFFERED_CRASHING_TRAFFIC_MESSAGES; ++liIndex)
        {
            maBufferedCrashingTrafficMessages[liIndex].mu16FramesSinceRoundStart  = CgsNetwork::KU16_INVALID_FRAME;
            maBufferedCrashingTrafficMessages[liIndex].mOwningNetworkPlayerID     = CgsNetwork::KI_INVALID_PLAYER_ID;
            maBufferedCrashingTrafficMessages[liIndex].miCrashingTrafficDataCount = -1;
            CgsCore::MemSet(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData, 0,
                            sizeof(maBufferedCrashingTrafficMessages[liIndex].maCrashingTrafficData));
        }
        ResetData();
        mPendingTrafficResetBitArray.UnSetAll();
    }

    void TrafficManager::OnLeaveGame()
    {
        OnRoundFinish();
    }

    // =========================================================================
    // SuppressTrafficRestart
    // =========================================================================
    void TrafficManager::SuppressTrafficRestart(bool lbSuppress)
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "ONLINE TRAFFIC MANAGER: suppressing allowed to "
            << lbSuppress << "\n";
        mbSuppressTrafficRestart = lbSuppress;
    }

    // =========================================================================
    // RestartNetworkTraffic -- flags lPlayerID's slot as waiting for a traffic reset.
    // =========================================================================
    void TrafficManager::RestartNetworkTraffic(NetworkPlayerID lPlayerID)
    {
        const s32 liTrafficDataIndex = GetIndexOfPlayerInTrafficData(lPlayerID);
        CGS_ASSERT_AT(liTrafficDataIndex >= 0, "liTrafficDataIndex >= 0", CGS_ARTIST_FILE, 622);
        CGS_ASSERT_AT(liTrafficDataIndex < ::KI_MAX_NETWORK_PLAYERS, "liTrafficDataIndex < KI_MAX_NETWORK_PLAYERS",
                      CGS_ARTIST_FILE, 623);

        // BitArray::SetBit's inlined range check; the console streams the index and the
        // bit count after this prefix.
        mPendingTrafficResetBitArray.SetBit(static_cast<u32>(liTrafficDataIndex));
    }

    // =========================================================================
    // IsTrafficSystemResetPending
    // =========================================================================
    bool TrafficManager::IsTrafficSystemResetPending()
    {
        return miNumRestartMessagesBuffered > 0;
    }

    // =========================================================================
    // OnTrafficRestarted -- the traffic system has reset: drop hash and crash state.
    // =========================================================================
    void TrafficManager::OnTrafficRestarted()
    {
        mbLastHashDataValid      = false;
        mbHasTrafficDiverged     = false;
        mbIsThisMachineInThePast = false;
        miInThePastAmount        = 0;
        maStoredTrafficHashes.Clear();
        muCurrentTrafficUpdateFrame      = 0;
        mbSuppressingHullSyncsUntilReset = false;
        ClearCrashingTraffic();
    }

    // =========================================================================
    // UpdateRestartTraffic -- runs the restart handshake and ages the last reset frame.
    // =========================================================================
    void TrafficManager::UpdateRestartTraffic()
    {
        HandleSendingRestartTrafficMessages();
        ProcessBufferedRestartTrafficMessages();

        if (mu16LastTrafficResetFrame != CgsNetwork::KU16_INVALID_FRAME)
        {
            ++mu16NumFramesSinceLastReset;
            if (mu16NumFramesSinceLastReset >= KU16_RESET_FRAME_LIFETIME)
            {
                mu16LastTrafficResetFrame   = CgsNetwork::KU16_INVALID_FRAME;
                mu16NumFramesSinceLastReset = CgsNetwork::KU16_INVALID_FRAME;
            }
        }
    }

    // =========================================================================
    // HandleSendingRestartTrafficMessages
    // When a restart is wanted (flagged locally or requested for any slot) and the round
    // is running, snapshot the active traffic hulls per active race car and broadcast a
    // restart a few seconds ahead, then buffer the same restart locally.
    // =========================================================================
    void TrafficManager::HandleSendingRestartTrafficMessages()
    {
        mbRestartNetworkTraffic = mbRestartNetworkTraffic || !mPendingTrafficResetBitArray.IsZero();
        if (!mbRestartNetworkTraffic || !mbHasRoundStarted)
        {
            return;
        }

        CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 1019);
        CGS_ASSERT_AT(mpNetworkModule->GetTrafficOutputInterface() != 0,
                   "mpNetworkModule->GetTrafficOutputInterface()", CGS_ARTIST_FILE, 1020);
        const BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface* lpTrafficOutput =
            mpNetworkModule->GetTrafficOutputInterface();
        CGS_ASSERT_AT(mpPlayerManager != 0, "mpPlayerManager", CGS_ARTIST_FILE, 1025);
        CGS_ASSERT_AT(mpTimeManager != 0, "mpTimeManager", CGS_ARTIST_FILE, 1026);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager() != 0, "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 1027);

        const u16 lu16FramesSinceStart = mpTimeManager->GetU16FrameCountSinceStart();
        const s32 liLocalFrameRate =
            static_cast<s32>(mpNetworkModule->GetNetworkManager()->GetLocalConsoleFrameRate());
        u16 lu16RestartFrame = static_cast<u16>(lu16FramesSinceStart + KI_RESTART_TRAFFIC_DELAY_SECONDS * liLocalFrameRate);
        if (lu16RestartFrame == CgsNetwork::KU16_INVALID_FRAME)
        {
            lu16RestartFrame = 0;
        }

        u16 lau16ActiveHulls[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        CgsCore::MemCpy(lau16ActiveHulls, lpTrafficOutput->GetActiveHulls(), sizeof(lau16ActiveHulls));

        NetworkPlayerID laPlayerIDsForActiveHulls[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0; leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leIndex++)
        {
            const NetworkPlayerID lPlayerID = mpNetworkModule->GetNetworkPlayerID(leIndex);
            if (lPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID)
            {
                // A car with a player but no active hull yet: try again next frame.
                if (lpTrafficOutput->GetActiveHulls()[leIndex] == BrnTraffic::KU_INVALID_HULL)
                {
                    return;
                }
            }
            laPlayerIDsForActiveHulls[leIndex] = lPlayerID;
        }

        NetworkPlayerID lPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        if (mpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            do
            {
                CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
                if (lpNetworkPlayer != 0)
                {
                    RestartTrafficMessage* lpRestartTrafficMessage = static_cast<RestartTrafficMessage*>(
                        lpNetworkPlayer->GetRegisteredSendMessage(KI_RESTART_TRAFFIC_MESSAGE_TYPE));
                    CGS_ASSERT_AT(!lpRestartTrafficMessage->IsMessageValid(), "!lpRestartTrafficMessage->IsMessageValid()", CGS_ARTIST_FILE, 1065);
                    lpRestartTrafficMessage->PrepareForSend(mpTimeManager->GetU16FrameCount(), lu16RestartFrame,
                                                            lau16ActiveHulls, laPlayerIDsForActiveHulls);
                }
            }
            while (mpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED));
        }

        BufferedRestartMessage lRestartMessage;
        lRestartMessage.mu16RestartFrame = lu16RestartFrame;
        CgsCore::MemCpy(lRestartMessage.mau16ActiveHulls, lpTrafficOutput->GetActiveHulls(),
                        sizeof(lRestartMessage.mau16ActiveHulls));
        BufferRestartTrafficMessage(lRestartMessage);

        mbRestartNetworkTraffic = false;
        mPendingTrafficResetBitArray.UnSetAll();
    }

    // =========================================================================
    // BufferRestartTrafficMessage -- keeps the latest-frame restart request.
    // =========================================================================
    void TrafficManager::BufferRestartTrafficMessage(BufferedRestartMessage lBufferedRestartMessage)
    {
        // DWARF cpp:1126: the new request replaces the buffered one when none is buffered or its frame
        // is later (wrapped); the log lines (ARTIST 0x82545C9C..0x82545E78, 0x82545F68..0x82546050)
        // print the frame and the eight hull ids of each request, comma separated.
        if (miNumRestartMessagesBuffered == 0
            || CgsNetwork::UInt16IsLargerWrapped(lBufferedRestartMessage.mu16RestartFrame,
                                                 mBufferedRestartTrafficMessage.mu16RestartFrame))
        {
            u32 luPlayer;
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "NWTRAF: Setting reset message to fr=" << lBufferedRestartMessage.mu16RestartFrame << ", hulls=";
            for (luPlayer = 0; luPlayer < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++luPlayer)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << lBufferedRestartMessage.mau16ActiveHulls[luPlayer] << ",";
            }
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";

            mBufferedRestartTrafficMessage = lBufferedRestartMessage;
            miNumRestartMessagesBuffered   = 1;
        }
        else
        {
            u32 luPlayer;
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "NWTRAF: IGNORING reset message fr=" << lBufferedRestartMessage.mu16RestartFrame << ", hulls=";
            for (luPlayer = 0; luPlayer < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++luPlayer)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << lBufferedRestartMessage.mau16ActiveHulls[luPlayer] << ",";
            }
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "NWTRAF: ...in favour of reset message fr=" << mBufferedRestartTrafficMessage.mu16RestartFrame
                << ", hulls=";
            for (luPlayer = 0; luPlayer < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++luPlayer)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << mBufferedRestartTrafficMessage.mau16ActiveHulls[luPlayer] << ",";
            }
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";

            CGS_ASSERT_AT(mBufferedRestartTrafficMessage.mu16RestartFrame != CgsNetwork::KU16_INVALID_FRAME,
                       "mBufferedRestartTrafficMessage.mu16RestartFrame != KU16_INVALID_FRAME", CGS_ARTIST_FILE, 1164);

            if (lBufferedRestartMessage.mu16RestartFrame == mBufferedRestartTrafficMessage.mu16RestartFrame)
            {
                for (luPlayer = 0; luPlayer < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++luPlayer)
                {
                    CGS_ASSERT_STREAM_AT(mBufferedRestartTrafficMessage.mau16ActiveHulls[luPlayer]
                                             == lBufferedRestartMessage.mau16ActiveHulls[luPlayer],
                               "We've been told to restart the traffic twice on the same frame, but the hulls to activate are different", CGS_ARTIST_FILE, 1172);
                }
            }
        }
    }

    // =========================================================================
    // IsTrafficRestartRequired -- hands out the buffered restart once its frame arrives.
    // =========================================================================
    bool TrafficManager::IsTrafficRestartRequired(u16* lpauOutActiveHulls, u16* lpuOutRestartFrame)
    {
        CGS_ASSERT_AT(mpTimeManager != 0,
            "mpTimeManager",
            CGS_ARTIST_FILE, 1192 /* ARTIST 0x82551700 */);
        CGS_ASSERT_AT(lpauOutActiveHulls != 0,
            "lpauOutActiveHulls",
            CGS_ARTIST_FILE, 1193 /* ARTIST 0x82551724 */);
        CGS_ASSERT_AT(lpuOutRestartFrame != 0,
            "lpuOutRestartFrame",
            CGS_ARTIST_FILE, 1194 /* ARTIST 0x82551748 */);

        if (!mpTimeManager->HasStartFrameBeenSetValid() || !IsTrafficSystemResetPending())
        {
            return false;
        }

        const u16 lu16FramesSinceStart = mpTimeManager->GetU16FrameCountSinceStart();
        if (!CgsNetwork::UInt16IsLargerOrEqualWrapped(lu16FramesSinceStart, mBufferedRestartTrafficMessage.mu16RestartFrame))
        {
            return false;
        }

        // ARTIST 0x825517AC..0x825517F0: the log line comes before the active-hull copy.
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "NWTRAF: Telling traffic system to reset on frame: " << lu16FramesSinceStart
            << " we wanted to restart on " << mBufferedRestartTrafficMessage.mu16RestartFrame << "\n";
        CgsCore::MemCpy(lpauOutActiveHulls, mBufferedRestartTrafficMessage.mau16ActiveHulls,
                        sizeof(mBufferedRestartTrafficMessage.mau16ActiveHulls));
        *lpuOutRestartFrame = mBufferedRestartTrafficMessage.mu16RestartFrame;
        mBufferedRestartTrafficMessage.mu16RestartFrame = CgsNetwork::KU16_INVALID_FRAME;
        miNumRestartMessagesBuffered = 0;
        return true;
    }

    // =========================================================================
    // Delivery callbacks -- both only log "WARNING: Fack Nack found in <function>" to the
    // network log stream (ARTIST 0x82545BD0: the object 0x82F335C8) on the SECOND flag.
    // =========================================================================
    void TrafficManager::_HullSyncMessageDeliveredCallback(bool /*lbSuccess*/, bool lbFakeNack,
                                                           CgsNetwork::SignalMessage* /*lpAck*/,
                                                           NetworkPlayerID /*lRecvingPlayerID*/, void* /*lpUserData*/)
    {
        if (lbFakeNack)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "WARNING: Fack Nack found in ";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << __FUNCTION__;
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";
        }
    }

    void TrafficManager::_RestartTrafficMessageDeliveredCallback(bool /*lbSuccess*/, bool lbFakeNack,
                                                                 CgsNetwork::SignalMessage* /*lpAck*/,
                                                                 NetworkPlayerID /*lRecvingPlayerID*/, void* /*lpUserData*/)
    {
        if (lbFakeNack)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "WARNING: Fack Nack found in ";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << __FUNCTION__;
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";
        }
    }

    // =========================================================================
    // _HullSyncMessageArrivedCallback -- forwards a peer's hull activations to the local
    // traffic system, ditching ones sent before our last traffic reset.
    // =========================================================================
    void TrafficManager::_HullSyncMessageArrivedCallback(CgsNetwork::ReliableMessage* lpMessage,
                                                         NetworkPlayerID lPlayerID, void* lpUserData)
    {
        // Locals as DWARF BrnNetworkTrafficManager.cpp:840-846 declares them, in that order.
        BufferedHullsToActivate       lBufferedHullActivates;
        EActiveRaceCarIndex           lePlayerActiveRaceCarIndex;
        TrafficManager*               lpTrafficSyncManager = static_cast<TrafficManager*>(lpUserData);
        HullSyncMessage*              lpHullSyncMessage    = static_cast<HullSyncMessage*>(lpMessage);
        BrnNetworkModule*             lpNetworkModule      = lpTrafficSyncManager->mpNetworkModule;
        BrnTraffic::BrnTrafficIO::TrafficNetworkInputInterface* lpTrafficInputInterface;
        u32                           luMessage;
        lBufferedHullActivates.MarkUnconstructed();

        CGS_ASSERT_AT(lpHullSyncMessage != 0, "lpHullSyncMessage", CGS_ARTIST_FILE, 853);
        CGS_ASSERT_AT(lpNetworkModule != 0, "lpNetworkModule", CGS_ARTIST_FILE, 854);

        lBufferedHullActivates.Construct();
        const bool lbRetrieved = lpHullSyncMessage->Retrieve(&lBufferedHullActivates);
        CGS_ASSERT_AT(lbRetrieved, "lpHullSyncMessage->Retrieve(&lBufferedHullActivates)", CGS_ARTIST_FILE, 858);

        if (lpTrafficSyncManager->mbSyncingTime
            || lpTrafficSyncManager->IsTrafficSystemResetPending()
            || lpTrafficSyncManager->mbSuppressingHullSyncsUntilReset)
        {
            return;
        }

        for (luMessage = 0; luMessage < lBufferedHullActivates.GetLength(); ++luMessage)
        {
            const HullToActivateInfo* lpActivate = &lBufferedHullActivates.Ge(luMessage);
            CGS_ASSERT_AT(lpActivate->muHull < BrnTraffic::KU_MAX_HULLS, "lpActivate->muHull < BrnTraffic::KU_MAX_HULLS", CGS_ARTIST_FILE, 868);

            if (lpTrafficSyncManager->IsMessageFromBeforeTrafficReset(lpActivate->muFramesSinceStart, lPlayerID))
            {
                // ARTIST 0x82559500: the sender's active race car index is looked up first, then the line
                // is streamed (arc, fr, lastreset, hull, update).
                const EActiveRaceCarIndex leDitchedActiveRaceCarIndex =
                    lpNetworkModule->GetActiveRaceCarIndex(lpHullSyncMessage->GetSendingPlayerID());
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "NWTRAF: Ditching hull sync message from before reset: arc=" << leDitchedActiveRaceCarIndex
                    << ", fr=" << lpActivate->muFramesSinceStart
                    << ", lastreset=" << lpTrafficSyncManager->mu16LastTrafficResetFrame
                    << ", hull=" << lpActivate->muHull
                    << ", update=" << lpActivate->muTrafUpdateToActivate << "\n";
            }
            else
            {
                lePlayerActiveRaceCarIndex =
                    lpNetworkModule->GetActiveRaceCarIndex(lpHullSyncMessage->GetSendingPlayerID());
                if (lePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                {
                    CGS_ASSERT_AT(lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                               "lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 889);
                    CGS_ASSERT_AT(lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                               "lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 890);

                    lpTrafficInputInterface = lpNetworkModule->GetTrafficInputInterface();
                    lpTrafficInputInterface->ActivateHull(lePlayerActiveRaceCarIndex, lpActivate->muHull,
                                                          lpActivate->muTrafUpdateToActivate);
                }
                else
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "WARNING: We are going to lose a Hull Activate Message.  This needs to be fixed!\n";
                }
            }
        }
    }

    // =========================================================================
    // _RestartTrafficMessageArrivedCallback -- maps a peer's restart (hulls per peer player)
    // onto the local active-race-car slots and buffers it in local frames.
    // =========================================================================
    void TrafficManager::_RestartTrafficMessageArrivedCallback(CgsNetwork::ReliableMessage* lpMessage,
                                                               NetworkPlayerID lSendingPlayerID, void* lpUserData)
    {
        // Locals as DWARF BrnNetworkTrafficManager.cpp:1241-1249 declares them (no local for the
        // local frame rate: it is read in the call, ARTIST 0x82551A24).
        BufferedRestartMessage     lBufferedRestartMessage;
        NetworkPlayerID            laPlayerIDsForActiveHulls[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        u16                        lau16ActiveHulls[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        CgsSystem::EFrameRate      leRemoteConsoleFrameRate;
        EActiveRaceCarIndex        leActiveRaceCarIndex;
        u16                        lu16TimeToRestartTraffic;
        TrafficManager*            lpTrafficManager        = static_cast<TrafficManager*>(lpUserData);
        RestartTrafficMessage*     lpRestartTrafficMessage = static_cast<RestartTrafficMessage*>(lpMessage);
        CgsNetwork::NetworkPlayer* lpNetworkPlayer;

        CGS_ASSERT_AT(lpTrafficManager != 0, "lpTrafficManager", CGS_ARTIST_FILE, 1254);
        CGS_ASSERT_AT(lpRestartTrafficMessage != 0, "lpRestartTrafficMessage", CGS_ARTIST_FILE, 1255);
        CGS_ASSERT_AT(lpTrafficManager->mpPlayerManager != 0, "lpTrafficManager->mpPlayerManager", CGS_ARTIST_FILE, 1256);
        CGS_ASSERT_AT(lpTrafficManager->mpNetworkModule != 0, "lpTrafficManager->mpNetworkModule", CGS_ARTIST_FILE, 1257);
        CGS_ASSERT_AT(lpTrafficManager->mpNetworkModule->GetNetworkManager() != 0,
                      "lpTrafficManager->mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 1258);

        lpRestartTrafficMessage->Retrieve(&lu16TimeToRestartTraffic, lau16ActiveHulls, laPlayerIDsForActiveHulls);

        for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            lBufferedRestartMessage.mau16ActiveHulls[leActiveRaceCarIndex] = BrnTraffic::KU_INVALID_HULL;
        }

        for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            if (laPlayerIDsForActiveHulls[leActiveRaceCarIndex] != CgsNetwork::KI_INVALID_PLAYER_ID)
            {
                const EActiveRaceCarIndex leRaceCarIndexForPlayerID =
                    lpTrafficManager->mpNetworkModule->GetActiveRaceCarIndex(laPlayerIDsForActiveHulls[leActiveRaceCarIndex]);
                lBufferedRestartMessage.mau16ActiveHulls[leRaceCarIndexForPlayerID] = lau16ActiveHulls[leActiveRaceCarIndex];
            }
        }

        lpNetworkPlayer          = lpTrafficManager->mpPlayerManager->GetPlayerByID(lSendingPlayerID);
        leRemoteConsoleFrameRate = lpNetworkPlayer->GetRemoteConsoleFrameRate();
        lBufferedRestartMessage.mu16RestartFrame = lpTrafficManager->ConvertReceivedMessageFrameToLocalFrame(
            lu16TimeToRestartTraffic,
            lpTrafficManager->mpNetworkModule->GetNetworkManager()->GetLocalConsoleFrameRate(),
            leRemoteConsoleFrameRate);

        lpTrafficManager->BufferRestartTrafficMessage(lBufferedRestartMessage);
    }

    // =========================================================================
    // SendHullSyncMessages -- each finalised player whose round-robin turn it is gets the
    // hull activations buffered for it since the last send.
    // =========================================================================
    void TrafficManager::SendHullSyncMessages()
    {
        NetworkPlayerID lPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        if (!mpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            return;
        }

        do
        {
            if (mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lPlayerID, true, 0))
            {
                // DWARF BrnNetworkTrafficManager.cpp:1967 liIndex; the slot is indexed afresh at
                // each use (ARTIST 0x82552390 folds the array base into the field offsets).
                s32 liIndex = GetIndexOfPlayerInTrafficData(lPlayerID);
                if (maTrafficData[liIndex].mBufferedHullActivates.GetLength() > 0)
                {
                    maTrafficData[liIndex].mHullSyncMessageSend.PrepareForSend(
                        mpTimeManager->GetU16FrameCount(), &maTrafficData[liIndex].mBufferedHullActivates);
                    maTrafficData[liIndex].mBufferedHullActivates.Clear();
                }
            }
        }
        while (mpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED));
    }

    // =========================================================================
    // HandleHullSyncMessage -- queues a local hull activation for every finalised peer.
    // =========================================================================
    void TrafficManager::HandleHullSyncMessage(EActiveRaceCarIndex /*leActiveRaceCarIndex*/,
                                               u16 lu16TrafficUpdateToActivate, s32 liHull)
    {
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 804 /* ARTIST 0x825511D8 */);

        // DWARF BrnNetworkTrafficManager.cpp:802/808/813: liPlayerIndex, a const lPlayerID per slot,
        // lpBufferedMessage; the slot is indexed afresh for the Grow (no slot reference).
        for (s32 liPlayerIndex = 0; liPlayerIndex < ::KI_MAX_NETWORK_PLAYERS; ++liPlayerIndex)
        {
            const NetworkPlayerID lPlayerID = maTrafficData[liPlayerIndex].mPlayerID;
            if (lPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID && mpPlayerManager->IsPlayerFinalised(lPlayerID))
            {
                HullToActivateInfo* lpBufferedMessage = maTrafficData[liPlayerIndex].mBufferedHullActivates.Grow();
                CGS_ASSERT_AT(lpBufferedMessage != 0,
                    "lpBufferedMessage",
                    CGS_ARTIST_FILE, 817 /* ARTIST 0x82551240 */);
                lpBufferedMessage->muHull                 = static_cast<u16>(liHull);
                lpBufferedMessage->muTrafUpdateToActivate = lu16TrafficUpdateToActivate;
                lpBufferedMessage->muFramesSinceStart     = mpTimeManager->GetU16FrameCountSinceStart();
            }
        }
    }

    // =========================================================================
    // GetCrashingTrafficData -- copies the locally owned crashing traffic out of the crash
    // module's network output queue.
    // =========================================================================
    bool TrafficManager::GetCrashingTrafficData(CrashingTrafficData* lpaCrashingTrafficData, s32* lpiCount)
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:1450-1454 declares them.
        BrnWorld::CrashIO::CrashingTrafficUpdateEvent lCrashingTrafficEvent;
        s32                                           liIndex;
        s32                                           liNumCrashingTrafficEvents;
        const BrnWorld::CrashIO::NetworkOutputInterface::CrashingTrafficUpdateQueue* lpOwnedCrashingTrafficQueue;
        const BrnWorld::CrashIO::NetworkOutputInterface* lpCrashOutputInterface;

        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 1456 /* ARTIST 0x82551AA4 */);

        lpCrashOutputInterface      = mpNetworkModule->GetCrashOutputInterface();
        lpOwnedCrashingTrafficQueue = lpCrashOutputInterface->GetCrashingTrafficUpdateQueue();
        CGS_ASSERT_AT(lpOwnedCrashingTrafficQueue->GetLength() < KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE,
            "lpOwnedCrashingTrafficQueue->GetLength() < KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE",
            CGS_ARTIST_FILE, 1461 /* ARTIST 0x82551AD8 */);

        liNumCrashingTrafficEvents = lpOwnedCrashingTrafficQueue->GetLength();
        for (liIndex = 0; liIndex < liNumCrashingTrafficEvents; ++liIndex)
        {
            lCrashingTrafficEvent                         = lpOwnedCrashingTrafficQueue->GetEvent(liIndex);
            lpaCrashingTrafficData[liIndex].mMatrix       = lCrashingTrafficEvent.mTransform;
            lpaCrashingTrafficData[liIndex].mu16VehicleID = lCrashingTrafficEvent.muVehicleId;
        }

        *lpiCount = liNumCrashingTrafficEvents;
        return true;
    }

    // =========================================================================
    // SendCrashingTrafficMessages -- each remote player whose round-robin turn it is gets
    // the locally owned crashing traffic; one empty message is sent after traffic stops.
    // =========================================================================
    void TrafficManager::SendCrashingTrafficMessages(bool lbInGame)
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:1366-1373 declares them.
        s32                    liIndex;
        s32                    liNumNetworkPlayers;
        s32                    liCrashingTrafficDataCount;
        NetworkPlayerID        lPlayerID;
        u16                    lu16CurrentFrame;
        u16                    lu16FramesSinceRoundStart;
        CrashingTrafficMessage* lpCrashingTrafficMessage;
        CrashingTrafficData    laCrashingTrafficData[KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE];

        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 1375 /* ARTIST 0x825596C4 */);

        lu16CurrentFrame          = mpTimeManager->GetU16FrameCount();
        lu16FramesSinceRoundStart = mpTimeManager->GetU16FrameCountSinceStart();
        // Queried and unused by the console body (ARTIST 0x8255970C).
        liNumNetworkPlayers =
            mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);

        for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            lPlayerID                = maTrafficData[liIndex].mPlayerID;
            lpCrashingTrafficMessage = &maTrafficData[liIndex].mCrashingTrafficMessageSend;
            if (lPlayerID == CgsNetwork::KI_INVALID_PLAYER_ID)
            {
                continue;
            }

            NetworkPlayerID lLocalNetworkPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
            const bool lbHaveLocalPlayer =
                mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID);
            CGS_ASSERT_AT(lbHaveLocalPlayer,
                "mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID( &lLocalNetworkPlayerID )",
                CGS_ARTIST_FILE, 1394 /* ARTIST 0x82559790 */);
            CGS_ASSERT_AT(lPlayerID != lLocalNetworkPlayerID,
                "lPlayerID != lLocalNetworkPlayerID",
                CGS_ARTIST_FILE, 1395 /* ARTIST 0x825597B0 */);

            if (!mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lPlayerID, lbInGame, 0))
            {
                continue;
            }

            GetCrashingTrafficData(laCrashingTrafficData, &liCrashingTrafficDataCount);

            if (liCrashingTrafficDataCount > 0)
            {
                maTrafficData[liIndex].mbIsThereCrashingTrafficToSend = true;
            }

            if (maTrafficData[liIndex].mbIsThereCrashingTrafficToSend)
            {
                lpCrashingTrafficMessage->PrepareForSend(lu16CurrentFrame, lu16FramesSinceRoundStart,
                                                         liCrashingTrafficDataCount, laCrashingTrafficData);
                if (liCrashingTrafficDataCount == 0)
                {
                    maTrafficData[liIndex].mbIsThereCrashingTrafficToSend = false;
                }
            }
        }
    }

    // =========================================================================
    // StoreBufferedMessage -- queues a received crashing-traffic message (in local frames)
    // unless it is older than the last frame already consumed.
    // =========================================================================
    void TrafficManager::StoreBufferedMessage(NetworkPlayerID lNetworkPlayerID, CrashingTrafficMessage* lpMsg,
                                              CgsSystem::EFrameRate leLocalConsoleFrameRate,
                                              CgsSystem::EFrameRate leRemoteConsoleFrameRate)
    {
        CGS_ASSERT_AT(lpMsg != 0,
            "lpMsg",
            CGS_ARTIST_FILE, 1639 /* ARTIST 0x82551BA4 */);

        const u16 lu16MessageFrameToCompare = ConvertReceivedMessageFrameToLocalFrame(
            lpMsg->GetFramesSinceStart(), leLocalConsoleFrameRate, leRemoteConsoleFrameRate);

        if (mu16LastBufferReadFrame != CgsNetwork::KU16_INVALID_FRAME)
        {
            CGS_ASSERT_AT(lu16MessageFrameToCompare != CgsNetwork::KU16_INVALID_FRAME,
                "lu16MessageFrameToCompare != CgsNetwork::KU16_INVALID_FRAME",
                CGS_ARTIST_FILE, 1649 /* ARTIST 0x82551BF8 */);
            if (!CgsNetwork::UInt16IsLargerWrapped(lu16MessageFrameToCompare, mu16LastBufferReadFrame))
            {
                lpMsg->SetMessageInvalid();
                return;
            }
        }

        lpMsg->Retrieve(&maBufferedCrashingTrafficMessages[miNumMessagesBuffered].miCrashingTrafficDataCount,
                        maBufferedCrashingTrafficMessages[miNumMessagesBuffered].maCrashingTrafficData);
        maBufferedCrashingTrafficMessages[miNumMessagesBuffered].mOwningNetworkPlayerID    = lNetworkPlayerID;
        maBufferedCrashingTrafficMessages[miNumMessagesBuffered].mu16FramesSinceRoundStart = lu16MessageFrameToCompare;

        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID,
            "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 1670 /* ARTIST 0x82551C88 */);

        NetworkPlayerID lLocalNetworkPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        const bool lbHaveLocalPlayer =
            mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID);
        CGS_ASSERT_AT(lbHaveLocalPlayer,
            "mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID( &lLocalNetworkPlayerID )",
            CGS_ARTIST_FILE, 1674 /* ARTIST 0x82551CE0 */);
        CGS_ASSERT_AT(lNetworkPlayerID != lLocalNetworkPlayerID,
            "lNetworkPlayerID != lLocalNetworkPlayerID",
            CGS_ARTIST_FILE, 1675 /* ARTIST 0x82551D04 */);

        ++miNumMessagesBuffered;
        if (miNumMessagesBuffered >= KI_MAX_BUFFERED_CRASHING_TRAFFIC_MESSAGES)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "WARNING: Filled up crashing traffic message data buffer\n";
            miNumMessagesBuffered = KI_MAX_BUFFERED_CRASHING_TRAFFIC_MESSAGES - 1;
        }
    }

    // =========================================================================
    // RetrieveBufferedMessage -- the first buffered message due at or before lu16Frame.
    // =========================================================================
    TrafficManager::BufferedMessage* TrafficManager::RetrieveBufferedMessage(u16 lu16MessageFrameToCompare)
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:1697-1699 declares them; the
        // slot is indexed afresh at each use and the result is a variable (ARTIST 0x825461D0 keeps it
        // in r26, the found return recomputes the slot address, 0x82546230).
        s32              liIndex;
        u16              lu16MessageFramesSinceStart;
        BufferedMessage* lpBufferedMessage;

        lpBufferedMessage = 0;
        for (liIndex = 0; liIndex < miNumMessagesBuffered; ++liIndex)
        {
            if (maBufferedCrashingTrafficMessages[liIndex].mOwningNetworkPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID)
            {
                lu16MessageFramesSinceStart = maBufferedCrashingTrafficMessages[liIndex].mu16FramesSinceRoundStart;
                if (CgsNetwork::UInt16IsLargerOrEqualWrapped(lu16MessageFrameToCompare, lu16MessageFramesSinceStart))
                {
                    lpBufferedMessage = &maBufferedCrashingTrafficMessages[liIndex];
                    break;
                }
            }
        }
        return lpBufferedMessage;
    }

    // =========================================================================
    // IsMessageFromBeforeTrafficReset -- true when lu16MessageFrame (in lPlayerID's frames)
    // precedes the last local traffic reset.
    // =========================================================================
    bool TrafficManager::IsMessageFromBeforeTrafficReset(u16 lu16MessageFrame, NetworkPlayerID lPlayerID)
    {
        if (mu16LastTrafficResetFrame != CgsNetwork::KU16_INVALID_FRAME)
        {
            CGS_ASSERT_AT(mpPlayerManager != 0,
                "mpPlayerManager",
                CGS_ARTIST_FILE, 1852 /* ARTIST 0x825464AC */);
            CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
            CGS_ASSERT_AT(lpNetworkPlayer != 0,
                "lpNetworkPlayer",
                CGS_ARTIST_FILE, 1856 /* ARTIST 0x825464E0 */);

            // DWARF BrnNetworkTrafficManager.cpp:1848-1850 declares leRemoteConsoleFrameRate and
            // lu16MessageComparisonFrame; the local frame rate is read in the call (no local).
            const CgsSystem::EFrameRate leRemoteConsoleFrameRate = lpNetworkPlayer->GetRemoteConsoleFrameRate();
            const u16 lu16MessageComparisonFrame = ConvertLocalFrameToReceivedMessageFrame(
                mu16LastTrafficResetFrame,
                mpNetworkModule->GetNetworkManager()->GetLocalConsoleFrameRate(),
                leRemoteConsoleFrameRate);

            if (CgsNetwork::UInt16IsLargerWrapped(lu16MessageComparisonFrame, lu16MessageFrame))
            {
                return true;
            }
        }
        return false;
    }

    // =========================================================================
    // RemoveBufferedMessage -- swap-removes with the last buffered message.
    // =========================================================================
    void TrafficManager::RemoveBufferedMessage(BufferedMessage* lpBufferedMessage)
    {
        CGS_ASSERT_AT(miNumMessagesBuffered > 0,
            "miNumMessagesBuffered > 0",
            CGS_ARTIST_FILE, 1906 /* ARTIST 0x82559880 */);

        *lpBufferedMessage = maBufferedCrashingTrafficMessages[miNumMessagesBuffered - 1];

        // No slot reference (DWARF lists no local): ARTIST 0x825598B8 re-indexes the last slot for
        // each store.
        maBufferedCrashingTrafficMessages[miNumMessagesBuffered - 1].miCrashingTrafficDataCount = -1;
        maBufferedCrashingTrafficMessages[miNumMessagesBuffered - 1].mOwningNetworkPlayerID     = CgsNetwork::KI_INVALID_PLAYER_ID;
        maBufferedCrashingTrafficMessages[miNumMessagesBuffered - 1].mu16FramesSinceRoundStart  = CgsNetwork::KU16_INVALID_FRAME;

        --miNumMessagesBuffered;
    }

    // =========================================================================
    // DeleteOutOfDateBufferedMesssages -- drops every buffered message older than lu16Frame.
    // =========================================================================
    void TrafficManager::DeleteOutOfDateBufferedMesssages(u16 lu16Frame)
    {
        if (lu16Frame == CgsNetwork::KU16_INVALID_FRAME)
        {
            return;
        }

        for (s32 liIndex = 0; liIndex < miNumMessagesBuffered; ++liIndex)
        {
            BufferedMessage* lpMessage = &maBufferedCrashingTrafficMessages[liIndex];
            if (lpMessage->mOwningNetworkPlayerID != CgsNetwork::KI_INVALID_PLAYER_ID
                && !CgsNetwork::UInt16IsLargerOrEqualWrapped(lpMessage->mu16FramesSinceRoundStart, lu16Frame))
            {
                RemoveBufferedMessage(lpMessage);
                --liIndex;
            }
        }
    }

    // =========================================================================
    // UpdateTrafficHashing -- stores this frame's traffic hash, exchanges hashes with the
    // peers, and tells the traffic system whether it has diverged.
    // =========================================================================
    void TrafficManager::UpdateTrafficHashing(bool lbInGame)
    {
        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 1999 /* ARTIST 0x8255F348 */);

        if (!IsTrafficSystemResetPending() && !mbSuppressingHullSyncsUntilReset)
        {
            // DWARF BrnNetworkTrafficManager.cpp:1995-1997: lu16Update10HzFrame, lu16TrafficHash,
            // lpTrafficOutputInterface (ARTIST 0x8255F3B4 narrows the frame before the call).
            u16 lu16Update10HzFrame;
            u16 lu16TrafficHash;
            const BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface* lpTrafficOutputInterface =
                mpNetworkModule->GetTrafficOutputInterface();
            if (lpTrafficOutputInterface->HasHashBeenSet())
            {
                lu16TrafficHash     = lpTrafficOutputInterface->GetDataHash();
                lu16Update10HzFrame = static_cast<u16>(lpTrafficOutputInterface->GetUpdateFrameForHash());
                StoreTrafficHash(lu16Update10HzFrame, lu16TrafficHash);
            }

            SendTrafficHashingMessage(lbInGame);
            ReceiveTrafficHashingMessages();
        }

        const bool lbHasTrafficDiverged = mbHasTrafficDiverged;
        mpNetworkModule->GetTrafficInputInterface()->SetDiverged(lbHasTrafficDiverged);
    }

    // =========================================================================
    // StoreTrafficHash
    // =========================================================================
    void TrafficManager::StoreTrafficHash(u16 lu16Update10HzFrame, u16 lu16TrafficHash)
    {
        TrafficHash lTrafficHash;
        lTrafficHash.muUpdate10HzFrame = lu16Update10HzFrame;
        lTrafficHash.muTrafficHash     = lu16TrafficHash;
        maStoredTrafficHashes.Push(&lTrafficHash);

        muCurrentTrafficUpdateFrame = lu16Update10HzFrame;
        muLastHashUpdate10HzFrame   = lu16Update10HzFrame;
        muLastTrafficHash           = lu16TrafficHash;
        mbLastHashDataValid         = true;
    }

    // =========================================================================
    // SendTrafficHashingMessage -- sends our latest traffic hash to every finalised peer
    // whose round-robin turn it is.
    // =========================================================================
    void TrafficManager::SendTrafficHashingMessage(bool /*lbInGame*/)
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:2066-2070 declares them.
        TrafficHashMessage* lpTrafficHashMessage;
        s32                 liIndex;
        s32                 liNumNetworkPlayers;
        NetworkPlayerID     lPlayerID;
        u16                 lu16CurrentFrame;

        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 2072 /* ARTIST 0x8254659C */);

        if (!mbLastHashDataValid)
        {
            return;
        }

        liNumNetworkPlayers =
            mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
        if (liNumNetworkPlayers <= 0)
        {
            return;
        }

        lu16CurrentFrame = mpTimeManager->GetU16FrameCount();
        for (liIndex = 0; liIndex < liNumNetworkPlayers; ++liIndex)
        {
            lPlayerID = maTrafficData[liIndex].mPlayerID;
            if (lPlayerID == CgsNetwork::KI_INVALID_PLAYER_ID
                || !mpPlayerManager->IsPlayerFinalised(lPlayerID)
                || !mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lPlayerID, false, 0))
            {
                continue;
            }

            lpTrafficHashMessage = &maTrafficData[liIndex].mTrafficHashMessageSend;
            lpTrafficHashMessage->PrepareForSend(lu16CurrentFrame, mpTimeManager->GetU16FrameCountSinceStart(),
                                                 muLastHashUpdate10HzFrame, muLastTrafficHash);
        }
    }

    // =========================================================================
    // ReceiveTrafficHashingMessages -- compares each peer's hash with ours for the same
    // update frame; a hash from our future means this machine is running behind.
    // =========================================================================
    void TrafficManager::ReceiveTrafficHashingMessages()
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:2120-2125 declares them; no
        // record reference (the loop indexes maTrafficData).
        s32  liIndex;
        u16  lu16FramesSinceStartOnMessageSend;
        u16  lu16TrafficHash;
        u16  lu16Update10HzFrame;
        u16  lu16OurHash;
        bool lbNewMessage;

        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 2127 /* ARTIST 0x825599C4 */);

        for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            lbNewMessage = maTrafficData[liIndex].mTrafficHashMessageRecv.Retrieve(&lu16FramesSinceStartOnMessageSend,
                                                                                    &lu16Update10HzFrame,
                                                                                    &lu16TrafficHash);

            if (mbSyncingTime
                || !lbNewMessage
                || liIndex >= mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED)
                || IsMessageFromBeforeTrafficReset(lu16FramesSinceStartOnMessageSend, maTrafficData[liIndex].mPlayerID)
                || IsTrafficSystemResetPending()
                || mbSuppressingHullSyncsUntilReset
                || mbHasTrafficDiverged)
            {
                continue;
            }

            const s32 liFrameDifference =
                CalcWrappedUpdateFrameDifference(muCurrentTrafficUpdateFrame, lu16Update10HzFrame);

            if (liFrameDifference < 0)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "DIVERGENCE: Warning: Received traffic hash from the future on our frame "
                    << mpTimeManager->GetU16FrameCount()
                    << " with update frame " << lu16Update10HzFrame
                    << ", when our update frame is " << muCurrentTrafficUpdateFrame << "\n";
                mbIsThisMachineInThePast = true;
                miInThePastAmount = static_cast<s32>(static_cast<f32>(miInThePastAmount) * 0.8f);
                miInThePastAmount = CgsNumeric::Max(miInThePastAmount, -liFrameDifference);
            }
            else
            {
                if (FindHashForFrame(lu16Update10HzFrame, &lu16OurHash) && lu16OurHash != lu16TrafficHash)
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "DIVERGENCE: Traffic diverged on frame " << mpTimeManager->GetU16FrameCount()
                        << " with update frame " << lu16Update10HzFrame
                        << ", our hash=" << lu16OurHash << ", their hash=" << lu16TrafficHash << "\n";
                    mbHasTrafficDiverged = true;
                }
            }
        }
    }

    // =========================================================================
    // FindHashForFrame -- our stored hash for lu16Update10HzFrame, if still in the ring.
    // =========================================================================
    bool TrafficManager::FindHashForFrame(u16 lu16Update10HzFrame, u16* lpu16OutHash) const
    {
        CGS_ASSERT_AT(lpu16OutHash != 0,
            "lpu16OutHash",
            CGS_ARTIST_FILE, 2219 /* ARTIST 0x825524C8 */);

        for (s32 liIndex = 0; liIndex < maStoredTrafficHashes.GetLength(); ++liIndex)
        {
            if (maStoredTrafficHashes[static_cast<u32>(liIndex)].muUpdate10HzFrame == lu16Update10HzFrame)
            {
                *lpu16OutHash = maStoredTrafficHashes[static_cast<u32>(liIndex)].muTrafficHash;
                return true;
            }
        }
        return false;
    }

    // =========================================================================
    // Update -- the per-frame tick. While the start time is being synced or a traffic
    // restart is pending, every crash / hull / hash record is dropped; otherwise the hull
    // syncs, crashing traffic and traffic hashes are exchanged. The debug overlay then
    // reports divergence, a lagging simulation and a pending restart.
    // =========================================================================
    void TrafficManager::Update(bool lbAreWePlaying)
    {
        mbSyncingTime = mpNetworkModule->GetNetworkManager()->GetStartTimeManager()->AreWeSyncingTime();
        UpdateRestartTraffic();

        if (mbSyncingTime || IsTrafficSystemResetPending())
        {
            ClearCrashingTraffic();
            for (s32 liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
            {
                maTrafficData[liIndex].mBufferedHullActivates.Clear();
            }
            mbLastHashDataValid = false;
            maStoredTrafficHashes.Clear();
        }
        else
        {
            UpdateHullSync();
            if (mbHasRoundStarted)
            {
                SendCrashingTrafficMessages(lbAreWePlaying);
                ReceiveCrashingTrafficMessages();
            }
            UpdateTrafficHashing(lbAreWePlaying);
        }

        char lacBuf[1024];   // DWARF BrnNetworkTrafficManager.cpp:311

        if (mbShowTrafficDivergence && !IsTrafficSystemResetPending() && !mbSuppressingHullSyncsUntilReset)
        {
            if (mbHasTrafficDiverged)
            {
                CgsDev::DebugInterface lDebugInterface;   // DWARF :317
                lDebugInterface.Get2dRender().Draw2DText(KAC_TRAFFIC_DIVERGED_TEXT, K_TRAFFIC_DIVERGED_TEXT_POS,
                                                         KF_TRAFFIC_DIVERGED_TEXT_SIZE, KU_TRAFFIC_DIVERGED_TEXT_COLOUR);
            }

            // ARTIST 0x8256D730 compares the amount with the literal 2.
            if (mbIsThisMachineInThePast && miInThePastAmount > 2)
            {
                // ARTIST 0x8256D75C multiplies by the shared literal 0x82004014 (0.1f).
                const f32 lfTimeInPast = static_cast<f32>(miInThePastAmount) * 0.1f;   // DWARF :323
                CgsCore::SnPrintf(lacBuf, 1024, KAC_TRAFFIC_IN_PAST_TEXT, lfTimeInPast);

                CgsDev::DebugInterface lDebugInterface;   // DWARF :326
                lDebugInterface.Get2dRender().Draw2DText(lacBuf, K_TRAFFIC_IN_PAST_TEXT_POS,
                                                         KF_TRAFFIC_IN_PAST_TEXT_SIZE, KU_TRAFFIC_IN_PAST_TEXT_COLOUR);
            }
        }

        if (IsTrafficSystemResetPending())
        {
            CgsDev::DebugInterface lDebugInterface;   // DWARF :335

            CgsCore::SnPrintf(lacBuf, 1024, KAC_TRAFFIC_RESTART_PENDING_TEXT,
                              static_cast<u32>(mBufferedRestartTrafficMessage.mu16RestartFrame));

            lDebugInterface.Get2dRender().Draw2DText(lacBuf, K_TRAFFIC_RESTART_PENDING_TEXT_POS,
                                                     KF_TRAFFIC_RESTART_PENDING_TEXT_SIZE, KU_TRAFFIC_RESTART_PENDING_TEXT_COLOUR);
        }
    }

    // =========================================================================
    // ProcessBufferedRestartTrafficMessages -- once a buffered restart is due, tell the
    // game which hulls to reactivate and treat the traffic system as restarted (unless
    // restarts are suppressed).
    // =========================================================================
    void TrafficManager::ProcessBufferedRestartTrafficMessages()
    {
        BrnNetworkModuleIO::NetworkOutRestartTrafficEvent lRestartEvent;
        u16 lu16RestartFrame;

        if (IsTrafficRestartRequired(lRestartEvent.mau16ActveHulls, &lu16RestartFrame))
        {
            CGS_ASSERT_AT(mpNetworkModule,
                "mpNetworkModule",
                CGS_ARTIST_FILE, 1101 /* ARTIST 0x82561CAC */);

            if (!mbSuppressTrafficRestart)
            {
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lRestartEvent);
                mu16LastTrafficResetFrame   = lu16RestartFrame;
                mu16NumFramesSinceLastReset = 0;
                OnTrafficRestarted();
            }
        }
    }

    // =========================================================================
    // ConvertReceivedMessageFrameToLocalFrame -- a frame stamped by a console running at
    // the other frame rate, re-expressed in our own frame count.
    // =========================================================================
    u16 TrafficManager::ConvertReceivedMessageFrameToLocalFrame(u16 lu16Frame,
                                                                CgsSystem::EFrameRate leLocalConsoleFrameRate,
                                                                CgsSystem::EFrameRate leRemoteConsoleFrameRate)
    {
        CGS_ASSERT_AT(leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ,
            "leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ",
            CGS_ARTIST_FILE, 1739 /* ARTIST 0x82546288 */);
        CGS_ASSERT_AT(leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ,
            "leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ",
            CGS_ARTIST_FILE, 1741 /* ARTIST 0x825462B4 */);

        if (leLocalConsoleFrameRate == leRemoteConsoleFrameRate)
        {
            return lu16Frame;
        }

        // The two arms each read the time manager themselves (ARTIST 0x825462E4 / 0x8254630C: the wrap
        // count first, then the frame count, per argument evaluation order).
        u16 lu16MessageFrameToCompare;   // DWARF cpp:1736
        if (leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ)
        {
            lu16MessageFrameToCompare = CgsNetwork::TranslateFrame60HzTo50Hz(
                lu16Frame, mpTimeManager->GetU16FrameCountSinceStart(),
                static_cast<u16>(mpTimeManager->GetFrameWrapCountSinceStart()));
        }
        else
        {
            lu16MessageFrameToCompare = CgsNetwork::TranslateFrame50HzTo60Hz(
                lu16Frame, mpTimeManager->GetU16FrameCountSinceStart(),
                static_cast<u16>(mpTimeManager->GetFrameWrapCountSinceStart()));
        }
        return lu16MessageFrameToCompare;
    }

    // =========================================================================
    // ConvertLocalFrameToReceivedMessageFrame -- one of our frames, re-expressed in the
    // frame count of a console running at the other frame rate.
    // =========================================================================
    u16 TrafficManager::ConvertLocalFrameToReceivedMessageFrame(u16 lu16LocalFrame,
                                                                CgsSystem::EFrameRate leLocalConsoleFrameRate,
                                                                CgsSystem::EFrameRate leRemoteConsoleFrameRate)
    {
        CGS_ASSERT_AT(mpTimeManager,
            "mpTimeManager",
            CGS_ARTIST_FILE, 1792 /* ARTIST 0x82546380 */);
        CGS_ASSERT_AT(leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ,
            "leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ",
            CGS_ARTIST_FILE, 1794 /* ARTIST 0x825463AC */);
        CGS_ASSERT_AT(leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ,
            "leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ || leRemoteConsoleFrameRate == CgsSystem::E_FRAMERATE_60HZ",
            CGS_ARTIST_FILE, 1796 /* ARTIST 0x825463D8 */);

        if (leLocalConsoleFrameRate == leRemoteConsoleFrameRate)
        {
            return lu16LocalFrame;
        }

        // The frame queries are the translate calls' own arguments, evaluated per arm
        // (ARTIST 0x82546400..1C / 0x82546428..44).
        if (leLocalConsoleFrameRate == CgsSystem::E_FRAMERATE_50HZ)
        {
            return CgsNetwork::TranslateFrame50HzTo60Hz(lu16LocalFrame,
                mpTimeManager->GetU16FrameCountSinceStart(),
                static_cast<u16>(mpTimeManager->GetFrameWrapCountSinceStart()));
        }
        return CgsNetwork::TranslateFrame60HzTo50Hz(lu16LocalFrame,
            mpTimeManager->GetU16FrameCountSinceStart(),
            static_cast<u16>(mpTimeManager->GetFrameWrapCountSinceStart()));
    }

    // =========================================================================
    // UpdateHullSync -- relay the hull activations the local traffic produced this
    // frame to every peer (unless hull syncs are suppressed until the next reset).
    // =========================================================================
    void TrafficManager::UpdateHullSync()
    {
        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 765 /* ARTIST 0x8255EDC0 */);

        if (mbSuppressingHullSyncsUntilReset)
        {
            return;
        }

        const BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface* lpTrafficOutput =
            mpNetworkModule->GetTrafficOutputInterface();

        BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface::ActivateHullQueue lActivateHullQueue;
        lActivateHullQueue.Construct();
        lActivateHullQueue.Clear();
        lActivateHullQueue.Append(lpTrafficOutput->GetActivateHullQueue());

        for (s32 liIndex = 0; liIndex < lActivateHullQueue.GetLength(); ++liIndex)
        {
            const BrnTraffic::BrnTrafficIO::ActivateHullEvent lActivateHullEvent = lActivateHullQueue.GetEvent(liIndex);

            CGS_ASSERT_AT(lActivateHullEvent.muNewActiveHull <= KU16_MAX_HULL_NUMBER,
                "lActivateHullEvent.muNewActiveHull <= BrnNetwork::KU16_MAX_HULL_NUMBER",
                CGS_ARTIST_FILE, 777 /* ARTIST 0x8255EE60 */);
            CGS_ASSERT_AT(lActivateHullEvent.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "lActivateHullEvent.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_FILE, 778 /* ARTIST 0x8255EE80 */);
            CGS_ASSERT_AT(lActivateHullEvent.meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "lActivateHullEvent.meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE, 779 /* ARTIST 0x8255EEA0 */);

            HandleHullSyncMessage(lActivateHullEvent.meActiveRaceCarIndex,
                                  static_cast<u16>(lActivateHullEvent.muUpdateFrame),
                                  lActivateHullEvent.muNewActiveHull);
        }

        SendHullSyncMessages();
    }

    // =========================================================================
    // ReceiveCrashingTrafficMessages -- buffer every peer's freshly arrived crashing
    // traffic (dropping it while syncing time, for unmapped peers, from before a
    // traffic reset or while a reset is pending), then hand the crash module every
    // buffered update due one second ago.
    // =========================================================================
    void TrafficManager::ReceiveCrashingTrafficMessages()
    {
        // Function-scope locals as DWARF BrnNetworkTrafficManager.cpp:1486-1497 declares them.
        s32                                      liIndex;
        s32                                      liCrashingTrafficDataCount;
        EActiveRaceCarIndex                      leActiveRaceCarIndex;
        EActiveRaceCarIndex                      leOwningActiveRaceCarIndex;
        u16                                      lu16FrameToGetMessage;
        CgsSystem::EFrameRate                    leLocalConsoleFrameRate;
        CgsSystem::EFrameRate                    leRemoteConsoleFrameRate;
        CrashingTrafficData*                     lpaCrashingTrafficData;
        CrashingTrafficMessage*                  lpReceivedMessage;
        BufferedMessage*                         lpBufferedMessage;
        BrnWorld::CrashIO::NetworkInputInterface* lpCrashInputInterface;

        CGS_ASSERT_AT(mpTimeManager, "mpTimeManager", CGS_ARTIST_FILE, 1499);
        CGS_ASSERT_AT(mpPlayerManager, "mpPlayerManager", CGS_ARTIST_FILE, 1500);
        CGS_ASSERT_AT(mpNetworkModule, "mpNetworkModule", CGS_ARTIST_FILE, 1501);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetGameComponent(),
                   "lpServerInterfaceGames", CGS_ARTIST_FILE, 1504);

        leLocalConsoleFrameRate = mpNetworkModule->GetNetworkManager()->GetLocalConsoleFrameRate();

        for (liIndex = 0; liIndex < ::KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            lpReceivedMessage = &maTrafficData[liIndex].mCrashingTrafficMessageRecv;
            if (!lpReceivedMessage->IsMessageValid())
            {
                continue;
            }

            if (!mbSyncingTime
                && liIndex < mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
            {
                CGS_ASSERT_AT(maTrafficData[liIndex].mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                           "maTrafficData[liIndex].mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1519);

                if (mpNetworkModule->GetActiveRaceCarIndex(maTrafficData[liIndex].mPlayerID) != -1)
                {
                    CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(maTrafficData[liIndex].mPlayerID);
                    const NetworkPlayerID lSendingPlayerID = maTrafficData[liIndex].mPlayerID;
                    if (!IsMessageFromBeforeTrafficReset(lpReceivedMessage->GetFramesSinceStart(), lSendingPlayerID)
                        && !IsTrafficSystemResetPending()
                        && !mbSuppressingHullSyncsUntilReset)
                    {
                        CGS_ASSERT_AT(leLocalConsoleFrameRate == lpNetworkPlayer->GetLocalConsoleFrameRate(),
                                   "leLocalConsoleFrameRate == lpNetworkPlayer->GetLocalConsoleFrameRate()", CGS_ARTIST_FILE, 1537);
                        leRemoteConsoleFrameRate = lpNetworkPlayer->GetRemoteConsoleFrameRate();
                        StoreBufferedMessage(lSendingPlayerID, lpReceivedMessage, leLocalConsoleFrameRate,
                                             leRemoteConsoleFrameRate);
                        continue;
                    }
                }
            }

            lpReceivedMessage->SetMessageInvalid();
        }

        // Updates are applied one second behind the local frame.
        switch (leLocalConsoleFrameRate)
        {
        case CgsSystem::E_FRAMERATE_50HZ:
            lu16FrameToGetMessage = static_cast<u16>(mpTimeManager->GetU16FrameCountSinceStart() - KI_REPORT_CRASHING_TRAFFIC_DELAY_50HZ);
            break;
        case CgsSystem::E_FRAMERATE_60HZ:
            lu16FrameToGetMessage = static_cast<u16>(mpTimeManager->GetU16FrameCountSinceStart() - KI_REPORT_CRASHING_TRAFFIC_DELAY_60HZ);
            break;
        default:
            CGS_FAIL_STREAM_AT("Invalid frame rate " << static_cast<s32>(leLocalConsoleFrameRate), CGS_ARTIST_FILE, 1577);
            lu16FrameToGetMessage = CgsNetwork::KU16_INVALID_FRAME;
            break;
        }

        if (lu16FrameToGetMessage == CgsNetwork::KU16_INVALID_FRAME)
        {
            return;
        }

        DeleteOutOfDateBufferedMesssages(lu16FrameToGetMessage);
        lpBufferedMessage = RetrieveBufferedMessage(lu16FrameToGetMessage);
        lpCrashInputInterface = mpNetworkModule->GetCrashInputInterface();

        while (lpBufferedMessage != 0)
        {
            leOwningActiveRaceCarIndex = mpNetworkModule->GetActiveRaceCarIndex(lpBufferedMessage->mOwningNetworkPlayerID);
            if (leOwningActiveRaceCarIndex != -1 && !lpCrashInputInterface->IsRaceCarMarkedForUpdate(leOwningActiveRaceCarIndex))
            {
                lpCrashInputInterface->MarkRaceCarForUpdate(leOwningActiveRaceCarIndex);
                liCrashingTrafficDataCount = lpBufferedMessage->miCrashingTrafficDataCount;
                lpaCrashingTrafficData     = lpBufferedMessage->maCrashingTrafficData;
                for (liIndex = 0; liIndex < liCrashingTrafficDataCount; ++liIndex)
                {
                    lpCrashInputInterface->AddTrafficUpdate(lpaCrashingTrafficData[liIndex].mu16VehicleID,
                                                            static_cast<u32>(leOwningActiveRaceCarIndex),
                                                            lpaCrashingTrafficData[liIndex].mMatrix);
                }
            }

            RemoveBufferedMessage(lpBufferedMessage);
            mu16LastBufferReadFrame = lu16FrameToGetMessage;
            lpBufferedMessage = RetrieveBufferedMessage(lu16FrameToGetMessage);
        }
    }
}

#undef CGS_ARTIST_FILE
