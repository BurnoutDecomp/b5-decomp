// ===================================================================================
// BrnNetwork::NetworkAggressiveDrivingManager -- implementation
//   b5-decomp/src/GameSource/Network/Managers/BrnNetworkAggressiveDrivingManager.cpp
//
// Reconstructed from the X360 ARTIST pseudocode + ASM (spine), the DecFIGS DWARF (shape),
// and the project conventions. All member / interface access is BY NAME through the
// reconstructed headers; no raw offset pointer arithmetic. The X360 build interleaves dev-only
// CgsDev::StrStream debug logging ("***** AGG MOVE *****", "WARNING: Sending ... aggressive
// moves", "Aggressive move type N not handled yet") into several bodies; those streams have no
// observable effect on the relay's state and reference un-reconstructed StrStream formatting
// internals, so they are intentionally omitted (documented at each site).
// ===================================================================================
#include "GameSource/Network/Managers/BrnNetworkAggressiveDrivingManager.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkAggressiveDrivingManager.cpp"
#include "GameSource/Network/BrnNetworkModule.h"                              // BrnNetworkModule, GetGameStateToNetworkInterface / GetActiveRaceCarIndex / GetNetworkPlayerID
#include "GameSource/Network/BrnNetworkManager.h"                             // BrnNetworkManager, LiveRevengeManager
#include "GameSource/Network/Managers/BrnNetworkLiveRevengeRelationship.h"    // LiveRevengeRelationship (GetCurrentScoreForLocalPlayer)
#include "GameSource/Network/BrnNetworkModuleIO.h"                            // OutputBuffer / PostSimulationInputBuffer typed-queue accessors
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h" // GameStateToNetworkInterface
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"          // PlayerManager
#include "GameSource/Network/BrnNetworkPlayerMenuData.h"                       // PlayerMenuData (mMarkedManID)
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"          // NetworkPlayer::RegisterMessageType / UnRegisterMessageType
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"              // TimeManager::GetCurrentFrameNumber
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include <cstring>   // std::memmove (X360 RemoveAggressiveMove uses memmove)

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkAggressiveDrivingManager.cpp".

namespace BrnNetwork
{
    // The reliable-message type id the aggressive-driving send/recv messages register under
    // (X360 RegisterMessageType(player, 17, ...)). Named here for the (Un)Register calls.
    static const s32 KI_AGGRESSIVE_DRIVING_MESSAGE_TYPE = 17;

    // ---------------------------------------------------------------------------------
    // Constructor: the console body only runs the member constructors (each slot's two
    // messages and the three AggressiveMoveData arrays, whose element constructor is empty).
    // ---------------------------------------------------------------------------------
    NetworkAggressiveDrivingManager::NetworkAggressiveDrivingManager()
    {
    }

