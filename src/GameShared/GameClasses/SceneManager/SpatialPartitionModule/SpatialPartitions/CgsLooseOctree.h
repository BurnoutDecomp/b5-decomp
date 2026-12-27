#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "BrnCommonTypes.h"                                                            // Vector3 / Vector4 / VecFloat / Matrix44
#include "GameShared/GameClasses/Core/CgsAssert.h"                                     // CGS_ASSERT
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                     // CgsGeometric::Sphere
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"                    // CgsGeometric::Frustum (the 0x80 SoA plane block)
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h" // SpatialPartition
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsJobCoarseResultBuffer.h"              // JobCoarseResultBuffer
#include "GameShared/GameClasses/Containers/CgsIndexedPool.h"                          // CgsContainers::IndexedPool (mFreeNodeGroupPool)
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"                // TestLineBoundingBoxAgainstAxisAlignedBox
#include "eajobs/job.h"
#include "GameShared/Jobs/FrustumTest/FrustumTest.h"
#include "vendor/renderware/collision/VolumeQuery.hpp"   // rw::collision::VolumeVolumeQuery + its host size for 100/100
#include "vendor/renderware/collision/CollisionVolume.hpp"   // BoxVolume::SetDimensions / Volume::SetRadius (Calc*VolumeTransform)

// ============================================================================
// GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/
//   CgsLooseOctree.{h,cpp}   +   CgsLooseOctreeNode.h
//
// CgsSceneManager::LooseOctree -- the scene manager's loose broad-phase partition
// (derives from SpatialPartition). Reconstructed from BURNOUT_X360_ARTIST.XEX; the
// member names are DWARF-attested (references/DecFIGS/dwarfdump/.../CgsLooseOctree.h
// + CgsLooseOctreeNode.h) and every field is pinned by an asm displacement.
//
// Despite the name the tree fans out FOUR ways -- the subdivision is in the world XZ
// plane and each node tracks a LOOSE [minY, maxY] band instead of splitting in Y
// (Construct's node-count loop sums 4^k, FrustumTestRecursive loops `c < 4`, and
// EntityInsideNodeBounds tests only X and Z).
//
// PER-PROJECT x64 RULE: members are NAMED, not offset-pinned (pointers widen on the
// host). The X360 byte offsets every reader used are recorded per member.
//
// X360 MAP (attested):
//   +0x00080  maEntities[10000]               (SpatialPartition, 8B stride, SpatialPartitionEntityNode)
//   +0x13900  maEntityBoundingSpheres[10000]  (SpatialPartition, 16B stride)
//   +0x3AA00  maEntityInfo[10000]             (SpatialPartition, 4B: the owning node)
//   +0x44680  muDepth      +0x44684 miNumStaticNodes
//   +0x44688  mfBaseSize   +0x4468C mfLooseness   +0x44690 mCentrePos
//   +0x446A0  mpRootNode   +0x446A4 mpNodes
//   +0x446A8  mFreeNodeGroupPool (elements / free-indices / used / free / capacity)
//   +0x446B8  mpNodesEntityInfo (one u32 sub-tree type mask per node)
//   +0x446C0  macVolumeVolumeQueryBuffer[299008]   +0x8D6C0 macBoxVolumeBuffer[256]
//   +0x8D7C0  macSphereVolumeBuffer[256]  +0x8D8C0 mpEntityVolume  +0x8D8C4 mpNodeVolume
//   +0x8D8C8  mpVolumeVolumeQuery   +0x8D8D0 mNodeTransform   +0x8D910 mEntityTransform
//   +0x8D950  muAdaptiveNodeSplitThreshold   +0x8D954 muAdaptiveMaxDepth
//   +0x8D958  mpEntityListNodes (== GetBaseNode(), &maEntities[0])
//   +0x8D960  maFrustumTestJobs[4]     (EA::Jobs::Job, stride 0x350)
//   +0x8E700  maFrustumTestJobData[4]  (stride 0x800)
//   +0x90700  maJobResultBuffers[4]    (JobCoarseResultBuffer, stride 0x100)
//   +0x90B00  mabFrustumJobActive[4]   +0x90B04 mabFrustumJobRequested[4]
//   sizeof == 0x90B80 (the literal SpatialPartitionManager::Prepare @0x828D0054 passes
//   to operator new), alignof 128.
// ============================================================================

namespace rw { struct IResourceAllocator; }

#ifndef CGS_ARTIST_FILE_CGSLOOSEOCTREE_H   // ARTIST's spelling of this header (the string SetEntityRadius 0x828BCA00.. loads)
#define CGS_ARTIST_FILE_CGSLOOSEOCTREE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\spatialpartitionmodule\\SpatialPartitions/CgsLooseOctree.h"
#endif

namespace CgsSceneManager
{
    // The entity arm's VolumeVolumeQuery backing store (DWARF CgsLooseOctree.h:586
    // `uint8_t macVolumeVolumeQueryBuffer[299008]`, X360 +0x446C0). LooseOctree::Construct @0x828C99D8 builds a
    // 100-volume / 100-result query in it and asserts the descriptor fits (0x828C9F8C `ori r11, r11, 0x9000`,
    // "VolumeVolumeQueryMem is too small").
    static const u32 KU_OCTREE_VOLUME_VOLUME_QUERY_BUFFER_SIZE = 0x49000;

