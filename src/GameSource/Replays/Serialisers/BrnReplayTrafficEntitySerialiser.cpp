// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (BrnReplays::TrafficEntitySerialiser)
//
// The traffic-entity replay serialiser: records / plays back the per-frame state of
// the whole traffic world (up to 600 vehicles in 3 chunks, their transforms, per-car
// physics info and the streamed bonus assets). Like its sibling serialisers it derives
// from BaseSerialiser and drives a fixed 251008-byte static-layout buffer.
//
// Source-of-truth ladder: every signature, branch, constant and store below is taken
// from the X360 ASM (see scratchpad postmortem packet). Highlights:
//   * Construct @0x8264C978 -> BaseSerialiser::Construct(7,0,0x14000,0x3D480,
//     "TrafficEntity",1); then `stb 0,0x5C(this)`+`stb 0,0x5D(this)` clears the two
//     trailing bool flags (mbStaticLayoutCleared, mbDeltaActive).
//   * GetStaticLayout @0x8264C710 asserts the static buffer is >= 0x3D480 and non-null,
//     then returns it (typed as TrafficEntitySerialiserStaticLayout).
//   * The per-vehicle accessors (GetVehicleData/Transform, GetPhysicsInfo) range-check
//     the index against KU_MAX_TOTAL_TRAFFIC(600) / KU_NUM_PHYSICS_INFO(25) and return
//     a pointer into the chunked static layout via the X360 address arithmetic. The read-side ones
//     are const members calling the const GetStaticLayout (ARTIST 0x82707090).
//   * ReadFrame/WriteFrame copy mVehicleUpdateBits (FastBitArray<600>) and mPhysicsBits (BitArray<25>) to
//     the stack and walk the copies: the vehicles with FastBitArray's Iterator, the physics records with
//     BitArray's GetFirstNonZeroBit / GetNextNonZeroBit.
//
// Callee declarations (BaseSerialiser, the frame structs, the Quantised packers, the
// Vehicle, ReadPhysicsInfo) live in their own TUs; included / declared here for the
// compile-only gate.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h"
#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"
#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiserFrame.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "vendor/renderware/physics/JointFrames.hpp" // QuaternionFromMatrix33
#define CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayTrafficEntitySerialiser.cpp"
#include <cstring>

namespace BrnReplays
{
    // -------------------------------------------------------------------------

    void TrafficEntitySerialiser::Construct()
    {
        // X360: ori r7,0xD480 over `lis 3` -> 0x3D480 static; `lis 1`|0x4000 -> 0x14000
        // dynamic; id 7; mode 0; "TrafficEntity"; flag 1.
        BaseSerialiser::Construct(static_cast<ESerialiserId>(7), E_CONTEXT_NORMAL,
                                 0x14000, 0x3D480, "TrafficEntity", true);
        mbStaticLayoutCleared = false;
        mbDeltaActive         = false;
    }

    TrafficEntitySerialiserStaticLayout* TrafficEntitySerialiser::GetStaticLayout()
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

    // @0x82653418
    // On the first frame after (re)start, when the static layout has not yet been
    // cleared and the static buffer exists, zero the whole layout, reset the frame's
    // bit arrays / info-valid words and mark it cleared.
    // ARTIST 0x82653418 asks for the buffer through the inline accessor (signed `cmpwi`) and fetches the layout
    // afresh for the memset, for the header's Clear (inlined: the Replay unity sees its body) and for the
    // snapshot mask (an inlined UnSetAll, `add r11,layout,0x24280 / std 0,0(r11)`).
    void TrafficEntitySerialiser::CheckStaticLayoutCleared()
    {
        if (!mbStaticLayoutCleared && GetStaticBuffer() != 0)
        {
            std::memset(GetStaticLayout(), 0, KU_STATIC_BUFFER_SIZE);

            GetStaticLayout()->Clear();
            GetStaticLayout()->mInfoValid.UnSetAll();

            mbStaticLayoutCleared = true;
        }
    }

