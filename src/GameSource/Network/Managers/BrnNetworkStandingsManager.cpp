// ===================================================================================
// BrnNetwork::StandingsManager -- implementation
//   b5-decomp/src/GameSource/Network/Managers/BrnNetworkStandingsManager.cpp
//
// Reconstructed from the X360 ARTIST pseudocode + ASM (spine), the DecFIGS DWARF (shape), and
// the project conventions. All member / interface access is BY NAME through the reconstructed
// headers; no raw offset pointer arithmetic. This TU's ledger covers 10 functions:
//   Construct, Destruct, ClearStandingsData, AddPlayer, RemovePlayer, Disconnected,
//   GetStandingsDataEntry, HandlePlayerFinishedMode, SendPlayerFinishedRoundMessage,
//   _RoundFinishedMessageArrivedCallback.
//
// The X360 build interleaves dev-only CgsDev::StrStream debug formatting into the assert paths
// (e.g. "Bad distance ..."); the project assert macro CGS_ASSERT carries the condition message
// and supplies file/line itself, so the streamed numeric formatting (sub_821F0F40 et al.) has no
// observable effect and is folded into the CGS_ASSERT at each site.
// ===================================================================================
#include "GameSource/Network/Managers/BrnNetworkStandingsManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkStandingsManager.cpp"
#include "GameSource/Network/BrnNetworkModule.h"                                // BrnNetworkModule::GetNetworkManager / GetGameStateToNetworkInterface
#include "GameSource/Network/BrnNetworkManager.h"                               // BrnNetworkManager::GetPlayerManager / GetRound
#include "GameSource/Network/BrnNetworkPlayer.h"                                 // BrnNetworkPlayer::SetEliminated (the registry stores BrnNetworkPlayer-derived peers)
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"  // GameStateToNetworkInterface::GetNetworkPlayerID / GetActiveRaceCarIndex
#include "GameSource/Network/BrnNetworkModuleIO.h"                              // BrnNetworkModuleIO::PlayerResultsData (FillOutResultsData out param)
#include "GameSource/GameState/BrnGameActions.h"                                // FinishedModeAction
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"            // PlayerManager::GetPlayerByID / GetNextPlayerID / GetNextLocalPlayerID
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"            // NetworkPlayer::RegisterMessageType / UnRegisterMessageType / GetRegisteredSendMessage
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"                 // CgsNetwork::TimeManager
#include <cfloat>   // FLT_MAX

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // CgsDev::Log::gpDebugPrint (nack warning)

namespace BrnNetwork
{
    // The reliable-message type id the per-player send/recv PlayerFinishedRoundMessages register
    // under (X360 RegisterMessageType(player, 12, ...) / UnRegisterMessageType(player, 12) /
    // GetRegisteredSendMessage(player, 12)). Named here for the (Un)Register / lookup calls.
    static const s32 KI_PLAYER_FINISHED_ROUND_MESSAGE_TYPE = 12;

    // "No player" sentinel, mirroring the sibling Network TUs' file-local constant (the X360
    // asserts spell "CgsNetwork::K_INVALID_PLAYER_ID"; NetworkPlayerID == s32, sentinel == -1).
    static const NetworkPlayerID K_INVALID_PLAYER_ID = -1;

    // The "no distance recorded" distance sentinel. ClearStandingsData stores it into every slot's
    // mfDistanceFromFinish and SendPlayerFinishedRoundMessage asserts the value is >= it (X360
    // flt_820037C8, which the decompiler resolves to -1.0).
    static const f32 KF_INVALID_DISTANCE_FROM_FINISH = -1.0f;

    // HandlePlayerFinishedMode asserts the just-stored distance is not the largest float (the
    // "no distance" value the game side reports).
    static const f32 KF_BAD_DISTANCE_SENTINEL = FLT_MAX;

    // ---------------------------------------------------------------------------------
    // StandingsManager  (X360 @ 0x827E29D8)  -- default constructor
    //   The X360 ctor body is exactly the aggregate of the member sub-object constructors: for each
    //   of the 8 StandingsData slots it writes the send/recv PlayerFinishedRoundMessage vtables and
    //   zeroes each message's mFinishTime, then zeroes the slot's own mFinishTime (seconds + frac).
    //   In human C++ that is precisely default member construction, so the body is empty -- the
    //   StandingsData / PlayerFinishedRoundMessage / Time default constructors emit those stores.
    // ---------------------------------------------------------------------------------
    StandingsManager::StandingsManager()
    {
    }

    // ---------------------------------------------------------------------------------
    // ClearStandingsData  (X360 @ 0x82545278)
    //   Reset every slot's recorded result -- finish time 0, distance -1.0, eliminator -1, all
    //   counters/flags 0. Does NOT touch mPlayerID (that is owned by AddPlayer/RemovePlayer).
    // ---------------------------------------------------------------------------------
    void StandingsManager::ClearStandingsData()
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_PLAYERS; ++liPlayerIndex)
        {
            StandingsData& lData = maStandingsData[liPlayerIndex];
            lData.mFinishTime.SetFloatVal(0.0f);
            lData.mfDistanceFromFinish       = -1.0f;
            lData.mbTimedOut                 = false;
            lData.mEliminatorNetworkPlayerID = K_INVALID_PLAYER_ID;
            lData.miEliminations             = 0;
            lData.miReserved0x98             = 0;
            lData.mbResultsReceived          = false;
            lData.mbWonRound                 = false;
        }
    }

    // ---------------------------------------------------------------------------------
    // Construct  (X360 @ 0x825508C8)
    //   Wire up the module / manager / time-manager, construct each slot's send+recv messages,
    //   mark every slot empty (mPlayerID == -1), then reset the recorded results.
    // ---------------------------------------------------------------------------------
    void StandingsManager::Construct(BrnNetworkModule* lpNetworkModule, CgsNetwork::TimeManager* lpTimeManager)
    {
        mpNetworkModule  = lpNetworkModule;
        mpNetworkManager = lpNetworkModule->GetNetworkManager();
        mpTimeManager    = lpTimeManager;

        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_PLAYERS; ++liPlayerIndex)
        {
            StandingsData& lData = maStandingsData[liPlayerIndex];
            lData.mPlayerID = K_INVALID_PLAYER_ID;
            lData.mPlayerFinishedRoundMessageSend.Construct();
            lData.mPlayerFinishedRoundMessageRecv.Construct();
        }

        ClearStandingsData();
    }

    // ---------------------------------------------------------------------------------
    // Destruct  (X360 @ 0x82550930)
    //   ClearStandingsData, then re-mark every slot empty and re-construct its two messages.
    // ---------------------------------------------------------------------------------
    void StandingsManager::Destruct()
    {
        ClearStandingsData();

        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_PLAYERS; ++liPlayerIndex)
        {
            StandingsData& lData = maStandingsData[liPlayerIndex];
            lData.mPlayerID = K_INVALID_PLAYER_ID;
            lData.mPlayerFinishedRoundMessageSend.Construct();
            lData.mPlayerFinishedRoundMessageRecv.Construct();
        }
    }

    // ---------------------------------------------------------------------------------
    // GetStandingsDataEntry  (X360 @ 0x825451E0)
    //   Linear search for the slot whose mPlayerID matches; null when not found.
    // ---------------------------------------------------------------------------------
    StandingsData* StandingsManager::GetStandingsDataEntry(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID,
            "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                CGS_ARTIST_FILE, 264 /* ARTIST 0x8254520C */);


        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            if (maStandingsData[liIndex].mPlayerID == lPlayerID)
            {
                return &maStandingsData[liIndex];
            }
        }
        return 0;
    }

    // ---------------------------------------------------------------------------------
    // AddPlayer  (X360 @ 0x82550980)
    //   Register the per-peer reliable PlayerFinishedRoundMessage send/recv pair (type 12) on the
    //   first empty slot, claim that slot for lPlayerID and zero its finish time.
    // ---------------------------------------------------------------------------------
    void StandingsManager::AddPlayer(NetworkPlayerID lPlayerID)
    {
        // Locals as DWARF BrnNetworkStandingsManager.cpp:229-231 declares them (no PlayerManager local).
        s32 liIndex;
        StandingsData* lpDataEntry = 0;
        CgsNetwork::NetworkPlayer* lpNetworkPlayer;

        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0,
            "mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 165 /* ARTIST 0x825509C0 */);

        lpNetworkPlayer = mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID);

        for (liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            if (maStandingsData[liIndex].mPlayerID == K_INVALID_PLAYER_ID)
            {
                lpDataEntry = &maStandingsData[liIndex];
                break;
            }
        }
        CGS_ASSERT_AT(liIndex < KI_MAX_PLAYERS,
            "liIndex < KI_MAX_PLAYERS",
            CGS_ARTIST_FILE, 178 /* ARTIST 0x82550A30 */);

        if (lpNetworkPlayer != 0)
        {
            lpNetworkPlayer->RegisterMessageType(KI_PLAYER_FINISHED_ROUND_MESSAGE_TYPE,
                                                 static_cast<s32>(sizeof(PlayerFinishedRoundMessage)),   // console 0x40
                                                 &lpDataEntry->mPlayerFinishedRoundMessageSend,
                                                 &lpDataEntry->mPlayerFinishedRoundMessageRecv,
                                                 _RoundFinishedMessageArrivedCallback,
                                                 _RoundFinishedMessageDeliveredCallback,
                                                 this);
        }

        lpDataEntry->mPlayerID = lPlayerID;
        lpDataEntry->mFinishTime.SetFloatVal(0.0f);
    }

    // ---------------------------------------------------------------------------------
    // RemovePlayer  (X360 @ 0x82550A88)
    //   Unregister the peer's PlayerFinishedRoundMessage channel and release its slot.
    // ---------------------------------------------------------------------------------
    void StandingsManager::RemovePlayer(NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0,
            "mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 211 /* ARTIST 0x82550AC4 */);

        CgsNetwork::NetworkPlayer* lpNetworkPlayer = mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer != 0)
        {
            lpNetworkPlayer->UnRegisterMessageType(KI_PLAYER_FINISHED_ROUND_MESSAGE_TYPE);
        }

        StandingsData* lpDataEntry = GetStandingsDataEntry(lPlayerID);
        CGS_ASSERT_AT(lpDataEntry != 0,
            "lpDataEntry",
            CGS_ARTIST_FILE, 222 /* ARTIST 0x82550B18 */);

        lpDataEntry->mPlayerID = K_INVALID_PLAYER_ID;
        lpDataEntry->mFinishTime.SetFloatVal(0.0f);
    }

    // ---------------------------------------------------------------------------------
    // Disconnected  (X360 @ 0x82550B40)
    //   Tear down every still-occupied slot (RemovePlayer), asserting each is released.
    // ---------------------------------------------------------------------------------
    void StandingsManager::Disconnected()
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_PLAYERS; ++liPlayerIndex)
        {
            if (maStandingsData[liPlayerIndex].mPlayerID != K_INVALID_PLAYER_ID)
            {
                RemovePlayer(maStandingsData[liPlayerIndex].mPlayerID);
                CGS_ASSERT_AT(maStandingsData[liPlayerIndex].mPlayerID == K_INVALID_PLAYER_ID,
                    "maStandingsData[liPlayerIndex].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID",
                        CGS_ARTIST_FILE, 246 /* ARTIST 0x82550B8C */);

            }
        }
    }

    // ---------------------------------------------------------------------------------
    // HandlePlayerFinishedMode  (X360 @ 0x82550BB8)
    //   Stamp lPlayerID's slot from the finished-mode action (finish time, distance, eliminator
    //   ARCI -> network id, eliminations, timed-out / won-round), then broadcast it.
    // ---------------------------------------------------------------------------------
    void StandingsManager::HandlePlayerFinishedMode(NetworkPlayerID lPlayerID,
                                                    const BrnGameState::GameStateModuleIO::FinishedModeAction* lpFinishedModeAction)
    {
        CGS_ASSERT_AT(lPlayerID != K_INVALID_PLAYER_ID, "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 294);
        CGS_ASSERT_AT(lpFinishedModeAction != 0, "lpModeResultsAction", CGS_ARTIST_FILE, 295);

        StandingsData* lpStandingsData = GetStandingsDataEntry(lPlayerID);
        CGS_ASSERT_AT(lpStandingsData != 0, "lpStandingsData", CGS_ARTIST_FILE, 298);
        if (lpStandingsData == 0)
        {
            return;
        }

        lpStandingsData->mFinishTime          = lpFinishedModeAction->mFinishTime;
        lpStandingsData->mfDistanceFromFinish = lpFinishedModeAction->mfDistanceFromFinish;
        CGS_ASSERT_STREAM_AT(lpStandingsData->mfDistanceFromFinish != KF_BAD_DISTANCE_SENTINEL,
            "Bad distance in standings #1, dist from finish=" << lpStandingsData->mfDistanceFromFinish, CGS_ARTIST_FILE, 304);

        // Map the eliminator's active-race-car index to a network player id (-1 stays -1).
        if (static_cast<s32>(lpFinishedModeAction->meEliminatorIndex) == -1)
        {
            lpStandingsData->mEliminatorNetworkPlayerID = K_INVALID_PLAYER_ID;
        }
        else
        {
            lpStandingsData->mEliminatorNetworkPlayerID =
                mpNetworkModule->GetNetworkPlayerID(
                    lpFinishedModeAction->meEliminatorIndex);
        }

        lpStandingsData->miEliminations    = lpFinishedModeAction->miEliminations;
        lpStandingsData->mbTimedOut         = lpFinishedModeAction->mbTimedOut;
        lpStandingsData->mbWonRound         = lpFinishedModeAction->mbWonRound;
        lpStandingsData->mbResultsReceived  = true;

        SendPlayerFinishedRoundMessage();
    }

    // ---------------------------------------------------------------------------------
    // SendPlayerFinishedRoundMessage  (X360 @ 0x825452F8)
    //   Broadcast the local player's recorded finish result to every peer's registered
    //   PlayerFinishedRoundMessage send channel. Gated on the time manager having a valid start
    //   frame (the round is actually running).
    // ---------------------------------------------------------------------------------
    void StandingsManager::SendPlayerFinishedRoundMessage()
    {
        // Locals as DWARF BrnNetworkStandingsManager.cpp:540-546 declares them; lu8CurrentRound lives in
        // the loop body's own scope (:579) and both it and the frame are read per iteration (ARTIST
        // 0x825454A8..0x825454FC reloads the time manager and the round for every message).
        u16                            lu16CurrentFrame;
        CgsNetwork::PlayerManager*     lpPlayerManager;
        CgsNetwork::NetworkPlayer*     lpNetPlayer;
        PlayerFinishedRoundMessage*    lpMessage;
        NetworkPlayerID                lPlayerID;
        NetworkPlayerID                lLocalPlayerID;
        StandingsData*                 lpLocalPlayerStandingsData;

        lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CGS_ASSERT_AT(lpPlayerManager != 0, "lpPlayerManager", CGS_ARTIST_FILE, 388);

        // Only relay once the round's start frame has been set (mu16StartFrame != 0xFFFF).
        if (mpTimeManager == 0 || !mpTimeManager->HasStartFrameBeenSetValid())
        {
            return;
        }

        lLocalPlayerID = K_INVALID_PLAYER_ID;
        bool lbHaveLocalPlayer = lpPlayerManager->GetNextLocalPlayerID(&lLocalPlayerID);
        CGS_ASSERT_AT(lbHaveLocalPlayer, "lpPlayerManager->GetNextLocalPlayerID( &lLocalPlayerID )", CGS_ARTIST_FILE, 405);
        CGS_ASSERT_AT(lLocalPlayerID != K_INVALID_PLAYER_ID, "lLocalPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 406);

        lpLocalPlayerStandingsData = GetStandingsDataEntry(lLocalPlayerID);
        CGS_ASSERT_AT(lpLocalPlayerStandingsData != 0, "lpLocalPlayerStandingsData", CGS_ARTIST_FILE, 408);

        CGS_ASSERT_STREAM_AT(lpLocalPlayerStandingsData->mfDistanceFromFinish >= KF_INVALID_DISTANCE_FROM_FINISH,
            "Bad distance reported #1, dist from finish=" << lpLocalPlayerStandingsData->mfDistanceFromFinish, CGS_ARTIST_FILE, 410);

        lPlayerID = K_INVALID_PLAYER_ID;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            lpNetPlayer = lpPlayerManager->GetPlayerByID(lPlayerID);
            if (lpNetPlayer != 0)
            {
                lpMessage = static_cast<PlayerFinishedRoundMessage*>(
                    lpNetPlayer->GetRegisteredSendMessage(KI_PLAYER_FINISHED_ROUND_MESSAGE_TYPE));

                lu16CurrentFrame = mpTimeManager->GetU16FrameCount();
                const u8 lu8CurrentRound = static_cast<u8>(mpNetworkManager->GetRound());

                lpMessage->PrepareForSend(lu16CurrentFrame,
                                          lu8CurrentRound,
                                          lpLocalPlayerStandingsData->mFinishTime,
                                          lpLocalPlayerStandingsData->mfDistanceFromFinish,
                                          lpLocalPlayerStandingsData->mEliminatorNetworkPlayerID,
                                          lpLocalPlayerStandingsData->miEliminations,
                                          lpLocalPlayerStandingsData->mbTimedOut,
                                          lpLocalPlayerStandingsData->mbWonRound);
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // _RoundFinishedMessageArrivedCallback  (X360 @ 0x82545530)
    //   A peer reported its finish result: retrieve the message and -- if it is for the current
    //   round -- record it into that player's slot. A won-round message also flags the sending
    //   network player on the registry.
    // ---------------------------------------------------------------------------------
    void StandingsManager::_RoundFinishedMessageArrivedCallback(CgsNetwork::ReliableMessage* lpMessage,
                                                                NetworkPlayerID lSendingPlayerID,
                                                                void* lpUserData)
    {
        StandingsManager* lpStandingsManager = static_cast<StandingsManager*>(lpUserData);
        CGS_ASSERT_AT(lpStandingsManager != 0,
            "lpStandingsManager",
            CGS_ARTIST_FILE, 463 /* ARTIST 0x8254556C */);

        PlayerFinishedRoundMessage* lpPlayerFinishedRoundMessage =
            static_cast<PlayerFinishedRoundMessage*>(lpMessage);
        CGS_ASSERT_AT(lpPlayerFinishedRoundMessage != 0,
            "lpPlayerFinishedRoundMessage",
            CGS_ARTIST_FILE, 464 /* ARTIST 0x82545590 */);

        CgsNetwork::PlayerManager* lpPlayerManager = lpStandingsManager->mpNetworkManager->GetPlayerManager();
        CGS_ASSERT_AT(lpPlayerManager != 0,
            "lpPlayerManager",
            CGS_ARTIST_FILE, 467 /* ARTIST 0x825455BC */);

        StandingsData* lpStandings = lpStandingsManager->GetStandingsDataEntry(lSendingPlayerID);
        CGS_ASSERT_AT(lpStandings != 0,
            "lpStandings",
            CGS_ARTIST_FILE, 471 /* ARTIST 0x825455F0 */);
        if (lpStandings == 0)
        {
            return;
        }

        {
            // Locals as DWARF BrnNetworkStandingsManager.cpp:629-634 declares them (lbWonRound is the
            // X360's seventh Retrieve out-parameter); Retrieve fills them, ARTIST zeroes only the Time.
            u8              lu8RoundIndex;
            Time            lFinishTime;
            f32             lfDistanceFromFinish;
            NetworkPlayerID lEliminatorNetworkPlayerID;
            bool            lbTimedOut;
            s32             liEliminations;
            bool            lbWonRound;

            lpPlayerFinishedRoundMessage->Retrieve(&lu8RoundIndex, &lFinishTime, &lfDistanceFromFinish,
                                                   &lEliminatorNetworkPlayerID, &liEliminations,
                                                   &lbTimedOut, &lbWonRound);

            // Only accept the result if it is for the round we are currently running.
            if (lu8RoundIndex == lpStandingsManager->mpNetworkManager->GetRound())
            {
                lpStandings->mFinishTime                = lFinishTime;
                lpStandings->mfDistanceFromFinish       = lfDistanceFromFinish;
                lpStandings->mEliminatorNetworkPlayerID = lEliminatorNetworkPlayerID;
                lpStandings->mbTimedOut                 = lbTimedOut;
                lpStandings->miEliminations             = liEliminations;
                lpStandings->mbWonRound                 = lbWonRound;
                lpStandings->mbResultsReceived          = true;

                if (lbWonRound)
                {
                    // The session registry stores BrnNetwork::BrnNetworkPlayer-derived peers; the X360
                    // sets the won-round flag at the derived +0x2232 (this+8754).
                    BrnNetworkPlayer* lpNetPlayer =
                        static_cast<BrnNetworkPlayer*>(lpPlayerManager->GetPlayerByID(lSendingPlayerID));
                    if (lpNetPlayer != 0)
                    {
                        lpNetPlayer->SetEliminated(true);
                    }
                }
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // ArePlayersResultsValid  (X360 @ 0x82545750)
    //   True if the named player's slot exists and has a recorded result. The X360 passes its own
    //   (this, lPlayerID) straight through to GetStandingsDataEntry and returns the slot's
    //   mbResultsReceived byte (+0x9E), or false when no slot matches.
    // ---------------------------------------------------------------------------------
    bool StandingsManager::ArePlayersResultsValid(NetworkPlayerID lPlayerID)
    {
        StandingsData* lpStandingsData = GetStandingsDataEntry(lPlayerID);
        if (lpStandingsData != 0)
        {
            return lpStandingsData->mbResultsReceived;
        }
        return false;
    }

    // ---------------------------------------------------------------------------------
    // FillOutResultsData  (X360 @ 0x82545790)
    //   Populate an external PlayerResultsData record from the named player's recorded StandingsData
    //   result. First clears the record to its empty defaults, asserts the player's results are
    //   valid, then copies finish time / distance / eliminations / timed-out across, maps the
    //   player's network id and the eliminator's network id to active-race-car indices, and stamps
    //   the record valid. The eliminator index stays -1 when there was no eliminator.
    // ---------------------------------------------------------------------------------
    void StandingsManager::FillOutResultsData(BrnNetworkModuleIO::PlayerResultsData* lpResultsData,
                                              NetworkPlayerID lPlayerID)
    {
        CGS_ASSERT_AT(lpResultsData != 0,
            "lpResultsData",
            CGS_ARTIST_FILE, 566 /* ARTIST 0x825457CC */);

        StandingsData* lpStandingsData = GetStandingsDataEntry(lPlayerID);
        CGS_ASSERT_AT(lpStandingsData != 0,
            "lpStandingsData",
            CGS_ARTIST_FILE, 569 /* ARTIST 0x82545800 */);

        // Clear the record to its empty defaults (matches the inlined PlayerResultsData::Clear:
        // distance -1.0, both car indices -1, finish time 0, everything else zeroed/false).
        lpResultsData->mfDistanceToFinish   = KF_INVALID_DISTANCE_FROM_FINISH;
        lpResultsData->meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(-1);
        lpResultsData->meEliminatorIndex    = static_cast<EActiveRaceCarIndex>(-1);
        lpResultsData->mbTimedOut           = false;
        lpResultsData->mFinishTime.SetFloatVal(0.0f);
        lpResultsData->miEliminations       = 0;
        lpResultsData->mbValid              = false;
        lpResultsData->mbEliminated         = false;

        CGS_ASSERT_AT(ArePlayersResultsValid(lPlayerID),
            "ArePlayersResultsValid( lPlayerID )",
            CGS_ARTIST_FILE, 573 /* ARTIST 0x8254587C */);

        lpResultsData->mbValid = true;
        lpResultsData->meActiveRaceCarIndex =
            mpNetworkModule->GetActiveRaceCarIndex(lPlayerID);

        lpResultsData->mFinishTime        = lpStandingsData->mFinishTime;
        lpResultsData->mfDistanceToFinish = lpStandingsData->mfDistanceFromFinish;
        lpResultsData->miEliminations     = lpStandingsData->miEliminations;
        lpResultsData->mbEliminated       = lpStandingsData->mbWonRound;

        if (lpStandingsData->mEliminatorNetworkPlayerID == K_INVALID_PLAYER_ID)
        {
            lpResultsData->meEliminatorIndex = static_cast<EActiveRaceCarIndex>(-1);
        }
        else
        {
            lpResultsData->meEliminatorIndex =
                mpNetworkModule->GetActiveRaceCarIndex(
                    lpStandingsData->mEliminatorNetworkPlayerID);
        }

        lpResultsData->mbTimedOut = lpStandingsData->mbTimedOut;
    }
    // ---------------------------------------------------------------------------------
    // Prepare / Release -- nothing to acquire or free (both fold onto the shared `return true`
    // body).
    // ---------------------------------------------------------------------------------
    bool StandingsManager::Prepare()
    {
        return true;
    }

    bool StandingsManager::Release()
    {
        return true;
    }

    // ---------------------------------------------------------------------------------
    // Update -- the per-frame tick has no work (the console body is the shared empty one).
    // ---------------------------------------------------------------------------------
    void StandingsManager::Update(bool /*lbDiskEjected*/)
    {
    }

    // ---------------------------------------------------------------------------------
    // OnRoundStart -- a new round forgets every recorded result.
    // ---------------------------------------------------------------------------------
    void StandingsManager::OnRoundStart()
    {
        ClearStandingsData();
    }

    // ---------------------------------------------------------------------------------
    // _RoundFinishedMessageDeliveredCallback -- a delivered result needs no bookkeeping; a fake
    // nack is logged.
    // ---------------------------------------------------------------------------------
    void StandingsManager::_RoundFinishedMessageDeliveredCallback(bool /*lbSuccess*/, bool lbFakeNack,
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
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
