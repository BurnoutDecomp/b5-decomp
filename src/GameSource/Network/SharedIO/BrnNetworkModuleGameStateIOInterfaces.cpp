#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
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
            mRoadRulesReceivedQueue.Clear();
            mRoadRulesReceivedQueue.Append(lOther.mRoadRulesReceivedQueue);
            mRoadRulesDownloadedQueue.Clear();
            mRoadRulesDownloadedQueue.Append(lOther.mRoadRulesDownloadedQueue);
            mLocalRoadRulesDownloadedQueue.Clear();
            mLocalRoadRulesDownloadedQueue.Append(lOther.mLocalRoadRulesDownloadedQueue);
            mCompletedChallengesQueue.Clear();
            mCompletedChallengesQueue.Append(lOther.mCompletedChallengesQueue);
            mDirtyTrickEventQueue.Clear();
            mDirtyTrickEventQueue.Append(lOther.mDirtyTrickEventQueue);
            miNetworkFrameSinceStart = lOther.miNetworkFrameSinceStart;
            return *this;
        }

        // No out-of-line console body: every owner (the network module and its post-simulation
        // input buffer) inlines it as the dirty-trick queue's Construct followed by a call to
        // the out-of-line Clear.
        void GameStateToNetworkInterface::Construct()
        {
            mDirtyTrickQueue.Construct();
            Clear();
        }

        // No out-of-line console body: OutputBuffer::Construct inlines it as the five queue
        // Constructs (in this order, not member order) and a zero frame counter.
        void NetworkToGameStateInterface::Construct()
        {
            mDirtyTrickEventQueue.Construct();
            mRoadRulesDownloadedQueue.Construct();
            mLocalRoadRulesDownloadedQueue.Construct();
            mRoadRulesReceivedQueue.Construct();
            mCompletedChallengesQueue.Construct();
            miNetworkFrameSinceStart = 0;
        }

        // Merge another interface onto this one: assert the source, append its dirty-trick
        // queue first, then the other four queues in member order (no length reset, so this
        // interface's own events stay in front), then take its frame counter.
        void NetworkToGameStateInterface::Append(const NetworkToGameStateInterface* lpCopyFrom)
        {
            CGS_ASSERT_AT(lpCopyFrom != 0,
                "lpCopyFrom", __FILE__, 621 /* ARTIST 0x823C94DC */);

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
                                                 __FILE__, 495 /* ARTIST 0x825421BC */);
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
                        __FILE__, 520 /* ARTIST 0x82542254 */);

            }
            if (leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        __FILE__, 521 /* ARTIST 0x82542278 */);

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
                        __FILE__, 588 /* ARTIST 0x825422FC */);

            }
            if (leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        __FILE__, 589 /* ARTIST 0x82542320 */);

            }

            return mabPlayersInFreeburnChallenge[leActiveRaceCarIndex];
        }

        // @ 0x823558A0 -- bind a network-player id to an active-race-car-index in the mapping table.
        // Asserts the ARCI is neither the invalid sentinel nor COUNT (non-gating). Then linearly
        // scans the table: if a row already holds this ARCI, its mNetworkPlayerID is updated in
        // place (and the X360 build streams a debug "Changed entry ..." trace line via
        // CgsDev::Message -- a developer log with no state effect, omitted here). Otherwise the first
        // free row (mNetworkPlayerID == -1, tracked as liFreeEntry) is claimed: its mNetworkPlayerID
        // and meActiveRaceCarIndex are set. The "liFreeEntry >= 0" assert is a non-gating tripwire
        // for a full table.
        void GameStateToNetworkInterface::SetActiveRaceCarIndex(
                NetworkPlayerID lNetworkPlayerID, EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            if (leActiveRaceCarIndex == static_cast<EActiveRaceCarIndex>(-1) ||
                leActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                               leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID ) && "
                           "( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 459);
            }

            s32 liFreeEntry = -1;
            for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
            {
                if (maMapping[li].meActiveRaceCarIndex == leActiveRaceCarIndex)
                {
                    // Row already owns this ARCI: update its player id in place. (The X360 also
                    // emits a CgsDev::Message debug trace line here -- "Changed entry at <NPID> to
                    // NPID <free> and ARCI <arci>" -- a developer-only log with no state effect.)
                    maMapping[li].mNetworkPlayerID = lNetworkPlayerID;
                    return;
                }
                if (maMapping[li].mNetworkPlayerID == -1)
                {
                    liFreeEntry = li;
                }
            }

            CGS_ASSERT_AT(liFreeEntry >= 0, "liFreeEntry >= 0", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 475);
            CGS_ASSERT_AT(liFreeEntry < KI_MAX_ACTIVE_RACE_CARS,
                       "liFreeEntry < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 476);

            maMapping[liFreeEntry].mNetworkPlayerID     = lNetworkPlayerID;
            maMapping[liFreeEntry].meActiveRaceCarIndex = leActiveRaceCarIndex;
        }

        // [challenge-manager mount 2026-09-07] SetPlayerInFreeburnChallenge -- the write twin of
        // GetPlayerInFreeburnChallenge above. X360-INLINED, so it has no address of its own; the
        // whole body is attested inside ChallengeManager::WriteDataToOutput @0x82346918, whose
        // per-player mirror loop reads
        //     0x82346D14  lbzx r30, r22, r31          ; mabPlayerStartedChallenge[i] -- the value
        //     0x82346D18  bl   sub_8231D800           ; OutputBuffer::GetGameStateToNetworkInterface
        //     0x82346D1C  mr   r29, r3
        //     0x82346D20  cmpwi cr6, r31, 0
        //     0x82346D24  bge  -> skip
        //     0x82346D2C  li   r5, 0x23C              ; BrnNetworkModuleGameStateIOInterfaces.h:572
        //     ...        FireAssert "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0"
        //     0x82346D40  cmpwi cr6, r31, 8
        //     0x82346D44  blt  -> skip
        //     0x82346D4C  li   r5, 0x23D              ; ...h:573
        //     ...        FireAssert "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT"
        //     0x82346D60  add  r11, r29, r31
        //     0x82346D6C  stb  r30, 0x20C(r11)        ; mabPlayersInFreeburnChallenge[index]
        // +0x20C == 524 is exactly the member the const getter reads, and the two guards are the
        // same pair in the same branch-around shape (both non-gating tripwires), one source line
        // apart from the getter's -- so the setter is the getter mirrored, store for load.
        void GameStateToNetworkInterface::SetPlayerInFreeburnChallenge(
                EActiveRaceCarIndex leActiveRaceCarIndex, bool lbInChallenge)
        {
            if (leActiveRaceCarIndex < 0)
            {
                CGS_ASSERT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                           "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0");
            }
            if (leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                CGS_ASSERT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT");
            }

            mabPlayersInFreeburnChallenge[leActiveRaceCarIndex] = lbInChallenge;
        }
    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork
