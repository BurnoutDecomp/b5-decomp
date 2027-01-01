// rw::collision::VolumeVolumeQuery. A file of its own in ARTIST and in the PS3 build: its VEC_EPSILON runs after VolumeLineQuery's (CRT slot
// 0x82CD3C64; PS3 start-up function 0xDD3C98, keyed to the constructor). The file name is ours.
#include "vendor/renderware/collision/VolumeQuery.hpp"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"

#include "vendor/renderware/collision/AABBox.hpp"
#include "vendor/renderware/collision/CollisionVolume.hpp"
#include "vendor/renderware/collision/Aggregate.hpp"
#include "vendor/renderware/collision/GPInstance.hpp"        // VolRef1xN / PPIR / PrimitiveBatchIntersect
#include "vendor/renderware/collision/VolRef.hpp"
#include "vendor/renderware/collision/VolumeBBoxQuery.hpp"   // the embedded sub-queries
#include "rw/rwcore_structs.h"
#include <new>
#include <cstring>


namespace rw
{
namespace collision
{
CGS_STATIC_ASSERT((sizeof(GPInstance) == 0xc0), "Native GPInstance stride");
CGS_STATIC_ASSERT((sizeof(VolumeVolumeQuery) == 0x48), "Native VolumeVolumeQuery size");
namespace
{
    const u32 KU_VOLUME_VOLUME_QUERY_HEADER_SIZE =
        (sizeof(VolumeVolumeQuery) + __alignof(VolumeBBoxQuery) - 1) & ~(__alignof(VolumeBBoxQuery) - 1);
}
CGS_STATIC_ASSERT((KU_VOLUME_VOLUME_QUERY_HEADER_SIZE == 0x50), "Native aligned VolumeVolumeQuery size");

VolumeVolumeQuery::VolumeVolumeQuery(u32 luVolumes, u32 luResults)
{
    m_volRefPairBufferSize = luResults;
    m_bBoxQueryAtoB = reinterpret_cast<VolumeBBoxQuery*>(reinterpret_cast<u8*>(this) + KU_VOLUME_VOLUME_QUERY_HEADER_SIZE);

    const u32 luSideSize = VolumeBBoxQuery::GetResourceDescriptor(luVolumes, luResults).m_baseResourceDescriptors[0].m_size;
    m_cullTable = 0;
    m_intersectionBufferMaxSize = m_volRefPairBufferSize;

    m_bBoxQueryBtoA = reinterpret_cast<VolumeBBoxQuery*>(reinterpret_cast<u8*>(m_bBoxQueryAtoB) + luSideSize);
    m_volRefPairBuffer = reinterpret_cast<VolRef1xN*>(reinterpret_cast<u8*>(m_bBoxQueryBtoA) + luSideSize);
    m_intersectionBuffer = reinterpret_cast<PrimitivePairIntersectResult*>(
        reinterpret_cast<u8*>(m_volRefPairBuffer) + 2 * sizeof(void*) * m_volRefPairBufferSize);
    m_instancingSPR = reinterpret_cast<GPInstance*>(m_intersectionBuffer + luResults);
}

VolumeVolumeQuery* VolumeVolumeQuery::Initialize(const Resource& lrResource, u32 luVolumes, u32 luResults)
{
    // A valid backing buffer is required by both embedded query initializers.
    VolumeVolumeQuery* lpQuery = new (lrResource.m_baseResources[0]) VolumeVolumeQuery(luVolumes, luResults);
    VolumeBBoxQuery::Initialize(Resource(lpQuery->m_bBoxQueryAtoB), luVolumes, luResults);
    VolumeBBoxQuery::Initialize(Resource(lpQuery->m_bBoxQueryBtoA), luVolumes, luResults);
    return lpQuery;
}

ResourceDescriptor VolumeVolumeQuery::GetResourceDescriptor(u32 luVolumes, u32 luResults)
{
    u32 luSize = KU_VOLUME_VOLUME_QUERY_HEADER_SIZE
        + 2 * VolumeBBoxQuery::GetResourceDescriptor(luVolumes, luResults).GetSize();
    luSize += (2 * sizeof(void*) + sizeof(PrimitivePairIntersectResult) + sizeof(GPInstance)) * luResults;
    luSize += sizeof(GPInstance);
    return ResourceDescriptor(luSize, __alignof(VolumeBBoxQuery));
}

// ===========================================================================
// rw::collision::VolumeVolumeQuery::GetPrimitiveBBoxOverlaps  @ 0x82BB3AB0
//
// Per input volume, while staging space remains:
//   1. both sides' boxes are built and padded. The larger side is queried first against the smaller side's box;
//   2. the box around the first pass's results, padded, is what the smaller side is queried against;
//   3. each second-pass reference heads a VolRef1xN group of the first-pass references whose boxes overlap its padded box, unless the
//      cull table excludes their two groups.
// The staging budget counts bytes: 12 for a group's header (given back when the group stays empty) and 4 for a pair.
// Returns the number of staged pairs.
// ===========================================================================
int VolumeVolumeQuery::GetPrimitiveBBoxOverlaps()
{
    using namespace math::vpu;

    const Vector3 padding(m_padding, m_padding, m_padding);

    AABBox queryBBox;
    m_queryVol->GetBBox(m_queryMtx, 0, queryBBox);
    // The box's volume, x * (y * z): ARTIST multiplies y and z first (0x82BB3B68, 0x82BB3C44); the PS3 reads x, y, z in this order (0xDD4170..0xDD41CC).
    const f32 queryBBoxVolume = (static_cast<f32>(queryBBox.Max().X()) - static_cast<f32>(queryBBox.Min().X()))
                              * ((static_cast<f32>(queryBBox.Max().Y()) - static_cast<f32>(queryBBox.Min().Y()))
                                 * (static_cast<f32>(queryBBox.Max().Z()) - static_cast<f32>(queryBBox.Min().Z())));
    queryBBox.Set(queryBBox.Min() - padding, queryBBox.Max() + padding);

    u32 bytesLeft = m_volRefPairBufferSize * 2 * sizeof(VolRef*);
    VolRef1xN* group = m_volRefPairBuffer;
    VolRef* refsAtoB = m_bBoxQueryAtoB->GetOverlapResultsBuffer();
    VolRef* refsBtoA = m_bBoxQueryBtoA->GetOverlapResultsBuffer();

    m_volRefPairCount = 0;
    m_volRef1xNCount = 0;

    while (bytesLeft >= sizeof(VolRef1xN) && m_currInput < m_numInputs)
    {
        AABBox inputBBox;
        const AABBox* smallBBox = &inputBBox;
        const Volume* volA = m_queryVol;
        const Matrix44Affine* mtxA = m_queryMtx;
        const Volume* volB = m_inputVols[m_currInput];
        const Matrix44Affine* mtxB = m_inputMats ? m_inputMats[m_currInput] : 0;

        volB->GetBBox(mtxB, 0, inputBBox);
        RwBool swapped = 0;
        const f32 inputBBoxVolume = (static_cast<f32>(inputBBox.Max().X()) - static_cast<f32>(inputBBox.Min().X()))
                                  * ((static_cast<f32>(inputBBox.Max().Y()) - static_cast<f32>(inputBBox.Min().Y()))
                                     * (static_cast<f32>(inputBBox.Max().Z()) - static_cast<f32>(inputBBox.Min().Z())));
        inputBBox.Set(inputBBox.Min() - padding, inputBBox.Max() + padding);

        if (queryBBoxVolume < inputBBoxVolume)
        {
            volA = volB;
            mtxA = mtxB;
            volB = m_queryVol;
            mtxB = m_queryMtx;
            smallBBox = &queryBBox;
            swapped = 1;
        }

        m_bBoxQueryAtoB->InitQuery(&volA, mtxA == 0 ? 0 : &mtxA, 1, *smallBBox);
        const u32 numAtoB = m_bBoxQueryAtoB->GetOverlaps();
        if (numAtoB)
        {
            AABBox bboxAtoB = refsAtoB[0].bBox;
            for (u32 i = 1; i < numAtoB; ++i)
            {
                const AABBox& bbox = refsAtoB[i].bBox;
                bboxAtoB = AABBox(Min(bboxAtoB.Min(), bbox.Min()), Max(bboxAtoB.Max(), bbox.Max()));
            }
            bboxAtoB.Set(bboxAtoB.Min() - padding, bboxAtoB.Max() + padding);

            m_bBoxQueryBtoA->InitQuery(&volB, &mtxB, 1, bboxAtoB);
            const u32 numBtoA = m_bBoxQueryBtoA->GetOverlaps();
            for (u32 b = 0; b < numBtoA && bytesLeft >= sizeof(VolRef1xN); ++b)
            {
                bytesLeft -= sizeof(VolRef1xN) - sizeof(VolRef*);
                AABBox bbox = refsBtoA[b].bBox;
                group->vRefsNCount = 0;
                group->volumesSwapped = swapped;
                group->vRef1 = &refsBtoA[b];
                bbox.Set(bbox.Min() - padding, bbox.Max() + padding);

                for (u32 a = 0; a < numAtoB && bytesLeft >= sizeof(VolRef*); ++a)
                {
                    if (m_cullTable && m_cullTable->GetBit(refsBtoA[b].volume->muGroupID, refsAtoB[a].volume->muGroupID))
                    {
                        continue;
                    }
                    if (refsAtoB[a].bBox.Overlaps(bbox))
                    {
                        bytesLeft -= sizeof(VolRef*);
                        group->vRefsN[group->vRefsNCount] = &refsAtoB[a];
                        ++group->vRefsNCount;
                        ++m_volRefPairCount;
                    }
                }

                if (group->vRefsNCount)
                {
                    group = group->NextGroup();
                    ++m_volRef1xNCount;
                }
                else
                {
                    bytesLeft += sizeof(VolRef1xN) - sizeof(VolRef*);
                }
            }
        }

        ++m_currInput;
    }

    return m_volRefPairCount;
}

// ===========================================================================
// rw::collision::VolumeVolumeQuery::GetPrimitiveIntersections  @ 0x82BB3FF0
// Called by: CgsSceneManager::LooseOctree::VolumeTestRecursive,
//            CgsSceneManager::OverlapCullingModule::DoPairQuery,
//            CgsSceneManager::FineIntersectionTestModule::ComputeVolumeTestDeepest,
//            CgsSceneManager::FineIntersectionTestModule::ComputeVolumeTestFine.
//
// Stage the broad-phase overlap groups, then batch-intersect them; returns
// the number of narrow-phase intersections written to m_intersectionBuffer
// (the bbox pass's own pair count is discarded, exactly as the asm ignores
// the r3 of the first bl). No VMX in this body -- it is a straight-line
// two-call wrapper (the lfs f1, 0x14(r31) is the padding argument); the
// wave-1 declaration-only FLAG is lifted.
// ===========================================================================
int VolumeVolumeQuery::GetPrimitiveIntersections()
{
    GetPrimitiveBBoxOverlaps();                                 // bl 0x82BB3AB0 (result unused)

    const int liIntersections = PrimitiveBatchIntersect(
        m_intersectionBuffer,                                   // r3 <- lwz 0x30(r31)
        m_intersectionBufferMaxSize,                            // r4 <- lwz 0x34(r31)
        m_instancingSPR,                                        // r5 <- lwz 0x2C(r31)
        m_volRefPairBuffer,                                     // r6 <- lwz 0x18(r31)
        static_cast<s32>(m_volRef1xNCount),                     // r7 <- lwz 0x28(r31)
        m_padding);                                             // f1 <- lfs 0x14(r31)

    return liIntersections;
}

} // namespace collision
} // namespace rw
