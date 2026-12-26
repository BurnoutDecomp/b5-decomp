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
namespace
{
    void ComposeLineTransform(math::vpu::Matrix44Affine& out,
                              const math::vpu::Matrix44Affine& left,
                              const math::vpu::Matrix44Affine& right)
    {
        const __vector4 tx = right.xAxis.mV, ty = right.yAxis.mV;
        const __vector4 tz = right.zAxis.mV, tw = right.wAxis.mV;
        const __vector4 lx = left.xAxis.mV, ly = left.yAxis.mV;
        const __vector4 lz = left.zAxis.mV, lw = left.wAxis.mV;
        __vector4 x = __vmulfp(__vspltw(lx, 0), tx);
        __vector4 y = __vmulfp(__vspltw(ly, 0), tx);
        __vector4 z = __vmulfp(__vspltw(lz, 0), tx);
        __vector4 w = __vmaddfp(__vspltw(lw, 0), tx, tw);
        x = __vmaddfp(__vspltw(lx, 1), ty, x);
        y = __vmaddfp(__vspltw(ly, 1), ty, y);
        z = __vmaddfp(__vspltw(lz, 1), ty, z);
        w = __vmaddfp(__vspltw(lw, 1), ty, w);
        out.xAxis.mV = __vmaddfp(__vspltw(lx, 2), tz, x);
        out.yAxis.mV = __vmaddfp(__vspltw(ly, 2), tz, y);
        out.zAxis.mV = __vmaddfp(__vspltw(lz, 2), tz, z);
        out.wAxis.mV = __vmaddfp(__vspltw(lw, 2), tz, w);
    }




}

// @ 0x82BB3230 -- stage one primitive. `cmplw m_primNext (+0xDC), m_primBufferSize (+0xE0) ; blt` -- a full
// buffer returns 0 and writes nothing; otherwise the entry m_primVRefBuffer[m_primNext] (+0xD8, `slwi 7`) is
// filled and m_primNext incremented, returning 1.
s32 VolumeLineQuery::AddPrimitiveRef(const Volume* lpVolume, const math::vpu::Matrix44Affine* lpTransform, u32 luTag,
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
s32 VolumeLineQuery::AddVolumeRef(const Volume* lpVolume, const math::vpu::Matrix44Affine* lpTransform, u32 luTag,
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

// @ 0x82BB3470 (an export hole; 235 words to the `b __restgprlr_23` at 0x82BB3818). r31 = this, r23 = 0.
//   0x82BB3490  m_resCount (+0x14) = 0, m_instVolCount (+0xE8) = 0, m_tag (+0x104) = 0, m_numTagBits (+0x108) = 0.
//   0x82BB34A0  THE OUTER LOOP. Nothing left -- m_currInput >= m_numInputs (cmplw), no current volume (+0x50) and
//               m_primNext + m_stackNext == 0 (`add.`) -- or no room (m_resCount >= m_resMax, cmplw) -> return
//               m_resCount (0x82BB3810).
//   0x82BB34DC  r29 (full) = 0. THE FILL LOOP (0x82BB34E0), left for the test loop when nothing is left to
//               stage (inputs consumed, no current volume, empty stack) or r29 is set:
//     0x82BB3510  with no current volume, an empty stack and an input left: the input m_inputVols[m_currInput]
//                 -- a disabled one (Volume::m_flags +0x5C bit 0 clear, `clrlwi. 31`) only advances
//                 m_currInput; otherwise AddVolumeRef(input, m_inputMats ? m_inputMats[i] : 0, 0, 0), its result
//                 NOT read (the `cmplwi r3, 0` at 0x82BB3584 is overwritten before any branch), and m_currInput++.
//     0x82BB3590  no current volume: an empty stack goes round again; else pop it, m_currVRef =
//                 m_stackVRefBuffer[--m_stackNext] (VolRef::operator= @0x82BB33E8).
//     0x82BB35D0  m_tag / m_numTagBits = the current reference's tag (+0xC0) / tag-bit byte (+0xC4).
//                 Not an aggregate: AddPrimitiveRef(volume, its transform word +0x54, tag, bits) -- 1 spends the
//                 reference (+0x50 = 0, 0x82BB36F0), 0 sets r29 (0x82BB3608).
//     0x82BB3610  an aggregate: its LineIntersectionQuery -- see the trap below.
//   0x82BB3800  THE TEST LOOP, while m_primNext > 0 (cmplwi ; bgt), last staged first:
//     0x82BB36F8  no room (m_resCount >= m_resMax) -> the outer loop. Else --m_primNext; the result record is
//                 m_resBuffer[m_resCount] (`mulli 0xD0`); r28 / r29 = the entry's volume / transform words.
//     0x82BB3738  a disabled volume is passed over (m_primNext already decremented).
//     0x82BB3744  the descriptor's lineSegIntersect (+0x18): (r3 = volume, r4 = &m_pt1 +0x20, r5 = &m_pt2 +0x30,
//                 r6 = the transform word, r7 = the result, f1 = m_fatness +0x40). 0 -> passed over.
//     0x82BB3770  a hit: with m_resultsSet (+0x100) != 0, m_endClipVal (+0xFC) = lineParam (+0x40) when lineParam
//                 is below it (`fcmpu ; bge` skips -- a NaN never clips); then result +0x50 (vRef volume) = r28,
//                 +0x00 (v) = m_inputVols[m_currInput - 1]; with a transform word its rows are copied to +0x60..
//                 and +0x54 aimed at them, else +0x54 = 0; +0xC0 (vRef tag) = the entry's tag (+0x70) -- the
//                 tag-bit byte (+0xC4) is NOT written; m_resCount++.
u32 VolumeLineQuery::GetIntersections()
{
    m_resCount     = 0;
    m_instVolCount = 0;
    m_tag          = 0;
    m_numTagBits   = 0;

    for (;;)
    {
        if (m_currInput >= m_numInputs && m_currVRef.volume == 0 && (m_primNext + m_stackNext) == 0)
        {
            break;
        }
        if (m_resCount >= m_resMax)
        {
            break;
        }

        // ---- the fill loop (0x82BB34DC..0x82BB36F4) ----------------------------------------------------------
        s32 liFull = 0;   // r29
        for (;;)
        {
            const u32 luCurrInput = m_currInput;   // r10
            const u32 luNumInputs = m_numInputs;   // r11
            if (luCurrInput >= luNumInputs && m_currVRef.volume == 0 && m_stackNext == 0)
            {
                break;
            }
            if (liFull != 0)
            {
                break;
            }

            if (m_currVRef.volume == 0 && m_stackNext == 0 && luCurrInput < luNumInputs)
            {
                const Volume* lpInput = m_inputVols[luCurrInput];
                if ((lpInput->muFlags & KU_VOLUMEFLAG_ISENABLED) == 0)
                {
                    m_currInput = luCurrInput + 1;
                    continue;
                }
                const math::vpu::Matrix44Affine* lpInputMat = (m_inputMats != 0) ? m_inputMats[luCurrInput] : 0;
                AddVolumeRef(lpInput, lpInputMat, 0, 0);   // the result is not read on the console either
                ++m_currInput;
            }

            if (m_currVRef.volume == 0)
            {
                if (m_stackNext == 0)
                {
                    continue;
                }
                --m_stackNext;
                m_currVRef = m_stackVRefBuffer[m_stackNext];
            }

            const Volume* lpVolume = m_currVRef.volume;
            m_tag        = m_currVRef.tag;
            m_numTagBits = m_currVRef.numTagBits;
            if (lpVolume->GetType() != VOLUMETYPEAGGREGATE)
            {
                if (AddPrimitiveRef(lpVolume,
                                    m_currVRef.tm,
                                    m_currVRef.tag, m_currVRef.numTagBits) == 0)
                {
                    liFull = 1;
                    continue;
                }
                m_currVRef.volume = 0;
                continue;
            }

            math::vpu::Matrix44Affine composed;
            const math::vpu::Matrix44Affine* aggregateTransform = lpVolume->GetRelativeTransform();
            if (m_currVRef.tm)
            {
                ComposeLineTransform(composed, *lpVolume->GetRelativeTransform(), *m_currVRef.tm);
                aggregateTransform = &composed;
            }
            Aggregate* aggregate = lpVolume->mAggregateData.mpAggregate;
            if (!aggregate->LineIntersectionQuery(this, aggregateTransform))
            {
                liFull = 1;
                continue;
            }
            m_curSpatialMapQuery = 0;
            m_aggIndex = 0;
            m_currVRef.volume = 0;
        }

        // ---- the test loop (0x82BB36F8..0x82BB380C) ----------------------------------------------------------
        while (m_primNext > 0)
        {
            if (m_resCount >= m_resMax)
            {
                break;
            }
            --m_primNext;
            VolumeLineSegIntersectResult& lrResult = m_resBuffer[m_resCount];
            const VolRef&       lrEntry     = m_primVRefBuffer[m_primNext];
            const Volume* lpPrimitive = lrEntry.volume;
            const math::vpu::Matrix44Affine* lpTransform = lrEntry.tm;
            if ((lpPrimitive->muFlags & KU_VOLUMEFLAG_ISENABLED) == 0) continue;
            const RwBool lbHit = lpPrimitive->LineSegIntersect(m_pt1, m_pt2, lpTransform, lrResult, m_fatness);
            if (lbHit == 0)
            {
                continue;
            }

            if (m_resultsSet != ALLLINEINTERSECTIONS && lrResult.lineParam < m_endClipVal)
            {
                m_endClipVal = lrResult.lineParam;
            }
            lrResult.vRef.volume = lrEntry.volume;
            lrResult.v = m_inputVols[m_currInput - 1];
            if (lpTransform)
            {
                lrResult.vRef.tmContents = *lpTransform;
                lrResult.vRef.tm = &lrResult.vRef.tmContents;
            }
            else lrResult.vRef.tm = 0;
            lrResult.vRef.tag = m_primVRefBuffer[m_primNext].tag;
            ++m_resCount;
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
