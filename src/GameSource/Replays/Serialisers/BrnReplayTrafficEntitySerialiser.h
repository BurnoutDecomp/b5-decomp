#pragma once

#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiserFrame.h"

namespace BrnTraffic { class Vehicle; }

namespace BrnReplays
{
    // DWARF home: GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h.
    class TrafficEntitySerialiser : public BaseSerialiser
    {
    public:
        // @0x8264C978
        void Construct();
        // @0x8264C710 -- returns the static-layout buffer, asserting it is big enough.
        TrafficEntitySerialiserStaticLayout* GetStaticLayout();
        // @0x82707090 -- the const sibling (header lines 430 / 431), used by the read-side accessors below.
        const TrafficEntitySerialiserStaticLayout* GetStaticLayout() const;

        // @0x82653418 -- lazily clear the static layout on the first frame, mark it done.
        void CheckStaticLayoutCleared();

        // @0x8265F2D8 / @0x8265F4E8 -- playback / record one frame (top-level dispatch).
        // The argument is unused; the callers pass 0 (PreSceneUpdate 0x8274AA3C, PostPhysicsUpdate 0x8274EF34).
        bool Read(const void*);
        bool Write(const void*);

        // @0x8265DD38 / @0x8265D288 -- playback / record one whole frame buffer.
        void ReadFrame(TrafficEntitySerialiserStaticLayout* lpFrame, s32 liArg3);
        void WriteFrame(TrafficEntitySerialiserStaticLayout* lpFrame, s32 liArg3);

        // @0x82658D98 / @0x82658B50 -- read / write a quat+pos transform record.
        void ReadAsQuatPos(void* lpTransform);
        void WriteAsQuatPos(const void* lpTransform);

        // @ ReadPhysicsInfo (external TU) / @0x8265AE98 WritePhysicsInfo.
        void ReadPhysicsInfo(BrnTraffic::TrafficPhysicsInfo* lpInfo, u8 luIndex, s32 liArg4);
        // WriteFrame passes its third argument on (ARTIST 0x8265DAE4: `lwz r6,0x254(r1)`), as it does to ReadPhysicsInfo.
        void WritePhysicsInfo(const BrnTraffic::TrafficPhysicsInfo* lpInfo, u8 luIndex, s32);

        // --- per-vehicle accessors (return pointers into the chunked static layout) ---
        // @0x82714118 / @0x82707280 / @0x827071E8: the const read-side accessors (ARTIST's three call the const
        // GetStaticLayout 0x82707090; the module's render code calls them out of line).
        const BrnTraffic::TrafficPhysicsInfo* GetPhysicsInfo(u32 luPhysicsInfo) const;
        const TrafficVehicleDataRecord* GetVehicleData(u32 luVehicle) const;
        const TrafficVehicleTransformRecord* GetVehicleTransform(u32 luVehicle) const;
        // The record-side sibling of GetVehicleData: ARTIST has no out-of-line copy and SetVehicleData inlines it
        // (0x82714078..0x82714104, through the non-const GetStaticLayout 0x8264C710), so it is header-inline. The
        // inlined copy holds no bound test of its own (SetVehicleData's line-489 test is the only one before the
        // chunk arithmetic), so the body carries none: with an assert the XDK keeps it out of line (SetVehicleData
        // 54.5), without it the call inlines as ARTIST's does.
        TrafficVehicleDataRecord* GetVehicleData(u32 luVehicle)
        {
            return &GetStaticLayout()->maVehicleChunks[luVehicle / KU_VEHICLES_PER_CHUNK]
                        .maVehicleData[luVehicle % KU_VEHICLES_PER_CHUNK];
        }

        // --- record-side setters (TrafficEntityModule::UpdateSerialiser drives these) ---
        // @0x827073C8
        void SetActiveHullsForLocalPlayer(const TrafficSerialiserFrame::ActiveHullSet* lpActiveHulls);
        // @0x82707438
        void SetBonusAssets(const u8* lpauBonusAssets, u32 luNumBonusAssets);
        // @0x82707320
        void SetPhysicsData(const CgsContainers::BitArray<KU_NUM_PHYSICS_INFO>* lpBits,
                            const BrnTraffic::TrafficPhysicsInfo* lpaPhysicsInfo);
        // @0x82714060
        void SetVehicleData(u32 luVehicle, BrnTraffic::Vehicle* lpVehicle);
        // @0x82707168
        void SetVehicleTransforms(const void* lpaTransforms);
        // Header-inline (its assert is this header's line 600, 0x8272E208): TrafficEntityModule::UpdateSerialiser expands it at
        // 0x8272E1F8..0x8272E240, ARTIST keeps no copy. The whole manager is copied, alignment padding included.
        void SetTrafficLightManager(const BrnTraffic::TrafficLightManager* lpTrafficLightManager)
        {
            CGS_ASSERT_AT(lpTrafficLightManager, "lpTrafficLightManager",
                "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h", 600);
            std::memcpy(&GetStaticLayout()->mTrafficLightManager, lpTrafficLightManager, sizeof(BrnTraffic::TrafficLightManager));
        }

    private:
        // X360: two bytes at this+0x5C / this+0x5D, both cleared by Construct.
        // mbStaticLayoutCleared (+0x5C) is set by CheckStaticLayoutCleared once the
        // static layout has been zeroed; mbDeltaActive (+0x5D) tracks whether a delta
        // chain is in progress across Read frames.
        bool mbStaticLayoutCleared; // @0x5C
        bool mbDeltaActive;         // @0x5D
    };

}
