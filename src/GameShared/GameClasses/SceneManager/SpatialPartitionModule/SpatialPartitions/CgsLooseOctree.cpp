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

#include <vectorintrinsics.h>
#include <cmath>     // std::fabs
#include <cstring>   // std::memcpy

// ARTIST's __FILE__ for this source (string @0x820F32E8).
#define CGS_ARTIST_LOOSE_OCTREE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.cpp"
#define CGS_ARTIST_FILE_CGSLOOSEOCTREE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\spatialpartitionmodule\\SpatialPartitions/CgsLooseOctree.h"

// includes folded in from the CgsLooseOctree_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT

void FrustumTestEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

namespace CgsSceneManager
{
    s32 giFrustumJobDebugMode;

    // The "Octree SphereTest" CPU monitor SphereTest brackets its traversal with. The
    // tree's Construct registers none of the octree's monitors yet, so this stays -1 and
    // PerfMonCpu::Start/StopMonitor no-op on the invalid handle.
    s32 LooseOctree::_miSphereTestPerfMon = -1;

    namespace
    {
        // X360 unk_83085A70 (CgsLooseOctree.cpp:62, `Vector3 KA_LOOSE_OCTREE_CHILD_OFFSETS[4]`) -- a CRT-initialised
        // .data table: the thunk at 0x82C6F7B8 stores {-0.25, 0, -0.25, 0}, {0.25, 0, -0.25, 0}, {-0.25, 0, 0.25, 0},
        // {0.25, 0, 0.25, 0} (flt_8200D56C = -0.25, flt_82003F40 = 0.25, flt_82001CC0 = 0.0, w a zero word).
        // Scaled by the parent's FULL size, each child sits a quarter of the parent extent off centre in X / Z and
        // not at all in Y (the tree does not split in Y -- it tracks a loose [minY, maxY] band per node). The
        // order is the one CalcNextSubNode resolves: child 1 is +X, child 2 is +Z. It is observable: every walk
        // visits the four children in this order.
        CGS_ALIGN(16) const f32 KAF_LOOSE_OCTREE_CHILD_OFFSETS[KU_NUM_SUBNODES][4] =
        {
            { -0.25f, 0.0f, -0.25f, 0.0f },
            {  0.25f, 0.0f, -0.25f, 0.0f },
            { -0.25f, 0.0f,  0.25f, 0.0f },
            {  0.25f, 0.0f,  0.25f, 0.0f },
        };

        // A child's centre: offset * the parent's FULL size + the parent's centre, in every lane, rounded ONCE --
        // both console sites are fused multiply-adds (PrepareRecursive `vmaddcfp128 v1, v0, v1, v127` @0x828BB468,
        // vD = vA * vD + vB; SplitAndPropogateRecursive `vmaddfp v1, v12, v11, v0` @0x828BBE04, IDA field order
        // D,A,B,C => A * C + B). ROUNDING_RULE rule 3. (offset * size is exact for +-0.25 and 0 away from the f32
        // denormal range, so x and z carry the same bits as the two-step form; a -0.0 y or w comes out +0.0.)
        inline Vector3 LooseOctreeChildPosition(const Vector3& lrCentre, u32 luChild, f32 lfSize)
        {
            Vector3 lPosition;
            const __vector4 lvOffset = __lvx(KAF_LOOSE_OCTREE_CHILD_OFFSETS[luChild], 0);
            const __vector4 lvSize = { lfSize, lfSize, lfSize, lfSize };
            __stvx(__vmaddfp(lvOffset, lvSize, __lvx(&lrCentre, 0)), &lPosition, 0);
            return lPosition;
        }
    }

    // ARTIST 0x828C9718 installs the vtable and constructs the four Job members.
    LooseOctree::LooseOctree()
    {
    }

    // 0x828BADD8 -- placement-new that carves a LooseOctree out of a RenderWare resource
    // allocator. Descriptor entry 0 = {m_size = luSize, m_alignment = 16}, entries 1..4 =
    // {m_size = 0, m_alignment = 1}; dispatch through the allocator's resource-allocation
    // virtual and return m_baseResources[0].
    void* LooseOctree::operator new(size_t luSize, rw::IResourceAllocator* lpAllocator)
    {
        rw::ResourceDescriptor lDescriptor;
        for (u32 li = 0; li < rw::KU_RESOURCE_LANE_COUNT; ++li)
        {
            lDescriptor.m_baseResourceDescriptors[li].m_size      = 0;
            lDescriptor.m_baseResourceDescriptors[li].m_alignment = 1;
        }
        lDescriptor.m_baseResourceDescriptors[0].m_size      = static_cast<u32>(luSize);
        lDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;

        rw::Resource lResource = lpAllocator->DoAllocate(lDescriptor, 0);
        return lResource.m_baseResources[0];
    }

    namespace
    {
        // The same descriptor-driven carve the octree's own operator new uses, for the
        // two side arrays Construct allocates (X360 @0x828C9B08 / @0x828C9B74).
        void* AllocFromResourceAllocator(rw::IResourceAllocator* lpAllocator,
                                         u32 luSize, u32 luAlignment)
        {
            rw::ResourceDescriptor lDescriptor;
            for (u32 li = 0; li < rw::KU_RESOURCE_LANE_COUNT; ++li)
            {
                lDescriptor.m_baseResourceDescriptors[li].m_size      = 0;
                lDescriptor.m_baseResourceDescriptors[li].m_alignment = 1;
            }
            lDescriptor.m_baseResourceDescriptors[0].m_size      = luSize;
            lDescriptor.m_baseResourceDescriptors[0].m_alignment = luAlignment;

            rw::Resource lResource = lpAllocator->DoAllocate(lDescriptor, 0);
            return lResource.m_baseResources[0];
        }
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
    void LooseOctree::Construct(SpatialPartitionConstructParams* lpParams,
                                rw::IResourceAllocator* lpAllocator)
    {
        CGS_ASSERT(lpParams != 0, "lpParams != NULL");
        CGS_ASSERT(lpAllocator != 0, "lpAllocator != NULL");

        muDepth                      = static_cast<u32>(lpParams->muDepth);
        mCentrePos                   = lpParams->mCentrePos;
        mfBaseSize                   = lpParams->mfBaseSize;
        mfLooseness                  = lpParams->mfLooseness;
        mpEntityListNodes = &maEntityLinks[0];
        muAdaptiveNodeSplitThreshold = static_cast<u32>(lpParams->muAdaptiveNodeSplitThreshold);
        muAdaptiveMaxDepth           = static_cast<u32>(lpParams->muAdaptiveMaxDepth);

        u32 luNumStaticSubNodes = 0;
        if (muDepth > 1)
        {
            u32 luShift = 2;
            for (u32 luLevel = muDepth - 1; luLevel != 0; --luLevel)
            {
                luNumStaticSubNodes += (1u << luShift);
                luShift += 2;
            }
        }

        // 0x828C9AA0 `addi 0x2003` / 0x828C9AA8 `clrrwi 2` / 0x828C9AB0 `srwi 2`.
        const u32 luNumSubNodes   = (luNumStaticSubNodes + (KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_POOL_SIZE * KU_NUM_SUBNODES)
                                     + (KU_NUM_SUBNODES - 1)) & ~(KU_NUM_SUBNODES - 1);
        const u32 luNumNodeGroups = luNumSubNodes / KU_NUM_SUBNODES;
        const u32 luNumNodes      = luNumSubNodes + 1;

        // The four carves, in the console's order (the allocator's vtable +0x10 at 0x828C9B08 / 0x828C9B74 /
        // 0x828C9BD8 / 0x828C9C2C): nodes (16-aligned), sub-tree masks (128-aligned), the pool's entries
        // ("lpNodeAllocations", 16-aligned) and its free indices ("lpFreeIndices", 16-aligned). The three
        // asserts follow the four carves; nothing tests the mask array.
        mpNodes = static_cast<LooseOctreeNode*>(
            AllocFromResourceAllocator(lpAllocator, luNumNodes * sizeof(LooseOctreeNode), 16));
        mpNodesEntityInfo = static_cast<LooseOctreeNodeEntityInfo*>(
            AllocFromResourceAllocator(lpAllocator, luNumNodes * sizeof(LooseOctreeNodeEntityInfo), 128));
        LooseOctreeNodeAllocation* lpNodeAllocations = static_cast<LooseOctreeNodeAllocation*>(
            AllocFromResourceAllocator(lpAllocator, luNumNodeGroups * sizeof(LooseOctreeNodeAllocation), 16));
        u16* lpFreeIndices = static_cast<u16*>(
            AllocFromResourceAllocator(lpAllocator, luNumNodeGroups * sizeof(u16), 16));

        CGS_ASSERT_STREAM_AT(mpNodes != 0, "Failed to allocate mpNodes\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 181);                           // :181 (0x828C9C5C)
        CGS_ASSERT_STREAM_AT(lpNodeAllocations != 0, "Failed to allocate lpNodeAllocations\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 182);       // :182 (0x828C9CBC)
        CGS_ASSERT_STREAM_AT(lpFreeIndices != 0, "Failed to allocate lpFreeIndices\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 183);               // :183 (0x828C9D1C)

        // 0x828C9D78..0x828C9DD0 -- IndexedPool::Construct inlined: entries (+0x446A8), free indices (+0x446AC),
        // capacity (`sth +0x446B4`), then Clear (free index i = i, used = 0, free = capacity).
        mFreeNodeGroupPool.Construct(lpNodeAllocations, lpFreeIndices, static_cast<u16>(luNumNodeGroups));
        // 0x828C9DD4..0x828C9DFC -- entry g hands out the four nodes 1 + 4g .. 4 + 4g.
        for (u32 luGroup = 0; luGroup < luNumNodeGroups; ++luGroup)
        {
            lpNodeAllocations[luGroup].muFirstChildIndex = static_cast<u16>(1 + KU_NUM_SUBNODES * luGroup);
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
        {
            const rw::ResourceDescriptor lDescriptor = rw::collision::VolumeVolumeQuery::GetResourceDescriptor(
                KI_OCTREE_VOLUME_QUERY_NUM_VOLUMES, KI_OCTREE_VOLUME_QUERY_NUM_RESULTS);
            CGS_ASSERT_AT(lDescriptor.m_baseResourceDescriptors[0].m_size <= KU_OCTREE_VOLUME_VOLUME_QUERY_BUFFER_SIZE,
                       "VolumeVolumeQueryMem is too small", CGS_ARTIST_LOOSE_OCTREE_FILE, 208);

            const rw::Resource lResource(macVolumeVolumeQueryBuffer);
            mpVolumeVolumeQuery = rw::collision::VolumeVolumeQuery::Initialize(
                lResource, KI_OCTREE_VOLUME_QUERY_NUM_VOLUMES, KI_OCTREE_VOLUME_QUERY_NUM_RESULTS);
        }

        // 0x828C9FE8..0x828CA09C -- the walk's two query volumes, built in place in their buffers with a
        // resource table {buffer, 0, 0, 0, 0}: a BoxVolume of half extents {1, 1, 1} (v1 = {flt_82001C98 x3,
        // 0}, table var_1C0 -> +0x8D6C0) stored at +0x8D8C4, then a SphereVolume of radius 1 (f1 =
        // flt_82001C98, table var_1A0 -> +0x8D7C0) stored at +0x8D8C0. VolumeTestRecursive rewrites the box's
        // half extents per node and the sphere's radius per entity.
        {
            rw::Resource lBoxResource;
            lBoxResource.m_baseResources[0] = macBoxVolumeBuffer;
            mpNodeVolume = rw::collision::BoxVolume::Initialize(lBoxResource, 1.0f, 1.0f, 1.0f);

            rw::Resource lSphereResource;
            lSphereResource.m_baseResources[0] = macSphereVolumeBuffer;
            mpEntityVolume = rw::collision::SphereVolume::Initialize(lSphereResource, 1.0f);
        }

        for (u32 luJob = 0; luJob < KU_NUM_FRUSTUM_TEST_JOBS; ++luJob)
        {
            maJobResultBuffers[luJob].Construct(lpAllocator);

            mabFrustumJobActive[luJob]    = false;
            mabFrustumJobRequested[luJob] = false;
            maFrustumTestJobData[luJob].mQueryInfo.muNumQueries = 0;
        }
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
    void LooseOctree::PrepareRecursive(u16 lu16NodeIndex, Vector3 lPosition, f32 lfSize)
    {
        CGS_ASSERT_STREAM_AT(lu16NodeIndex != KU_INVALID_NODE, "Can't prepare invalid node\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 330);
        if (lu16NodeIndex == KU_INVALID_NODE)
        {
            return;
        }

        LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];
        const f32 lfHalfSize = lfSize * 0.5f;

        mpNodesEntityInfo[lu16NodeIndex].mxSubTreeEntityFlags = 0;

        lrNode.muSubTreeEntityCount = 0;
        lrNode.mxNodeEntityFlags    = 0;
        lrNode.muNumElements        = 0;
        lrNode.mpListElements       = mpEntityListNodes;
        lrNode.muHeadIndex          = KU_INVALID_NODE;
        lrNode.muTailIndex          = KU_INVALID_NODE;
        lrNode.muFlags              = 0;

        lrNode.mParams0.mV.y = lfHalfSize;                 // HalfBaseSize
        lrNode.mParams0.mV.w = lrNode.mParams0.mV.y;          // HalfSize
        lrNode.mParams0.mV.z = mfLooseness * lfSize;       // MaxRadiusThreshold
        lrNode.mParams0.mV.x = 0.0f;                       // MaxEntityRadius

        lrNode.mPosition  = lPosition;

        lrNode.mParams1.mV.x = KF_LOOSE_OCTREE_MAX_Y;      // MinY  (empty band)
        lrNode.mParams1.mV.y = KF_LOOSE_OCTREE_MIN_Y;      // MaxY
        lrNode.mParams1.mV.z = 0.0f;                       // HalfHeight

        lrNode.mHalfDimensions.mV.x = lrNode.mParams0.mV.w;
        lrNode.mHalfDimensions.mV.y = lrNode.mParams1.mV.z;
        lrNode.mHalfDimensions.mV.z = lrNode.mParams0.mV.w;
        lrNode.mHalfDimensions.mV.w = 0.0f;

        if (lrNode.muFirstChildIndex == KU_INVALID_NODE)
        {
            return;
        }

        for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
        {
            // vmaddcfp128 @0x828BB468: offset * lfSize + lPosition, every lane, one rounding.
            PrepareRecursive(static_cast<u16>(lrNode.muFirstChildIndex + luChild),
                             LooseOctreeChildPosition(lPosition, luChild, lfSize), lfHalfSize);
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
        mpRootNode->SetHalfBaseSize(rw::math::vpu::VecFloat(mfBaseSize * 4.0f));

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
    // (the PC's old test) sent both to the - side. (The console returns the child's address,
    // mpNodes + first child + the offset; every caller adds the offset to the first child.)
    // ===========================================================================
    u32 LooseOctree::CalcNextSubNode(const LooseOctreeNode* lpNode, const Vector4& lrPosition) const
    {
        CGS_ASSERT_AT(lpNode->HasChildren(), "lpNode->HasChildren()", CGS_ARTIST_LOOSE_OCTREE_FILE, 519);
        u32 luChild = 0;
        if (!(lpNode->mPosition.mV.x > lrPosition.mV.x)) { luChild |= 1u; }
        if (!(lpNode->mPosition.mV.z > lrPosition.mV.z)) { luChild |= 2u; }
        return luChild;
    }

    // 0x828B0D40 -- CalcNodeCorners: the 8 world-space corners of the node's (loose)
    // box, mPosition +/- { HalfSize, HalfHeight, HalfSize }.
    void LooseOctree::CalcNodeCorners(const LooseOctreeNode* lpNode, Vector3* lpCornersOut) const
    {
        const f32 lfHS = lpNode->GetHalfSize();
        const f32 lfHH = lpNode->GetHalfHeight();
        const Vector3 lNodePosition = lpNode->GetPosition();

        // ARTIST 828B0D40..EC4 orders X as the low corner bit, Y as bit 1,
        // and Z as bit 2. The W offset follows X and is added as a full lane.
        for (u32 luCorner = 0; luCorner < 8; ++luCorner)
        {
            const f32 lfX = (luCorner & 1u) ? lfHS : -lfHS;
            const f32 lfY = (luCorner & 2u) ? lfHH : -lfHH;
            const f32 lfZ = (luCorner & 4u) ? lfHS : -lfHS;
            Vector3 lOffset(lfX, lfY, lfZ);
            lOffset.mV.w = lfX;
            lpCornersOut[luCorner] = Vector3(__vaddfp(lOffset.mV, lNodePosition.mV));
        }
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
        lpNode->muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;

        u16 lu16ParentIndex = lpNode->muParentIndex;
        while (lu16ParentIndex != KU_INVALID_NODE)
        {
            LooseOctreeNode* lpParent = &mpNodes[lu16ParentIndex];
            lpParent->muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            lu16ParentIndex = lpParent->muParentIndex;
        }
    }

    // 0x828B0FC8 -- TestLineAgainstNodeBoundingBox: slab test of the recursive line
    // test's segment against the node's AABB. The node box (centre +/- (halfSize,
    // halfHeight, halfSize)) is expressed relative to the line origin (params +0x00,
    // mLineStart); the per-axis entry/exit params are invDir * bbMin and invDir * bbMax
    // (invDir at params +0x30, mLineReciprocal). The segment [0,1] overlaps iff, on every
    // axis, max(t0,t1) >= 0 and min(t0,t1) <= 1 -- each axis on its own.
    bool LooseOctree::TestLineAgainstNodeBoundingBox(
        const LooseOctreeNode* lpNode,
        const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const
    {
        const Vector3& lLineOrigin = lpParams->mLineStart;       // lvx128 v13, r0, r5    (+0x00)
        const Vector3& lInvDir     = lpParams->mLineReciprocal;  // lvx128 v11, r5, 0x30  (+0x30)

        const Vector3 lNodePos = lpNode->GetPosition();
        const f32     lfHS = lpNode->GetHalfSize();
        const f32     lfHH = lpNode->GetHalfHeight();
        const Vector3 lExtent(lfHS, lfHH, lfHS);

        const Vector3 lBbMin(
            (lNodePos.mV.x - lExtent.mV.x) - lLineOrigin.mV.x,
            (lNodePos.mV.y - lExtent.mV.y) - lLineOrigin.mV.y,
            (lNodePos.mV.z - lExtent.mV.z) - lLineOrigin.mV.z);
        const Vector3 lBbMax(
            (lNodePos.mV.x + lExtent.mV.x) - lLineOrigin.mV.x,
            (lNodePos.mV.y + lExtent.mV.y) - lLineOrigin.mV.y,
            (lNodePos.mV.z + lExtent.mV.z) - lLineOrigin.mV.z);

        const f32 lt0x = lInvDir.mV.x * lBbMin.mV.x, lt1x = lInvDir.mV.x * lBbMax.mV.x;
        const f32 lt0y = lInvDir.mV.y * lBbMin.mV.y, lt1y = lInvDir.mV.y * lBbMax.mV.y;
        const f32 lt0z = lInvDir.mV.z * lBbMin.mV.z, lt1z = lInvDir.mV.z * lBbMax.mV.z;

        const f32 ltMaxX = lt0x > lt1x ? lt0x : lt1x, ltMinX = lt0x < lt1x ? lt0x : lt1x;
        const f32 ltMaxY = lt0y > lt1y ? lt0y : lt1y, ltMinY = lt0y < lt1y ? lt0y : lt1y;
        const f32 ltMaxZ = lt0z > lt1z ? lt0z : lt1z, ltMinZ = lt0z < lt1z ? lt0z : lt1z;

        const bool lbX = !(0.0f > ltMaxX) && (1.0f >= ltMinX);
        const bool lbY = !(0.0f > ltMaxY) && (1.0f >= ltMinY);
        const bool lbZ = !(0.0f > ltMaxZ) && (1.0f >= ltMinZ);

        return lbX && lbY && lbZ;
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
    // UpdateRecursive @ 0x828B12A0
    //
    // Re-derive one branch's loose bounds bottom-up: a node's [minY, maxY] band is the
    // union of its own entities' vertical extents and its children's bands (each padded
    // by KF_NODE_HEIGHT_OFFSET), its MaxEntityRadius is the largest radius it holds, and
    // its loose HalfSize / HalfHeight follow from those. Clears NEEDS_UPDATE on the way
    // back out.
    // ===========================================================================
    void LooseOctree::UpdateRecursive(u16 lu16NodeIndex)
    {
        LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];

        lrNode.SetMaxEntityRadius(0.0f);
        lrNode.SetMinY(KF_LOOSE_OCTREE_MAX_Y);
        lrNode.SetMaxY(KF_LOOSE_OCTREE_MIN_Y);
        mpNodesEntityInfo[lu16NodeIndex].mxSubTreeEntityFlags = 0;
        lrNode.mxNodeEntityFlags = 0;

        // This node's own entities. NOTE the +/- KF_NODE_HEIGHT_OFFSET is applied INSIDE
        // the loop, against the already-padded field, so the band grows by the pad once
        // per entity -- that is literally what the X360 emits (@0x828B149C / 0x828B14D8)
        // and it only ever widens the (conservative) loose box.
        u16 lu16Entity = lrNode.muHeadIndex;
        while (lu16Entity != KU_INVALID_NODE)
        {
            const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
            const CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphereConst(lu16Entity);
            const f32 lfY = lrSphere.mData.mV.y;
            const f32 lfR = lrSphere.mData.mV.w;

            if (lfR > lrNode.GetMaxEntityRadius()) { lrNode.SetMaxEntityRadius(lfR); }

            const f32 lfTop = (lfY + lfR > lrNode.GetMaxY()) ? (lfY + lfR) : lrNode.GetMaxY();
            lrNode.SetMaxY(lfTop + KF_NODE_HEIGHT_OFFSET);
            const f32 lfBot = (lfY - lfR < lrNode.GetMinY()) ? (lfY - lfR) : lrNode.GetMinY();
            lrNode.SetMinY(lfBot - KF_NODE_HEIGHT_OFFSET);

            lrNode.mxNodeEntityFlags |= lrLink.mx32TypeFlags;
            lu16Entity = lrLink.mu16NextEntity;
        }

        mpNodesEntityInfo[lu16NodeIndex].mxSubTreeEntityFlags = lrNode.mxNodeEntityFlags;

        if (lrNode.muFirstChildIndex != KU_INVALID_NODE)
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                const u16 lu16ChildIndex = static_cast<u16>(lrNode.muFirstChildIndex + luChild);
                LooseOctreeNode& lrChild = mpNodes[lu16ChildIndex];

                // Only a FLAGGED child is re-derived; its bounds are folded in either way.
                if ((lrChild.muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    UpdateRecursive(lu16ChildIndex);
                }

                if (lrChild.GetMaxEntityRadius() > lrNode.GetMaxEntityRadius())
                {
                    lrNode.SetMaxEntityRadius(lrChild.GetMaxEntityRadius());
                }
                if (lrChild.GetMinY() < lrNode.GetMinY()) { lrNode.SetMinY(lrChild.GetMinY()); }
                if (lrChild.GetMaxY() > lrNode.GetMaxY()) { lrNode.SetMaxY(lrChild.GetMaxY()); }

                mpNodesEntityInfo[lu16NodeIndex].mxSubTreeEntityFlags |=
                    mpNodesEntityInfo[lu16ChildIndex].mxSubTreeEntityFlags;
            }
        }

        // MaxY still at the seed == the whole sub-tree is empty (the X360's vcmpeqfp.
        // against flt_820F27C0 @0x828B1630).
        if (lrNode.GetMaxY() == KF_LOOSE_OCTREE_MIN_Y)
        {
            lrNode.SetHalfHeight(0.0f);
        }
        else
        {
            lrNode.SetHalfHeight((lrNode.GetMaxY() - lrNode.GetMinY()) * 0.5f);
            lrNode.mPosition.mV.y = (lrNode.GetMaxY() + lrNode.GetMinY()) * 0.5f;
        }

        // The LOOSE horizontal half-extent: an entity is filed by its CENTRE (the XZ
        // containment test uses the strict half base size), so the box has to grow by the
        // largest radius the sub-tree holds for it to contain every sphere.
        lrNode.mParams0.mV.w = lrNode.GetHalfBaseSize() + lrNode.GetMaxEntityRadius();

        lrNode.mHalfDimensions.mV.x = lrNode.mParams0.mV.w;
        lrNode.mHalfDimensions.mV.y = lrNode.mParams1.mV.z;
        lrNode.mHalfDimensions.mV.z = lrNode.mParams0.mV.w;
        lrNode.mHalfDimensions.mV.w = 0.0f;

        lrNode.muFlags &= ~KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
    }

    // ---------------------------------------------------------------------------
    // IndexedLinkList<SpatialPartitionEntity,u16> AddTail / Remove, hoisted out of the
    // three X360 sites that inline them (AddEntityInternal @0x828BB828 / @0x828BBA00,
    // SetEntityRadius @0x828BCD3C / @0x828BCBF8, and the split/merge redistribution).
    // ---------------------------------------------------------------------------
    void LooseOctree::LinkEntityToNode(LooseOctreeNode* lpNode, u16 lu16EntityIndex)
    {
        SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16EntityIndex);
        lrLink.mu16NextEntity = KU_INVALID_NODE;

        if (lpNode->muNumElements == 0)
        {
            lrLink.mu16PrevEntity = KU_INVALID_NODE;
            lpNode->muHeadIndex   = lu16EntityIndex;
            lpNode->muTailIndex   = lu16EntityIndex;
        }
        else
        {
            CGS_ASSERT(lpNode->muNumElements > 0,
                       "To add node to a zero length list call InternalAddFirstNode\n");
            lrLink.mu16PrevEntity = lpNode->muTailIndex;
            GetEntityLink(lpNode->muTailIndex).mu16NextEntity = lu16EntityIndex;
            lpNode->muTailIndex = lu16EntityIndex;
        }
        ++lpNode->muNumElements;
    }

    void LooseOctree::UnlinkEntityFromNode(LooseOctreeNode* lpNode, u16 lu16EntityIndex)
    {
        SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16EntityIndex);

        if (lpNode->muNumElements > 1)
        {
            if (lu16EntityIndex == lpNode->muHeadIndex)
            {
                const u16 lu16Next = lrLink.mu16NextEntity;
                lpNode->muHeadIndex = lu16Next;
                GetEntityLink(lu16Next).mu16PrevEntity = KU_INVALID_NODE;
            }
            else if (lu16EntityIndex == lpNode->muTailIndex)
            {
                const u16 lu16Prev = lrLink.mu16PrevEntity;
                lpNode->muTailIndex = lu16Prev;
                GetEntityLink(lu16Prev).mu16NextEntity = KU_INVALID_NODE;
            }
            else
            {
                GetEntityLink(lrLink.mu16PrevEntity).mu16NextEntity = lrLink.mu16NextEntity;
                GetEntityLink(lrLink.mu16NextEntity).mu16PrevEntity = lrLink.mu16PrevEntity;
            }
            --lpNode->muNumElements;
        }
        else
        {
            CGS_ASSERT(lpNode->muNumElements == 1,
                       "This should only be called to add a node to list when it is zero length\n");
            lpNode->muNumElements = 0;
            lpNode->muHeadIndex   = KU_INVALID_NODE;
            lpNode->muTailIndex   = KU_INVALID_NODE;
        }
        // (The removed element's own next/prev are deliberately left alone, as on the console.)
    }

    // ===========================================================================
    // AddEntityToGraph / AddEntityInternal @ 0x828BB648
    //
    // Descend from the root while the entity's sphere still fits the child it falls in
    // (CalcNextSubNode picks the child; EntityInsideNodeBounds gates the step, and the
    // descent also stops once the entity's DIAMETER exceeds the child's
    // MaxRadiusThreshold -- a large object is filed higher up so the loose bounds of the
    // small cells stay tight), then link it onto that node's intrusive entity list and
    // flag the branch for the bounds update.
    // ===========================================================================
    void LooseOctree::AddEntityToGraph(u16 lu16Id)
    {
        AddEntityInternal(lu16Id);
    }

    void LooseOctree::AddEntityInternal(u16 lu16EntityIndex)
    {
        CGS_ASSERT(lu16EntityIndex < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");
        if (mpNodes == 0 || lu16EntityIndex >= KI_MAX_NUM_ENTITIES)
        {
            return;
        }

        const CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphere(lu16EntityIndex);
        const f32 lfDiameter = lrSphere.mData.mV.w * 2.0f;

        // Descend from the root. Every node on the path takes the NEEDS_UPDATE flag and a
        // sub-tree count bump ON THE WAY DOWN (which is why this never needs
        // FlagBranchForUpdate); the descent stops as soon as the entity's DIAMETER
        // outgrows the node's admissible-size threshold (mParams0.z), or at a leaf.
        u16 lu16NodeIndex = 0;
        mpNodes[0].muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
        ++mpNodes[0].muSubTreeEntityCount;

        while (!(lfDiameter > mpNodes[lu16NodeIndex].GetMaxRadiusThreshold()) &&
               mpNodes[lu16NodeIndex].muFirstChildIndex != KU_INVALID_NODE)
        {
            const LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];
            lu16NodeIndex = static_cast<u16>(
                lrNode.muFirstChildIndex + CalcNextSubNode(&lrNode, Vector4(lrSphere.mData.mV)));

            mpNodes[lu16NodeIndex].muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            ++mpNodes[lu16NodeIndex].muSubTreeEntityCount;
        }

        LinkEntityToNode(&mpNodes[lu16NodeIndex], lu16EntityIndex);
        maEntityInfo[lu16EntityIndex].muSpatialPartitionNodeID = reinterpret_cast<u32>(&mpNodes[lu16NodeIndex]);
    }

    // ===========================================================================
    // RemoveEntityFromGraph / RemoveEntityInternal @ 0x828C9818 / 0x828BB948
    // ===========================================================================
    void LooseOctree::RemoveEntityFromGraph(u16 lu16Id)
    {
        RemoveEntityInternal(lu16Id);
    }

    void LooseOctree::RemoveEntityInternal(u16 lu16EntityIndex)
    {
        CGS_ASSERT(lu16EntityIndex < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");
        if (mpNodes == 0 || lu16EntityIndex >= KI_MAX_NUM_ENTITIES)
        {
            return;
        }

        LooseOctreeNode* lpOwner = reinterpret_cast<LooseOctreeNode*>(maEntityInfo[lu16EntityIndex].muSpatialPartitionNodeID);
        if (lpOwner == 0)
        {
            return;   // not in the graph (already removed, or never added)
        }

        const u16 lu16NodeIndex = GetNodeIndex(lpOwner);
        UnlinkEntityFromNode(lpOwner, lu16EntityIndex);
        maEntityInfo[lu16EntityIndex].muSpatialPartitionNodeID = 0;

        // Walk UP flagging + decrementing (the mirror of the add descent; this is
        // FlagBranchForUpdate with the extra sub-tree count step).
        u16 lu16Walk = lu16NodeIndex;
        for (;;)
        {
            LooseOctreeNode& lrWalk = mpNodes[lu16Walk];
            lrWalk.muFlags |= KU_OCTREE_NODE_FLAG_NEEDS_UPDATE;
            if (lrWalk.muSubTreeEntityCount > 0)
            {
                --lrWalk.muSubTreeEntityCount;
            }
            if (lrWalk.muParentIndex == KU_INVALID_NODE)
            {
                break;
            }
            lu16Walk = lrWalk.muParentIndex;
        }
    }

    // ===========================================================================
    // SetEntityPosition @ 0x828C9820 / SetEntityRadius @ 0x828BC740
    //
    // Update the bounding sphere, then re-file the entity when it no longer fits the
    // node it is in (the X360 re-runs EntityInsideNodeBounds and, when it fails, pulls
    // the entity out and re-descends); otherwise just widen the branch's Y band.
    // ===========================================================================
    void LooseOctree::SetEntityPosition(u16 lu16Id, Vector3 lPosition)
    {
        CGS_ASSERT(lu16Id < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");
        if (mpNodes == 0 || lu16Id >= KI_MAX_NUM_ENTITIES)
        {
            return;
        }

        LooseOctreeNode* lpOwner = reinterpret_cast<LooseOctreeNode*>(maEntityInfo[lu16Id].muSpatialPartitionNodeID);

        // Keep the radius (the X360 vrlimi128 copies lane w of the old sphere).
        CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphere(lu16Id);
        lrSphere.mData.mV.x = lPosition.mV.x;
        lrSphere.mData.mV.y = lPosition.mV.y;
        lrSphere.mData.mV.z = lPosition.mV.z;

        if (lpOwner == 0)
        {
            return;   // not in the graph
        }

        LooseOctreeNode& lrNode = *lpOwner;
        if (!EntityInsideNodeBounds(lu16Id, &lrNode))
        {
            RemoveEntityInternal(lu16Id);
            AddEntityInternal(lu16Id);
            return;
        }

        UpdateNodeYBounds(&lrNode, lu16Id);
    }

    // ===========================================================================
    // SetEntityRadius @ 0x828BC740
    //
    // The resting invariant AddEntityInternal establishes is
    // `node.MaxRadiusThreshold * 0.5 < radius <= node.MaxRadiusThreshold` (a node admits
    // entities whose DIAMETER fits its threshold, and its children admit half that). The
    // body tests exactly that band: inside it the entity stays put and only the bounds
    // need refreshing; outside it the entity walks UP (grown) or DOWN (shrunk) to the
    // node whose band it now belongs in, and is re-filed there.
    // ===========================================================================
    void LooseOctree::SetEntityRadius(u16 lu16Id, f32 lfRadius)
    {
        CGS_ASSERT(lu16Id < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");
        if (mpNodes == 0 || lu16Id >= KI_MAX_NUM_ENTITIES)
        {
            return;
        }

        LooseOctreeNode* lpOldNode = reinterpret_cast<LooseOctreeNode*>(maEntityInfo[lu16Id].muSpatialPartitionNodeID);
        if (lpOldNode == 0)
        {
            GetEntityBoundingSphere(lu16Id).mData.mV.w = lfRadius;
            return;   // not in the graph
        }

        CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphere(lu16Id);
        const f32 lfOldRadius = lrSphere.mData.mV.w;

        // Still inside this node's admissible band -> stay put.
        if (!(lfRadius > lpOldNode->GetMaxRadiusThreshold()) &&
            !(lpOldNode->GetMaxRadiusThreshold() * 0.5f >= lfRadius))
        {
            lrSphere.mData.mV.w = lfRadius;
            if (lfRadius > lpOldNode->GetMaxEntityRadius())
            {
                FlagBranchForUpdate(lpOldNode);
            }
            else
            {
                UpdateNodeYBounds(lpOldNode, lu16Id);
            }
            return;
        }

        LooseOctreeNode* lpNewNode = lpOldNode;
        if (lfRadius > lfOldRadius)
        {
            // GROW: climb until the node admits it, dropping the sub-tree count of every
            // node LEFT behind.
            while (lfRadius > lpNewNode->GetMaxRadiusThreshold())
            {
                if (lpNewNode == mpRootNode)
                {
                    break;
                }
                if (lpNewNode->muSubTreeEntityCount > 0) { --lpNewNode->muSubTreeEntityCount; }
                CGS_ASSERT_STREAM_AT(lpNewNode->muParentIndex != KU_INVALID_NODE, "Node has no parent\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 1065);
                if (lpNewNode->muParentIndex == KU_INVALID_NODE) { break; }
                lpNewNode = &mpNodes[lpNewNode->muParentIndex];
            }
            FlagBranchForUpdate(lpOldNode);
        }
        else
        {
            // SHRINK: descend while the child band still fits, bumping the count of every
            // node ENTERED.
            while (lpNewNode->GetMaxRadiusThreshold() * 0.5f >= lfRadius)
            {
                if (lpNewNode->muFirstChildIndex == KU_INVALID_NODE)
                {
                    break;
                }
                lpNewNode = &mpNodes[lpNewNode->muFirstChildIndex +
                                     CalcNextSubNode(lpNewNode, Vector4(lrSphere.mData.mV))];
                ++lpNewNode->muSubTreeEntityCount;
            }
            FlagBranchForUpdate(lpNewNode);
        }

        if (lpNewNode != lpOldNode)
        {
            UnlinkEntityFromNode(lpOldNode, lu16Id);
            LinkEntityToNode(lpNewNode, lu16Id);
            CGS_ASSERT_AT(lpNewNode != 0, "lpNode", CGS_ARTIST_FILE_CGSLOOSEOCTREE_H, 721);
            maEntityInfo[lu16Id].muSpatialPartitionNodeID = reinterpret_cast<u32>(lpNewNode);
        }

        lrSphere.mData.mV.w = lfRadius;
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
    void LooseOctree::AdaptiveDepthUpdateRemoveNodesRecursive(u16 lu16NodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[lu16NodeIndex];

        if (static_cast<s32>(mFreeNodeGroupPool.GetNumUsed()) == miNumStaticNodes || !lpNode->HasChildren())
        {
            return;
        }

        const u32 luChildDepth = luDepth + 1;
        if (luChildDepth < muDepth || lpNode->muSubTreeEntityCount > muAdaptiveNodeSplitThreshold)
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                const u16 lu16ChildIndex = static_cast<u16>(lpNode->GetFirstChildIndex() + luChild);
                if ((mpNodes[lu16ChildIndex].muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    AdaptiveDepthUpdateRemoveNodesRecursive(lu16ChildIndex, luChildDepth);
                }
            }
            return;
        }

        MergeSubTreeRecursive(lu16NodeIndex, lpNode, luChildDepth);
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
    void LooseOctree::AdaptiveDepthUpdateAddNodesRecursive(u16 lu16NodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[lu16NodeIndex];

        if (mFreeNodeGroupPool.GetNumFree() == 0 || luDepth >= muAdaptiveMaxDepth - 1)
        {
            return;
        }

        if (lpNode->HasChildren())
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                const u16 lu16ChildIndex = static_cast<u16>(lpNode->GetFirstChildIndex() + luChild);
                const LooseOctreeNode& lrChild = mpNodes[lu16ChildIndex];
                if (lrChild.muSubTreeEntityCount > muAdaptiveNodeSplitThreshold &&
                    (lrChild.muFlags & KU_OCTREE_NODE_FLAG_NEEDS_UPDATE) != 0)
                {
                    AdaptiveDepthUpdateAddNodesRecursive(lu16ChildIndex, luDepth + 1);
                }
            }
            return;
        }

        CGS_ASSERT_AT(lpNode->CountElements() > muAdaptiveNodeSplitThreshold,
                   "(uint32_t)lpNode->mEntityList.CountElements() > muAdaptiveNodeSplitThreshold", CGS_ARTIST_LOOSE_OCTREE_FILE, 814);
        CGS_ASSERT_AT(mFreeNodeGroupPool.GetNumFree() > 0, "mFreeNodeGroupPool.GetNumFree() > 0", CGS_ARTIST_LOOSE_OCTREE_FILE, 815);
        CGS_ASSERT_AT(luDepth >= muDepth - 1, "luDepth >= muDepth-1", CGS_ARTIST_LOOSE_OCTREE_FILE, 816);

        SplitAndPropogateRecursive(lu16NodeIndex, luDepth);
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
    void LooseOctree::SplitAndPropogateRecursive(u16 lu16NodeIndex, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[lu16NodeIndex];

        LooseOctreeNodeAllocation* lpAllocation = mFreeNodeGroupPool.Pop();
        CGS_ASSERT_STREAM_AT(lpAllocation != 0, "Failed to allocate child nodes\n", CGS_ARTIST_LOOSE_OCTREE_FILE, 844);
        lpNode->SetFirstChildIndex(lpAllocation->muFirstChildIndex);

        const u16 lu16FirstChild = lpAllocation->muFirstChildIndex;
        const f32 lfSize         = lpNode->GetHalfBaseSize() * 2.0f;
        for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
        {
            LooseOctreeNode* lpChild = &mpNodes[lu16FirstChild + luChild];
            lpChild->SetFirstChildIndex(KU_INVALID_NODE);
            lpChild->SetParentIndex(GetNodeIndex(lpNode));
            PrepareRecursive(static_cast<u16>(lpNode->GetFirstChildIndex() + luChild),
                             LooseOctreeChildPosition(lpNode->mPosition, luChild, lfSize), lpNode->GetHalfBaseSize());
        }

        const f32 lfChildMaxRadius = lpNode->GetMaxRadiusThreshold() * 0.5f;
        if (static_cast<s32>(lpNode->CountElements()) > 0)
        {
            u16 lu16Entity = lpNode->muHeadIndex;
            for (;;)
            {
                const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
                const u16 lu16Next = lrLink.mu16NextEntity;

                const u16 lu16EntityIndex = CalcEntityIndex(lrLink);
                const CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphere(lu16EntityIndex);
                if (lfChildMaxRadius >= lrSphere.mData.mV.w)
                {
                    LooseOctreeNode* lpChild = &mpNodes[lpNode->GetFirstChildIndex() +
                                                        CalcNextSubNode(lpNode, Vector4(lrSphere.mData.mV))];
                    UnlinkEntityFromNode(lpNode, lu16EntityIndex);
                    LinkEntityToNode(lpChild, lu16EntityIndex);
                    CGS_ASSERT(lpChild != 0, "lpNode");
                    maEntityInfo[lu16EntityIndex].muSpatialPartitionNodeID = reinterpret_cast<u32>(lpChild);
                    ++lpChild->muSubTreeEntityCount;
                    FlagBranchForUpdate(lpChild);
                }

                if (lu16Next == KU_INVALID_ENTITY_LINK)
                {
                    break;
                }
                lu16Entity = lu16Next;
            }
        }

        if (luDepth < muAdaptiveMaxDepth - 1)
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                if (mpNodes[lu16FirstChild + luChild].muSubTreeEntityCount > muAdaptiveNodeSplitThreshold &&
                    mFreeNodeGroupPool.GetNumFree() != 0)
                {
                    SplitAndPropogateRecursive(static_cast<u16>(lu16FirstChild + luChild), luDepth + 1);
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
    void LooseOctree::MergeSubTreeRecursive(u16 lu16NodeIndex, LooseOctreeNode* lpTargetNode, u32 luDepth)
    {
        LooseOctreeNode* lpNode = &mpNodes[lu16NodeIndex];

        if (lpNode != lpTargetNode && static_cast<s32>(lpNode->CountElements()) > 0)
        {
            u16 lu16Entity = lpNode->muHeadIndex;
            for (;;)
            {
                const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
                const u16 lu16Next = lrLink.mu16NextEntity;

                const u16 lu16EntityIndex = CalcEntityIndex(lrLink);
                CGS_ASSERT_AT(lpTargetNode != 0, "lpNode", CGS_ARTIST_FILE_CGSLOOSEOCTREE_H, 721);
                maEntityInfo[lu16EntityIndex].muSpatialPartitionNodeID = reinterpret_cast<u32>(lpTargetNode);
                UnlinkEntityFromNode(lpNode, lu16EntityIndex);
                LinkEntityToNode(lpTargetNode, lu16EntityIndex);

                if (lu16Next == KU_INVALID_ENTITY_LINK)
                {
                    break;
                }
                lu16Entity = lu16Next;
            }
        }

        if (lpNode->HasChildren())
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                MergeSubTreeRecursive(static_cast<u16>(lpNode->GetFirstChildIndex() + luChild), lpTargetNode,
                                      luDepth + 1);
            }
            mFreeNodeGroupPool.PushIndex(
                static_cast<u16>((static_cast<s32>(lpNode->GetFirstChildIndex()) - 1) / static_cast<s32>(KU_NUM_SUBNODES)));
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
            maFrustumTestJobData[luI].mpEntityArray = &maEntityLinks[0];
            maFrustumTestJobData[luI].mpEntityBoundingSphereArray = &maEntityBoundingSpheres[0];
            maFrustumTestJobData[luI].muNumNodes = static_cast<u32>(mFreeNodeGroupPool.GetPoolSize()) << 2;
            maFrustumTestJobData[luI].muNumEntities = KI_MAX_NUM_ENTITIES;
            maFrustumTestJobData[luI].mpResultBuffer = &maJobResultBuffers[luI];
            maFrustumTestJobData[luI].muMaxNumResults = KU_JOB_RESULT_BUFFER_SIZE;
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
    // FrustumTest @ 0x828D0270 -- the synchronous coarse frustum query.
    //
    // ARTIST copies the 128-byte frustum, initializes the flags/result/node-count tail of its
    // recursive parameter block, walks from root node zero, then returns whether the caller's
    // batch recorded any attempted results. The mounted FrustumTestVpRecursive walker has the
    // same tree, leaf, and trivial-accept flow as ARTIST FrustumTestRecursive @0x828CA9D0; its
    // FrustumTestParams keeps the named host representation and caches the same eight planes.
    // ===========================================================================
    bool LooseOctree::FrustumTest(u32 lx32EntityTypeMask,
                                  const CgsGeometric::Frustum& lrFrustum,
                                  CoarseQueryResultBuffer<16384>* lpResultBuffer)
    {
        CgsGeometric::Frustum lFrustum = lrFrustum;

        FrustumTestParams lParams;
        lParams.mpFrustum          = &lFrustum;
        lParams.mx32EntityTypeMask = lx32EntityTypeMask;
        lParams.mpResultBuffer     = lpResultBuffer;
        lParams.mpJobResultBuffer  = 0;
        lParams.muNumNodesVisited  = 0;
        lParams.CachePlanes();

        FrustumTestVpRecursive(0, &lParams);

        return lpResultBuffer->GetNumResultsAttempted() > 0;
    }

    // ===========================================================================
    // FrustumTestVp @ 0x828CA7F8 -- the synchronous view-projection frustum query
    // (the non-job entry point; same traversal, results straight into the caller's
    // CoarseQueryResultBuffer).
    // ===========================================================================
    bool LooseOctree::FrustumTestVp(u32 lx32EntityTypeMask,
                                    const CgsGeometric::Frustum& lrFrustum,
                                    const Matrix44& /*lrViewProjection*/,
                                    CoarseQueryResultBuffer<16384>* lpResultBuffer)
    {
        FrustumTestParams lParams;
        lParams.mpFrustum          = &lrFrustum;
        lParams.mx32EntityTypeMask = lx32EntityTypeMask;
        lParams.mpResultBuffer     = lpResultBuffer;
        lParams.mpJobResultBuffer  = 0;
        lParams.muNumNodesVisited  = 0;
        lParams.CachePlanes();

        FrustumTestVpRecursive(0, &lParams);

        return lpResultBuffer->GetNumResultsAttempted() > 0;
    }

    // ===========================================================================
    // FrustumTestEntities -- the NARROWING frustum query.
    //
    // Handed an explicit run of entity indices (an earlier query's published results)
    // rather than a tree root, it re-runs only the per-entity accept test on them:
    // no node classification, no traversal, no recursion. Every survivor was already
    // in the run it was given, so the answer is always a subset of that run.
    //
    // Store for store this is the leaf of the tree walk with the chain link replaced
    // by an array index -- the same type-flag gate on the entity's link, the same
    // eight-lane SoA plane batch against the entity's bounding sphere, the same
    // PushResult on accept. The tree walk's node counter is NOT touched: nothing here
    // visits a node.
    // ===========================================================================
    void LooseOctree::FrustumTestEntities(const CgsGeometric::Frustum& lrFrustum,
                                          u32 lx32EntityTypeMask,
                                          const u16* lpu16Entities, s32 liNumEntities,
                                          CoarseQueryResultBuffer<16384>* lpResultBuffer)
    {
        if (liNumEntities == 0)
        {
            return;
        }

        // The console copies the eight swizzled planes into its frame once, before the
        // loop, and keeps them in registers for its whole length.
        FrustumTestParams lParams;
        lParams.mpFrustum          = &lrFrustum;
        lParams.mx32EntityTypeMask = lx32EntityTypeMask;
        lParams.mpResultBuffer     = lpResultBuffer;
        lParams.mpJobResultBuffer  = 0;
        lParams.muNumNodesVisited  = 0;
        lParams.CachePlanes();

        for (s32 liEntity = 0; liEntity < liNumEntities; ++liEntity)
        {
            const u16 lu16Entity = lpu16Entities[liEntity];

            CGS_ASSERT(lu16Entity < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");

            const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
            if ((lrLink.mx32TypeFlags & lx32EntityTypeMask) == 0)
            {
                continue;
            }

            CGS_ASSERT(lu16Entity < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");

            const Vector3Plus& lrSphere =
                GetEntityBoundingSphereConst(lu16Entity).mData;
            const f32 lfCx = lrSphere.mV.x, lfCy = lrSphere.mV.y;
            const f32 lfCz = lrSphere.mV.z, lfR  = lrSphere.mV.w;

            bool lbInside = true;
            for (u32 luPlane = 0; luPlane < 8; ++luPlane)
            {
                if (lParams.maNx[luPlane] * lfCx + lParams.maNy[luPlane] * lfCy
                    + lParams.maNz[luPlane] * lfCz - lParams.maD[luPlane] > lfR)
                {
                    lbInside = false;
                    break;
                }
            }

            if (lbInside)
            {
                lpResultBuffer->PushResult(lu16Entity);
            }
        }
    }

    // ===========================================================================
    // FrustumTestVpRecursive @ 0x828BDC38 (== FrustumTestRecursive @0x828CA9D0's shape)
    //
    //   ++muNumNodesVisited
    //   if (node->muSubTreeEntityCount >= 4 || node has children)
    //       e = NodeInsideFrustum(node)
    //       if (e == 1) { TrivialAcceptRecursive(node); return; }   // fully inside
    //       if (e != 2) return;                                      // fully outside
    //   test this node's own entities
    //   for each of the FOUR children whose sub-tree type mask intersects the query
    //       recurse
    // (The node test is skipped for a tiny leaf: testing the box costs more than
    // testing its three-or-fewer spheres.)
    // ===========================================================================
    void LooseOctree::FrustumTestVpRecursive(u16 lu16NodeIndex, FrustumTestParams* lpParams)
    {
        ++lpParams->muNumNodesVisited;

        LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];

        if (lrNode.muSubTreeEntityCount >= 4 || lrNode.muFirstChildIndex != KU_INVALID_NODE)
        {
            const IntersectionResult leResult = NodeInsideFrustum(&lrNode, lpParams->mpFrustum);
            if (leResult == E_INTERSECTIONRESULT_INSIDE)
            {
                TrivialAcceptRecursive(lu16NodeIndex, lpParams);
                return;
            }
            if (leResult == E_INTERSECTIONRESULT_OUTSIDE)
            {
                return;
            }
        }

        if (lrNode.muNumElements > 0)
        {
            TestNodeEntities(lrNode.muHeadIndex, lpParams);
        }

        if (lrNode.muFirstChildIndex != KU_INVALID_NODE)
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                const u16 lu16ChildIndex = static_cast<u16>(lrNode.muFirstChildIndex + luChild);
                if ((lpParams->mx32EntityTypeMask &
                     mpNodesEntityInfo[lu16ChildIndex].mxSubTreeEntityFlags) != 0)
                {
                    FrustumTestVpRecursive(lu16ChildIndex, lpParams);
                }
            }
        }
    }

    // ===========================================================================
    // TrivialAcceptRecursive @ 0x828B1B50 -- the same walk with no frustum test: the
    // node's loose bounds are entirely inside the frustum, so every entity it holds is
    // too. Gated per child on the sub-tree type mask exactly as the tested walk is.
    // ===========================================================================
    void LooseOctree::TrivialAcceptRecursive(u16 lu16NodeIndex, FrustumTestParams* lpParams)
    {
        LooseOctreeNode& lrNode = mpNodes[lu16NodeIndex];

        u16 lu16Entity = lrNode.muHeadIndex;
        while (lu16Entity != KU_INVALID_NODE)
        {
            const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
            if ((lrLink.mx32TypeFlags & lpParams->mx32EntityTypeMask) != 0)
            {
                PushCoarseResult(lpParams, lu16Entity);
            }
            lu16Entity = lrLink.mu16NextEntity;
        }

        if (lrNode.muFirstChildIndex != KU_INVALID_NODE)
        {
            for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
            {
                const u16 lu16ChildIndex = static_cast<u16>(lrNode.muFirstChildIndex + luChild);
                if ((lpParams->mx32EntityTypeMask &
                     mpNodesEntityInfo[lu16ChildIndex].mxSubTreeEntityFlags) != 0)
                {
                    TrivialAcceptRecursive(lu16ChildIndex, lpParams);
                }
            }
        }
    }

    // ===========================================================================
    // TestNodeEntities -- the leaf accept loop the walkers share.
    //
    // Per entity in the node's chain:
    //   * skip unless (maEntityLinks[i].mx32TypeFlags & queryMask) -- the FIRST word of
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

            const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Entity);
            if ((lrLink.mx32TypeFlags & lpParams->mx32EntityTypeMask) != 0)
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

            lu16Entity = lrLink.mu16NextEntity;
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
            if ((lrNode.mxNodeEntityFlags & lpParams->mx32EntityTypeFlags) != 0 &&
                static_cast<s32>(lrNode.muNumElements) > 0)
            {
                const SpatialPartitionEntityLink* lpListNode = lrNode.mpListElements + lrNode.muHeadIndex;
                while (lpListNode)
                {
                    if ((lpListNode->mx32TypeFlags & lpParams->mx32EntityTypeFlags) != 0)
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
                    const u16 lu16Next = lpListNode->mu16NextEntity;
                    if (lu16Next == KU_INVALID_ENTITY_LINK)
                        break;
                    lpListNode = lrNode.mpListElements + lu16Next;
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
// The tree's PerfMonCpu::StartMonitor/StopMonitor no-op on an invalid handle, so the
// unregistered (-1) monitor is inert exactly as an unregistered console monitor would be.
// =============================================================================

namespace CgsSceneManager
{
    // DWARF CgsLooseOctree.h:120 / X360 dword_82F33F20 -- not yet registered by the tree's
    // Construct (see the header note); -1 == invalid handle.
    s32 LooseOctree::_miVPLineTestPerfMon = -1;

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

    namespace
    {
        // X360 flt_82002540 (read from the image: 0x38D1B717 == 1.0e-4f). LineTestOptimized's shortest
        // walked segment, and the radius of the sphere query that answers anything shorter.
        const f32 KF_LINE_TEST_MIN_LENGTH = 1.0e-4f;

        // X360 flt_820F5E68 (0x33D6BF95 == 1.0e-7f). A direction lane whose |d| is below this takes the
        // refined 1/eps as its reciprocal instead of 1/d.
        const f32 KF_LINE_RECIPROCAL_EPSILON = 1.0e-7f;

        // ARTIST uses native vector dot, estimate and fused refinement instructions.
        inline f32 LineDot3(f32 lfX, f32 lfY, f32 lfZ)
        {
            const __vector4 lvDelta = { lfX, lfY, lfZ, 0.0f };
            return __vmsum3fp(lvDelta, lvDelta).x;
        }

        inline f32 NewtonRaphsonReciprocalSqrt2(f32 lfValue)
        {
            const __vector4 lvValue = { lfValue, lfValue, lfValue, lfValue };
            const __vector4 lvHalf = { 0.5f, 0.5f, 0.5f, 0.5f };
            const __vector4 lvOne = { 1.0f, 1.0f, 1.0f, 1.0f };
            __vector4 lvEstimate = __vrsqrtefp(lvValue);
            for (s32 liStep = 0; liStep < 2; ++liStep)
            {
                const __vector4 lvSquare = __vmulfp(lvEstimate, lvEstimate);
                const __vector4 lvScaled = __vmulfp(lvEstimate, lvHalf);
                lvEstimate = __vmaddfp(lvScaled, __vnmsubfp(lvValue, lvSquare, lvOne), lvEstimate);
            }
            return lvEstimate.x;
        }

        inline f32 NewtonRaphsonReciprocal2(f32 lfValue)
        {
            const __vector4 lvValue = { lfValue, lfValue, lfValue, lfValue };
            const __vector4 lvOne = { 1.0f, 1.0f, 1.0f, 1.0f };
            __vector4 lvEstimate = __vrefp(lvValue);
            for (s32 liStep = 0; liStep < 2; ++liStep)
            {
                lvEstimate = __vmaddfp(lvEstimate, __vnmsubfp(lvEstimate, lvValue, lvOne), lvEstimate);
            }
            return lvEstimate.x;
        }

        // A VMX compare-result lane reads as set when it is not +0.0 -- the console's
        // `vspltw ; vcmpeqfp128. lane, 0.0` skip, which for an all-ones / zero mask is the bit test.
        inline bool Mask4LaneSet(const rw::math::vpu::Mask4& lrMask, u32 luLane)
        {
            u32 luBits;
            std::memcpy(&luBits, &(&lrMask.mV.x)[luLane], sizeof(u32));
            return luBits != 0u;
        }
    }

    // @ 0x828CA5F8 -- LineTestOptimized (DWARF CgsLooseOctree.h:328, 128 insns).
    //
    // Builds the walk's parameter block on the stack (sp+0x70, SpatialPartition::
    // LineTestRecursiveFuncParams) and runs the root:
    //   0x828CA640  +0x00 mLineStart = v1                0x828CA658  +0x10 mLineEnd = v2
    //   0x828CA65C  +0x50 flags = r4                     0x828CA660  +0x54 result buffer = r5
    //   0x828CA60C  d = end - start (vsubfp)
    //   0x828CA674  len2 = vmsum3fp128(d, d)             0x828CA678..0x828CA6A0  len = len2 * rsqrt(len2)
    //   0x828CA67C / 0x828CA6A4  len = 0 where len2 == 0 (vcmpeqfp 0 ; vsel)
    //   0x828CA6A8  +0x40 mfLineLength = len (every lane)
    //   0x828CA6AC  `vcmpgtfp. len, 1e-4` -- NOT all lanes greater: answer as SphereTest(flags, start,
    //               1e-4, buffer) through the vtable (+0x14, slot 5; f1 = flt_82002540 still) and return
    //               its answer (0x828CA7D0).
    //   0x828CA6CC..0x828CA74C  +0x20 mLineDirection = d * NR2(1/len)
    //   0x828CA6F0..0x828CA768  +0x30 mLineReciprocal, per lane: (d > -eps) & !(d >= eps) ? NR2(1/eps)
    //               : NR2(1/d) (vcmpgtfp against eps ^ 0x80000000, vnot(vcmpgefp), vsel), both x 1.0
    //   0x828CA75C  r4 = mpRootNode (+0x446A0); TestLineAgainstNodeBoundingBox(root, &params)
    //   0x828CA78C  on a hit, LineTestRecursive(0, &params)
    //   0x828CA794  return GetNumResultsAttempted() > 0
    // Every lane is computed, as the console does; the walk reads x/y/z (and the length splat).
    bool LooseOctree::LineTestOptimized(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                                        CoarseQueryResultBuffer<16384>* lpResultBufferOut)
    {
        SpatialPartition::LineTestRecursiveFuncParams lParams;
        lParams.mLineStart          = lLineStart;
        lParams.mLineEnd            = lLineEnd;
        lParams.mx32EntityTypeFlags = lx32EntityTypeFlags;
        lParams.mpResultBufferOut   = lpResultBufferOut;

        const f32 lafDelta[4] = { lLineEnd.mV.x - lLineStart.mV.x, lLineEnd.mV.y - lLineStart.mV.y,
                                  lLineEnd.mV.z - lLineStart.mV.z, lLineEnd.mV.w - lLineStart.mV.w };

        const f32 lfLength2 = LineDot3(lafDelta[0], lafDelta[1], lafDelta[2]);       // vmsum3fp128 (rule 1)
        const f32 lfLength  = (lfLength2 == 0.0f)
                            ? 0.0f                                                    // vsel on len2 == 0
                            : lfLength2 * NewtonRaphsonReciprocalSqrt2(lfLength2);
        lParams.mfLineLength.mV.x = lfLength;
        lParams.mfLineLength.mV.y = lfLength;
        lParams.mfLineLength.mV.z = lfLength;
        lParams.mfLineLength.mV.w = lfLength;

        if (!(lfLength > KF_LINE_TEST_MIN_LENGTH))
        {
            const bool lbSphereAnswer =
                SphereTest(lx32EntityTypeFlags, lLineStart, KF_LINE_TEST_MIN_LENGTH, lpResultBufferOut);
            return lbSphereAnswer;
        }

        const f32 lfInverseLength     = NewtonRaphsonReciprocal2(lfLength);
        const f32 lfEpsilonReciprocal = NewtonRaphsonReciprocal2(KF_LINE_RECIPROCAL_EPSILON) * 1.0f;

        f32* const lpfDirection  = &lParams.mLineDirection.mV.x;
        f32* const lpfReciprocal = &lParams.mLineReciprocal.mV.x;
        for (s32 liLane = 0; liLane < 4; ++liLane)
        {
            const f32  lfDelta = lafDelta[liLane];
            const bool lbTiny  = (lfDelta > -KF_LINE_RECIPROCAL_EPSILON) && !(lfDelta >= KF_LINE_RECIPROCAL_EPSILON);
            lpfDirection[liLane]  = lfInverseLength * lfDelta;
            lpfReciprocal[liLane] = lbTiny ? lfEpsilonReciprocal : NewtonRaphsonReciprocal2(lfDelta) * 1.0f;
        }

        const bool lbRootCrossed = TestLineAgainstNodeBoundingBox(mpRootNode, &lParams);
        if (lbRootCrossed)
        {
            LineTestRecursive(0, &lParams);
        }
        return lpResultBufferOut->GetNumResultsAttempted() > 0;
    }

    // @ 0x828BCF50 -- LineTestRecursive (DWARF CgsLooseOctree.cpp:1654, const, 731 insns).
    //
    // ONE NODE'S OWN ENTITIES (0x828BCF7C..0x828BD4F0), when the node's type mask meets the query's:
    //   the chain is walked muNumElements times from muHeadIndex (0x828BCFEC..0x828BD328); an entity
    //   whose link mask meets the query's is filed into a four-slot batch -- its index recovered from
    //   the link address (CalcEntityIndex, "luIndex < (uint32_t)KI_MAX_NUM_ENTITIES",
    //   CgsSpatialPartition.h:417) and its bounding sphere copied in (GetEntityBoundingSphere,
    //   "lu16Index < KI_MAX_NUM_ENTITIES", :400);
    //   a FULL batch runs TestLineSphere4 (:172) at once and pushes the hit lanes 0..3 in order
    //   (0x828BD23C..0x828BD2D4), then starts a new batch;
    //   a partial batch left at the end runs the :305 twin into a 16-byte-aligned stack array and
    //   pushes its first `count` hit lanes in order (0x828BD4C0..0x828BD4F0).
    // THE FOUR CHILDREN (0x828BD4F4..0x828BDAA4), when the node has any: a child whose sub-tree type
    //   mask meets the query's gets its box, centre -/+ {HalfSize, HalfHeight, HalfSize, HalfSize}
    //   (mParams0.w / mParams1.z, merged by vperm unk_82CDA350 + vrlimi128), and its enable lane
    //   (vrlimi128 into v124); the others keep the parking box {0 .. 1} (0x828BD54C) and a zero lane.
    //   One TestLineBoundingBoxAgainstAxisAlignedBox4 against the start and reciprocal, ANDed with the
    //   enable lanes (vand128 v127, v0, v124), then a recursion into each set lane in child order.
    void LooseOctree::LineTestRecursive(u16 lu16NodeIndex,
                                        const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const
    {
        const LooseOctreeNode&          lrNode         = mpNodes[lu16NodeIndex];
        CoarseQueryResultBuffer<16384>* lpResultBuffer = lpParams->mpResultBufferOut;

        if ((lrNode.mxNodeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
        {
            const s32 liNumElements = static_cast<s32>(lrNode.muNumElements);           // cmpwi (signed)
            if (liNumElements > 0)
            {
                CGS_ALIGN(16) CgsGeometric::Sphere laBatch[4] = {};                           // sp+0xD0
                u16 lau16BatchEntities[4] = { 0, 0, 0, 0 };                                // sp+0x60
                s32 liBatchCount = 0;

                u16 lu16Link = lrNode.muHeadIndex;
                // The count is trusted, as on the console: the chain is walked muNumElements times, and its
                // next-link step (0x828BD300..0x828BD31C) turns an end-of-chain 0xFFFF into a null link that the
                // next pass would dereference. REMOVED 2026-09-25 (REVIEW-J on 335639ce): an invented NOT-X360
                // guard stood here (stop + assert on a 0xFFFF link). MEASURED never taken with a default-off
                // counter (BRN_OCTREE_CHAIN_DIAG, not kept) on the camera closure's line walk: sweep cell
                // fxfu_chainguard_h225_s60_r1 (>= 100 chains, 336000 links) and organic run fxfu_chainguard_organic
                // 20260925_195356 (>= 100 chains, 170152 links), both exe 340af252 with BRN_FXD2_SCENEQUERY=1 --
                // 0 guard hits.
                for (u32 luRemaining = static_cast<u32>(liNumElements); luRemaining != 0; --luRemaining)
                {
                    const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Link);
                    if ((lpParams->mx32EntityTypeFlags & lrLink.mx32TypeFlags) != 0)
                    {
                        const u16 lu16Entity = CalcEntityIndex(lrLink);
                        lau16BatchEntities[liBatchCount] = lu16Entity;
                        laBatch[liBatchCount]            = GetEntityBoundingSphereConst(lu16Entity);
                        ++liBatchCount;

                        if (liBatchCount == 4)
                        {
                            const rw::math::vpu::Mask4 lHits = CgsGeometric::TestLineSphere4(
                                laBatch[0], laBatch[1], laBatch[2], laBatch[3],
                                lpParams->mLineStart, lpParams->mLineDirection, lpParams->mfLineLength);
                            for (u32 luLane = 0; luLane < 4; ++luLane)
                            {
                                if (Mask4LaneSet(lHits, luLane))
                                {
                                    lpResultBuffer->PushResult(lau16BatchEntities[luLane]);
                                }
                            }
                            liBatchCount = 0;
                        }
                    }
                    lu16Link = lrLink.mu16NextEntity;
                }

                if (liBatchCount > 0)
                {
                    CGS_ALIGN(16) s32 laiResults[4];
                    CgsGeometric::TestLineSphere4(laBatch[0], laBatch[1], laBatch[2], laBatch[3],
                                                  lpParams->mLineStart, lpParams->mLineDirection,
                                                  lpParams->mfLineLength, laiResults);
                    for (s32 liLane = 0; liLane < liBatchCount; ++liLane)
                    {
                        if (laiResults[liLane] != 0)
                        {
                            lpResultBuffer->PushResult(lau16BatchEntities[liLane]);
                        }
                    }
                }
            }
        }

        const u16 lu16FirstChild = lrNode.muFirstChildIndex;
        if (lu16FirstChild == KU_INVALID_NODE)
        {
            return;
        }

        CgsGeometric::AxisAlignedBox laChildBoxes[KU_NUM_SUBNODES];
        bool                         labEnabled[KU_NUM_SUBNODES];
        for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
        {
            CgsGeometric::AxisAlignedBox& lrBox = laChildBoxes[luChild];
            lrBox.mMin.mV.x = lrBox.mMin.mV.y = lrBox.mMin.mV.z = lrBox.mMin.mV.w = 0.0f;           // v126
            lrBox.mMax.mV.x = lrBox.mMax.mV.y = lrBox.mMax.mV.z = lrBox.mMax.mV.w = 1.0f;           // v125
            labEnabled[luChild] = false;

            const u16 lu16Child = static_cast<u16>(lu16FirstChild + luChild);
            if ((mpNodesEntityInfo[lu16Child].mxSubTreeEntityFlags & lpParams->mx32EntityTypeFlags) != 0)
            {
                const LooseOctreeNode& lrChild = mpNodes[lu16Child];
                const f32 lfHalfSize   = lrChild.GetHalfSize();
                const f32 lfHalfHeight = lrChild.GetHalfHeight();
                lrBox.mMin.mV.x = lrChild.mPosition.mV.x - lfHalfSize;
                lrBox.mMin.mV.y = lrChild.mPosition.mV.y - lfHalfHeight;
                lrBox.mMin.mV.z = lrChild.mPosition.mV.z - lfHalfSize;
                lrBox.mMin.mV.w = lrChild.mPosition.mV.w - lfHalfSize;
                lrBox.mMax.mV.x = lrChild.mPosition.mV.x + lfHalfSize;
                lrBox.mMax.mV.y = lrChild.mPosition.mV.y + lfHalfHeight;
                lrBox.mMax.mV.z = lrChild.mPosition.mV.z + lfHalfSize;
                lrBox.mMax.mV.w = lrChild.mPosition.mV.w + lfHalfSize;
                labEnabled[luChild] = true;
            }
        }

        const rw::math::vpu::Mask4 lCrossed = CgsGeometric::TestLineBoundingBoxAgainstAxisAlignedBox4(
            laChildBoxes[0], laChildBoxes[1], laChildBoxes[2], laChildBoxes[3],
            lpParams->mLineStart, lpParams->mLineEnd, lpParams->mLineReciprocal);

        for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)
        {
            if (labEnabled[luChild] && Mask4LaneSet(lCrossed, luChild))
            {
                LineTestRecursive(static_cast<u16>(lu16FirstChild + luChild), lpParams);
            }
        }
    }

    // =============================================================================================================
    // THE VOLUME WALK (2026-09-25, crash parity FX-FOLLOWUPS item 2) -- the entity arm of the scene manager's
    // volume tests: which entities' bounding spheres does a caller's rwcollision volume intersect? The narrow
    // test is the octree's own VolumeVolumeQuery (built by Construct in macVolumeVolumeQueryBuffer) run with the
    // caller's volume as its single input and the octree's moving BoxVolume / SphereVolume as its query volume.
    // =============================================================================================================

    // DWARF CgsLooseOctree.cpp:126 / X360 dword_82F33F40 ("Octree Volume Test") -- not registered by the tree's
    // Construct yet (the header note), so -1 == invalid handle and both PerfMonCpu calls are inert.
    s32 LooseOctree::_miVolumeTestPerfMon = -1;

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

    namespace
    {
        // The nine stores VolumeTestRecursive primes the octree's volume query with before each test (the node:
        // 0x828BDF00..0x828BDF20; each entity: 0x828BE030..0x828BE050, the same nine): the caller's volume is
        // the single INPUT -- the parameter block's own address is the one-entry input-volume array and
        // &mpTransform the one-entry matrix array -- and the octree's moving box / sphere is the QUERY volume.
        // The rw::collision::Volume -> rw::collision::Volume step is the one DWARF volume.h:39 makes (the same cast
        // OverlapCullingModule::DoPairQuery and CgsVolumeManager.cpp:212 make).
        void PrimeOctreeVolumeQuery(rw::collision::VolumeVolumeQuery* lpQuery,
                                    SpatialPartition::VolumeTestRecursiveFuncParams* lpParams,
                                    const rw::collision::Volume* lpQueryVolume,
                                    const Matrix44Affine* lpQueryTransform)
        {
            lpQuery->m_padding         = 0.0f;                                        // +0x14 (flt_82001CC0)
            lpQuery->m_inputVols       =
                reinterpret_cast<const rw::collision::Volume**>(&lpParams->mpVolume);  // +0x00
            lpQuery->m_inputMats       = &lpParams->mpTransform;                      // +0x04
            lpQuery->m_numInputs       = 1;                                           // +0x08
            lpQuery->m_currInput       = 0;                                           // +0x0C
            lpQuery->m_volRefPairCount = 0;                                           // +0x1C
            lpQuery->m_queryVol        = lpQueryVolume;                               // +0x38
            lpQuery->m_queryMtx        = lpQueryTransform;                            // +0x3C
            lpQuery->m_cullTable       = 0;                                           // +0x10
        }
    }

    // @ 0x828BDE28 -- VolumeTestRecursive (DWARF CgsLooseOctree.cpp:2123).
    //
    // THE NODE (0x828BDE7C..0x828BDF30): the node's loose box becomes the query BoxVolume -- half extents
    //   {HalfSize, HalfHeight, HalfSize} (mParams0.w and mParams1.z, merged by vperm unk_82CDA350 + vrlimi128
    //   and stored at +0x44 / +0x48 / +0x4C) at the node centre (mPosition, all four lanes, stvx128 into
    //   mNodeTransform's translation row +0x8D900). If the caller's volume intersects none of it
    //   (GetPrimitiveIntersections == 0) the whole sub-tree is pruned. There is NO node type-mask gate here,
    //   unlike the line walk.
    // THE ENTITIES (0x828BDF34..0x828BE08C), when muNumElements > 0: the node's link list is walked from
    //   muHeadIndex through mu16NextEntity until the 0xFFFF sentinel (the count only gates the entry; the
    //   console also tests each link POINTER for null, `cmplwi r20, 0`, which a host array element never is).
    //   A link whose type mask meets the query's recovers its entity index (CalcEntityIndex, :417) and bounding
    //   sphere (GetEntityBoundingSphere, :392), which becomes the query SphereVolume -- the radius (w) into
    //   +0x50, the whole sphere vector into mEntityTransform's translation row +0x8D940 (so its w carries the
    //   radius) -- and the entity is pushed when the caller's volume intersects it.
    // THE CHILDREN (0x828BE090..0x828BE0F0): each of the four children whose sub-tree mask meets the query is
    //   recursed into, in child order; the child's own box test is its first step.
    void LooseOctree::VolumeTestRecursive(u16 lu16NodeIndex, SpatialPartition::VolumeTestRecursiveFuncParams* lpParams)
    {
        const LooseOctreeNode&          lrNode         = mpNodes[lu16NodeIndex];
        CoarseQueryResultBuffer<16384>* lpResultBuffer = lpParams->mpResultBufferOut;   // lwz r15, 8(r28)

        mpNodeVolume->mBoxData.mfHx = lrNode.GetHalfSize();                               // stfs +0x44
        mpNodeVolume->mBoxData.mfHy = lrNode.GetHalfHeight();                             // stfs +0x48
        mpNodeVolume->mBoxData.mfHz = lrNode.GetHalfSize();                               // stfs +0x4C
        mNodeTransform.wAxis.mV.x = lrNode.mPosition.mV.x;                                      // stvx128 +0x8D900
        mNodeTransform.wAxis.mV.y = lrNode.mPosition.mV.y;
        mNodeTransform.wAxis.mV.z = lrNode.mPosition.mV.z;
        mNodeTransform.wAxis.mV.w = lrNode.mPosition.mV.w;

        PrimeOctreeVolumeQuery(mpVolumeVolumeQuery, lpParams, mpNodeVolume, &mNodeTransform);
        if (mpVolumeVolumeQuery->GetPrimitiveIntersections() == 0)                        // cmplwi r3, 0 ; beq
        {
            return;
        }

        if (static_cast<s32>(lrNode.muNumElements) > 0)                                   // cmpwi / ble
        {
            u16 lu16Link = lrNode.muHeadIndex;                                            // lhz 0x4C(r26)
            for (;;)
            {
                const SpatialPartitionEntityLink& lrLink = GetEntityLink(lu16Link);
                if ((lpParams->mx32EntityTypeFlags & lrLink.mx32TypeFlags) != 0)
                {
                    const u16 lu16Entity = CalcEntityIndex(lrLink);
                    const CgsGeometric::Sphere& lrSphere = GetEntityBoundingSphere(lu16Entity);

                    mpEntityVolume->mfRadius = lrSphere.mData.mV.w;                // stfs +0x50
                    mEntityTransform.wAxis.mV.x = lrSphere.mData.mV.x;                // stvx128 +0x8D940
                    mEntityTransform.wAxis.mV.y = lrSphere.mData.mV.y;
                    mEntityTransform.wAxis.mV.z = lrSphere.mData.mV.z;
                    mEntityTransform.wAxis.mV.w = lrSphere.mData.mV.w;

                    PrimeOctreeVolumeQuery(mpVolumeVolumeQuery, lpParams, mpEntityVolume, &mEntityTransform);
                    if (mpVolumeVolumeQuery->GetPrimitiveIntersections() != 0)
                    {
                        lpResultBuffer->PushResult(lu16Entity);
                    }
                }

                lu16Link = lrLink.mu16NextEntity;                                         // lhz 4(r20)
                if (lu16Link == KU_INVALID_ENTITY_LINK)                                   // cmplwi 0xFFFF ; beq
                {
                    break;
                }
            }
        }

        const u16 lu16FirstChild = lrNode.muFirstChildIndex;                              // lhz 0x42(r26)
        if (lu16FirstChild == KU_INVALID_NODE)
        {
            return;
        }
        for (u32 luChild = 0; luChild < KU_NUM_SUBNODES; ++luChild)                       // li r27, 4
        {
            const u16 lu16Child = static_cast<u16>(lu16FirstChild + luChild);
            if ((lpParams->mx32EntityTypeFlags & mpNodesEntityInfo[lu16Child].mxSubTreeEntityFlags) != 0)
            {
                VolumeTestRecursive(lu16Child, lpParams);
            }
        }
    }
}

#undef CGS_ARTIST_FILE_CGSLOOSEOCTREE_H
