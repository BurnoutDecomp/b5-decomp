// CgsSceneManager::FineIntersectionTestModule — fine (narrow-phase) intersection test
// stage of the SceneManager. Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct @ 0x828B0BF0   (EXECUTED in boot trace)
//   Prepare   @ 0x828AA630
//   Release   @ 0x828AA730
//   ComputeLineTestFine @ 0x828C7D70   (giant VMX128 narrow-phase loop)
//
// Construct partitions the two embedded scratch buffers into a VolumeVolumeQuery and a
// VolumeLineQuery and asserts the budgeted buffer sizes are large enough. Prepare/Release
// drive a two-step START -> MANAGER -> DONE handshake over the stage enums (post-increment
// asserts the stage never overruns DONE).
//
// Release's START arm falls through into the MANAGER arm. The four Compute* entry points are in
// CgsFineIntersectionTestModule_wSQ1.cpp.

#include "GameShared/GameClasses/SceneManager/FineIntersectionTestModule/CgsFineIntersectionTestModule.h"

#include "rw/rwcore_structs.h"
#include <cstddef>  // offsetof

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "vendor/renderware/collision/VolumeQuery.hpp"

#define CGS_ARTIST_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\FineIntersectionTestModule/CgsFineIntersectionTestModule.cpp"

namespace CgsSceneManager
{

// ---------------------------------------------------------------------------
// Construct @ 0x828B0BF0
//
// Sizes and constructs both query objects inside the in-class scratch buffers. The X360
// build budgets 0x49000 (299008) bytes for the volume-volume query and 0x10800 (67584)
// bytes for the volume-line query and asserts the actual GetResourceDescriptor size fits.
// Both queries are sized for 100 volumes / 100 results (the 0x64 immediates).
// ---------------------------------------------------------------------------
void FineIntersectionTestModule::Construct()
{
    mePrepareStage  = E_FINE_INTERSECTION_PREPARE_START;            // word 91648 <- 0
    meReleaseStage  = E_FINE_INTERSECTION_RELEASE_DONE;             // word 91649 <- 2
    mpVolumeManager = 0;                                      // word 91652 <- 0
    mpEntityManager = 0;                                      // word 91653 <- 0

    const rw::ResourceDescriptor lVolumeVolumeDescriptor =
        rw::collision::VolumeVolumeQuery::GetResourceDescriptor(100, 100);
    CGS_ASSERT_AT(lVolumeVolumeDescriptor.m_baseResourceDescriptors[0].m_size <= KU_VOLUME_VOLUME_QUERY_BUFFER_SIZE,
                  "VolumeVolumeQueryMem is too small", CGS_ARTIST_ASSERT_FILE, 63);
    const rw::Resource lVolumeVolumeResource(macVolumeVolumeQueryBuffer);
    mpVolumeVolumeQuery = rw::collision::VolumeVolumeQuery::Initialize(lVolumeVolumeResource, 100, 100);

    const rw::ResourceDescriptor lVolumeLineDescriptor =
        rw::collision::VolumeLineQuery::GetResourceDescriptor(100, 100);
    CGS_ASSERT_AT(lVolumeLineDescriptor.m_baseResourceDescriptors[0].m_size <= KU_VOLUME_LINE_QUERY_MEM_SIZE,
                  "VolumeLineQueryMem is too small", CGS_ARTIST_ASSERT_FILE, 73);
    const rw::Resource lVolumeLineResource(macVolumeLineQueryBuffer);
    mpVolumeLineQuery = rw::collision::VolumeLineQuery::Initialize(lVolumeLineResource, 100, 100);
}

// ---------------------------------------------------------------------------
// Destruct @ 0x828B (DWARF: no body emitted — the X360 destruct is a trivial teardown;
// the query objects live in the in-class scratch buffers so there is nothing to free).
// ---------------------------------------------------------------------------
void FineIntersectionTestModule::Destruct()
{
}

// ---------------------------------------------------------------------------
// Prepare @ 0x828AA630
//
// Two-step handshake. Entry stage 0 (START): wire up the managers, advance START->MANAGER
// ->DONE. Entry stage 1 (MANAGER): advance MANAGER->DONE. Entry stage 2 (DONE): reset to
// START and run the full advance. Any other value asserts. On completion the release stage
// is reset to START and the function returns true. Each post-increment asserts the stage
// never exceeds E_FINE_INTERSECTION_PREPARE_DONE.
//
// VERIFIED 2026-09-25 against ARTIST: MATCH. 0x828AA660 `cmplwi stage, 1 ; blt START ; beq MANAGER`, 0x828AA66C
// `cmplwi stage, 3 ; blt 0x828AA6A0` (DONE: stage = START, then the START arm), else "Unrecognised release state"
// (li r5, 0x7A = :122) and 0. START: +0x59814 (mpEntityManager) = r4, +0x59810 (mpVolumeManager) = r5, then the
// two inlined increments (:137 asserts); 0x828AA714 meReleaseStage (+0x59804) = START, return 1.
// ---------------------------------------------------------------------------
bool FineIntersectionTestModule::Prepare(EntityManager* lpEntityManager, VolumeManager* lpVolumeManager)
{
    switch (mePrepareStage)
    {
    case E_FINE_INTERSECTION_PREPARE_DONE:
        mePrepareStage = E_FINE_INTERSECTION_PREPARE_START;
        // Fall through and start a new preparation cycle.
    case E_FINE_INTERSECTION_PREPARE_START:
        mpEntityManager = lpEntityManager;
        mpVolumeManager = lpVolumeManager;
        mePrepareStage++;
        break;
    case E_FINE_INTERSECTION_PREPARE_MANAGER:
        break;
    default:
        CGS_FAIL_AT("Unrecognised release state", CGS_ARTIST_ASSERT_FILE, 122);
        return false;
    }

    mePrepareStage++;
    meReleaseStage = E_FINE_INTERSECTION_RELEASE_START;
    return true;
}

// ---------------------------------------------------------------------------
// Release
//
// Mirror handshake over meReleaseStage. The stage word advances through the enum's
// post-increment operator, which asserts the stage never passes RELEASE_DONE. From START
// the function advances START -> MANAGER and then falls into the MANAGER arm, so one call
// from START ends at DONE (the same shape as Prepare). From MANAGER it advances to DONE.
// DONE drops straight through. Any value of 3 or more asserts "Unrecognised release state"
// and returns false. On completion the prepare stage is reset to START and the function
// returns true.
// ---------------------------------------------------------------------------
bool FineIntersectionTestModule::Release()
{
    switch (meReleaseStage)
    {
    case E_FINE_INTERSECTION_RELEASE_START:
        meReleaseStage++;
        // Fall through to the manager stage.
    case E_FINE_INTERSECTION_RELEASE_MANAGER:
        meReleaseStage++;
        break;
    case E_FINE_INTERSECTION_RELEASE_DONE:
        break;
    default:
        CGS_FAIL_AT("Unrecognised release state", CGS_ARTIST_ASSERT_FILE, 162);
        return false;
    }

    mePrepareStage = E_FINE_INTERSECTION_PREPARE_START;
    return true;
}

// ---------------------------------------------------------------------------
// Compute* narrow-phase queries -- ComputeLineTestFine @0x828C7D70, ComputeLineTestNearest
// @0x828C8CC8, ComputeVolumeTestDeepest @0x828C90D0, ComputeVolumeTestFine @0x828C93C8.
//
// They live in CgsFineIntersectionTestModule_wSQ1.cpp.
// ---------------------------------------------------------------------------

// Never called at runtime; pins the asm-attested member byte offsets.
void FineIntersectionTestModule::_AssertLayout()
{
    CGS_STATIC_ASSERT((sizeof(u8) == 1), "u8 must be one byte");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, macVolumeVolumeQueryBuffer) == 0x00000),
                  "macVolumeVolumeQueryBuffer @ +0x00000");
    // NOT X360: the host VolumeVolumeQuery buffer is KU_VOLUME_VOLUME_QUERY_BUFFER_SIZE (0x49600), so everything
    // after it sits 0x600 later than the console's +0x49000 / +0x59800 / +0x59804 / +0x59808 / +0x5980C; the
    // contiguity the console offsets encode is what stays pinned.
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, macVolumeLineQueryBuffer) == KU_VOLUME_VOLUME_QUERY_BUFFER_SIZE),
                  "macVolumeLineQueryBuffer follows the VolumeVolumeQuery buffer (console +0x49000)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, mePrepareStage) ==
                      KU_VOLUME_VOLUME_QUERY_BUFFER_SIZE + KU_VOLUME_LINE_QUERY_MEM_SIZE),
                  "mePrepareStage follows the VolumeLineQuery buffer (console +0x59800)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, meReleaseStage) == offsetof(FineIntersectionTestModule, mePrepareStage) + 4),
                  "meReleaseStage (console +0x59804)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, miTextX) == offsetof(FineIntersectionTestModule, mePrepareStage) + 8),
                  "miTextX (console +0x59808)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, miTextY) == offsetof(FineIntersectionTestModule, mePrepareStage) + 12),
                  "miTextY (console +0x5980C)");
    // The trailing pointer members (mpVolumeManager/mpEntityManager/mpVolumeVolumeQuery/
    // mpVolumeLineQuery) sit at X360 byte offsets +0x59810/+0x59814/+0x59818/+0x5981C with
    // 32-bit pointer widths. On the x64 PC build pointers are 8 bytes, so their absolute
    // offsets necessarily diverge; only their relative ORDER is pinned (asserted below).
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, mpVolumeManager) <
                      offsetof(FineIntersectionTestModule, mpEntityManager)),
                  "mpVolumeManager precedes mpEntityManager (X360 +0x59810 < +0x59814)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, mpEntityManager) <
                      offsetof(FineIntersectionTestModule, mpVolumeVolumeQuery)),
                  "mpEntityManager precedes mpVolumeVolumeQuery (X360 +0x59814 < +0x59818)");
    CGS_STATIC_ASSERT((offsetof(FineIntersectionTestModule, mpVolumeVolumeQuery) <
                      offsetof(FineIntersectionTestModule, mpVolumeLineQuery)),
                  "mpVolumeVolumeQuery precedes mpVolumeLineQuery (X360 +0x59818 < +0x5981C)");
}

}  // namespace CgsSceneManager

