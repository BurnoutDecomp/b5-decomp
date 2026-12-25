#include "rw/rwcore_structs.h"
#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include <new>
#include "vendor/renderware/collision/VolumeBBoxQuery.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73E90 (slot 0x82CD3C90)
#include "vendor/renderware/collision/Aggregate.hpp"
#include "vendor/renderware/collision/CollisionVolume.hpp"

#include <cmath>     // fabs
#include <cstring>   // memcpy

// ===========================================================================
// rw::collision::VolumeBBoxQuery -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (dedicated VMX pass wave 2).
//
//   VolumeBBoxQuery::AddVolumeRef           @ 0x82BBBC20
//   VolumeBBoxQuery::GetResourceDescriptor  @ 0x82BBBD38
//   VolumeBBoxQuery::Initialize             @ 0x82BBBD90
//   VolumeBBoxQuery::GetOverlaps            @ 0x82BBBDE8
//
//   VolumeBBoxQuery::AddPrimitiveRef        @ 0x82BB0478   (waveQ5 C1)
//
// (AddPrimitiveRef was declaration-only until waveQ5 C1 on the theory that it
// "belongs to another TU". It has no per-address JSON in .ida-exports -- an
// EXPORT HOLE, not a missing function (AGENTS gotcha 6) -- and a targeted
// headless-IDA pass on a private .i64 copy recovered all 66 instructions.)
// ===========================================================================

namespace rw
{
namespace collision
{

// ARTIST 0x82180D68 / 0x82180D6C, side by side in the unit's constants.
static const f32 KF_IDENTITY_TRANSLATION_EPSILON = 2.938735877055719e-39f;
static const f32 KF_IDENTITY_LANE_EPSILON = 1.1920928955078125e-7f;

// ===========================================================================
// Aggregate refs are traversed via the stack. Primitive refs go to the result buffer.
// ARTIST reloads the current slot for each field write before advancing the cursor.
u32 VolumeBBoxQuery::AddVolumeRef(const Volume*                    lpVol,
                                     const math::vpu::Matrix44Affine* lpTm,
                                     const AABBox&                    arBBox,
                                     u32                              auTag,
                                     u8                               auNumTagBits)
{
    if (lpVol->GetType() != VOLUMETYPEAGGREGATE)
    {
        return AddPrimitiveRef(lpVol, lpTm, arBBox, auTag, auNumTagBits);
    }
    if (m_stackNext >= m_stackMax)
    {
        return 0;
    }

    m_stackVRefBuffer[m_stackNext].volume = lpVol;
    if (lpTm)
    {
        m_stackVRefBuffer[m_stackNext].tmContents = *lpTm;
        m_stackVRefBuffer[m_stackNext].tm = &m_stackVRefBuffer[m_stackNext].tmContents;
    }
    else
    {
        m_stackVRefBuffer[m_stackNext].tm = 0;
    }
    m_stackVRefBuffer[m_stackNext].bBox = arBBox;
    m_stackVRefBuffer[m_stackNext].tag = auTag;
    m_stackVRefBuffer[m_stackNext].numTagBits = auNumTagBits;
    ++m_stackNext;
    return 1;
}

// The query header, stack and result references precede the spatial-map workspace.
ResourceDescriptor VolumeBBoxQuery::GetResourceDescriptor(u32 luStackMax, u32 luResBufferSize)
{
    u32 luSize = sizeof(VolumeBBoxQuery) + sizeof(VolRef) * (luStackMax + luResBufferSize);
    luSize += sizeof(Volume) * luResBufferSize;
    // The workspace holds the largest spatial-map query: ARTIST adds 0x27E0 (0x82BBBD54) apart from the other constants, as the selection
    // of the larger of two sizes leaves it. The larger query's type is not recovered.
    luSize += math::vpu::Max<u32>(0x27E0, sizeof(KdTreeBBoxQuery));
    return ResourceDescriptor(luSize, __alignof(VolumeBBoxQuery));
}

inline VolumeBBoxQuery::VolumeBBoxQuery(u32 luStackMax, u32 luResults, u32 luInstVolMax)
{
    m_stackMax = luStackMax;
    m_primBufferSize = luResults;
    m_instVolMax = luInstVolMax;

    m_stackVRefBuffer = reinterpret_cast<VolRef*>(this + 1);
    m_instVolPool = reinterpret_cast<Volume*>(m_stackVRefBuffer + luStackMax);
    m_primVRefBuffer = reinterpret_cast<VolRef*>(m_instVolPool + luInstVolMax);
    m_spatialMapQueryMem = m_primVRefBuffer + luResults;
}

VolumeBBoxQuery* VolumeBBoxQuery::Initialize(const Resource& lrResource, u32 luStackMax, u32 luResults)
{
    // ARTIST 0x82BBBD90 returns null for an absent memory lane.
    void* lpMemory = lrResource.GetMemoryResource();
    return lpMemory ? new (lpMemory) VolumeBBoxQuery(luStackMax, luResults, luResults) : 0;
}
// ===========================================================================
// rw::collision::VolumeBBoxQuery::GetOverlaps @ 0x82BBBDE8
// Called by: VolumeVolumeQuery::GetPrimitiveBBoxOverlaps (VolumeQuery.cpp).
//
// The bbox-query driver loop: consume the remaining input volumes and the
// aggregate-traversal stack until both are empty (Finished(), rwccore.h:2900)
// or a result buffer fills up. Per iteration:
//   1. input stage (only when no current ref and the stack is empty): skip
//      disabled volumes (m_flags bit 0), build the volume's AABB through its
//      vtable GetBBox (slot 1, tight=0), VMX-test it against the query box,
//      and AddVolumeRef the overlappers (tag 0 / numTagBits 0);
//   2. pop the stack into m_currVRef when it holds no live volume
//      (VolRef::operator= @ 0x82BB33E8), publish the ref's tag/numTagBits
//      into the query (m_tag/m_numTagBits);
//   3. primitives -> AddPrimitiveRef (fail = result buffer full -> abort);
//      aggregates -> compose the child transform and dispatch the
//      aggregate's BBoxOverlapQuery (vtable +0x18; 0 = out of space ->
//      abort). A completed aggregate query clears the resumable-state words
//      (m_curSpatialMapQuery, m_aggIndex) and retires the current ref.
// Returns m_primNext, the number of primitive refs staged this call.
//
// VMX decode (asm authoritative):
//   * AABB overlap mask: vcmpgtfp(volMin, queryMax) | vcmpgtfp(queryMin,
//     volMax) per lane; vsldoi(0, mask, 12) shifts the W lane out (result =
//     {0, sep.x, sep.y, sep.z}); vcmpeqfp. against zero + mfocrf bit 24
//     (CR6 "all equal") -> overlap iff NO xyz lane is separated. NaN lanes
//     compare false in vcmpgtfp exactly as scalar `>` does.
//   * Affine compose: see ComposeAffine above.
//   * Identity fast-path (null parent transform only): |m00-1| < FLT_EPSILON
//     && |m11-1| < FLT_EPSILON && vmsum3fp128(row3,row3) < 2^-128 -> pass a
//     NULL matrix to the aggregate instead of &vol->transform. fcmpu+bge
//     polarity preserved: an unordered (NaN) compare rejects the fast-path,
//     as scalar `<` does.
//
// rodata: flt_82001C98 = 1.0f (committed SeparatingDirection.cpp);
// flt_82180D6C / flt_82180D68 (the two epsilons above).
//
// Dead code kept OUT (noted, no observable effect): stw r27 -> a stack slot
// (var_E0) after the GetBBox dispatch, and the cmplwi r3,0 after the
// AddVolumeRef call (both results unused on every path).
// ===========================================================================
u32 VolumeBBoxQuery::GetOverlaps()
{
    using namespace math::vpu;

    u32 luOutOfSpace = 0;

    m_primNext = 0;
    m_instVolCount = 0;
    m_numTagBits = 0;

    while (!Finished() && !luOutOfSpace)
    {
        if (m_currVRef.volume == 0 && m_stackNext == 0 && m_currInput < m_numInputs)
        {
            const Volume* lpVolume = m_inputVols[m_currInput];
            if (!(lpVolume->muFlags & KU_VOLUMEFLAG_ISENABLED))
            {
                ++m_currInput;
                continue;
            }

            const Matrix44Affine* lpTransform = m_inputMats ? m_inputMats[m_currInput] : 0;
            AABBox lBox;
            lpVolume->GetBBox(lpTransform, 0, lBox);
            if (m_aabb.Overlaps(lBox))
            {
                // ARTIST tests the result (0x82BBBF3C) and steps to the next input whether or not the stack had room.
                if (AddVolumeRef(lpVolume, lpTransform, lBox, 0, 0))
                {
                    ++m_currInput;
                }
                else
                {
                    ++m_currInput;
                }
            }
            else
            {
                ++m_currInput;
            }
        }

        if (m_currVRef.volume == 0 && m_stackNext == 0)
        {
            continue;
        }

        if (m_currVRef.volume == 0)
        {
            m_currVRef = m_stackVRefBuffer[--m_stackNext];
        }

        m_tag = m_currVRef.tag;
        m_numTagBits = m_currVRef.numTagBits;

        if (m_currVRef.volume->GetType() != VOLUMETYPEAGGREGATE)
        {
            if (AddPrimitiveRef(m_currVRef.volume, m_currVRef.tm, m_currVRef.bBox, m_currVRef.tag, m_currVRef.numTagBits))
            {
                m_currVRef.volume = 0;
            }
            else
            {
                luOutOfSpace = 1;
            }
        }
        else
        {
            Matrix44Affine lTransform;
            const Matrix44Affine* lpTransform;
            if (m_currVRef.tm)
            {
                lTransform = Mult(m_currVRef.volume->mTransform, *m_currVRef.tm);
                lpTransform = &lTransform;
            }
            else
            {
                lpTransform = &m_currVRef.volume->mTransform;
                // A transform close enough to the identity is left out.
                if (Abs(lpTransform->xAxis.mV.v[0] - 1.0f) < KF_IDENTITY_LANE_EPSILON
                    && Abs(lpTransform->yAxis.mV.v[1] - 1.0f) < KF_IDENTITY_LANE_EPSILON
                    && MagnitudeSquared(lpTransform->wAxis).GetFloat() < KF_IDENTITY_TRANSLATION_EPSILON)
                {
                    lpTransform = 0;
                }
            }

            if (m_currVRef.volume->mAggregateData.mpAggregate->BBoxOverlapQuery(this, lpTransform))
            {
                m_curSpatialMapQuery = 0;
                m_aggIndex = 0;
                m_currVRef.volume = 0;
            }
            else
            {
                luOutOfSpace = 1;
            }
        }
    }

    return m_primNext;
}

} // namespace collision
} // namespace rw