    // LooseOctree::Construct's two counts for that query (0x828C9FBC `li r5, 0x64` / 0x828C9FC4 `li r4, 0x64`,
    // and the same pair into GetResourceDescriptor at 0x828C9F38 / 0x828C9F48).
    static const s32 KI_OCTREE_VOLUME_QUERY_NUM_VOLUMES = 100;
    static const s32 KI_OCTREE_VOLUME_QUERY_NUM_RESULTS = 100;
}

namespace CgsSceneManager
{
    // The shared coarse-query result buffer the frustum queries drain into.
    template <u32 KU_MaxResults> struct CoarseQueryResultBuffer;

    // DecFIGS CgsLooseOctree.h:90. Keep the public numeric classification.
    enum IntersectionResult
    {
        E_INTERSECTIONRESULT_OUTSIDE = 0,
        E_INTERSECTIONRESULT_INSIDE,
        E_INTERSECTIONRESULT_PARTIAL
    };

    // CgsLooseOctreeNode.h:37 (DWARF)
    static const u16 KU_INVALID_NODE = 0xFFFF;

    // CgsLooseOctree.h:99..101 (DWARF) -- node flag bits.
    static const u32 KU_OCTREE_NODE_FLAG_NEEDS_UPDATE   = 1;
    static const u32 KU_OCTREE_NODE_FLAG_ENTITY_REMOVED = 2;
    static const u32 KU_OCTREE_NODE_FLAG_ENTITY_ADDED   = 4;

    // CgsLooseOctree.h:69 / 83 (DWARF).
    static const u32 KU_NUM_SUBNODES          = 4;
    static const u32 KU_NUM_FRUSTUM_TEST_JOBS = 4;

    // Construct's node-count loop reserves this many spare four-node GROUPS beyond the
    // static tree for the adaptive-depth refinement (`(subnodes + 0x2003) & ~3`, i.e.
    // roundup4(subnodes) + 2048*4).
    static const u32 KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_POOL_SIZE = 2048;

    // The per-job query capacity. The X360 asserts the query index against
    // KU_JOB_BUFFER_MAX_NUM_QUERIES (16), but FrustumJobQueryInfo's three parallel
    // arrays are packed for TEN and sixteen would overrun the 0x800 block
    // (0x20 + 10*0x80 = 0x520, + 10*0x40 = 0x7A0, + 10*4 = 0x7C8 == muNumQueries).
    // The packing is authoritative; both constants are modelled under their own names.
    static const u32 KU_MAX_QUERIES_PER_JOB = 10;

    // ------------------------------------------------------------------
    // LooseOctreeNode -- one cell (0x60, proven by FlagBranchForUpdate's
    // `nodeAddr = mpNodes + 96 * parentIndex`).
    // ------------------------------------------------------------------
    struct CGS_ALIGN(16) LooseOctreeNode
    {
        Vector3 mPosition;          // +0x00
        Vector3 mHalfDimensions;    // +0x10 {HalfSize, HalfHeight, HalfSize}
        // +0x20 x = MaxEntityRadius, y = HalfBaseSize, z = MaxRadiusThreshold, w = HalfSize
        Vector4 mParams0;
        // +0x30 x = MinY, y = MaxY, z = HalfHeight
        Vector4 mParams1;

        u16 muParentIndex;          // +0x40
        u16 muFirstChildIndex;      // +0x42 (KU_INVALID_NODE == leaf)

        // DWARF CgsLooseOctreeNode.h:141: IndexedLinkedList<SpatialPartitionEntity,u16> mEntityList, +0x44 miCount,
        // +0x48 mpBase (the entity pool base), +0x4C miFirst, +0x4E miLast.
        SpatialPartitionEntityList mEntityList;     // +0x44

        u32 muFlags;                // +0x50
        u32 mxNodeEntityFlags;      // +0x54 : OR of THIS node's own entity type masks
        u32 muSubTreeEntityCount;   // +0x58

