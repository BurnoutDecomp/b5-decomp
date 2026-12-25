#pragma once

#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiserFrame.h"

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include <cstring>

#define CGS_ARTIST_REPLAYTRAFFICSERIALISER_H "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h"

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

    // The bodies the original keeps in this header, in the order of their assert lines (:422 .. :573). BrnTrafficUnity holds ARTIST's
    // copies, 0x82707090..0x82707438 and 0x82714060..0x82714118.
    inline TrafficEntitySerialiserStaticLayout* TrafficEntitySerialiser::GetStaticLayout()
    {
        // asm: lwz 0x24(this) (miStaticBufferSize) compared `< 0x3D480`; then assert the
        // static buffer pointer is non-null; return it.
        // ARTIST 0x8264C710 streams the size message (BeginAssert, the StrStream over the assert buffer, one
        // operator<<) on header line 422 (`li r5,0x1a6`) and fires the pointer test on 423 (`li r5,0x1a7`),
        // both against the header's absolute-path spelling (string at 0x8209E020).
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= static_cast<s32>(KU_STATIC_BUFFER_SIZE),
                   "Static buffer size is too small\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\serialisers\\BrnReplayTrafficEntitySerialiser.h", 422);
        CGS_ASSERT_AT(GetStaticBuffer() != 0, "GetStaticBuffer()", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\serialisers\\BrnReplayTrafficEntitySerialiser.h", 423);
        return reinterpret_cast<TrafficEntitySerialiserStaticLayout*>(mpStaticBuffer);
    }

    // The const sibling of GetStaticLayout: ARTIST holds a second copy (0x82707090, 212 B, unnamed in the export) whose
    // asserts sit on the header's lines 430 / 431 (`li r5,0x1ae / 0x1af`) with the header's relative path (string at
    // 0x820BB268), and the accessors below call it, not the first (0x8264C710) that the non-const members use.
    inline const TrafficEntitySerialiserStaticLayout* TrafficEntitySerialiser::GetStaticLayout() const
    {
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= static_cast<s32>(KU_STATIC_BUFFER_SIZE),
                   "Static buffer size is too small\n", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 430);
        CGS_ASSERT_AT(GetStaticBuffer() != 0, "GetStaticBuffer()", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 431);
        return reinterpret_cast<const TrafficEntitySerialiserStaticLayout*>(mpStaticBuffer);
    }

    // @0x827071E8
    // Return the per-vehicle transform record (64 bytes) for luVehicle: address =
    // base + 13408*chunk + (local << 6) + 864.
    inline const TrafficVehicleTransformRecord* TrafficEntitySerialiser::GetVehicleTransform(u32 luVehicle) const
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
            "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 476 /* ARTIST 0x82707214 */);

        const u8* lpBase = reinterpret_cast<const u8*>(GetStaticLayout());
        const u32 luChunk = luVehicle / KU_VEHICLES_PER_CHUNK;
        const u32 luLocal = luVehicle % KU_VEHICLES_PER_CHUNK;
        const u8* lpRecord = lpBase
                     + KU_VEHICLE_CHUNK_STRIDE * luChunk
                     + sizeof(TrafficVehicleTransformRecord) * luLocal
                     + KU_OFFSET_VEHICLE_TRANSFORM;
        return reinterpret_cast<const TrafficVehicleTransformRecord*>(lpRecord);
    }

    // @0x82707280
    // Return the per-vehicle data record (3 bytes) for luVehicle: chunk = v/200,
    // local = v%200, address = base + 13408*chunk + 3*local + 256.
    inline const TrafficVehicleDataRecord* TrafficEntitySerialiser::GetVehicleData(u32 luVehicle) const
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
            "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 507 /* ARTIST 0x827072AC */);

        const u8* lpBase = reinterpret_cast<const u8*>(GetStaticLayout());
        const u32 luChunk = luVehicle / KU_VEHICLES_PER_CHUNK;
        const u32 luLocal = luVehicle % KU_VEHICLES_PER_CHUNK;
        const u8* lpRecord = lpBase
                     + KU_VEHICLE_CHUNK_STRIDE * luChunk
                     + sizeof(TrafficVehicleDataRecord) * luLocal
                     + KU_OFFSET_VEHICLE_DATA;
        return reinterpret_cast<const TrafficVehicleDataRecord*>(lpRecord);
    }

    // @0x82714118
    // Return the recorded physics-info record for luPhysicsInfo, range-checking the
    // index against the bit array's bound (BitArray<25>::IsBitSet inlined, CgsBitArray.h:203)
    // and asserting the bit is set.
    inline const BrnTraffic::TrafficPhysicsInfo* TrafficEntitySerialiser::GetPhysicsInfo(u32 luPhysicsInfo) const
    {
        const TrafficEntitySerialiserStaticLayout* lpLayout = GetStaticLayout();
        CGS_ASSERT_AT(lpLayout->mPhysicsBits.IsBitSet(luPhysicsInfo),
                   "lpFrame->mHeader.mPhysicsBits.IsBitSet( luPhysicsInfo )", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 534);
        return &lpLayout->maPhysicsInfo[luPhysicsInfo];
    }

    // @0x82707168
    // Copy the per-chunk transform blocks (12800 bytes each) into the three vehicle
    // chunks' transform regions.
    inline void TrafficEntitySerialiser::SetVehicleTransforms(const void* lpaTransforms)
    {
        CGS_ASSERT_AT(lpaTransforms != 0, "lpaTransforms", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 457);

        // ARTIST 0x827071AC..0x827071CC: the chunk array's address (layout + 0x100), then each chunk's transform
        // block (+0x260) one 0x3460 stride apart.
        TrafficVehicleChunk* lpChunk = GetStaticLayout()->maVehicleChunks;
        const u8* lpSource = static_cast<const u8*>(lpaTransforms);
        for (u32 luChunk = 0; luChunk < KU_NUM_VEHICLE_CHUNKS; ++luChunk)
        {
            std::memcpy(lpChunk->maVehicleTransforms, lpSource, 12800);
            ++lpChunk;
            lpSource += 12800;
        }
    }

    // @0x82713E38
    // Populate the 3-byte replay record from a live traffic vehicle. Every store, branch
    // and constant below is taken store-for-store from the X360 ASM:
    //   record[0] = muVehicleType  (`lbz r11,0(r31); stb r11,0(r29)` -- vehicle BYTE 0)
    //   record[2] = liPhysicalPartsIndex (`stb r28,2(r29)`)
    //   record[1] = packed light/effect flags, built bit-by-bit (starts 0).
    // ARTIST reads the light and alarm bits through their inlined checked Vehicle predicates.
    inline void TrafficVehicleData::SetFromVehicle(TrafficVehicleDataRecord* lpRecord,
                                            const BrnTraffic::Vehicle* lpVehicle,
                                            s32 liPhysicalPartsIndex)
    {
        // Leading asserts (asm 0x82713E5C / 0x82713E88 / 0x82713EC4).
        CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 380);
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 381);

        // record[0] = vehicle type byte (`lbz 0(r31); stb 0(r29)`), NOT the flags byte.
        lpRecord->muVehicleType = lpVehicle->GetVehicleType();

        // a3 != -1 && !lpVehicle->IsPhysical()  ->  assert (asm 0x82713EEC-0x82713EFC).
        if (liPhysicalPartsIndex != -1)
        {
            CGS_ASSERT_AT(lpVehicle->IsPhysical(),
                       "liPhysicsIndex == -1 || lpVehicle->IsPhysical()", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 385);
        }

        // record[2] = physical-parts index; record[1] starts cleared.
        lpRecord->miPhysicsIndex = static_cast<s8>(liPhysicalPartsIndex);
        lpRecord->muFlags = 0;

        // Bit 0x01: headlights on when warmth >= 0.5 (flt_820BA62C; `fcmpu; blt`).
        if (lpVehicle->GetHeadlightWarmth() >= 0.5f)   // 0x820BA62C
        {
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_HEADLIGHTS;
        }

        // Bit 0x02: brakelights (`clrlwi r11,r3,24; cmplwi; beq`).
        if (lpVehicle->AreBrakelightsOn())
        {
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_BRAKELIGHTS;
        }

        // ARTIST calls these checked predicates inline and reads each effect bit
        // after its own alive diagnostic.
        if (lpVehicle->IsLeftIndicatorOn())
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_LEFT_INDICATOR;

        if (lpVehicle->IsRightIndicatorOn())
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_RIGHT_INDICATOR;

        if (lpVehicle->IsAlarmOn())
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_ALARM;

        // Bit 0x20: set when the vehicle is NOT physical (`(a2[5] & 8) == 0`).
        if ((lpVehicle->GetFlags() & BrnTraffic::Vehicle::E_FLAG_PHYSICAL) == 0)
        {
            lpRecord->muFlags |= TrafficVehicleDataRecord::E_FLAG_NOT_PHYSICAL;
        }
    }

    // @0x82714060
    // Record one traffic vehicle's data into the static layout. The physical-parts index
    // is -1 unless the vehicle is physical (E_FLAG_PHYSICAL == 0x08).
    inline void TrafficEntitySerialiser::SetVehicleData(u32 luVehicle, BrnTraffic::Vehicle* lpVehicle)
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                   "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 489);

        s32 liPhysicalPartsIndex = -1;
        if ((lpVehicle->GetFlags() & BrnTraffic::Vehicle::E_FLAG_PHYSICAL) != 0)
        {
            liPhysicalPartsIndex = static_cast<s8>(lpVehicle->GetPhysicalPartsIndex());
        }

        // ARTIST 0x827140B8..0x82714104: the record is addressed here, without GetVehicleData's own bound test.
        TrafficVehicleData::SetFromVehicle(&GetStaticLayout()->maVehicleChunks[luVehicle / KU_VEHICLES_PER_CHUNK]
                                                .maVehicleData[luVehicle % KU_VEHICLES_PER_CHUNK],
                                           lpVehicle, liPhysicalPartsIndex);
    }

    // @0x82707320
    // Store the 8-byte physics-bits word verbatim and copy the 102800-byte physics-info
    // block. The X360 does a plain `ld r10,0(a2)` / `std r10,0xF0(layout)` -- the whole
    // 64-bit *lpBits is copied unchanged. (The Hex-Rays `HIDWORD(v7) = 0x10000` is a
    // decompiler mis-model of `lis r9,1; ori r31,r9,0x9190` building the 0x19190 == 102800
    // memcpy size in r31; there is no high-dword rewrite in the raw asm.)
    inline void TrafficEntitySerialiser::SetPhysicsData(const CgsContainers::BitArray<KU_NUM_PHYSICS_INFO>* lpBits,
                                                  const BrnTraffic::TrafficPhysicsInfo* lpaPhysicsInfo)
    {
        CGS_ASSERT_AT(lpBits != 0, "lpBits", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 520);
        CGS_ASSERT_AT(lpaPhysicsInfo != 0, "lpaPhysicsInfo", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 521);

        // asm: ld r10,0(a2) ; std r10,0xF0(layout) -- copy all 8 bytes of *lpBits as-is. ARTIST fetches the static
        // layout again for the info block (0x82707320 calls GetStaticLayout twice).
        CGS_STATIC_ASSERT((sizeof(GetStaticLayout()->mPhysicsBits) == sizeof(*lpBits)),
                          "ARTIST traffic replay physics mask extent");
        std::memcpy(&GetStaticLayout()->mPhysicsBits, lpBits, sizeof(*lpBits));

        std::memcpy(GetStaticLayout()->maPhysicsInfo, lpaPhysicsInfo, KU_PHYSICS_INFO_TOTAL);
    }

    // @0x827073C8
    // Copy the 148-byte active-hull header for the local player into the static layout.
    inline void TrafficEntitySerialiser::SetActiveHullsForLocalPlayer(const TrafficSerialiserFrame::ActiveHullSet* lpActiveHulls)
    {
        CGS_ASSERT_AT(lpActiveHulls != 0,
            "lpActiveHulls",
                CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 557 /* ARTIST 0x827073F4 */);

        std::memcpy(&GetStaticLayout()->mActiveHullsForLocalPlayer, lpActiveHulls, sizeof(*lpActiveHulls));
    }

    // @0x82707438
    // Store luNumBonusAssets streamed-asset ids into the static layout (count at +150,
    // ids at +151..).
    inline void TrafficEntitySerialiser::SetBonusAssets(const u8* lpauBonusAssets, u32 luNumBonusAssets)
    {
        CGS_ASSERT_AT(lpauBonusAssets != 0, "lpauBonusAssets", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 572);
        CGS_ASSERT_AT(luNumBonusAssets <= KU_MAX_BONUS_STREAMED_ASSETS,
                   "luNumBonusAssets <= BrnTraffic::KU_MAX_BONUS_STREAMED_ASSETS", CGS_ARTIST_REPLAYTRAFFICSERIALISER_H, 573);

        // ARTIST 0x827074AC..0x827074D4: the buffer is fetched afresh for each store and once more for the count.
        for (u32 luAsset = 0; luAsset < luNumBonusAssets; ++luAsset)
        {
            GetStaticLayout()->maBonusAssets[luAsset] = lpauBonusAssets[luAsset];
        }
        GetStaticLayout()->muNumBonusAssets = static_cast<u8>(luNumBonusAssets);
    }

}

#undef CGS_ARTIST_REPLAYTRAFFICSERIALISER_H
