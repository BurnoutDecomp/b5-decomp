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
namespace
{
    // =========================================================================================
    // THE CLUSTERED-MESH FAST PATH of ComputeLineTestFine.
    //
    // An aggregate volume (per-type descriptor typeID 6) is taken to wrap an
    // rw::collision::ClusteredMesh, and the console tests the query line against the mesh's
    // triangles itself instead of going through VolumeLineQuery: a kd-tree line walk over the
    // mesh's leaves (KdTreeLineQuery's ctor, then its GetNext / ProcessBranchNode inlined),
    // and for every unit of every leaf the unit's vertices decoded out of their cluster and run
    // through a single-sided line-triangle test, twice for a unit holding more than one
    // triangle. The mesh is tested where it is: the volume instance's transform is not applied.
    //
    // Every hit becomes one LineTestIntersection: the hit point, the REVERSED line direction as
    // the normal (normalize(start - end), not the triangle's), the distance in metres along the
    // line from its start as mfLineParam (dot(hit - start, normalize(end - start))), the unit's
    // surface id / group id as the two tags, and the same instance / entity indices the
    // primitive arm records.
    //
    // PC LOWERING. The console runs the triangle test four lanes wide on VMX; it is written here
    // one lane at a time. A reciprocal or reciprocal-square-root estimate is the exact quotient,
    // and the console's Newton-Raphson steps then run as written (the CgsLineTests.cpp
    // precedent); the fused multiply-adds round once on the console and twice here.
    // =========================================================================================

    // The aggregate volume's per-type descriptor typeID (`lwz 0x40 ; lwz 0 ; cmpwi 6`).
    const u32 KU_VOLUME_TYPE_AGGREGATE = 6;

    // The fatness the kd-tree line walk is built with (the image's 0.0f constant).
    const f32 KF_CLUSTERED_MESH_LINE_FATNESS = 0.0f;

    // The triangle test's two tolerance vectors. Both are .bss statics that a dynamic
    // initialiser splats at load, from the image's 1e-8 and 1e-5 float constants -- the
    // same pair ContactGeneratorJob's line-triangle kernel uses.
    const f32 KF_TRIANGLE_MIN_DETERMINANT       = 1.0e-8f;
    const f32 KF_TRIANGLE_BARYCENTRIC_TOLERANCE = 1.0e-5f;

    // A kd-tree child reference whose m_content is all ones is a BRANCH child.
    const u32 KU_KDTREE_BRANCH_CONTENT = 0xFFFFFFFFu;

    // A leaf entry packs (cluster index << bits) | unit byte offset, the offset field being 16
    // bits wide, or 20 when the mesh's cluster flags carry 0x4 (`rlwinm 0,29,29 ; addi 0x10`).
    const u32 KU_NARROW_UNIT_OFFSET_BITS        = 16;
    const u16 KU16_CLUSTER_FLAG_WIDE_UNIT_OFFSET = 0x4;

    // A cluster's vertex compression modes (ClusteredMeshCluster::muCompressionMode).
    const u8 KU8_VERTICES_16BIT_COMPRESSED = 1;
    const u8 KU8_VERTICES_32BIT_COMPRESSED = 2;
    // Where the 16-bit vertices start: past the header row and the row of four 32-bit lane
    // offsets they are biased by.
    const u32 KU_CLUSTER_16BIT_VERTEX_DATA = 0x1C;
    // Where the offset row and the 32-bit vertices start: the header row's end.
    const u32 KU_CLUSTER_VERTEX_DATA       = 0x10;

    // A unit record's flags byte: the low nibble is its type, the top three bits announce the
    // optional trailing data.
    const u8 KU8_UNIT_TYPE_MASK       = 0x0F;
    const u8 KU8_UNIT_TYPE_TRIANGLE   = 1;   // three vertex indices
    const u8 KU8_UNIT_TYPE_QUAD       = 2;   // four vertex indices, two triangles
    const u8 KU8_UNIT_TYPE_COUNTED    = 3;   // a triangle-count byte, then the indices
    const u8 KU8_UNIT_FLAG_EDGE_DATA  = 0x20;
    const u8 KU8_UNIT_FLAG_GROUP_ID   = 0x40;
    const u8 KU8_UNIT_FLAG_SURFACE_ID = 0x80;

