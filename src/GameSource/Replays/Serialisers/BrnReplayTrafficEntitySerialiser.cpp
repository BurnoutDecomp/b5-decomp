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
#include "rw/math/vpu/matrix44affine_operation.h"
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

    // ARTIST 0x82658D98
    void TrafficEntitySerialiser::ReadAsQuatPos(void* lpTransform)
    {
        u8 lauPacked[12];
        BaseSerialiser::Read(lauPacked, 12);

        rw::math::fpu::QuatPos lQuatPos;
        lQuatPos = QuantisedQuatPos::UnPack(lauPacked);
        *static_cast<Matrix44Affine*>(lpTransform) = rw::math::vpu::Matrix44AffineFromQuatPos(
            rw::math::vpu::QuatPos(lQuatPos.quat.x, lQuatPos.quat.y, lQuatPos.quat.z, lQuatPos.quat.w, lQuatPos.pos.X(), lQuatPos.pos.Y(), lQuatPos.pos.Z()));
    }

    // ARTIST 0x82658B50
    void TrafficEntitySerialiser::WriteAsQuatPos(const void* lpTransform)
    {
        rw::math::fpu::QuatPos lTransform;
        lTransform = rw::math::fpu::QuatPos(rw::math::vpu::QuatPosFromMatrix44Affine(*static_cast<const Matrix44Affine*>(lpTransform)));
        lTransform.pos.Y() = rw::math::fpu::Max(lTransform.pos.Y(), -900.0f);   // 0x8206CEB4, 0x82658D58..0x82658D6C

        u8 lauPacked[12];
        QuantisedQuatPos::Pack(lauPacked, lTransform);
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
        s32 liCurrentChunkLastVehicle = -1;
        s32 liCurrentChunk = -1;
        TrafficVehicleChunk* lpCurrentChunk = 0;
        TrafficBitArray::Iterator lVehicleIt;
        for (lVehicleIt = lVehicleBits.Begin(); lVehicleIt != lVehicleBits.End(); ++lVehicleIt)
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
        u8 luCountdown;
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

        s32 liCurrentChunkLastVehicle = -1;
        s32 liCurrentChunk = -1;
        TrafficVehicleChunk* lpCurrentChunk = 0;
        TrafficBitArray::Iterator lVehicleIt;
        for (lVehicleIt = lVehicleBits.Begin(); lVehicleIt != lVehicleBits.End(); ++lVehicleIt)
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
    bool TrafficEntitySerialiser::Read(const void*)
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
    bool TrafficEntitySerialiser::Write(const void*)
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

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYTRAFFICENTITYSERIALISER_FILE