// FOLDED FROM CgsFineIntersectionTestModule_wSQ1.cpp
// FineIntersectionTestModule scene-query implementations, split during wave SQ1.
// ARTIST: LineTestFine828C7D70, LineTestNearest828C8CC8,
// VolumeTestDeepest828C90D0, VolumeTestFine828C93C8.
// Construct/Prepare and the vendor query walkers are mounted. LineTestFine has both of
// its arms: the primitive-volume arm used by triggers, and the clustered-mesh fast path
// for aggregate volumes.

#include "GameShared/GameClasses/SceneManager/FineIntersectionTestModule/CgsFineIntersectionTestModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"        // EntityId, K_INVALID_ENTITY_ID
#include "GameShared/GameClasses/SceneManager/CgsEntityManager.h"   // GetEntityIdByIndex / GetFirstEntityVolumeInstance / GetVolumeInstance
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstance.h"  // VolumeInstance
#include "GameShared/GameClasses/SceneManager/CgsVolumeManager.h"   // GetVolumeTypeFlags / GetRwVolume
#include "vendor/renderware/collision/CollisionVolume.hpp"          // rw::collision::Volume
#include "vendor/renderware/collision/GPInstance.hpp"               // PrimitivePairIntersectResult
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"   // RTINTSECEPSILON_VecFloat / RTINTSECEDGEEPS_VecFloat
#include "vendor/renderware/collision/LineSegIntersect.hpp"         // VolumeLineSegIntersectResult (the line walk's results)
#include "vendor/renderware/collision/VolumeQuery.hpp"              // rw::collision::VolumeVolumeQuery / VolumeLineQuery
#include "vendor/renderware/collision/ClusteredMesh.hpp"            // rw::collision::ClusteredMesh (the aggregate fast path)
#include "vendor/renderware/collision/ClusteredMeshCluster.hpp"     // rw::collision::ClusteredMeshCluster
#include "vendor/renderware/collision/KdTreeLineQuery.hpp"          // rw::collision::KdTreeLineQuery / KdTree