    // ---------------------------------------------------------------------------------
    // Construct / Destruct  (X360 @ 0x82542DF8 / 0x82542E68 -- identical reset loop)
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::Construct(BrnNetworkModule* lpNetworkModule,
                                                    CgsNetwork::PlayerManager* lpPlayerManager,
                                                    CgsNetwork::TimeManager* lpTimeManager)
    {
        mpNetworkModule = lpNetworkModule;
        mpPlayerManager = lpPlayerManager;
        mpTimeManager   = lpTimeManager;

        mfNoImpactTime                   = -1.0f;
        mbAreWeInOnlineGame              = false;
        miConsecutiveImpactsOnSamePlayer = 0;
        mLastVictimNetworkPlayerID       = -1;

        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            AggressiveDrivingData& lData = maAggressiveDrivingData[liIndex];
            lData.mPlayerID = -1;
            lData.mAggressiveDrivingMessageSend.Construct();
            lData.mAggressiveDrivingMessageRecv.Construct();
            lData.miBufferCount = 0;
        }
    }

    void NetworkAggressiveDrivingManager::Destruct()
    {
        // X360 0x82542E68: byte-identical to Construct's reset loop (it re-runs the per-entry
        // Construct + clears the scalar state), minus the manager-pointer stores.
        mfNoImpactTime                   = -1.0f;
        mbAreWeInOnlineGame              = false;
        miConsecutiveImpactsOnSamePlayer = 0;
        mLastVictimNetworkPlayerID       = -1;

        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            AggressiveDrivingData& lData = maAggressiveDrivingData[liIndex];
            lData.mPlayerID = -1;
            lData.mAggressiveDrivingMessageSend.Construct();
            lData.mAggressiveDrivingMessageRecv.Construct();
            lData.miBufferCount = 0;
        }
    }

    // ---------------------------------------------------------------------------------
    // Prepare / Release  (X360 @ 0x82542xxx -- trivial true returns in this slice)
    // ---------------------------------------------------------------------------------
    bool NetworkAggressiveDrivingManager::Prepare()
    {
        return true;
    }

    bool NetworkAggressiveDrivingManager::Release()
    {
        return true;
    }

    // ---------------------------------------------------------------------------------
    // OnRoundStart / OnRoundFinish  (X360 @ 0x82542ED0 / 0x82542EF8)
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::OnRoundStart()
    {
        mfNoImpactTime                   = -1.0f;
        mbAreWeInOnlineGame              = true;
        miConsecutiveImpactsOnSamePlayer = 0;
        mLastVictimNetworkPlayerID       = -1;
    }

    void NetworkAggressiveDrivingManager::OnRoundFinish()
    {
        mbAreWeInOnlineGame = false;
    }

    // ---------------------------------------------------------------------------------
    // ProcessBeforeSimulation  (X360 @ 0x82573C40)
    //   Drains inbound aggressive moves into local events, then decays the no-impact window.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::ProcessBeforeSimulation(
            BrnNetworkModuleIO::OutputBuffer* lpOutput, f32 lfTimeStep)
    {
        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule", CGS_ARTIST_FILE, 191 /* ARTIST 0x82573C78 */);
        CGS_ASSERT_AT(lpOutput != 0,
            "lpOutput", CGS_ARTIST_FILE, 192 /* ARTIST 0x82573C9C */);

        if (mbAreWeInOnlineGame)
        {
            HandleReceivingMessages(lpOutput);
            mfNoImpactTime -= lfTimeStep;
        }
    }

    // ---------------------------------------------------------------------------------
    // ProcessAfterSimulation  (X360 @ 0x82573CE0)
    //   Pulls the frame's impact/takedown events into buffered moves, then pumps the sends.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::ProcessAfterSimulation(
            const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule", CGS_ARTIST_FILE, 215 /* ARTIST 0x82573D10 */);

        if (mbAreWeInOnlineGame)
        {
            ProcessInputQueue(lpInput);
            HandleSendingMessages();
        }
    }

    // ---------------------------------------------------------------------------------
    // AddPlayer  (X360 @ 0x8254F548)
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::AddPlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 1057 /* ARTIST 0x8254F584 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer != 0)
        {
            // Claim the first free table slot (mPlayerID == -1).
            AggressiveDrivingData* lpDataEntry = GetAggressiveDrivingDataEntry(-1);
            CGS_ASSERT_AT(lpDataEntry != 0,
                "lpDataEntry",
                CGS_ARTIST_FILE, 1064 /* ARTIST 0x8254F5D0 */);

            lpNetworkPlayer->RegisterMessageType(KI_AGGRESSIVE_DRIVING_MESSAGE_TYPE,
                                                 sizeof(AggressiveDrivingMessage),
                                                 &lpDataEntry->mAggressiveDrivingMessageSend,
                                                 &lpDataEntry->mAggressiveDrivingMessageRecv,
                                                 0, 0, this);
            lpDataEntry->mPlayerID = lPlayerID;
        }
    }

    // ---------------------------------------------------------------------------------
    // RemovePlayer  (X360 @ 0x8254F608)
    //   Drops every buffered move that involves lPlayerID, then unregisters + frees the slot.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::RemovePlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 1097 /* ARTIST 0x8254F640 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);

        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            AggressiveDrivingData& lData = maAggressiveDrivingData[liIndex];
            if (lData.mPlayerID != -1)
            {
                for (s32 liMoveIndex = 0; liMoveIndex < lData.miBufferCount; ++liMoveIndex)
                {
                    const AggressiveMoveData& lMove = lData.maBuffer[liMoveIndex];
                    if (lMove.mAggressorNetworkPlayerID == lPlayerID ||
                        lMove.mVictimNetworkPlayerID == lPlayerID)
                    {
                        RemoveAggressiveMove(liIndex, liMoveIndex);
                        --liMoveIndex;   // re-test the slot the tail just shuffled into
                    }
                }
            }
        }

        if (lpNetworkPlayer != 0)
        {
            lpNetworkPlayer->UnRegisterMessageType(KI_AGGRESSIVE_DRIVING_MESSAGE_TYPE);
            AggressiveDrivingData* lpEntry = GetAggressiveDrivingDataEntry(lPlayerID);
            lpEntry->mPlayerID = -1;
        }
    }

    // ---------------------------------------------------------------------------------
    // Disconnected  (X360 @ 0x8254F710)
    //   Tear down every still-registered player slot.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::Disconnected()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            if (maAggressiveDrivingData[liIndex].mPlayerID != -1)
            {
                RemovePlayer(maAggressiveDrivingData[liIndex].mPlayerID);
                // ARTIST 0x8254F75C reports line 1152; the path is a literal (as __FILE__ is): a
                // named path array reorders the loop-hoisted message/file registers.
                CGS_ASSERT_AT(maAggressiveDrivingData[liIndex].mPlayerID == -1,
                    "maAggressiveDrivingData[liIndex].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID",
                    "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkAggressiveDrivingManager.cpp", 1152);
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // RemoveAggressiveMove  (X360 @ 0x825433C0)
    //   Shuffle the buffer down over [liMoveIndex] and drop the count by one.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::RemoveAggressiveMove(s32 liPlayerIndex, s32 liMoveIndex)
    {
        CGS_ASSERT_AT(liPlayerIndex >= 0,
            "liPlayerIndex >= 0",
            CGS_ARTIST_FILE, 892 /* ARTIST 0x825433FC */);
        CGS_ASSERT_AT(liPlayerIndex < KI_MAX_NETWORK_PLAYERS,
            "liPlayerIndex < KI_MAX_NETWORK_PLAYERS",
            CGS_ARTIST_FILE, 893 /* ARTIST 0x82543420 */);
        CGS_ASSERT_AT(liMoveIndex >= 0,
            "liMoveIndex >= 0",
            CGS_ARTIST_FILE, 894 /* ARTIST 0x82543444 */);
        CGS_ASSERT_AT(liMoveIndex < KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER,
            "liMoveIndex < KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER",
            CGS_ARTIST_FILE, 895 /* ARTIST 0x82543468 */);

        // DWARF :889/:890: lpMove and liEntriesToMove only; the table is indexed afresh at each use.
        CGS_ASSERT_AT(maAggressiveDrivingData[liPlayerIndex].miBufferCount > 0,
            "maAggressiveDrivingData[liPlayerIndex].miBufferCount > 0",
            CGS_ARTIST_FILE, 896 /* ARTIST 0x8254349C */);
        CGS_ASSERT_AT(liMoveIndex < maAggressiveDrivingData[liPlayerIndex].miBufferCount,
            "liMoveIndex < maAggressiveDrivingData[liPlayerIndex].miBufferCount",
            CGS_ARTIST_FILE, 897 /* ARTIST 0x825434C4 */);

        AggressiveMoveData* lpMove = &maAggressiveDrivingData[liPlayerIndex].maBuffer[liMoveIndex];
        const s32 liEntriesToMove = (KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER - 1) - liMoveIndex;
        CGS_ASSERT_AT((lpMove + liEntriesToMove) <= &maAggressiveDrivingData[liPlayerIndex].maBuffer[KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER],
            "(((char *) lpMove) + sizeof(AggressiveMoveData) * liEntriesToMove) <= " "(char *) &maAggressiveDrivingData[liPlayerIndex].maBuffer[KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER]",
            CGS_ARTIST_FILE, 904 /* ARTIST 0x82543514 */);

        std::memmove(lpMove, lpMove + 1, sizeof(AggressiveMoveData) * liEntriesToMove);
        --maAggressiveDrivingData[liPlayerIndex].miBufferCount;
    }

    // ---------------------------------------------------------------------------------
    // CompareMove  (X360 @ 0x82542xxx)
    //   Orders two moves by move-type (primary key, AggressiveMoveData+0x00) then magnitude
    //   (tiebreak, +0x30). Returns >0 if lpMove0 ranks above lpMove1, <0 if below, 0 if equal
    //   -- matching the (type, then float magnitude) comparisons inlined into AddNewMove's asm.
    // ---------------------------------------------------------------------------------
    s32 NetworkAggressiveDrivingManager::CompareMove(const AggressiveMoveData* lpMove0,
                                                     const AggressiveMoveData* lpMove1)
    {
        if (lpMove0->meAggressiveMoveType != lpMove1->meAggressiveMoveType)
        {
            return static_cast<s32>(lpMove0->meAggressiveMoveType)
                 - static_cast<s32>(lpMove1->meAggressiveMoveType);
        }
        // Equal type: higher magnitude ranks above.
        if (lpMove0->mfMagnitude > lpMove1->mfMagnitude) return 1;
        if (lpMove0->mfMagnitude < lpMove1->mfMagnitude) return -1;
        return 0;
    }

    // ---------------------------------------------------------------------------------
    // AddNewMove  (X360 @ 0x82542F08)
    //   Append lpNewMove to lpData's buffer. When the buffer is full, the X360 code finds the
    //   TOP-RANKED buffered move (max by (type, magnitude)) and overwrites it iff the new move
    //   ranks at least as high; otherwise the new move is dropped. If that top-ranked entry is
    //   itself a TAKE_DOWN (type 0 -- i.e. the whole buffer is takedowns) it asserts
    //   "Too many takedowns?!" and drops the new move.
    // ---------------------------------------------------------------------------------
    bool NetworkAggressiveDrivingManager::AddNewMove(AggressiveDrivingData* lpData,
                                                     const AggressiveMoveData* lpNewMove)
    {
        s32 liMoveIndex;
        s32 liBestIndex;

        if (lpData->miBufferCount < KI_MAX_PLAYER_AGGRESSIVE_MOVES_BUFFER)
        {
            liMoveIndex = lpData->miBufferCount;
            ++lpData->miBufferCount;
        }
        else
        {
            // Buffer full: find the top-ranked buffered move (max by (type, magnitude)).
            liBestIndex = 0;
            for (s32 liIndex = 0; liIndex < lpData->miBufferCount; ++liIndex)
            {
                if (CompareMove(&lpData->maBuffer[liIndex], &lpData->maBuffer[liBestIndex]) > 0)
                {
                    liBestIndex = liIndex;
                }
            }

            if (lpData->maBuffer[liBestIndex].meAggressiveMoveType == E_AGGRESSIVE_MOVE_TAKE_DOWN)
            {
                CGS_FAIL_STREAM_AT("Too many takedowns?!", CGS_ARTIST_FILE, 495);
                return false;
            }

            if (CompareMove(&lpData->maBuffer[liBestIndex], lpNewMove) > 0)
            {
                // ARTIST 0x82543090..0x825430D4: the log streams the buffered move's type.
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "Not adding aggressive move "
                    << static_cast<s32>(lpData->maBuffer[liBestIndex].meAggressiveMoveType)
                    << " as it's less interesting than those buffered\n";
                return false;
            }
            liMoveIndex = liBestIndex;
        }

        lpData->maBuffer[liMoveIndex] = *lpNewMove;
        return true;
    }

    // ---------------------------------------------------------------------------------
    // UpdateOnlineBattling  (X360 @ 0x825430E8)
    //   Tracks consecutive impacts on the same victim; once the threshold is reached, queues a
    //   BATTLING aggressive move against that victim for every tracked player.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::UpdateOnlineBattling(
            const BrnPhysics::Vehicle::ImpactEvent* lpImpactEvent)
    {
        // DWARF :810-:816 lists no interface local: the ids come through BrnNetworkModule's own
        // GetNetworkPlayerID forward (DecFIGS BrnNetworkModule.h:545, header inline), as ARTIST's
        // `module + 0xC7B90` argument shows (0x825430FC).
        const EActiveRaceCarIndex leImpactAggressorActiveRaceCarIndex =
            lpImpactEvent->meAggressorActiveRaceCarIndex;
        const EActiveRaceCarIndex leImpactVictimActiveRaceCarIndex =
            lpImpactEvent->meVictimActiveRaceCarIndex;

        const NetworkPlayerID lImpactAggressorNetworkPlayerID =
            mpNetworkModule->GetNetworkPlayerID(leImpactAggressorActiveRaceCarIndex);
        const NetworkPlayerID lImpactVictimNetworkPlayerID =
            mpNetworkModule->GetNetworkPlayerID(leImpactVictimActiveRaceCarIndex);

        const BrnNetwork::EAggressiveMoveType leMoveType =
            static_cast<BrnNetwork::EAggressiveMoveType>(lpImpactEvent->meImpactType);
        if (leMoveType != E_AGGRESSIVE_MOVE_BATTLING && leMoveType != E_AGGRESSIVE_MOVE_TRADING_PAINT)
        {
            return;
        }

        if (lImpactVictimNetworkPlayerID == mLastVictimNetworkPlayerID && mfNoImpactTime >= 0.0f)
        {
            ++miConsecutiveImpactsOnSamePlayer;
        }
        else
        {
            mLastVictimNetworkPlayerID       = lImpactVictimNetworkPlayerID;
            miConsecutiveImpactsOnSamePlayer = 1;
            mfNoImpactTime                   = KF_BATTLING_IMPACT_DELAY;
        }

        if (miConsecutiveImpactsOnSamePlayer < KI_CONSECUTIVE_IMPACTS_FOR_BATTLING)
        {
            return;
        }

        for (s32 liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            AggressiveDrivingData* lpEntry = &maAggressiveDrivingData[liIndex];
            CGS_ASSERT_AT(lpEntry != 0,
                "lpEntry",
                CGS_ARTIST_FILE, 843 /* ARTIST 0x82543218 */);
            CGS_ASSERT_AT(leImpactAggressorActiveRaceCarIndex >= 0,
                "leImpactAggressorActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_FILE, 845 /* ARTIST 0x8254323C */);
            CGS_ASSERT_AT(leImpactAggressorActiveRaceCarIndex < KI_MAX_RACE_CARS,
                "leImpactAggressorActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE, 846 /* ARTIST 0x82543260 */);
            CGS_ASSERT_AT(leImpactVictimActiveRaceCarIndex >= 0,
                "leImpactVictimActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_FILE, 847 /* ARTIST 0x82543284 */);
            CGS_ASSERT_AT(leImpactVictimActiveRaceCarIndex < KI_MAX_RACE_CARS,
                "leImpactVictimActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE, 848 /* ARTIST 0x825432A8 */);
            CGS_ASSERT_AT(lImpactAggressorNetworkPlayerID != -1,
                "lImpactAggressorNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 849 /* ARTIST 0x825432CC */);
            CGS_ASSERT_AT(lImpactVictimNetworkPlayerID != -1,
                "lImpactVictimNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 850 /* ARTIST 0x825432EC */);
            CGS_ASSERT_AT(leImpactAggressorActiveRaceCarIndex != leImpactVictimActiveRaceCarIndex,
                "leImpactAggressorActiveRaceCarIndex != leImpactVictimActiveRaceCarIndex",
                CGS_ARTIST_FILE, 852 /* ARTIST 0x82543314 */);
            CGS_ASSERT_AT(lImpactAggressorNetworkPlayerID != lImpactVictimNetworkPlayerID,
                "lImpactAggressorNetworkPlayerID != lImpactVictimNetworkPlayerID",
                CGS_ARTIST_FILE, 853 /* ARTIST 0x82543338 */);

            AggressiveMoveData lNewMove;
            lNewMove.Clear();
            lNewMove.meAggressiveMoveType      = E_AGGRESSIVE_MOVE_BATTLING;
            lNewMove.mAggressorNetworkPlayerID = lImpactAggressorNetworkPlayerID;
            lNewMove.mVictimNetworkPlayerID    = lImpactVictimNetworkPlayerID;
            lNewMove.muImpactScore             = lpImpactEvent->muScore;
            lNewMove.mDirection                = lpImpactEvent->mDirection;
            lNewMove.mfMagnitude               = lpImpactEvent->mfMagnitude;
            lNewMove.mfDuration                = lpImpactEvent->mfDuration;
            lNewMove.mfSteeringDirection       = lpImpactEvent->mfSteeringDirection;
            lNewMove.mfRecoveryTime            = lpImpactEvent->mfRecoveryTime;
            lNewMove.miNumberOfTimesTriedToSend = 0;

            AddNewMove(lpEntry, &lNewMove);
        }
    }

    // ---------------------------------------------------------------------------------
    // AddImpactEvent  (X360 @ 0x8254F208)
    //   Classify one local impact and buffer it (against the remote car) as an aggressive move.
    // ---------------------------------------------------------------------------------
    bool NetworkAggressiveDrivingManager::AddImpactEvent(
            const BrnPhysics::Vehicle::ImpactEvent* lpImpactEvent)
    {
        if (mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED) == 0)
        {
            return false;
        }

        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        const bool lbHaveLocal =
            mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID);
        CGS_ASSERT_AT(lbHaveLocal,
            "mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID( &lLocalPlayerID )",
            CGS_ARTIST_FILE, 717 /* ARTIST 0x8254F288 */);

        BrnNetworkModuleIO::GameStateToNetworkInterface* lpInterface =
            mpNetworkModule->GetGameStateToNetworkInterface();
        const EActiveRaceCarIndex leLocalActiveRaceCarIndex =
            lpInterface->GetActiveRaceCarIndex(lLocalPlayerID);

        const EActiveRaceCarIndex leAggressorActiveRaceCarIndex =
            lpImpactEvent->meAggressorActiveRaceCarIndex;
        const EActiveRaceCarIndex leVictimActiveRaceCarIndex =
            lpImpactEvent->meVictimActiveRaceCarIndex;

        // Pick the *remote* participant: if we are the aggressor the takedown is "ours" so also
        // feed the battling tracker; if we are the victim only the remote (aggressor) matters.
        EActiveRaceCarIndex leRemoteActiveRaceCarIndex;
        if (leAggressorActiveRaceCarIndex == leLocalActiveRaceCarIndex)
        {
            leRemoteActiveRaceCarIndex = leVictimActiveRaceCarIndex;
            UpdateOnlineBattling(lpImpactEvent);
        }
        else if (leVictimActiveRaceCarIndex == leLocalActiveRaceCarIndex)
        {
            leRemoteActiveRaceCarIndex = leAggressorActiveRaceCarIndex;
        }
        else
        {
            return false;
        }

        CGS_ASSERT_AT(leRemoteActiveRaceCarIndex != leLocalActiveRaceCarIndex,
            "leRemoteActiveRaceCarIndex != leLocalActiveRaceCarIndex",
            CGS_ARTIST_FILE, 736 /* ARTIST 0x8254F2F8 */);

        const NetworkPlayerID lPlayerID = lpInterface->GetNetworkPlayerID(leRemoteActiveRaceCarIndex);
        AggressiveDrivingData* lpEntry = GetAggressiveDrivingDataEntry(lPlayerID);
        CGS_ASSERT_AT(lpEntry != 0,
            "lpEntry",
            CGS_ARTIST_FILE, 741 /* ARTIST 0x8254F33C */);

        // Map the physics impact type onto the aggressive-move type.
        AggressiveMoveData lNewMove;
        lNewMove.Clear();
        lNewMove.mAggressorNetworkPlayerID = -1;
        lNewMove.mVictimNetworkPlayerID    = -1;
        lNewMove.meTakedownType            = static_cast<BrnGameState::ETakedownType>(-1);

        switch (lpImpactEvent->meImpactType)
        {
        case 1:  lNewMove.meAggressiveMoveType = E_AGGRESSIVE_MOVE_TRADING_PAINT; break; // slam
        case 3:  lNewMove.meAggressiveMoveType = E_AGGRESSIVE_MOVE_SLAM;          break;
        case 4:  lNewMove.meAggressiveMoveType = E_AGGRESSIVE_MOVE_SHUNT;         break;
        default: return false;
        }

        CGS_ASSERT_AT(leAggressorActiveRaceCarIndex >= 0,
            "lpImpactEvent->meAggressorActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
            CGS_ARTIST_FILE, 771 /* ARTIST 0x8254F3E0 */);
        CGS_ASSERT_AT(leAggressorActiveRaceCarIndex < KI_MAX_RACE_CARS,
            "lpImpactEvent->meAggressorActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            CGS_ARTIST_FILE, 772 /* ARTIST 0x8254F408 */);
        CGS_ASSERT_AT(leVictimActiveRaceCarIndex >= 0,
            "lpImpactEvent->meVictimActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
            CGS_ARTIST_FILE, 773 /* ARTIST 0x8254F430 */);
        CGS_ASSERT_AT(leVictimActiveRaceCarIndex < KI_MAX_RACE_CARS,
            "lpImpactEvent->meVictimActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            CGS_ARTIST_FILE, 774 /* ARTIST 0x8254F458 */);
        CGS_ASSERT_AT(leVictimActiveRaceCarIndex != leAggressorActiveRaceCarIndex,
            "lpImpactEvent->meVictimActiveRaceCarIndex != lpImpactEvent->meAggressorActiveRaceCarIndex",
            CGS_ARTIST_FILE, 775 /* ARTIST 0x8254F484 */);

        const NetworkPlayerID lAggressorNetworkPlayerID =
            lpInterface->GetNetworkPlayerID(leAggressorActiveRaceCarIndex);
        const NetworkPlayerID lVictimNetworkPlayerID =
            lpInterface->GetNetworkPlayerID(leVictimActiveRaceCarIndex);
        CGS_ASSERT_AT(lAggressorNetworkPlayerID != lVictimNetworkPlayerID,
            "lAggressorNetworkPlayerID != lVictimNetworkPlayerID",
            CGS_ARTIST_FILE, 780 /* ARTIST 0x8254F4D4 */);

        lNewMove.mAggressorNetworkPlayerID  = lAggressorNetworkPlayerID;
        lNewMove.mVictimNetworkPlayerID     = lVictimNetworkPlayerID;
        lNewMove.muImpactScore              = lpImpactEvent->muScore;
        lNewMove.mDirection                 = lpImpactEvent->mDirection;
        lNewMove.mfMagnitude                = lpImpactEvent->mfMagnitude;
        lNewMove.mfDuration                 = lpImpactEvent->mfDuration;
        lNewMove.mfSteeringDirection        = lpImpactEvent->mfSteeringDirection;
        lNewMove.mfRecoveryTime             = lpImpactEvent->mfRecoveryTime;
        lNewMove.miNumberOfTimesTriedToSend = 0;

        AddNewMove(lpEntry, &lNewMove);
        return true;
    }

    // ---------------------------------------------------------------------------------
    // AddTakedownEvent  (X360 @ 0x82570A88)
    //   Buffer a takedown the local player performed/suffered as an aggressive move for every
    //   tracked player, flagging "settled score" from the live-revenge relationship.
    // ---------------------------------------------------------------------------------
    bool NetworkAggressiveDrivingManager::AddTakedownEvent(const BrnGameState::TakedownEvent* lpTakedownEvent)
    {
        // DWARF :523..:537: lLocalPlayerID, lNetworkPlayerID, the two race-car indices, the two
        // network ids, liIndex, the live-revenge score, three flags, lpEntry, lpLiveRevengeRelationship,
        // liNumberOfNetworkPlayers and lNewMove. ARTIST clears the three flags before anything else
        // (0x82570A98..0x82570AB0) and reaches the interface through BrnNetworkModule's own accessors.
        NetworkPlayerID                   lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        NetworkPlayerID                   lNetworkPlayerID;
        ::EActiveRaceCarIndex             leAggressorActiveRaceCarIndex;
        ::EActiveRaceCarIndex             leVictimActiveRaceCarIndex;
        s32                               liLocalPlayerLiveRevengeScore;
        NetworkPlayerID                   lAggressorNetworkPlayerID;
        NetworkPlayerID                   lVictimNetworkPlayerID;
        bool                              lbScoreSettled = false;
        bool                              lbAggressor    = false;
        bool                              lbVictim       = false;

        if (mpPlayerManager->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED) == 0)
        {
            return false;
        }

        leAggressorActiveRaceCarIndex = lpTakedownEvent->meAggressorIndex;
        leVictimActiveRaceCarIndex    = lpTakedownEvent->meVictimIndex;
        CGS_ASSERT_AT(leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex,
                   "leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex", CGS_ARTIST_FILE, 548);

        if (lpTakedownEvent->mbMarkedManTakeDown)
        {
            UpdateMarkedPlayersOnMarkedManTakeDown(
                static_cast<EActiveRaceCarIndex>(leAggressorActiveRaceCarIndex));
        }
        if (lpTakedownEvent->mbRemote)
        {
            return false;
        }

        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID),
                   "mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNextLocalPlayerID( &lLocalPlayerID )", CGS_ARTIST_FILE, 562);

        // Is the local player the aggressor or the victim of this takedown?
        if (static_cast<s32>(leAggressorActiveRaceCarIndex) ==
            static_cast<s32>(mpNetworkModule->GetActiveRaceCarIndex(lLocalPlayerID)))
        {
            lNetworkPlayerID = mpNetworkModule->GetNetworkPlayerID(
                static_cast<EActiveRaceCarIndex>(leVictimActiveRaceCarIndex));
            lbAggressor = true;
        }
        else if (static_cast<s32>(leVictimActiveRaceCarIndex) ==
                 static_cast<s32>(mpNetworkModule->GetActiveRaceCarIndex(lLocalPlayerID)))
        {
            lNetworkPlayerID = mpNetworkModule->GetNetworkPlayerID(
                static_cast<EActiveRaceCarIndex>(leAggressorActiveRaceCarIndex));
            lbVictim = true;
        }
        else
        {
            return false;
        }

        // Decide whether this takedown "settles a score" via the live-revenge relationship.
        if (lNetworkPlayerID != -1)
        {
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager() != 0,
                       "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 586);
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetLiveRevengeManager() != 0,
                       "mpNetworkModule->GetNetworkManager()->GetLiveRevengeManager()", CGS_ARTIST_FILE, 587);

            const LiveRevengeRelationship* lpLiveRevengeRelationship =
                mpNetworkModule->GetNetworkManager()->GetLiveRevengeManager()->GetNonConstRevengeRelation(lNetworkPlayerID);
            CGS_ASSERT_AT(lpLiveRevengeRelationship != 0, "lpLiveRevengeRelationship", CGS_ARTIST_FILE, 590);

            liLocalPlayerLiveRevengeScore = lpLiveRevengeRelationship->GetCurrentScoreForLocalPlayer();
            if ((liLocalPlayerLiveRevengeScore > 0 && lbVictim) || (liLocalPlayerLiveRevengeScore < 0 && lbAggressor))
            {
                lbScoreSettled = true;
            }
            else
            {
                lbScoreSettled = false;
            }
        }

        // Buffer the takedown move against every tracked player.
        // ARTIST 0x82570CC0..0x82570CE4: the count is read once into a local that nothing uses, and
        // the loop test asks the player manager again on every iteration.
        const s32 liNumberOfNetworkPlayers = mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
        (void)liNumberOfNetworkPlayers;
        for (s32 liIndex = 0; liIndex < mpNetworkModule->GetNetworkManager()->GetPlayerManager()->GetNumberNetworkPlayers(CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED); ++liIndex)
        {
            AggressiveDrivingData* lpEntry = &maAggressiveDrivingData[liIndex];
            CGS_ASSERT_AT(lpEntry->mPlayerID != lLocalPlayerID,
                       "maAggressiveDrivingData[liIndex].mPlayerID != lLocalPlayerID", CGS_ARTIST_FILE, 604);
            CGS_ASSERT_AT(lpEntry != 0, "lpEntry", CGS_ARTIST_FILE, 606);

            if (lpEntry->mPlayerID != -1)
            {
                CGS_ASSERT_AT(leAggressorActiveRaceCarIndex >= 0,
                           "leAggressorActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 614);
                CGS_ASSERT_AT(leAggressorActiveRaceCarIndex < KI_MAX_RACE_CARS,
                           "leAggressorActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 615);
                CGS_ASSERT_AT(leVictimActiveRaceCarIndex >= 0,
                           "leVictimActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 616);
                CGS_ASSERT_AT(leVictimActiveRaceCarIndex < KI_MAX_RACE_CARS,
                           "leVictimActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 617);
                CGS_ASSERT_AT(leVictimActiveRaceCarIndex != leAggressorActiveRaceCarIndex,
                           "leVictimActiveRaceCarIndex != leAggressorActiveRaceCarIndex", CGS_ARTIST_FILE, 618);

                AggressiveMoveData lNewMove;
                lAggressorNetworkPlayerID =
                    mpNetworkModule->GetNetworkPlayerID(static_cast<EActiveRaceCarIndex>(leAggressorActiveRaceCarIndex));
                lNewMove.Clear();
                lNewMove.meAggressiveMoveType      = E_AGGRESSIVE_MOVE_TAKE_DOWN;
                lNewMove.mAggressorNetworkPlayerID = lAggressorNetworkPlayerID;
                lVictimNetworkPlayerID =
                    mpNetworkModule->GetNetworkPlayerID(static_cast<EActiveRaceCarIndex>(leVictimActiveRaceCarIndex));
                lNewMove.mVictimNetworkPlayerID    = lVictimNetworkPlayerID;
                lNewMove.meTakedownType            = lpTakedownEvent->meType;
                lNewMove.mbMarkedMan               = lpTakedownEvent->mbMarkedManTakeDown;
                lNewMove.mbSettledScore            = lbScoreSettled;
                lNewMove.miNumberOfTimesTriedToSend = 0;

                // ARTIST 0x82570EB4..0x82570EE0: the move's type goes to the log channel as an integer.
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "***** AGG MOVE: " << static_cast<s32>(lNewMove.meAggressiveMoveType) << "*****\n";
                AddNewMove(lpEntry, &lNewMove);
            }
        }
        return true;
    }

    // ---------------------------------------------------------------------------------
    // UpdateMarkedPlayersOnMarkedManTakeDown  (X360 @ 0x8256CBD0)
    //   On a marked-man takedown by leAggressor, forget the marked man the aggressor's menu data
    //   holds: resolve the aggressor's network player id, fetch its menu data (asserted, cpp:665),
    //   and reset the stored marked-man id to invalid. The result says whether a marked man was
    //   set. DWARF locals (cpp:659..661): lPlayerID, lbResetMarkedMan, lpPlayerMenuData.
    //   (A silent-drop stub on dev: it returned whether the aggressor id was valid.)
    // ---------------------------------------------------------------------------------
    bool NetworkAggressiveDrivingManager::UpdateMarkedPlayersOnMarkedManTakeDown(
            EActiveRaceCarIndex leAggressorActiveRaceCarIndex)
    {
        NetworkPlayerID lPlayerID = mpNetworkModule->GetNetworkPlayerID(leAggressorActiveRaceCarIndex);
        bool lbResetMarkedMan;
        PlayerMenuData* lpPlayerMenuData = static_cast<PlayerMenuData*>(mpPlayerManager->GetMenuDataByID(lPlayerID));
        CGS_ASSERT_AT(lpPlayerMenuData, "lpPlayerMenuData", CGS_ARTIST_FILE, 665);
        lbResetMarkedMan = lpPlayerMenuData->mMarkedManID != CgsNetwork::K_INVALID_PLAYER_ID;
        lpPlayerMenuData->mMarkedManID = CgsNetwork::K_INVALID_PLAYER_ID;
        return lbResetMarkedMan;
    }

    // ---------------------------------------------------------------------------------
    // ProcessInputQueue  (X360 @ 0x82570F38)
    //   Forward every queued impact + takedown event into the buffering path.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::ProcessInputQueue(
            const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule", CGS_ARTIST_FILE, 925 /* ARTIST 0x82570F68 */);
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager", CGS_ARTIST_FILE, 926 /* ARTIST 0x82570F90 */);

        const CgsModule::BaseEventQueue<BrnPhysics::Vehicle::ImpactEvent>* lpImpactQueue =
            lpInput->GetVehicleOutputInterface()->GetImpactEventQueue();
        for (s32 liIndex = 0; liIndex < lpImpactQueue->GetLength(); ++liIndex)
        {
            BrnPhysics::Vehicle::ImpactEvent lImpactEvent = lpImpactQueue->GetEvent(liIndex);
            AddImpactEvent(&lImpactEvent);
        }

        const CgsModule::BaseEventQueue<BrnGameState::TakedownEvent>* lpTakedownQueue =
            lpInput->GetTakedownEventInputQueue();
        for (s32 liEventIndex = 0; liEventIndex < lpTakedownQueue->GetLength(); ++liEventIndex)
        {
            BrnGameState::TakedownEvent lTakedownEvent = lpTakedownQueue->GetEvent(liEventIndex);
            AddTakedownEvent(&lTakedownEvent);
        }
    }

    // ---------------------------------------------------------------------------------
    // HandleSendingMessages  (X360 @ 0x82543540)
    //   Drop over-sent moves, bump every buffered move's retry count for players whose
    //   round-robin turn it is, then pack the buffer into the per-player send message.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::HandleSendingMessages()
    {
        s32                          liPlayerIndex;
        s32                          liMoveIndex;
        s32                          liMovesToSendToPlayer;
        NetworkPlayerID              lPlayerID;
        AggressiveMoveData*          lpMove;

        CGS_ASSERT_AT(mpNetworkModule != 0,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 969 /* ARTIST 0x82543578 */);
        CGS_ASSERT_AT(mpPlayerManager != 0,
            "mpPlayerManager",
            CGS_ARTIST_FILE, 970 /* ARTIST 0x825435A0 */);

        // First pass: drop any move that has already been sent its full quota.
        for (liPlayerIndex = 0; liPlayerIndex < KI_MAX_NETWORK_PLAYERS; ++liPlayerIndex)
        {
            if (maAggressiveDrivingData[liPlayerIndex].mPlayerID != -1)
            {
                lpMove = maAggressiveDrivingData[liPlayerIndex].maBuffer;
                for (liMoveIndex = 0; liMoveIndex < maAggressiveDrivingData[liPlayerIndex].miBufferCount; ++liMoveIndex, ++lpMove)
                {
                    if (lpMove->miNumberOfTimesTriedToSend >= KI_MAX_NUMBER_OF_AGGRESSIVE_MOVE_SENDS)
                    {
                        RemoveAggressiveMove(liPlayerIndex, liMoveIndex);
                        --liMoveIndex;   // re-test the slot the tail shuffled into
                        --lpMove;
                    }
                }
            }
        }

        // Second pass: for players whose turn it is, bump retry counts and pack + send.
        for (liPlayerIndex = 0; liPlayerIndex < KI_MAX_NETWORK_PLAYERS; ++liPlayerIndex)
        {
            lPlayerID = maAggressiveDrivingData[liPlayerIndex].mPlayerID;
            if (lPlayerID != -1)
            {
                if (mpPlayerManager->IsPlayerTurnToSendRoundRobinMessage(lPlayerID, true, 0))
                {
                    for (liMoveIndex = 0; liMoveIndex < maAggressiveDrivingData[liPlayerIndex].miBufferCount; ++liMoveIndex)
                    {
                        ++maAggressiveDrivingData[liPlayerIndex].maBuffer[liMoveIndex].miNumberOfTimesTriedToSend;
                    }

                    if (maAggressiveDrivingData[liPlayerIndex].miBufferCount > KI_MAX_NUMBER_OF_AGGRESSIVE_MOVE_SENDS)
                    {
                        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                            << "WARNING: Sending " << maAggressiveDrivingData[liPlayerIndex].miBufferCount
                            << " aggressive moves, which seems high!\n";
                    }

                    liMovesToSendToPlayer = maAggressiveDrivingData[liPlayerIndex].miBufferCount;
                    if (liMovesToSendToPlayer > 0)
                    {
                        maAggressiveDrivingData[liPlayerIndex].mAggressiveDrivingMessageSend.PrepareForSend(
                            mpTimeManager->GetCurrentFrameNumber(), liMovesToSendToPlayer,
                            maAggressiveDrivingData[liPlayerIndex].maBuffer);
                    }
                }
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // HandleReceivingMessages  (X360 @ 0x825703C0)
    //   Pull inbound aggressive moves out of every player's recv message and turn each one back
    //   into the matching local event (takedown / impact / battling-gui), keyed by move type.
    // ---------------------------------------------------------------------------------
    void NetworkAggressiveDrivingManager::HandleReceivingMessages(BrnNetworkModuleIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 242);

        CgsModule::BaseEventQueue<BrnPhysics::Vehicle::ImpactEvent>* lpImpactEventQueue =
            lpOutput->GetVehicleInputInterface()->GetImpactEventQueue();
        CgsModule::BaseEventQueue<BrnGameState::TakedownEvent>* lpTakedownEventQueue =
            lpOutput->GetTakedownEventOutputQueue();

        BrnNetworkModuleIO::GameStateToNetworkInterface* lpInterface =
            mpNetworkModule->GetGameStateToNetworkInterface();

        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_NETWORK_PLAYERS; ++liPlayerIndex)
        {
            AggressiveDrivingData& lData = maAggressiveDrivingData[liPlayerIndex];
            if (lData.mPlayerID == -1)
            {
                continue;
            }

            s32 liNumberOfMoves = 0;
            AggressiveMoveData laAggressiveMoveDataArray[KI_MAX_AGGRESSIVE_MOVES];
            if (!lData.mAggressiveDrivingMessageRecv.Retrieve(&liNumberOfMoves, laAggressiveMoveDataArray))
            {
                continue;
            }

            for (s32 liMoveIndex = 0; liMoveIndex < liNumberOfMoves; ++liMoveIndex)
            {
                const AggressiveMoveData& lMove = laAggressiveMoveDataArray[liMoveIndex];

                const EActiveRaceCarIndex leAggressorActiveRaceCarIndex =
                    lpInterface->GetActiveRaceCarIndex(lMove.mAggressorNetworkPlayerID);
                const EActiveRaceCarIndex leVictimActiveRaceCarIndex =
                    lpInterface->GetActiveRaceCarIndex(lMove.mVictimNetworkPlayerID);

                // Both participants must be present in this client's car mapping.
                if (leAggressorActiveRaceCarIndex == -1 || leVictimActiveRaceCarIndex == -1)
                {
                    continue;
                }

                switch (lMove.meAggressiveMoveType)
                {
                case E_AGGRESSIVE_MOVE_TAKE_DOWN:
                {
                    CGS_ASSERT(lMove.mAggressorNetworkPlayerID != lMove.mVictimNetworkPlayerID,
                               "laAggressiveMoveDataArray[liMoveIndex].mAggressorNetworkPlayerID != "
                               "laAggressiveMoveDataArray[liMoveIndex].mVictimNetworkPlayerID");
                    CGS_ASSERT(leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex,
                               "leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex");

                    BrnGameState::TakedownEvent lTakedownEvent;
                    lTakedownEvent.meAggressorIndex        = leAggressorActiveRaceCarIndex;
                    lTakedownEvent.meVictimIndex           = leVictimActiveRaceCarIndex;
                    lTakedownEvent.meType                  = lMove.meTakedownType;
                    lTakedownEvent.mbMarkedManTakeDown     = lMove.mbMarkedMan;
                    lTakedownEvent.mbRemote                = true;
                    lTakedownEvent.mbSettledScore          = lMove.mbSettledScore;

                    if (lMove.mbMarkedMan)
                    {
                        if (!UpdateMarkedPlayersOnMarkedManTakeDown(leAggressorActiveRaceCarIndex))
                        {
                            lTakedownEvent.mbMarkedManTakeDown = false;
                        }
                    }

                    CGS_ASSERT_AT(leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex,
                               "lTakedownEvent.meAggressorIndex != lTakedownEvent.meVictimIndex", CGS_ARTIST_FILE, 315);

                    // The X360 reuses the first already-queued takedown when present rather than
                    // appending a duplicate; otherwise it adds a fresh event.
                    if (lpTakedownEventQueue->GetLength() <= 0)
                    {
                        lpTakedownEventQueue->AddEvent(lTakedownEvent);
                    }
                    break;
                }
                case E_AGGRESSIVE_MOVE_SLAM:
                case E_AGGRESSIVE_MOVE_SHUNT:
                case E_AGGRESSIVE_MOVE_TRADING_PAINT:
                {
                    CGS_ASSERT_AT(leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex,
                               "leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex", CGS_ARTIST_FILE, 296);

                    BrnPhysics::Vehicle::ImpactEvent lImpactEvent;
                    // Map the aggressive-move type back onto the physics impact type.
                    switch (lMove.meAggressiveMoveType)
                    {
                    case E_AGGRESSIVE_MOVE_SLAM:          lImpactEvent.meImpactType = static_cast<BrnPhysics::Vehicle::EImpactType>(3); break;
                    case E_AGGRESSIVE_MOVE_SHUNT:         lImpactEvent.meImpactType = static_cast<BrnPhysics::Vehicle::EImpactType>(4); break;
                    case E_AGGRESSIVE_MOVE_TRADING_PAINT: lImpactEvent.meImpactType = static_cast<BrnPhysics::Vehicle::EImpactType>(1); break;
                    default:                              lImpactEvent.meImpactType = static_cast<BrnPhysics::Vehicle::EImpactType>(0); break;
                    }
                    lImpactEvent.meAggressorActiveRaceCarIndex = leAggressorActiveRaceCarIndex;
                    lImpactEvent.meVictimActiveRaceCarIndex    = leVictimActiveRaceCarIndex;
                    lImpactEvent.mDirection                    = lMove.mDirection;
                    lImpactEvent.mfMagnitude                   = lMove.mfMagnitude;
                    lImpactEvent.mfDuration                    = lMove.mfDuration;
                    lImpactEvent.mfSteeringDirection           = lMove.mfSteeringDirection;
                    lImpactEvent.mfRecoveryTime                = lMove.mfRecoveryTime;
                    lImpactEvent.muScore                       = lMove.muImpactScore;

                    lpImpactEventQueue->AddEvent(lImpactEvent);
                    break;
                }
                case E_AGGRESSIVE_MOVE_BATTLING:
                {
                    NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                    const bool lbHaveLocal = mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
                    CGS_ASSERT_AT(lbHaveLocal, "mpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID)", CGS_ARTIST_FILE, 346);

                    CGS_ASSERT_AT(leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex,
                               "leAggressorActiveRaceCarIndex != leVictimActiveRaceCarIndex", CGS_ARTIST_FILE, 347);
                    CGS_ASSERT_AT(leAggressorActiveRaceCarIndex >= 0,
                               "leAggressorActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 349);
                    CGS_ASSERT_AT(leAggressorActiveRaceCarIndex < KI_MAX_RACE_CARS,
                               "leAggressorActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 350);
                    CGS_ASSERT_AT(leVictimActiveRaceCarIndex >= 0,
                               "leVictimActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 351);
                    CGS_ASSERT_AT(leVictimActiveRaceCarIndex < KI_MAX_RACE_CARS,
                               "leVictimActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 352);
                    CGS_ASSERT(leAggressorActiveRaceCarIndex !=
                                   lpInterface->GetActiveRaceCarIndex(lLocalPlayerID),
                               "leAggressorActiveRaceCarIndex != mpNetworkModule->GetActiveRaceCarIndex( lLocalPlayerID )");

                    // Only surface a battling gui event when the local player is the one being
                    // battled (the victim of the inbound battling move).
                    if (leVictimActiveRaceCarIndex != lpInterface->GetActiveRaceCarIndex(lLocalPlayerID))
                    {
                        // The X360 builds a BrnGui::GuiNetworkPlayerBattlingEvent {aggressor, victim}
                        // and AddEvent()s it (type id 483) onto OutputBuffer::GetGuiEventQueue(). That
                        // gui-event type + the variable gui-event queue are not yet reconstructed, so the
                        // dispatch is documented here rather than fabricated; the relay's own state is
                        // already fully updated above.
                    }
                    break;
                }
                default:
                    // (X360 logs "Aggressive move type N not handled yet!" -- dev-only, omitted.)
                    CGS_FAIL("Aggressive move type not handled yet");
                    break;
                }
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // GetAggressiveDrivingDataEntry  (X360 @ 0x82543780; DWARF cpp:1169, locals :1171/:1172)
    //   Linear search by mPlayerID; the not-found assert (ARTIST 0x825437E4, line 1183) lives in
    //   the callee, which is why ARTIST's callers call it rather than inline it.
    // ---------------------------------------------------------------------------------
    NetworkAggressiveDrivingManager::AggressiveDrivingData*
    NetworkAggressiveDrivingManager::GetAggressiveDrivingDataEntry(NetworkPlayerID lPlayerID)
    {
        AggressiveDrivingData* lpEntry = 0;
        s32                    liIndex;

        for (liIndex = 0; liIndex < KI_MAX_NETWORK_PLAYERS; ++liIndex)
        {
            if (maAggressiveDrivingData[liIndex].mPlayerID == lPlayerID)
            {
                lpEntry = &maAggressiveDrivingData[liIndex];
                break;
            }
        }

        CGS_ASSERT_AT(lpEntry != 0,
            "lpEntry",
            CGS_ARTIST_FILE, 1183 /* ARTIST 0x825437E4 */);
        return lpEntry;
    }
} // namespace BrnNetwork
