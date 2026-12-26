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

        // GetPlayerInFreeburnChallenge (@ 0x825422D0) is header-inline: BrnNetworkModuleGameStateIOInterfaces.h.

    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork
