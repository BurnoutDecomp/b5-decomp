#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"   // mNetStreamLogChannelOutput (0x82F335C8)
#define CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The GameStateToNetworkInterface is the
// GameState->Network IO half (network-player <-> active-race-car-index mapping table, per-car
// free-burn-challenge flags, dirty-trick event queue, mode/online/car-select state).
//
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::Clear                        @ 0x82362528
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::Append                       @ 0x823C9360
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::GetActiveRaceCarIndex        @ 0x82542190
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::GetNetworkPlayerID           @ 0x82542228
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::GetPlayerInFreeburnChallenge @ 0x825422D0
//   BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface::SetActiveRaceCarIndex        @ 0x823558A0
//
// The class layout (member byte offsets, queue stride) is in the owning header.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h".

namespace BrnNetwork
{
    namespace BrnNetworkModuleIO
    {
        // Copy assignment (called by BrnNetworkModule::ProcessAfterSimulation). The console body
        // is the implicit member-wise copy: the dirty-trick queue's operator= (length reset, then
        // Append of the other queue's live events), then the mapping table, the eight
        // free-burn-challenge flags, the game mode and the two state bytes, in member order.
        GameStateToNetworkInterface& GameStateToNetworkInterface::operator=(const GameStateToNetworkInterface& lOther)
        {
            mDirtyTrickQueue.Clear();
            mDirtyTrickQueue.Append(lOther.mDirtyTrickQueue);

            for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
            {
                maMapping[li] = lOther.maMapping[li];
            }
            for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
            {
                mabPlayersInFreeburnChallenge[li] = lOther.mabPlayersInFreeburnChallenge[li];
            }
            meCurrentGameMode    = lOther.meCurrentGameMode;
            mbIsInOnlineGameMode = lOther.mbIsInOnlineGameMode;
            mbIsInCarSelect      = lOther.mbIsInCarSelect;
            return *this;
        }

        // Copy assignment (called by BrnNetworkModule::ProcessBeforeSimulation). The console body
        // is the implicit member-wise copy with each queue's operator= inlined as a length reset
        // followed by an Append of the other queue's live events, then the frame counter.
        NetworkToGameStateInterface& NetworkToGameStateInterface::operator=(const NetworkToGameStateInterface& lOther)
        {
            mRoadRulesReceivedQueue        = lOther.mRoadRulesReceivedQueue;
            mRoadRulesDownloadedQueue      = lOther.mRoadRulesDownloadedQueue;
            mLocalRoadRulesDownloadedQueue = lOther.mLocalRoadRulesDownloadedQueue;
            mCompletedChallengesQueue      = lOther.mCompletedChallengesQueue;
            mDirtyTrickEventQueue          = lOther.mDirtyTrickEventQueue;
            miNetworkFrameSinceStart = lOther.miNetworkFrameSinceStart;
            return *this;
        }


        // Merge another interface onto this one: assert the source, append its dirty-trick
        // queue first, then the other four queues in member order (no length reset, so this
        // interface's own events stay in front), then take its frame counter.
        void NetworkToGameStateInterface::Append(const NetworkToGameStateInterface* lpCopyFrom)
        {
            CGS_ASSERT_AT(lpCopyFrom != 0,
                "lpCopyFrom", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 621 /* ARTIST 0x823C94DC */);

            mDirtyTrickEventQueue.Append(lpCopyFrom->mDirtyTrickEventQueue);
            mRoadRulesReceivedQueue.Append(lpCopyFrom->mRoadRulesReceivedQueue);
            mRoadRulesDownloadedQueue.Append(lpCopyFrom->mRoadRulesDownloadedQueue);
            mLocalRoadRulesDownloadedQueue.Append(lpCopyFrom->mLocalRoadRulesDownloadedQueue);
            mCompletedChallengesQueue.Append(lpCopyFrom->mCompletedChallengesQueue);
            miNetworkFrameSinceStart = lpCopyFrom->miNetworkFrameSinceStart;
        }

        // @ 0x82362528 -- reset the interface to empty. Drops every queued dirty-trick event
        // (mDirtyTrickQueue.miLength = 0; the asm writes the queue's +8 length word directly),
        // clears the mode/online/car-select state, and sets every mapping row to "none" (-1/-1)
        // and every free-burn-challenge flag to false. The trailing per-flag loop carries a
        // non-gating tripwire assert (leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT).
        void GameStateToNetworkInterface::Clear()
        {
            // The X360 stores 0 to the queue's miLength word at +8 directly (it does not call the
            // queue's Construct -- the backing pointer/maxlen are left intact). Model as the
            // additive BaseEventQueue<T>::Clear (pure miLength reset).
            mDirtyTrickQueue.Clear();

            mbIsInOnlineGameMode = false;                                          // +536
            mbIsInCarSelect      = false;                                          // +537
            meCurrentGameMode    = BrnGameState::GameStateModuleIO::E_MODE_NONE;   // +532 (-1)

            // DWARF BrnNetworkModuleGameStateIOInterfaces.h:286/:287: `int32_t liMappingIndex` and
            // `EActiveRaceCarIndex leActiveRaceCarIndex`, the latter advanced by BurnoutConstants.h:39's
            // post-increment operator (its range assert).
            for (s32 liMappingIndex = 0; liMappingIndex < KI_MAX_ACTIVE_RACE_CARS; ++liMappingIndex)
            {
                // ARTIST 0x82362558 stores the index (+4) before the player id (+0).
                maMapping[liMappingIndex].meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(-1);
                maMapping[liMappingIndex].mNetworkPlayerID     = -1;
            }

            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                mabPlayersInFreeburnChallenge[leActiveRaceCarIndex] = false;
            }
        }

