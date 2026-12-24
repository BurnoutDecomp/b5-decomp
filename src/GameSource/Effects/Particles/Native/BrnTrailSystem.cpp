// ============================================================================
// GameSource/Effects/Particles/Native/BrnTrailSystem.cpp
//
// BrnParticle::Native::TrailSystem / TrailEmitter / EmitterArray -- the skid /
// tyre-mark system. Reconstructed store-for-store from the X360 ARTIST asm:
//
//   TrailSystem::Prepare            @0x8228BE78
//   TrailSystem::AttachTrailEmitter @0x8228BF50
//   TrailSystem::AddTrailSegment    @0x8228C310
//   TrailSystem::EndOfFrame         @0x8228C058
//   TrailSystem::UpdateTrailType    @0x8228C248
//   TrailSystem::Render             @0x82295C58
//   TrailEmitter::AddTrailSegment   @0x8227A9E0
//   EmitterArray::AddEntry          @0x82277D50
//   EmitterArray::RemoveEntry(int)  @0x82277DC8
//   TrailSystem::Construct  -- inlined into ParticleModule::Prepare @0x8229BEA0
//   TrailSystem::Update     -- inlined into ParticleModule::BuildLionVertexBuffers @0x8228AC20
//
// THE MARK-LAYING RULES, as the asm has them (every number is a rodata read):
//   * a new segment needs >= 0.3 m of travel from the previous one
//     (flt_82CDB3E0 == 0.09 == krTrailsMinSegmentLengthSquared, vcmpgefp @0x8227AA80);
//   * a new segment whose direction is within cos 0.9995 (~1.8 deg,
//     flt_82010C18) of the previous direction MOVES the previous segment
//     instead of adding one (vcmpgtfp @0x8227AB90) -- a straight-line skid
//     costs one segment, a curve one per 0.3 m;
//   * the contact point is lifted by kTrailHeightAdjustment (0.03 m up) so the
//     decal clears the road (vaddfp @0x8227AA28);
//   * an emitter holds 16 segments; when full, a NEW emitter is attached and
//     seeded with the old one's last segment (KX_TRAIL_EMITTER_CONTINUANCE) so
//     the strip is unbroken;
//   * the wheel keeps its emitter only while marks keep coming: after
//     1.5 * timestep without one (or a surface / trail-type change) the next
//     mark starts a fresh emitter and the old one just ages out;
//   * an emitter is released 10 s after its last segment (EndOfFrame, the
//     rodata 10.0 @0x8228C058) -- the renderer fades it over that same life.
// ============================================================================

#define CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnTrailSystem.cpp"
#include "GameSource/Effects/Particles/Native/BrnTrailSystem.h"
#include "GameSource/Effects/Particles/Native/BrnIm3dSkidsRenderer.h"   // BrnGraphics::Im3dSkidsRenderer (EndRender fold)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                       // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                               // rw::math::vpu::{operator+,operator-,MagnitudeSquared,Normalize,Cross,Dot}

#include <cstring>   // memset / memcpy (the X360 calls both by name)

namespace BrnParticle
{
namespace Native
{
    // ---- file-scope constants (DWARF BrnTrailSystem.cpp:32-38) --------------------------
    namespace
    {
        const char K_TRAIL_SYSTEM_ASSERT_FILE[] =
            "..\\..\\..\\GameSource\\Effects/Particles/Native/BrnTrailSystem.h";
        // krTrailHeightAdjustment / kTrailHeightAdjustment (BrnTrailSystem.cpp:33/34).
        //
        // ⭐ THE FLAG THAT STOOD HERE IS DISCHARGED (2026-09-15, issue #21). unk_82FAC1E0 reads
        // 0.0 straight out of the image because a CRT thunk fills it, and the value used to be
        // corroborated only through the PS3 DecFIGS near-ancestor. The thunk is now HOMED in the
        // X360 image itself (tools/re/findinit.py 82FAC1E0 -> 0x82C4AED0, disassembled with
        // ppcdis.py):
        //     0x82C4AEDC  lfs  f0,[0x82001CC0]   ; == 0.0   -> stfs -0x10(r1) (x), -8(r1) (z)
        //     0x82C4AEEC  lfs  f13,[0x8200E00C]  ; == 0.03  -> stfs -0xc(r1)  (y)
        //     0x82C4AEF4  stw  r9(0),-4(r1)                  (w)
        //     0x82C4AF08  stvx128 v0 -> unk_82FAC1E0
        // i.e. exactly {0, 0.03, 0, 0} -- a 3 cm lift along WORLD +Y (not along the contact
        // normal), read out of the X360 image. The committed value was right.
        const f32     krTrailHeightAdjustment = 0.03f;
        const ::Vector3 kTrailHeightAdjustment(0.0f, krTrailHeightAdjustment, 0.0f);