#include <cmath>     // std::sqrt (the reciprocal-square-root estimate)
#include "types.hpp"   // uintptr_t (the serialised mesh's pointer words)
#include <cstring>   // std::memcpy (the vertex words)

namespace CgsSceneManager
{
    // ARTIST 0x828C7D70 (DWARF :195). Every point where the segment meets the candidate entities' collision volumes. A clustered mesh is
    // walked here, unit by unit, without its transform; any other volume goes through the volume line query. The results keep the internal
    // entity and instance indices, which ProcessLineTestFine resolves.
    void FineIntersectionTestModule::ComputeLineTestFine(const InEventLineTestFine* lpQuery,
                                                         OutEventLineTestFineResult* lpOutResult,
                                                         FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray* lpResultsOut)
    {
        s32 liNumEntities = lpQuery->mu16NumEntities;
        s32 liIndex;
        s32 liOutIntersectionCount = 0;
        u32 lxComparisonMask;
        u32 lxExcludeEntityBits;
        LineTestIntersection* lpFirstResult = NULL;

        if (lpQuery->mu16ExcludeEntityIndex != 0xFFFF)
        {
            const EntityId lExcludeEntityID = mpEntityManager->GetEntityIdByIndex(lpQuery->mu16ExcludeEntityIndex);
            lxComparisonMask    = lpQuery->mbExcludeParts ? lExcludeEntityID.GetPartComparisonMask() : ~0u;
            lxExcludeEntityBits = lxComparisonMask & static_cast<u32>(lExcludeEntityID);
        }
        else
        {
            lxExcludeEntityBits = static_cast<u32>(K_INVALID_ENTITY_ID);
            lxComparisonMask    = ~0u;
        }

        CGS_ASSERT_AT(lpOutResult != 0, "lpOutResult != NULL", CGS_ARTIST_ASSERT_FILE, 228);
        lpOutResult->mQueryId = lpQuery->mQueryId;

        for (liIndex = 0; liIndex < liNumEntities; ++liIndex)
        {
            const u16 lu16EntityIndex = lpQuery->mpau16EntityIndices[liIndex];
            s32 liVolumeInstanceIndex;
            const u32 luEntityID = static_cast<u32>(mpEntityManager->GetEntityIdByIndex(lu16EntityIndex));
            const VolumeInstance* lpVolumeInstance;

            if ((luEntityID & lxComparisonMask) == lxExcludeEntityBits)
            {
                continue;
            }

            lpVolumeInstance = mpEntityManager->GetFirstEntityVolumeInstance(lu16EntityIndex, &liVolumeInstanceIndex);
            while (lpVolumeInstance != 0)
            {
                const s32 liVolumeIndex = lpVolumeInstance->miVolumeIndex;
                const VolumeManagerVolume::VolumeTypeFlags lxVolumeTypeFlags = mpVolumeManager->GetVolumeTypeFlags(liVolumeIndex);

                if ((lxVolumeTypeFlags & lpQuery->mxVolumeTypeFlags) != 0)
                {
                    const rw::collision::Volume* lpVolume = mpVolumeManager->GetRwVolume(liVolumeIndex);
                    const Matrix44Affine* lpMatrix = &lpVolumeInstance->mWorldSpaceTransform;
                    const u32 lVolumeType = lpVolume->GetType();   // DWARF: an rw::collision::VolumeType, which this library's headers do not declare

                    if (lVolumeType == 6)   // an aggregate, the type of volume handler 0x82F919D0
                    {
                        Vector3 lineStart = lpQuery->mLineStart;
                        Vector3 lineDelta = lpQuery->mLineEnd - lineStart;
                        Vector3 lineEnd = lineStart + lineDelta;

                        rw::collision::ClusteredMesh* lpCM = static_cast<rw::collision::ClusteredMesh*>(lpVolume->mAggregateData.mpAggregate);
                        rw::collision::KDTree* kdTree = lpCM->GetKDTree();

                        rw::collision::KdTreeLineQuery kdTreeLineQuery(kdTree, lineStart, lineEnd, 0.0f);
                        rw::collision::ClusterParams clusterParams = lpCM->GetClusterParams();

                        // A leaf entry holds the cluster above the unit's byte offset; the flag 4 widens the offset from 16 to 20 bits.
                        u32 shift = 16 + (clusterParams.mFlags & 4);
                        u32 mask = (1 << shift) - 1;
                        u32 index, unitCount, i, offset;

                        while (kdTreeLineQuery.GetNext(index, unitCount))
                        {
                            offset = index & mask;
                            index >>= shift;

                            for (i = 0; i < unitCount; ++i)
                            {
                                Vector3 v[4];
                                rw::collision::ClusteredMeshCluster& cluster = lpCM->GetCluster(index);
                                u32 unitType;
                                u8* data = cluster.UnitData() + offset;

                                unitType = data[0] & rw::collision::UNITTYPE_MASK;
                                const u32 triangleMask = ~(-static_cast<s32>(unitType ^ 1) >> 31);
                                const u32 quadMask = ~(-static_cast<s32>(unitType ^ rw::collision::UNITTYPE_QUAD) >> 31);
                                const u32 triListMask = ~(-static_cast<s32>(unitType ^ rw::collision::UNITTYPE_TRILIST) >> 31);

                                const u32 triCount = (quadMask & 2) + (triangleMask & 1) + (triListMask & data[1]);
                                u8* vIndex = data + 1 + (triListMask & 1);

                                cluster.Get4Vertices(v, vIndex[0], vIndex[1], vIndex[2], vIndex[3], clusterParams.mVertexCompressionGranularity);

                                Vector3 position, triParam;
                                rw::math::vpu::VecFloat lineParam;
                                u32 groupID;
                                u32 surfaceID;

                                if (rw::collision::TriangleLineSegIntersect(v[0], v[1], v[2], lineStart, lineDelta, position, lineParam, triParam))
                                {
                                    LineTestIntersection lTempResult;

                                    cluster.GetGroupAndSurfaceId(offset, lpCM->GetClusterParams(), groupID, surfaceID);

                                    lTempResult.mEntityId = lu16EntityIndex;
                                    lTempResult.mVolumeInstanceId = liVolumeInstanceIndex;
                                    lTempResult.mfLineParam = rw::math::vpu::Dot(position - lpQuery->mLineStart, rw::math::vpu::Normalize(lpQuery->mLineEnd - lpQuery->mLineStart));
                                    lTempResult.mPosition = position;
                                    lTempResult.mNormal = rw::math::vpu::Normalize(lpQuery->mLineStart - lpQuery->mLineEnd);
                                    lTempResult.mu16MaterialTag = static_cast<u16>(surfaceID);
                                    lTempResult.mu16GroupTag = static_cast<u16>(groupID);

                                    if (lpFirstResult == NULL)
                                    {
                                        lpResultsOut->Append(lTempResult);
                                        lpFirstResult = &lpResultsOut->GetItem(lpResultsOut->GetLength() - 1);
                                    }
                                    else
                                    {
                                        lpResultsOut->Append(lTempResult);
                                    }
                                    ++liOutIntersectionCount;
                                }

                                if (triCount > 1)
                                {
                                    if (rw::collision::TriangleLineSegIntersect(v[3], v[2], v[1], lineStart, lineDelta, position, lineParam, triParam))
                                    {
                                        LineTestIntersection lTempResult;

                                        cluster.GetGroupAndSurfaceId(offset, lpCM->GetClusterParams(), groupID, surfaceID);

                                        lTempResult.mEntityId = lu16EntityIndex;
                                        lTempResult.mVolumeInstanceId = liVolumeInstanceIndex;
                                        lTempResult.mfLineParam = rw::math::vpu::Dot(position - lpQuery->mLineStart, rw::math::vpu::Normalize(lpQuery->mLineEnd - lpQuery->mLineStart));
                                        lTempResult.mPosition = position;
                                        lTempResult.mNormal = rw::math::vpu::Normalize(lpQuery->mLineStart - lpQuery->mLineEnd);
                                        lTempResult.mu16MaterialTag = static_cast<u16>(surfaceID);
                                        lTempResult.mu16GroupTag = static_cast<u16>(groupID);

                                        if (lpFirstResult == NULL)
                                        {
                                            lpResultsOut->Append(lTempResult);
                                            lpFirstResult = &lpResultsOut->GetItem(lpResultsOut->GetLength() - 1);
                                        }
                                        else
                                        {
                                            lpResultsOut->Append(lTempResult);
                                        }
                                        ++liOutIntersectionCount;
                                    }
                                }

                                offset += lpCM->GetCluster(index).GetUnitSize(offset, lpCM->mClusterParams);
                                if (offset >= cluster.muUnitDataSize)
                                {
                                    ++index;
                                    offset = 0;
                                }
                            }
                        }
                    }
                    else
                    {
                        mpVolumeLineQuery->InitQuery(&lpVolume, &lpMatrix, 1, lpQuery->mLineStart, lpQuery->mLineEnd, 0.0f);
                        while (!mpVolumeLineQuery->Finished())
                        {
                            u32 liNumResults = mpVolumeLineQuery->GetAllIntersections();
                            if (liNumResults != 0)
                            {
                                u32 liResult;
                                rw::collision::VolumeLineSegIntersectResult* lpResultsBuffer = mpVolumeLineQuery->m_resBuffer;

                                for (liResult = 0; liResult < liNumResults; ++liResult)
                                {
                                    rw::collision::VolumeLineSegIntersectResult* lpResult = &lpResultsBuffer[liResult];
                                    LineTestIntersection lTempResult;

                                    lTempResult.mEntityId = lu16EntityIndex;
                                    lTempResult.mVolumeInstanceId = liVolumeInstanceIndex;
                                    lTempResult.mfLineParam = lpResult->lineParam;
                                    lTempResult.mPosition = lpResult->position;
                                    lTempResult.mNormal = lpResult->normal;
                                    if (lpResult->vRef.volume != NULL)
                                    {
                                        lTempResult.mu16MaterialTag = static_cast<u16>(lpResult->vRef.volume->muSurfaceID);
                                        lTempResult.mu16GroupTag = static_cast<u16>(lpResult->vRef.volume->muGroupID);
                                    }
                                    else
                                    {
                                        lTempResult.mu16MaterialTag = 0;
                                        lTempResult.mu16GroupTag = 0;
                                    }

                                    if (lpFirstResult == NULL)
                                    {
                                        lpResultsOut->Append(lTempResult);
                                        lpFirstResult = &lpResultsOut->GetItem(lpResultsOut->GetLength() - 1);
                                    }
                                    else
                                    {
                                        lpResultsOut->Append(lTempResult);
                                    }
                                    ++liOutIntersectionCount;
                                }
                            }
                        }
                    }
                }

                lpVolumeInstance = mpEntityManager->GetNextEntityVolumeInstance(lpVolumeInstance, &liVolumeInstanceIndex);
            }
        }

        lpOutResult->miNumResults = liOutIntersectionCount;
        lpOutResult->mpaResults = lpFirstResult;
    }