        // @ 0x823C9360 -- merge another interface's state onto this one. First appends the other
        // queue's live dirty-trick events onto this queue's tail (BaseEventQueue<T>::Append), then
        // overwrites the scalar state (online/car-select/mode), the whole 8-entry mapping table,
        // and the 8 free-burn-challenge flags with the other's values. The per-flag loop carries
        // the same non-gating tripwire assert as Clear.
        void GameStateToNetworkInterface::Append(const GameStateToNetworkInterface* lpOther)
        {
            mDirtyTrickQueue.Append(lpOther->mDirtyTrickQueue);

            mbIsInOnlineGameMode = lpOther->mbIsInOnlineGameMode;                  // +536
            mbIsInCarSelect      = lpOther->mbIsInCarSelect;                       // +537
            meCurrentGameMode    = lpOther->meCurrentGameMode;                     // +532

            // DWARF :316/:317 `liMappingIndex`, `leActiveRaceCarIndex` (BurnoutConstants.h:39 operator++).
            for (s32 liMappingIndex = 0; liMappingIndex < KI_MAX_ACTIVE_RACE_CARS; ++liMappingIndex)   // maMapping[8] (+460)
            {
                maMapping[liMappingIndex] = lpOther->maMapping[liMappingIndex];
            }

            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;                 // flags (+524)
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                mabPlayersInFreeburnChallenge[leActiveRaceCarIndex] = lpOther->mabPlayersInFreeburnChallenge[leActiveRaceCarIndex];
            }
        }

        // @ 0x82542190 -- map a network-player id to its active-race-car-index slot. Asserts the id
        // is not the invalid sentinel (non-gating), then linearly searches the mapping table for the
        // row whose mNetworkPlayerID matches and returns its paired meActiveRaceCarIndex; returns
        // INVALID (-1) when no row matches.
        const EActiveRaceCarIndex GameStateToNetworkInterface::GetActiveRaceCarIndex(
                NetworkPlayerID lNetworkPlayerID) const
        {
            if (lNetworkPlayerID == -1)
            {
                CGS_ASSERT_AT(lNetworkPlayerID != -1,
                           "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                                                 CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 495 /* ARTIST 0x825421BC */);
            }

            for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
            {
                if (maMapping[li].mNetworkPlayerID == lNetworkPlayerID)
                {
                    return maMapping[li].meActiveRaceCarIndex;
                }
            }
            return static_cast<EActiveRaceCarIndex>(-1);
        }

        // @ 0x82542228 -- inverse of GetActiveRaceCarIndex: map an active-race-car-index back to its
        // network-player id. Asserts the index is in [0, COUNT) (both non-gating tripwires), then
        // linearly searches the mapping table for the row whose meActiveRaceCarIndex matches and
        // returns its paired mNetworkPlayerID; returns INVALID (-1) when no row matches.
        const NetworkPlayerID GameStateToNetworkInterface::GetNetworkPlayerID(
                EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            if (leActiveRaceCarIndex < 0)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 520 /* ARTIST 0x82542254 */);

            }
            if (leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 521 /* ARTIST 0x82542278 */);

            }

            for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
            {
                if (maMapping[li].meActiveRaceCarIndex == leActiveRaceCarIndex)
                {
                    return maMapping[li].mNetworkPlayerID;
                }
            }
            return -1;
        }

        // @ 0x825422D0 -- is the car in the given active-race-car slot currently in a free-burn
        // challenge? Asserts the index is in [0, COUNT) (both non-gating tripwires), then returns
        // the indexed mabPlayersInFreeburnChallenge flag.
        const bool GameStateToNetworkInterface::GetPlayerInFreeburnChallenge(
                EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            if (leActiveRaceCarIndex < 0)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 588 /* ARTIST 0x825422FC */);

            }
            if (leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 589 /* ARTIST 0x82542320 */);

            }

            return mabPlayersInFreeburnChallenge[leActiveRaceCarIndex];
        }

        // @ 0x823558A0 -- bind a network-player id to an active-race-car-index in the mapping table.
        // Asserts the ARCI is neither the invalid sentinel nor COUNT (non-gating). Then linearly
        // scans the table: if a row already holds this ARCI, its mNetworkPlayerID is updated in
        // place and the change is logged on the net stream channel (ServerInterfaceDirtySock::
        // mNetStreamLogChannelOutput, ARTIST 0x82F335C8: "Changed entry at " ... " to NPID " ...
        // " and ARCI " ... "\n", 0x82355994..0x82355B00). The log reads the rows through
        // liFreeEntry, not the row that was just updated (r29 in ARTIST: only the free-entry
        // branch writes it). Otherwise the first free row (mNetworkPlayerID == -1, tracked as
        // liFreeEntry) is claimed: its mNetworkPlayerID and meActiveRaceCarIndex are set. The
        // "liFreeEntry >= 0" assert is a non-gating tripwire for a full table. DWARF
        // BrnNetworkModuleGameStateIOInterfaces.h:455 / :456 lists liIndex and liFreeEntry.
        void GameStateToNetworkInterface::SetActiveRaceCarIndex(
                NetworkPlayerID lNetworkPlayerID, EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            s32 liIndex;
            s32 liFreeEntry = -1;

            if (leActiveRaceCarIndex == static_cast<EActiveRaceCarIndex>(-1) ||
                leActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                               leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID ) && "
                           "( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 459);
            }

            for (liIndex = 0; liIndex < KI_MAX_ACTIVE_RACE_CARS; ++liIndex)
            {
                if (maMapping[liIndex].meActiveRaceCarIndex == leActiveRaceCarIndex)
                {
                    maMapping[liIndex].mNetworkPlayerID = lNetworkPlayerID;
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Changed entry at " << liFreeEntry
                        << " to NPID " << maMapping[liFreeEntry].mNetworkPlayerID
                        << " and ARCI " << maMapping[liFreeEntry].meActiveRaceCarIndex << "\n";
                    return;
                }
                if (maMapping[liIndex].mNetworkPlayerID == -1)
                {
                    liFreeEntry = liIndex;
                }
            }

            CGS_ASSERT_AT(liFreeEntry >= 0, "liFreeEntry >= 0", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 475);
            CGS_ASSERT_AT(liFreeEntry < KI_MAX_ACTIVE_RACE_CARS,
                       "liFreeEntry < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 476);

            maMapping[liFreeEntry].mNetworkPlayerID     = lNetworkPlayerID;
            maMapping[liFreeEntry].meActiveRaceCarIndex = leActiveRaceCarIndex;
        }
    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork
