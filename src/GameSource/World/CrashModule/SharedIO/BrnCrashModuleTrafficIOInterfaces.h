#pragma once

// Crash-module traffic IO event payloads (DWARF home BrnCrashModuleTrafficIOInterfaces.h).
// These are the per-element types embedded in the crash module's traffic input/output
// interface event queues (EventQueue<T, 160>). Layout and member names from the DecFIGS
// DWARF (BrnCrashModuleTrafficIOInterfaces.h:60-131); element sizes/strides confirmed
// against the X360 ARTIST queue Construct/AddEvent spine.
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT + MessageAt (the inline publishes)
#include "BrnCommonTypes.h"                                            // EntityId
#include "GameShared/GameClasses/Module/CgsEventQueue.h"               // CgsModule::EventQueue<T, N>
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"         // CgsContainers::FastBitArray<N>
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"   // CgsSceneManager::VolumeInstanceId
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// The file string ARTIST bakes into this header's inline asserts (0x820BD3C0).
#define BRN_CRASHMODULETRAFFICIOINTERFACES_H_ASSERT_FILE \
    "..\\..\\..\\GameSource\\World/CrashModule/SharedIO/BrnCrashModuleTrafficIOInterfaces.h"

#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"     // BrnPhysics::Vehicle::eCrashTrafficType

namespace BrnWorld
{
namespace CrashIO
{
    // Traffic-input event: a traffic vehicle has started crashing. 16 bytes
    // (VolumeInstanceId 8 + EntityId 4 + eCrashTrafficType 4); the X360 AddEvent copies the
    // element as two 8-byte stores at a 16-byte stride (@0x8271A2E8).
    class AddCrashingTrafficEvent
    {
    public:
        CgsSceneManager::VolumeInstanceId mVolumeInstanceId;
        CgsSceneManager::EntityId                          mCrasherEntityId;
        BrnPhysics::Vehicle::eCrashTrafficType meCrashTrafficType;
    };

    // Traffic-output event: a crashed traffic volume to clean up. A single 8-byte
    // VolumeInstanceId; the queue base subobject pads to 16 (8-byte element alignment),
    // giving the maEvents offset 0x10 the EventQueue<...,160>::Construct attests (@0x82760910).
    class CleanupTrafficEvent
    {
    public:
        CgsSceneManager::VolumeInstanceId mVolumeInstanceId;
    };

    // Traffic-output event: a network-replicated traffic vehicle to start crashing. A single
    // u16 vehicle id; the queue base subobject stays 12 bytes (4-byte element alignment),
    // giving the maEvents offset 0xC the EventQueue<...,160>::Construct attests (@0x82760980).
    class NetworkTrafficCrashingEvent
    {
    public:
        u16 muVehicleId;
    };

    // Traffic-input event: a crashed traffic vehicle to remove from the world. A single u16
    // traffic-vehicle index (0..KU_MAX_TOTAL_TRAFFIC). The producer
    // (TrafficEntityModule::GenerateRemovedVehicleEvents @0x827206E8) stores the index into a
    // local __int16 and forwards it to AddEvent; the X360 AddEvent (@0x8271A568) writes a single
    // 2-byte element at a 2-byte stride. The queue base subobject stays 12 bytes (4-byte element
    // alignment), giving the maEvents offset 0xC the EventQueue<...,160>::Construct attests
    // (@0x827608A0).
    class RemoveCrashedTrafficEvent
    {
    public:
        u16 muVehicleId;
    };

    // Traffic-input event: a slam-recovered traffic vehicle to remove. Identical single-u16
    // payload to RemoveCrashedTrafficEvent; the producer
    // (TrafficEntityModule::GenerateSlamRecoveryEvents @0x827207E0) forwards a traffic index and
    // the X360 AddEvent (@0x8271A430) writes one 2-byte element at a 2-byte stride. The queue
    // base subobject stays 12 bytes (4-byte element alignment), giving the maEvents offset 0xC
    // the EventQueue<...,160>::Construct attests (@0x82760830).
    class RemoveSlammedTrafficEvent
    {
    public:
        u16 muVehicleId;
    };

    // Crash-module traffic INPUT interface (DWARF home BrnCrashModuleTrafficIOInterfaces.h:148;
    // member layout :187-192). The crash module's per-frame view of traffic state: three
    // EventQueue<...,160> input queues plus three FastBitArray<600> per-traffic-vehicle bit
    // masks. The X360 layout (Construct @0x827609F0, operator= @0x827AA4E8) is:
    //   mAddCrashingTrafficEventQueue   @ 0x000  EventQueue<AddCrashingTrafficEvent,160>
    //                                            (16-byte element + 12-byte base, 16-aligned ->
    //                                             next member at 0xA10)
    //   mRemoveSlammedTrafficEventQueue @ 0xA10  EventQueue<RemoveSlammedTrafficEvent,160>
    //                                            (u16 element, 12-byte base -> 332 bytes,
    //                                             next member at 0xB5C)
    //   mRemoveCrashedTrafficEventQueue @ 0xB5C  EventQueue<RemoveCrashedTrafficEvent,160>
    //                                            (u16 element -> 332 bytes, next at 0xCA8)
    //   mRenderingBits                  @ 0xCA8  FastBitArray<600> (10 u64 fields == 80 bytes)
    //   mFarFromCameraBits              @ 0xCF8  FastBitArray<600> (80 bytes)
    //   mPhysicalBits                   @ 0xD48  FastBitArray<600> (80 bytes; ends at 0xD98)
    // The three 80-byte bit masks at 0xCA8/0xCF8/0xD48 are exactly the 30 qwords Construct
    // zeroes and the 30 qwords operator= copies (3 loops of 10), confirming FastBitArray<600>
    // == 80 bytes (ceil(600/64) == 10 u64 fields).
    // ARTIST uses 600 vehicles (KillAllTrafficInCylinder 82741CB4: cmplwi 0x258),
    // matching VehicleSoaData and the bounds checks below; DecFIGS used 601.
    // Both capacities occupy 10 u64 fields, so this preserves the attested layout.
    struct TrafficInputInterface
    {
        typedef CgsModule::EventQueue<AddCrashingTrafficEvent,  160> AddCrashingTrafficEventQueue;   // :66
        typedef CgsModule::EventQueue<RemoveSlammedTrafficEvent, 160> RemoveSlammedTrafficEventQueue; // :82
        typedef CgsModule::EventQueue<RemoveCrashedTrafficEvent, 160> RemoveCrashedTrafficEventQueue; // :98
        typedef CgsContainers::FastBitArray<600>                      TrafficVehicleBits;             // :135

        // Point each input queue at its inline storage (maxLength 160, length 0) and zero the
        // three traffic-vehicle bit masks (X360 Construct @0x827609F0).
        void Construct();

        // Per-instance copy: clear each destination queue's length and Append every live event
        // from the matching source queue, then copy the three bit masks (X360 operator=
        // @0x827AA4E8).
        TrafficInputInterface& operator=(const TrafficInputInterface& lOther);

        // ADDITIVE 2026-09-06 (traffic-demotion wave), same shape as TrafficOutputInterface's
        // queue accessor pair below. TrafficEntityModule::GenerateVehicleCrashedEvents
        // @0x82727768 is this queue's only producer, and the console folds the access to a
        // bare `bl BaseEventQueue<AddCrashingTrafficEvent>::AddEvent` on the interface
        // pointer itself (0x82727AB0 fetches the interface, 0x82727AC4 calls AddEvent with
        // r3 unchanged) -- i.e. the queue at offset 0. Reached by name here.
        const AddCrashingTrafficEventQueue& GetAddCrashingTrafficEventQueue() const { return mAddCrashingTrafficEventQueue; }
        AddCrashingTrafficEventQueue&       GetAddCrashingTrafficEventQueue()       { return mAddCrashingTrafficEventQueue; }

        // DWARF const accessors; ARTIST consumers inline these member addresses.
        const RemoveSlammedTrafficEventQueue* GetRemoveSlammedTrafficEventQueue() const { return &mRemoveSlammedTrafficEventQueue; }
        const RemoveCrashedTrafficEventQueue* GetRemoveCrashedTrafficEventQueue() const { return &mRemoveCrashedTrafficEventQueue; }
        const TrafficVehicleBits* GetRenderingBits() const { return &mRenderingBits; }
        const TrafficVehicleBits* GetFarFromCameraBits() const { return &mFarFromCameraBits; }
        const TrafficVehicleBits* GetPhysicalBits() const { return &mPhysicalBits; }
        void SetRenderingBits(const TrafficVehicleBits* bits) { mRenderingBits = *bits; }
        void SetFarFromCameraBits(const TrafficVehicleBits* bits) { mFarFromCameraBits = *bits; }
        void SetPhysicalBits(const TrafficVehicleBits* bits) { mPhysicalBits = *bits; }


        // The two per-vehicle publishes TrafficEntityModule::GenerateSlamRecoveryEvents @0x827207E0
        // and ::GenerateRemovedVehicleEvents @0x827206E8 make on this interface. Each is the
        // console's inline pair `assert(index < KU_MAX_TOTAL_TRAFFIC) ; AddEvent(&u16)`: the asserts
        // are BAKED WITH THIS HEADER'S PATH (BrnCrashModuleTrafficIOInterfaces.h :294 / :314), which
        // is what places the bounds check here rather than in the traffic module. The queue targets
        // are the console's `a2 + 0xA10` (slammed) and `a2 + 0xB5C` (crashed), i.e. the two members
        // below. DWARF names and types them RemoveSlammedTraffic(uint16_t) (h:165) and
        // RemoveCrashedTraffic(uint16_t) (h:170); ARTIST narrows the index to 16 bits before the
        // bound (GenerateSlamRecoveryEvents 0x82720908 `clrlwi r31,r31,16`).
        // DWARF h:160, header-inline: ARTIST expands it in GenerateVehicleCrashedEvents (0x82727AB4..0x82727AC4).
        void AddCrashingTraffic(CgsSceneManager::VolumeInstanceId lVolumeInstanceId, CgsSceneManager::EntityId lCrasherEntityId,
                                BrnPhysics::Vehicle::eCrashTrafficType leCrashTrafficType)
        {
            AddCrashingTrafficEvent lEvent;
            lEvent.mVolumeInstanceId  = lVolumeInstanceId;
            lEvent.mCrasherEntityId   = lCrasherEntityId;
            lEvent.meCrashTrafficType = leCrashTrafficType;
            mAddCrashingTrafficEventQueue.AddEvent(lEvent);
        }
        void RemoveSlammedTraffic(u16 luVehicleIndex)
        {
            CGS_ASSERT_AT(luVehicleIndex < 600u,
                       "luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                                                 BRN_CRASHMODULETRAFFICIOINTERFACES_H_ASSERT_FILE, 294);
            RemoveSlammedTrafficEvent lEvent;
            lEvent.muVehicleId = luVehicleIndex;
            mRemoveSlammedTrafficEventQueue.AddEvent(lEvent);
        }
        void RemoveCrashedTraffic(u16 luVehicleIndex)
        {
            CGS_ASSERT_AT(luVehicleIndex < 600u,
                       "luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                                                 BRN_CRASHMODULETRAFFICIOINTERFACES_H_ASSERT_FILE, 314);   // 0x8272079C
            RemoveCrashedTrafficEvent lEvent;
            lEvent.muVehicleId = luVehicleIndex;
            mRemoveCrashedTrafficEventQueue.AddEvent(lEvent);
        }

    private:
        AddCrashingTrafficEventQueue   mAddCrashingTrafficEventQueue;    // :187 @0x000
        RemoveSlammedTrafficEventQueue mRemoveSlammedTrafficEventQueue;  // :188 @0xA10
        RemoveCrashedTrafficEventQueue mRemoveCrashedTrafficEventQueue;  // :189 @0xB5C
        TrafficVehicleBits             mRenderingBits;                   // :190 @0xCA8
        TrafficVehicleBits             mFarFromCameraBits;               // :191 @0xCF8
        TrafficVehicleBits             mPhysicalBits;                    // :192 @0xD48
    };

    // Crash-module traffic OUTPUT interface (DWARF home BrnCrashModuleTrafficIOInterfaces.h:385;
    // members :391/:398). The crash module fills this each frame with the traffic vehicles the
    // traffic module must clean up (crashed traffic volumes) plus the network-replicated traffic
    // to start crashing; the traffic module's InputBuffer_PostScene::SetCrashTrafficOutputInterface
    // (X360 0x827ACDE8) refreshes an embedded copy from it. X360 layout:
    //   mCleanupTrafficEventQueue         @ 0x000  EventQueue<CleanupTrafficEvent,160>
    //   mStartCrashingNetworkTrafficQueue @ 0x510  EventQueue<NetworkTrafficCrashingEvent,160>
    // The non-const reference-returning queue accessors let the copier chain .Clear()/.Append().
    struct TrafficOutputInterface
    {
        typedef CgsModule::EventQueue<CleanupTrafficEvent, 160>         CleanupTrafficEventQueue;   // DWARF :387
        typedef CgsModule::EventQueue<NetworkTrafficCrashingEvent, 160> CrashNetworkTrafficQueue;   // DWARF :395

        // DWARF :211, defined in the header: no ARTIST copy; CrashIO::OutputBuffer_PreScene::
        // Construct inlines the two queue Constructs off the interface's address (0x827CEA04..18).
        void Construct()
        {
            mCleanupTrafficEventQueue.Construct();
            mStartCrashingNetworkTrafficQueue.Construct();
        }
        // Header inline: ForceClearupAllCrashes (0x827CDE60) and ClearupCrashes (0x827CE5A8) expand it.
        void AddTrafficToCleanup(CgsSceneManager::VolumeInstanceId lVolumeInstanceId)
        {
            CleanupTrafficEvent lEvent;
            lEvent.mVolumeInstanceId = lVolumeInstanceId;
            mCleanupTrafficEventQueue.AddEvent(lEvent);
        }

        // DWARF-declared (crash parity FX-NETCRASH 2026-09-24, G64-D2; it was declared with no
        // body). No out-of-line X360 symbol: inlined at its one caller,
        // CrashModule::HandleNetworkCrashingTraffic --
        //   0x827CC3E8  cmplwi luVehicleId, 0x258 ; blt  else assert "luVehicleId <
        //               BrnTraffic::KU_MAX_TOTAL_TRAFFIC" BAKED WITH THIS HEADER'S PATH, line 0x16D
        //               (365) -- a non-gating tripwire, as for the two AddRemove* publishes above
        //   0x827CC40C  sth luVehicleId on the stack ; addi r3, interface, 0x510
        //   0x827CC414  bl BaseEventQueue<NetworkTrafficCrashingEvent>::AddEvent @0x827C2D48
        // i.e. one {u16} event on mStartCrashingNetworkTrafficQueue (+0x510), which
        // TrafficEntityModule::HandleCrashingNetworkTraffic drains post-scene.
        void StartNetworkTrafficVehicleCrashing(u32 luVehicleId)
        {
            CGS_ASSERT_AT(luVehicleId < 600u,
                       "luVehicleId < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                                                 BRN_CRASHMODULETRAFFICIOINTERFACES_H_ASSERT_FILE, 365);
            NetworkTrafficCrashingEvent lEvent;
            lEvent.muVehicleId = static_cast<u16>(luVehicleId);
            mStartCrashingNetworkTrafficQueue.AddEvent(lEvent);
        }

        const CleanupTrafficEventQueue& GetCleanupTrafficEventQueue() const { return mCleanupTrafficEventQueue; }
        CleanupTrafficEventQueue&       GetCleanupTrafficEventQueue()       { return mCleanupTrafficEventQueue; }
        const CrashNetworkTrafficQueue& GetStartCrashingNetworkTrafficQueue() const { return mStartCrashingNetworkTrafficQueue; }
        CrashNetworkTrafficQueue&       GetStartCrashingNetworkTrafficQueue()       { return mStartCrashingNetworkTrafficQueue; }

    private:
        CleanupTrafficEventQueue mCleanupTrafficEventQueue;         // DWARF :391 @0x000
        CrashNetworkTrafficQueue mStartCrashingNetworkTrafficQueue; // DWARF :398 @0x510
    };
}
}
