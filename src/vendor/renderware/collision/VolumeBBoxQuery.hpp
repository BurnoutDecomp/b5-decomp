#pragma once

// rw::collision::VolumeBBoxQuery — the bounding-box overlap query object: it
// consumes a list of input volumes (walking aggregate volumes through a
// VolRef traversal stack) and stages every primitive whose AABB overlaps the
// query box into a VolRef result buffer. VolumeVolumeQuery embeds two of
// them (one per query side); the CgsSceneManager debug component owns a
// standalone one.
//
// Ground truth (X360 BURNOUT_X360_ARTIST.XEX):
//   rw::collision::VolumeBBoxQuery::AddVolumeRef           @ 0x82BBBC20
//   rw::collision::VolumeBBoxQuery::GetResourceDescriptor  @ 0x82BBBD38
//   rw::collision::VolumeBBoxQuery::Initialize             @ 0x82BBBD90
//   rw::collision::VolumeBBoxQuery::GetOverlaps            @ 0x82BBBDE8
//
// MEMBER BLOCK: canonical, from the DecFIGS DWARF (references/DecFIGS/
// dwarfdump/SDKs/EATech/include/cmn/rw/collision/volumebboxquery.h:287-318).
// Every console offset in the comments is attested by the wave-2 bodies
// (field-by-field priming by VolumeVolumeQuery::GetPrimitiveBBoxOverlaps
// @ 0x82BB3AB0 + the loads/stores of GetOverlaps/AddVolumeRef/Initialize).
// Native pointer words and aligned vector members preserve these offsets.
//
// This header lives apart from VolumeQuery.hpp on purpose: the by-value
// AABBox / VolRef embeds pull the SDKs/EATech vpu math headers, which must
// not reach the CgsSceneManager consumers of VolumeQuery.hpp (they carry the
// BrnCommonTypes vpu vocabulary).

#include "types.hpp"
#include <cstddef>
#include "vendor/renderware/collision/AABBox.hpp"        // AABBox (embedded m_aabb)
#include "vendor/renderware/collision/FeatureEdge.hpp"   // RwBool
#include "vendor/renderware/collision/VolRef.hpp"        // VolRef (embedded m_currVRef)

namespace rw
{
    struct Resource;
    struct ResourceDescriptor;

namespace collision
{
    struct Volume;   // CollisionVolume.hpp

    class VolumeBBoxQuery
    {
    public:
        // --- static factory entry points (called with no implicit `this`) ---

        static ResourceDescriptor GetResourceDescriptor(u32 luStackMax, u32 luResBufferSize);
        VolumeBBoxQuery(u32 luStackMax, u32 luResults, u32 luInstVolMax);
        static VolumeBBoxQuery* Initialize(const Resource& lrResource, u32 luStackMax, u32 luResBufferSize);

        // @ 0x82BBBDE8 -- the driver loop: consume the remaining input
        // volumes and the aggregate-traversal stack until both are empty or
        // a result buffer fills up (the query is resumable). Returns
        // m_primNext, the number of primitive refs staged this call.
        // (Console instance method, `this` in r3; kept in the committed
        // static-with-explicit-this shape its call sites already use.)
        u32 GetOverlaps();

        // DWARF volumebboxquery.h:158.
        VolRef* GetOverlapResultsBuffer() const { return m_primVRefBuffer; }

        // DWARF volumebboxquery.h:227. ARTIST expands it twice in VolumeVolumeQuery::GetPrimitiveBBoxOverlaps (0x82BB3CA8, 0x82BB3DC8).
        void InitQuery(const Volume** inputVols, const math::vpu::Matrix44Affine** inputMats, u32 numInputs, const AABBox& aabb)
        {
            m_inputVols = inputVols;
            m_inputMats = inputMats;
            m_numInputs = numInputs;
            m_currInput = 0;
            m_stackNext = 0;
            m_primNext = 0;
            m_currVRef.volume = 0;
            m_aggIndex = 0;
            m_curSpatialMapQuery = 0;
            m_instVolCount = 0;
            m_aabb = aabb;
            m_tag = 0;
            m_numTagBits = 0;
        }

        // DWARF volumebboxquery.h:271.
        s32 Finished() { return !(m_currInput < m_numInputs || m_currVRef.volume != 0 || m_stackNext > 0); }

        // --- instance entry points (this in r3) -----------------------------

        // @ 0x82BBBC20 -- stage a volume reference; aggregates go on the
        // traversal stack (a 0x80-stride VolRef record with the transform
        // rows cached inline), primitives divert to AddPrimitiveRef. Returns
        // 0 when the stack is full.
        u32 AddVolumeRef(const Volume* lpVol,
                            const math::vpu::Matrix44Affine* lpTm,
                            const AABBox& arBBox, u32 auTag, u8 auNumTagBits);

        // @ 0x82BB0478 -- stage a primitive reference in m_primVRefBuffer;
        // returns 0 when the result buffer is full. Canonical inline body
        // rwccore.h:2796-2818. HOMED 2026-08-18 (waveQ5 C1) in
        // VolumeBBoxQuery.cpp: the address has no per-address IDA export
        // (an export hole), which is why it read as "cross-TU, un-homed".
        u32 AddPrimitiveRef(const Volume* lpVol,
                               const math::vpu::Matrix44Affine* lpTm,
                               const AABBox& arBBox, u32 auTag, u8 auNumTagBits);

        // --- members (DWARF volumebboxquery.h:287-318; console offsets) -----
        const Volume**                    m_inputVols;   // +0x00  input volume array
        const math::vpu::Matrix44Affine** m_inputMats;   // +0x04  parallel matrix array (may be null)
        u32            m_numInputs;             // +0x08
        u32            m_currInput;             // +0x0C
        AABBox         m_aabb;                  // +0x10  the query box (0x20 bytes)
        VolRef*        m_stackVRefBuffer;       // +0x30  aggregate traversal stack
        VolRef         m_currVRef;              // +0x40  current ref (16-aligned, 0x80)
        u32            m_stackNext;             // +0xC0
        u32            m_stackMax;              // +0xC4
        VolRef*        m_primVRefBuffer;        // +0xC8  primitive result records
        u32            m_primNext;              // +0xCC
        u32            m_primBufferSize;        // +0xD0
        Volume*        m_instVolPool;           // +0xD4  instanced-volume pool
        u32            m_instVolCount;          // +0xD8
        u32            m_instVolMax;            // +0xDC
        u32            m_aggIndex;              // +0xE0  resumable aggregate cursor
        void*          m_spatialMapQueryMem;    // +0xE4  spatial-map query workspace
        void*          m_curSpatialMapQuery;    // +0xE8  live spatial-map query (resumable)
        u32            m_tag;                   // +0xEC  current tag context
        u8             m_numTagBits;            // +0xF0
    };

    CGS_STATIC_ASSERT((sizeof(VolumeBBoxQuery) == 0x100), "X360 bbox query header");
    CGS_STATIC_ASSERT((__alignof(VolumeBBoxQuery) == 16), "X360 bbox query alignment");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_stackVRefBuffer) == 0x30), "X360 bbox stack buffer");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_currVRef) == 0x40), "X360 bbox current ref");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_stackMax) == 0xC4), "X360 bbox stack capacity");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_primVRefBuffer) == 0xC8), "X360 bbox result buffer");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_instVolPool) == 0xD4), "X360 bbox instance pool");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_spatialMapQueryMem) == 0xE4), "X360 bbox workspace");
    CGS_STATIC_ASSERT((offsetof(VolumeBBoxQuery, m_numTagBits) == 0xF0), "X360 bbox tag bits");
// DWARF volumebboxquery.h:63, header-inline: ARTIST emits it with TriangleKDTreeProcedural's unit (0x82BB0478).
inline u32 VolumeBBoxQuery::AddPrimitiveRef(const Volume* lpVol, const math::vpu::Matrix44Affine* lpTm, const AABBox& arBBox,
                                               u32 auTag, u8 auNumTagBits)
{
    if (m_primNext >= m_primBufferSize)
    {
        return 0;
    }

    m_primVRefBuffer[m_primNext].volume = lpVol;
    if (lpTm)
    {
        m_primVRefBuffer[m_primNext].tmContents = *lpTm;
        m_primVRefBuffer[m_primNext].tm = &m_primVRefBuffer[m_primNext].tmContents;
    }
    else
    {
        m_primVRefBuffer[m_primNext].tm = 0;
    }
    m_primVRefBuffer[m_primNext].bBox = arBBox;
    m_primVRefBuffer[m_primNext].tag = auTag;
    m_primVRefBuffer[m_primNext].numTagBits = auNumTagBits;
    ++m_primNext;
    return 1;
}

}
}