        // krTrailsMinSegmentLength / krTrailsMinSegmentLengthSquared (:35/36). Only the square is
        // read by the binary: the product of the two lengths, folded into .data (0x82CDB3E0 ==
        // 3DB851EC == 0.3f * 0.3f, no CRT writer), so it is loaded from memory.
        const f32 krTrailsMinSegmentLength        = 0.3f;
        const f32 krTrailsMinSegmentLengthSquared = krTrailsMinSegmentLength * krTrailsMinSegmentLength;

        // flt_82010C18 (TrailEmitter::AddTrailSegment @0x8227AB34): the cosine above which a new
        // direction is treated as a continuation of the previous segment.
        const f32 KF_TRAIL_DIRECTION_MERGE_COS = 0.99949998f;

        // TrailSystem::AddTrailSegment @0x8228C310: a wheel's emitter is dropped when more than this
        // many timesteps passed since its last mark (rodata 1.5).
        const f32 KF_TRAIL_TIMEOUT_TIMESTEPS = 1.5f;

        // TrailSystem::EndOfFrame @0x8228C058: an emitter idle this long (seconds) is released.
        const f32 KF_TRAIL_EMITTER_LIFE = 10.0f;
    }

    // X360 .data flt_82CDAE78 (8 floats per type: start RGBA, end RGBA). Read out of the image:
    // every type starts {0, 0, 0, 0.77} and ends {0, 0, 0, 0} -- fully transparent black at the
    // end of the 10 s life. The live per-surface values arrive through UpdateTrailType.
    TrailParams TrailSystem::mgaDefaultParams[KI_MAX_NUM_TRAIL_TYPES] =
    {
        { { 0.0f, 0.0f, 0.0f, 0.77f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
        { { 0.0f, 0.0f, 0.0f, 0.77f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
        { { 0.0f, 0.0f, 0.0f, 0.77f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
        { { 0.0f, 0.0f, 0.0f, 0.77f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
    };

    // =========================================================================================
    // EmitterArray
    // =========================================================================================
    bool EmitterArray::Prepare()
    {
        // Inlined into TrailSystem::Prepare @0x8228BE78: memset the 384-byte pointer table, size 0.
        mnCurrentSize = 0;
        memset(mapEmitters, 0, sizeof(mapEmitters));
        return true;
    }

    void EmitterArray::AddEntry(TrailEmitter* lpEmitter)
    {
        CGS_ASSERT_AT(mnCurrentSize < KN_TRAIL_EMITTER_POOL_SIZE,
            "mnCurrentSize < knTrailEmitterPoolSize",
                K_TRAIL_SYSTEM_ASSERT_FILE, 134 /* ARTIST 0x82277D80 */);


        mapEmitters[mnCurrentSize] = lpEmitter;
        ++mnCurrentSize;
    }

    void EmitterArray::RemoveEntry(s32 liIndex)
    {
        CGS_ASSERT_AT(liIndex < mnCurrentSize, "Element not found in array",
                      K_TRAIL_SYSTEM_ASSERT_FILE, 165); // ARTIST 0x82277DF8.

        if (liIndex == mnCurrentSize - 1)
        {
            mapEmitters[liIndex] = 0;
        }
        else
        {
            mapEmitters[liIndex] = mapEmitters[mnCurrentSize - 1];
            mapEmitters[mnCurrentSize - 1] = 0;
        }
        --mnCurrentSize;
    }


    // =========================================================================================
    // TrailEmitter::Prepare  (DWARF BrnTrailSystem.cpp:498; no out-of-line copy in ARTIST: inlined into
    // TrailSystem::Prepare @0x8228BE78, stores 0x8228BED0..0x8228BEE8; mrTimeLastSegmentAdded is the rodata
    // -1.0f at 0x820037C8). Returns true: the PS3 out-of-line copy (DecFIGS 0xDF0C8) ends `li r3, 1`.
    // =========================================================================================
    bool TrailEmitter::Prepare()
    {
        mrTimeLastSegmentAdded = -1.0f;
        mx8Flags               = 0;
        mu8TrailTypeID         = 0;
        mn8NumSegments         = 0;
        mpOwner                = 0;
        return true;
    }


    // =========================================================================================
    // TrailEmitter::Update  (DWARF BrnTrailSystem.cpp:553; no out-of-line copy in ARTIST: inlined into
    // TrailSystem::EndOfFrame, 0x8228C164..0x8228C17C). An emitter idle for more than 10 s (0x82004A20) is done.
    // =========================================================================================
    EB4EmitterState TrailEmitter::Update(f32 /*lfCurrentTimeStep*/, f32 lfCurrentTime)
    {
        if ((lfCurrentTime - mrTimeLastSegmentAdded) > KF_TRAIL_EMITTER_LIFE)
        {
            return eEMITTER_READYTODELETE;
        }
        return eEMITTER_NORMAL;
    }


    // =========================================================================================
    // TrailEmitter::AddTrailSegment  @0x8227A9E0
    //   r3 = this, f1 = lfCurrentTime, v1 = lContactPoint, v2 = lContactNormal, f2 = lfSkidStrength
    // =========================================================================================
    bool TrailEmitter::AddTrailSegment(f32 lfCurrentTime, ::Vector3 lContactPoint,
                                       ::Vector3 lContactNormal, f32 lfSkidStrength)
    {
        using namespace rw::math::vpu;

        // v126: the segment position -- the contact point lifted off the road.
        const ::Vector3 lPosition = lContactPoint + kTrailHeightAdjustment;
        ::Vector3       lTangent;                                              // v127
        const f32       lrCurrentTime = lfCurrentTime;                         // DWARF :580
        const s32     lnNumSegments = mn8NumSegments;

        if (lnNumSegments != 0)
        {
            const s32     lnPrevIndex   = lnNumSegments - 1;
            const ::Vector3 lPrevPos      = mpCurrentSegments->ReadSegmentPosition(lnPrevIndex);
            const ::Vector3 lDirectionVec = lPosition - lPrevPos;

            // Too close to the previous segment: nothing laid (vcmpgefp 0.09 >= |d|^2, all lanes).
            if (krTrailsMinSegmentLengthSquared >= MagnitudeSquared(lDirectionVec))
            {
                return false;
            }

            // The half-width axis is direction x normal (vrsqrtefp + two Newton steps, then the
            // two-multiply cross @0x8227AAE0-0x8227AAEC).
            const ::Vector3 lUnitDirection = Normalize(lDirectionVec);
            lTangent = Cross(lUnitDirection, lContactNormal);

            if (lnNumSegments != 1 || (mx8Flags & KX_TRAIL_EMITTER_CONTINUANCE) != 0)
            {
                // The previous direction, from the previous two segments. For a 1-segment emitter
                // carrying the continuance flag this reads segment index -1 (`addi r6, r7, -2;
                // slwi r5, r6, 5; lvx128 v0, r5, r8` @0x8227AB1C): the console reads the 32 bytes
                // BEFORE this collection, i.e. the preceding collection's segment 15. Reproduced
                // as-is -- it is the binary's behaviour, not a reconstruction guess.
                const ::Vector3 lPrevPrevPos      = mpCurrentSegments->ReadSegmentPosition(lnNumSegments - 2);
                const ::Vector3 lPrevDirectionVec = Normalize(lPrevPos - lPrevPrevPos);

                if (Dot(lUnitDirection, lPrevDirectionVec) > KF_TRAIL_DIRECTION_MERGE_COS)
                {
                    // Nearly collinear: extend the previous segment to the new point instead of
                    // spending a fresh one.
                    mpCurrentSegments->WriteSegmentPosition(lPosition, lnPrevIndex);
                    mpCurrentSegments->WriteSegmentTangent(lTangent, lnPrevIndex);
                    mpCurrentSegments->WriteSegmentTime(lrCurrentTime, lnPrevIndex);
                    mpCurrentSegments->WriteSegmentStrength(lfSkidStrength, lnPrevIndex);
                    mrTimeLastSegmentAdded = lfCurrentTime;
                    return true;
                }
            }
            else
            {
                // A fresh emitter's first segment was laid with the placeholder tangent (below);
                // now that a direction exists, give segment 0 the real one (@0x8227AB04-0x8227AB14).
                mpCurrentSegments->WriteSegmentTangent(lTangent, 0);
            }
        }
        else
        {
            // No direction yet: the first segment's tangent is the identity X axis (@0x8227AC14).
            lTangent = ::Vector3(rw::math::vpu::detail::gIVector);   // .rdata 0x82181500 == {1,0,0,0}: the tangent a strip's very first segment is laid with, before any direction exists
        }

        // Append (@0x8227AC20..).
        CGS_ASSERT_AT(mn8NumSegments < KN_MAX_TRAIL_SIZE, "mn8NumSegments < knMaxTrailSize", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 638);
        mpCurrentSegments->WriteSegmentPosition(lPosition, mn8NumSegments);
        mpCurrentSegments->WriteSegmentTangent(lTangent, mn8NumSegments);
        mpCurrentSegments->WriteSegmentTime(lrCurrentTime, mn8NumSegments);
        mpCurrentSegments->WriteSegmentStrength(lfSkidStrength, mn8NumSegments);
        ++mn8NumSegments;
        mrTimeLastSegmentAdded = lfCurrentTime;
        return true;
    }

    // =========================================================================================
    // TrailSystem::Construct -- inlined into ParticleModule::Prepare @0x8229BEA0:
    //   *(this+100992) = 0        Stack<TrailEmitter*,96>::Construct
    //   *(this+102556) = 0        mnCurrentBuffer
    //   *(this+102560) = renderer mRenderer.mpRenderer   (TrailRenderer::Construct)
    //   *(this+102648) = 0        mbIsReady
    // The DWARF's per-emitter loop (TrailEmitter::Construct) has no stores in the X360.
    // =========================================================================================
    void TrailSystem::Construct(CgsMemory::HeapMalloc* lpHeapMalloc, BrnGraphics::Im3dSkidsRenderer* lpRenderer)
    {
        mFreeEmitters.Construct();
        mnCurrentBuffer = 0;
        mRenderer.Construct(lpHeapMalloc, lpRenderer);
        mbIsReady = false;
    }

    // =========================================================================================
    // TrailSystem::Prepare  @0x8228BE78
    //   Every pool emitter is pushed on the free stack and reset, its current collection being
    //   buffer 0's slot and its old collection buffer 1's (this + 49152 + 512 i); the four
    //   per-type active arrays are cleared; buffer 0 is current.
    // =========================================================================================
    bool TrailSystem::Prepare()
    {
        // DWARF cpp:133: one lnIndex for both loops.
        s32 lnIndex;
        for (lnIndex = 0; lnIndex < KN_TRAIL_EMITTER_POOL_SIZE; ++lnIndex)
        {
            mFreeEmitters.Push(&maEmitterPool[lnIndex]);
            maEmitterPool[lnIndex].Prepare();   // DWARF BrnTrailSystem.h:230, inlined (ARTIST 0x8228BED0..0x8228BEE8)
            maEmitterPool[lnIndex].mpCurrentSegments      = &maSegments[lnIndex];
            maEmitterPool[lnIndex].mpOldSegments          = &maSegments[KN_TRAIL_EMITTER_POOL_SIZE + lnIndex];
        }
        for (lnIndex = 0; lnIndex < KI_MAX_NUM_TRAIL_TYPES; ++lnIndex)
        {
            maActiveEmitters[lnIndex].Prepare();
        }
        mnCurrentBuffer = 0;
        return true;
    }

    // =========================================================================================
    // TrailSystem::Update -- inlined into ParticleModule::BuildLionVertexBuffers @0x8228AC20
    //   (`*(this+102644) = renderData->mfCurrentTimeStep; *(this+102640) = mfCurrentTime;`
    //    then the renderer's time + view-projection).
    // =========================================================================================
    void TrailSystem::Update(f32 lfCurrentTimeStep, f32 lfCurrentTime, Matrix44::InParam lViewProjMatrix)
    {
        mfCurrentTimeStep = lfCurrentTimeStep;
        mfCurrentTime     = lfCurrentTime;
        mRenderer.Update(lfCurrentTime, lViewProjMatrix);
    }

    // =========================================================================================
    // TrailSystem::AttachTrailEmitter  @0x8228BF50
    //   Pop a free emitter (NULL when the pool is dry), reset it, point it at the type's
    //   colour pair, register it in the type's active array.
    // =========================================================================================
    TrailEmitter* TrailSystem::AttachTrailEmitter(s8 lu8TrailTypeID)
    {
        // The X360 inlines IsEmpty (with the constructed-check at CgsStack.h:177) before Peek/Pop.
        if (mFreeEmitters.IsEmpty())
        {
            return 0;
        }

        TrailEmitter* lpTrailEmitter = mFreeEmitters.Peek();
        mFreeEmitters.Pop();
        CGS_ASSERT_AT(lpTrailEmitter != 0,
                   "lpTrailEmitter != NULL", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 222 /* ARTIST 0x8228BFE0; DWARF fn at cpp:208 */);

        lpTrailEmitter->mrTimeLastSegmentAdded = -1.0f;
        lpTrailEmitter->mx8Flags               = 0;
        lpTrailEmitter->mu8TrailTypeID         = 0;
        lpTrailEmitter->mn8NumSegments         = 0;
        lpTrailEmitter->mpOwner                = 0;
        lpTrailEmitter->mpParams               = &mgaDefaultParams[lu8TrailTypeID];
        maActiveEmitters[lu8TrailTypeID].AddEntry(lpTrailEmitter);
        lpTrailEmitter->mu8TrailTypeID = lu8TrailTypeID;
        return lpTrailEmitter;
    }

    // =========================================================================================
    // TrailSystem::AddTrailSegment  @0x8228C310
    //   r3 = this, r4 = lpTrailEmitterData, r5 = lu8TrailTypeID, v1 = lContactPoint,
    //   v2 = lContactNormal, f1 = lfSkidStrength, f2 = lrCurrentTime.
    // =========================================================================================
    void TrailSystem::AddTrailSegment(TrailEmitterData* lpTrailEmitterData, ::Vector3 lContactPoint,
                                      ::Vector3 lContactNormal, s8 lu8TrailTypeID, f32 lfSkidStrength,
                                      f32 lrCurrentTime)
    {
        CGS_ASSERT_AT(lpTrailEmitterData != 0, "lpTrailEmitterData != NULL", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 376);

        bool lbAlreadyHasEmitter               = lpTrailEmitterData->mpTrailEmitter != 0;
        bool lbNeedANewEmitter                 = !lbAlreadyHasEmitter;
        bool lbChangedTrailType                = true;
        bool lbTooMuchTimePassedSinceLastTrail = true;
        bool lbRunOutOfSegments                = true;

        if (lbAlreadyHasEmitter)
        {
            lbChangedTrailType = lpTrailEmitterData->mpTrailEmitter->mu8TrailTypeID != lu8TrailTypeID;
            lbTooMuchTimePassedSinceLastTrail =
                lrCurrentTime > (mfCurrentTimeStep * KF_TRAIL_TIMEOUT_TIMESTEPS + lpTrailEmitterData->mrLastTrailTime);
            lbRunOutOfSegments = lpTrailEmitterData->mpTrailEmitter->mn8NumSegments == KN_MAX_TRAIL_SIZE;
            if (lbChangedTrailType || lbTooMuchTimePassedSinceLastTrail || lbRunOutOfSegments)
            {
                lbNeedANewEmitter = true;
            }
        }

        if (lbNeedANewEmitter)
        {
            TrailEmitter* const lpTrailEmitter = AttachTrailEmitter(lu8TrailTypeID);

            if (lpTrailEmitter != 0 && lbAlreadyHasEmitter
                && lbRunOutOfSegments && !lbChangedTrailType && !lbTooMuchTimePassedSinceLastTrail)
            {
                // The strip simply ran out of segments: seed the new emitter with the old one's
                // last segment so the mark continues unbroken, and flag the continuance so the
                // direction test can use that seed.
                const TrailSegmentCollection* const lpSegmentCollection = lpTrailEmitterData->mpTrailEmitter->mpCurrentSegments;
                const s32                           lnIndex             = lpTrailEmitterData->mpTrailEmitter->mn8NumSegments - 1;

                CGS_ASSERT_AT(lpTrailEmitter->mn8NumSegments == 0, "lpTrailEmitter->mn8NumSegments == 0", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 423);
                lpTrailEmitter->mpCurrentSegments->CopySegmentFromCollection(
                    lpTrailEmitter->mn8NumSegments, lpSegmentCollection, lnIndex);
                ++lpTrailEmitter->mn8NumSegments;
                lpTrailEmitter->mrTimeLastSegmentAdded = lpSegmentCollection->ReadSegmentTime(lnIndex);
                lpTrailEmitter->mx8Flags |= KX_TRAIL_EMITTER_CONTINUANCE;
            }

            if (lbAlreadyHasEmitter)
            {
                lpTrailEmitterData->mpTrailEmitter->mpOwner = 0;
                lpTrailEmitterData->mpTrailEmitter          = 0;
            }
            if (lpTrailEmitter != 0)
            {
                lpTrailEmitterData->mpTrailEmitter = lpTrailEmitter;
                lpTrailEmitter->mpOwner            = lpTrailEmitterData;
            }
        }

        if (lpTrailEmitterData->mpTrailEmitter != 0)
        {
            lpTrailEmitterData->mrLastTrailTime = lrCurrentTime;
            lpTrailEmitterData->mpTrailEmitter->AddTrailSegment(lrCurrentTime, lContactPoint, lContactNormal, lfSkidStrength);
        }
    }

    // =========================================================================================
    // TrailSystem::EndOfFrame  @0x8228C058
    //   Flip every emitter's current/old collections, copy the frame's buffer over the other
    //   one and make it current; then release every active emitter idle for > 10 s.
    // =========================================================================================
    void TrailSystem::EndOfFrame()
    {
        for (s32 lnEmitterIndex = 0; lnEmitterIndex < KN_TRAIL_EMITTER_POOL_SIZE; ++lnEmitterIndex)
        {
            maEmitterPool[lnEmitterIndex].PostRender();
        }

        s32 lnOldBuffer = 1 - mnCurrentBuffer;
        memcpy(&maSegments[lnOldBuffer * KN_TRAIL_EMITTER_POOL_SIZE],
               &maSegments[mnCurrentBuffer * KN_TRAIL_EMITTER_POOL_SIZE],
               KN_TRAIL_EMITTER_POOL_SIZE * sizeof(TrailSegmentCollection));
        mnCurrentBuffer = lnOldBuffer;

        s32 lnIndex;       // DWARF :272
        s32 lnTrailType;   // DWARF :273
        for (lnTrailType = 0; lnTrailType < KI_MAX_NUM_TRAIL_TYPES; ++lnTrailType)
        {
            for (lnIndex = 0; lnIndex < maActiveEmitters[lnTrailType].GetSize(); ++lnIndex)
            {
                if (maActiveEmitters[lnTrailType][lnIndex]->Update(mfCurrentTimeStep, mfCurrentTime) == eEMITTER_READYTODELETE)
                {
                    TrailEmitter* lpEmitter = maActiveEmitters[lnTrailType][lnIndex];
                    CGS_ASSERT_AT(lpEmitter != 0, "lpEmitter != NULL", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 282);

                    if (lpEmitter->mpOwner != 0)
                    {
                        lpEmitter->mpOwner->mpTrailEmitter = 0;
                        lpEmitter->mpOwner                 = 0;
                    }
                    lpEmitter->Prepare();
                    maActiveEmitters[lnTrailType].RemoveEntry(lnIndex);
                    mFreeEmitters.Push(lpEmitter);
                    --lnIndex;   // re-examine the entry swapped into this slot
                }
            }
        }
    }

    // =========================================================================================
    // TrailSystem::UpdateTrailType  @0x8228C248
    //   Overwrite a trail type's colour pair (the caller hands the visualfxsurface's
    //   SkidMarkStartColour / SkidMarkEndColour: EffectsModule::Update @0x8229EC28 case 2 and
    //   PostWorldPreparePrepare @0x822902F0 walk the surface list doing exactly this).
    // =========================================================================================
    void TrailSystem::UpdateTrailType(s16 liSkidMarkTypeID, ::Vector4 lSkidMarkStartColour,
                                      ::Vector4 lSkidMarkEndColour)
    {
        CGS_ASSERT_AT(liSkidMarkTypeID < KI_MAX_NUM_TRAIL_TYPES, "liSkidMarkTypeID < KI_MAX_NUM_TRAIL_TYPES", CGS_ARTIST_UNITY_BRNTRAILSYSTEM_CPP_FILE, 308);

        mgaDefaultParams[liSkidMarkTypeID].mStartColour.red   = lSkidMarkStartColour.GetX();
        mgaDefaultParams[liSkidMarkTypeID].mStartColour.green = lSkidMarkStartColour.GetY();
        mgaDefaultParams[liSkidMarkTypeID].mStartColour.blue  = lSkidMarkStartColour.GetZ();
        mgaDefaultParams[liSkidMarkTypeID].mStartColour.alpha = lSkidMarkStartColour.GetW();
        mgaDefaultParams[liSkidMarkTypeID].mEndColour.red     = lSkidMarkEndColour.GetX();
        mgaDefaultParams[liSkidMarkTypeID].mEndColour.green   = lSkidMarkEndColour.GetY();
        mgaDefaultParams[liSkidMarkTypeID].mEndColour.blue    = lSkidMarkEndColour.GetZ();
        mgaDefaultParams[liSkidMarkTypeID].mEndColour.alpha   = lSkidMarkEndColour.GetW();
    }

    // =========================================================================================
    // TrailSystem::Render  @0x82295C58
    //   Called by ParticleModule::RenderFullResParticles @0x8229AFD0 when the frame's
    //   ParticleRenderData carries eRenderDataFlagRenderTrails (0x20).
    // =========================================================================================
    void TrailSystem::Render(const f32 lfWhiteLevel)
    {
        if (!mbIsReady)
        {
            return;
        }

        mRenderer.BeginRender(mTrailTexture);

        for (s32 lnTrailType = 0; lnTrailType < KI_MAX_NUM_TRAIL_TYPES; ++lnTrailType)
        {
            const s32 lnEmitterCount = maActiveEmitters[lnTrailType].GetSize();
            if (lnEmitterCount > 0)
            {
                mRenderer.Render(maActiveEmitters[lnTrailType], lnEmitterCount,
                                 &mgaDefaultParams[lnTrailType], static_cast<s8>(lnTrailType),
                                 lfWhiteLevel);
            }
        }

        mRenderer.EndRender();
    }
}
}
