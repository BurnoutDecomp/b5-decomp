#pragma once

// BrnPhysics::Vehicle::VehicleDriverInputInterface -- the driver-input seam between the
// entity/AI/network/traffic layers and the vehicle physics solver. Each frame the producer
// modules push driver-control records (player/AI/network/traffic) into the inline
// VariableEventQueue; the VehicleManager later drains the queue to drive the cars. The same
// interface also carries the per-frame "target assist" stomped-car list (used by Showtime /
// crash target lock-on) and a per-active-race-car base-deformation snapshot.
//
// LAYOUT (X360-authoritative; byte offsets recovered from the leaf functions in
// BrnVehicleDriverInputInterface.cpp):
//   +0      mDriverUpdateQueue          VariableEventQueue<5040,16>  (sizeof 5053, padded to 5056)
//   +5056   mTargetAssistPositions      Vector3[8]   (16-byte SIMD stride; AddTargetAssist stvx128)
//   +5184   mTargetAssistIDs            EntityId[8]  (u32 each)
//   +5216   miTargetAssistCount         s32
//   +5220   maBaseDeformationAmounts    f32[8]       (per active race car; Construct inits to 0.0f, flt_82001CC0)
//   +5252   maBaseDeformationFrames     s32[8]       (per active race car; Construct inits to -1)
// Total reaches +5284; the DirectorModuleIO embeds it in a 0x338 (824)-byte slot.
//
// The X360 queue template parameter is <5040,16> (the leaf Construct calls
// CgsModule::VariableEventQueue<5040,16>::Construct). The DecFIGS DWARF lists the queue as
// <4920,16> and shows only the target-assist members -- that is an older PS3/LegacySrc
// revision; this X360 build widened the queue and added the base-deformation snapshot arrays.
// The X360 ledger is authoritative, so we reconstruct the <5040,16> queue and both array sets.
//
// alignas(16): the type leads with a SIMD VariableEventQueue and holds a Vector3[8] (the X360
// stores positions with stvx128, i.e. the array must be 16-byte aligned).
#include "types.hpp"                                                  // u8/s32/f32
#include "BrnCommonTypes.h"                                           // Vector3 (rw::math::vpu::Vector3), EntityId
#include "GameSource/BurnoutConstants.h"                              // EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"      // CgsModule::VariableEventQueue<BUFSIZE,ALIGN>
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"   // BrnNetworkDriverControls, E_DRIVER_TYPE_NETWORK (UpdateNetworkDriver)
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT_AT (GetTargetAssistParams' header-line assert)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"   // BrnTrafficDriverControls / BrnAIDriverControls
#include <cstring>                                                    // std::memcpy (the CRT memcpy ARTIST 0x823A7B40 calls)

// The header's own path spelling, as ARTIST's GetTargetAssistParams loads it (0x823A7B40 / 0x827AB074,
// line 260). The assert string of a header-inline body names the header, not the including .cpp.
#ifndef CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H
#define CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"
#endif

namespace BrnPhysics
{
namespace Vehicle
{
    // Inline driver-update event queue capacity (X360 Construct -> VariableEventQueue<5040,16>).
    const s32 KI_UPDATE_DRIVER_EVENT_QUEUE_SIZE = 5040;

    // Max simultaneous target-assist (stomped) cars tracked per frame == the active-race-car
    // count (the leaf range-guards the count against 8, E_ACTIVE_RACE_CAR_INDEX_COUNT).
    const s32 KI_MAX_TARGET_ASSIST_CARS = E_ACTIVE_RACE_CAR_INDEX_COUNT;

    class VehicleDriverInputInterface
    {
    public:
        typedef CgsModule::VariableEventQueue<KI_UPDATE_DRIVER_EVENT_QUEUE_SIZE, 16> UpdateDriverEventQueue;

        // @0x822CBF60  Clears the event queue and resets the per-active-race-car snapshot
        // (target-assist count -> 0, base-deformation amounts -> 0.0f, frames -> -1).
        void Construct();

        // No out-of-line console copy: BrnNetworkModule::ProcessAfterSimulation inlines
        // it as the queue Clear plus a zero store to the target-assist count. The base-deformation
        // snapshot is left alone.
        void Clear()
        {
            mDriverUpdateQueue.Clear();
            miTargetAssistCount = 0;
        }

        // @0x822A0398  Append one stomped/target car to this frame's target-assist list.
        void AddTargetAssist(Vector3 lTargetAssistPosition, CgsSceneManager::EntityId lTargetAssistID);

        // @0x823A7B40  Copy out the target-assist positions/IDs/count (count first, then the
        // packed position+ID arrays when the count is non-zero).
        //
        // Header-inline (DWARF h:98 declares it with no .cpp home; ARTIST's assert string names this
        // header, line 260, at 0x823A7B80 and again where CopyTargetAssistParams inlines it,
        // 0x827AB088): the unity makes the inline-or-call choice, ARTIST keeps an out-of-line copy too.
        void GetTargetAssistParams(Vector3* lpOutTargetAssistPositions,
                                   CgsSceneManager::EntityId* lpOutTargetAssistIDs,
                                   s32* lpiOutTargetAssistCount) const
        {
            *lpiOutTargetAssistCount = miTargetAssistCount;

            if (miTargetAssistCount > 0)
            {
                CGS_ASSERT_AT(miTargetAssistCount <= KI_MAX_TARGET_ASSIST_CARS,
                    "miTargetAssistCount <= BrnTraffic::KI_MAX_STOMPED_CARS",
                    CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 260);

                std::memcpy(lpOutTargetAssistPositions, mTargetAssistPositions,
                            sizeof(Vector3) * miTargetAssistCount);
                std::memcpy(lpOutTargetAssistIDs, mTargetAssistIDs,
                            sizeof(CgsSceneManager::EntityId) * miTargetAssistCount);
            }
        }

        // @0x8279C290  Copy the per-active-race-car base-deformation snapshot (amount + frame
        // arrays) from another interface into this one.
        void CopyBaseDeformationParams(const VehicleDriverInputInterface* lpInterfaceToCopy);

        // DWARF-ATTESTED, NOT INVENTED:
        // DecFIGS `BrnVehicleDriverInputInterface.h:102` declares
        //   `void CopyTargetAssistParams(const VehicleDriverInputInterface *)`.
        // It has no out-of-line X360 symbol because every caller inlines it; the one call site
        // the PC build reaches is WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics
        // @0x827AAEC0, whose 0x827AB054..0x827AB0C8 run is EXACTLY this body inlined:
        //   0x827AB054  lwz  r11, 0x1460(src) / stw r11, 0x1460(dst)      -- count first
        //   0x827AB078  ble  -> skip                                      -- if (count > 0)
        //   0x827AB088  the "miTargetAssistCount <= KI_MAX_STOMPED_CARS" tripwire (:260)
        //   0x827AB0B0  memcpy(dst+0x13C0, src+0x13C0, 16 * count)        -- positions
        //   0x827AB0C4  memcpy(dst+0x1440, src+0x1440, 4  * count)        -- ids
        // i.e. `lpInterfaceToCopy->GetTargetAssistParams(<our three members>)` -- the SAME
        // callee Append's zero-count arm uses, but UNCONDITIONAL (Append guards on
        // `miTargetAssistCount == 0`; this one always overwrites). Bodied here rather than in
        // the .cpp so the emitted code stays inline exactly as shipped.
        void CopyTargetAssistParams(const VehicleDriverInputInterface* lpInterfaceToCopy)
        {
            lpInterfaceToCopy->GetTargetAssistParams(mTargetAssistPositions, mTargetAssistIDs,
                                                     &miTargetAssistCount);
        }

        // @0x823DB640  Merge another interface's staged driver state into this one: append its
        // update-driver queue, then adopt its target-assist list when we have none of our own.
        // the callee of
        // WorldModule::BridgeInputToPhysicsModule @0x827AB830.
        //
        // Header-inline (DWARF h:61, no .cpp home): ARTIST's assert string names this header, line 164
        // (0x823DB67C, and inlined into WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics at
        // 0x827AB218 with the same line); the out-of-line copy at 0x823DB640 is the unity's own choice.
        // The queue merge, the "at most one side holds a target-assist list" tripwire, then adoption
        // of the source's list when we hold none (its GetTargetAssistParams, count first).
        void Append(const VehicleDriverInputInterface* lpInterfaceToAppend)
        {
            mDriverUpdateQueue.Append(*lpInterfaceToAppend->GetUpdateDriverQueue());

            CGS_ASSERT_AT(miTargetAssistCount == 0 || lpInterfaceToAppend->GetTargetAssistCount() == 0,
                "miTargetAssistCount==0 || lpInterfaceToAppend->GetTargetAssistCount()==0",
                CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 164);

            if (miTargetAssistCount == 0)
            {
                lpInterfaceToAppend->GetTargetAssistParams(mTargetAssistPositions, mTargetAssistIDs,
                                                           &miTargetAssistCount);
            }
        }

        // DWARF h:44, header-inline (ARTIST has no standalone copy; ProcessPlayerVehicleInput 0x82300700..0x82300710).
        void UpdatePlayerDriver(const BrnPlayerDriverControls* lpControls)
        {
            mDriverUpdateQueue.AddEvent(*lpControls, E_DRIVER_TYPE_PLAYER);
        }

        // X360-only, header-inline (no standalone copy): RaceCarEntityModule::PrePhysicsUpdate expands the pair at
        // 0x82307440..0x823074D8, with this header's lines 0x115 / 0x116 and 0x128 / 0x129. Named after the getters below.
        void SetBaseDeformationAmount(EActiveRaceCarIndex leRaceCarIndex, f32 lfAmount)
        {
            CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                          CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 277);
            CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                          CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 278);
            maBaseDeformationAmounts[leRaceCarIndex] = lfAmount;
        }
        void SetBaseDeformationFrame(EActiveRaceCarIndex leRaceCarIndex, s32 liFrame)
        {
            CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                          CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 296);
            CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                          CGS_ARTIST_FILE_BRNVEHICLEDRIVERINPUTINTERFACE_H, 297);
            maBaseDeformationFrames[leRaceCarIndex] = liFrame;
        }

        // @0x825B3588  Per-active-race-car base-deformation amount accessor.
        f32 GetBaseDeformationAmount(EActiveRaceCarIndex leRaceCarIndex) const;

        // @0x825B3600  Per-active-race-car base-deformation frame accessor. The exported symbol
        // is truncated to "Ge" in the X360 symbol table (no longer name is recoverable); the
        // ledger canonical for this leaf is therefore "Ge". It is the s32 counterpart to
        // GetBaseDeformationAmount (reads maBaseDeformationFrames[leRaceCarIndex]).
        s32 Ge(EActiveRaceCarIndex leRaceCarIndex) const;

        // ADDITIVE 2026-08-09: attested by the Append @0x823DB640 assert string in the X360
        // .rdata -- "miTargetAssistCount==0 || lpInterfaceToAppend->GetTargetAssistCount()==0"
        // (0x82039118). The console inlines it (Append reads `lwz r11,0x1460(r30)` directly), so
        // there is no out-of-line symbol; header-only inline keeps the read layout-correct.
        s32 GetTargetAssistCount() const { return miTargetAssistCount; }

        // DWARF h:50, header inline (ARTIST has no standalone copy): queue a network driver's record.
        void UpdateNetworkDriver(const BrnNetworkDriverControls* lpControls)
        {
            mDriverUpdateQueue.AddEvent(*lpControls, E_DRIVER_TYPE_NETWORK);
        }

        // Accessors for the inline driver-update queue (producers push UpdatePlayer/Network/AI/
        // Traffic driver records into it; the VehicleManager drains it).
        UpdateDriverEventQueue* GetUpdateDriverQueue() { return &mDriverUpdateQueue; }
        const UpdateDriverEventQueue* GetUpdateDriverQueue() const { return &mDriverUpdateQueue; }

        // DWARF h:56; inlined in TrafficEntityModule::GenerateDriverInputs (0x82749774..0x8274977C).
        void UpdateTrafficDriver(const BrnTrafficDriverControls* lpDriverControls)
        {
            mDriverUpdateQueue.AddEvent<BrnTrafficDriverControls>(*lpDriverControls, E_DRIVER_TYPE_TRAFFIC);
        }
        // DWARF; inlined in AIModule::ProcessAIVehicleInputs (0x82796028..0x82796034).
        void UpdateAIDriver(const BrnAIDriverControls* lpDriverControls)
        {
            mDriverUpdateQueue.AddEvent<BrnAIDriverControls>(*lpDriverControls, E_DRIVER_TYPE_AI);
        }

    private:
        // Compile-time layout oracle (never called): pins the X360-authoritative member offsets so
        // the gate fails on any drift (queue padded to 5056 lands the SIMD arrays 16-aligned).
        static void _AssertLayout();

        UpdateDriverEventQueue mDriverUpdateQueue;                       // +0
        Vector3                mTargetAssistPositions[E_ACTIVE_RACE_CAR_INDEX_COUNT];   // +5056
        CgsSceneManager::EntityId               mTargetAssistIDs[E_ACTIVE_RACE_CAR_INDEX_COUNT];         // +5184
        s32                    miTargetAssistCount;                     // +5216
        f32                    maBaseDeformationAmounts[E_ACTIVE_RACE_CAR_INDEX_COUNT]; // +5220
        s32                    maBaseDeformationFrames[E_ACTIVE_RACE_CAR_INDEX_COUNT];  // +5252
    };
}
}
