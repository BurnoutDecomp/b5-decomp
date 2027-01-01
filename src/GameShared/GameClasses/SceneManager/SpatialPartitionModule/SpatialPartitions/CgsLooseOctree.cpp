// ===========================================================================
// CgsSceneManager::LooseOctree -- broad-phase loose-quadtree body-home TU.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   LooseOctree::LooseOctree (ctor)             @ 0x828C9718
//   LooseOctree::operator new                   @ 0x828BADD8
//   LooseOctree::Construct                      @ 0x828C99D8
//   LooseOctree::AllocRecursive                 @ 0x828BB4A0
//   LooseOctree::PrepareRecursive               @ 0x828BB1E8
//   LooseOctree::Prepare                        @ 0x828CA2D0
//   LooseOctree::CalcNextSubNode                @ 0x828B11A0
//   LooseOctree::CalcNodeCorners                @ 0x828B0D40
//   LooseOctree::EntityInsideNodeBounds         @ 0x828C9768
//   LooseOctree::FlagBranchForUpdate            @ 0x828AA800
//   LooseOctree::TestLineAgainstNodeBoundingBox @ 0x828B0FC8
//   LooseOctree::UpdateNodeYBounds              @ 0x828B0EC8
//   LooseOctree::UpdateRecursive                @ 0x828B12A0
//   LooseOctree::AddEntityToGraph/AddEntityInternal   @ 0x828BB648
//   LooseOctree::RemoveEntityFromGraph/RemoveEntityInternal @ 0x828C9818 / 0x828BB948
//   LooseOctree::SetEntityPosition              @ 0x828C9820
//   LooseOctree::SetEntityRadius                @ 0x828BC740
//   LooseOctree::Update                         @ 0x828D0180
//   LooseOctree::AdaptiveDepthUpdateRemoveNodesRecursive @ 0x828CA4F8  (2026-09-25, FX-OCTREE)
//   LooseOctree::AdaptiveDepthUpdateAddNodesRecursive    @ 0x828CA360  (2026-09-25, FX-OCTREE)
//   LooseOctree::SplitAndPropogateRecursive     @ 0x828BBBD0  (2026-09-25, FX-OCTREE)
//   LooseOctree::MergeSubTreeRecursive          @ 0x828BC340  (2026-09-25, FX-OCTREE)
//   LooseOctree::AddJobFrustumTest              @ 0x828AA958
//   LooseOctree::StartFrustumTestJobs           @ 0x828B23E0
//   LooseOctree::WaitForFrustumTestJobResults   @ 0x828B2558
//   LooseOctree::FrustumTestVp                  @ 0x828CA7F8
//   LooseOctree::FrustumTest                    @ 0x828D0270
//   LooseOctree::FrustumTestVpRecursive         @ 0x828BDC38
//   LooseOctree::TrivialAcceptRecursive         @ 0x828B1B50
//   LooseOctree::FrustumTestEntities            @ 0x828B1CA0
//   LooseOctree::NodeInsideFrustum              @ 0x828BDAC0
//   LooseOctree::SphereTest / SphereTestRecursive   (the coarse sphere query, 2026-09-11)
//   LooseOctree::LineTestOptimized              @ 0x828CA5F8  (2026-09-25, FX-FOLLOWUPS)
//   LooseOctree::LineTestRecursive              @ 0x828BCF50  (2026-09-25, FX-FOLLOWUPS)
//   LooseOctree::VolumeTest                     @ 0x828CA910  (2026-09-25, FX-FOLLOWUPS)
//   LooseOctree::VolumeTestRecursive            @ 0x828BDE28  (2026-09-25, FX-FOLLOWUPS)
//
// Behaviour-faithful (semantic parity): the X360 hand-vectorises the geometry over
// VMX; these bodies reproduce the same math on the named Vector3/Vector4 lanes.
//
//
// THE ADAPTIVE DEPTH (2026-09-25, crash parity FX-OCTREE). Update @0x828D0180 runs two passes before the
// bounds update: AdaptiveDepthUpdateRemoveNodesRecursive merges back any refined sub-tree whose entity count
// has fallen to muAdaptiveNodeSplitThreshold (32) or fewer, and AdaptiveDepthUpdateAddNodesRecursive splits
// any leaf holding more than that, down to depth muAdaptiveMaxDepth (10), with four-node groups taken from
// mFreeNodeGroupPool (the static tree's groups + KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_POOL_SIZE spares).
// Until this date the PC ran neither, under a FLAG that called the refinement "not a divergence in the
// results". The result SET of a query is indeed the same either way (loose bounds contain their spheres),
// but the ORDER is not -- a split re-files a leaf's chain into its children, and the walks visit a node's
// own chain before its children -- and neither is the cost: measured on exe 340af252 one static leaf held
// 3360 entities (89% of the world), so every frustum / sphere / line / volume query tested thousands of
// spheres per leaf where the console tests at most about 32 per node.
// ===========================================================================
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "rw/rwcore_structs.h"   // rw::IResourceAllocator / rw::Resource / rw::ResourceDescriptor (operator new)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Half (UpdateRecursive)
#include "rw/math/vpu/vector3_operation.h"                // GetVector3_One (LineTestOptimized's reciprocals)
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManager.h" // SpatialPartitionConstructParams

// The EA-jobs SDK chain drags in a platform header that #defines a function-like
// GetFreeSpace macro; neutralise it before CgsCoarseQueryResultBuffer.h, whose
// CoarseQueryResultBuffer<N>::GetFreeSpace() declaration would otherwise fail to parse.
#ifdef GetFreeSpace
#undef GetFreeSpace
#endif
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsCoarseQueryResultBuffer.h" // CoarseQueryResultBuffer<16384>

#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"      // TestLineSphere4 / TestLineBoundingBoxAgainstAxisAlignedBox4
#include "vendor/renderware/collision/CollisionVolume.hpp"                    // rw::collision::Volume / BoxVolume / SphereVolume
#include "vendor/renderware/collision/LineSegIntersect.hpp"                   // VolumeLineSegIntersectResult

#include <vectorintrinsics.h>
#include <cmath>     // std::fabs
#include <cstring>   // std::memcpy

// ARTIST's __FILE__ for this source (string @0x820F32E8).
#define CGS_ARTIST_LOOSE_OCTREE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.cpp"

// includes folded in from the CgsLooseOctree_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT

void FrustumTestEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

namespace CgsSceneManager
{
    static s32 giFrustumJobDebugMode;

    // DWARF CgsLooseOctree.cpp:115 .. :127: the CPU-monitor handles in declaration order (X360 0x82F33F14 .. 0x82F33F44, .data, -1).
    s32 LooseOctree::_miLineTestPerfMon = -1;
    s32 LooseOctree::_miLineSphereTestPerfMon = -1;
    s32 LooseOctree::_miLineBBoxTestPerfMon = -1;
    s32 LooseOctree::_miVPLineTestPerfMon = -1;
    s32 LooseOctree::_miVPLineSphereTestPerfMon = -1;
    s32 LooseOctree::_miVPLineSphereTest16PerfMon = -1;
    s32 LooseOctree::_miVPLineSphereTest4PerfMon = -1;
    s32 LooseOctree::_miVPLineSphereTest1PerfMon = -1;
    s32 LooseOctree::_miVPLineBBoxTestPerfMon = -1;
    s32 LooseOctree::_miVPLineSphereTrace = -1;
    s32 LooseOctree::_miFrustumTestPerfMon = -1;
    s32 LooseOctree::_miVolumeTestPerfMon = -1;
    s32 LooseOctree::_miSphereTestPerfMon = -1;

    // File-scope variables, DWARF's names and internal linkage (CgsLooseOctree.cpp:53 / :56 / :57 / :62: the dump prints no `extern`).
    // The empty-node Y sentinels PrepareRecursive / UpdateRecursive seed the loose band with: MinY starts at KF_MAX_Y and is
    // Min'd down, MaxY at KF_MIN_Y and Max'd up, so the band is empty until an entity widens it. UpdateRecursive also uses
    // MaxY == KF_MIN_Y as the EMPTY-SUBTREE test (vcmpeqfp. @0x828B1630), so the value is load-bearing.
    // KF_NODE_HEIGHT_OFFSET is the slack UpdateRecursive adds to the loose Y band: applied INSIDE the per-entity loop against
    // the already-padded field, so a node's band grows by 5 * (number of entities filed on it); reproduced literally.
    // Values and addresses from the image: 0x820F2718 = 5.0f, 0x820F271C = 1000000.0f, 0x820F27C0 = -1000000.0f.
    const float32_t KF_NODE_HEIGHT_OFFSET = 5.0f;            // :53
    const float32_t KF_MAX_Y = 1000000.0f;                   // :56
    const float32_t KF_MIN_Y = -1000000.0f;                  // :57

    // CgsLooseOctree.cpp:62 (`Vector3 KA_LOOSE_OCTREE_CHILD_OFFSETS[4]`, a non-const array: ARTIST's CRT initialiser thunk 0x82C6F7B8 fills
    // 0x83085A70 with {-0.25, 0, -0.25}, {0.25, 0, -0.25}, {-0.25, 0, 0.25}, {0.25, 0, 0.25} (0x8200D56C holds -0.25f, 0x82003F40 holds
    // 0.25f, 0x82001CC0 holds 0.0f, the w word is zero). Scaled by the parent's FULL size, each child sits a quarter of the parent extent off centre in
    // X / Z and not at all in Y (the tree does not split in Y -- it tracks a loose [minY, maxY] band per node). The order is the one
    // CalcNextSubNode resolves: child 1 is +X, child 2 is +Z. It is observable: every walk visits the four children in this order.
    static Vector3 KA_LOOSE_OCTREE_CHILD_OFFSETS[KU_NUM_SUBNODES] =
    {
        Vector3(-0.25f, 0.0f, -0.25f),   // -0.25f is 0x8200D56C, 0.0f is 0x82001CC0
        Vector3( 0.25f, 0.0f, -0.25f),   // 0.25f is 0x82003F40 (0x8200D56C holds -0.25f)
        Vector3(-0.25f, 0.0f,  0.25f),   // 0x8200D56C, 0x82003F40
        Vector3( 0.25f, 0.0f,  0.25f),   // 0x82003F40
    };



    // 0x828BADD8 -- placement-new that carves a LooseOctree out of a RenderWare resource
    // allocator. Descriptor entry 0 = {m_size = luSize, m_alignment = 16}, entries 1..4 =
    // {m_size = 0, m_alignment = 1}; dispatch through the allocator's resource-allocation
    // virtual and return m_baseResources[0].
    void* LooseOctree::operator new(size_t luSize, rw::IResourceAllocator* lpAllocator)
    {
        return lpAllocator->AllocateMemoryResource(static_cast<u32>(luSize), 16, 0);
    }

    // ===========================================================================
    // Construct @ 0x828C99D8
    //
    // Copy the construct params out, size the node array from the level count, carve
    // the node array, the per-node sub-tree-mask array and the free-node-group pool's two
    // arrays out of the scene resource allocator, build the STATIC tree topology
    // (AllocRecursive, which takes its groups from the pool) and reset the job state.
    //
    // The node count (asm @0x828C9A40..0x828C9AB0):
    //   uiNumSubNodes = sum(k = 1 .. muDepth-1) 4^k
    //   uiNumNodes    = ((uiNumSubNodes + 0x2003) & ~3) + 1
    // i.e. the static sub-node total rounded up to a whole four-node group, plus
    // KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_POOL_SIZE spare groups for the adaptive-depth
    // refinement, plus node 0 (the root). Reproduced exactly so the memory profile
    // matches the console's.
    //
    // The host carve is the console's byte for byte: a node is 0x60 on both, a sub-tree mask
    // 4, a pool entry and a free index 2 (static_asserts in the header). For the world tree
    // (depth 3: 2053 groups, 8213 nodes) that is 788448 + 32852 + 4106 + 4106 bytes.
    // ===========================================================================
    void LooseOctree::Construct(SpatialPartitionConstructParams* lpConstructParams,
                                rw::IResourceAllocator* lpAllocator)
    {
        muDepth                      = static_cast<u32>(lpConstructParams->muDepth);
        mCentrePos                   = lpConstructParams->mCentrePos;
        mfBaseSize                   = lpConstructParams->mfBaseSize;
        mfLooseness                  = lpConstructParams->mfLooseness;
        mpEntityListNodes = GetBaseNode();
        muAdaptiveNodeSplitThreshold = static_cast<u32>(lpConstructParams->muAdaptiveNodeSplitThreshold);
        muAdaptiveMaxDepth           = static_cast<u32>(lpConstructParams->muAdaptiveMaxDepth);

        // DWARF CgsLooseOctree.cpp:160 / :161 / :162; the PS3 line table (:163 / :165) counts the levels with luDepth itself
        // (its register is incremented in the loop) and accumulates into luRequiredSubNodes, which :171 rounds in place.
        u32 luNumAllocations;
        u32 luDepth;
        u32 luRequiredSubNodes = 0;
        for (luDepth = 1; luDepth < muDepth; ++luDepth)
        {
            luRequiredSubNodes += (1u << (2 * luDepth));
        }

        // 0x828C9AA0 `addi 0x2003` / 0x828C9AA8 `clrrwi 2` / 0x828C9AB0 `srwi 2`.
        luRequiredSubNodes = (luRequiredSubNodes + (KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_POOL_SIZE * KU_NUM_SUBNODES)
                              + (KU_NUM_SUBNODES - 1)) & ~(KU_NUM_SUBNODES - 1);
        luNumAllocations = luRequiredSubNodes / KU_NUM_SUBNODES;

        // The four carves, in the console's order (the allocator's vtable +0x10 at 0x828C9B08 / 0x828C9B74 /
        // 0x828C9BD8 / 0x828C9C2C): nodes (16-aligned), sub-tree masks (128-aligned), the pool's entries
        // ("lpNodeAllocations", 16-aligned) and its free indices ("lpFreeIndices", 16-aligned). The three
        // asserts follow the four carves; nothing tests the mask array.
        mpNodes = static_cast<LooseOctreeNode*>(
            lpAllocator->AllocateMemoryResource((luRequiredSubNodes + 1) * sizeof(LooseOctreeNode), 16, 0));
        mpNodesEntityInfo = static_cast<LooseOctreeNodeEntityInfo*>(
            lpAllocator->AllocateMemoryResource((luRequiredSubNodes + 1) * sizeof(LooseOctreeNodeEntityInfo), 128, 0));
        LooseOctreeNodeAllocation* lpNodeAllocations = static_cast<LooseOctreeNodeAllocation*>(
            lpAllocator->AllocateMemoryResource(luNumAllocations * sizeof(LooseOctreeNodeAllocation), 16, 0));
        u16* lpFreeIndices = static_cast<u16*>(
            lpAllocator->AllocateMemoryResource(luNumAllocations * sizeof(u16), 16, 0));

        CGS_ASSERT_STREAM_AT(mpNodes != 0, "Failed to allocate mpNodes\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 181);                           // :181 (0x828C9C5C)
        CGS_ASSERT_STREAM_AT(lpNodeAllocations != 0, "Failed to allocate lpNodeAllocations\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 182);       // :182 (0x828C9CBC)
        CGS_ASSERT_STREAM_AT(lpFreeIndices != 0, "Failed to allocate lpFreeIndices\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 183);               // :183 (0x828C9D1C)

        // 0x828C9D78..0x828C9DD0 -- IndexedPool::Construct inlined: entries (+0x446A8), free indices (+0x446AC),
        // capacity (`sth +0x446B4`), then Clear (free index i = i, used = 0, free = capacity).
        mFreeNodeGroupPool.Construct(lpNodeAllocations, lpFreeIndices, static_cast<u16>(luNumAllocations));
        // 0x828C9DD4..0x828C9DFC -- entry g hands out the four nodes 1 + 4g .. 4 + 4g.
        for (u32 luAllocationIndex = 0; luAllocationIndex < luNumAllocations; ++luAllocationIndex)
        {
            lpNodeAllocations[luAllocationIndex].muFirstChildIndex = static_cast<u16>(1 + KU_NUM_SUBNODES * luAllocationIndex);
        }

        // 0x828C9E00..0x828C9E30 -- the root is node 0 (+0x446A0 = mpNodes), a leaf until AllocRecursive gives it
        // children; its parent is KU_INVALID_NODE (`r7 = 0xFFFF`).
        mpRootNode = mpNodes;
        mpRootNode->SetFirstChildIndex(KU_INVALID_NODE);

        AllocRecursive(lpAllocator, 0, 0, KU_INVALID_NODE);

        // 0x828C9E90 `lhzx +0x446B0` -> 0x828C9EF8 `stwx +0x44684`: the static tree's group count is the pool's
        // used count once AllocRecursive returns (5 for the world tree). AdaptiveDepthUpdateRemoveNodesRecursive
        // compares the used count against it to tell whether any adaptive group is out.
        miNumStaticNodes = static_cast<s32>(mFreeNodeGroupPool.GetNumUsed());

        // 0x828C9E34..0x828C9F7C -- the volume walk's two frames start as identity rotations with an all-zero
        // translation row, w included (1.0 is flt_82001C98, 0.0 flt_82001CC0; the rows are staged on the stack
        // and stored with stvx128 at +0x00 / +0x10 / +0x20 / +0x30 of mNodeTransform (+0x8D8D0) and
        // mEntityTransform (+0x8D910)) -- exactly Matrix44Affine::SetIdentity's four rows.
        mNodeTransform.SetIdentity();
        mEntityTransform.SetIdentity();

        // 0x828C9F50..0x828C9FE4 -- the entity arm's VolumeVolumeQuery, built in place in
        // macVolumeVolumeQueryBuffer (+0x446C0) for 100 volumes / 100 results: the descriptor, its size
        // assert (:208, `li r5, 0xD0`), then Initialize with the buffer table {buffer, 0, 0, 0, 0}
        // (var_1E0); the returned handle is stored at +0x8D8C8 (`stwx r8, r30, r7`).
        const rw::ResourceDescriptor lDesc = rw::collision::VolumeVolumeQuery::GetResourceDescriptor(
            KI_OCTREE_VOLUME_QUERY_NUM_VOLUMES, KI_OCTREE_VOLUME_QUERY_NUM_RESULTS);   // :207
        CGS_ASSERT_AT(lDesc.m_baseResourceDescriptors[0].m_size <= KU_OCTREE_VOLUME_VOLUME_QUERY_BUFFER_SIZE,
                   "VolumeVolumeQueryMem is too small", CGS_ARTIST_LOOSE_OCTREE_FILE, 208);
        mpVolumeVolumeQuery = rw::collision::VolumeVolumeQuery::Initialize(
            rw::Resource(macVolumeVolumeQueryBuffer), KI_OCTREE_VOLUME_QUERY_NUM_VOLUMES, KI_OCTREE_VOLUME_QUERY_NUM_RESULTS);

        // 0x828C9FE8..0x828CA09C -- the walk's two query volumes, built in place in their buffers with a
        // resource table {buffer, 0, 0, 0, 0}: a BoxVolume of half extents {1, 1, 1} (v1 = {flt_82001C98 x3,
        // 0}, table var_1C0 -> +0x8D6C0) stored at +0x8D8C4, then a SphereVolume of radius 1 (f1 =
        // flt_82001C98, table var_1A0 -> +0x8D7C0) stored at +0x8D8C0. VolumeTestRecursive rewrites the box's
        // half extents per node and the sphere's radius per entity.
        mpNodeVolume = rw::collision::BoxVolume::Initialize(rw::Resource(macBoxVolumeBuffer), 1.0f, 1.0f, 1.0f);
        mpEntityVolume = rw::collision::SphereVolume::Initialize(rw::Resource(macSphereVolumeBuffer), 1.0f);

        for (u32 luI = 0; luI < KU_NUM_FRUSTUM_TEST_JOBS; ++luI)
        {
            maJobResultBuffers[luI].Construct(lpAllocator);

            mabFrustumJobActive[luI]    = false;
            mabFrustumJobRequested[luI] = false;
            maFrustumTestJobData[luI].mQueryInfo.muNumQueries = 0;
        }

        // 0x828CA0D8 .. 0x828CA2C0 -- the twelve CPU monitors, page E_PMP_17 (`li r4, 0x11`), no minimum, the 80.0f budget
        // flt_82004A18 (loaded once into f31), scaled; then the trace handle cleared.
        _miLineTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("Octree LineTest", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miLineSphereTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("  LineSphere", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miLineBBoxTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("  BBox", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("Octree VP LineTest", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineSphereTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("  VP LineSphere", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineSphereTest16PerfMon = CgsDev::PerfMonCpu::AddMonitor("  VP LS 16", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineSphereTest4PerfMon = CgsDev::PerfMonCpu::AddMonitor("  VP LS 4", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineSphereTest1PerfMon = CgsDev::PerfMonCpu::AddMonitor("  VP LS 1", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineBBoxTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("  VP BBox", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miFrustumTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("Octree Frustum Test", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVolumeTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("Octree Volume Test", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miSphereTestPerfMon = CgsDev::PerfMonCpu::AddMonitor("Octree Sphere Test", CgsDev::E_PMP_17, false, 80.0f, true);   // 80.0f: 0x82004A18
        _miVPLineSphereTrace = 0;
    }

    // ===========================================================================
    // AllocRecursive @ 0x828BB4A0 (an export hole -- read with ppcdis; DWARF CgsLooseOctree.cpp:386)
    //
    // Build the STATIC tree topology: link node lu16NodeIndex to its parent, and above the
    // deepest static level Pop a four-node group from mFreeNodeGroupPool (bl sub_828B8DC0 @
    // 0x828BB598, IndexedPool::Pop: the FIRST free index, the last one moved into its slot)
    // and recurse into the four children. From the fresh pool Construct builds, the world
    // tree (depth 3) therefore takes group 0 for the root (nodes 1..4) and groups 2052,
    // 2051, 2050, 2049 for nodes 1..4 (nodes 8209.., 8205.., 8201.., 8197..): the static
    // leaves live at the END of the node array, not at 5..20. Until 2026-09-25 the PC handed
    // the groups out in order (5..20) from a private counter; the pool is now the console's.
    //   0x828BB4DC  "Can't allocate invalid node\n" (:388) when the index is KU_INVALID_NODE
    //   0x828BB56C  sth parent -> +0x40
    //   0x828BB578  `cmplw depth, muDepth - 1 ; bne` -- the deepest static level is a leaf
    //   0x828BB5A4  "Failed to allocate node children\n" (:406) on a null Pop; the child
    //               index is then read through it all the same (0x828BB5F4 `lhz 0(r22)`)
    // The allocator is only passed down (r18); the body never reads it.
    // ===========================================================================
    // DWARF (CgsSceneManagerUnity _compile): parameters luCurrentDepth / luNode / luParent, locals lpNode :391,
    // lpAllocation :405 and the u16 loop index luChildIndex :412 (ARTIST 0x828BB628 masks the counter to 16 bits).
    void LooseOctree::AllocRecursive(rw::IResourceAllocator* lpAllocator, u32 luCurrentDepth, u16 luNode,
                                     u16 luParent)
    {
        LooseOctreeNode* lpNode;
        CGS_ASSERT_STREAM_AT(luNode != KU_INVALID_NODE, "Can't allocate invalid node\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 388);

        lpNode = &mpNodes[luNode];
        lpNode->SetParentIndex(luParent);

        if (luCurrentDepth == muDepth - 1)
        {
            lpNode->SetFirstChildIndex(KU_INVALID_NODE);   // the deepest static level: a leaf
            return;
        }

        LooseOctreeNodeAllocation* lpAllocation = mFreeNodeGroupPool.Pop();
        CGS_ASSERT_STREAM_AT(lpAllocation != 0, "Failed to allocate node children\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 406);
        lpNode->SetFirstChildIndex(lpAllocation->muFirstChildIndex);

        for (u16 luChildIndex = 0; luChildIndex < KU_NUM_SUBNODES; ++luChildIndex)
        {
            AllocRecursive(lpAllocator, luCurrentDepth + 1, lpNode->GetFirstChildIndex() + luChildIndex, luNode);
        }
    }

    // ===========================================================================
    // PrepareRecursive @ 0x828BB1E8
    //
    // Seed one node's geometry + empty state, then recurse into its four children.
    // lfSize is the node's FULL size; the half size is lfSize * 0.5 (proven by
    // SplitAndPropogateRecursive @0x828BBD30, which recovers a node's full size as
    // mParams0.y * 2.0 and passes mParams0.y down as the child's lfSize).
    //   mParams0.y HalfBaseSize        = lfSize * 0.5
    //   mParams0.w HalfSize            = HalfBaseSize
    //   mParams0.z MaxRadiusThreshold  = mfLooseness * lfSize
    //   mParams0.x MaxEntityRadius     = 0
    //   mParams1.x MinY = +BIG, .y MaxY = -BIG   (empty band; vmin/vmax'd by entities)
    //   mParams1.z HalfHeight          = 0
    //   mHalfDimensions = { HalfSize, HalfHeight, HalfSize }
    // The topology (parent / first child) is NOT touched here -- it belongs to
    // AllocRecursive and the adaptive split/merge.
    // ===========================================================================
    void LooseOctree::PrepareRecursive(u16 luNode, Vector3 lCentrePos, float32_t lfBaseSize)
    {
        CGS_ASSERT_STREAM_AT(luNode != KU_INVALID_NODE, "Can't prepare invalid node\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 330);

        LooseOctreeNode* lpNode = &mpNodes[luNode];                                        // :332
        LooseOctreeNodeEntityInfo* lpNodeEntityInfo = &mpNodesEntityInfo[luNode];          // :335

        lpNodeEntityInfo->mxSubTreeEntityFlags = 0;
        lpNode->muSubTreeEntityCount = 0;
        lpNode->mxNodeEntityFlags = 0;
        lpNode->mEntityList.Init(mpEntityListNodes);
        lpNode->muFlags = 0;

        lpNode->SetHalfBaseSize(lfBaseSize * 0.5f);
        lpNode->SetHalfSize(lpNode->GetHalfBaseSize());
        lpNode->SetMaxRadiusThreshold(mfLooseness * lfBaseSize);
        lpNode->SetPosition(lCentrePos);
        lpNode->SetMaxEntityRadius(0.0f);
        lpNode->SetMinY(KF_MAX_Y);
        lpNode->SetMaxY(KF_MIN_Y);
        lpNode->SetHalfHeight(0.0f);
        lpNode->SetHalfDimensions(Vector3(lpNode->GetHalfSize(), lpNode->GetHalfHeight(), lpNode->GetHalfSize()));

        if (lpNode->HasChildren())
        {
            for (u16 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                                // :359
            {
                Vector3 lNodeCentrePos = KA_LOOSE_OCTREE_CHILD_OFFSETS[luI] * lfBaseSize + lCentrePos;   // :362
                PrepareRecursive(static_cast<u16>(lpNode->GetFirstChildIndex() + luI), lNodeCentrePos, lfBaseSize * 0.5f);
            }
        }
    }

    // ===========================================================================
    // Prepare @ 0x828CA2D0
    //
    //   PrepareRecursive(0, mCentrePos, mfBaseSize);
    //   mpRootNode->SetHalfBaseSize(mfBaseSize * 0.5);   // a redundant restatement of
    //                                                    // what PrepareRecursive stored
    //   return true;
    // ===========================================================================
    bool LooseOctree::Prepare()
    {
        PrepareRecursive(0, mCentrePos, mfBaseSize);

        // The root's HalfBaseSize is then OVERRIDDEN to mfBaseSize * 4 (X360 @0x828CA328,
        // flt_82004EF4 == 4.0f) -- four times the world extent, so EntityInsideNodeBounds
        // can never reject at the root and an entity outside the authored world still
        // files somewhere. (The pseudocode drops this fmuls entirely; only the asm has it.)
        // DWARF's call list for Prepare names LooseOctreeNode::SetHalfBaseSize and VecFloat::VecFloat(float);
        // ARTIST has no mpNodes guard (0x828CA2E4..0x828CA304: the call follows the argument loads).
        mpRootNode->SetHalfBaseSize(mfBaseSize * 4.0f);

        return true;
    }

    bool LooseOctree::Release()
    {
        return true;
    }

    // ARTIST vtable slot 4 points to the folded return at 0x8284CB38.
    void LooseOctree::DebugRender(bool)
    {
    }

    void LooseOctree::Destruct()
    {
    }

    // ===========================================================================
    // CalcNextSubNode @ 0x828B11A0 -- which of the four sub-nodes a position falls in. The
    // split is in the world XZ plane about the node centre, in the order
    // KAF_LOOSE_OCTREE_CHILD_OFFSETS above lays the children out.
    //   0x828B11C8  "lpNode->HasChildren()" (0x820F435C, line 0x207 = 519) on a leaf
    //   0x828B1224  vcmpgtfp. NODE.z > pos.z (v12 = splat node.z, v13 = splat pos.z); CR6
    //               all-true -> r11; `beq` 0x828B1248 to the +z pair when it is NOT greater
    //   0x828B124C  (-z pair) vcmpgtfp. NODE.x > pos.x: greater -> child 0, else +0x60 child 1
    //   0x828B1268  (+z pair) vcmpgtfp. NODE.x > pos.x: greater -> +0xC0 child 2, else +0x120
    //               child 3
    // The console asks whether the NODE is greater, so a position exactly on a centre line --
    // and a NaN coordinate, for which the compare is false -- goes to the + side; `pos > node`
    // (the PC's old test) sent both to the - side. It returns the child's address, mpNodes +
    // first child + the offset (DWARF cpp:517: `LooseOctreeNode*`, no locals).
    // ===========================================================================
    LooseOctreeNode* LooseOctree::CalcNextSubNode(Vector3 lPosition, const LooseOctreeNode* lpNode) const
    {
        CGS_ASSERT_AT(lpNode->HasChildren(), "lpNode->HasChildren()", CGS_ARTIST_LOOSE_OCTREE_FILE, 519);
        LooseOctreeNode* lpChildren = &mpNodes[lpNode->GetFirstChildIndex()];   // :521
        if (lPosition.GetZ() < lpNode->GetPosition().GetZ())
        {
            if (lPosition.GetX() < lpNode->GetPosition().GetX())
            {
                return lpChildren;
            }
            return lpChildren + 1;
        }
        if (lPosition.GetX() < lpNode->GetPosition().GetX())
        {
            return lpChildren + 2;
        }
        return lpChildren + 3;
    }

    // 0x828C9768 -- EntityInsideNodeBounds: true iff the entity's bounding-sphere centre
    // lies within the node's horizontal (X and Z) half-base extent.
    bool LooseOctree::EntityInsideNodeBounds(u16 lu16EntityIndex, LooseOctreeNode* lpNode)
    {
        CGS_ASSERT_AT(lu16EntityIndex < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\"
                      "SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h", 392);

        const CgsGeometric::Sphere& lrSphere = maEntityBoundingSpheres[lu16EntityIndex];
        const Vector3 lDiff = lrSphere.mData.GetVector3() - lpNode->GetPosition();
        const f32 lfHalfBaseSize = VecFloat(lpNode->mParams0.GetY()).GetFloat();

        if (std::fabs(static_cast<f32>(lDiff.GetX())) > lfHalfBaseSize ||
            std::fabs(static_cast<f32>(lDiff.GetZ())) > lfHalfBaseSize)
        {
            return false;
        }
        return true;
    }

    // 0x828AA800 -- FlagBranchForUpdate: set NEEDS_UPDATE on the node and every ancestor.
    void LooseOctree::FlagBranchForUpdate(LooseOctreeNode* lpNode)
    {
        do
        {
            lpNode->muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            if (!lpNode->HasParent())
                break;
            lpNode = &mpNodes[lpNode->GetParentIndex()];
        } while (true);
    }

    // 0x828B0EC8 -- UpdateNodeYBounds: if the entity's vertical extent pushes past the
    // node's current [minY, maxY], flag the branch so UpdateRecursive re-derives it.
    void LooseOctree::UpdateNodeYBounds(LooseOctreeNode* lpNode, u16 lu16EntityIndex)
    {
        CGS_ASSERT_AT(lu16EntityIndex < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\"
                      "SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h", 392);

        const CgsGeometric::Sphere& lrSphere = maEntityBoundingSpheres[lu16EntityIndex];
        const f32 lfEntityY = Vector3(lrSphere.mData.mV).GetY().GetFloat();
        const VecFloat lvfMaxY = lpNode->mParams1.GetY();

        if (lvfMaxY < VecFloat(lfEntityY + VecFloat(lrSphere.mData.GetPlus()).GetFloat()) ||
            VecFloat(lfEntityY - VecFloat(lrSphere.mData.GetPlus()).GetFloat()) < VecFloat(lpNode->mParams1.GetX()))
        {
            FlagBranchForUpdate(lpNode);
        }
    }

    // ===========================================================================
    // UpdateRecursive @ 0x828B12A0 (DWARF CgsLooseOctree.cpp:647; _compile/CgsSceneManagerUnity.cpp: locals lpNode :649,
    // lpNodeEntityInfo :651, lpListNode :662, lpEntity :672, lEntityBoundingSphere :673, lfEntityY :678,
    // luFirstChildIndex :696, lpChildren :697, lpChildrenEntityInfo :700, luI :703, lpChildNode :707,
    // lpChildNodeEntityInfo :710, lOrigPosition :739).
    //
    // Re-derive one branch's loose bounds bottom-up: a node's [minY, maxY] band is the union of its own entities'
    // vertical extents (each padded by KF_NODE_HEIGHT_OFFSET inside the loop, so the band grows by the pad once per
    // entity: ARTIST 0x828B14A0 / 0x828B14DC) and its children's bands, its MaxEntityRadius is the largest radius it
    // holds, and its loose HalfSize / HalfHeight / centre height follow from those. Clears NEEDS_UPDATE on the way out.
    // ===========================================================================
    void LooseOctree::UpdateRecursive(u16 luNodeIndex)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];
        LooseOctreeNodeEntityInfo* lpNodeEntityInfo = &mpNodesEntityInfo[luNodeIndex];

        lpNode->SetMaxEntityRadius(0.0f);
        lpNode->SetMinY(KF_MAX_Y);
        lpNode->SetMaxY(KF_MIN_Y);

        SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();
        lpNodeEntityInfo->mxSubTreeEntityFlags = 0;
        lpNode->mxNodeEntityFlags = 0;
        while (lpListNode != 0)
        {
            SpatialPartitionEntity* lpEntity = lpListNode->GetData();
            const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(CalcEntityIndex(*lpListNode));

            lpNode->SetMaxEntityRadius(Max(lEntityBoundingSphere.GetRadius(), lpNode->GetMaxEntityRadius()));

            float32_t lfEntityY = lEntityBoundingSphere.GetPosition().GetY();
            lpNode->SetMaxY(Max(lpNode->GetMaxY(), VecFloat(lfEntityY + lEntityBoundingSphere.GetRadius().GetFloat())) +
                            KF_NODE_HEIGHT_OFFSET);
            lpNode->SetMinY(Min(lpNode->GetMinY(), VecFloat(lfEntityY - lEntityBoundingSphere.GetRadius().GetFloat())) -
                            KF_NODE_HEIGHT_OFFSET);

            lpNode->mxNodeEntityFlags |= lpEntity->mxTypeFlags;
            lpListNode = lpNode->mEntityList.GetNext(lpListNode);
        }

        lpNodeEntityInfo->mxSubTreeEntityFlags = lpNode->mxNodeEntityFlags;

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();
            LooseOctreeNode* lpChildren = &mpNodes[luFirstChildIndex];
            LooseOctreeNodeEntityInfo* lpChildrenEntityInfo = &mpNodesEntityInfo[luFirstChildIndex];

            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
            {
                LooseOctreeNode* lpChildNode = &lpChildren[luI];
                LooseOctreeNodeEntityInfo* lpChildNodeEntityInfo = &lpChildrenEntityInfo[luI];
                if ((lpChildNode->muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    UpdateRecursive(static_cast<u16>(luFirstChildIndex + luI));
                }

                lpNode->SetMaxEntityRadius(Max(lpChildNode->GetMaxEntityRadius(), lpNode->GetMaxEntityRadius()));
                lpNode->SetMinY(Min(lpNode->GetMinY(), lpChildNode->GetMinY()));
                lpNode->SetMaxY(Max(lpNode->GetMaxY(), lpChildNode->GetMaxY()));
                lpNodeEntityInfo->mxSubTreeEntityFlags |= lpChildNodeEntityInfo->mxSubTreeEntityFlags;
            }
        }

        // MaxY still at the seed == the whole sub-tree is empty (ARTIST's vcmpeqfp. against KF_MIN_Y 0x820F27C0, 0x828B1630).
        if (lpNode->GetMaxY() != KF_MIN_Y)
        {
            lpNode->SetHalfHeight((lpNode->GetMaxY() - lpNode->GetMinY()) * rw::math::vpu::GetVecFloat_Half());
            Vector3 lOrigPosition = lpNode->GetPosition();
            lOrigPosition.SetY((lpNode->GetMaxY() + lpNode->GetMinY()) * rw::math::vpu::GetVecFloat_Half());
            lpNode->SetPosition(lOrigPosition);
        }
        else
        {
            lpNode->SetHalfHeight(0.0f);
        }

        // The LOOSE horizontal half-extent: an entity is filed by its CENTRE, so the box grows by the largest radius the
        // sub-tree holds for it to contain every sphere.
        lpNode->SetHalfSize(lpNode->GetHalfBaseSize() + lpNode->GetMaxEntityRadius());
        lpNode->SetHalfDimensions(Vector3(lpNode->GetHalfSize(), lpNode->GetHalfHeight(), lpNode->GetHalfSize()));
        lpNode->muFlags &= ~KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
    }

    // ===========================================================================
    // AddEntityToGraph / AddEntityInternal @ 0x828BB648 (DWARF CgsLooseOctree.cpp:433)
    //
    // Descend from the root while the entity's sphere still fits the child it falls in
    // (CalcNextSubNode picks the child; the descent also stops once the entity's DIAMETER exceeds the
    // node's MaxRadiusThreshold -- a large object is filed higher up so the loose bounds of the
    // small cells stay tight), then link it onto that node's entity list.
    // DWARF locals :435 lpEntity, :436 lpEntityInfo, :437 lEntityBoundingSphere, :439 lpNode, :441 position,
    // :443 radius; the three header asserts run first (ARTIST 0x828BB680 / 0x828BB6AC / 0x828BB6D8: :370, :384, :392).
    // The descent is the update-then-test loop ARTIST lays out: the node's flags and sub-tree count are updated BEFORE
    // the stop test (0x828BB75C..0x828BB764 for the root, 0x828BB7E0..0x828BB808 for each child entered), the test
    // being `radius > threshold` first, `HasChildren()` second (0x828BB798, 0x828BB7AC). The `while (!(radius > ..) &&
    // HasChildren())` spelling gave 86.7 and a different schedule; this form 91.9.
    // OPEN (91.9): ARTIST loads the sphere vector twice (0x828BB730 for the radius splat, 0x828BB734 for `position`,
    // which stays in v127 across the CalcNextSubNode call), where the XDK folds the two loads into one and splats the radius
    // out of the position register (vspltw128). Tried without effect: `position` as a value or a reference, declared before or
    // after `radius`, GetPosition() called at the use site (two loads, but v127 is then not kept across the call), the
    // reference formed from GetData().GetVector3(). No source fact found for the second load.
    // ===========================================================================
    void LooseOctree::AddEntityToGraph(u16 lu16Id)
    {
        AddEntityInternal(lu16Id);
    }

    void LooseOctree::AddEntityInternal(u16 lu16EntityIndex)
    {
        SpatialPartitionEntityNode& lpEntity = GetEntity(lu16EntityIndex);                                       // :435
        SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfo(lu16EntityIndex);                               // :436
        const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);            // :437

        LooseOctreeNode* lpNode = mpRootNode;                                                                    // :439

        const Vector3& position = lEntityBoundingSphere.GetPosition();                                           // :441
        float32_t radius = lEntityBoundingSphere.GetRadius() * 2.0f;                                             // :443

        for (;;)
        {
            lpNode->muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            ++lpNode->muSubTreeEntityCount;

            if (radius > lpNode->GetMaxRadiusThreshold() || !lpNode->HasChildren())
            {
                break;
            }
            lpNode = CalcNextSubNode(position, lpNode);
        }

        lpNode->mEntityList.AddTail(&lpEntity);
        lpEntityInfo->muSpatialPartitionNodeID = GetSpatialPartitionIdByNode(lpNode);
    }

    // ===========================================================================
    // RemoveEntityFromGraph / RemoveEntityInternal @ 0x828C9818 / 0x828BB948 (DWARF CgsLooseOctree.cpp:477)
    // DWARF locals :479 lpEntity, :480 lpEntityInfo, :481 luNodeIndex, :482 lpNode; the first two header asserts
    // (:370, :384) run first (0x828BB974 / 0x828BB9A0), the node is addressed from the info record's id
    // (0x828BB9D4..0x828BB9F4) and RemoveNode is inlined with its streamed :1137 assert (0x828BBAD4).
    // OPEN (85.4): the walk up. ARTIST forms the address of the node's parent-index field (`addi r10,r27,0x40`, 0x828BBB60)
    // before the flags store, tests HasParent through the displacement (`lhz r8,0x40(r27)`) and reads GetParentIndex through
    // that pointer at the loop top (`lhz r11,0(r10)`, 0x828BBB88), re-forming the pointer for the next node (0x828BBBA8); the
    // XDK reuses the one load (`slwi` where ARTIST has `rotlwi`). The same pointer shape is in FlagBranchForUpdate
    // 0x828AA800 (60.5). Tried without effect: HasParent written through GetParentIndex(), GetParentIndex returning a
    // reference, `mpNodes + index` for `&mpNodes[index]`.
    // ===========================================================================
    void LooseOctree::RemoveEntityFromGraph(u16 lu16Id)
    {
        RemoveEntityInternal(lu16Id);
    }

    void LooseOctree::RemoveEntityInternal(u16 lu16EntityIndex)
    {
        SpatialPartitionEntityNode* lpEntity = &GetEntity(lu16EntityIndex);
        SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfo(lu16EntityIndex);
        const u32 luNodeIndex = GetNodeBySpatialPartitionId(lpEntityInfo->muSpatialPartitionNodeID);
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];

        lpNode->mEntityList.RemoveNode(lpEntity);
        lpEntityInfo->muSpatialPartitionNodeID = 0;
        do
        {
            lpNode->muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            --lpNode->muSubTreeEntityCount;
            if (!lpNode->HasParent())
                break;
            lpNode = &mpNodes[lpNode->GetParentIndex()];
        } while (true);
    }

    // ===========================================================================
    // SetEntityPosition @ 0x828C9820 / SetEntityRadius @ 0x828BC740
    //
    // Update the bounding sphere, then re-file the entity when it no longer fits the
    // node it is in (the X360 re-runs EntityInsideNodeBounds and, when it fails, pulls
    // the entity out and re-descends); otherwise just widen the branch's Y band.
    // ===========================================================================
    void LooseOctree::SetEntityPosition(u16 lu16Index, Vector3 lPosition)
    {
        // DWARF CgsLooseOctree.h:643 (locals :645 / :646 / :647). ARTIST 0x828C9820: the two header asserts (GetEntityInfo :384,
        // GetEntityBoundingSphere :392) run first, then the node is addressed from the info record's id (0x828C98C0..0x828C98EC)
        // and the sphere's position is stored (vrlimi128, the radius lane kept). No null test of the node, no `mpNodes` guard.
        SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfo(lu16Index);                                  // :645
        CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16Index);                     // :646
        LooseOctreeNode* lpNode = &mpNodes[GetNodeBySpatialPartitionId(lpEntityInfo->muSpatialPartitionNodeID)];   // :647

        lEntityBoundingSphere.SetPosition(lPosition);

        if (!EntityInsideNodeBounds(lu16Index, lpNode))
        {
            RemoveEntityInternal(lu16Index);
            AddEntityInternal(lu16Index);
        }
        else
        {
            UpdateNodeYBounds(lpNode, lu16Index);
        }
    }

    // ===========================================================================
    // SetEntityRadius @ 0x828BC740 (DWARF CgsLooseOctree.cpp:1033; _compile/CgsSceneManagerUnity.cpp:14422)
    //
    // DWARF locals :1035 lpEntity, :1036 lpEntityInfo, :1037 lEntityBoundingSphere, :1038 luNodeIndex, :1040 lpNodes,
    // :1041 lpNode, :1052 lpNewNode, :1066 luParentIndex. The three header asserts run first (:370 / :384 / :392, ARTIST
    // 0x828BC780 / 0x828BC7AC / 0x828BC7D8); the node is addressed from the info record's id. A radius that leaves the node's
    // band (`radius > threshold`, or `radius <= threshold * 0.5`, 0x828BC860 / 0x828BC8CC) re-files the entity: a growth
    // climbs while `radius > threshold` (the root stops it, 0x828BCA24; the count of every node left is decremented and the
    // parent index is asserted by the streamed :1065 assert, 0x828BCA44), a shrink descends while the child band still fits
    // (CalcNextSubNode at the sphere's position, the entered node's count incremented, 0x828BCB64). The old node is
    // flagged on a growth and the new one on a shrink (0x828BCBE8), the entity moves when the node changed (RemoveNode /
    // AddTail inlined with their :1137 / :1109 asserts, the id from GetSpatialPartitionIdByNode with its :721 assert) and the
    // radius is stored last (0x828BCE40). Inside the band only the radius is stored and the branch flagged or the Y band
    // refreshed (0x828BC8E4..0x828BC968).
    // ===========================================================================
    void LooseOctree::SetEntityRadius(u16 lu16Index, f32 lfRadius)
    {
        SpatialPartitionEntityNode& lpEntity = GetEntity(lu16Index);                                             // :1035
        SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfo(lu16Index);                                     // :1036
        CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16Index);                        // :1037
        u16 luNodeIndex = GetNodeBySpatialPartitionId(lpEntityInfo->muSpatialPartitionNodeID);                   // :1038
        LooseOctreeNode* lpNodes = mpNodes;                                                                      // :1040
        LooseOctreeNode* lpNode = &lpNodes[luNodeIndex];                                                         // :1041

        if (lfRadius > lpNode->GetMaxRadiusThreshold() || lfRadius <= lpNode->GetMaxRadiusThreshold() * 0.5f)
        {
            LooseOctreeNode* lpNewNode = lpNode;                                                                 // :1052
            if (lfRadius > lEntityBoundingSphere.GetRadius())
            {
                while (lfRadius > lpNewNode->GetMaxRadiusThreshold())
                {
                    if (lpNewNode == mpRootNode)
                    {
                        break;
                    }
                    --lpNewNode->muSubTreeEntityCount;
                    CGS_ASSERT_STREAM_AT(lpNewNode->HasParent(), "Node has no parent\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 1065);   // :1065
                    u16 luParentIndex = lpNewNode->GetParentIndex();                                             // :1066
                    lpNewNode = &lpNodes[luParentIndex];
                }
                FlagBranchForUpdate(lpNode);
            }
            else
            {
                while (lfRadius <= lpNewNode->GetMaxRadiusThreshold() * 0.5f)
                {
                    if (!lpNewNode->HasChildren())
                    {
                        break;
                    }
                    lpNewNode = CalcNextSubNode(lEntityBoundingSphere.GetPosition(), lpNewNode);
                    ++lpNewNode->muSubTreeEntityCount;
                }
                FlagBranchForUpdate(lpNewNode);
            }

            if (lpNewNode != lpNode)
            {
                lpNode->mEntityList.RemoveNode(&lpEntity);
                lpNewNode->mEntityList.AddTail(&lpEntity);
                lpEntityInfo->muSpatialPartitionNodeID = GetSpatialPartitionIdByNode(lpNewNode);
            }
            lEntityBoundingSphere.SetRadius(lfRadius);
        }
        else
        {
            lEntityBoundingSphere.SetRadius(lfRadius);
            if (lfRadius > lpNode->GetMaxEntityRadius())
            {
                FlagBranchForUpdate(lpNode);
            }
            else
            {
                UpdateNodeYBounds(lpNode, lu16Index);
            }
        }
    }

    // ===========================================================================
    // Update @ 0x828D0180 (DWARF CgsLooseOctree.cpp:612) -- per-frame maintenance, only when the
    // root wants an update (`lwzx +0x446A0 ; lwz 0x50 ; clrlwi 31 ; beq` 0x828D0190..0x828D01AC):
    //   0x828D01B8  AdaptiveDepthUpdateRemoveNodesRecursive(0, 0)  merge back what emptied
    //   0x828D01C8  AdaptiveDepthUpdateAddNodesRecursive(0, 0)     split what filled up
    //   0x828D01D4  UpdateRecursive(0)                             re-derive the loose bounds
    // in that order, and nothing else. (The console has no null test on the root; neither
    // does this body since 2026-09-25 -- Construct always sets it.)
    // ===========================================================================
    void LooseOctree::Update()
    {
        if ((mpRootNode->muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
        {
            AdaptiveDepthUpdateRemoveNodesRecursive(0, 0);
            AdaptiveDepthUpdateAddNodesRecursive(0, 0);
            UpdateRecursive(0);
        }
    }

    // ===========================================================================
    // AdaptiveDepthUpdateRemoveNodesRecursive @ 0x828CA4F8 (63 insns; DWARF CgsLooseOctree.cpp:929)
    //
    // The MERGE pass. Nothing to do while every group out of the pool belongs to the static
    // tree (`lhzx +0x446B0 ; lwzx +0x44684 ; cmpw ; beq` 0x828CA52C / 0x828CA544) or at a leaf
    // (0x828CA54C). Above the deepest static level (depth + 1 < muDepth, `cmplw ; blt`
    // 0x828CA568) -- or wherever the sub-tree still holds more than the split threshold
    // (`cmplw ; bgt` 0x828CA580) -- descend into each FLAGGED child (+0x50 bit 0,
    // 0x828CA5BC) in child order. Otherwise the whole sub-tree merges back into this node
    // (0x828CA58C: MergeSubTreeRecursive(node index, node, depth + 1)).
    // ===========================================================================
    void LooseOctree::AdaptiveDepthUpdateRemoveNodesRecursive(u16 luNodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                       // :931

        if (static_cast<s32>(mFreeNodeGroupPool.GetNumUsed()) == miNumStaticNodes || !lpNode->HasChildren())
        {
            return;
        }

        if (luDepth + 1 < muDepth || lpNode->muSubTreeEntityCount > muAdaptiveNodeSplitThreshold)
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();              // :951
            LooseOctreeNode* lpChildren = &mpNodes[luFirstChildIndex];         // :952
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                    // :954
            {
                LooseOctreeNode* lpChildNode = &lpChildren[luI];               // :957
                if ((lpChildNode->muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    AdaptiveDepthUpdateRemoveNodesRecursive(static_cast<u16>(luFirstChildIndex + luI), luDepth + 1);
                }
            }
            return;
        }

        MergeSubTreeRecursive(luNodeIndex, lpNode, luDepth + 1);
    }

    // ===========================================================================
    // AdaptiveDepthUpdateAddNodesRecursive @ 0x828CA360 (101 insns; DWARF CgsLooseOctree.cpp:781)
    //
    // The SPLIT pass. Nothing to do once the pool is empty (`lhz +0x446B2 ; beq` 0x828CA3A8)
    // or at depth muAdaptiveMaxDepth - 1 and below (`cmplw ; bge` 0x828CA3C0). A node with
    // children descends into each child whose sub-tree holds MORE than the threshold (`cmplw
    // ; ble` 0x828CA404) and is flagged (0x828CA414), in child order. A leaf reached here is
    // split, behind three asserts (0x828CA460 / 0x828CA488 / 0x828CA4BC; :814 / :815 / :816).
    // ===========================================================================
    void LooseOctree::AdaptiveDepthUpdateAddNodesRecursive(u16 luNodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                       // :783

        if (mFreeNodeGroupPool.GetNumFree() == 0 || luDepth >= muAdaptiveMaxDepth - 1)
        {
            return;
        }

        if (lpNode->HasChildren())
        {
            LooseOctreeNode* lpChildNode;                                      // :793
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();              // :794
            LooseOctreeNode* lpChildren = &mpNodes[luFirstChildIndex];         // :795
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                    // :797
            {
                lpChildNode = &lpChildren[luI];
                if (lpChildNode->muSubTreeEntityCount > muAdaptiveNodeSplitThreshold &&
                    (lpChildNode->muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    AdaptiveDepthUpdateAddNodesRecursive(static_cast<u16>(luFirstChildIndex + luI), luDepth + 1);
                }
            }
            return;
        }

        CGS_ASSERT_AT(static_cast<u32>(lpNode->mEntityList.CountElements()) > muAdaptiveNodeSplitThreshold,
                   "(uint32_t)lpNode->mEntityList.CountElements() > muAdaptiveNodeSplitThreshold", CGS_ARTIST_LOOSE_OCTREE_FILE, 814);
        CGS_ASSERT_AT(mFreeNodeGroupPool.GetNumFree() > 0, "mFreeNodeGroupPool.GetNumFree() > 0", CGS_ARTIST_LOOSE_OCTREE_FILE, 815);
        CGS_ASSERT_AT(luDepth >= muDepth - 1, "luDepth >= muDepth-1", CGS_ARTIST_LOOSE_OCTREE_FILE, 816);

        SplitAndPropogateRecursive(luNodeIndex, luDepth);
    }

    // ===========================================================================
    // SplitAndPropogateRecursive @ 0x828BBBD0 (476 insns; DWARF CgsLooseOctree.cpp:836)
    //
    //   0x828BBC08..0x828BBCB8  IndexedPool::Pop inlined (the first free index, the last one
    //                           moved into its slot); "Failed to allocate child nodes\n" (:844)
    //                           on a null entry, whose child index is then read all the same
    //   0x828BBD34              the node's first child = the entry's
    //   0x828BBD98..0x828BBE28  the four children, in order: first child KU_INVALID_NODE
    //                           (0x828BBDD0), parent = this node (`divw` by 96, 0x828BBDE0),
    //                           centre = offset * (HalfBaseSize * 2.0) + the node's centre
    //                           (vmulfp128 flt_82001D9C 0x828BBD70, vmaddfp 0x828BBE04), then
    //                           PrepareRecursive(child, centre, the node's HalfBaseSize)
    //   0x828BBE2C..0x828BC2A8  push the node's chain down, head first, the next link read
    //                           BEFORE each move (0x828BBEE8): an entity whose radius fits the
    //                           child band -- `vcmpgefp.` MaxRadiusThreshold * 0.5
    //                           (flt_820F2708) >= radius (0x828BBFE0; a NaN radius stays) --
    //                           goes to the child CalcNextSubNode picks (0x828BBFFC): removed
    //                           from this node's list, appended to the child's, its owning node
    //                           rewritten (0x828BC240), the child's sub-tree count + 1
    //                           (0x828BC24C) and the child's branch flagged up to the root
    //                           (0x828BC254..0x828BC29C, FlagBranchForUpdate inlined)
    //   0x828BC2B8..0x828BC330  below muAdaptiveMaxDepth - 1 (`cmplw ; bge` 0x828BC2CC), each
    //                           child still over the threshold (`bgt` 0x828BC300) splits in
    //                           turn while the pool has a free group (0x828BC30C)
    // This node's own sub-tree count does not change: its entities only move down its sub-tree.
    // ===========================================================================
    void LooseOctree::SplitAndPropogateRecursive(u16 luNodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                                   // :838

        LooseOctreeNodeAllocation* lpAllocation = mFreeNodeGroupPool.Pop();                // :843
        CGS_ASSERT_STREAM_AT(lpAllocation != 0, "Failed to allocate child nodes\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 844);
        lpNode->SetFirstChildIndex(lpAllocation->muFirstChildIndex);

        u16 luFirstChildIndex = lpAllocation->muFirstChildIndex;                           // :848
        LooseOctreeNode* lpChildren = &mpNodes[luFirstChildIndex];                         // :849

        f32 lfNodeBaseSize = lpNode->GetHalfBaseSize() * 2.0f;                             // :851
        for (u16 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                                    // :852
        {
            LooseOctreeNode* lpChild = &lpChildren[luI];                                   // :856
            lpChild->SetFirstChildIndex(KU_INVALID_NODE);
            lpChild->SetParentIndex(static_cast<u16>(lpNode - mpNodes));                   // ARTIST 0x828BBDD8..0x828BBDE4: subf / divw by 0x60 / sth

            Vector3 lNodePosition = lpNode->GetPosition();                                 // :863
            Vector3 lChildNodeCentrePos = lNodePosition + KA_LOOSE_OCTREE_CHILD_OFFSETS[luI] * lfNodeBaseSize;   // :864
            PrepareRecursive(static_cast<u16>(lpNode->GetFirstChildIndex() + luI), lChildNodeCentrePos, lpNode->GetHalfBaseSize());   // 0x828BBDEC re-reads the index
        }

        f32 lfNodeMinRadius = lpNode->GetMaxRadiusThreshold() * 0.5f;                      // :869
        SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();            // :870
        while (lpListNode != 0)
        {
            SpatialPartitionEntityNode* lpNextListNode = lpNode->mEntityList.GetNext(lpListNode);   // :874
            SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfoFromEntity(*lpListNode);        // :875
            CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(CalcEntityIndex(*lpListNode));   // :876

            if (lEntityBoundingSphere.GetRadius() <= lfNodeMinRadius)
            {
                LooseOctreeNode* lpChild = CalcNextSubNode(lEntityBoundingSphere.GetPosition(), lpNode);   // :881

                lpNode->mEntityList.RemoveNode(lpListNode);
                lpChild->mEntityList.AddTail(lpListNode);
                lpEntityInfo->muSpatialPartitionNodeID = GetSpatialPartitionIdByNode(lpChild);
                ++lpChild->muSubTreeEntityCount;
                FlagBranchForUpdate(lpChild);
            }

            lpListNode = lpNextListNode;
        }

        if (luDepth < muAdaptiveMaxDepth - 1)
        {
            for (u16 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
            {
                LooseOctreeNode* lpChild = &lpChildren[luI];                               // :901
                if (lpChild->muSubTreeEntityCount > muAdaptiveNodeSplitThreshold &&
                    mFreeNodeGroupPool.GetNumFree() != 0)
                {
                    SplitAndPropogateRecursive(static_cast<u16>(luFirstChildIndex + luI), luDepth + 1);
                }
            }
        }
    }

    // ===========================================================================
    // MergeSubTreeRecursive @ 0x828BC340 (255 insns; DWARF CgsLooseOctree.cpp:971)
    //
    //   0x828BC37C..0x828BC6CC  unless this node IS the target: its chain, head first (the next
    //                           link read before each move, 0x828BC41C), moves onto the TARGET's
    //                           tail -- the owning node rewritten first (0x828BC4B8; "lpNode"
    //                           h:721 when the target is null), then removed from this list and
    //                           appended to the target's
    //   0x828BC6D0..0x828BC730  with children: merge each child's sub-tree into the same target
    //                           (depth + 1), then hand this node's group back to the pool --
    //                           sub_828AE988 == IndexedPool::PushIndex((first child - 1) / 4),
    //                           `srawi 2 ; addze` a signed divide -- and make this node a leaf
    // The target's sub-tree count does not change: the entities never leave its sub-tree.
    // ===========================================================================
    void LooseOctree::MergeSubTreeRecursive(u16 luNodeIndex, LooseOctreeNode* lpMergeRoot, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                                   // :973

        if (lpNode != lpMergeRoot)
        {
            SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();        // :980
            while (lpListNode != 0)
            {
                SpatialPartitionEntityNode* lpNextNode = lpNode->mEntityList.GetNext(lpListNode);   // :983
                SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfoFromEntity(*lpListNode);    // :984

                // The "lpNode" assert of header line :721 (inline here before) is GetSpatialPartitionIdByNode's own now.
                lpEntityInfo->muSpatialPartitionNodeID = GetSpatialPartitionIdByNode(lpMergeRoot);
                lpNode->mEntityList.RemoveNode(lpListNode);
                lpMergeRoot->mEntityList.AddTail(lpListNode);

                lpListNode = lpNextNode;
            }
        }

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();                          // :997
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                                // :1000
            {
                MergeSubTreeRecursive(static_cast<u16>(luFirstChildIndex + luI), lpMergeRoot, luDepth + 1);
            }
            mFreeNodeGroupPool.PushIndex(static_cast<u16>((static_cast<s32>(lpNode->GetFirstChildIndex()) - 1) / static_cast<s32>(KU_NUM_SUBNODES)));
            lpNode->SetFirstChildIndex(KU_INVALID_NODE);
        }
    }

    // ===========================================================================
    // AddJobFrustumTest @ 0x828AA958
    //
    // Stage one query into job luJobIndex's data block: the 128-byte swizzled frustum
    // into maFrustums[q], the 64-byte view-projection into maViewProjections[q], the
    // entity-type mask into max32EntityTypeMasks[q]; bump muNumQueries and raise the
    // job's REQUESTED flag.
    // ===========================================================================
    void LooseOctree::AddJobFrustumTest(u32 lx32EntityTypeMask,
                                        const CgsGeometric::Frustum* lpFrustum,
                                        const Matrix44* lpViewProjection,
                                        u32 luJobIndex)
    {
        CGS_ASSERT_AT(luJobIndex < KU_NUM_FRUSTUM_TEST_JOBS,
                      "luJobIndex < KU_NUM_FRUSTUM_TEST_JOBS", CGS_ARTIST_LOOSE_OCTREE_FILE, 3067);
        const u32 luQueryIndex = maFrustumTestJobData[luJobIndex].mQueryInfo.muNumQueries;
        // The query dispatcher fits every worker's payload slots. ARTIST's
        // diagnostic compares against the staging result buffer's run limit.
        CGS_ASSERT_AT(luQueryIndex < KU_JOB_BUFFER_MAX_NUM_QUERIES,
                      "luQueryIndex < KU_JOB_BUFFER_MAX_NUM_QUERIES", CGS_ARTIST_LOOSE_OCTREE_FILE, 3069);

        FrustumJobQueryInfo& lrQueryInfo = maFrustumTestJobData[luJobIndex].mQueryInfo;
        lrQueryInfo.maViewProjection[luQueryIndex] = *lpViewProjection;
        lrQueryInfo.max32EntityTypeFlags[luQueryIndex] = lx32EntityTypeMask;
        lrQueryInfo.maFrustum[luQueryIndex] = *lpFrustum;
        ++lrQueryInfo.muNumQueries;
        mabFrustumJobRequested[luJobIndex] = true;
    }

    // 0x828B23E0: submit each requested job with its persistent data and result buffer.
    void LooseOctree::StartFrustumTestJobs()
    {
        // DWARF CgsLooseOctree.cpp:3083: one local, luI; its call list names EA::Jobs::Job::SetCode / SetName.
        for (u32 luI = 0; luI < KU_NUM_FRUSTUM_TEST_JOBS; ++luI)
        {
            if (!mabFrustumJobRequested[luI])
                continue;

            maJobResultBuffers[luI].Clear();

            maFrustumTestJobData[luI].mpRootNode = mpRootNode;
            maFrustumTestJobData[luI].mpRootNodeInfo = mpNodesEntityInfo;
            maFrustumTestJobData[luI].mpEntityArray = GetBaseNode();
            maFrustumTestJobData[luI].mpEntityBoundingSphereArray = &maEntityBoundingSpheres[0];
            maFrustumTestJobData[luI].muNumNodes = static_cast<u32>(mFreeNodeGroupPool.GetPoolSize()) << 2;
            maFrustumTestJobData[luI].mpResultBuffer = &maJobResultBuffers[luI];
            maFrustumTestJobData[luI].muMaxNumResults = KU_JOB_RESULT_BUFFER_SIZE;
            maFrustumTestJobData[luI].muNumEntities = KI_MAX_NUM_ENTITIES;
            maFrustumTestJobData[luI].miDebugMode = giFrustumJobDebugMode;

            maFrustumTestJobs[luI].Clear();
            maFrustumTestJobs[luI].SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
                          reinterpret_cast<const void*>(&FrustumTestEntry), 0);
            maFrustumTestJobs[luI].SetData(&maFrustumTestJobData[luI], sizeof(maFrustumTestJobData[luI]));
            maFrustumTestJobs[luI].SetName("FrustumTestJob");
            mabFrustumJobRequested[luI] = false;
            mabFrustumJobActive[luI] = true;
            CgsSystem::JobManager()->AddJobs(&maFrustumTestJobs[luI], 1);
        }
    }

    // ===========================================================================
    // WaitForFrustumTestJobResults @ 0x828B2558
    //
    // Block on each ACTIVE job, then drain every per-query result run out of that job's
    // buffer into the shared output CoarseQueryResultBuffer -- one query == one batch,
    // in query order. Clears the active flag and the job's query count afterwards.
    // ===========================================================================
    void LooseOctree::WaitForFrustumTestJobResults(CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        // DWARF locals (CgsSceneManagerUnity): luI cpp:3123, lQueryInfo cpp:3130, luJ cpp:3131;
        // no buffer or job-data reference.
        for (u32 luI = 0; luI < KU_NUM_FRUSTUM_TEST_JOBS; ++luI)
        {
            if (mabFrustumJobActive[luI])
            {
                maFrustumTestJobs[luI].WaitOn();
                FrustumJobQueryInfo& lQueryInfo = maFrustumTestJobData[luI].mQueryInfo;

                for (u32 luJ = 0; luJ < lQueryInfo.muNumQueries; ++luJ)
                {
                    lpResultBufferOut->BeginResultsBatch();
                    lpResultBufferOut->PushResults(
                        maJobResultBuffers[luI].mpu16Buffer + maJobResultBuffers[luI].maQueryOffsets[luJ],
                        maJobResultBuffers[luI].maQueryNumResults[luJ]);

                    CGS_ASSERT_AT(lpResultBufferOut->GetNumResultsAttempted() ==
                                  lpResultBufferOut->GetNumResultsWritten(),
                                  "lpResultBufferOut->GetNumResultsAttempted() == lpResultBufferOut->GetNumResultsWritten()",
                                  CGS_ARTIST_LOOSE_OCTREE_FILE, 3137 /* ARTIST 0x828B26B0 */);

                    lpResultBufferOut->EndResultsBatch();
                }

                mabFrustumJobActive[luI]                          = false;
                lQueryInfo.muNumQueries = 0;
            }
        }
    }

    // ===========================================================================
    // FrustumTest @ 0x828D0270 (DWARF CgsLooseOctree.cpp:1373, local lParams) -- the synchronous coarse frustum query.
    //
    // ARTIST copies the 128-byte frustum (ld / std x16, 0x828D0294..0x828D02A4) into the walk's parameter block, stores the
    // flags (0x828D02B4), the result buffer (0x828D02AC) and a zeroed debug counter (0x828D02BC), walks from root node zero
    // and returns whether the caller's batch recorded any attempted results (GetNumResultsAttempted inlined with its :348
    // assert).
    // ===========================================================================
    bool LooseOctree::FrustumTest(u32 lx32EntityTypeFlags,
                                  const CgsGeometric::Frustum& lFrustum,
                                  CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::FrustumTestRecursiveFuncParams lParams(lFrustum, lx32EntityTypeFlags, lpResultBufferOut);   // :1373

        FrustumTestRecursive(0, &lParams);

        // Read back through the block, as SphereTest does (ARTIST reloads the buffer from lParams, 0x828D02CC, the block's
        // address having escaped into the walk).
        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
        {
            return true;
        }
        return false;
    }

    // ===========================================================================
    // FrustumTestRecursive @ 0x828CA9D0 (DWARF CgsLooseOctree.cpp:1841; locals lpNode :1843, lpResultBufferOut :1844,
    // leResult :1848, lpListNode :1865, lpEntity :1868, lu16EntityIndex :1871, lEntityBoundingSphere :1872,
    // luFirstChildIndex :1884, lpChildren :1886, luI :1890).
    //
    //   ++muDebugInfo (0x828CAA10)
    //   unless the node is a tiny leaf (sub-tree count < 4 and no children): classify the node against the frustum
    //     (0x828CAA3C); fully inside -> TrivialAcceptRecursive and done (0x828CAA58), anything but partial -> done
    //   test this node's own entities against the frustum (IsSphereInFrustum 0x828CAB20) and push the accepted ones
    //   the four children whose sub-tree type mask meets the query recurse (0x828CABA8)
    // ===========================================================================
    void LooseOctree::FrustumTestRecursive(u16 luNodeIndex, SpatialPartition::FrustumTestRecursiveFuncParams* lpParams)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                                         // :1843
        CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;         // :1844
        ++lpParams->muDebugInfo;

        if (lpNode->muSubTreeEntityCount >= 4 || lpNode->HasChildren())
        {
            IntersectionResult leResult = NodeInsideFrustum(lpNode, &lpParams->mFrustum);        // :1848
            if (leResult == E_INTERSECTIONRESULT_INSIDE)
            {
                TrivialAcceptRecursive(luNodeIndex, lpParams->mx32EntityTypeFlags, lpResultBufferOut);
                return;
            }
            if (leResult != E_INTERSECTIONRESULT_PARTIAL)
            {
                return;
            }
        }

        for (SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();             // :1865
             lpListNode != 0;
             lpListNode = lpNode->mEntityList.GetNext(lpListNode))
        {
            SpatialPartitionEntity* lpEntity = lpListNode->GetData();                            // :1868
            if ((lpEntity->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);                              // :1871
                const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);   // :1872
                if (lpParams->mFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                {
                    lpResultBufferOut->PushResult(lu16EntityIndex);
                }
            }
        }

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();                                // :1884
            LooseOctreeNodeEntityInfo* lpChildren = &mpNodesEntityInfo[luFirstChildIndex];       // :1886
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                                      // :1890
            {
                if ((lpParams->mx32EntityTypeFlags & lpChildren[luI].mxSubTreeEntityFlags) != 0)
                {
                    FrustumTestRecursive(static_cast<u16>(luFirstChildIndex + luI), lpParams);
                }
            }
        }
    }

    // ===========================================================================
    // FrustumTestVp @ 0x828CA7F8 -- the synchronous view-projection frustum query
    // (the non-job entry point; same traversal, results straight into the caller's
    // CoarseQueryResultBuffer).
    // ===========================================================================
    bool LooseOctree::FrustumTestVp(u32 lx32EntityTypeFlags,
                                    const CgsGeometric::Frustum& lFrustum,
                                    const Matrix44& lViewProjection,
                                    CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::FrustumTestVpRecursiveFuncParams lParams(lFrustum, lx32EntityTypeFlags, lViewProjection, lpResultBufferOut);
        CgsDev::PerfMonCpu::StartMonitor(_miFrustumTestPerfMon);
        FrustumTestVpRecursive(0, &lParams);
        CgsDev::PerfMonCpu::StopMonitor(_miFrustumTestPerfMon);
        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
            return true;
        return false;
    }

    // ===========================================================================
    // FrustumTestVp4 @ 0x828CABC8 (DWARF CgsLooseOctree.cpp:2553) -- FrustumTestVp with the tree walked four sibling
    // nodes at a time: the root's own entities are tested here, then its four children (the group that starts at node 1).
    // ===========================================================================
    bool LooseOctree::FrustumTestVp4(u32 lx32EntityTypeFlags,
                                     const CgsGeometric::Frustum& lFrustum,
                                     const Matrix44& lViewProjection,
                                     CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::FrustumTestVpRecursiveFuncParams lParams(lFrustum, lx32EntityTypeFlags, lViewProjection, lpResultBufferOut);

        {
            SpatialPartitionEntityNode* lpListNode = mpRootNode->mEntityList.GetHead();
            const CgsGeometric::Frustum& lFrustum = lParams.mFrustum;
            for (; lpListNode != NULL; lpListNode = mpRootNode->mEntityList.GetNext(lpListNode))
            {
                SpatialPartitionEntity* lpEntity = lpListNode->GetData();
                if ((lpEntity->mxTypeFlags & lParams.mx32EntityTypeFlags) != 0)
                {
                    u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                    const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);
                    if (lFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                        lpResultBufferOut->PushResult(lu16EntityIndex);
                }
            }
        }

        CGS_ASSERT_AT(mpRootNode->HasChildren(), "mpRootNode->HasChildren()", CGS_ARTIST_LOOSE_OCTREE_FILE, 2580);
        FrustumTestVpRecursive4(1, &lParams);

        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
            return true;
        return false;
    }

    // ===========================================================================
    // FrustumTestEntities @ 0x828B1CA0 (DWARF CgsLooseOctree.cpp:2523) -- the NARROWING frustum query.
    //
    // Handed an explicit run of entity indices (an earlier query's published results) rather than a tree root, it
    // re-runs only the per-entity accept test on them: no node classification, no traversal, no recursion. Every
    // survivor was already in the run it was given, so the answer is always a subset of that run.
    // DWARF locals: lCgsFrustum :2526 (the 128-byte copy of the query frustum, ARTIST 0x828B1CC4..0x828B1CE0), luI :2529,
    // lpEntity :2531, lu16EntityIndex :2534, lEntityBoundingSphere :2535. The index is read from the run twice
    // (0x828B1D48 for GetEntity, 0x828B1D84 for the entity index): the asserts between them are calls.
    // ===========================================================================
    void LooseOctree::FrustumTestEntities(const CgsGeometric::Frustum& lFrustum,
                                          u32 lx32EntityTypeFlags,
                                          u16* lpEntitiesIn, u32 luNumEntitiesIn,
                                          CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        CgsGeometric::Frustum lCgsFrustum = lFrustum;                                      // :2526

        for (u32 luI = 0; luI < luNumEntitiesIn; ++luI)                                    // :2529
        {
            const SpatialPartitionEntity* lpEntity = GetEntity(lpEntitiesIn[luI]).GetData();   // :2531
            if ((lpEntity->mxTypeFlags & lx32EntityTypeFlags) != 0)
            {
                u16 lu16EntityIndex = lpEntitiesIn[luI];                                   // :2534
                const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);   // :2535
                if (lCgsFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                {
                    lpResultBufferOut->PushResult(lu16EntityIndex);
                }
            }
        }
    }

    // ===========================================================================
    // ARTIST 0x828BDC38. Classify the node in clip space before checking its
    // own entity spheres against the supplied six-plane frustum.
    // ===========================================================================
    void LooseOctree::FrustumTestVpRecursive(u16 luNodeIndex, SpatialPartition::FrustumTestVpRecursiveFuncParams* lpParams)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];
        CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;
        ++lpParams->muDebugInfo;

        if (lpNode->muSubTreeEntityCount >= 4 || lpNode->HasChildren())
        {
            const IntersectionResult leResult = NodeInsideFrustumVp(lpNode, lpParams->mViewProjection);
            if (leResult == E_INTERSECTIONRESULT_INSIDE)
            {
                TrivialAcceptRecursive(luNodeIndex, lpParams->mx32EntityTypeFlags, lpResultBufferOut);
                return;
            }
            if (leResult != E_INTERSECTIONRESULT_PARTIAL)
                return;
        }

        if ((lpNode->mxNodeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
        {
            SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();
            const CgsGeometric::Frustum& lFrustum = lpParams->mFrustum;
            for (; lpListNode != NULL; lpListNode = lpNode->mEntityList.GetNext(lpListNode))
            {
                SpatialPartitionEntity* lpEntity = lpListNode->GetData();
                if ((lpEntity->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
                {
                    u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                    const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);
                    if (lFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                        lpResultBufferOut->PushResult(lu16EntityIndex);
                }
            }
        }

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();
            LooseOctreeNodeEntityInfo* lpChildren = &mpNodesEntityInfo[luFirstChildIndex];
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
            {
                if ((lpParams->mx32EntityTypeFlags & lpChildren[luI].mxSubTreeEntityFlags) != 0)
                    FrustumTestVpRecursive(static_cast<u16>(luFirstChildIndex + luI), lpParams);
            }
        }
    }

    // ARTIST 0x828B19E8, the classifier called at 0x828BDCA4. The offsets are
    // the support radii of the node box for the negative and positive clip planes.
    IntersectionResult LooseOctree::NodeInsideFrustumVp(LooseOctreeNode* lpNode, const Matrix44& lViewProjection) const
    {
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVector4_One;
        using rw::math::vpu::GetVector4_Zero;
        using rw::math::vpu::Mask4;

        const VecFloat lDimsX = lpNode->GetHalfDimensions().GetX();
        const VecFloat lDimsY = lpNode->GetHalfDimensions().GetY();
        const VecFloat lDimsZ = lpNode->GetHalfDimensions().GetZ();
        const Vector4 I = lViewProjection.GetRow(0) * lDimsX;
        const Vector4 J = lViewProjection.GetRow(1) * lDimsY;
        const Vector4 K = lViewProjection.GetRow(2) * lDimsZ;
        const Vector4 T = Vector4(lpNode->GetPosition(), GetVecFloat_One()) * lViewProjection;
        const VecFloat IW = I.GetW();
        const VecFloat JW = J.GetW();
        const VecFloat KW = K.GetW();
        const VecFloat TW = T.GetW();

        const Vector4 lOffsetForMinimum = Abs(I - IW) + Abs(J - JW) + Abs(K - KW);
        const Vector4 lOffsetForMaximum = Abs(I + IW) + Abs(J + JW) + Abs(K + KW);
        Mask4 lvIsAllOutsidePositive = CompGreaterThan(T - TW, lOffsetForMinimum);
        Mask4 lvIsAllOutsideNegative = CompLessThan(T + TW, -lOffsetForMaximum);
        Mask4 lvIsAllOutsideAny = Or(lvIsAllOutsidePositive, lvIsAllOutsideNegative);
        Mask4 lvIsAnyOutsidePositive = CompGreaterThan(T - TW, -lOffsetForMinimum);
        Mask4 lvIsAnyOutsideNegative = CompLessThan(T + TW, lOffsetForMaximum);
        Mask4 lvIsAnyOutsideAny = Or(lvIsAnyOutsidePositive, lvIsAnyOutsideNegative);

        Vector4 lvAllOutsideResult = Select(lvIsAllOutsideAny, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult = Select(lvIsAnyOutsideAny, GetVector4_One(), GetVector4_Zero());
        bool lbAllOutside = lvAllOutsideResult == GetVector4_Zero();
        bool lbAnyOutside = lvAnyOutsideResult == GetVector4_Zero();
        if (!lbAllOutside)
            return E_INTERSECTIONRESULT_OUTSIDE;
        return lbAnyOutside ? E_INTERSECTIONRESULT_INSIDE : E_INTERSECTIONRESULT_PARTIAL;
    }

    // NodeInsideFrustumVp4 @ 0x828B1E58 (DWARF CgsLooseOctree.cpp:2737): NodeInsideFrustumVp for four nodes, one
    // IntersectionResult in every four bits of the answer, the first node lowest (0x828B23C0..0x828B23D4).
    LooseOctree::IntersectionResult4 LooseOctree::NodeInsideFrustumVp4(LooseOctreeNode** lppSiblings, const Matrix44& lViewProjection) const
    {
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVector4_One;
        using rw::math::vpu::GetVector4_Zero;
        using rw::math::vpu::Mask4;

        Vector3 laSiblingHalfDimensions[KU_NUM_SUBNODES] =
        {
            lppSiblings[0]->GetHalfDimensions(), lppSiblings[1]->GetHalfDimensions(),
            lppSiblings[2]->GetHalfDimensions(), lppSiblings[3]->GetHalfDimensions()
        };
        Vector4 laSiblingPositions[KU_NUM_SUBNODES] =
        {
            Vector4(lppSiblings[0]->GetPosition(), GetVecFloat_One()), Vector4(lppSiblings[1]->GetPosition(), GetVecFloat_One()),
            Vector4(lppSiblings[2]->GetPosition(), GetVecFloat_One()), Vector4(lppSiblings[3]->GetPosition(), GetVecFloat_One())
        };

        const VecFloat lDimsX0 = laSiblingHalfDimensions[0].GetX();
        const VecFloat lDimsY0 = laSiblingHalfDimensions[0].GetY();
        const VecFloat lDimsZ0 = laSiblingHalfDimensions[0].GetZ();
        const VecFloat lDimsX1 = laSiblingHalfDimensions[1].GetX();
        const VecFloat lDimsY1 = laSiblingHalfDimensions[1].GetY();
        const VecFloat lDimsZ1 = laSiblingHalfDimensions[1].GetZ();
        const VecFloat lDimsX2 = laSiblingHalfDimensions[2].GetX();
        const VecFloat lDimsY2 = laSiblingHalfDimensions[2].GetY();
        const VecFloat lDimsZ2 = laSiblingHalfDimensions[2].GetZ();
        const VecFloat lDimsX3 = laSiblingHalfDimensions[3].GetX();
        const VecFloat lDimsY3 = laSiblingHalfDimensions[3].GetY();
        const VecFloat lDimsZ3 = laSiblingHalfDimensions[3].GetZ();

        const Vector4 T0 = laSiblingPositions[0] * lViewProjection;
        const Vector4 T1 = laSiblingPositions[1] * lViewProjection;
        const Vector4 T2 = laSiblingPositions[2] * lViewProjection;
        const Vector4 T3 = laSiblingPositions[3] * lViewProjection;

        const Vector4 I0 = lViewProjection.GetRow(0) * lDimsX0;
        const Vector4 J0 = lViewProjection.GetRow(1) * lDimsY0;
        const Vector4 K0 = lViewProjection.GetRow(2) * lDimsZ0;
        const Vector4 I1 = lViewProjection.GetRow(0) * lDimsX1;
        const Vector4 J1 = lViewProjection.GetRow(1) * lDimsY1;
        const Vector4 K1 = lViewProjection.GetRow(2) * lDimsZ1;
        const Vector4 I2 = lViewProjection.GetRow(0) * lDimsX2;
        const Vector4 J2 = lViewProjection.GetRow(1) * lDimsY2;
        const Vector4 K2 = lViewProjection.GetRow(2) * lDimsZ2;
        const Vector4 I3 = lViewProjection.GetRow(0) * lDimsX3;
        const Vector4 J3 = lViewProjection.GetRow(1) * lDimsY3;
        const Vector4 K3 = lViewProjection.GetRow(2) * lDimsZ3;

        const VecFloat IW0 = I0.GetW();
        const VecFloat JW0 = J0.GetW();
        const VecFloat KW0 = K0.GetW();
        const VecFloat TW0 = T0.GetW();
        const VecFloat IW1 = I1.GetW();
        const VecFloat JW1 = J1.GetW();
        const VecFloat KW1 = K1.GetW();
        const VecFloat TW1 = T1.GetW();
        const VecFloat IW2 = I2.GetW();
        const VecFloat JW2 = J2.GetW();
        const VecFloat KW2 = K2.GetW();
        const VecFloat TW2 = T2.GetW();
        const VecFloat IW3 = I3.GetW();
        const VecFloat JW3 = J3.GetW();
        const VecFloat KW3 = K3.GetW();
        const VecFloat TW3 = T3.GetW();

        const Vector4 lOffsetForMinimum0 = Abs(I0 - IW0) + Abs(J0 - JW0) + Abs(K0 - KW0);
        const Vector4 lOffsetForMinimum1 = Abs(I1 - IW1) + Abs(J1 - JW1) + Abs(K1 - KW1);
        const Vector4 lOffsetForMinimum2 = Abs(I2 - IW2) + Abs(J2 - JW2) + Abs(K2 - KW2);
        const Vector4 lOffsetForMinimum3 = Abs(I3 - IW3) + Abs(J3 - JW3) + Abs(K3 - KW3);

        const Vector4 lOffsetForMaximum0 = Abs(I0 + IW0) + Abs(J0 + JW0) + Abs(K0 + KW0);
        const Vector4 lOffsetForMaximum1 = Abs(I1 + IW1) + Abs(J1 + JW1) + Abs(K1 + KW1);
        const Vector4 lOffsetForMaximum2 = Abs(I2 + IW2) + Abs(J2 + JW2) + Abs(K2 + KW2);
        const Vector4 lOffsetForMaximum3 = Abs(I3 + IW3) + Abs(J3 + JW3) + Abs(K3 + KW3);

        Mask4 lvIsAllOutsidePositive0 = CompGreaterThan(T0 - TW0, lOffsetForMinimum0);
        Mask4 lvIsAllOutsidePositive1 = CompGreaterThan(T1 - TW1, lOffsetForMinimum1);
        Mask4 lvIsAllOutsidePositive2 = CompGreaterThan(T2 - TW2, lOffsetForMinimum2);
        Mask4 lvIsAllOutsidePositive3 = CompGreaterThan(T3 - TW3, lOffsetForMinimum3);

        Mask4 lvIsAllOutsideNegative0 = CompLessThan(T0 + TW0, -lOffsetForMaximum0);
        Mask4 lvIsAllOutsideNegative1 = CompLessThan(T1 + TW1, -lOffsetForMaximum1);
        Mask4 lvIsAllOutsideNegative2 = CompLessThan(T2 + TW2, -lOffsetForMaximum2);
        Mask4 lvIsAllOutsideNegative3 = CompLessThan(T3 + TW3, -lOffsetForMaximum3);

        Mask4 lvIsAllOutsideAny0 = Or(lvIsAllOutsidePositive0, lvIsAllOutsideNegative0);
        Mask4 lvIsAllOutsideAny1 = Or(lvIsAllOutsidePositive1, lvIsAllOutsideNegative1);
        Mask4 lvIsAllOutsideAny2 = Or(lvIsAllOutsidePositive2, lvIsAllOutsideNegative2);
        Mask4 lvIsAllOutsideAny3 = Or(lvIsAllOutsidePositive3, lvIsAllOutsideNegative3);

        Mask4 lvIsAnyOutsidePositive0 = CompGreaterThan(T0 - TW0, -lOffsetForMinimum0);
        Mask4 lvIsAnyOutsidePositive1 = CompGreaterThan(T1 - TW1, -lOffsetForMinimum1);
        Mask4 lvIsAnyOutsidePositive2 = CompGreaterThan(T2 - TW2, -lOffsetForMinimum2);
        Mask4 lvIsAnyOutsidePositive3 = CompGreaterThan(T3 - TW3, -lOffsetForMinimum3);

        Mask4 lvIsAnyOutsideNegative0 = CompLessThan(T0 + TW0, lOffsetForMaximum0);
        Mask4 lvIsAnyOutsideNegative1 = CompLessThan(T1 + TW1, lOffsetForMaximum1);
        Mask4 lvIsAnyOutsideNegative2 = CompLessThan(T2 + TW2, lOffsetForMaximum2);
        Mask4 lvIsAnyOutsideNegative3 = CompLessThan(T3 + TW3, lOffsetForMaximum3);

        Mask4 lvIsAnyOutsideAny0 = Or(lvIsAnyOutsidePositive0, lvIsAnyOutsideNegative0);
        Mask4 lvIsAnyOutsideAny1 = Or(lvIsAnyOutsidePositive1, lvIsAnyOutsideNegative1);
        Mask4 lvIsAnyOutsideAny2 = Or(lvIsAnyOutsidePositive2, lvIsAnyOutsideNegative2);
        Mask4 lvIsAnyOutsideAny3 = Or(lvIsAnyOutsidePositive3, lvIsAnyOutsideNegative3);

        Vector4 lvAllOutsideResult0 = Select(lvIsAllOutsideAny0, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult0 = Select(lvIsAnyOutsideAny0, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAllOutsideResult1 = Select(lvIsAllOutsideAny1, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult1 = Select(lvIsAnyOutsideAny1, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAllOutsideResult2 = Select(lvIsAllOutsideAny2, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult2 = Select(lvIsAnyOutsideAny2, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAllOutsideResult3 = Select(lvIsAllOutsideAny3, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult3 = Select(lvIsAnyOutsideAny3, GetVector4_One(), GetVector4_Zero());

        bool lbAllOutside0 = lvAllOutsideResult0 != GetVector4_Zero();
        bool lbAnyOutside0 = lvAnyOutsideResult0 != GetVector4_Zero();
        bool lbAllOutside1 = lvAllOutsideResult1 != GetVector4_Zero();
        bool lbAnyOutside1 = lvAnyOutsideResult1 != GetVector4_Zero();
        bool lbAllOutside2 = lvAllOutsideResult2 != GetVector4_Zero();
        bool lbAnyOutside2 = lvAnyOutsideResult2 != GetVector4_Zero();
        bool lbAllOutside3 = lvAllOutsideResult3 != GetVector4_Zero();
        bool lbAnyOutside3 = lvAnyOutsideResult3 != GetVector4_Zero();

        u32 luResult0 = E_INTERSECTIONRESULT_INSIDE;
        u32 luResult1 = E_INTERSECTIONRESULT_INSIDE;
        u32 luResult2 = E_INTERSECTIONRESULT_INSIDE;
        u32 luResult3 = E_INTERSECTIONRESULT_INSIDE;

        if (lbAllOutside0)
            luResult0 = E_INTERSECTIONRESULT_OUTSIDE;
        else if (lbAnyOutside0)
            luResult0 = E_INTERSECTIONRESULT_PARTIAL;

        if (lbAllOutside1)
            luResult1 = E_INTERSECTIONRESULT_OUTSIDE;
        else if (lbAnyOutside1)
            luResult1 = E_INTERSECTIONRESULT_PARTIAL;

        if (lbAllOutside2)
            luResult2 = E_INTERSECTIONRESULT_OUTSIDE;
        else if (lbAnyOutside2)
            luResult2 = E_INTERSECTIONRESULT_PARTIAL;

        if (lbAllOutside3)
            luResult3 = E_INTERSECTIONRESULT_OUTSIDE;
        else if (lbAnyOutside3)
            luResult3 = E_INTERSECTIONRESULT_PARTIAL;

        return (((((luResult3 << 4) | luResult2) << 4) | luResult1) << 4) | luResult0;
    }

    // ===========================================================================
    // FrustumTestVpRecursive4 @ 0x828BE100 -- (DWARF CgsLooseOctree.cpp:2597) four sibling nodes, luBaseSiblingIndex the first. When all four sub-trees hold a
    // queried type they are classified together, else each one that does goes through the single-node classifier.
    // ===========================================================================
    void LooseOctree::FrustumTestVpRecursive4(u16 luBaseSiblingIndex, SpatialPartition::FrustumTestVpRecursiveFuncParams* lpParams)
    {
        // One statement an element (PS3 :2598..:2601, :2605..:2608).
        LooseOctreeNodeEntityInfo* lpNodeEntityInfo[KU_NUM_SUBNODES];
        lpNodeEntityInfo[0] = &mpNodesEntityInfo[luBaseSiblingIndex];
        lpNodeEntityInfo[1] = &mpNodesEntityInfo[luBaseSiblingIndex + 1];
        lpNodeEntityInfo[2] = &mpNodesEntityInfo[luBaseSiblingIndex + 2];
        lpNodeEntityInfo[3] = &mpNodesEntityInfo[luBaseSiblingIndex + 3];
        LooseOctreeNode* lppSiblings[KU_NUM_SUBNODES];
        lppSiblings[0] = &mpNodes[luBaseSiblingIndex];
        lppSiblings[1] = &mpNodes[luBaseSiblingIndex + 1];
        lppSiblings[2] = &mpNodes[luBaseSiblingIndex + 2];
        lppSiblings[3] = &mpNodes[luBaseSiblingIndex + 3];

        u32 lxIntersectionChildEntityFlags =
            mpNodesEntityInfo[0].mxSubTreeEntityFlags & mpNodesEntityInfo[1].mxSubTreeEntityFlags &
            mpNodesEntityInfo[2].mxSubTreeEntityFlags & mpNodesEntityInfo[3].mxSubTreeEntityFlags;
        if ((lxIntersectionChildEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
        {
            IntersectionResult4 leResults = NodeInsideFrustumVp4(lppSiblings, lpParams->mViewProjection);
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
            {
                LooseOctreeNode* lpNode = lppSiblings[luI];
                if ((lpNodeEntityInfo[luI]->mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
                {
                    u32 leResult = (leResults >> (luI << 2)) & 0xF;
                    CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;
                    if (leResult == E_INTERSECTIONRESULT_INSIDE)
                    {
                        TrivialAcceptRecursive(static_cast<u16>(luBaseSiblingIndex + luI), lpParams->mx32EntityTypeFlags, lpResultBufferOut);
                    }
                    else if (leResult == E_INTERSECTIONRESULT_PARTIAL)
                    {
                        SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();
                        const CgsGeometric::Frustum& lFrustum = lpParams->mFrustum;
                        for (; lpListNode != NULL; lpListNode = lpNode->mEntityList.GetNext(lpListNode))
                        {
                            SpatialPartitionEntity* lpEntity = lpListNode->GetData();
                            if ((lpEntity->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
                            {
                                u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                                const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);
                                if (lFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                                    lpResultBufferOut->PushResult(lu16EntityIndex);
                            }
                        }

                        if (lpNode->HasChildren())
                            FrustumTestVpRecursive4(lpNode->GetFirstChildIndex(), lpParams);
                    }
                }
            }
        }
        else
        {
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
            {
                LooseOctreeNode* lpNode = lppSiblings[luI];
                CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;
                if ((lpNodeEntityInfo[luI]->mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
                {
                    IntersectionResult leResult = E_INTERSECTIONRESULT_PARTIAL;
                    if (lpNode->muSubTreeEntityCount >= 4 || lpNode->HasChildren())
                        leResult = NodeInsideFrustumVp(lpNode, lpParams->mViewProjection);

                    if (leResult == E_INTERSECTIONRESULT_INSIDE)
                    {
                        TrivialAcceptRecursive(static_cast<u16>(luBaseSiblingIndex + luI), lpParams->mx32EntityTypeFlags, lpResultBufferOut);
                    }
                    else if (leResult == E_INTERSECTIONRESULT_PARTIAL)
                    {
                        SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();
                        const CgsGeometric::Frustum& lFrustum = lpParams->mFrustum;
                        for (; lpListNode != NULL; lpListNode = lpNode->mEntityList.GetNext(lpListNode))
                        {
                            SpatialPartitionEntity* lpEntity = lpListNode->GetData();
                            if ((lpEntity->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
                            {
                                u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                                const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);
                                if (lFrustum.IsSphereInFrustum(lEntityBoundingSphere))
                                    lpResultBufferOut->PushResult(lu16EntityIndex);
                            }
                        }

                        if (lpNode->HasChildren())
                            FrustumTestVpRecursive4(lpNode->GetFirstChildIndex(), lpParams);
                    }
                }
            }
        }
    }

    // ===========================================================================
    // TrivialAcceptRecursive @ 0x828B1B50 (DWARF CgsLooseOctree.cpp:2340) -- the same walk with no frustum test: the
    // node's loose bounds are entirely inside the frustum, so every entity it holds is too. Gated per child on the
    // sub-tree type mask exactly as the tested walk is. DWARF locals: lpNode :2342, lpListNode :2351, lpEntity :2354,
    // lu16EntityIndex :2357, luFirstChildIndex :2370, lpChildren :2372, luI :2376.
    // ===========================================================================
    void LooseOctree::TrivialAcceptRecursive(u16 lu16NodeIndex, u32 lxEntityTypeFlags,
                                             CoarseQueryResultBuffer<16384>* lpResultBufferOut) const
    {
        LooseOctreeNode* lpNode = &mpNodes[lu16NodeIndex];                                 // :2342

        if ((lpNode->mxNodeEntityFlags & lxEntityTypeFlags) != 0)                          // ARTIST 0x828B1B88
        {
            SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();        // :2351
            while (lpListNode != 0)
            {
                SpatialPartitionEntity* lpEntity = lpListNode->GetData();                  // :2354
                if ((lpEntity->mxTypeFlags & lxEntityTypeFlags) != 0)
                {
                    u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);                    // :2357
                    lpResultBufferOut->PushResult(lu16EntityIndex);
                }
                lpListNode = lpNode->mEntityList.GetNext(lpListNode);
            }
        }

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();                          // :2370
            LooseOctreeNodeEntityInfo* lpChildren = &mpNodesEntityInfo[luFirstChildIndex]; // :2372
            for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)                                // :2376
            {
                if ((lpChildren[luI].mxSubTreeEntityFlags & lxEntityTypeFlags) != 0)
                {
                    TrivialAcceptRecursive(static_cast<u16>(luFirstChildIndex + luI), lxEntityTypeFlags, lpResultBufferOut);
                }
            }
        }
    }

    // ===========================================================================
    // TestNodeEntities -- the leaf accept loop the walkers share.
    //
    // Per entity in the node's chain:
    //   * skip unless (maEntities[i]'s mxTypeFlags & queryMask) -- the FIRST word of
    //     the 8-byte link, read at `this + 8*(i+16)`;
    //   * load the bounding sphere at `this + 16*(i+5008)` and run the SoA plane batch
    //         dA = P0*cx + P1*cy + P2*cz - P3      (lanes = frustum planes 0..3)
    //         dB = P4*cx + P5*cy + P6*cz - P7      (lanes = frustum planes 4..7)
    //     rejecting when ANY lane of either exceeds the radius (vcmpgtfp / vor / vsel /
    //     vcmpeqfp. against zero -- accept only when every lane is inside); that is
    //     exactly CgsGeometric::Frustum::IsSphereInFrustum @0x828AF020, instruction for
    //     instruction, so the committed method is used;
    //   * PushResult(index) on accept.
    // ===========================================================================
    void LooseOctree::TestNodeEntities(u16 lu16FirstEntity, FrustumTestParams* lpParams)
    {
        u16 lu16Entity = lu16FirstEntity;
        while (lu16Entity != KU_INVALID_NODE)
        {
            CGS_ASSERT(lu16Entity < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");

            const SpatialPartitionEntityNode& lrLink = GetEntity(lu16Entity);
            if ((lrLink->mxTypeFlags & lpParams->mx32EntityTypeMask) != 0)
            {
                const Vector3Plus& lrSphere =
                    GetEntityBoundingSphereConst(lu16Entity).mData;
                const f32 lfCx = lrSphere.mV.x, lfCy = lrSphere.mV.y;
                const f32 lfCz = lrSphere.mV.z, lfR  = lrSphere.mV.w;

                bool lbInside = true;
                for (u32 luPlane = 0; luPlane < 8; ++luPlane)
                {
                    if (lpParams->maNx[luPlane] * lfCx + lpParams->maNy[luPlane] * lfCy
                        + lpParams->maNz[luPlane] * lfCz - lpParams->maD[luPlane] > lfR)
                    {
                        lbInside = false;
                        break;
                    }
                }

                if (lbInside)
                {
                    PushCoarseResult(lpParams, lu16Entity);
                }
            }

            lu16Entity = lrLink.GetNextIndex();
        }
    }

    // ===========================================================================
    // PushCoarseResult -- publish one accepted entity index.
    //
    // The JOB path writes its own run pool exactly as FrustumTestJob::TestEntitiesBulk
    // @0x82BDFF70 does: `mpu16Buffer[muCurrentWriteOffset] = index;
    // ++maQueryNumResults[muNumQueries]; ++muCurrentWriteOffset` (both counters in u16
    // ELEMENTS), capped at KU_JOB_RESULT_BUFFER_SIZE. The SYNCHRONOUS path goes straight
    // into the shared CoarseQueryResultBuffer through PushResult.
    // ===========================================================================
    void LooseOctree::PushCoarseResult(FrustumTestParams* lpParams, u16 lu16EntityIndex)
    {
        if (lpParams->mpJobResultBuffer != 0)
        {
            JobCoarseResultBuffer& lrBuffer = *lpParams->mpJobResultBuffer;
            if (lrBuffer.muCurrentWriteOffset < KU_JOB_RESULT_BUFFER_SIZE)
            {
                lrBuffer.mpu16Buffer[lrBuffer.muCurrentWriteOffset] = lu16EntityIndex;
                ++lrBuffer.maQueryNumResults[lrBuffer.muNumQueries];
                ++lrBuffer.muCurrentWriteOffset;
            }
            return;
        }

        if (lpParams->mpResultBuffer != 0)
        {
            lpParams->mpResultBuffer->PushResult(lu16EntityIndex);
        }
    }

    // ===========================================================================
    // ARTIST 0x828BDAC0 tests the eight corners against each of the six planes.
    // One separating plane rejects the node. A second pass checks full containment.
    IntersectionResult LooseOctree::NodeInsideFrustum(LooseOctreeNode* lpNode,
                                                      const CgsGeometric::Frustum* lpFrustum) const
    {
        Vector3 laCorners[8];
        CalcNodeCorners(lpNode, laCorners);

        for (s32 liPlane = 0; liPlane < 6; ++liPlane)
        {
            bool lbSeparatingAxis = true;
            CGS_ALIGN(16) const rw::collision::Plane lPlane =
                lpFrustum->GetPlane(static_cast<CgsGeometric::Frustum::PlaneId>(liPlane));
            const f32 lfDistance = lPlane.GetDistance();
            const __vector4 lvNormal = __lvx(&lPlane, 0);
            for (s32 liCorner = 0; liCorner < 8; ++liCorner)
            {
                const VecFloat lfProjection(__vmsum3fp(lvNormal, laCorners[liCorner].mV));
                if (lfDistance < lfProjection.GetFloat())
                {
                    lbSeparatingAxis = false;
                    break;
                }
            }
            if (lbSeparatingAxis)
                return E_INTERSECTIONRESULT_OUTSIDE;
        }

        for (s32 liPlane = 0; liPlane < 6; ++liPlane)
        {
            CGS_ALIGN(16) const rw::collision::Plane lPlane =
                lpFrustum->GetPlane(static_cast<CgsGeometric::Frustum::PlaneId>(liPlane));
            const f32 lfDistance = lPlane.GetDistance();
            const __vector4 lvNormal = __lvx(&lPlane, 0);
            for (s32 liCorner = 0; liCorner < 8; ++liCorner)
            {
                const VecFloat lfProjection(__vmsum3fp(lvNormal, laCorners[liCorner].mV));
                if (!(lfDistance < lfProjection.GetFloat()))
                    return E_INTERSECTIONRESULT_PARTIAL;
            }
        }

        return E_INTERSECTIONRESULT_INSIDE;
    }

    // ===========================================================================
    // SphereTest -- the coarse sphere query (slot 5).
    //
    // Stage the traversal parameters the recursion reads by pointer -- the centre, the
    // radius, the entity-type mask and the result buffer -- walk from the root bracketed by
    // the octree's own CPU monitor, and report whether anything was attempted.
    // ===========================================================================
    bool LooseOctree::SphereTest(u32 lx32EntityTypeFlags, Vector3 lCentre, f32 lfRadius,
                                 CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SphereTestRecursiveFuncParams lParams;
        lParams.mPosition = lCentre;
        lParams.mfRadius = lfRadius;
        lParams.mx32EntityTypeFlags = lx32EntityTypeFlags;
        lParams.mpResultBufferOut = lpResultBufferOut;

        CgsDev::PerfMonCpu::StartMonitor(_miSphereTestPerfMon);
        SphereTestRecursive(0, &lParams);
        CgsDev::PerfMonCpu::StopMonitor(_miSphereTestPerfMon);

        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
            return true;
        return false;
    }

    // ===========================================================================
    // SphereTestRecursive
    //
    //   reject unless the query sphere overlaps this node's loose box on ALL THREE axes:
    //       |nodeCentre[i] - queryCentre[i]| <= nodeHalfExtent[i] + radius
    //     with the half extents { HalfSize, HalfHeight, HalfSize } the walk rebuilds out of
    //     mParams0.w / mParams1.z rather than reading mHalfDimensions;
    //   test this node's own entity chain when the node's OR-of-type-masks intersects the
    //     query and the chain is non-empty -- an entity is accepted when the centres are no
    //     further apart than the two radii summed (compared squared, never rooted);
    //   recurse into each of the FOUR children whose sub-tree type mask intersects the query.
    // Unlike the frustum walk there is no trivial-accept arm: a sphere has no cheap
    // "node entirely inside" classification here.
    // ===========================================================================
    void LooseOctree::SphereTestRecursive(u16 lu16NodeIndex, SphereTestRecursiveFuncParams* lpParams)
    {
        const LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];
        CoarseQueryResultBuffer<16384>* const lpResultBufferOut = lpParams->mpResultBufferOut;
        const Vector3 lNodePosition = lrNode.GetPosition();
        const Vector3 lDiff = lNodePosition - lpParams->mPosition;
        const Vector3 lHalfDimensions(VecFloat(lrNode.mParams0.GetW()),
                                      VecFloat(lrNode.mParams1.GetZ()),
                                      VecFloat(lrNode.mParams0.GetW()));
        const VecFloat lvfRadius = lpParams->mfRadius;
        const Vector3 lDimensionsPlusRadius = lHalfDimensions + Vector3(lvfRadius, lvfRadius, lvfRadius);

        if (std::abs(static_cast<f32>(lDiff.GetX())) <= lDimensionsPlusRadius.GetX() &&
            std::abs(static_cast<f32>(lDiff.GetY())) <= lDimensionsPlusRadius.GetY() &&
            std::abs(static_cast<f32>(lDiff.GetZ())) <= lDimensionsPlusRadius.GetZ())
        {
            if ((lrNode.mxNodeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                // DWARF :1522 lpListNode = GetHead(): the head accessor carries the count test (ARTIST has the one `cmpwi ; ble`).
                const SpatialPartitionEntityNode* lpListNode = lrNode.mEntityList.GetHead();
                while (lpListNode)
                {
                    if (((*lpListNode)->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
                    {
                        const u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                        const CgsGeometric::Sphere& lrEntityBoundingSphere =
                            GetEntityBoundingSphereConst(lu16EntityIndex);
                        const Vector3 lEntityDiff = lpParams->mPosition - lrEntityBoundingSphere.mData.GetVector3();
                        const f32 lfTotalRadius =
                            VecFloat(lrEntityBoundingSphere.mData.GetPlus()) + lpParams->mfRadius;
                        if (MagnitudeSquared(lEntityDiff) <= lfTotalRadius * lfTotalRadius)
                            lpResultBufferOut->PushResult(lu16EntityIndex);
                    }
                    lpListNode = lrNode.mEntityList.GetNext(lpListNode);
                }
            }

            if (lrNode.HasChildren())
            {
                const u16 lu16FirstChild = lrNode.GetFirstChildIndex();
                const LooseOctreeNodeEntityInfo* lpChildren = mpNodesEntityInfo + lu16FirstChild;
                for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
                {
                    if ((lpChildren[luI].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
                        SphereTestRecursive(static_cast<u16>(lu16FirstChild + luI), lpParams);
                }
            }
        }
    }
}

// ============================================================================
// FOLDED FROM CgsLooseOctree_wSQ1.cpp (wave SQ1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =============================================================================
// GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsLooseOctree_wSQ1.cpp
//
// LooseOctree's coarse LINE query entry (scene-query wave 1, 2026-09-02). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//
//   LooseOctree::LineTest          @ 0x828D01F0   (32 insns)   -- REAL
//   LooseOctree::LineTestOptimized @ 0x828CA5F8   (128 insns)  -- REAL since 2026-09-25 (FX-FOLLOWUPS;
//                                                               it was a LOUD TRAP until then)
//
// Split out of CgsLooseOctree.cpp (the mounted frustum/update body) so the new slot lands as
// its own mount and the shared TU is not rewritten.
//
// LineTest @0x828D01F0, instruction for instruction:
//   0x828D01F0..0x828D0210  save v126/v127 (the two Vector3 VALUE parameters ride in v1/v2 and
//                           must survive the StartMonitor call), r3 = this, r4 = flags, r5 = out
//   0x828D0224  lwz r31, dword_82F33F20   -> _miVPLineTestPerfMon ("Octree VP LineTest")
//   0x828D0228  bl  PerfMonCpu::StartMonitor(r31)        (UNCONDITIONAL -- no `> -1` guard here,
//                                                          unlike the SceneManagerModule passes)
//   0x828D0238  bl  LooseOctree::LineTestOptimized(this, flags, out, v1 = start, v2 = end)
//   0x828D0244  bl  PerfMonCpu::StopMonitor(r31)
//   return the LineTestOptimized result (r30 -> r3).
// The monitor is registered by Construct (0x828CA18C), as on the console.
// =============================================================================

namespace CgsSceneManager
{
    // @ 0x828D01F0
    bool LooseOctree::LineTest(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                               CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        const s32 liMonitor = _miVPLineTestPerfMon;                       // lwz r31, dword_82F33F20
        CgsDev::PerfMonCpu::StartMonitor(liMonitor);
        const bool lbResult = LineTestOptimized(lx32EntityTypeFlags, lLineStart, lLineEnd,
                                                lpResultBufferOut);
        CgsDev::PerfMonCpu::StopMonitor(liMonitor);
        return lbResult;
    }

    // @ 0x828CA5F8 -- LineTestOptimized (DWARF CgsLooseOctree.cpp:1311 .. :1336, 128 insns; locals lParams :1311, lDiff :1317,
    // lEffectivelyZeroVal :1330, lInvEffectivelyZeroVal :1331, lReciprocal :1332, lEffectivelyZeroGT :1333,
    // lEffectivelyZeroLT :1334, lEffectivelyZero :1336).
    //
    // Builds the walk's parameter block on the stack (sp+0x70, SpatialPartition::LineTestRecursiveFuncParams) and runs the root:
    //   0x828CA640 / 0x828CA658  mLineStart = v1, mLineEnd = v2      0x828CA65C / 0x828CA660  flags, result buffer
    //   0x828CA60C               lDiff = end - start (vsubfp)
    //   0x828CA674..0x828CA6A4   mfLineLength = Magnitude(lDiff) (vmsum3fp128, vrsqrtefp, the SDK's Newton step, the zero select)
    //   0x828CA6AC               `length > 1e-4` (the literal at 0x82002540) -- not all lanes greater: the answer is SphereTest(flags,
    //                            start, 1e-4, buffer) through the vtable (+0x14, slot 5; f1 = the same literal) at 0x828CA7D0
    //   0x828CA6CC..0x828CA74C   mLineDirection = lDiff / mfLineLength (the SDK's two-step reciprocal, vmulfp128 by the difference)
    //   0x828CA6F0..0x828CA768   mLineReciprocal = Select(lEffectivelyZero, 1 / eps, 1 / lDiff) with eps = flt_820F5E68 (1e-7):
    //                            lEffectivelyZero = (lDiff > -eps) & (lDiff < eps), `vnot` of vcmpgefp for the less-than
    //   0x828CA75C               r4 = mpRootNode (+0x446A0); TestLineAgainstNodeBoundingBox(root, &params) (out of line, 0x828B0FC8)
    //   0x828CA78C               on a hit, LineTestRecursive(0, &params)
    //   0x828CA794               return GetNumResultsAttempted() > 0
    bool LooseOctree::LineTestOptimized(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                                        CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::LineTestRecursiveFuncParams lParams;                                           // :1311
        lParams.mLineStart          = lLineStart;
        lParams.mLineEnd            = lLineEnd;
        lParams.mx32EntityTypeFlags = lx32EntityTypeFlags;
        lParams.mpResultBufferOut   = lpResultBufferOut;

        Vector3 lDiff = lLineEnd - lLineStart;                                                           // :1317
        lParams.mfLineLength = Magnitude(lDiff);

        // 1.0e-4f: the literal at 0x82002540 (ARTIST 0x828CA628 loads it for the compare and again as SphereTest's radius).
        // PS3 line order: the direction (:1322), else the sphere test returns (:1327), then :1330 on outside the if.
        if (lParams.mfLineLength > 1.0e-4f)
        {
            lParams.mLineDirection = lDiff / lParams.mfLineLength;
        }
        else
        {
            return SphereTest(lx32EntityTypeFlags, lLineStart, 1.0e-4f, lpResultBufferOut);                 // 0x82002540
        }

        // 1.0e-7f: the literal at 0x820F5E68 (0x33D6BF95); a direction lane whose |d| is below it takes 1 / eps as its reciprocal.
        Vector3 lEffectivelyZeroVal(VecFloat(1.0e-7f).mV);                                           // :1330
        Vector3 lInvEffectivelyZeroVal = Divide(rw::math::vpu::GetVector3_One(), lEffectivelyZeroVal);                     // :1331
        Vector3 lReciprocal = Divide(rw::math::vpu::GetVector3_One(), lDiff);                                              // :1332
        rw::math::vpu::Mask3 lEffectivelyZeroGT = CompGreaterThan(lDiff, -lEffectivelyZeroVal);                     // :1333
        rw::math::vpu::Mask3 lEffectivelyZeroLT = CompLessThan(lDiff, lEffectivelyZeroVal);                         // :1334
        rw::math::vpu::Mask3 lEffectivelyZero = And(lEffectivelyZeroGT, lEffectivelyZeroLT);                        // :1336
        lParams.mLineReciprocal = Select(lEffectivelyZero, lInvEffectivelyZeroVal, lReciprocal);

        if (TestLineAgainstNodeBoundingBox(mpRootNode, &lParams))
        {
            LineTestRecursive(0, &lParams);
        }

        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
        {
            return true;
        }
        return false;
    }

    // ARTIST 0x828BCF50 (DWARF CgsLooseOctree.cpp:1654). The node's own entities, their bounding spheres tested against the segment four at a
    // time, then the children whose loose box the segment's bounding box meets. A batch is tested as soon as it holds four.
    void LooseOctree::LineTestRecursive(u16 luNodeIndex, const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const
    {
        const LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];                                      // :1656
        CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;            // :1658

        rw::collision::VolumeLineSegIntersectResult lResult;                                         // :1659, never read
        Vector3 lLineStart = lpParams->mLineStart;                                                  // :1662
        Vector3 lLineDir = lpParams->mLineDirection;                                                // :1663
        VecFloat lLineLength = lpParams->mfLineLength;                                              // :1664

        if ((lpNode->mxNodeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
        {
            const SpatialPartitionEntityList* lpEntityList = &lpNode->mEntityList;                  // :1674
            s32 liCount = lpEntityList->CountElements();                                            // :1677
            s32 liBufferIndex = 0;                                                                  // :1678
            s32 liIndex;                                                                            // :1679
            const SpatialPartitionEntityNode* lpListNode = lpEntityList->GetHead();                 // :1682
            CgsGeometric::Sphere laBoundingSpheres[16];                                             // :1685
            u16 laIndices[16];                                                                      // :1686
            CGS_ALIGN(16) s32 laiResults[16];                                                       // :1687

            for (liIndex = 0; liIndex < liCount; ++liIndex)
            {
                const SpatialPartitionEntity* lpEntity = lpListNode->GetData();                     // :1693
                if ((lpEntity->mxTypeFlags & lpParams->mx32EntityTypeFlags) != 0)
                {
                    u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);                             // :1698
                    const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphereConst(lu16EntityIndex);   // :1699

                    laIndices[liBufferIndex] = lu16EntityIndex;
                    laBoundingSpheres[liBufferIndex] = lEntityBoundingSphere;
                    ++liBufferIndex;

                    if (liBufferIndex >= 4)
                    {
                        rw::math::vpu::Mask4 lResult = CgsGeometric::TestLineSphere4(laBoundingSpheres[0], laBoundingSpheres[1], laBoundingSpheres[2], laBoundingSpheres[3],
                                                                                     lLineStart, lLineDir, lLineLength);   // :1713
                        if (lResult.GetX().GetBool())
                        {
                            lpResultBufferOut->PushResult(laIndices[0]);
                        }
                        if (lResult.GetY().GetBool())
                        {
                            lpResultBufferOut->PushResult(laIndices[1]);
                        }
                        if (lResult.GetZ().GetBool())
                        {
                            lpResultBufferOut->PushResult(laIndices[2]);
                        }
                        if (lResult.GetW().GetBool())
                        {
                            lpResultBufferOut->PushResult(laIndices[3]);
                        }
                        liBufferIndex = 0;
                    }
                }
                lpListNode = lpEntityList->GetNext(lpListNode);
            }

            if (liBufferIndex > 0)
            {
                CgsGeometric::TestLineSphere4(laBoundingSpheres[0], laBoundingSpheres[1], laBoundingSpheres[2], laBoundingSpheres[3],
                                              lLineStart, lLineDir, lLineLength, laiResults);
                for (liIndex = 0; liIndex < liBufferIndex; ++liIndex)
                {
                    if (laiResults[liIndex] != 0)
                    {
                        lpResultBufferOut->PushResult(laIndices[liIndex]);
                    }
                }
            }
        }

        if (lpNode->HasChildren())
        {
            u16 luFirstChildIndex = lpNode->GetFirstChildIndex();                                   // :1754
            const LooseOctreeNode* lpChildren = &mpNodes[luFirstChildIndex];                        // :1755
            const LooseOctreeNodeEntityInfo* lpChildrenEntityInfo = &mpNodesEntityInfo[luFirstChildIndex];   // :1757

            rw::math::vpu::Mask4 lNodesToTest;                                                      // :1761
            lNodesToTest.SetFalse();
            rw::math::vpu::Mask4 lTrue = rw::math::vpu::Not(lNodesToTest);                          // :1763
            rw::math::vpu::Mask4 lResults;                                                          // :1764
            CgsGeometric::AxisAlignedBox laBoxes[4];                                                // :1765

            for (s32 liBoxIndex = 0; liBoxIndex < 4; ++liBoxIndex)                                  // :1769
            {
                laBoxes[liBoxIndex].mMin = rw::math::vpu::GetVector3_Zero();
                laBoxes[liBoxIndex].mMax = rw::math::vpu::GetVector3_One();
            }

            if ((lpChildrenEntityInfo[0].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                lpChildren[0].CalculateBoundingBox(laBoxes[0]);
                lNodesToTest.SetX(lTrue.GetX());
            }
            if ((lpChildrenEntityInfo[1].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                lpChildren[1].CalculateBoundingBox(laBoxes[1]);
                lNodesToTest.SetY(lTrue.GetY());
            }
            if ((lpChildrenEntityInfo[2].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                lpChildren[2].CalculateBoundingBox(laBoxes[2]);
                lNodesToTest.SetZ(lTrue.GetZ());
            }
            if ((lpChildrenEntityInfo[3].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                lpChildren[3].CalculateBoundingBox(laBoxes[3]);
                lNodesToTest.SetW(lTrue.GetW());
            }

            lResults = CgsGeometric::TestLineBoundingBoxAgainstAxisAlignedBox4(laBoxes[0], laBoxes[1], laBoxes[2], laBoxes[3],
                                                                               lpParams->mLineStart, lpParams->mLineEnd, lpParams->mLineReciprocal);
            lResults = rw::math::vpu::And(lResults, lNodesToTest);

            if (lResults.GetX().GetBool())
            {
                LineTestRecursive(luFirstChildIndex, lpParams);
            }
            if (lResults.GetY().GetBool())
            {
                LineTestRecursive(static_cast<u16>(luFirstChildIndex + 1), lpParams);
            }
            if (lResults.GetZ().GetBool())
            {
                LineTestRecursive(static_cast<u16>(luFirstChildIndex + 2), lpParams);
            }
            if (lResults.GetW().GetBool())
            {
                LineTestRecursive(static_cast<u16>(luFirstChildIndex + 3), lpParams);
            }
        }
    }

    // =============================================================================================================
    // THE VOLUME WALK (2026-09-25, crash parity FX-FOLLOWUPS item 2) -- the entity arm of the scene manager's
    // volume tests: which entities' bounding spheres does a caller's rwcollision volume intersect? The narrow
    // test is the octree's own VolumeVolumeQuery (built by Construct in macVolumeVolumeQueryBuffer) run with the
    // caller's volume as its single input and the octree's moving BoxVolume / SphereVolume as its query volume.
    // =============================================================================================================


    // @ 0x828CA910 -- VolumeTest (slot 8, DWARF CgsLooseOctree.h:284).
    //   0x828CA928..0x828CA938  the parameter block on the stack (sp+0x50): volume r5 -> +0x00, flags r4 ->
    //                           +0x04, buffer r7 -> +0x08, transform r6 -> +0x0C
    //   0x828CA93C / 0x828CA954 PerfMonCpu::StartMonitor / StopMonitor(dword_82F33F40, re-read) around
    //   0x828CA950              VolumeTestRecursive(0, &params)
    //   0x828CA95C..0x828CA9B0  the inlined GetNumResultsAttempted (its :348 batch assert, then +0x808C) > 0
    bool LooseOctree::VolumeTest(u32 lx32EntityTypeFlags, const rw::collision::Volume* lpVolume,
                                 const Matrix44Affine* lpTransform,
                                 CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::VolumeTestRecursiveFuncParams lParams;
        lParams.mpResultBufferOut   = lpResultBufferOut;
        lParams.mpVolume            = lpVolume;
        lParams.mpTransform         = lpTransform;
        lParams.mx32EntityTypeFlags = lx32EntityTypeFlags;

        CgsDev::PerfMonCpu::StartMonitor(_miVolumeTestPerfMon);   // lwz r3, dword_82F33F40
        VolumeTestRecursive(0, &lParams);
        CgsDev::PerfMonCpu::StopMonitor(_miVolumeTestPerfMon);    // lwz r3, dword_82F33F40 (re-read)

        if (lParams.mpResultBufferOut->GetNumResultsAttempted() > 0)
            return true;
        return false;
    }

    // @ 0x828BDE28 -- VolumeTestRecursive (DWARF CgsLooseOctree.cpp:2123; _compile/CgsSceneManagerUnity.cpp:8013: locals
    // lpNode :2125, lpResultBufferOut :2127, lResult :2128, luNumIntersections :2129, lpListNode :2138, lpEntity :2141,
    // lu16EntityIndex :2144, lEntityBoundingSphere :2145, luFirstChildIndex :2161, lpChildren :2163, luI :2167).
    // The caller's volume against the node's loose box (CalcNodeVolumeTransform + InitQuery), then, when it intersects,
    // against each type-matching entity's bounding sphere (CalcEntityVolumeTransform + InitQuery), pushing each hit, then
    // the children whose sub-tree mask meets the query. The parameter block's own address is the one-entry input-volume
    // array and &mpTransform the one-entry matrix array (ARTIST 0x828BDF04 / 0x828BDF08 store r28 and r28 + 0xC).
    void LooseOctree::VolumeTestRecursive(u16 luNodeIndex, SpatialPartition::VolumeTestRecursiveFuncParams* lpParams)
    {
        LooseOctreeNode* lpNode = &mpNodes[luNodeIndex];
        CoarseQueryResultBuffer<16384>* lpResultBufferOut = lpParams->mpResultBufferOut;
        rw::collision::VolumeLineSegIntersectResult lResult;   // :2128, never read
        u32 luNumIntersections;

        CalcNodeVolumeTransform(lpNode);
        mpVolumeVolumeQuery->InitQuery(&lpParams->mpVolume, &lpParams->mpTransform, 1, mpNodeVolume, &mNodeTransform, 0, 0.0f);
        luNumIntersections = mpVolumeVolumeQuery->GetPrimitiveIntersections();
        if (luNumIntersections > 0)
        {
            SpatialPartitionEntityNode* lpListNode = lpNode->mEntityList.GetHead();
            while (lpListNode != 0)
            {
                SpatialPartitionEntity* lpEntity = lpListNode->GetData();
                if ((lpParams->mx32EntityTypeFlags & lpEntity->mxTypeFlags) != 0)
                {
                    u16 lu16EntityIndex = CalcEntityIndex(*lpListNode);
                    const CgsGeometric::Sphere& lEntityBoundingSphere = GetEntityBoundingSphere(lu16EntityIndex);
                    CalcEntityVolumeTransform(lEntityBoundingSphere);
                    mpVolumeVolumeQuery->InitQuery(&lpParams->mpVolume, &lpParams->mpTransform, 1, mpEntityVolume,
                                                   &mEntityTransform, 0, 0.0f);
                    luNumIntersections = mpVolumeVolumeQuery->GetPrimitiveIntersections();
                    if (luNumIntersections > 0)
                    {
                        lpResultBufferOut->PushResult(lu16EntityIndex);
                    }
                }
                lpListNode = lpNode->mEntityList.GetNext(lpListNode);
            }

            if (lpNode->HasChildren())
            {
                u16 luFirstChildIndex = lpNode->GetFirstChildIndex();
                LooseOctreeNodeEntityInfo* lpChildren = &mpNodesEntityInfo[luFirstChildIndex];
                for (u32 luI = 0; luI < KU_NUM_SUBNODES; ++luI)
                {
                    if ((lpParams->mx32EntityTypeFlags & lpChildren[luI].mxSubTreeEntityFlags) != 0)
                    {
                        VolumeTestRecursive(static_cast<u16>(luFirstChildIndex + luI), lpParams);
                    }
                }
            }
        }
    }
}