        // DWARF CgsLooseOctreeNode.h:44..:118 -- the accessors, in DWARF's types (the lane accessors of the two parameter
        // vectors return a splat VecFloat: ARTIST AddEntityInternal 0x828BB76C `vspltw v13,v13,2` reads the threshold).
        void     SetPosition(Vector3 lPosition)                   { mPosition = lPosition; }                  // :44
        void     SetHalfDimensions(Vector3 lHalfDimensions)       { mHalfDimensions = lHalfDimensions; }      // :47
        Vector3  GetPosition() const                              { return mPosition; }                       // :50
        Vector3  GetHalfDimensions() const                        { return mHalfDimensions; }                 // :53
        void     SetMaxEntityRadius(VecFloat lfMaxEntityRadius)   { mParams0.SetX(lfMaxEntityRadius); }       // :56
        VecFloat GetMaxEntityRadius() const                       { return mParams0.GetX(); }                 // :59
        // DWARF CgsLooseOctreeNode.h:62. ARTIST LooseOctree::Prepare 0x828CA340 inserts the splatted VecFloat into the
        // y lane of mParams0 (vrlimi128 mask 4).
        void     SetHalfBaseSize(VecFloat lfHalfBaseSize)         { mParams0.SetY(lfHalfBaseSize); }          // :62
        VecFloat GetHalfBaseSize() const                          { return mParams0.GetY(); }                 // :65
        void     SetMaxRadiusThreshold(VecFloat lfMaxRadiusThreshold) { mParams0.SetZ(lfMaxRadiusThreshold); }// :68
        VecFloat GetMaxRadiusThreshold() const                    { return mParams0.GetZ(); }                 // :71
        void     SetHalfSize(VecFloat lfHalfSize)                 { mParams0.SetW(lfHalfSize); }              // :74
        VecFloat GetHalfSize() const                              { return mParams0.GetW(); }                 // :77
        void     SetMinY(VecFloat lfMinY)                         { mParams1.SetX(lfMinY); }                  // :81
        VecFloat GetMinY() const                                  { return mParams1.GetX(); }                 // :84
        void     SetMaxY(VecFloat lfMaxY)                         { mParams1.SetY(lfMaxY); }                  // :87
        VecFloat GetMaxY() const                                  { return mParams1.GetY(); }                 // :90
        void     SetHalfHeight(VecFloat lfHalfHeight)             { mParams1.SetZ(lfHalfHeight); }            // :93
        VecFloat GetHalfHeight() const                            { return mParams1.GetZ(); }                 // :96

        u16  GetParentIndex()     const { return muParentIndex; }
        bool HasParent()          const { return muParentIndex != KU_INVALID_NODE; }
        bool IsLeaf()             const { return muFirstChildIndex == KU_INVALID_NODE; }

        // DWARF CgsLooseOctreeNode.h:103 / :106 / :109 / :112 -- the topology accessors the adaptive-depth
        // split / merge and the static AllocRecursive use (`sth +0x40`, `lhz` / `sth +0x42`).
        void SetParentIndex(u16 lu16Index)     { muParentIndex = lu16Index; }
        u16  GetFirstChildIndex() const        { return muFirstChildIndex; }
        void SetFirstChildIndex(u16 lu16Index) { muFirstChildIndex = lu16Index; }
        bool HasChildren()        const        { return muFirstChildIndex != KU_INVALID_NODE; }

        // DWARF CgsLooseOctreeNode.h:314 (locals :316 / :321): the loose box around the node's centre.
        void CalculateBoundingBox(CgsGeometric::AxisAlignedBox& lOutBox) const
        {
            Vector3 lHalfDimensions(GetHalfSize(), GetHalfHeight(), GetHalfSize());
            Vector3 lNodePosition = GetPosition();
            lOutBox.mMin = lNodePosition - lHalfDimensions;
            lOutBox.mMax = lNodePosition + lHalfDimensions;
        }
    };

    // The node is 0x60 bytes on the host too: every console reader indexes the node array as
    // `mpNodes + 96 * index` (e.g. SplitAndPropogateRecursive @0x828BBD84 `rotlwi 1 ; add ; slwi 5`), and
    // Construct @0x828C99D8 sizes the array as 96 * (nodes); the list's
    // mpElements at +0x48 is the entity-link pool pointer.

    // CgsLooseOctreeNode.h:158 (DWARF) -- the per-node sub-tree type mask
    // (mpNodesEntityInfo @ X360 +0x446B8); FrustumTestRecursive gates each child
    // recursion on it.
    struct LooseOctreeNodeEntityInfo
    {
        u32 mxSubTreeEntityFlags;   // +0x00
    };
    CGS_STATIC_ASSERT((sizeof(LooseOctreeNodeEntityInfo) == 4), "Construct sizes the sub-tree mask array as 4 * (nodes)");

    // ------------------------------------------------------------------
    // LooseOctree.
    // ------------------------------------------------------------------
    struct LooseOctree : public SpatialPartition
    {
        // DWARF CgsLooseOctree.h:156 lists the constructor with no declaration line (implicit). ARTIST 0x828C9718
        // installs the vtable and constructs the four Job members.

        // DWARF CgsLooseOctree.h:163-165 -- one entry of the free-node-group pool: the index of the first of the
        // four consecutive nodes it hands out (Construct @0x828C9DD8..0x828C9DFC seeds entry g with 1 + 4*g, `sth`).
        struct LooseOctreeNodeAllocation
        {
            u16 muFirstChildIndex;
        };
        CGS_STATIC_ASSERT((sizeof(LooseOctreeNodeAllocation) == 2), "Construct sizes the entry array as 2 * (groups)");

        // DWARF CgsLooseOctree.h:581 -- IndexedPool<LooseOctreeNodeAllocation, std::uint16_t> mFreeNodeGroupPool
        // (X360 +0x446A8: +0 entries, +4 free indices, +8 used, +0xA free, +0xC capacity -- the tree's generic
        // CgsContainers::IndexedPool with IndexType u16; its Pop / PushIndex are the console's sub_828B8DC0 /
        // sub_828AE988 word for word). The generic's second argument is an unread placeholder: the capacity is the
        // group count Construct computes at run time (the static tree's groups + KU_LOOSE_OCTREE_ADAPTIVE_NODEARRAY_
        // POOL_SIZE spares), held in the pool's own capacity field.
        typedef CgsContainers::IndexedPool<LooseOctreeNodeAllocation, u16> NodeGroupPool;

        // @ 0x828BADD8 -- placement-new: carve a LooseOctree out of the scene resource
        // allocator (a 16-byte-aligned main-memory block).
        static void* operator new(size_t luSize, rw::IResourceAllocator* lpAllocator);
        static void  operator delete(void*, rw::IResourceAllocator*) {}

        // ---- SpatialPartition virtuals (X360 vtable slots in CgsSpatialPartition.h) ----
        virtual void Construct(SpatialPartitionConstructParams* lpParams,
                               rw::IResourceAllocator* lpAllocator);   // @ 0x828C99D8
        virtual void Destruct();
        virtual bool Prepare();                                        // @ 0x828CA2D0
        virtual bool Release();
        virtual void DebugRender(bool lbRenderStructure);
        // Slot 5. Builds the traversal parameter block (centre, radius, entity-type mask,
        // result buffer), brackets SphereTestRecursive from the root with the "Octree
        // SphereTest" CPU monitor, and reports whether the query attempted any result.
        // Bodied in CgsLooseOctree.cpp beside the frustum family.
        virtual bool SphereTest(u32 lx32EntityTypeFlags, Vector3 lCentre, f32 lfRadius,
                                CoarseQueryResultBuffer<16384>* lpResultBufferOut);

        // @ 0x828D01F0 -- slot 6. Brackets LineTestOptimized with the "Octree VP LineTest"
        // monitor (_miVPLineTestPerfMon, DWARF CgsLooseOctree.h:120 == X360 dword_82F33F20,
        // registered by Construct @0x828CA18C). Bodied in CgsLooseOctree.cpp (folded from _wSQ1).
        virtual bool LineTest(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                              CoarseQueryResultBuffer<16384>* lpResultBufferOut);
        // @ 0x828D0270 -- synchronous coarse frustum query.
        virtual bool FrustumTest(u32 lx32EntityTypeFlags, const CgsGeometric::Frustum& lrFrustum,
                                 CoarseQueryResultBuffer<16384>* lpResultBufferOut);
        // @ 0x828CA910 -- slot 8. Builds the VolumeTestRecursiveFuncParams block, brackets
        // VolumeTestRecursive from the root with the "Octree Volume Test" CPU monitor
        // (_miVolumeTestPerfMon, X360 dword_82F33F40) and reports whether the query attempted any result.
        virtual bool VolumeTest(u32 lx32EntityTypeFlags, const rw::collision::Volume* lpVolume,
                                const Matrix44Affine* lpTransform,
                                CoarseQueryResultBuffer<16384>* lpResultBufferOut);
        virtual void Update();                                         // @ 0x828D0180
        virtual void SetEntityPosition(u16 lu16Id, Vector3 lPosition); // @ 0x828C9820
        virtual void SetEntityRadius(u16 lu16Id, f32 lfRadius);        // @ 0x828BC740
        // Slot 13 -- the narrowing frustum query over an explicit entity run.
        virtual void FrustumTestEntities(const CgsGeometric::Frustum& lFrustum,
                                         u32 lx32EntityTypeFlags,
                                         u16* lpEntitiesIn, u32 luNumEntitiesIn,
                                         CoarseQueryResultBuffer<16384>* lpResultBufferOut);
        virtual void AddEntityToGraph(u16 lu16Id);                     // @ 0x828BB648
        virtual void RemoveEntityFromGraph(u16 lu16Id);                // @ 0x828C9818

        // ---- geometry helpers ----
        void CalcNodeCorners(const LooseOctreeNode* __restrict lpNode, Vector3* lpCornersOut) const; // @0x828B0D40
        bool EntityInsideNodeBounds(u16 lu16EntityIndex, LooseOctreeNode* lpNode);        // @0x828C9768
        void FlagBranchForUpdate(LooseOctreeNode* lpNode);                                // @0x828AA800
        bool TestLineAgainstNodeBoundingBox(
            const LooseOctreeNode* lpNode,
            const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const;         // @0x828B0FC8
        void UpdateNodeYBounds(LooseOctreeNode* lpNode, u16 lu16EntityIndex);             // @0x828B0EC8
        LooseOctreeNode* CalcNextSubNode(Vector3 lPosition, const LooseOctreeNode* lpNode) const; // @0x828B11A0 (DWARF cpp:517)

        // ---- the frustum-test job path ----
        void AddJobFrustumTest(u32 lx32EntityTypeMask,                                     // @0x828AA958
                               const CgsGeometric::Frustum* lpFrustum,
                               const Matrix44* lpViewProjection,
                               u32 luJobIndex);
        void StartFrustumTestJobs();                                                       // @0x828B23E0
        void WaitForFrustumTestJobResults(CoarseQueryResultBuffer<16384>* lpResultBufferOut); // @0x828B2558

        // Slot 9 -- the synchronous view-projection frustum query.
        virtual bool FrustumTestVp(u32 lx32EntityTypeMask,
                                   const CgsGeometric::Frustum& lrFrustum,
                                   const Matrix44& lrViewProjection,
                                   CoarseQueryResultBuffer<16384>* lpResultBuffer);

        // @ 0x828CABC8 (DWARF h:281) -- the same query, four sibling nodes at a time.
        virtual bool FrustumTestVp4(u32 lx32EntityTypeFlags,
                                    const CgsGeometric::Frustum& lFrustum,
                                    const Matrix44& lViewProjection,
                                    CoarseQueryResultBuffer<16384>* lpResultBufferOut);

        // @ 0x828CA5F8 (128 insns) -- the VMX line walk LineTest wraps (DWARF :328): builds the
        // SpatialPartition::LineTestRecursiveFuncParams block, answers a segment no longer than 1e-4
        // with SphereTest, otherwise gates the root box and walks LineTestRecursive from node 0.
        bool LineTestOptimized(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                               CoarseQueryResultBuffer<16384>* lpResultBufferOut);

        // @ 0x828BCF50 (731 insns, DWARF CgsLooseOctree.cpp:1654) -- one node of the line walk: the
        // node's own entities four spheres at a time, then the four children through one
        // four-box slab test.
        void LineTestRecursive(u16 lu16NodeIndex,
                               const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const;

        // DWARF CgsLooseOctree.h:108 .. :156 (definitions CgsLooseOctree.cpp:115 .. :127) -- the octree's CPU-monitor handles,
        // X360 0x82F33F14 .. 0x82F33F44 in this order, all initialised to -1. Construct @0x828C99D8 registers twelve of them
        // (0x828CA0F8 .. 0x828CA2B0) and clears _miVPLineSphereTrace (0x828CA2C0).
        static s32 _miLineTestPerfMon;              // 0x82F33F14  "Octree LineTest"
        static s32 _miLineSphereTestPerfMon;        // 0x82F33F18  "  LineSphere"
        static s32 _miLineBBoxTestPerfMon;          // 0x82F33F1C  "  BBox"
        static s32 _miVPLineTestPerfMon;            // 0x82F33F20  "Octree VP LineTest"
        static s32 _miVPLineSphereTestPerfMon;      // 0x82F33F24  "  VP LineSphere"
        static s32 _miVPLineSphereTest16PerfMon;    // 0x82F33F28  "  VP LS 16"
        static s32 _miVPLineSphereTest4PerfMon;     // 0x82F33F2C  "  VP LS 4"
        static s32 _miVPLineSphereTest1PerfMon;     // 0x82F33F30  "  VP LS 1"
        static s32 _miVPLineBBoxTestPerfMon;        // 0x82F33F34  "  VP BBox"
        static s32 _miVPLineSphereTrace;            // 0x82F33F38  (cleared, not registered)
        static s32 _miFrustumTestPerfMon;           // 0x82F33F3C  "Octree Frustum Test"
        static s32 _miVolumeTestPerfMon;            // 0x82F33F40  "Octree Volume Test"
        static s32 _miSphereTestPerfMon;            // 0x82F33F44  "Octree Sphere Test"

        // @ 0x828BDE28 (DWARF CgsLooseOctree.cpp:2123) -- one node of the volume walk: the caller's volume
        // against the node's loose box (the octree's BoxVolume at the node centre), then against each
        // type-matching entity's bounding sphere (the octree's SphereVolume), then the children whose
        // sub-tree mask meets the query.
        void VolumeTestRecursive(u16 luNodeIndex, SpatialPartition::VolumeTestRecursiveFuncParams* lpParams);

        // DWARF CgsLooseOctree.h:801 / :814, header inlines (no symbol in ARTIST; VolumeTestRecursive 0x828BDE28
        // inlines both). The octree's box volume takes the node's loose half extents {HalfSize, HalfHeight,
        // HalfSize} (vperm + vrlimi128, 0x828BDECC / 0x828BDED0) and its frame the node centre (0x828BDEF4); the
        // sphere volume takes the bounding sphere's radius (0x828BE01C) and its frame the sphere vector (0x828BE024).
        void CalcNodeVolumeTransform(LooseOctreeNode* lpNode)
        {
            mpNodeVolume->SetDimensions(Vector3(lpNode->GetHalfSize(), lpNode->GetHalfHeight(), lpNode->GetHalfSize()));
            mNodeTransform.SetW(lpNode->GetPosition());
        }
        void CalcEntityVolumeTransform(const CgsGeometric::Sphere& lEntityBoundingSphere)
        {
            mpEntityVolume->SetRadius(lEntityBoundingSphere.GetRadius());
            mEntityTransform.SetW(lEntityBoundingSphere.GetPosition());
        }

    private:
        void SphereTestRecursive(u16 lu16NodeIndex, SphereTestRecursiveFuncParams* lpParams);

        // The per-query traversal parameter block (X360 stack image; see FrustumTestVp).
        // Exactly one of the two sinks is set: the synchronous entry point collects into
        // the caller's shared CoarseQueryResultBuffer through PushResult, the job path
        // into its own JobCoarseResultBuffer run pool (which
        // WaitForFrustumTestJobResults later copies into the shared buffer as one batch
        // per query -- FrustumTestJob::TestEntitiesBulk @0x82BDFF70 writes the run pool
        // the same way).
        struct FrustumTestParams
        {
            const CgsGeometric::Frustum*    mpFrustum;
            u32                             mx32EntityTypeMask;
            CoarseQueryResultBuffer<16384>* mpResultBuffer;
            JobCoarseResultBuffer*          mpJobResultBuffer;
            u32                             muNumNodesVisited;

            // The query's 8 planes de-swizzled ONCE per query into plain arrays. The
            // stored form is SoA across four float lanes, so reading it per entity means
            // a lane select per component; the console gets that for free (the whole
            // batch is one VMX register and the test is eight instructions), the host
            // does not. Hoisting the de-swizzle out of the per-entity loop is a pure
            // code-shape change -- the values, and therefore every accept/reject, are
            // identical.
            f32 maNx[8];
            f32 maNy[8];
            f32 maNz[8];
            f32 maD[8];

            void CachePlanes()
            {
                for (u32 luBatch = 0; luBatch < 2; ++luBatch)
                {
                    const Vector4& lrNx = mpFrustum->maSwizzledPlanes[luBatch * 4 + 0];
                    const Vector4& lrNy = mpFrustum->maSwizzledPlanes[luBatch * 4 + 1];
                    const Vector4& lrNz = mpFrustum->maSwizzledPlanes[luBatch * 4 + 2];
                    const Vector4& lrD  = mpFrustum->maSwizzledPlanes[luBatch * 4 + 3];
                    const f32 laNx[4] = { lrNx.mV.x, lrNx.mV.y, lrNx.mV.z, lrNx.mV.w };
                    const f32 laNy[4] = { lrNy.mV.x, lrNy.mV.y, lrNy.mV.z, lrNy.mV.w };
                    const f32 laNz[4] = { lrNz.mV.x, lrNz.mV.y, lrNz.mV.z, lrNz.mV.w };
                    const f32 laD [4] = { lrD.mV.x,  lrD.mV.y,  lrD.mV.z,  lrD.mV.w  };
                    for (u32 luLane = 0; luLane < 4; ++luLane)
                    {
                        const u32 luPlane = luBatch * 4 + luLane;
                        maNx[luPlane] = laNx[luLane];
                        maNy[luPlane] = laNy[luLane];
                        maNz[luPlane] = laNz[luLane];
                        maD [luPlane] = laD [luLane];
                    }
                }
            }
        };

        // @ 0x828CA9D0 (DWARF CgsLooseOctree.cpp:1841) -- one node of the synchronous frustum walk.
        void FrustumTestRecursive(u16 luNodeIndex, SpatialPartition::FrustumTestRecursiveFuncParams* lpParams);
        void FrustumTestVpRecursive(u16 luNodeIndex, SpatialPartition::FrustumTestVpRecursiveFuncParams* lpParams);   // @0x828BDC38
        IntersectionResult NodeInsideFrustumVp(LooseOctreeNode* lpNode, const Matrix44& lViewProjection) const;  // 0x828B19E8
        typedef u32 IntersectionResult4;   // DWARF h:97: four IntersectionResults, four bits each
        void FrustumTestVpRecursive4(u16 luBaseSiblingIndex, SpatialPartition::FrustumTestVpRecursiveFuncParams* lpParams);   // @0x828BE100
        IntersectionResult4 NodeInsideFrustumVp4(LooseOctreeNode** lppSiblings, const Matrix44& lViewProjection) const;   // @0x828B1E58
        void TrivialAcceptRecursive(u16 lu16NodeIndex, u32 lxEntityTypeFlags,
                                    CoarseQueryResultBuffer<16384>* lpResultBufferOut) const;   // @0x828B1B50 (DWARF cpp:2340)
        // The leaf accept loop over one node's entity chain. The console inlines it into
        // every walker that needs it; it is factored out here so the walkers read as one.
        void TestNodeEntities(u16 lu16FirstEntity, FrustumTestParams* lpParams);
        IntersectionResult NodeInsideFrustum(LooseOctreeNode* lpNode,
                                              const CgsGeometric::Frustum* lpFrustum) const;          // @0x828BDAC0
        void PushCoarseResult(FrustumTestParams* lpParams, u16 lu16EntityIndex);

        // @0x828BB4A0 (an export hole; DWARF CgsLooseOctree.cpp:386) -- the static tree: link the node to its
        // parent and, above the deepest static level, Pop a four-node group for its children and recurse.
        // The allocator is only threaded through (the console passes r4 down and never reads it).
        void AllocRecursive(rw::IResourceAllocator* lpAllocator, u32 luDepth, u16 lu16NodeIndex,
                            u16 lu16ParentIndex);
        void PrepareRecursive(u16 luNode, Vector3 lCentrePos, f32 lfBaseSize);         // @0x828BB1E8
        void AddEntityInternal(u16 lu16EntityIndex);                                   // @0x828BB648
        void RemoveEntityInternal(u16 lu16EntityIndex);                                // @0x828BB948
        void UpdateRecursive(u16 lu16NodeIndex);                                       // @0x828B12A0

        // ---- the ADAPTIVE DEPTH refinement Update runs before UpdateRecursive (DWARF CgsLooseOctree.cpp) ----
        // @0x828CA360 (:781) -- walk the flagged branches whose sub-tree holds more than
        // muAdaptiveNodeSplitThreshold entities and split every such leaf, while free groups remain and the
        // depth is below muAdaptiveMaxDepth - 1.
        void AdaptiveDepthUpdateAddNodesRecursive(u16 lu16NodeIndex, u32 luDepth);
        // @0x828CA4F8 (:929) -- walk the flagged branches and merge back every node at or below the deepest
        // static level whose sub-tree has fallen to muAdaptiveNodeSplitThreshold entities or fewer.
        void AdaptiveDepthUpdateRemoveNodesRecursive(u16 lu16NodeIndex, u32 luDepth);
        // @0x828BBBD0 (:836) -- give a leaf four children from the pool, push down every entity small enough for
        // a child, and split on down through any child still over the threshold.
        void SplitAndPropogateRecursive(u16 lu16NodeIndex, u32 luDepth);
        // @0x828BC340 (:971) -- move every entity of a sub-tree onto lpTargetNode and hand the sub-tree's groups
        // back to the pool.
        void MergeSubTreeRecursive(u16 lu16NodeIndex, LooseOctreeNode* lpTargetNode, u32 luDepth);

        u16 GetNodeIndex(const LooseOctreeNode* lpNode) const
        { return static_cast<u16>(lpNode - mpNodes); }

        // DWARF CgsLooseOctree.h:710 / :718 declare the id as uint32_t. ARTIST's SetEntityPosition 0x828C98C0..0x828C98EC subtracts mpNodes
        // from it (`subf`, `divw` by 0x60, `clrlwi 16`), so an entity info record's node id is the node's own address (32 bits on the
        // console); AddEntityInternal stores the node pointer into the record (`stwx r31,r24,r27` 0x828BB930).
        u16 GetNodeBySpatialPartitionId(u32 luSpatialPartitionId) const
        {
            // The id is the node's address, see above (ARTIST 0x828C98C8).
            return static_cast<u16>(reinterpret_cast<const LooseOctreeNode*>(luSpatialPartitionId) - mpNodes);
        }
        u32 GetSpatialPartitionIdByNode(LooseOctreeNode* lpNode) const
        {
            // DWARF CgsLooseOctree.h:718, assert on :721 (ARTIST SetEntityRadius, SplitAndPropogateRecursive and
            // MergeSubTreeRecursive carry it with this header's path).
            CGS_ASSERT_AT(lpNode != 0, "lpNode", CGS_ARTIST_FILE_CGSLOOSEOCTREE_H, 721);

            // The id is the node's address, see above (ARTIST 0x828BB930).
            return reinterpret_cast<u32>(lpNode);
        }

        // ---- members (X360 offsets above) ----
        u32              muDepth;                       // +0x44680
        s32              miNumStaticNodes;              // +0x44684 (the pool's used count after the static tree)
        f32              mfBaseSize;                    // +0x44688 (the ROOT's FULL size)
        f32              mfLooseness;                   // +0x4468C
        Vector3          mCentrePos;                    // +0x44690
        LooseOctreeNode* mpRootNode;                    // +0x446A0
        LooseOctreeNode* mpNodes;                       // +0x446A4
        NodeGroupPool    mFreeNodeGroupPool;            // +0x446A8 (DWARF CgsLooseOctree.h:581)
        LooseOctreeNodeEntityInfo* mpNodesEntityInfo;   // +0x446B8
        // The entity arm's volume query (DWARF CgsLooseOctree.h:586 / :592; X360 +0x446C0 / +0x8D8C8): the buffer
        // Construct builds it in, and the handle Initialize returns. See KU_OCTREE_VOLUME_VOLUME_QUERY_BUFFER_SIZE.
        CGS_ALIGN(16) u8                     macVolumeVolumeQueryBuffer[KU_OCTREE_VOLUME_VOLUME_QUERY_BUFFER_SIZE];

        // DWARF CgsLooseOctree.h:587-595 (X360 +0x8D6C0 / +0x8D7C0 / +0x8D8C0 / +0x8D8C4 / +0x8D8D0 / +0x8D910):
        // the two query volumes Construct builds in place (a unit BoxVolume, a unit SphereVolume) and the two
        // frames VolumeTestRecursive moves them with -- identity rotations whose translation row it rewrites
        // per node / per entity. (The volumes are 0x60 bytes on both sides; the buffers keep the console 256.)
        CGS_ALIGN(16) u8                     macBoxVolumeBuffer[256];
        CGS_ALIGN(16) u8                     macSphereVolumeBuffer[256];
        rw::collision::SphereVolume*       mpEntityVolume;
        rw::collision::BoxVolume*          mpNodeVolume;
        rw::collision::VolumeVolumeQuery*  mpVolumeVolumeQuery;
        Matrix44Affine                     mNodeTransform;
        Matrix44Affine                     mEntityTransform;

        u32 muAdaptiveNodeSplitThreshold; // +0x8D950
        u32 muAdaptiveMaxDepth;           // +0x8D954
        SpatialPartitionEntityNode* mpEntityListNodes; // +0x8D958 (DWARF h:602)

        EA::Jobs::Job         maFrustumTestJobs[KU_NUM_FRUSTUM_TEST_JOBS];
        CGS_ALIGN(128) FrustumTestJobData maFrustumTestJobData[KU_NUM_FRUSTUM_TEST_JOBS];  // +0x8E700
        JobCoarseResultBuffer maJobResultBuffers[KU_NUM_FRUSTUM_TEST_JOBS];    // +0x90700
        bool mabFrustumJobActive[KU_NUM_FRUSTUM_TEST_JOBS];      // +0x90B00
        bool mabFrustumJobRequested[KU_NUM_FRUSTUM_TEST_JOBS];   // +0x90B04
    };

    // 0x828B0D40 -- CalcNodeCorners (DWARF CgsLooseOctree.h:730..:753, locals lfHalfSize :730 / lfHalfHeight :733 (VecFloat),
    // lNodePosition :753): the 8 world-space corners of the node's loose box, mPosition +/- { HalfSize, HalfHeight, HalfSize }.
    // ARTIST 0x828B0D40..0x828B0EC4 negates each half extent by the sign-mask xor (`vslw` of an all-ones splat, `vxor`),
    // builds the eight offsets with Vector3(x, y, z) (`vperm` + `vrlimi128`, X the low corner bit, Y bit 1, Z bit 2) and
    // stores them in index order, then adds the node's position to each (`vaddfp`, 0x828B0E10 .. 0x828B0EBC).
    // lpNode is __restrict: ARTIST loads the position (0x828B0DF0) before the corners' stores.
    inline void LooseOctree::CalcNodeCorners(const LooseOctreeNode* __restrict lpNode, Vector3* lpCornersOut) const
    {
        const VecFloat lfHalfSize = lpNode->GetHalfSize();                                  // :730
        const VecFloat lfHalfHeight = lpNode->GetHalfHeight();                              // :733

        lpCornersOut[0] = Vector3(-lfHalfSize, -lfHalfHeight, -lfHalfSize);
        lpCornersOut[1] = Vector3(lfHalfSize, -lfHalfHeight, -lfHalfSize);
        lpCornersOut[2] = Vector3(-lfHalfSize, lfHalfHeight, -lfHalfSize);
        lpCornersOut[3] = Vector3(lfHalfSize, lfHalfHeight, -lfHalfSize);
        lpCornersOut[4] = Vector3(-lfHalfSize, -lfHalfHeight, lfHalfSize);
        lpCornersOut[5] = Vector3(lfHalfSize, -lfHalfHeight, lfHalfSize);
        lpCornersOut[6] = Vector3(-lfHalfSize, lfHalfHeight, lfHalfSize);
        lpCornersOut[7] = Vector3(lfHalfSize, lfHalfHeight, lfHalfSize);

        const Vector3 lNodePosition = lpNode->GetPosition();                                // :753
        lpCornersOut[0] += lNodePosition;
        lpCornersOut[1] += lNodePosition;
        lpCornersOut[2] += lNodePosition;
        lpCornersOut[3] += lNodePosition;
        lpCornersOut[4] += lNodePosition;
        lpCornersOut[5] += lNodePosition;
        lpCornersOut[6] += lNodePosition;
        lpCornersOut[7] += lNodePosition;
    }

    // 0x828B0FC8 -- TestLineAgainstNodeBoundingBox (DWARF CgsLooseOctree.h:944; locals lHalfDimensions :944, lNodePosition :949,
    // lBox :952): the segment's bounding box against the node's loose box, centre +/- (HalfSize, HalfHeight, HalfSize). ARTIST
    // builds lHalfDimensions with Vector3(x, y, z) (vperm + vrlimi128, 0x828B1014 / 0x828B101C), the box corners by vsubfp /
    // vaddfp of the position (0x828B1020 / 0x828B1024) and inlines the one-box slab test (CgsLineTests.cpp:688).
    inline bool LooseOctree::TestLineAgainstNodeBoundingBox(
        const LooseOctreeNode* lpNode,
        const SpatialPartition::LineTestRecursiveFuncParams* lpParams) const
    {
        Vector3 lHalfDimensions(lpNode->GetHalfSize(), lpNode->GetHalfHeight(), lpNode->GetHalfSize());   // :944
        Vector3 lNodePosition = lpNode->GetPosition();                                                    // :949
        CgsGeometric::AxisAlignedBox lBox;                                                                // :952
        lBox.SetMin(lNodePosition - lHalfDimensions);
        lBox.SetMax(lNodePosition + lHalfDimensions);
        return CgsGeometric::TestLineBoundingBoxAgainstAxisAlignedBox(lBox, lpParams->mLineStart, lpParams->mLineEnd,
                                                                      lpParams->mLineReciprocal).GetBool();
    }
}