    inline Vector3 MakeVectorRow(f32 x,f32 y,f32 z,f32 w)
    { const __vector4 v={x,y,z,w};return Vector3(v); }
    inline Vector3 SubVector(const Vector3& a,const Vector3& b)
    { return Vector3(__vsubfp(a.mV,b.mV)); }
    inline Vector3 AddVector(const Vector3& a,const Vector3& b)
    { return Vector3(__vaddfp(a.mV,b.mV)); }
    inline Vector3 ScaleVector(const Vector3& a,f32 scale)
    { const __vector4 v={scale,scale,scale,scale};return Vector3(__vmulfp(a.mV,v)); }
    inline f32 Dot3(const Vector3& a,const Vector3& b)
    { return __vmsum3fp(a.mV,b.mV).x; }
    inline Vector3 CrossVector(const Vector3& a,const Vector3& b)
    { return Vector3(__vpermwi(__vnmsubfp(__vpermwi(a.mV,0x63),b.mV,__vmulfp(a.mV,__vpermwi(b.mV,0x63))),0x63)); }
    inline f32 RefinedReciprocal(f32 x)
    {
        const __vector4 value={x,x,x,x}, one=__vcfsx(__vspltisw(1),0);
        __vector4 e=__vrefp(value), c=__vnmsubfp(e,value,one);
        e=__vmaddfp(e,c,e);c=__vnmsubfp(e,value,one);return __vmaddfp(e,c,e).x;
    }
    inline f32 RefinedReciprocalSqrt(f32 x)
    {
        const __vector4 value={x,x,x,x},one=__vcfsx(__vspltisw(1),0),half=__vcfsx(__vspltisw(1),1);
        __vector4 e=__vrsqrtefp(value), c=__vnmsubfp(value,__vmulfp(e,e),one);
        e=__vmaddfp(__vmulfp(e,half),c,e);c=__vnmsubfp(value,__vmulfp(e,e),one);
        return __vmaddfp(__vmulfp(e,half),c,e).x;
    }

    // ---- the cluster vertex decode (the three compression modes) ---------------------------
    // The cluster is a serialised rw::collision blob: its vertex data is addressed by the
    // documented byte offsets above (the project's serialised-data exception). Each decode
    // fills all four lanes, as the console's 16-byte load does: lane 3 of a compressed vertex
    // is whatever the next bytes decode to, and it rides along unread.
    Vector3 GetClusterVertex(const rw::collision::ClusteredMeshCluster* lpCluster, u32 luIndex, f32 lfGranularity)
    {
        const u8* lpClusterBytes = reinterpret_cast<const u8*>(lpCluster);
        f32 lafLanes[4];
        if (lpCluster->muCompressionMode == KU8_VERTICES_16BIT_COMPRESSED)
        {
            // vmrghh(0, data) zero-extends four u16 words; vaddsws adds the cluster's lane
            // offsets (a u16 plus a dequantise bias cannot reach the s32 rails, so the add is
            // exact); vcfsx; times the granularity.
            const s32* lpaOffsets = reinterpret_cast<const s32*>(lpClusterBytes + KU_CLUSTER_VERTEX_DATA);
            const u8*  lpVertex   = lpClusterBytes + KU_CLUSTER_16BIT_VERTEX_DATA + 6u * luIndex;
            for (s32 liLane = 0; liLane < 4; ++liLane)
            {
                u16 lu16Word;
                std::memcpy(&lu16Word, lpVertex + 2 * liLane, sizeof(lu16Word));
                lafLanes[liLane] = static_cast<f32>(lpaOffsets[liLane] + static_cast<s32>(lu16Word)) * lfGranularity;
            }
        }
        else if (lpCluster->muCompressionMode == KU8_VERTICES_32BIT_COMPRESSED)
        {
            // Three s32 words per vertex (12-byte stride); vcfsx; times the granularity.
            const u8* lpVertex = lpClusterBytes + KU_CLUSTER_VERTEX_DATA + 12u * luIndex;
            for (s32 liLane = 0; liLane < 4; ++liLane)
            {
                s32 liWord;
                std::memcpy(&liWord, lpVertex + 4 * liLane, sizeof(liWord));
                lafLanes[liLane] = static_cast<f32>(liWord) * lfGranularity;
            }
        }
        else
        {
            // Uncompressed: aligned float rows, vertex i at cluster + 16 * (i + 1).
            std::memcpy(lafLanes, lpClusterBytes + 16u * (luIndex + 1u), sizeof(lafLanes));
        }
        return MakeVectorRow(lafLanes[0], lafLanes[1], lafLanes[2], lafLanes[3]);
    }

    // ---- the single-sided line-triangle test -------------------------------------------------
    // The triangle is (lrP0, lrP0 + lrEdge1, lrP0 + lrEdge2); the line runs from lrStart along
    // lrDelta. All seven conditions are taken on the determinant-scaled values, with a relative
    // tolerance of 1e-5 of the determinant on every bound and a strictly positive determinant
    // (> 1e-8: back faces and edge-on triangles miss). The `vcmpgefp` lower bounds and the
    // `vnot(vcmpgtfp)` upper bounds are kept apart because they disagree on a NaN.
    // On a hit, lrHit = lrStart + lrDelta * t.
    bool IntersectLineTriangle(const Vector3& lrStart, const Vector3& lrDelta,
                               const Vector3& lrP0, const Vector3& lrEdge1, const Vector3& lrEdge2,
                               Vector3& lrHit)
    {
        const Vector3 lToStart = SubVector(lrStart, lrP0);
        const Vector3 lP       = CrossVector(lrDelta, lrEdge2);
        const Vector3 lQ       = CrossVector(lToStart, lrEdge1);

        const f32 lfDet  = Dot3(lrEdge1, lP);
        const f32 lfUDet = Dot3(lToStart, lP);
        const f32 lfTDet = Dot3(lrEdge2, lQ);
        const f32 lfVDet = Dot3(lrDelta, lQ);

        const f32 lfLow  = (-lfDet) * KF_TRIANGLE_BARYCENTRIC_TOLERANCE;   // vxor sign ; vmulfp128
        const f32 lfHigh = lfDet - lfLow;
        const f32 lfUVDet = lfUDet + lfVDet;

        const bool lbU   = (lfUDet >= lfLow) && !(lfUDet > lfHigh);
        const bool lbT   = (lfTDet >= lfLow) && !(lfTDet > lfHigh);
        const bool lbV   = (lfVDet >= lfLow) && !(lfUVDet > lfHigh);
        const bool lbDet = (lfDet > KF_TRIANGLE_MIN_DETERMINANT);
        if (!(lbU && lbV && lbDet && lbT))
        {
            return false;
        }

        const f32 lfT = lfTDet * RefinedReciprocal(lfDet);
        const __vector4 t={lfT,lfT,lfT,lfT};
        lrHit.mV = __vmaddfp(lrDelta.mV,t,lrStart.mV);               // vmaddcfp128
        return true;
    }

    // Append one hit to the per-pass intersection array, remembering where this query's run
    // starts (the same pair of calls in both arms).
    void AppendIntersection(FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray* lpIntersections,
                            const LineTestIntersection& lrHit, const LineTestIntersection*& lrpFirst)
    {
        lpIntersections->Append(lrHit);
        if (!lrpFirst)
        {
            lrpFirst = &(*lpIntersections)[lpIntersections->GetLength() - 1];
        }
    }

    // ---- the kd-tree line walk (KdTreeLineQuery's GetNext, inlined by the console) ----------
    // ProcessBranchNode (the declaration's KdTreeLineQueryBase::ProcessBranchNode): split the popped branch
    // entry's [key, far] line interval at the node's two extents (each widened by the clipper's
    // pad on that axis) and push the children the interval reaches -- the one on the far side
    // of the line's direction first, so the near one is popped next.
    void ProcessBranchNode(rw::collision::KdTreeLineQuery& lrQuery,
                           const rw::collision::KdTreeLineQuery::StackElement& lrEntry)
    {
        const rw::collision::KDTree::BranchNode* lpaBranchNodes =
            lrQuery.m_kdtree->mpBranchNodes;
        const rw::collision::KDTree::BranchNode& lrNode = lpaBranchNodes[lrEntry.m_nodeRef.muIndex];

        const u32 luAxis    = lrNode.muAxis;
        const f32 lfPad     = (&lrQuery.m_lineClipper.m_padding.mV.x)[luAxis];
        const f32 lfClipMin = (&lrQuery.m_lineClipper.m_origin.mV.x)[luAxis];
        const f32 lfRecip   = (&lrQuery.m_lineClipper.m_recip.mV.x)[luAxis];

        f32 lafSplit[2];
        lafSplit[0] = ((lrNode.mafExtents[0] + lfPad) - lfClipMin) * lfRecip;
        lafSplit[1] = ((lrNode.mafExtents[1] - lfPad) - lfClipMin) * lfRecip;

        const u32 luFarChild  = (lfRecip > 0.0f) ? 1u : 0u;   // `fcmpu ; bgt`
        const u32 luNearChild = 1u - luFarChild;

        if (lrEntry.m_pb > lafSplit[luFarChild])
        {
            rw::collision::KdTreeLineQuery::StackElement& lrPush = lrQuery.m_stack[lrQuery.m_top];
            lrPush.m_nodeRef.muContent = lrNode.maChildRefs[luFarChild].muContent;
            lrPush.m_nodeRef.muIndex = lrNode.maChildRefs[luFarChild].muIndex;
            const f32 lfSplit = lafSplit[luFarChild];
            lrPush.m_pa = (lrEntry.m_pa - lfSplit >= 0.0f) ? lrEntry.m_pa : lfSplit;   // fsel: max(key, split)
            lrPush.m_pb = lrEntry.m_pb;
            ++lrQuery.m_top;
        }

        if (lrEntry.m_pa < lafSplit[luNearChild])
        {
            rw::collision::KdTreeLineQuery::StackElement& lrPush = lrQuery.m_stack[lrQuery.m_top];
            lrPush.m_nodeRef.muContent = lrNode.maChildRefs[luNearChild].muContent;
            lrPush.m_nodeRef.muIndex = lrNode.maChildRefs[luNearChild].muIndex;
            const f32 lfSplit = lafSplit[luNearChild];
            lrPush.m_pa = lrEntry.m_pa;
            lrPush.m_pb = (lrEntry.m_pb - lfSplit >= 0.0f) ? lfSplit : lrEntry.m_pb;   // fsel: min(far, split)
            ++lrQuery.m_top;
        }
    }

    // Pop stack entries until a non-empty leaf is latched in muTopNode (its entry count) and
    // m_nextEntry (its first entry). False once the stack runs dry.
    bool LatchNextLeaf(rw::collision::KdTreeLineQuery& lrQuery)
    {
        while (lrQuery.m_leafCount == 0)
        {
            if (lrQuery.m_top == 0)
            {
                return false;
            }
            --lrQuery.m_top;
            const rw::collision::KdTreeLineQuery::StackElement lEntry = lrQuery.m_stack[lrQuery.m_top];
            if (lEntry.m_nodeRef.muContent == KU_KDTREE_BRANCH_CONTENT)
            {
                ProcessBranchNode(lrQuery, lEntry);
            }
            else
            {
                lrQuery.m_leafCount   = lEntry.m_nodeRef.muContent;
                lrQuery.m_nextEntry = lEntry.m_nodeRef.muIndex;
            }
        }
        return true;
    }

    // One clustered-mesh hit, recorded.
    void RecordClusteredMeshHit(const rw::collision::ClusteredMesh*        lpMesh,
                                rw::collision::ClusteredMeshCluster& lrCluster,
                                u32 luUnitOffset, const Vector3& lrHit,
                                const Vector3& lrLineStart, const Vector3& lrLineEnd,
                                s32 liVolumeInstance, u16 lu16EntityIndex,
                                FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray* lpIntersections,
                                const LineTestIntersection*& lrpFirst, s32& lriCount)
    {
        // ARTIST 0x828C8638 and 0x828C8888 copy the cluster parameters before the call.
        const rw::collision::ClusterParams lParams = lpMesh->mClusterParams;
        u32 luGroupId   = 0;
        u32 luSurfaceId = 0;
        lrCluster.GetGroupAndSurfaceId(luUnitOffset, lParams, luGroupId, luSurfaceId);

        const Vector3 lStart = lrLineStart;
        const Vector3 lEnd   = lrLineEnd;

        const Vector3 lForward = SubVector(lEnd, lStart);
        const Vector3 lUnitForward = ScaleVector(lForward, RefinedReciprocalSqrt(Dot3(lForward, lForward)));
        const Vector3 lBackward = SubVector(lStart, lEnd);
        const Vector3 lUnitBackward = ScaleVector(lBackward, RefinedReciprocalSqrt(Dot3(lBackward, lBackward)));

        LineTestIntersection lIntersection;
        lIntersection.mPosition = lrHit;
        lIntersection.mNormal = lUnitBackward;
        lIntersection.mVolumeInstanceId.muId = static_cast<u64>(static_cast<s64>(liVolumeInstance));
        lIntersection.mEntityId = EntityId(lu16EntityIndex);
        lIntersection.mfLineParam = Dot3(SubVector(lrHit, lStart), lUnitForward);
        lIntersection.mu16MaterialTag = static_cast<u16>(luSurfaceId);
        lIntersection.mu16GroupTag    = static_cast<u16>(luGroupId);

        AppendIntersection(lpIntersections, lIntersection, lrpFirst);
        ++lriCount;
    }

    // The fast path itself: every unit of every leaf the line reaches.
    void ComputeLineTestClusteredMesh(const rw::collision::ClusteredMesh* lpMesh,
                                      const Vector3& lrLineStart, const Vector3& lrLineEnd,
                                      s32 liVolumeInstance, u16 lu16EntityIndex,
                                      FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray* lpIntersections,
                                      const LineTestIntersection*& lrpFirst, s32& lriCount)
    {
        const Vector3 lStart = lrLineStart;
        const Vector3 lDelta = SubVector(lrLineEnd, lStart);
        const Vector3 lEnd   = AddVector(lStart, lDelta);   // the walk is handed start + (end - start)

        rw::collision::KdTreeLineQuery lLineQuery(lpMesh->GetKDTree(), lStart, lEnd,
                                                  KF_CLUSTERED_MESH_LINE_FATNESS);

        const u32 luOffsetBits = KU_NARROW_UNIT_OFFSET_BITS
                               + (lpMesh->mClusterParams.mFlags & KU16_CLUSTER_FLAG_WIDE_UNIT_OFFSET);
        const u32 luOffsetMask = (1u << luOffsetBits) - 1u;
        const f32 lfGranularity = lpMesh->mClusterParams.mVertexCompressionGranularity;

        while (LatchNextLeaf(lLineQuery))
        {
            const u32 luNumUnits = lLineQuery.m_leafCount;
            const u32 luEntry    = lLineQuery.m_nextEntry;
            lLineQuery.m_nextEntry = luEntry + 1u;
            lLineQuery.m_leafCount   = 0;

            u32 luClusterIndex = luEntry >> luOffsetBits;
            u32 luUnitOffset   = luEntry & luOffsetMask;
            for (u32 luUnit = 0; luUnit < luNumUnits; ++luUnit)
            {
                rw::collision::ClusteredMeshCluster& lrCluster = lpMesh->GetCluster(luClusterIndex);
                const rw::collision::ClusteredMeshCluster* lpCluster = &lrCluster;
                const u8* lpUnit = reinterpret_cast<const u8*>(lpCluster)
                                 + 16u * (static_cast<u32>(lpCluster->muUnitDataStart) + 1u) + luUnitOffset;

                // The unit's triangle count, and its four vertex-index bytes (a counted unit
                // has its count byte in front of them). The fourth index is read whatever the
                // type; only a unit of two or more triangles uses it.
                const u8  lu8Flags = lpUnit[0];
                const u32 luType   = lu8Flags & KU8_UNIT_TYPE_MASK;
                const u32 luNumTriangles = ((luType == KU8_UNIT_TYPE_QUAD) ? 2u : 0u)
                                         + ((luType == KU8_UNIT_TYPE_TRIANGLE) ? 1u : 0u)
                                         + ((luType == KU8_UNIT_TYPE_COUNTED) ? static_cast<u32>(lpUnit[1]) : 0u);
                const u8* lpIndices = lpUnit + ((luType == KU8_UNIT_TYPE_COUNTED) ? 1 : 0);

                const Vector3 lV0 = GetClusterVertex(lpCluster, lpIndices[1], lfGranularity);
                const Vector3 lV1 = GetClusterVertex(lpCluster, lpIndices[2], lfGranularity);
                const Vector3 lV2 = GetClusterVertex(lpCluster, lpIndices[3], lfGranularity);
                const Vector3 lV3 = GetClusterVertex(lpCluster, lpIndices[4], lfGranularity);

                Vector3 lHit;
                if (IntersectLineTriangle(lStart, lDelta, lV0, SubVector(lV1, lV0), SubVector(lV2, lV0), lHit))
                {
                    RecordClusteredMeshHit(lpMesh, lrCluster, luUnitOffset, lHit, lrLineStart, lrLineEnd,
                                           liVolumeInstance, lu16EntityIndex, lpIntersections, lrpFirst, lriCount);
                }
                if (luNumTriangles > 1u &&
                    IntersectLineTriangle(lStart, lDelta, lV3, SubVector(lV2, lV3), SubVector(lV1, lV3), lHit))
                {
                    RecordClusteredMeshHit(lpMesh, lrCluster, luUnitOffset, lHit, lrLineStart, lrLineEnd,
                                           liVolumeInstance, lu16EntityIndex, lpIntersections, lrpFirst, lriCount);
                }

                // Step past the unit (ClusteredMeshCluster::GetUnitSize, inlined): flags byte,
                // the counted type's count byte, triangles + 2 vertex indices, then the optional
                // per-vertex edge bytes, group id and surface id. A cluster's unit data ends at
                // muUnitDataSize; the next unit is then the first of the next cluster.
                u32 luTriangles   = 1;
                u32 luHeaderBytes = 1;
                if (luType == KU8_UNIT_TYPE_QUAD)
                {
                    luTriangles = 2;
                }
                else if (luType == KU8_UNIT_TYPE_COUNTED)
                {
                    luTriangles   = lpUnit[1];
                    luHeaderBytes = 2;
                }
                u32 luUnitSize = luTriangles + luHeaderBytes + 2u;
                if ((lu8Flags & KU8_UNIT_FLAG_EDGE_DATA) != 0)
                {
                    luUnitSize += luTriangles + 2u;
                }
                if ((lu8Flags & KU8_UNIT_FLAG_GROUP_ID) != 0)
                {
                    luUnitSize += lpMesh->mClusterParams.mGroupIdSize;
                }
                if ((lu8Flags & KU8_UNIT_FLAG_SURFACE_ID) != 0)
                {
                    luUnitSize += lpMesh->mClusterParams.mSurfaceIdSize;
                }
                luUnitOffset += luUnitSize;
                if (luUnitOffset >= lpCluster->muUnitDataSize)
                {
                    ++luClusterIndex;
                    luUnitOffset = 0;
                }
            }
        }
    }
}

    // ARTIST828C7D70: primitive-volume arm828C8AA0..828C8C3C. Results retain
    // internal entity/instance indices; ProcessLineTestFine resolves their IDs.
    void FineIntersectionTestModule::ComputeLineTestFine(const InEventLineTestFine* lpQuery,
                                                         OutEventLineTestFineResult* lpOutResult,
                                                         void* lpResultsOut)
    {
        FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray* lpIntersections = static_cast<FineIntersectionTestIO::OutputBuffer::LineTestIntersectionArray*>(lpResultsOut);
        u32 luMask = ~0u;
        u32 luExclude = static_cast<u32>(K_INVALID_ENTITY_ID);
        if (lpQuery->mu16ExcludeEntityIndex != 0xffff)
        {
            const EntityId lExcludeId = mpEntityManager->GetEntityIdByIndex(lpQuery->mu16ExcludeEntityIndex);
            luMask = lpQuery->mbExcludeParts ? lExcludeId.GetPartComparisonMask() : ~0u;
            luExclude = luMask & static_cast<u32>(lExcludeId);
        }
        CGS_ASSERT_AT(lpOutResult != 0, "lpOutResult != NULL", CGS_ARTIST_ASSERT_FILE, 228);
        lpOutResult->mQueryId = lpQuery->mQueryId;
        s32 liCount = 0;
        const LineTestIntersection* lpFirst = 0;
        for (u16 luCandidate = 0; luCandidate < lpQuery->mu16NumEntities; ++luCandidate)
        {
            const u32 luEntityIndex = lpQuery->mpau16EntityIndices[luCandidate];
            if ((static_cast<u32>(mpEntityManager->GetEntityIdByIndex(luEntityIndex)) & luMask) == luExclude)
                continue;
            s32 liInstance = 0;
            const VolumeInstance* lpInstance = mpEntityManager->GetFirstEntityVolumeInstance(luEntityIndex, &liInstance);
            while (lpInstance)
            {
                const s32 liVolume = lpInstance->miVolumeIndex;
                if ((mpVolumeManager->GetVolumeTypeFlags(liVolume) & lpQuery->mxVolumeTypeFlags) != 0)
                {
                    const rw::collision::Volume* lapVolumes[1] = {
                        mpVolumeManager->GetRwVolume(liVolume) };
                    const Matrix44Affine* lapTransforms[1] = { &lpInstance->mWorldSpaceTransform };
                    if (lapVolumes[0]->GetType() == KU_VOLUME_TYPE_AGGREGATE)
                    {
                        // The aggregate is a clustered mesh, walked directly (see the fast path's
                        // banner above). Trigger boxes take the other arm.
                        const rw::collision::ClusteredMesh* lpMesh =
                            static_cast<const rw::collision::ClusteredMesh*>(lapVolumes[0]->mAggregateData.mpAggregate);
                        ComputeLineTestClusteredMesh(lpMesh, lpQuery->mLineStart, lpQuery->mLineEnd,
                                                     liInstance, luEntityIndex, lpIntersections, lpFirst, liCount);
                    }
                    else
                    {
                        const Vector3 lStart = lpQuery->mLineStart;
                        const Vector3 lEnd = lpQuery->mLineEnd;
                        mpVolumeLineQuery->InitQuery(lapVolumes, lapTransforms, 1, lStart, lEnd, 0.0f);
                        while (!mpVolumeLineQuery->Finished())
                        {
                            const u32 luCount = mpVolumeLineQuery->GetAllIntersections();
                            const rw::collision::VolumeLineSegIntersectResult* lpHits = mpVolumeLineQuery->m_resBuffer;
                            liCount += luCount;
                            for (u32 luHit = 0; luHit < luCount; ++luHit)
                            {
                                const rw::collision::VolumeLineSegIntersectResult& lrHit = lpHits[luHit];
                                LineTestIntersection lHit;
                                lHit.mPosition = lrHit.position;
                                lHit.mNormal = lrHit.normal;
                                lHit.mVolumeInstanceId.muId = static_cast<u64>(static_cast<s64>(liInstance));
                                lHit.mEntityId = EntityId(luEntityIndex);
                                lHit.mfLineParam = lrHit.lineParam;
                                const rw::collision::Volume* lpHitVolume = lrHit.vRef.volume;
                                lHit.mu16MaterialTag = lpHitVolume ? static_cast<u16>(lpHitVolume->muSurfaceID) : 0;
                                lHit.mu16GroupTag = lpHitVolume ? static_cast<u16>(lpHitVolume->muGroupID) : 0;
                                lpIntersections->Append(lHit);
                                if (!lpFirst)
                                    lpFirst = &(*lpIntersections)[lpIntersections->GetLength() - 1];
                            }
                        }
                    }
                }
                liInstance = lpInstance->miNextEntityVolumeInstance;
                lpInstance = static_cast<const EntityManager*>(mpEntityManager)->GetVolumeInstance(liInstance);
            }
        }
        lpOutResult->miNumResults = liCount;
        lpOutResult->mpaResults = lpFirst;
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
        lpOutResult->mu16MaterialTag = 0;                  // sth 0, 0x36(r30)
        lpOutResult->mu16GroupTag    = 0;                  // sth 0, 0x38(r30)
        lpOutResult->mQueryId        = lpQuery->mQueryId;  // lwz 0x20(r21) ; stw 0(r30)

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
                if ((mpVolumeManager->GetVolumeTypeFlags(liVolumeIndex) & lpQuery->mxVolumeTypeFlags) != 0)
                {
                    const rw::collision::Volume* lpVolume = mpVolumeManager->GetRwVolume(liVolumeIndex);   // :628 var_6C
                    const Matrix44Affine*        lpMatrix = &lpVolumeInstance->mWorldSpaceTransform;       // :629 var_70
                    mpVolumeLineQuery->InitQuery(&lpVolume, &lpMatrix, 1, lpQuery->mLineStart, lpQuery->mLineEnd, 0.0f);   // flt_82001CC0 (f29)
                    while (!mpVolumeLineQuery->Finished())
                    {
                        s32 liNearestResultIndex = -1;                                                         // r29
                        const u32 liNumResults = mpVolumeLineQuery->GetAllIntersections();
                        const rw::collision::VolumeLineSegIntersectResult* lpResultsBuffer =
                            mpVolumeLineQuery->m_resBuffer;                                      // lwz 0x10 once
                        for (u32 liResult = 0; liResult < liNumResults; ++liResult)
                        {
                            const rw::collision::VolumeLineSegIntersectResult* lpResult = &lpResultsBuffer[liResult];   // :672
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

                        const rw::collision::VolumeLineSegIntersectResult* lpResult = &lpResultsBuffer[liNearestResultIndex];   // :683
                        lpOutResult->mbIntersection        = true;               // stb 1, 0x3A
                        lpOutResult->mu16EntityIndex       = lu16EntityIndex;    // sth r20, 0x34
                        lpOutResult->mfLineParam           = lpResult->lineParam;   // lfs 0x40 ; stfs 0x30
                        lpOutResult->mPosition = lpResult->position;
                        lpOutResult->muVolumeInstanceIndex = static_cast<u32>(liVolumeInstanceIndex);
                        lpOutResult->mNormal = lpResult->normal;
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
                // 0x828C9074: the next instance through the CONST overload (0x828B9F28), its index kept (r22).
                liVolumeInstanceIndex = lpVolumeInstance->miNextEntityVolumeInstance;
                lpVolumeInstance = static_cast<const EntityManager*>(mpEntityManager)->GetVolumeInstance(liVolumeInstanceIndex);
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
