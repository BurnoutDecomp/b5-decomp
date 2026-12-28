#include "rw/math/vpu/matrix44affine_operation.h"   // Mult (GetIntersections)
#include "vendor/renderware/collision/VolumeQuery.hpp"
#include "vendor/renderware/collision/KdTreeLineQuery.hpp"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"

#include "vendor/renderware/collision/AABBox.hpp"
#include "vendor/renderware/collision/CollisionVolume.hpp"
#include "vendor/renderware/collision/Aggregate.hpp"
#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "vendor/renderware/collision/GPInstance.hpp"        // VolRef1xN / PPIR / PrimitiveBatchIntersect
#include "vendor/renderware/collision/VolRef.hpp"
#include "vendor/renderware/collision/VolumeBBoxQuery.hpp"   // the embedded sub-queries
#include "rw/rwcore_structs.h"
#include <new>
#include <cstring>
#include <cstdio>   // snprintf ([vvq] / [vlq] DIAG, the [vlq] traps)
#include <cstdlib>  // getenv   ([vvq] / [vlq] DIAG only)

#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint ([vvq] DIAG only); WriteToLog (the [vlq] traps)
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT (the [vlq] traps, NOT X360)

namespace rw
{
namespace collision
{
CGS_STATIC_ASSERT((sizeof(VolumeLineQuery) == 0x110), "Native VolumeLineQuery size");
// ===========================================================================
ResourceDescriptor VolumeLineQuery::GetResourceDescriptor(u32 luVolumes, u32 luResults)
{
    const u32 luResultSize = sizeof(VolRef) + sizeof(Volume) + sizeof(VolumeLineSegIntersectResult);
    u32 luSize = luResultSize * luResults + sizeof(VolRef) * luVolumes + sizeof(VolumeLineQuery);
    // The largest spatial-map query, as in VolumeBBoxQuery::GetResourceDescriptor (ARTIST 0x82BB3850).
    luSize += math::vpu::Max<u32>(0x2880, sizeof(KdTreeLineQuery));
    return ResourceDescriptor(luSize, __alignof(VolumeLineQuery));
}

inline VolumeLineQuery::VolumeLineQuery(u32 luStackMax, u32 luResults, u32 luInstVolMax)
{
    m_stackMax = luStackMax;
    m_primBufferSize = luResults;
    m_resBufferSize = luResults;
    m_instVolMax = luInstVolMax;

    m_stackVRefBuffer = reinterpret_cast<VolRef*>(this + 1);
    m_primVRefBuffer = m_stackVRefBuffer + luStackMax;
    m_instVolPool = reinterpret_cast<Volume*>(m_primVRefBuffer + luResults);
    m_resBuffer = reinterpret_cast<VolumeLineSegIntersectResult*>(m_instVolPool + luInstVolMax);
    m_spatialMapQueryMem = m_resBuffer + luResults;
}

VolumeLineQuery* VolumeLineQuery::Initialize(const Resource& lrResource, u32 luStackMax, u32 luResults)
{
    // ARTIST 0x82BB3888 returns null for an absent memory lane.
    void* lpMemory = lrResource.GetMemoryResource();
    return lpMemory ? new (lpMemory) VolumeLineQuery(luStackMax, luResults, luResults) : 0;
}
// ---- BEGIN VolumeLineQuery line walk (run_fxfollowups_line_test_nearest compiles this region) ----
// ===========================================================================
// rw::collision::VolumeLineQuery -- THE LINE WALK (2026-09-25, crash parity FX-FOLLOWUPS stage a).
//   AddPrimitiveRef      @ 0x82BB3230
//   AddVolumeRef         @ 0x82BB3300
//   GetIntersections     @ 0x82BB3470   (an export hole: `tools/re/ppcdis.py 0x82BB3470 235`)
//   GetAllIntersections  @ 0x82BB3820
// Their caller is FineIntersectionTestModule::ComputeLineTestNearest @0x828C8CC8 (InitQuery, then
// GetAllIntersections until Finished). The query stages the primitives to test in m_primVRefBuffer, keeps
// the aggregates still to open on the stack m_stackVRefBuffer, and writes one 0xD0-byte
// VolumeLineSegIntersectResult per hit into m_resBuffer.
// ===========================================================================
// @ 0x82BB3230 -- stage one primitive. `cmplw m_primNext (+0xDC), m_primBufferSize (+0xE0) ; blt` -- a full
// buffer returns 0 and writes nothing; otherwise the entry m_primVRefBuffer[m_primNext] (+0xD8, `slwi 7`) is
// filled and m_primNext incremented, returning 1.
u32 VolumeLineQuery::AddPrimitiveRef(const Volume* lpVolume, const math::vpu::Matrix44Affine* lpTransform, u32 luTag,
                                     u8 luNumTagBits)
{
    if (!(m_primNext < m_primBufferSize))
    {
        return 0;
    }
    m_primVRefBuffer[m_primNext].volume = lpVolume;
    if (lpTransform)
    {
        m_primVRefBuffer[m_primNext].tmContents = *lpTransform;
        m_primVRefBuffer[m_primNext].tm = &m_primVRefBuffer[m_primNext].tmContents;
    }
    else
    {
        m_primVRefBuffer[m_primNext].tm = 0;
    }
    m_primVRefBuffer[m_primNext].tag = luTag;
    m_primVRefBuffer[m_primNext].numTagBits = luNumTagBits;
    ++m_primNext;
    return 1;
}

// @ 0x82BB3300 -- `lwz r10, 0x40(r4) ; lwz r10, 0(r10) ; cmpwi cr6, r10, 6`: anything but an aggregate is the
// tail call `b AddPrimitiveRef`. An aggregate is pushed on the traversal stack the same way:
// `cmplw m_stackNext (+0xD0), m_stackMax (+0xD4) ; blt`, full -> 0; else m_stackVRefBuffer[m_stackNext] (+0x44)
// filled, m_stackNext incremented, 1.
// (The host reads the descriptor as gVolumeVTable[+0x40 enum], CollisionVolume.hpp's GetVolumeDescriptor.)
u32 VolumeLineQuery::AddVolumeRef(const Volume* lpVolume, const math::vpu::Matrix44Affine* lpTransform, u32 luTag,
                                  u8 luNumTagBits)
{
    if (lpVolume->GetType() != VOLUMETYPEAGGREGATE)
    {
        return AddPrimitiveRef(lpVolume, lpTransform, luTag, luNumTagBits);
    }
    if (!(m_stackNext < m_stackMax))
    {
        return 0;
    }
    m_stackVRefBuffer[m_stackNext].volume = lpVolume;
    if (lpTransform)
    {
        m_stackVRefBuffer[m_stackNext].tmContents = *lpTransform;
        m_stackVRefBuffer[m_stackNext].tm = &m_stackVRefBuffer[m_stackNext].tmContents;
    }
    else
    {
        m_stackVRefBuffer[m_stackNext].tm = 0;
    }
    m_stackVRefBuffer[m_stackNext].tag = luTag;
    m_stackVRefBuffer[m_stackNext].numTagBits = luNumTagBits;
    ++m_stackNext;
    return 1;
}

// @ 0x82BB3470 (PS3 0xDD30F8). DWARF volumelinequery.h:106 gives the declaration only; the locals are ours.
// Volumes are staged from the inputs and the stack until they are spent or a primitive does not fit; then the staged primitives are tested,
// the last one first, until the result buffer is full. The walk state stays in the query, so a full buffer can be continued.
// A disabled input or primitive is passed over (0x82BB3540, 0x82BB3738). With m_resultsSet set, the end of the segment is drawn back to each
// nearer hit (0x82BB3778..0x82BB378C).
u32 VolumeLineQuery::GetIntersections()
{
    m_resCount     = 0;
    m_instVolCount = 0;
    m_tag          = 0;
    m_numTagBits   = 0;

    while ((m_currInput < m_numInputs || m_currVRef.volume != 0 || m_stackNext + m_primNext > 0) && m_resCount < m_resMax)
    {
        // Volumes are staged until the inputs and the stack are spent or no more fit.
        RwBool lbFull = 0;
        while ((m_currInput < m_numInputs || m_currVRef.volume != 0 || m_stackNext > 0) && !lbFull)
        {
            if (m_currVRef.volume == 0 && m_stackNext == 0 && m_currInput < m_numInputs)
            {
                const Volume* lpInput = m_inputVols[m_currInput];
                if (!(lpInput->muFlags & KU_VOLUMEFLAG_ISENABLED))
                {
                    ++m_currInput;
                    continue;
                }
                // ARTIST tests the result (0x82BB3584) and steps to the next input either way.
                if (AddVolumeRef(lpInput, m_inputMats ? m_inputMats[m_currInput] : 0, 0, 0))
                {
                    ++m_currInput;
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
                --m_stackNext;
                m_currVRef = m_stackVRefBuffer[m_stackNext];
            }

            m_tag        = m_currVRef.tag;
            m_numTagBits = m_currVRef.numTagBits;
            if (m_currVRef.volume->GetType() != VOLUMETYPEAGGREGATE)
            {
                if (AddPrimitiveRef(m_currVRef.volume, m_currVRef.tm, m_currVRef.tag, m_currVRef.numTagBits))
                {
                    m_currVRef.volume = 0;
                }
                else
                {
                    lbFull = 1;
                }
            }
            else
            {
                const math::vpu::Matrix44Affine* lpTransform;
                math::vpu::Matrix44Affine lComposed;
                if (m_currVRef.tm)
                {
                    lComposed = math::vpu::Mult(*m_currVRef.volume->GetRelativeTransform(), *m_currVRef.tm);
                    lpTransform = &lComposed;
                }
                else
                {
                    lpTransform = m_currVRef.volume->GetRelativeTransform();
                }
                if (m_currVRef.volume->mAggregateData.mpAggregate->LineIntersectionQuery(this, lpTransform))
                {
                    m_curSpatialMapQuery = 0;
                    m_aggIndex = 0;
                    m_currVRef.volume = 0;
                }
                else
                {
                    lbFull = 1;
                }
            }
        }

        // The staged primitives, the last one first.
        while (m_primNext > 0)
        {
            if (m_resCount >= m_resMax)
            {
                break;
            }
            const u32 luPrimitive = --m_primNext;
            const Volume* lpPrimitive = m_primVRefBuffer[luPrimitive].volume;
            const math::vpu::Matrix44Affine* lpTransform = m_primVRefBuffer[luPrimitive].tm;
            const f32 lfFatness = m_fatness;
            VolumeLineSegIntersectResult& lrResult = m_resBuffer[m_resCount];
            if (!(lpPrimitive->muFlags & KU_VOLUMEFLAG_ISENABLED))
            {
                continue;
            }
            if (lpPrimitive->LineSegIntersect(m_pt1, m_pt2, lpTransform, lrResult, lfFatness))
            {
                if (m_resultsSet != ALLLINEINTERSECTIONS && lrResult.lineParam < m_endClipVal)
                {
                    m_endClipVal = lrResult.lineParam;
                }
                lrResult.v = m_inputVols[m_currInput - 1];
                lrResult.vRef.volume = lpPrimitive;
                if (lpTransform)
                {
                    lrResult.vRef.tmContents = *lpTransform;
                    lrResult.vRef.tm = &lrResult.vRef.tmContents;
                }
                else
                {
                    lrResult.vRef.tm = 0;
                }
                lrResult.vRef.tag = m_primVRefBuffer[luPrimitive].tag;
                ++m_resCount;
            }
        }
    }
    return m_resCount;
}

// @ 0x82BB3820 -- `lwz r11, 0x1C(r3) ; stw 0, 0x100(r3) ; stw r11, 0x18(r3) ; b GetIntersections`.
u32 VolumeLineQuery::GetAllIntersections()
{
    m_resultsSet = ALLLINEINTERSECTIONS;
    m_resMax     = m_resBufferSize;
    return GetIntersections();
}
// ---- END VolumeLineQuery line walk ----

} // namespace collision
} // namespace rw