    // =========================================================================================
    // ComputeLineTestNearest @ 0x828C8CC8 -- RECONSTRUCTED 2026-09-25 (crash parity FX-FOLLOWUPS stage a); it was a
    // LOUD trap here. Where does the segment first meet the candidate entities' collision volumes? One
    // VolumeLineQuery walk per volume instance whose volume-type flags meet the query's; the smallest line
    // parameter over every result of every batch, instance and entity wins.
    //   r3 = this (r17), r4 = lpQuery (r21), r5 = lpOutResult (r30).
    //   0x828C8CF4  f31 = flt_820F259C (0x7F7FFFFF, FLT_MAX) -- the nearest so far; it is NEVER reset.
    //   0x828C8D10  query+0x2A (exclude index) != 0xFFFF: mask = query+0x2D (mbExcludeParts) ? 0xFFFFFC00 :
    //               0xFFFFFFFF (`subfic 0 ; subfe ; rlwinm 0,31,21 ; addi -1`), exclude = mask & the excluded
    //               entity's id (the inlined GetEntityIdByIndex, the :301 assert, `lwz 0(r3)`);
    //               == 0xFFFF: exclude = dword_82F33F64 (0xFFFFFFFF, K_INVALID_ENTITY_ID), mask = -1.
    //   0x828C8D9C  out+0x3A (mbIntersection) = 0, out+0x36 / +0x38 (the two tags) = 0, out+0x00 = query+0x20
    //               (mQueryId). Nothing else is written unless a result wins.
    //   0x828C8E10  per candidate i < query+0x28 (u16), entity index query+0x24[i]: (mask & id) == exclude -> next
    //               candidate (0x828C8E60 `cmplw ; beq` -- an EQUALITY, unlike ComputeVolumeTestDeepest's superset
    //               test at 0x828C9220).
    //   0x828C8E74    GetFirstEntityVolumeInstance(index, &instance) (0x828C5DC0; the instance index is var_5C,
    //                 r22), then per instance GetVolumeInstance(+0x60) (0x828B9F28, the CONST overload; r22 = that
    //                 index) until null:
    //   0x828C8E90      GetVolumeTypeFlags(+0x5C volume index) & query+0x2C == 0 -> next instance (the inlined
    //                   h:203 / h:204 body)
    //   0x828C8F14      the VolumeLineQuery (this+0x5981C) primed as InitQuery does -- the one input volume
    //                   {GetRwVolume} (0x828C5E68, var_6C), the one input matrix {the instance's transform, +0x00}
    //                   (var_70), numInputs 1, the segment query+0x00 / query+0x10 (four lanes each), fatness
    //                   f29 = flt_82001CC0 (0.0f); m_endClipVal = f30 = flt_82001C98 (1.0f)
    //   0x828C8F90      until Finished(): r29 = -1; n = GetAllIntersections (0x82BB3820); over its n results
    //                   (m_resBuffer re-read, stride 0xD0, compared unsigned) lineParam (+0x40) < nearest (`fcmpu ;
    //                   bge` -- a NaN never wins) -> nearest = lineParam, best = k; best >= 0 ->
    //   0x828C9014        out+0x3A = 1, +0x34 = the entity index, +0x30 = lineParam, +0x10 = position (+0x10),
    //                     +0x04 = the instance index, +0x20 = normal (+0x20); the hit volume (vRef +0x50) non-null:
    //                     +0x36 = its surfaceID (+0x58), +0x38 = its groupID (+0x54) (sth, the low halves); else
    //                     both 0.
    // =========================================================================================
    void FineIntersectionTestModule::ComputeLineTestNearest(const InEventLineTestNearest* lpQuery,
                                                            OutEventLineTestNearestResult* lpOutResult)
    {
        // The exclude-index sentinel query+0x2A is compared with (`cmplwi cr6, r11, 0xFFFF` @0x828C8D10).
        static const u16 KU16_NO_EXCLUDE_ENTITY_INDEX = 0xFFFF;
        // lfNearestDepth :570 starts at flt_820F259C (0x7F7FFFFF, the largest finite f32; f31).
        f32 lfNearestDepth = 3.40282346638528859812e+38f;   // :570
        s32 liNumEntities = lpQuery->mu16NumEntities;        // :571
        s32 liI;                                              // :572
        u32 lxComparisonMask;                                 // :574 var_54
        u32 lxExcludeEntityBits;                              // :575 var_58
        if (lpQuery->mu16ExcludeEntityIndex != KU16_NO_EXCLUDE_ENTITY_INDEX)
        {
            const EntityId lExcludeEntityID = mpEntityManager->GetEntityIdByIndex(lpQuery->mu16ExcludeEntityIndex);
            lxComparisonMask    = lpQuery->mbExcludeParts ? lExcludeEntityID.GetPartComparisonMask() : ~0u;
            lxExcludeEntityBits = lxComparisonMask & static_cast<u32>(lExcludeEntityID);
        }
        else
        {
            lxExcludeEntityBits = static_cast<u32>(K_INVALID_ENTITY_ID);   // dword_82F33F64
            lxComparisonMask    = ~0u;                                     // li r11, -1
        }

        lpOutResult->mbIntersection  = false;              // stb 0, 0x3A(r30)
        lpOutResult->mQueryId        = lpQuery->mQueryId;  // lwz 0x20(r21) ; stw 0(r30)
        lpOutResult->mu16MaterialTag = 0;                  // sth 0, 0x36(r30)
        lpOutResult->mu16GroupTag    = 0;                  // sth 0, 0x38(r30)

        for (liI = 0; liI < liNumEntities; ++liI)
        {
            const u16 lu16EntityIndex = lpQuery->mpau16EntityIndices[liI];   // :606
            const u32 luEntityID    = static_cast<u32>(mpEntityManager->GetEntityIdByIndex(lu16EntityIndex));
            if ((luEntityID & lxComparisonMask) == lxExcludeEntityBits)
            {
                continue;
            }

            s32 liVolumeInstanceIndex;   // :608 var_5C, then r22 (written by the call; ARTIST stores nothing to it)
            const VolumeInstance* lpVolumeInstance =
                mpEntityManager->GetFirstEntityVolumeInstance(lu16EntityIndex, &liVolumeInstanceIndex);
            while (lpVolumeInstance != 0)
            {
                const s32 liVolumeIndex = lpVolumeInstance->miVolumeIndex;   // :621
                const VolumeManagerVolume::VolumeTypeFlags lxVolumeTypeFlags = mpVolumeManager->GetVolumeTypeFlags(liVolumeIndex);   // :622
                if ((lxVolumeTypeFlags & lpQuery->mxVolumeTypeFlags) != 0)
                {
                    const rw::collision::Volume* lpVolume = mpVolumeManager->GetRwVolume(liVolumeIndex);   // :628 var_6C
                    const Matrix44Affine*        lpMatrix = &lpVolumeInstance->mWorldSpaceTransform;       // :629 var_70
                    mpVolumeLineQuery->InitQuery(&lpVolume, &lpMatrix, 1, lpQuery->mLineStart, lpQuery->mLineEnd, 0.0f);   // flt_82001CC0 (f29)
                    while (!mpVolumeLineQuery->Finished())
                    {
                        s32 liNearestResultIndex = -1;                                                         // r29
                        u32 liNumResults = mpVolumeLineQuery->GetAllIntersections();                            // :665
                        u32 liResult;                                                                          // :666
                        rw::collision::VolumeLineSegIntersectResult* lpResultsBuffer = mpVolumeLineQuery->m_resBuffer;   // :667
                        for (liResult = 0; liResult < liNumResults; ++liResult)
                        {
                            rw::collision::VolumeLineSegIntersectResult* lpResult = &lpResultsBuffer[liResult];   // :672
                            if (lpResult->lineParam < lfNearestDepth)
                            {
                                liNearestResultIndex    = static_cast<s32>(liResult);
                                lfNearestDepth = lpResult->lineParam;
                            }
                        }
                        if (liNearestResultIndex < 0)
                        {
                            continue;
                        }

                        rw::collision::VolumeLineSegIntersectResult* lpResult = &lpResultsBuffer[liNearestResultIndex];   // :683
                        lpOutResult->mbIntersection        = true;               // stb 1, 0x3A
                        lpOutResult->mu16EntityIndex       = lu16EntityIndex;    // sth r20, 0x34
                        lpOutResult->mfLineParam           = lpResult->lineParam;   // lfs 0x40 ; stfs 0x30
                        lpOutResult->mPosition = lpResult->position;
                        lpOutResult->mNormal = lpResult->normal;
                        lpOutResult->muVolumeInstanceIndex = static_cast<u32>(liVolumeInstanceIndex);
                        if (lpResult->vRef.volume != 0)
                        {
                            lpOutResult->mu16MaterialTag = static_cast<u16>(lpResult->vRef.volume->muSurfaceID);   // +0x58
                            lpOutResult->mu16GroupTag    = static_cast<u16>(lpResult->vRef.volume->muGroupID);     // +0x54
                        }
                        else
                        {
                            lpOutResult->mu16MaterialTag = 0;
                            lpOutResult->mu16GroupTag    = 0;
                        }
                    }
                }
                lpVolumeInstance = mpEntityManager->GetNextEntityVolumeInstance(lpVolumeInstance, &liVolumeInstanceIndex);
            }
        }
    }

