#pragma once

// Traffic network IO event payloads. Reconstructed from the DecFIGS DWARF.
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"
#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                  // EActiveRaceCarIndex
#include "GameShared/GameClasses/Module/CgsEventQueue.h"  // CgsModule::EventQueue<T,N>
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"  // BrnTraffic::KU_MAX_HULLS_IN_PVS
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT

#define CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"
// The same header as BrnTrafficUnity reaches it (0x820BAC88, SetActiveHull's asserts).
#define CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficNetworkInterfaces.h"

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // Network event: activate a new collision hull for an active race car.
    class ActivateHullEvent
    {
    public:
        EActiveRaceCarIndex meActiveRaceCarIndex;
        u16                 muNewActiveHull;
        u32                 muUpdateFrame;
    };

    // DWARF :71 -- the network-side input interface that queues hull-activation requests
    // arriving from a remote peer (BrnNetwork::TrafficManager::_HullSyncMessageArrivedCallback
    // calls ActivateHull). The interface is just the fixed 8-deep ActivateHull event queue plus
    // a "diverged" flag; its `this` IS the embedded queue (mActivateHullQueue at offset 0), so
    // the X360 ActivateHull (0x82558AB8) forwards `this` straight to AddEventSafe.
    struct TrafficNetworkInputInterface
    {
    public:
        typedef CgsModule::EventQueue<ActivateHullEvent, 8> ActivateHullQueue;   // DWARF :60

        // :76, header inline too: ARTIST has no copy; BrnTrafficIO::InputBuffer_PreScene::Construct
        // runs the queue's Construct then `stb 0, 0x6C` (0x82761558..0x82761564).
        void Construct()                                                         // :76
        {
            mActivateHullQueue.Construct();
            mbDiverged = false;
        }
        // Validate the request (race-car index in [0,8), hull < KU_INVALID_HULL), pack an
        // ActivateHullEvent and AddEventSafe it onto the queue (X360 0x82558AB8).
        void ActivateHull(EActiveRaceCarIndex leActiveRaceCarIndex,
                          u32 luNewActiveHull, u32 luUpdateFrame);               // :83
        // :88/:92/:95 -- header inline: DWARF has no .cpp for this interface and ARTIST emits
        // no copy of any of the three (its callers inline the member access).
        const ActivateHullQueue& GetActivateHullQueue() const { return mActivateHullQueue; }
        void SetDiverged(bool lbDiverged) { mbDiverged = lbDiverged; }
        bool HasDiverged() const { return mbDiverged; }

    private:
        ActivateHullQueue mActivateHullQueue;   // :100 (offset 0)
        bool              mbDiverged;           // :103
    };

    // DWARF :117 -- the network-side OUTPUT interface that the local sim fills each frame so the
    // network layer can publish the traffic snapshot to peers. Holds the 8-deep ActivateHull event
    // queue (its `this` IS the embedded queue at offset 0, so ActivateHull forwards `this` straight
    // to AddEvent), the per-active-race-car active-hull table (KU_MAX_HULLS_IN_PVS == 8, seeded to
    // KU_INVALID_HULL in Construct), the cross-peer hash + the frame it was taken on, and the two
    // "valid" tripwire flags plus the hull-sync divergence flag. Member layout & types from the
    // DecFIGS DWARF, grounded against the X360 byte offsets (queue @0, table @0x6C, flags @0x7C/0x7D
    // /0x7E, hash @0x80 as a halfword, hash-frame @0x84 as a word).
    struct TrafficNetworkOutputInterface
    {
    public:
        typedef TrafficNetworkInputInterface::ActivateHullQueue ActivateHullQueue;   // DWARF :48

        void Construct();                                                            // :122
        // Queue a hull-activation event for a local active race car (X360 0x8271D238).
        void ActivateHull(EActiveRaceCarIndex leActiveRaceCarIndex,
                          u32 luNewActiveHull, u32 luUpdateFrame);                    // :129
        void SetDataHash(u32 luUpdateFrame, u16 luHash);                             // :135
        void SetActiveHull(EActiveRaceCarIndex leActiveRaceCarIndex, u16 luHull);    // :141
        void SetDetectedHullSyncDivergence(bool lbDivergence);                       // :146
        // :151/:155 -- header inline (no ARTIST copy: TrafficManager::UpdateHullSync 0x8255EDF0
        // appends the queue at the interface's own address).
        const ActivateHullQueue& GetActivateHullQueue() const { return mActivateHullQueue; }
        bool HasHashBeenSet() const { return mbHashValid; }
        u16  GetDataHash() const;                                                    // :159  (X360 0x82542438)
        u32  GetUpdateFrameForHash() const;                                          // :163  (X360 0x82542490)
        const u16* GetActiveHulls() const;                                           // :167  (X360 0x825424E8)
        bool GetDetectedHullSyncDivergence() const;                                  // :171

        // X360 0x823C8FD8 -- copy-assignment. Clears then Appends the source ActivateHull queue,
        // then field-copies the active-hull table + valid/divergence flags + hash + hash-frame.
        // Callers: BrnNetworkModuleIO / BrnWorldIO output-buffer setters.
        TrafficNetworkOutputInterface& operator=(const TrafficNetworkOutputInterface& lrSource);

    private:
        ActivateHullQueue mActivateHullQueue;                       // :175 (offset 0)
        u16               mau16ActiveHulls[KU_MAX_HULLS_IN_PVS];    // :176 (offset 0x6C)
        bool              mbHashValid;                              // :178 (offset 0x7C)
        bool              mbActiveHullsValid;                       // :179 (offset 0x7D)
        bool              mbHullSyncDivergence;                     // :180 (offset 0x7E)
        u16               muHash;                                   // :181 (offset 0x80)
        u32               muHashUpdateFrame;                        // :182 (offset 0x84)
    };

    // PS3 h:334..:336, :350..:356 and :369: the three setters GenerateNetworkUpdateEvents expands
    // (0x82728AE8..0x82728AF4, 0x827289A0..0x827289F0, 0x82728A34); ARTIST keeps no copy of any of them.
    inline void TrafficNetworkOutputInterface::SetDataHash(u32 luUpdateFrame, u16 luHash)
    {
        muHash            = luHash;
        muHashUpdateFrame = luUpdateFrame;
        mbHashValid       = true;
    }

    inline void TrafficNetworkOutputInterface::SetActiveHull(EActiveRaceCarIndex leActiveRaceCarIndex, u16 luHull)
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
            "leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE, 350);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE, 351);
        mau16ActiveHulls[leActiveRaceCarIndex] = luHull;
        mbActiveHullsValid = true;
    }

    inline void TrafficNetworkOutputInterface::SetDetectedHullSyncDivergence(bool lbDivergence)
    {
        mbHullSyncDivergence = lbDivergence;
    }

    // :407/:421/:434 -- the three asserting getters are defined in this header (their assertions
    // name it, not the .cpp), so ARTIST inlines them into TrafficManager (0x825512E0 and
    // 0x825515F4 read the table at this+0x6C after the mbActiveHullsValid check) and keeps one
    // out-of-line copy of each (0x82542438 / 0x82542490 / 0x825424E8).
    inline u16 TrafficNetworkOutputInterface::GetDataHash() const
    {
        CGS_ASSERT_AT(mbHashValid,
            "mbHashValid", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 407 /* ARTIST 0x82542460 */);
        return muHash;
    }

    inline u32 TrafficNetworkOutputInterface::GetUpdateFrameForHash() const
    {
        CGS_ASSERT_AT(mbHashValid,
            "mbHashValid", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 421 /* ARTIST 0x825424B8 */);
        return muHashUpdateFrame;
    }

    inline const u16* TrafficNetworkOutputInterface::GetActiveHulls() const
    {
        CGS_ASSERT_AT(mbActiveHullsValid,
            "mbActiveHullsValid", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 434 /* ARTIST 0x82542510 */);
        return mau16ActiveHulls;
    }
}
}


namespace BrnTraffic { namespace BrnTrafficIO {
    // DWARF declares ActivateHull at BrnTrafficNetworkInterfaces.h:83 and ARTIST bakes the body's
    // header lines 218/219/220 into its asserts (li r5 at 0x82558AEC/0x82558B10/0x82558B34), so
    // the original defined it inline in the header; the asserts carry that file and those lines.
    inline void TrafficNetworkInputInterface::ActivateHull(
        EActiveRaceCarIndex leActiveRaceCarIndex, u32 luNewActiveHull, u32 luUpdateFrame)
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 218);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 219);
        CGS_ASSERT_AT(luNewActiveHull < BrnTraffic::KU_INVALID_HULL,
                   "luNewActiveHull < BrnTraffic::KU_INVALID_HULL", CGS_ARTIST_BRNTRAFFICNETWORKINTERFACES_H_FILE, 220);

        ActivateHullEvent lEvent;
        lEvent.meActiveRaceCarIndex = leActiveRaceCarIndex;
        lEvent.muNewActiveHull      = static_cast<u16>(luNewActiveHull);
        lEvent.muUpdateFrame        = luUpdateFrame;

        mActivateHullQueue.AddEventSafe(lEvent);
    }
}}


namespace BrnTraffic { namespace BrnTrafficIO {
    // X360 0x8271D238. Validates the request (three non-gating tripwire asserts, verbatim X360
    // strings) then packs an ActivateHullEvent on the stack (s32 race-car index, u16 hull, u32
    // frame) and AddEvent's it onto the embedded queue. Unlike the INPUT interface (AddEventSafe),
    // the output interface appends unconditionally via AddEvent.
    inline void TrafficNetworkOutputInterface::ActivateHull(
        EActiveRaceCarIndex leActiveRaceCarIndex, u32 luNewActiveHull, u32 luUpdateFrame)
    {
        // Header-inline in the original (DWARF decl h:129, body lines 310/311/312 baked at
        // 0x8271D26C/0x8271D290/0x8271D2B4).
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE, 310);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE, 311);
        CGS_ASSERT_AT(luNewActiveHull < KU_MAX_HULLS,
                   "luNewActiveHull < BrnTraffic::KU_MAX_HULLS", CGS_ARTIST_ABS_BRNTRAFFICNETWORKINTERFACES_H_FILE, 312);

        ActivateHullEvent lEvent;
        lEvent.meActiveRaceCarIndex = leActiveRaceCarIndex;
        lEvent.muNewActiveHull      = static_cast<u16>(luNewActiveHull);
        lEvent.muUpdateFrame        = luUpdateFrame;

        mActivateHullQueue.AddEvent(lEvent);
    }
}}
