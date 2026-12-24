#pragma once

// Crash-module network IO event payloads. Reconstructed from the DecFIGS DWARF.
#include "BrnCommonTypes.h"                                  // Matrix44Affine
#include "GameShared/GameClasses/Module/CgsEventQueue.h"     // CgsModule::EventQueue<T, N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (GetCrashingTrafficUpdateQueue's tripwire)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h" // BrnTraffic::KU_MAX_TOTAL_TRAFFIC
#include "rw/math/vpu/matrix44affine_operation.h"   // rw::math::vpu::IsValid(Matrix44Affine)

#define CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE "..\\..\\..\\GameSource\\World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"
#define CGS_ARTIST_FILE_BRNCRASHMODULENETWORKIOINTERFACES_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\crashmodule\\SharedIO/BrnCrashModuleNetworkIOInterfaces.h"

namespace BrnWorld
{
// Max simultaneously active race cars in a network game; the per-car indexing bound
// for the crash network input interface (the X360 asserts spell
// "liRaceCarId < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", == 8 on this build). Modelled as a
// file-visible constant rather than pulling in a shared BrnWorld header for a single
// bound (BrnBaseOnlineModeScoring / BrnGameModeParams precedent).
const s32 KI_MAX_ACTIVE_RACE_CARS = 8;

namespace CrashIO
{
    // Per-player / total crashing-traffic update caps (DecFIGS DWARF
    // BrnCrashModuleNetworkIOInterfaces.h:36/:37). The per-player cap is the
    // EventQueue capacity used by NetworkInputInterface / NetworkOutputInterface.
    const s32 KI_MAX_NETWORK_TRAFFIC_UPDATES_PER_PLAYER = 24;
    const s32 KI_MAX_NETWORK_TRAFFIC_UPDATES            = 192;

    // Network event: a crashing traffic vehicle's updated transform.
    class CGS_ALIGN(16) CrashingTrafficUpdateEvent
    {
    public:
        u16            muVehicleId;
        Matrix44Affine mTransform;
    };

    // Per-player network input view of crashing traffic. Holds an active-race-car bitset
    // and one fixed-capacity (24) crashing-traffic update queue per race car. Layout and
    // member names from the DecFIGS DWARF (BrnCrashModuleNetworkIOInterfaces.h:72-110);
    // the queue array follows the (alignas-16) bitset with 16-byte alignment, giving the
    // 0x790-byte queue stride and 0x3C90-byte struct size the X360 asm attests.
    struct NetworkInputInterface
    {
        typedef CgsContainers::BitArray<8u>                                  ActiveRaceCarBitArray;
        typedef CgsModule::EventQueue<CrashingTrafficUpdateEvent,
                                      KI_MAX_NETWORK_TRAFFIC_UPDATES_PER_PLAYER> CrashingTrafficUpdateQueue;

        // Reset the bitset and (re)construct every per-car queue against its inline storage.
        void Construct();

        // No out-of-line console copy: BrnNetwork::BrnNetworkModule::ProcessAfterSimulation
        // inlines it as the bitset reset plus a length reset on each of the eight queues.
        void Clear()
        {
            mActiveRaceCars.UnSetAll();
            for (s32 liRaceCar = 0; liRaceCar < KI_MAX_ACTIVE_RACE_CARS; ++liRaceCar)
            {
                maCrashingTrafficUpdateQueues[liRaceCar].Clear();
            }
        }

        // Mark a race car as having a pending network update (sets its bit).
        void MarkRaceCarForUpdate(s32 liRaceCarId);

        // Queue a crashing traffic vehicle's transform under the race car that owns it; that car
        // must have been marked for update first. Called by TrafficManager::ReceiveCrashingTrafficMessages.
        void AddTrafficUpdate(u32 luVehicleIndex, u32 luOwnerRaceCarIndex, const Matrix44Affine& lTransform);

        // True when the race car's bit is set.
        bool IsRaceCarMarkedForUpdate(s32 liRaceCarId) const;

        // ADDITIVE (crash parity FX-NETCRASH 2026-09-24): DWARF BrnCrashModuleNetworkIOInterfaces.h:105
        // `const CrashingTrafficUpdateQueue* GetCrashingTrafficUpdateQueue(int32_t) const`. No
        // out-of-line X360 symbol: its one caller, CrashModule::HandleNetworkCrashingTraffic, inlines
        // it at 0x827CBA18..0x827CBA58 --
        //   bl IsRaceCarMarkedForUpdate ; beq -> assert "Attempting to access network traffic queue
        //   for non-updated race car" (this header, line 0x108 == 264, a non-gating tripwire)
        //   mulli r11, liRaceCarId, 0x790 ; add ; addi 0x10   == &maCrashingTrafficUpdateQueues[i]
        // (0x10 == the bitset padded to the queues' 16-byte alignment, 0x790 == one queue).
        const CrashingTrafficUpdateQueue* GetCrashingTrafficUpdateQueue(s32 liRaceCarId) const
        {
            CGS_ASSERT_AT(IsRaceCarMarkedForUpdate(liRaceCarId),
                       "Attempting to access network traffic queue for non-updated race car", CGS_ARTIST_FILE_BRNCRASHMODULENETWORKIOINTERFACES_H, 264);   // :264
            return &maCrashingTrafficUpdateQueues[liRaceCarId];
        }

        // Per-instance copy: copy the active-car bitset, then merge each source queue's
        // live events onto the matching (freshly cleared) destination queue (X360 operator=).
        NetworkInputInterface& operator=(const NetworkInputInterface& lOther);

    private:
        ActiveRaceCarBitArray      mActiveRaceCars;
        CrashingTrafficUpdateQueue maCrashingTrafficUpdateQueues[KI_MAX_ACTIVE_RACE_CARS];
    };

    // Network OUTPUT view of locally-owned crashing traffic. A single fixed-capacity (24)
    // crashing-traffic update queue (the same EventQueue<CrashingTrafficUpdateEvent, 24>
    // type the input interface uses per car). Layout and member names from the DecFIGS DWARF
    // (BrnCrashModuleNetworkIOInterfaces.h:125-150): the lone queue lives at offset 0, so the
    // X360 AddOwnedTrafficUpdate passes `this` straight to the queue's AddEvent.
    struct NetworkOutputInterface
    {
        typedef CgsModule::EventQueue<CrashingTrafficUpdateEvent,
                                      KI_MAX_NETWORK_TRAFFIC_UPDATES_PER_PLAYER> CrashingTrafficUpdateQueue;

        // (Re)construct the queue against its inline storage. DWARF h:130 / h:134 / h:146: header-inline
        // (ARTIST has no standalone copy of Construct, Clear or the getter; its callers inline them).
        // Construct ends in the length reset: all three callers store it through the interface address
        // they passed to the queue (0x825929A8, 0x825933C0, 0x827CA2BC).
        void Construct()
        {
            mCrashingTrafficUpdateQueue.Construct();
            Clear();   // ARTIST 0x827CA2BC / 0x827CEEB8
        }

        // Drop all queued updates (queue length reset).
        void Clear()
        {
            mCrashingTrafficUpdateQueue.Clear();
        }

        // Build a CrashingTrafficUpdateEvent{ (u16)luVehicleIndex, lTransform } and append it
        // to the queue. The X360 body asserts the vehicle index is in range and that the
        // transform is valid (both non-gating tripwires), then forwards to the queue's AddEvent.
        void AddOwnedTrafficUpdate(u32 luVehicleIndex, Matrix44Affine::InParam lTransform);

        // Read-only access to the queued updates.
        const CrashingTrafficUpdateQueue* GetCrashingTrafficUpdateQueue() const
        {
            return &mCrashingTrafficUpdateQueue;
        }

        // ADDITIVE GROW (X360-attested, FIGS merge-window delta -- not in the PS3 DWARF
        // method list): replace-merge the source interface's pending updates into this
        // one. The X360 build inlines this whole body into the world buffer's
        // SetCrashNetworkOutputInterface @ 0x827AD310: it resets the queue length
        // (`stw 0, +8` == BaseEventQueue::Clear) then calls the out-of-line
        // EventQueue<CrashingTrafficUpdateEvent,24>::Append on the source queue. The
        // clear must live here (not in the caller): the queue member is private with
        // only a const getter, so a member mutator is the only way to produce the
        // observed store. Mirrors the sibling BrnDirectorVehicleInputInterface::Append.
        void Append(const NetworkOutputInterface* lpSource)
        {
            mCrashingTrafficUpdateQueue.Clear();
            mCrashingTrafficUpdateQueue.Append(lpSource->mCrashingTrafficUpdateQueue);
        }

    private:
        CrashingTrafficUpdateQueue mCrashingTrafficUpdateQueue;
    };

    // :204/:223/:247 -- the three NetworkInputInterface members with out-of-line console copies
    // (0x8254E6F8 / 0x82558738 / 0x8254E838) are defined in this header (their assertions name it), so the
    // network unity that calls them sees the bodies.
    // Mark a race car as having a pending network update by setting its bit. The X360 body
    // guards the index (>= 0, < KI_MAX_ACTIVE_RACE_CARS, and the BitArray internal bound) with
    // non-gating asserts, then ORs 1 << (liRaceCarId & 63) into the single 64-bit field.
    inline void NetworkInputInterface::MarkRaceCarForUpdate(s32 liRaceCarId)
    {
        CGS_ASSERT_AT(liRaceCarId >= 0, "liRaceCarId >= 0", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 204);
        CGS_ASSERT_AT(liRaceCarId < KI_MAX_ACTIVE_RACE_CARS, "liRaceCarId < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 205);

        mActiveRaceCars.SetBit(static_cast<u32>(liRaceCarId));
    }

    // Queue a crashing traffic vehicle's update under its owning race car. The vehicle index, the
    // owner index and the transform are asserted (non-gating), as is the owner having been marked
    // for update this frame; the event {u16 vehicle id, transform} then goes onto that car's queue.
    inline void NetworkInputInterface::AddTrafficUpdate(u32 luVehicleIndex, u32 luOwnerRaceCarIndex, const Matrix44Affine& lTransform)
    {
        CGS_ASSERT_AT(luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC,
                   "luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 223);
        CGS_ASSERT_AT(luOwnerRaceCarIndex < static_cast<u32>(KI_MAX_ACTIVE_RACE_CARS),
                   "luOwnerRaceCarIndex < (uint32_t) BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 224);

        CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "rw::math::IsValid( lTransform )", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 225);

        CGS_ASSERT_AT(mActiveRaceCars.IsBitSet(luOwnerRaceCarIndex),
                   "You must mark a race car for update before adding vehicles owned by them", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 227);

        CrashingTrafficUpdateEvent lEvent;
        lEvent.muVehicleId = static_cast<u16>(luVehicleIndex);
        lEvent.mTransform  = lTransform;

        maCrashingTrafficUpdateQueues[luOwnerRaceCarIndex].AddEvent(lEvent);
    }

    // Whether the race car has been marked for update (its bit is set). Asserts the index range
    // (non-gating) first.
    inline bool NetworkInputInterface::IsRaceCarMarkedForUpdate(s32 liRaceCarId) const
    {
        CGS_ASSERT_AT(liRaceCarId >= 0, "liRaceCarId >= 0", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 247);
        CGS_ASSERT_AT(liRaceCarId < KI_MAX_ACTIVE_RACE_CARS, "liRaceCarId < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 248);

        return mActiveRaceCars.IsBitSet(static_cast<u32>(liRaceCarId));
    }
}
}

#undef CGS_ARTIST_FILE_BRNCRASHMODULENETWORKIOINTERFACES_H