    // =========================================================================================
    // ComputeVolumeTestDeepest @ 0x828C90D0 -- RECONSTRUCTED 2026-09-25 (crash parity FX-FOLLOWUPS, item 2); it was a
    // LOUD trap here. How deep does the query volume sink into the candidate entities' collision volumes? One
    // VolumeVolumeQuery per volume instance whose volume-type flags meet the query's; the deepest penetration over
    // every contact result of every instance wins.
    //   r3 = this, r4 = lpQuery (r27), r5 = lpOutResult (r24, spilled to sp+0x134).
    //   0x828C90F8  f30 = f31 = flt_82001CC0 (0.0f) -- the deepest so far; it is NOT reset per instance or entity.
    //   0x828C9100  query+0xCA (exclude index) != 0xFFFF:
    //                 mask = query+0xCD (mbExcludeParts) ? 0xFFFFFC00 : 0xFFFFFFFF (`subfic 0 ; subfe ;
    //                 rlwinm 0,31,21 ; addi -1` -- the part-comparison mask or all ones), and
    //                 r14 = mask & the excluded entity's id (the inlined GetEntityIdByIndex, :301 assert)
    //               == 0xFFFF: r14 = dword_82F33F64 (0xFFFFFFFF, K_INVALID_ENTITY_ID)
    //   0x828C9194  out+8 (mbIntersection) = 0, out+0 (mQueryId) = query+0xC0. out+4 (mfDepth) is NOT written here.
    //   0x828C91E0  per candidate i < query+0xC8, entity index query+0xC4[i]:
    //                 id = GetEntityIdByIndex; (r14 & id) == r14 -> next candidate (0x828C9220: a bit-SUPERSET test
    //                 against the masked exclude id, as compiled -- not an equality)
    //   0x828C9238    GetFirstEntityVolumeInstance(index, &first) (0x828C5DC0), then GetVolumeInstance(+0x60)
    //                 (0x828B9F28) until null; per instance:
    //   0x828C924C      GetVolumeTypeFlags(+0x5C volume index) & query+0xCC == 0 -> next instance (the inlined
    //                   h:203 / h:204 body)
    //   0x828C92D8      prime the VolumeVolumeQuery (this+0x59818): +0x14 m_padding = f30 (0.0f), +0x00 m_inputVols
    //                   = {GetRwVolume}, +0x04 m_inputMats = {the instance's transform (+0x00)}, +0x08 m_numInputs =
    //                   1, +0x0C m_currInput = 0, +0x1C m_volRefPairCount = 0, +0x38 m_queryVol = query+0x40,
    //                   +0x3C m_queryMtx = query+0x00, +0x10 m_cullTable = 0; GetPrimitiveIntersections (0x82BB3FF0)
    //   0x828C9340      over the results (m_intersectionBuffer, stride 0x750, count compared unsigned):
    //                   -distance (+0x4F0) > deepest (`fneg ; fcmpu ; ble` -- a NaN never wins) and numPoints
    //                   (+0x740) != 0 (`cmplwi ; ble`) -> deepest = -distance, best = i
    //   0x828C9374      best >= 0 -> out+4 = deepest, out+8 = 1
    // =========================================================================================
    void FineIntersectionTestModule::ComputeVolumeTestDeepest(const InEventVolumeTestDeepest* lpQuery,
                                                              OutEventVolumeTestDeepestResult* lpOutResult)
    {
        // The body follows DWARF's locals (CgsFineIntersectionTestModule.cpp:722..:812: lfDeepestDepth :725, liNumEntities :726,
        // liI :727, lxComparisonMask :729, lxExcludeEntityBits :730, lExcludeEntityID :734, lu16EntityIndex :759,
        // liVolumeInstanceIndex :761, lpVolumeInstance :762, liVolumeIndex :774, lxVolumeTypeFlags :775, lpVolume :781,
        // lpMatrix :782, liNearestResultIndex :787, liNumResults :788, liResult :789, lpResultsBuffer :791) and the PS3 line table.
        // flt_82001CC0 (0.0f): the starting "deepest" (only a penetration, -distance > 0, can beat it) and the
        // query padding -- one register, f30, feeds both.
        // The exclude-index sentinel query+0xCA is compared with (`cmplwi r11, 0xFFFF` @0x828C9120).
        static const u16 KU16_NO_EXCLUDE_ENTITY_INDEX = 0xFFFF;

        f32 lfDeepestDepth = 0.0f;                                                         // :725 (f31, flt_82001CC0)
        s32 liNumEntities  = lpQuery->mu16NumEntities;                                    // :726

        u32 lxExcludeEntityBits;                                                          // :730 (r14)
        if (lpQuery->mu16ExcludeEntityIndex != KU16_NO_EXCLUDE_ENTITY_INDEX)              // :732
        {
            const EntityId lExcludeEntityID = mpEntityManager->GetEntityIdByIndex(lpQuery->mu16ExcludeEntityIndex);   // :734
            const u32      lxComparisonMask = lpQuery->mbExcludeParts ? lExcludeEntityID.GetPartComparisonMask()
                                                                      : ~0u;               // :736
            lxExcludeEntityBits = lxComparisonMask & static_cast<u32>(lExcludeEntityID);   // :745
        }
        else
        {
            lxExcludeEntityBits = static_cast<u32>(K_INVALID_ENTITY_ID);   // dword_82F33F64
        }

        lpOutResult->mbIntersection = false;              // :753  stb 0, 8(r24)
        lpOutResult->mQueryId       = lpQuery->mQueryId;  // :754  lwz 0xC0(r27) ; stw 0(r24)

        for (s32 liI = 0; liI < liNumEntities; ++liI)                                    // :756
        {
            const u16 lu16EntityIndex = lpQuery->mpau16EntityIndices[liI];               // :759
            const u32 luEntityID      = static_cast<u32>(mpEntityManager->GetEntityIdByIndex(lu16EntityIndex));   // :760
            if ((lxExcludeEntityBits & luEntityID) == lxExcludeEntityBits)               // :765 (a bit-SUPERSET test, as compiled)
            {
                continue;
            }

            s32 liVolumeInstanceIndex;   // :761 written by the call, never read (ARTIST stores nothing to it)
            const VolumeInstance* lpVolumeInstance =
                mpEntityManager->GetFirstEntityVolumeInstance(lu16EntityIndex, &liVolumeInstanceIndex);   // :770
            while (lpVolumeInstance != 0)
            {
                const s32 liVolumeIndex = lpVolumeInstance->miVolumeIndex;               // :774
                if ((mpVolumeManager->GetVolumeTypeFlags(liVolumeIndex) & lpQuery->mxVolumeTypeFlags) != 0)   // :775 / :777
                {
                    const rw::collision::Volume* lpVolume = mpVolumeManager->GetRwVolume(liVolumeIndex);   // :781
                    const Matrix44Affine*        lpMatrix = &lpVolumeInstance->mWorldSpaceTransform;       // :782

                    mpVolumeVolumeQuery->InitQuery(&lpVolume, &lpMatrix, 1,
                                                   reinterpret_cast<const rw::collision::Volume*>(&lpQuery->mVolumeBuffer),
                                                   &lpQuery->mTransform, 0, 0.0f);   // header inline (DWARF volumevolumequery.h:168); stores 0x828C92FC..0x828C931C, 0.0f = flt_82001CC0

                    s32 liNearestResultIndex = -1;                                           // :787
                    u32 liNumResults = static_cast<u32>(mpVolumeVolumeQuery->GetPrimitiveIntersections());   // :788
                    rw::collision::PrimitivePairIntersectResult* lpResultsBuffer =
                        mpVolumeVolumeQuery->m_intersectionBuffer;                           // :791 (lwz 0x30 once)
                    for (u32 liResult = 0; liResult < liNumResults; ++liResult)
                    {
                        rw::collision::PrimitivePairIntersectResult* lpResult = &lpResultsBuffer[liResult];
                        const f32 lfDepth = -lpResult->distance;
                        if (lfDepth > lfDeepestDepth && lpResult->numPoints > 0)
                        {
                            liNearestResultIndex = static_cast<s32>(liResult);
                            lfDeepestDepth       = lfDepth;
                        }
                    }
                    if (liNearestResultIndex >= 0)                                           // :809
                    {
                        lpOutResult->mbIntersection = true;        // :811 stb 1, 8
                        lpOutResult->mfDepth        = lfDeepestDepth;   // :812 stfs f31, 4
                    }
                }
                // 0x828C9390: the CONST overload (0x828B9F28), as GetFirstEntityVolumeInstance itself uses.
                // The index goes to the DWARF local, as the first call's does; its store is dead (ARTIST 0x828C9664..0x828C966C / 0x828C9388..0x828C9390).
                lpVolumeInstance = mpEntityManager->GetNextEntityVolumeInstance(lpVolumeInstance, &liVolumeInstanceIndex);
            }
        }
    }

