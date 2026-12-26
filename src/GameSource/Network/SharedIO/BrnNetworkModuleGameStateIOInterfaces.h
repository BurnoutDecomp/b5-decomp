// ===================================================================================
// BrnNetwork::BrnNetworkModuleIO::NetworkPlayerMappingData / GameStateToNetworkInterface
//   -- owning header
//   b5-decomp/src/GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h
//
// SHAPE authoritative from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h:58/74),
// gated against the X360 binary (member byte offsets / copy strides). The GameStateToNetworkInterface
// is the GameState->Network IO half: it carries the per-frame dirty-trick event queue, the
// network-player <-> active-race-car-index mapping table, the per-car "in a free-burn challenge"
// flags, and the current game-mode / online / car-select state booleans.
//
// LAYOUT of GameStateToNetworkInterface (X360-AUTHORITATIVE byte offsets; verified by the asm below):
//   +0    DirtyTrickQueue        mDirtyTrickQueue  (EventQueue<DirtyTrickEvent,28>: base 12B
//                                                   {mpEvents,miMaxLength,miLength} + 28*16B inline
//                                                   maEvents == 460B; ends at +0x1CC)
//   +460  NetworkPlayerMappingData maMapping[8]    (8 * 8B == 64B; each {NetworkPlayerID +0,
//                                                   EActiveRaceCarIndex +4}); ends at +0x20C
//   +524  bool                   mabPlayersInFreeburnChallenge[8]   (+0x20C..+0x214)
//   +532  EGameModeType          meCurrentGameMode                  (+0x214; cleared to -1)
//   +536  bool                   mbIsInOnlineGameMode               (+0x218)
//   +537  bool                   mbIsInCarSelect                    (+0x219)
//
// X360 method addresses (all bodied in this TU's .cpp):
//   Clear                       @ 0x82362528
//   Append                      @ 0x823C9360
//   GetActiveRaceCarIndex       @ 0x82542190  (dossier "GetActiveRa")
//   GetNetworkPlayerID          @ 0x82542228
//   GetPlayerInFreeburnChallenge@ 0x825422D0
//   SetActiveRaceCarIndex       @ 0x823558A0
//
// The maMapping table is searched linearly (8 entries == KI_MAX_ACTIVE_RACE_CARS): GetActiveRaceCarIndex
// matches on mNetworkPlayerID and returns the paired meActiveRaceCarIndex; GetNetworkPlayerID matches on
// meActiveRaceCarIndex and returns the paired mNetworkPlayerID; SetActiveRaceCarIndex either updates the
// entry already holding the given ARCI or claims the first free (mNetworkPlayerID == -1) slot.
#pragma once

#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                            // ::EActiveRaceCarIndex enumerators (E_ACTIVE_RACE_CAR_INDEX_COUNT == 8) -- the count the asserts spell
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"         // BrnNetwork::NetworkPlayerID, EActiveRaceCarIndex, DirtyTrickEvent
#include "GameShared/GameClasses/Module/CgsEventQueue.h"            // CgsModule::EventQueue<T,N>
#include "GameSource/GameState/BrnGameStateSharedIO.h"              // BrnGameState::GameStateModuleIO::EGameModeType
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CGS_ASSERT_AT
#ifndef CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE
#define CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"
#endif

namespace BrnNetwork
{
    namespace BrnNetworkModuleIO
    {
        // Max simultaneously-tracked active race cars (the player + rivals). The X360 asserts
        // spell this BrnWorld::KI_MAX_ACTIVE_RACE_CARS (== 8) and the BurnoutConstants
        // E_ACTIVE_RACE_CAR_INDEX_COUNT is the same value; no single committed shared home exists,
        // so it is modelled locally (matching the BrnGameActions / BrnGameModeParams TUs).
        static const s32 KI_MAX_ACTIVE_RACE_CARS = 8;

        // ===================================================================
        // NetworkPlayerMappingData (DWARF BrnNetworkModuleGameStateIOInterfaces.h:58)
        //   One row of the network-player <-> active-race-car-index mapping table (8B).
        // ===================================================================
        struct NetworkPlayerMappingData
        {
            NetworkPlayerID     mNetworkPlayerID;     // +0
            EActiveRaceCarIndex meActiveRaceCarIndex; // +4
        };

        // ===================================================================
        // GameStateToNetworkInterface (DWARF BrnNetworkModuleGameStateIOInterfaces.h:74)
        // ===================================================================
        struct GameStateToNetworkInterface
        {
            // BrnNetworkSharedIO.h:509 -- the per-frame queue of dirty-trick (payback) events.
            typedef CgsModule::EventQueue<DirtyTrickEvent, 28> DirtyTrickQueue;

            // ---- bodied in this TU's .cpp ----
            // Copy assignment. The console emits it as the implicit member-wise copy, with the
            // queue's own operator= (length reset, then Append) inlined; the committed
            // CgsModule::EventQueue has no copy-assignment yet (an implicit one would copy the
            // source's mpEvents pointer), so it is spelled out here.
            GameStateToNetworkInterface& operator=(const GameStateToNetworkInterface& lOther);
            void                Clear();                                            // @ 0x82362528
            void                Append(const GameStateToNetworkInterface* lpOther); // @ 0x823C9360
            const EActiveRaceCarIndex GetActiveRaceCarIndex(NetworkPlayerID lNetworkPlayerID) const; // @ 0x82542190
            const NetworkPlayerID     GetNetworkPlayerID(EActiveRaceCarIndex leActiveRaceCarIndex) const; // @ 0x82542228
            // @ 0x825422D0. Header-inline (DWARF h:155): the asserts name this header's lines 588 / 589 and
            // ARTIST expands the body at LiveRevengeManager::ProcessTakedownQueue 0x82568E20..0x82568E60
            // (keeping a standalone copy for the callers it does not expand).
            const bool          GetPlayerInFreeburnChallenge(EActiveRaceCarIndex leActiveRaceCarIndex) const
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 588 /* ARTIST 0x825422FC */);
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 589 /* ARTIST 0x82542320 */);

                return mabPlayersInFreeburnChallenge[leActiveRaceCarIndex];
            }
            void                SetActiveRaceCarIndex(NetworkPlayerID lNetworkPlayerID,
                                                      EActiveRaceCarIndex leActiveRaceCarIndex);   // @ 0x823558A0

            // Header-inline (DWARF h:79; the CU dumps hold only an empty stub and no call list for
            // it): ARTIST has no out-of-line copy and every owner inlines it as the dirty-trick
            // queue's Construct followed by a call to the out-of-line Clear (0x82362528), e.g.
            // BrnNetworkModule::Construct 0x825929F4..0x82592A00.
            void                Construct()
            {
                mDirtyTrickQueue.Construct();
                Clear();
            }

            // Header-inline on the console: the queue is the first member, so ModeManager::PreWorldUpdate
            // and PaybackManager::Update pass the interface pointer itself as the queue.
            DirtyTrickQueue*        GetDirtyTrickQueue()       { return &mDirtyTrickQueue; }
            const DirtyTrickQueue*  GetDirtyTrickQueue() const { return &mDirtyTrickQueue; }

            // Header-inline on the console: BrnNetworkModule::ProcessAfterSimulation reads the byte
            // at +0x218 directly.
            bool                GetIsInOnlineGameMode() const { return mbIsInOnlineGameMode; }

            // Header-inline on the console: the network managers read the word at +0x214 straight
            // off the pointer BrnNetworkModule::GetGameStateToNetworkInterface returns.
            const BrnGameState::GameStateModuleIO::EGameModeType GetCurrentGameMode() const { return meCurrentGameMode; }

            // ---- declared-only API (bodies are separate TUs) ----
            void                AddDirtyTrickEvent(EActiveRaceCarIndex leAggressor, EActiveRaceCarIndex leVictim,
                                                   u8 luType, u8 luStatus);
            // ARTIST PreWorldUpdate 823A5D98; the original header-inline store.
            void                SetIsInOnlineGameMode(bool lbIsOnline) { mbIsInOnlineGameMode = lbIsOnline; }
            // Header-inline on the console: the update-message sender reads the byte at +0x219.
            bool                GetIsInCarSelect() const { return mbIsInCarSelect; }
            // ARTIST PreWorldUpdate 823A5DE0/823A5DF0.
            void                SetIsCarSelect(bool lbIsInCarSelect) { mbIsInCarSelect = lbIsInCarSelect; }
            void                SetCurrentGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameMode) { meCurrentGameMode = leGameMode; }
            void                SetPlayerInFreeburnChallenge(EActiveRaceCarIndex leActiveRaceCarIndex, bool lbInChallenge)
            {
                CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 572 /* ARTIST 0x82346D2C */);
                CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                        CGS_ARTIST_BRNNETWORKMODULEGAMESTATEIOINTERFACES_H_FILE, 573 /* ARTIST 0x82346D4C */);

                mabPlayersInFreeburnChallenge[leActiveRaceCarIndex] = lbInChallenge;
            }

        private:
            DirtyTrickQueue          mDirtyTrickQueue;                               // +0    (460B)
            NetworkPlayerMappingData maMapping[KI_MAX_ACTIVE_RACE_CARS];             // +460  (64B)
            bool                     mabPlayersInFreeburnChallenge[KI_MAX_ACTIVE_RACE_CARS]; // +524 (8B)
            BrnGameState::GameStateModuleIO::EGameModeType meCurrentGameMode;        // +532
            bool                     mbIsInOnlineGameMode;                           // +536
            bool                     mbIsInCarSelect;                                // +537
        };

        // ===================================================================
        // NetworkToGameStateInterface (DWARF BrnNetworkModuleGameStateIOInterfaces.h:177)
        // ===================================================================
        // The Network->GameState IO half: five fixed-capacity event queues and the network
        // frame counter. Console span 0x2438 (9272) bytes; it sits at OutputBuffer +163104, at
        // BrnNetworkModule +818608 (the module's own copy, ending at +827880) and at
        // GameStateModuleIO::PreWorldInputBuffer +0x7B0. The PreWorld region +0x7B0..+0x2CC8 is
        // 0x2518 bytes because it also holds the 0xE0-byte ControllerToGameStateInterface that
        // follows this object at +0x2BE8.
        //
        // Console layout (OutputBuffer::Construct runs each queue's Construct at these offsets;
        // Append and the copy-assignment walk the same five):
        //   +0x0000  RoadRulesReceivedQueue        EventQueue<RoadRulesRecvData,14>       (16B header + 14 x 264)
        //   +0x0E80  RoadRulesDownloadedQueue      EventQueue<RoadRulesDownloadEvent,40>  (16B header + 40 x 56)
        //   +0x1750  LocalRoadRulesDownloadedQueue EventQueue<RoadRulesMessageData,40>    (16B header + 40 x 24)
        //   +0x1B20  CompletedFburnChallengesQueue EventQueue<CompletedFburnChallengesData,7> (16B header + 7 x 264)
        //   +0x2268  DirtyTrickQueue               EventQueue<DirtyTrickEvent,28>         (12B header + 28 x 16)
        //   +0x2434  s32 miNetworkFrameSinceStart
        // Each queue header holds a pointer, so every member after the first sits later on the
        // host; reach them by name only.
        struct NetworkToGameStateInterface
        {
            typedef CgsModule::EventQueue<RoadRulesRecvData, 14> RoadRulesReceivedQueue;
            typedef CgsModule::EventQueue<BrnGameState::GameStateModuleIO::CompletedFburnChallengesData, 7>
                                                                  CompletedFburnChallengesQueue;
            typedef GameStateToNetworkInterface::DirtyTrickQueue DirtyTrickQueue;

            // DWARF h:182, header inline: ARTIST has no out-of-line body; every caller (OutputBuffer::Construct,
            // BrnNetworkModule::ProcessAfterSimulation 0x8259A8A8) shows the five queue Constructs (in this
            // order, not member order) and a zero store to miNetworkFrameSinceStart.
            void Construct()
            {
                mDirtyTrickEventQueue.Construct();
                mRoadRulesDownloadedQueue.Construct();
                mLocalRoadRulesDownloadedQueue.Construct();
                mRoadRulesReceivedQueue.Construct();
                mCompletedChallengesQueue.Construct();
                miNetworkFrameSinceStart = 0;
            }

            // Out-of-line on the console. Asserts lpCopyFrom, Appends each of the other interface's five
            // queues onto this one's (dirty-trick queue first), then copies the frame counter.
            // Called by BrnGameModule::BridgeNetworkToGameState into PreWorldInputBuffer +0x7B0.
            // Body in this TU's .cpp.
            void Append(const NetworkToGameStateInterface* lpCopyFrom);

            // Out-of-line on the console (called by BrnNetworkModule::ProcessBeforeSimulation). The
            // implicit member-wise copy with each queue's operator= (length reset, then Append)
            // inlined; spelled out because the committed CgsModule::EventQueue has no
            // copy-assignment yet. Body in this TU's .cpp.
            NetworkToGameStateInterface& operator=(const NetworkToGameStateInterface& lOther);

            // Header-inline (DWARF BrnNetworkModuleGameStateIOInterfaces.h:195 declares it in the class,
            // the body :644 holds the one local `DirtyTrickEvent lEvent`): ARTIST keeps no out-of-line copy
            // and NetworkDirtyTrickManager::ReceiveDirtyTrickMessage 0x8255BAC8 carries its body inline, the
            // event built on the stack (0x8255BB90..0x8255BBA8) and posted with the queue's AddEvent.
            void AddDirtyTrickEvent(EActiveRaceCarIndex leAggressorActiveRaceCarIndex,
                                    EActiveRaceCarIndex leVictimActiveCarIndex,
                                    u8 lu8DirtyTrickType, u8 lu8DirtyTrickStatus)
            {
                DirtyTrickEvent lEvent;
                lEvent.meAggressorActiveRaceCarIndex = leAggressorActiveRaceCarIndex;
                lEvent.meVictimActiveRaceCarIndex    = leVictimActiveCarIndex;
                lEvent.meDirtyTrickType              = static_cast<EPaybackType>(lu8DirtyTrickType);
                lEvent.meDirtyTrickStatus            = static_cast<EDirtyTrickStatus>(lu8DirtyTrickStatus);
                mDirtyTrickEventQueue.AddEvent(lEvent);
            }

            // The queue accessors are header-inline on the console (no out-of-line bodies; the
            // consumers read the queue at its offset directly).
            RoadRulesReceivedQueue*              GetRoadRulesReceivedQueue()              { return &mRoadRulesReceivedQueue; }
            const RoadRulesReceivedQueue*        GetRoadRulesReceivedQueue() const        { return &mRoadRulesReceivedQueue; }
            RoadRulesDownloadedQueue*            GetRoadRulesDownloadedQueue()            { return &mRoadRulesDownloadedQueue; }
            const RoadRulesDownloadedQueue*      GetRoadRulesDownloadedQueue() const      { return &mRoadRulesDownloadedQueue; }
            LocalRoadRulesDownloadedQueue*       GetLocalRoadRulesDownloadedQueue()       { return &mLocalRoadRulesDownloadedQueue; }
            const LocalRoadRulesDownloadedQueue* GetLocalRoadRulesDownloadedQueue() const { return &mLocalRoadRulesDownloadedQueue; }
            DirtyTrickQueue*                     GetDirtyTrickQueue()                     { return &mDirtyTrickEventQueue; }
            const DirtyTrickQueue*               GetDirtyTrickQueue() const               { return &mDirtyTrickEventQueue; }
            CompletedFburnChallengesQueue*       GetCompletedChallengesQueue()            { return &mCompletedChallengesQueue; }
            const CompletedFburnChallengesQueue* GetCompletedChallengesQueue() const      { return &mCompletedChallengesQueue; }

            void SetFramesSinceStart(s32 liFramesSinceStart)
            {
                miNetworkFrameSinceStart = liFramesSinceStart;
            }

            s32 GetFramesSinceStart()
            {
                return miNetworkFrameSinceStart;
            }

            const s32 GetFramesSinceStart() const
            {
                return miNetworkFrameSinceStart;
            }

        private:
            RoadRulesReceivedQueue        mRoadRulesReceivedQueue;          // console +0x0000
            RoadRulesDownloadedQueue      mRoadRulesDownloadedQueue;        // console +0x0E80
            LocalRoadRulesDownloadedQueue mLocalRoadRulesDownloadedQueue;   // console +0x1750
            CompletedFburnChallengesQueue mCompletedChallengesQueue;        // console +0x1B20
            DirtyTrickQueue               mDirtyTrickEventQueue;            // console +0x2268
            s32                           miNetworkFrameSinceStart;         // console +0x2434
        };
    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork


namespace BrnNetwork { namespace BrnNetworkModuleIO {
        // Merge another interface onto this one: assert the source, append its dirty-trick
        // queue first, then the other four queues in member order (no length reset, so this
        // interface's own events stay in front), then take its frame counter.
        inline void NetworkToGameStateInterface::Append(const NetworkToGameStateInterface* lpCopyFrom)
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

        // @ 0x82542190 -- map a network-player id to its active-race-car-index slot. Asserts the id
        // is not the invalid sentinel (non-gating), then linearly searches the mapping table for the
        // row whose mNetworkPlayerID matches and returns its paired meActiveRaceCarIndex; returns
        // INVALID (-1) when no row matches.
        inline const EActiveRaceCarIndex GameStateToNetworkInterface::GetActiveRaceCarIndex(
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
        inline const NetworkPlayerID GameStateToNetworkInterface::GetNetworkPlayerID(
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
}}


namespace BrnNetwork { namespace BrnNetworkModuleIO {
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
        inline void GameStateToNetworkInterface::SetActiveRaceCarIndex(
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
}}
