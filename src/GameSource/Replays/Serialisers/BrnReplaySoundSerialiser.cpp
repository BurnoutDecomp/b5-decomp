// BrnReplays::SoundSerialiser -- the sound replay serialiser channel. Reconstructed from
// BURNOUT_X360_ARTIST.XEX. Records / plays back the per-frame sound world (collisions,
// scrapes, traffic-entity sound sources) into the SoundSerialiserStaticLayout via the shared
// BaseSerialiser stream primitives. Every branch, offset and constant below is taken from the
// X360 ASM; the static layout's arrays and frames are typed in BrnReplaySoundSerialiserStaticLayout.h
// and BrnReplaySoundSerialiserFrame.h. See BrnReplaySoundSerialiser.h for the address map.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplaySoundSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplaySoundSerialiser.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplaySoundSerialiser.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"
#include "vendor/renderware/physics/JointFrames.hpp"   // rw::math::vpu::QuaternionFromMatrix33 (WriteAsQuatPos)

#include <cstring>

namespace BrnReplays
{
    // ARTIST8264C9F8: configure sound channel9 and its two0xF00 buffers,
    // then reset only the two genuine derived fields.
    void SoundSerialiser::Construct()
    {
        BaseSerialiser::Construct(static_cast<ESerialiserId>(9), E_CONTEXT_NORMAL,
                                 0xF00, 0xF00, "Sound", true);
        mfAccumulatedFrameTime = 0.0f;
        mbExtraFlag = false;
    }

    // ICF-folded into ARTIST's shared blr 0x8284CB38 (see the declaration).
    void SoundSerialiser::Destruct()
    {
    }

    // @ 0x82682340 -- return the serialiser's static buffer viewed as the structured
    // SoundSerialiser static layout (asserting the buffer is large enough).
    SoundSerialiserStaticLayout* SoundSerialiser::GetStaticLayout()
    {
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= SoundSerialiserStaticLayout::KI_MIN_STATIC_BUFFER_SIZE, "Static buffer size is too small\n", CGS_ARTIST_FILE, 294);

        return reinterpret_cast<SoundSerialiserStaticLayout*>(GetStaticBuffer());
    }

    // @ 0x82695AC8 -- append one collision record (224 bytes) at index GetNumCollisions() into
    // the static layout's collision array (record base +0, stride 224), then bump the count.
    SoundSerialiserStaticLayout* SoundSerialiser::AddCollision(const void* lpCollision)
    {
        CGS_ASSERT_AT(GetNumCollisions() >= 0,
            "GetNumCollisions() >= 0",
                CGS_ARTIST_FILE, 375 /* ARTIST 0x82695AFC */);

        CGS_ASSERT_AT(GetNumCollisions() < SoundSerialiserStaticLayout::KI_MAX_COLLISIONS,
            "GetNumCollisions() < SoundSerialiserStaticLayout::KI_MAX_COLLISIONS",
                CGS_ARTIST_FILE, 376 /* ARTIST 0x82695B2C */);


        const s32 liIndex = GetStaticLayout()->GetNumCollisions();

        u8* lpDest = reinterpret_cast<u8*>(GetStaticLayout())
                   + SoundSerialiserStaticLayout::KU_COLLISION_STRIDE * liIndex;
        std::memcpy(lpDest, lpCollision, SoundSerialiserStaticLayout::KU_COLLISION_STRIDE);

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->miNumCollisions;
        return lpResult;
    }

    // @ 0x826959B8 -- append one scrape (a ScrapeInfo, copied as ARTIST's 48-byte doubleword loop at
    // 0x82695A74) into the scrape array (base +0x710, stride 48), plus its position into the parallel
    // position array (base +0x7D0, stride 16; the vector arrives in v1 and is stored with one stvx128),
    // then bump the count.
    SoundSerialiserStaticLayout* SoundSerialiser::AddScrape(const BrnSound::Logic::Collision::ScrapeInfo& lrScrape, ::Vector3 lvPosition)
    {
        CGS_ASSERT_AT(GetNumScrapes() >= 0, "GetNumScrapes() >= 0", CGS_ARTIST_FILE, 317);
        CGS_ASSERT_AT(GetNumScrapes() < SoundSerialiserStaticLayout::KI_MAX_SCRAPES,
                   "GetNumScrapes() < SoundSerialiserStaticLayout::KI_MAX_SCRAPES", CGS_ARTIST_FILE, 318);

        const s32 liIndex = GetStaticLayout()->GetNumScrapes();

        GetStaticLayout()->maScrapes[liIndex] = lrScrape;
        GetStaticLayout()->maScrapePositions[liIndex] = lvPosition;

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->miNumScrapes;
        return lpResult;
    }

    // @ 0x82695B88 -- append one traffic entity into the current frame's entity array (frame +0, stride
    // 0x50, so +0xA30 of the layout), reset that entity's state float (+0xC18, stride 12) to 0.0, then
    // bump the frame's count. The entity is the DWARF TrafficSoundEntity (BrnTrafficSoundInterfaces.h:46):
    // ARTIST copies it member by member (0x82695C1C..0x82695CA4), the form of its implicit operator=.
    SoundSerialiserStaticLayout* SoundSerialiser::AddTrafficEntity(const BrnTraffic::BrnTrafficIO::TrafficSoundEntity& lrEntity)
    {
        CGS_ASSERT_AT(GetNumTrafficEntities() >= 0, "GetNumTrafficEntities() >= 0", CGS_ARTIST_FILE, 411);
        CGS_ASSERT_AT(GetNumTrafficEntities() < SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES,
                   "GetNumTrafficEntities() < SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES", CGS_ARTIST_FILE, 412);

        const s32 liIndex = GetStaticLayout()->GetNumTrafficEntities();

        GetStaticLayout()->mCurrentFrame.maTrafficEntities[liIndex] = lrEntity;
        GetStaticLayout()->mCurrentFrame.maTrafficEntityStates[liIndex].mfDriftFactor = 0.0f;

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->mCurrentFrame.miNumTrafficEntities;
        return lpResult;
    }

    // @ 0x82682488 -- find the per-entity state record of the traffic entity whose recorded id (the
    // entity's mEntityId, +0x40) matches luEntityId. Linear scan of the current frame's entities;
    // returns null when the count is <= 0 or nothing matches.
    SoundSerialiserTrafficEntityState* SoundSerialiser::GetTrafficEnt(u32 luEntityId)
    {
        for (s32 liIndex = 0; liIndex < GetStaticLayout()->GetNumTrafficEntities(); ++liIndex)
        {
            if (GetStaticLayout()->mCurrentFrame.maTrafficEntities[liIndex].mEntityId == luEntityId)
            {
                return &GetStaticLayout()->mCurrentFrame.maTrafficEntityStates[liIndex];
            }
        }

        return 0;
    }

    // @ 0x826534E0 -- read a 12-byte quantised quat+pos record off the stream, unpack it
    // (working set: quat x/y/z/w @[0..3], position @[4..6]) and expand it into the 64-byte
    // destination transform: three rotation rows @+0/+0x10/+0x20 + the position row @+0x30
    // (the asm stores pos.w = 0 explicitly: `stw r10=0, var_34`).
    //
    // RECONSTRUCTED 2026-08-25 wave 4 (was "grounded as copy" -- half the destination was
    // never written and the rotation build was absent). The 29-instruction VMX body is the
    // SAME quat->matrix idiom as the committed rw::physics::Quaternion::UnitQuaternionToMatrix
    // (vendor Quaternion.cpp) and PropSerialiserFrame::GetPropTransform @0x822BB920: Q = q *
    // gSqrt2s, diagonals via vnmsubfp (0.5 - Q^2) + the .yzxx fold, cross terms Q*Q.yzxx +/-
    // Qw*Q.zxyx, rows routed through the SAME perm constants unk_82CDA3D0/450/410 + vrlimi128
    // mask=2 rotates 0/3/2 (dumped + decoded; the nine terms below are verbatim the committed
    // vendor body's). No normalise -- the console assumes the stored quaternion is unit and
    // never writes back (same as GetPropTransform).
    //
    // ROW-W NOTE (the PropSerialiserFrame precedent, applied identically): the console's three
    // full stvx128 row stores leave each basis row's w lane holding a permute LEFTOVER
    // (decoded: row0.w=m22, row1.w=Dx, row2.w=Sx). No consumer reads those lanes; reproducing
    // indeterminate-looking junk hides bugs, so they are written as a determinate 0.0f --
    // deliberately not byte-identical in the three pad lanes, identical in every consumed lane.
    void SoundSerialiser::ReadAsQuatPos(void* lpTransform)
    {
        float lafUnpacked[8];
        QuantisedQuatPos::Read(this, lafUnpacked);

        const f32 lfX = lafUnpacked[0], lfY = lafUnpacked[1];
        const f32 lfZ = lafUnpacked[2], lfW = lafUnpacked[3];

        const f32 lfXY = 2.0f * lfX * lfY, lfYZ = 2.0f * lfY * lfZ, lfZX = 2.0f * lfZ * lfX;
        const f32 lfWX = 2.0f * lfW * lfX, lfWY = 2.0f * lfW * lfY, lfWZ = 2.0f * lfW * lfZ;
        const f32 lfXX = 2.0f * lfX * lfX, lfYY = 2.0f * lfY * lfY, lfZZ = 2.0f * lfZ * lfZ;

        f32* lpDst = static_cast<f32*>(lpTransform);
        lpDst[0]  = 1.0f - lfYY - lfZZ;   // row0 (stvx128 -> dst+0x00)
        lpDst[1]  = lfXY + lfWZ;
        lpDst[2]  = lfZX - lfWY;
        lpDst[3]  = 0.0f;                 // ROW-W note above
        lpDst[4]  = lfXY - lfWZ;          // row1 (-> dst+0x10)
        lpDst[5]  = 1.0f - lfXX - lfZZ;
        lpDst[6]  = lfYZ + lfWX;
        lpDst[7]  = 0.0f;
        lpDst[8]  = lfZX + lfWY;          // row2 (-> dst+0x20)
        lpDst[9]  = lfYZ - lfWX;
        lpDst[10] = 1.0f - lfXX - lfYY;
        lpDst[11] = 0.0f;
        lpDst[12] = lafUnpacked[4];       // position row (-> dst+0x30)
        lpDst[13] = lafUnpacked[5];
        lpDst[14] = lafUnpacked[6];
        lpDst[15] = 0.0f;                 // the asm's explicit zero store
    }

    // @ 0x82658EC8 -- derive the quaternion from the 64-byte source transform's three basis
    // rows and pack {quat, position} into the 12-byte quantised record.
    //
    // RECONSTRUCTED 2026-08-25 wave 4 (was "grounded as copy" -- the derivation was absent and
    // the first two ROWS were passed where the quat belongs). The console's matrix->quaternion
    // block (diagonal splats vxor'd with the gQuatFromMat_{x,y,z}Signs masks
    // unk_8327F120/F100/F0F0, all-four-candidates + vrsqrtefp + 2 Newton-Raphson + vsel
    // cascade) IS rw::math::vpu::QuaternionFromMatrix33 -- the committed helper recovered from
    // the LegacySrc rwmath headers (JointFrames.hpp; see the PropSerialiserFrame
    // wQ2_owner banner for the full instruction-level identification, done once for the
    // identical Write{Prop,Part} inline). Called here exactly as WriteProp does; epsilon 0.0f
    // (lane 0 of unk_8201444C). The sqrt de-optimisation is the SDK's own scalar twin.
    void SoundSerialiser::WriteAsQuatPos(const void* lpTransform)
    {
        const f32* lpSrc = static_cast<const f32*>(lpTransform);

        rw::math::vpu::Matrix33 lBasis;
        lBasis.xAxis.mV.x = lpSrc[0];  lBasis.xAxis.mV.y = lpSrc[1];  lBasis.xAxis.mV.z = lpSrc[2];
        lBasis.yAxis.mV.x = lpSrc[4];  lBasis.yAxis.mV.y = lpSrc[5];  lBasis.yAxis.mV.z = lpSrc[6];
        lBasis.zAxis.mV.x = lpSrc[8];  lBasis.zAxis.mV.y = lpSrc[9];  lBasis.zAxis.mV.z = lpSrc[10];

        const rw::math::vpu::Quaternion lQuat =
            rw::math::vpu::QuaternionFromMatrix33(lBasis, 0.0f);

        float lafScratch[8];
        lafScratch[0] = lQuat.x;
        lafScratch[1] = lQuat.y;
        lafScratch[2] = lQuat.z;
        lafScratch[3] = lQuat.w;
        lafScratch[4] = lpSrc[12];   // position (src+0x30)
        lafScratch[5] = lpSrc[13];
        lafScratch[6] = lpSrc[14];
        lafScratch[7] = 0.0f;        // unused tail lane of the working set
        QuantisedQuatPos::Write(this, lafScratch);
    }

    // @ 0x82653608 -- playback one traffic entity key-frame record: the quat+pos transform, then
    // the id word, the speed float, the entity index half and the vehicle-class byte, then a packed
    // bit-byte expanded into the four flag bools, then the alarm-type byte.
    void SoundSerialiser::ReadKeyFrame(BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpEntity)
    {
        ReadAsQuatPos(&lpEntity->mLocalTransform);
        BaseSerialiser::Read(&lpEntity->mEntityId, 4);
        BaseSerialiser::Read(lpEntity->mfSpeed);
        BaseSerialiser::Read(&lpEntity->mu16EntityIndex, 2);
        BaseSerialiser::Read(lpEntity->muVehicleClass);

        u8 luFlags;
        BaseSerialiser::Read(luFlags);
        lpEntity->mbIsEngineOn = (luFlags & 1) != 0;
        lpEntity->mbIsHooting  = ((luFlags >> 1) & 1) != 0;
        lpEntity->mbIsCrashed  = ((luFlags >> 2) & 1) != 0;
        lpEntity->mbIsPhysical = ((luFlags >> 3) & 1) != 0;

        BaseSerialiser::Read(lpEntity->muAlarmType);
    }

    // @ 0x826594E8 -- record one traffic entity key-frame record (write mirror of ReadKeyFrame):
    // the quat+pos transform, the id / speed / index / class fields, the four flag bools packed into
    // one byte (four bits, no 0x10 sentinel), and the alarm-type byte.
    void SoundSerialiser::WriteKeyFrame(BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpEntity)
    {
        WriteAsQuatPos(&lpEntity->mLocalTransform);
        BaseSerialiser::Write(&lpEntity->mEntityId, 4);
        BaseSerialiser::Write(lpEntity->mfSpeed);
        BaseSerialiser::Write(&lpEntity->mu16EntityIndex, 2);
        BaseSerialiser::Write(lpEntity->muVehicleClass);

        u8 luFlags = 0;
        luFlags = static_cast<u8>((luFlags << 1) | (lpEntity->mbIsPhysical ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpEntity->mbIsCrashed ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpEntity->mbIsHooting ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpEntity->mbIsEngineOn ? 1 : 0));
        BaseSerialiser::Write(luFlags);

        BaseSerialiser::Write(lpEntity->muAlarmType);
    }

    // @ 0x826536C0 -- playback one delta-compressed update frame. When the per-record flag byte
    // has bit4 (0x10) set the entity is a full key-frame read; otherwise it is copied from the last
    // key frame's entity and its position row is advanced by its speed over the accumulated time. The
    // low four flag bits are always unpacked into the entity's four flag bools.
    void SoundSerialiser::ReadUpdateFrame(s32 liIndex, SoundSerialiserFrame* lpCurrent, SoundSerialiserFrame* lpPrevious)
    {
        BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpDest = &lpCurrent->maTrafficEntities[liIndex];
        const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpPrev = &lpPrevious->maTrafficEntities[liIndex];

        // The last key frame's traffic-entity count.
        CGS_ASSERT_AT(lpPrevious->miNumTrafficEntities >= 0 && lpPrevious->miNumTrafficEntities <= SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES,
                   "SoundSerialiser: Invalid number of traffic entities last key frame when decompressing replay data.", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 425);

        // ARTIST keeps the flag byte in r28 across the Read calls of the full-record arm (lbz r28 at
        // 0x82653724, tested at 0x82653728 and unpacked at 0x82653864..0x82653880), so it is a value copy
        // of the byte the stream wrote, not the stack slot itself.
        u8 lu8Flags;
        BaseSerialiser::Read(lu8Flags);
        const u8 luFlags = lu8Flags;

        if ((luFlags & 0x10) != 0)
        {
            ReadAsQuatPos(&lpDest->mLocalTransform);
            BaseSerialiser::Read(&lpDest->mEntityId, 4);
            BaseSerialiser::Read(lpDest->mfSpeed);
            BaseSerialiser::Read(&lpDest->mu16EntityIndex, 2);
            BaseSerialiser::Read(lpDest->muVehicleClass);
            BaseSerialiser::Read(lpDest->muAlarmType);
        }
        else
        {
            // Reconstruct from the previous frame's entity: the member-wise copy, then the position row
            // OVERWRITTEN with the extrapolation the asm computes:
            //     destRow3 = prevRow3 + prevRow2 * splat(prev.mfSpeed) * splat(this->mfAccumulatedFrameTime)
            // (position += direction * speed * dt). ARTIST reads the direction row, the speed and the time
            // step and builds both splats BEFORE its first store into the destination (0x82653788..0x826537BC)
            // and adds the previous position row only after the last byte of the copy (lvx128 0x82653858,
            // vmaddfp 0x8265385C, stvx128 0x82653860), hence the scaled motion is a value of its own.
            const rw::math::vpu::Vector3 lMotion = Mult(Mult(lpPrev->mLocalTransform.zAxis, lpPrev->mfSpeed), mfAccumulatedFrameTime);
            *lpDest = *lpPrev;
            lpDest->mLocalTransform.wAxis = lMotion + lpPrev->mLocalTransform.wAxis;
        }

        // Always overwrite the four flag bools from the flag byte.
        lpDest->mbIsEngineOn = (luFlags & 1) != 0;
        lpDest->mbIsHooting  = (luFlags & 2) != 0;
        lpDest->mbIsCrashed  = (luFlags & 4) != 0;
        lpDest->mbIsPhysical = (luFlags & 8) != 0;
    }

    // @ 0x826595D0 -- record one traffic-entity UPDATE frame (delta path of Write). A leading
    // flag byte records which fields changed vs. the key frame; only when the entity changed is
    // the full record streamed. Mirrors WriteKeyFrame field-for-field.
    s32 SoundSerialiser::WriteUpdateFrame(s32 liEntity, SoundSerialiserFrame* lpCurrentFrame, SoundSerialiserFrame* lpKeyFrame)
    {
        BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpCurrent = &lpCurrentFrame->maTrafficEntities[liEntity];
        BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpKey = &lpKeyFrame->maTrafficEntities[liEntity];

        // The key frame's recorded traffic-entity count, read again for the compare below
        // (ARTIST 0x826595F0 / 0x82659630 load it twice; the assert's range test is signed, cmpwi 0 / 6).
        CGS_ASSERT_AT(lpKeyFrame->miNumTrafficEntities >= 0 && lpKeyFrame->miNumTrafficEntities <= 6,
                   "SoundSerialiser: Invalid number of traffic entities last key frame when compressing replay data.", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 384);

        // Changed vs. key frame: this entity did not exist in the key frame (liEntity >= count),
        // or its id word (+0x40) differs, or its entity index (+0x48) differs.
        u8 luChanged = 0;
        if (liEntity >= lpKeyFrame->miNumTrafficEntities ||
            lpCurrent->mEntityId != lpKey->mEntityId ||
            lpCurrent->mu16EntityIndex != lpKey->mu16EntityIndex)
        {
            luChanged = 1;
        }

        // Pack the per-field change mask into a single byte:
        //   bit0=engine on bit1=hooting bit2=crashed bit3=physical bit4=(changed!=0).
        u8 luFlags = static_cast<u8>(((luChanged != 0 ? 1 : 0) << 1) | (lpCurrent->mbIsPhysical ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpCurrent->mbIsCrashed ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpCurrent->mbIsHooting ? 1 : 0));
        luFlags = static_cast<u8>((luFlags << 1) | (lpCurrent->mbIsEngineOn ? 1 : 0));

        s32 liResult = BaseSerialiser::Write(luFlags);
        if (luChanged != 0)
        {
            WriteAsQuatPos(&lpCurrent->mLocalTransform);
            BaseSerialiser::Write(&lpCurrent->mEntityId, 4);
            BaseSerialiser::Write(lpCurrent->mfSpeed);
            BaseSerialiser::Write(&lpCurrent->mu16EntityIndex, 2);
            BaseSerialiser::Write(lpCurrent->muVehicleClass);
            liResult = BaseSerialiser::Write(lpCurrent->muAlarmType);
        }
        return liResult;
    }

    // @ 0x826590E0 -- playback: deserialise a whole sound frame from the replay stream into
    // lpStatic. The collision array is OutputCollision, the scrape array ScrapeInfo and the traffic
    // entities the current SoundSerialiserFrame (see BrnReplaySoundSerialiserStaticLayout.h).
    bool SoundSerialiser::Read(SoundSerialiserStaticLayout* lpStatic)
    {
        Lock();
        CGS_ASSERT_AT(lpStatic != 0, "lpStatic", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 71);

        lpStatic->mEventQueue.Construct();

        // ARTIST 0x82659138..0x82659184: IsStalled() / IsPreparing() / IsRestoring() each tested
        // through its materialised bool, all three leaving to the same block.
        if (IsStalled() || IsPreparing() || IsRestoring())
        {
            if (IsKeyFrame())
            {
                mbExtraFlag = false;
            }
            return Unlock();
        }

        if (!mbExtraFlag && !IsKeyFrame())
        {
            return Unlock();
        }

        // --- delta-time seed (the current frame's time step) ---
        if (IsKeyFrame())
        {
            mbExtraFlag = true;
            Read(lpStatic->mCurrentFrame.mfTimeStep);
        }
        else
        {
            lpStatic->mCurrentFrame.mfTimeStep = lpStatic->mLastKeyFrame.mfTimeStep;
        }
        mfAccumulatedFrameTime += lpStatic->mCurrentFrame.mfTimeStep;   // += the serialised blob frame delta (this+0x5C, NOT mfTime@+0x54)

        ReadVariableQueue(&lpStatic->mEventQueue);
        Read(lpStatic->mfA24);

        // --- collisions ---
        Read(&lpStatic->miNumCollisions, 4);
        const s32 liNumCollisions = lpStatic->miNumCollisions;
        for (s32 liCollision = 0; liCollision < liNumCollisions; ++liCollision)
        {
            BrnSound::Logic::Collision::OutputCollision& lrCollision = lpStatic->maCollisions[liCollision];
            Read(&lrCollision.maEntityID[0], 4);
            Read(&lrCollision.maEntityID[1], 4);
            Read(&lrCollision.mBinKey, 8);
            Read(&lrCollision.meAction, 4);
            Read(&lrCollision.meBankType, 4);
            Read(&lrCollision.meFatality, 4);
            Read(&lrCollision.mePipeline, 4);
            Read(&lrCollision.meSize, 4);
            Read(lrCollision.mfPriority);
            Read(&lrCollision.mNormalizedImpulse, 16);
            Read(&lrCollision.mPosition, 16);
            lrCollision.miSampleID = 0;
            lrCollision.mScrapeInfo = BrnSound::Logic::Collision::ScrapeInfo();
        }

        // --- scrapes ---
        Read(&lpStatic->miNumScrapes, 4);
        const s32 liNumScrapes = lpStatic->miNumScrapes;
        for (s32 liScrape = 0; liScrape < liNumScrapes; ++liScrape)
        {
            BrnSound::Logic::Collision::ScrapeInfo& lrScrape = lpStatic->maScrapes[liScrape];
            Read(&lrScrape.mCollisionTagB, 4);
            Read(&lrScrape.mEntityIdA, 4);
            Read(&lrScrape.mEntityIdB, 4);
            Read(&lrScrape.meOrientation, 4);
            Read(lrScrape.mfIntensity);
            lrScrape.mbValid = true;
            Read(&lpStatic->maScrapePositions[liScrape], 16);
        }

        // --- traffic entities ---
        Read(&lpStatic->mCurrentFrame.miNumTrafficEntities, 4);
        const s32 liNumTraffic = lpStatic->mCurrentFrame.miNumTrafficEntities;

        if (IsKeyFrame())
        {
            for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
            {
                ReadKeyFrame(&lpStatic->mCurrentFrame.maTrafficEntities[liEntity]);
            }
        }
        else
        {
            for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
            {
                ReadUpdateFrame(liEntity, &lpStatic->mCurrentFrame, &lpStatic->mLastKeyFrame);
            }
        }

        // --- per-entity state (gated by the entity's mbIsPhysical, then the packed flag byte and a float) ---
        for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
        {
            BrnTraffic::BrnTrafficIO::TrafficSoundEntity& lrEntity = lpStatic->mCurrentFrame.maTrafficEntities[liEntity];
            SoundSerialiserTrafficEntityState&            lrState  = lpStatic->mCurrentFrame.maTrafficEntityStates[liEntity];
            if (lrEntity.mbIsPhysical)
            {
                u8 luBits;
                Read(luBits);
                for (s32 liFlag = 0; liFlag < 4; ++liFlag)
                {
                    lrState.mabIsOnGround[liFlag] = (luBits & (1 << liFlag)) != 0;
                }
                lrState.mbIsCrashing = (luBits & 0x10) != 0;
                Read(lrState.mfDriftFactor);
            }
        }

        if (IsKeyFrame())
        {
            lpStatic->mLastKeyFrame = lpStatic->mCurrentFrame;
            mfAccumulatedFrameTime = 0.0f;   // stfs 0x5C (key-frame reset)
        }

        return Unlock();
    }

    // @ 0x8265BDD0 -- record: serialise a whole sound frame out of lpStatic. Runs only for the
    // recording family (modes {1,2,3}) with a non-null static layout.
    bool SoundSerialiser::Write(SoundSerialiserStaticLayout* lpStatic)
    {
        Lock();
        if (lpStatic && IsRecording())
        {
            if (IsKeyFrame())
            {
                Write(lpStatic->mCurrentFrame.mfTimeStep);
            }
            mfAccumulatedFrameTime += lpStatic->mCurrentFrame.mfTimeStep;   // += the serialised blob frame delta (this+0x5C, NOT mfTime@+0x54)
            WriteVariableQueue(&lpStatic->mEventQueue);
            Write(lpStatic->mfA24);

            // --- collisions ---
            s32 liCount = lpStatic->miNumCollisions;
            CGS_ASSERT_AT(liCount >= 0 && liCount <= SoundSerialiserStaticLayout::KI_MAX_COLLISIONS,
                       "SoundSerialiser: Invalid number of collisions when compressing replay data.", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 238);
            BaseSerialiser::Write(&liCount, 4);
            // ARTIST 0x8265BEAC re-reads the count from its stack slot after Write(&liCount, 4) and counts
            // the loop down from that copy (0x8265BF68..0x8265BF74): the trip count is its own local.
            const s32 liNumCollisions = liCount;
            for (s32 liCollision = 0; liCollision < liNumCollisions; ++liCollision)
            {
                BrnSound::Logic::Collision::OutputCollision& lrCollision = lpStatic->maCollisions[liCollision];
                BaseSerialiser::Write(&lrCollision.maEntityID[0], 4);
                BaseSerialiser::Write(&lrCollision.maEntityID[1], 4);
                BaseSerialiser::Write(&lrCollision.mBinKey, 8);
                BaseSerialiser::Write(&lrCollision.meAction, 4);
                BaseSerialiser::Write(&lrCollision.meBankType, 4);
                BaseSerialiser::Write(&lrCollision.meFatality, 4);
                BaseSerialiser::Write(&lrCollision.mePipeline, 4);
                BaseSerialiser::Write(&lrCollision.meSize, 4);
                BaseSerialiser::Write(lrCollision.mfPriority);
                BaseSerialiser::Write(&lrCollision.mNormalizedImpulse, 16);
                BaseSerialiser::Write(&lrCollision.mPosition, 16);
            }

            // --- scrapes ---
            liCount = lpStatic->miNumScrapes;
            CGS_ASSERT_AT(liCount >= 0 && liCount <= SoundSerialiserStaticLayout::KI_MAX_SCRAPES,
                       "SoundSerialiser: Invalid number of scrapes when compressing replay data.", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 261);
            BaseSerialiser::Write(&liCount, 4);
            const s32 liNumScrapes = liCount;   // ARTIST 0x8265BFBC: same slot re-read
            for (s32 liScrape = 0; liScrape < liNumScrapes; ++liScrape)
            {
                BrnSound::Logic::Collision::ScrapeInfo& lrScrape = lpStatic->maScrapes[liScrape];
                BaseSerialiser::Write(&lrScrape.mCollisionTagB, 4);
                BaseSerialiser::Write(&lrScrape.mEntityIdA, 4);
                BaseSerialiser::Write(&lrScrape.mEntityIdB, 4);
                BaseSerialiser::Write(&lrScrape.meOrientation, 4);
                BaseSerialiser::Write(lrScrape.mfIntensity);
                BaseSerialiser::Write(&lpStatic->maScrapePositions[liScrape], 16);
            }

            // --- traffic entities ---
            liCount = lpStatic->mCurrentFrame.miNumTrafficEntities;
            CGS_ASSERT_AT(liCount >= 0 && liCount <= static_cast<s32>(SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES),
                       "SoundSerialiser: Invalid number of traffic entities when compressing replay data.", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE, 279);
            BaseSerialiser::Write(&liCount, 4);
            const s32 liNumTraffic = liCount;   // ARTIST 0x8265C088: same slot re-read

            if (IsKeyFrame())
            {
                for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
                {
                    WriteKeyFrame(&lpStatic->mCurrentFrame.maTrafficEntities[liEntity]);
                }
            }
            else
            {
                for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
                {
                    WriteUpdateFrame(liEntity, &lpStatic->mCurrentFrame, &lpStatic->mLastKeyFrame);
                }
            }

            // Trailing per-entity pack (runs for BOTH the key-frame and update path): for each entity
            // whose mbIsPhysical is set, the four flags are packed high lane first, the crash flag goes to
            // bit 4, then the byte and the state's float are written.
            for (s32 liEntity = 0; liEntity < liNumTraffic; ++liEntity)
            {
                BrnTraffic::BrnTrafficIO::TrafficSoundEntity& lrEntity = lpStatic->mCurrentFrame.maTrafficEntities[liEntity];
                SoundSerialiserTrafficEntityState&            lrState  = lpStatic->mCurrentFrame.maTrafficEntityStates[liEntity];
                if (lrEntity.mbIsPhysical)
                {
                    u8 luBits = 0;
                    for (s32 liFlag = 0; liFlag < 4; ++liFlag)
                    {
                        luBits |= static_cast<u8>((lrState.mabIsOnGround[liFlag] != 0) << liFlag);
                    }
                    luBits |= static_cast<u8>((lrState.mbIsCrashing != 0) << 4);
                    BaseSerialiser::Write(luBits);
                    BaseSerialiser::Write(lrState.mfDriftFactor);
                }
            }

            if (IsKeyFrame())
            {
                lpStatic->mLastKeyFrame = lpStatic->mCurrentFrame;
                mfAccumulatedFrameTime = 0.0f;   // stfs 0x5C (key-frame reset)
            }
        }
        return Unlock();
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_FILE