    // =========================================================================================
    // ComputeVolumeTestFine
    //
    // Which candidate entities does the query volume touch? One VolumeVolumeQuery per volume
    // instance that passes the filters below, primed exactly as ComputeVolumeTestDeepest primes
    // it (zero padding, the instance's volume and transform as the single input, the query's
    // volume image and transform, no cull table); every instance with at least one primitive
    // intersection appends its ENTITY index to the per-pass entity buffer. The answer is the
    // run of indices this query appended: its count, and a pointer to its first element.
    //   * the exclude test is the EQUALITY form LineTestNearest uses: (id & mask) == exclude,
    //     mask the part-comparison mask when mbExcludeParts, else all ones;
    //   * an instance is tested only when its volume's type flags meet the query's AND the
    //     candidate's entity index ANDed with the query's volume-type flags is non-zero
    //     (an AND of the two, its low 16 bits tested) -- the second test is
    //     the console's own;
    //   * an entity is appended once per instance that hits, not once per entity.
    // =========================================================================================
    void FineIntersectionTestModule::ComputeVolumeTestFine(const InEventVolumeTestFine* lpQuery,
                                                           OutEventVolumeTestFineResult* lpOutResult,
                                                           void* lpEntityBuffer)
    {
        // The exclude-index sentinel query+0xCA is compared with.
        static const u16 KU16_NO_EXCLUDE_ENTITY_INDEX = 0xFFFF;

        FineIntersectionTestIO::OutputBuffer::EntityBuffer* lpEntities =
            static_cast<FineIntersectionTestIO::OutputBuffer::EntityBuffer*>(lpEntityBuffer);

        s32 liNumEntities = lpQuery->mu16NumEntities;   // :837
        s32 liI;                                         // :838
        s32 liOutEntityCount = 0;                        // :840
        u32 lxComparisonMask;                            // :842
        u32 lxExcludeEntityBits;                         // :843
        if (lpQuery->mu16ExcludeEntityIndex != KU16_NO_EXCLUDE_ENTITY_INDEX)
        {
            const EntityId lExcludeEntityID = mpEntityManager->GetEntityIdByIndex(lpQuery->mu16ExcludeEntityIndex);
            lxComparisonMask    = lpQuery->mbExcludeParts ? lExcludeEntityID.GetPartComparisonMask() : ~0u;
            lxExcludeEntityBits = lxComparisonMask & static_cast<u32>(lExcludeEntityID);
        }
        else
        {
            lxExcludeEntityBits = static_cast<u32>(K_INVALID_ENTITY_ID);
            lxComparisonMask    = ~0u;
        }

        lpOutResult->mQueryId = lpQuery->mQueryId;

        for (liI = 0; liI < liNumEntities; ++liI)
        {
            u16 lu16EntityIndex = lpQuery->mpau16EntityIndices[liI];   // :873
            const u32 luEntityID    = static_cast<u32>(mpEntityManager->GetEntityIdByIndex(lu16EntityIndex));
            if ((luEntityID & lxComparisonMask) == lxExcludeEntityBits)
            {
                continue;
            }

            s32 liVolumeInstanceIndex;   // :875 written by the call, never read (ARTIST stores nothing to it)
            const VolumeInstance* lpVolumeInstance =
                mpEntityManager->GetFirstEntityVolumeInstance(lu16EntityIndex, &liVolumeInstanceIndex);
            while (lpVolumeInstance != 0)
            {
                const s32 liVolumeIndex = lpVolumeInstance->miVolumeIndex;   // :889
                const VolumeManagerVolume::VolumeTypeFlags lxVolumeTypeFlags = mpVolumeManager->GetVolumeTypeFlags(liVolumeIndex);   // :891
                if ((lxVolumeTypeFlags & lpQuery->mxVolumeTypeFlags) != 0 &&
                    static_cast<u16>(lu16EntityIndex & lpQuery->mxVolumeTypeFlags) != 0)
                {
                    const rw::collision::Volume* lpVolume = mpVolumeManager->GetRwVolume(liVolumeIndex);   // :903
                    const Matrix44Affine*        lpMatrix = &lpVolumeInstance->mWorldSpaceTransform;       // :904

                    mpVolumeVolumeQuery->InitQuery(&lpVolume, &lpMatrix, 1,
                                                   reinterpret_cast<const rw::collision::Volume*>(&lpQuery->mVolumeBuffer),
                                                   &lpQuery->mTransform, 0, 0.0f);   // header inline (DWARF volumevolumequery.h:168); stores 0x828C9618..0x828C9638, 0.0f = flt_82001CC0
                    const u32 liNumResults = static_cast<u32>(mpVolumeVolumeQuery->GetPrimitiveIntersections());   // :909
                    if (liNumResults != 0)
                    {
                        lpEntities->Append(lu16EntityIndex);
                        ++liOutEntityCount;
                    }
                }
                // The index goes to the DWARF local, as the first call's does; its store is dead (ARTIST 0x828C9664..0x828C966C / 0x828C9388..0x828C9390).
                lpVolumeInstance = mpEntityManager->GetNextEntityVolumeInstance(lpVolumeInstance, &liVolumeInstanceIndex);
            }
        }

        lpOutResult->miNumEntities = liOutEntityCount;
        if (liOutEntityCount > 0)
        {
            lpOutResult->mpuResults = &(*lpEntities)[lpEntities->GetLength() - static_cast<u32>(liOutEntityCount)];
        }
        else
        {
            lpOutResult->mpuResults = 0;
        }
    }
}
#undef CGS_ARTIST_ASSERT_FILE