    // The const sibling of GetStaticLayout: ARTIST holds a second copy (0x82707090, 212 B, unnamed in the export) whose
    // asserts sit on the header's lines 430 / 431 (`li r5,0x1ae / 0x1af`) with the header's relative path (string at
    // 0x820BB268), and the accessors below call it, not the first (0x8264C710) that the non-const members use.
    const TrafficEntitySerialiserStaticLayout* TrafficEntitySerialiser::GetStaticLayout() const
    {
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= static_cast<s32>(KU_STATIC_BUFFER_SIZE),
                   "Static buffer size is too small\n", CGS_ARTIST_FILE, 430);
        CGS_ASSERT_AT(GetStaticBuffer() != 0, "GetStaticBuffer()", CGS_ARTIST_FILE, 431);
        return reinterpret_cast<const TrafficEntitySerialiserStaticLayout*>(mpStaticBuffer);
    }

    // @0x82714118
    // Return the recorded physics-info record for luPhysicsInfo, range-checking the
    // index against the bit array's bound (BitArray<25>::IsBitSet inlined, CgsBitArray.h:203)
    // and asserting the bit is set.
    const BrnTraffic::TrafficPhysicsInfo* TrafficEntitySerialiser::GetPhysicsInfo(u32 luPhysicsInfo) const
    {
        const TrafficEntitySerialiserStaticLayout* lpLayout = GetStaticLayout();
        CGS_ASSERT_AT(lpLayout->mPhysicsBits.IsBitSet(luPhysicsInfo),
                   "lpFrame->mHeader.mPhysicsBits.IsBitSet( luPhysicsInfo )", CGS_ARTIST_FILE, 534);
        return &lpLayout->maPhysicsInfo[luPhysicsInfo];
    }

    // @0x82707280
    // Return the per-vehicle data record (3 bytes) for luVehicle: chunk = v/200,
    // local = v%200, address = base + 13408*chunk + 3*local + 256.
    const TrafficVehicleDataRecord* TrafficEntitySerialiser::GetVehicleData(u32 luVehicle) const
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
            "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                CGS_ARTIST_FILE, 507 /* ARTIST 0x827072AC */);


        const u8* lpBase = reinterpret_cast<const u8*>(GetStaticLayout());
        const u32 luChunk = luVehicle / KU_VEHICLES_PER_CHUNK;
        const u32 luLocal = luVehicle % KU_VEHICLES_PER_CHUNK;
        const u8* lpRecord = lpBase
                     + KU_VEHICLE_CHUNK_STRIDE * luChunk
                     + sizeof(TrafficVehicleDataRecord) * luLocal
                     + KU_OFFSET_VEHICLE_DATA;
        return reinterpret_cast<const TrafficVehicleDataRecord*>(lpRecord);
    }

    // @0x827071E8
    // Return the per-vehicle transform record (64 bytes) for luVehicle: address =
    // base + 13408*chunk + (local << 6) + 864.
    const TrafficVehicleTransformRecord* TrafficEntitySerialiser::GetVehicleTransform(u32 luVehicle) const
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
            "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                CGS_ARTIST_FILE, 476 /* ARTIST 0x82707214 */);


        const u8* lpBase = reinterpret_cast<const u8*>(GetStaticLayout());
        const u32 luChunk = luVehicle / KU_VEHICLES_PER_CHUNK;
        const u32 luLocal = luVehicle % KU_VEHICLES_PER_CHUNK;
        const u8* lpRecord = lpBase
                     + KU_VEHICLE_CHUNK_STRIDE * luChunk
                     + sizeof(TrafficVehicleTransformRecord) * luLocal
                     + KU_OFFSET_VEHICLE_TRANSFORM;
        return reinterpret_cast<const TrafficVehicleTransformRecord*>(lpRecord);
    }

    // @0x827073C8
    // Copy the 148-byte active-hull header for the local player into the static layout.
    void TrafficEntitySerialiser::SetActiveHullsForLocalPlayer(const TrafficSerialiserFrame::ActiveHullSet* lpActiveHulls)
    {
        CGS_ASSERT_AT(lpActiveHulls != 0,
            "lpActiveHulls",
                CGS_ARTIST_FILE, 557 /* ARTIST 0x827073F4 */);

        std::memcpy(&GetStaticLayout()->mActiveHullsForLocalPlayer, lpActiveHulls, sizeof(*lpActiveHulls));
    }

    // @0x82707438
    // Store luNumBonusAssets streamed-asset ids into the static layout (count at +150,
    // ids at +151..).
    void TrafficEntitySerialiser::SetBonusAssets(const u8* lpauBonusAssets, u32 luNumBonusAssets)
    {
        CGS_ASSERT_AT(lpauBonusAssets != 0, "lpauBonusAssets", CGS_ARTIST_FILE, 572);
        CGS_ASSERT_AT(luNumBonusAssets <= KU_MAX_BONUS_STREAMED_ASSETS,
                   "luNumBonusAssets <= BrnTraffic::KU_MAX_BONUS_STREAMED_ASSETS", CGS_ARTIST_FILE, 573);

        // ARTIST 0x827074AC..0x827074D4: the buffer is fetched afresh for each store and once more for the count.
        for (u32 luAsset = 0; luAsset < luNumBonusAssets; ++luAsset)
        {
            GetStaticLayout()->maBonusAssets[luAsset] = lpauBonusAssets[luAsset];
        }
        GetStaticLayout()->muNumBonusAssets = static_cast<u8>(luNumBonusAssets);
    }

    // @0x82707320
    // Store the 8-byte physics-bits word verbatim and copy the 102800-byte physics-info
    // block. The X360 does a plain `ld r10,0(a2)` / `std r10,0xF0(layout)` -- the whole
    // 64-bit *lpBits is copied unchanged. (The Hex-Rays `HIDWORD(v7) = 0x10000` is a
    // decompiler mis-model of `lis r9,1; ori r31,r9,0x9190` building the 0x19190 == 102800
    // memcpy size in r31; there is no high-dword rewrite in the raw asm.)
    void TrafficEntitySerialiser::SetPhysicsData(const CgsContainers::BitArray<KU_NUM_PHYSICS_INFO>* lpBits,
                                                  const BrnTraffic::TrafficPhysicsInfo* lpaPhysicsInfo)
    {
        CGS_ASSERT_AT(lpBits != 0, "lpBits", CGS_ARTIST_FILE, 520);
        CGS_ASSERT_AT(lpaPhysicsInfo != 0, "lpaPhysicsInfo", CGS_ARTIST_FILE, 521);

        // asm: ld r10,0(a2) ; std r10,0xF0(layout) -- copy all 8 bytes of *lpBits as-is. ARTIST fetches the static
        // layout again for the info block (0x82707320 calls GetStaticLayout twice).
        CGS_STATIC_ASSERT((sizeof(GetStaticLayout()->mPhysicsBits) == sizeof(*lpBits)),
                          "ARTIST traffic replay physics mask extent");
        std::memcpy(&GetStaticLayout()->mPhysicsBits, lpBits, sizeof(*lpBits));

        std::memcpy(GetStaticLayout()->maPhysicsInfo, lpaPhysicsInfo, KU_PHYSICS_INFO_TOTAL);
    }

    // @0x82714060
    // Record one traffic vehicle's data into the static layout. The physical-parts index
    // is -1 unless the vehicle is physical (E_FLAG_PHYSICAL == 0x08).
    void TrafficEntitySerialiser::SetVehicleData(u32 luVehicle, BrnTraffic::Vehicle* lpVehicle)
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                   "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 489);

        s32 liPhysicalPartsIndex = -1;
        if ((lpVehicle->GetFlags() & BrnTraffic::Vehicle::E_FLAG_PHYSICAL) != 0)
        {
            liPhysicalPartsIndex = static_cast<s8>(lpVehicle->GetPhysicalPartsIndex());
        }

        TrafficVehicleData::SetFromVehicle(GetVehicleData(luVehicle), lpVehicle, liPhysicalPartsIndex);
    }

    // @0x82707168
    // Copy the per-chunk transform blocks (12800 bytes each) into the three vehicle
    // chunks' transform regions.
    void TrafficEntitySerialiser::SetVehicleTransforms(const void* lpaTransforms)
    {
        CGS_ASSERT_AT(lpaTransforms != 0, "lpaTransforms", CGS_ARTIST_FILE, 457);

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

    // @0x82658D98
    // Read the packed quaternion and position, then reproduce the VMX matrix expansion.
    void TrafficEntitySerialiser::ReadAsQuatPos(void* lpTransform)
    {
        u8 lauPacked[12];
        BaseSerialiser::Read(lauPacked, 12);

        CGS_ALIGN(16) float lafUnpacked[8];
        QuantisedQuatPos::UnPack(lafUnpacked, lauPacked);

        // ARTIST 0x82658E34..B0: sqrt(2) scaling, fused diagonal and the
        // original three byte-permutation controls, including the row W lanes.
        static const CGS_ALIGN(16) f32 kSqrt2[4] =
            { 1.41421354f, 1.41421354f, 1.41421354f, 1.41421354f };
        static const CGS_ALIGN(16) u32 kX[4] = { 0x04050607, 0x10111213, 0x00010203, 0x00010203 };
        static const CGS_ALIGN(16) u32 kY[4] = { 0x00010203, 0x18191A1B, 0x00010203, 0x00010203 };
        static const CGS_ALIGN(16) u32 kZ[4] = { 0x08090A0B, 0x14151617, 0x00010203, 0x00010203 };
        const __vector4 s = __vmulfp(__lvx(lafUnpacked, 0), __lvx(kSqrt2, 0));
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        const __vector4 d = __vnmsubfp(s, s, half);
        const __vector4 p = __vmulfp(s, __vpermwi(s, 0x60));
        const __vector4 r = __vmulfp(__vspltw(s, 3), __vpermwi(s, 0x84));
        const __vector4 diagonal = __vaddfp(d, __vpermwi(d, 0x60));
        const __vector4 add = __vaddfp(p, r);
        const __vector4 sub = __vsubfp(p, r);
        const __vector4 x = __vrlimi(__vperm(diagonal, add, __lvx(kX, 0)), sub, 2, 0);
        const __vector4 y = __vrlimi(__vperm(sub, diagonal, __lvx(kY, 0)), add, 2, 3);
        const __vector4 z = __vrlimi(__vperm(add, sub, __lvx(kZ, 0)), diagonal, 2, 2);
        const __vector4 position = { lafUnpacked[4], lafUnpacked[5], lafUnpacked[6], 0.0f };
        Matrix44Affine* lpOut = static_cast<Matrix44Affine*>(lpTransform);
        __stvx(position, &lpOut->wAxis, 0);
        __stvx(x, &lpOut->xAxis, 0);
        __stvx(y, &lpOut->yAxis, 0);
        __stvx(z, &lpOut->zAxis, 0);
    }

    // @0x82658B50
    // Convert the basis to a quaternion and pack the position and orientation.
    void TrafficEntitySerialiser::WriteAsQuatPos(const void* lpTransform)
    {
        const Matrix44Affine& lrTransform = *static_cast<const Matrix44Affine*>(lpTransform);
        rw::math::vpu::Matrix33 lBasis;
        lBasis.xAxis = lrTransform.xAxis;
        lBasis.yAxis = lrTransform.yAxis;
        lBasis.zAxis = lrTransform.zAxis;
        const rw::math::vpu::Quaternion lQuat = rw::math::vpu::QuaternionFromMatrix33(lBasis, 0.0f);

        CGS_ALIGN(16) float lafScratch[8];
        lafScratch[0] = lQuat.mV.x;
        lafScratch[1] = lQuat.mV.y;
        lafScratch[2] = lQuat.mV.z;
        lafScratch[3] = lQuat.mV.w;
        lafScratch[4] = lrTransform.wAxis.mV.x;
        const f32 lfY = lrTransform.wAxis.mV.y;
        // 0x82658D58..68: fsel(y - (-900), y, -900), including unordered behavior.
        lafScratch[5] = static_cast<f32>(__fsel(lfY - (-900.0f), lfY, -900.0f));
        lafScratch[6] = lrTransform.wAxis.mV.z;

        u8 lauPacked[12];
        QuantisedQuatPos::Pack(lauPacked, lafScratch);
        BaseSerialiser::Write(lauPacked, 12);
    }

    // @0x8265DD38
    // Playback one whole frame buffer: header / bonus assets / bit arrays, then every set vehicle's transform and
    // data, every set physics-info record, then the traffic lights. No DWARF (X360-only class), so the shape is read
    // from the asm:
    //   * the vehicle and physics bit arrays are copied to the stack after they are read (0x8265DE80..0x8265DEA0 and
    //     the word at 0x80(r1)) and both loops walk the copies: the vehicle one with FastBitArray's Iterator (its
    //     inlined asserts carry CgsFastBitArray.h's lines 235 / 250 / 251 / 282 / 284 / 314 / 316), the physics one
    //     with BitArray<25>'s GetFirstNonZeroBit / GetNextNonZeroBit (the `invalid index` assert, CgsBitArray.h:203);
    //   * the vehicle loop caches the current chunk (`lpCurrentChunk`, `liCurrentChunk`) and the last vehicle number
    //     that chunk covers, reloading them only when the iterator passes it (0x8265E09C..0x8265E0F4, asserts on
    //     lines 514 / 527 / 528 of this file with the texts below).
    void TrafficEntitySerialiser::ReadFrame(TrafficEntitySerialiserStaticLayout* lpFrame, s32 liArg3)
    {
        CGS_ASSERT_AT(lpFrame != 0, "lpFrame", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 438);
        // ARTIST fires FOUR alignment asserts under the one (lpFrame & 0xF) test (0x8265DD9C..0x8265DE18; each member
        // sits on a 16-byte offset, so the compiler tests the same value four times).
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mActiveHullsForLocalPlayer) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mHeader) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 445);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mActiveHullsForLocalPlayer) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mHeader) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 447);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpFrame->maPhysicsInfo) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->maPhysicsInfo) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 449);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mTrafficLightManager) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mTrafficLightManager) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 451);

        BaseSerialiser::Read(&lpFrame->mActiveHullsForLocalPlayer, 148);
        BaseSerialiser::Read(&lpFrame->muLocalPlayerHull, 2);
        // The bonus-asset count is read with the 1-byte Read(u8&) primitive (0x8264FCF0),
        // not the general Read(_,1).
        BaseSerialiser::Read(lpFrame->muNumBonusAssets);
        BaseSerialiser::Read(lpFrame->maBonusAssets, 2);
        BaseSerialiser::Read(&lpFrame->mVehicleUpdateBits, 80);
        BaseSerialiser::Read(&lpFrame->mPhysicsBits, 8);

        typedef CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC> TrafficBitArray;
        const TrafficBitArray lVehicleBits = lpFrame->mVehicleUpdateBits;
        const CgsContainers::BitArray<KU_NUM_PHYSICS_INFO> lPhysicsBits = lpFrame->mPhysicsBits;

        // Walk the set vehicle-update bits: read each vehicle's transform then its data.
        s32 liCurrentChunk = -1;
        s32 liCurrentChunkLastVehicle = -1;
        TrafficVehicleChunk* lpCurrentChunk = 0;
        for (TrafficBitArray::Iterator lVehicleIt = lVehicleBits.Begin(); lVehicleIt != lVehicleBits.End(); ++lVehicleIt)
        {
            const s32 liVehicle = lVehicleIt.GetIndex();
            if (liVehicle > liCurrentChunkLastVehicle)
            {
                liCurrentChunk = static_cast<u32>(liVehicle) / KU_VEHICLES_PER_CHUNK;
                CGS_ASSERT_AT(liCurrentChunk < static_cast<s32>(KU_NUM_VEHICLE_CHUNKS),
                              "liCurrentChunk < (int32_t)KU_NUM_VEHICLE_CHUNKS", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 514);
                lpCurrentChunk = &lpFrame->maVehicleChunks[liCurrentChunk];
                liCurrentChunkLastVehicle = liCurrentChunk * static_cast<s32>(KU_VEHICLES_PER_CHUNK) +
                                            static_cast<s32>(KU_VEHICLES_PER_CHUNK - 1);
            }
            const s32 liLocalVehicle = liVehicle - liCurrentChunk * static_cast<s32>(KU_VEHICLES_PER_CHUNK);
            CGS_ASSERT_AT(lpCurrentChunk != 0, "lpCurrentChunk", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 527);
            CGS_ASSERT_AT(liLocalVehicle >= 0 && liLocalVehicle < static_cast<s32>(KU_MAX_TOTAL_TRAFFIC),
                          "liLocalVehicle >= 0 && liLocalVehicle < (int32_t)BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                          CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 528);
            ReadAsQuatPos(&lpCurrentChunk->maVehicleTransforms[liLocalVehicle]);
            BaseSerialiser::Read(&lpCurrentChunk->maVehicleData[liLocalVehicle], 3);
        }

        // Walk the set physics bits: read each physics-info record.
        for (s32 liInfo = lPhysicsBits.GetFirstNonZeroBit(); liInfo >= 0; liInfo = lPhysicsBits.GetNextNonZeroBit(liInfo))
        {
            ReadPhysicsInfo(&lpFrame->maPhysicsInfo[liInfo], static_cast<u8>(liInfo), liArg3);
        }

        // ARTIST 0x8265E780: only each native light's flags byte is serialized.
        BrnTraffic::TrafficLightManager& lrLights = lpFrame->mTrafficLightManager;
        for (u32 i = 0; i < BrnTraffic::KU_MAX_TRAFFIC_LIGHT_INSTANCES; ++i)
            BaseSerialiser::Read(lrLights.maLightStates[i].mxStateBits);
        u8 luCountdown = 0;
        BaseSerialiser::Read(luCountdown);
        lrLights.mbCountdownLights = luCountdown != 0;
        BaseSerialiser::Read(&lrLights.meCountdownState, 4);
    }

    // @0x8265D288
    // Record one whole frame buffer (the write mirror of ReadFrame; the chunk asserts sit on lines 347 / 361 / 362).
    void TrafficEntitySerialiser::WriteFrame(TrafficEntitySerialiserStaticLayout* lpFrame, s32 liArg3)
    {
        CGS_ASSERT_AT(lpFrame != 0, "lpFrame", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 280);
        // The X360 fires FOUR alignment asserts under the single (ptr & 0xF) != 0 guard
        // (0x8265D2EC-0x8265D368), each citing a distinct member.
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mActiveHullsForLocalPlayer) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mHeader) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 292);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mActiveHullsForLocalPlayer) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mHeader) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 294);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpFrame->maPhysicsInfo) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->maPhysicsInfo) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 296);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(&lpFrame->mTrafficLightManager) & 0xf) == 0,
                   "(reinterpret_cast<uintptr_t>(&lpFrame->mTrafficLightManager) & 0xf) == 0", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 298);

        BaseSerialiser::Write(&lpFrame->mActiveHullsForLocalPlayer, 148);
        BaseSerialiser::Write(&lpFrame->muLocalPlayerHull, 2);
        BaseSerialiser::Write(&lpFrame->muNumBonusAssets, 1);
        BaseSerialiser::Write(lpFrame->maBonusAssets, 2);
        BaseSerialiser::Write(&lpFrame->mVehicleUpdateBits, 80);
        BaseSerialiser::Write(&lpFrame->mPhysicsBits, 8);

        typedef CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC> TrafficBitArray;
        const TrafficBitArray lVehicleBits = lpFrame->mVehicleUpdateBits;
        const CgsContainers::BitArray<KU_NUM_PHYSICS_INFO> lPhysicsBits = lpFrame->mPhysicsBits;

        s32 liCurrentChunk = -1;
        s32 liCurrentChunkLastVehicle = -1;
        TrafficVehicleChunk* lpCurrentChunk = 0;
        for (TrafficBitArray::Iterator lVehicleIt = lVehicleBits.Begin(); lVehicleIt != lVehicleBits.End(); ++lVehicleIt)
        {
            const s32 liVehicle = lVehicleIt.GetIndex();
            if (liVehicle > liCurrentChunkLastVehicle)
            {
                liCurrentChunk = static_cast<u32>(liVehicle) / KU_VEHICLES_PER_CHUNK;
                CGS_ASSERT_AT(liCurrentChunk < static_cast<s32>(KU_NUM_VEHICLE_CHUNKS),
                              "liCurrentChunk < (int32_t)KU_NUM_VEHICLE_CHUNKS", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 347);
                lpCurrentChunk = &lpFrame->maVehicleChunks[liCurrentChunk];
                liCurrentChunkLastVehicle = liCurrentChunk * static_cast<s32>(KU_VEHICLES_PER_CHUNK) +
                                            static_cast<s32>(KU_VEHICLES_PER_CHUNK - 1);
            }
            const s32 liLocalVehicle = liVehicle - liCurrentChunk * static_cast<s32>(KU_VEHICLES_PER_CHUNK);
            CGS_ASSERT_AT(lpCurrentChunk != 0, "lpCurrentChunk", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 361);
            CGS_ASSERT_AT(liLocalVehicle >= 0 && liLocalVehicle < static_cast<s32>(KU_MAX_TOTAL_TRAFFIC),
                          "liLocalVehicle >= 0 && liLocalVehicle < (int32_t)BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                          CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 362);
            WriteAsQuatPos(&lpCurrentChunk->maVehicleTransforms[liLocalVehicle]);
            BaseSerialiser::Write(&lpCurrentChunk->maVehicleData[liLocalVehicle], 3);
        }

        for (s32 liInfo = lPhysicsBits.GetFirstNonZeroBit(); liInfo >= 0; liInfo = lPhysicsBits.GetNextNonZeroBit(liInfo))
        {
            WritePhysicsInfo(&lpFrame->maPhysicsInfo[liInfo], static_cast<u8>(liInfo), liArg3);
        }

        // ARTIST 0x8265DCD4: flags bytes, countdown bool and state, in that order.
        const BrnTraffic::TrafficLightManager& lrLights = lpFrame->mTrafficLightManager;
        for (u32 i = 0; i < BrnTraffic::KU_MAX_TRAFFIC_LIGHT_INSTANCES; ++i)
            BaseSerialiser::Write(&lrLights.maLightStates[i].mxStateBits, 1);
        BaseSerialiser::Write(&lrLights.mbCountdownLights, 1);
        BaseSerialiser::Write(&lrLights.meCountdownState, 4);
    }

    // ARTIST 0x8265F2D8 / 0x8265F4E8: the class has no DWARF (X360-only), so the shape is read from the asm.
    // Both return Unlock()'s bool untouched. The mode tests are the BaseSerialiser accessors (each one a
    // materialised `li 0 / li 1 / clrlwi / cmplwi` bool in the asm), the `lbz 0x50` flag is IsKeyFrame()
    // (the member at +0x50; the earlier mbAllowStreaming reads here were the wrong byte, +0x5A), and
    // ARTIST calls GetStaticLayout() afresh for every use of the buffer (nothing is cached in a local).
    bool TrafficEntitySerialiser::Read()
    {
        Lock();
        CGS_ASSERT_AT(GetStaticLayout() != 0, "GetStaticLayout()", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 138);

        // 0x8265F31C..0x8265F39C: a key frame while playing clears the previous physics mask.
        if (!IsPreparing() && !IsRestoring() && IsKeyFrame() && IsPlaying())
        {
            GetStaticLayout()->mInfoValid.UnSetAll();
        }

        // 0x8265F3A0..0x8265F4D4: the frame is read in E_MODE_PLAYING only; every other mode drops the delta chain.
        if (!IsStalled() && !IsPreparing() && !IsRestoring() && IsPlaying())
        {
            if (mbDeltaActive || IsKeyFrame())
            {
                if (IsKeyFrame())
                {
                    mbDeltaActive = true;
                }
                ReadFrame(GetStaticLayout(), 0);
                std::memcpy(&GetStaticLayout()->mInfoValid, &GetStaticLayout()->mPhysicsBits,
                            sizeof(GetStaticLayout()->mInfoValid));
                std::memcpy(GetStaticLayout()->maPreviousPhysicsInfo, GetStaticLayout()->maPhysicsInfo,
                            KU_PHYSICS_INFO_TOTAL);
            }
        }
        else
        {
            mbDeltaActive = false;
        }

        return Unlock();
    }

    // @0x8265F4E8
    // Top-level record dispatch (the write mirror of Read).
    bool TrafficEntitySerialiser::Write()
    {
        Lock();
        CGS_ASSERT_AT(GetStaticLayout() != 0, "GetStaticLayout()", CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE, 228);

        // The buffer test is signed (`cmpwi`): ARTIST reads the pointer through the inline GetStaticBuffer().
        if (GetStaticBuffer() != 0)
        {
            if (IsRecording())
            {
                if (IsKeyFrame())
                {
                    GetStaticLayout()->mInfoValid.UnSetAll();
                }
                WriteFrame(GetStaticLayout(), 0);
                std::memcpy(&GetStaticLayout()->mInfoValid, &GetStaticLayout()->mPhysicsBits,
                            sizeof(GetStaticLayout()->mInfoValid));
                std::memcpy(GetStaticLayout()->maPreviousPhysicsInfo, GetStaticLayout()->maPhysicsInfo,
                            KU_PHYSICS_INFO_TOTAL);
            }
        }

        return Unlock();
    }

    // KF_HEADLIGHT_ON_THRESHOLD -- flt_820BA62C (0.5) the headlight warmth is compared
    // against (`fcmpu; blt` skips the OR when warmth < 0.5).
    static const f32 KF_HEADLIGHT_ON_THRESHOLD = 0.5f;

    // @0x82713E38
    // Populate the 3-byte replay record from a live traffic vehicle. Every store, branch
    // and constant below is taken store-for-store from the X360 ASM:
    //   record[0] = muVehicleType  (`lbz r11,0(r31); stb r11,0(r29)` -- vehicle BYTE 0)
    //   record[2] = liPhysicalPartsIndex (`stb r28,2(r29)`)
    //   record[1] = packed light/effect flags, built bit-by-bit (starts 0).
    // ARTIST reads the light and alarm bits through their inlined checked Vehicle predicates.
    void TrafficVehicleData::SetFromVehicle(TrafficVehicleDataRecord* lpRecord,
                                            const BrnTraffic::Vehicle* lpVehicle,
                                            s32 liPhysicalPartsIndex)
    {
        // Leading asserts (asm 0x82713E5C / 0x82713E88 / 0x82713EC4).
        CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", CGS_ARTIST_FILE, 380);
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 381);

        // record[0] = vehicle type byte (`lbz 0(r31); stb 0(r29)`), NOT the flags byte.
        lpRecord->muVehicleType = lpVehicle->GetVehicleType();

        // a3 != -1 && !lpVehicle->IsPhysical()  ->  assert (asm 0x82713EEC-0x82713EFC).
        if (liPhysicalPartsIndex != -1)
        {
            CGS_ASSERT_AT(lpVehicle->IsPhysical(),
                       "liPhysicsIndex == -1 || lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 385);
        }

        // record[2] = physical-parts index; record[1] starts cleared.
        lpRecord->miPhysicsIndex = static_cast<s8>(liPhysicalPartsIndex);
        lpRecord->muFlags = 0;

        // Bit 0x01: headlights on when warmth >= 0.5 (flt_820BA62C; `fcmpu; blt`).
        if (lpVehicle->GetHeadlightWarmth() >= KF_HEADLIGHT_ON_THRESHOLD)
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
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE
