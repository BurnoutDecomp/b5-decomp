// ===================================================================================
// BrnNetwork::BrnNetworkModuleIO::StatsInputInterface / StatsOutputInterface -- owning header
//   b5-decomp/src/GameSource/Network/SharedIO/BrnNetworkModuleStatsIOInterface.h
//
// The stats request/response interfaces the network module exchanges with the game:
//   StatsInputInterface  -- PostSimulationInputBuffer console +72952, 332 bytes
//                           (EventQueue<StatsRequestEvent,16>: 12-byte header + 16 x 20).
//   StatsOutputInterface -- OutputBuffer console +172452, 2124 bytes
//                           (EventQueue<NetworkPlayerStats,16>: 12-byte header + 16 x 132).
// The buffers' Construct runs each queue's Construct and zeroes its length word (+8).
//
// The console has no out-of-line body for any of these methods (header inlines folded into
// the buffer Construct and the NetworkPlayerStatsManager paths). Declared with the reference
// shapes (DWARF BrnNetworkModuleStatsIOInterface.h:53 / :84: each interface holds its queue by
// value, mStatsEventQueue at :71 / :102). The buffers' Construct runs each interface's Construct
// then its Clear: both pairs are header inlines below.
// ===================================================================================
#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsEventQueue.h"         // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT (AppendStatsEvent)
#include "GameSource/Network/Managers/BrnNetworkPlayerStats.h"   // BrnNetwork::NetworkPlayerStats (132 bytes)
#include "GameSource/Network/Managers/BrnStatsRequestEvent.h"    // BrnNetwork::StatsRequestEvent (20 bytes)

namespace BrnNetwork
{
    namespace BrnNetworkModuleIO
    {
        const s32 KI_STATS_EVENT_QUEUE_SIZE   = 16;
        const s32 KI_STATS_OUTPUT_BUFFER_SIZE = 16;



        struct StatsInputInterface
        {
            typedef CgsModule::EventQueue<StatsRequestEvent, KI_STATS_EVENT_QUEUE_SIZE> StatsInputQueue;

            void AppendStatsEvent(StatsRequestEvent* lpEvent);
            // Header inline (DWARF h:61; ARTIST NetworkPlayerStatsManager::ProcessAfterSimulation
            // 0x8255F630..34 uses the interface address as the queue): the read twin of
            // StatsOutputInterface::GetStatsOutputQueue.
            const StatsInputQueue* GetStatsInputQueue() const { return &mStatsEventQueue; }
            // Header inlines (DWARF h:64 / h:67): PostSimulationInputBuffer::Construct 0x82593318 calls
            // the queue's Construct (0x82592438), then stores 0 to its length word (+8) through the same address.
            void Construct() { mStatsEventQueue.Construct(); Clear(); }
            void Clear()     { mStatsEventQueue.Clear(); }

        private:
            // DWARF h:71. EventQueue<StatsRequestEvent,16>: console 332 bytes (12-byte header + 16 x 20),
            // 4-byte aligned: PostSimulationInputBuffer::mNetworkEventQueue sits at +73284, where
            // ARTIST's GetNetworkEventQueue reads (0x8254EE0C, 0x11E44).
            StatsInputQueue mStatsEventQueue;
        };

        struct StatsOutputInterface
        {
            typedef CgsModule::EventQueue<NetworkPlayerStats, KI_STATS_OUTPUT_BUFFER_SIZE> StatsOutputQueue;

            // Inlined by the stats manager's posting paths: a bounds-gated append whose failure
            // trips the assert.
            void AppendStatsEvent(NetworkPlayerStats* lpStats)
            {
                // ARTIST's location (CopyResultsToOutputBuffer 0x8255A1D0).
                CGS_ASSERT_AT(mStatsEventQueue.AddEventSafe(*lpStats), "mStatsEventQueue.AddEventSafe(*lpStats)",
                              "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleStatsIOInterface.h", 125);
            }
            const StatsOutputQueue* GetStatsOutputQueue() const { return &mStatsEventQueue; }
            // Header inlines: OutputBuffer::Construct emits the queue's Construct, then its
            // length reset through the same address (0x82593550..0x82593558).
            void Construct() { mStatsEventQueue.Construct(); Clear(); }
            void Clear()     { mStatsEventQueue.Clear(); }

        private:
            StatsOutputQueue mStatsEventQueue;   // console +0
        };
    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork
