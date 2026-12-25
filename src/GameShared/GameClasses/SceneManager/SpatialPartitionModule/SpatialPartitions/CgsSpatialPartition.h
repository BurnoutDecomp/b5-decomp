#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "BrnCommonTypes.h"                                          // Vector3
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"  // CgsGeometric::Sphere
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"  // CgsGeometric::Frustum (FrustumTestRecursiveFuncParams::mFrustum)
#include "GameShared/GameClasses/Containers/CgsIndexedLinkList.h"     // IndexedLinkedList / IndexedLinkedListNode (DWARF h:106 / :107)

#include <cstddef>   // offsetof (the LineTestRecursiveFuncParams layout asserts below)

// ============================================================================
// GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/
//   CgsSpatialPartition.{h,cpp}
//
// CgsSceneManager::SpatialPartition -- the scene manager's broad-phase base class:
// a fixed pool of per-entity links (type mask + intrusive list link) plus a parallel
// pool of bounding spheres, subclassed by the concrete partition (LooseOctree).
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// X360 LAYOUT (byte offsets, all asm-attested):
//   +0x00000  vtable; the entity-link array begins at +0x80
//   +0x00080  SpatialPartitionEntityNode maEntities[KI_MAX_NUM_ENTITIES]  (8-byte stride; DWARF h:354)
//   +0x13900  CgsGeometric::Sphere maEntityBoundingSpheres[KI_MAX_NUM_ENTITIES] (16-byte)
//   +0x3AA00  SpatialPartitionEntityInfo maEntityInfo[10000] (4-byte stride)
// The first array's 128-byte effective alignment is recorded by DecFIGS IDA;
// ARTIST independently uses all three bases above.
//
// PER-PROJECT x64 RULE: this header models the pools as NAMED members rather than
// preserving the X360 byte offsets (pointers widen on the host). Every X360 site that
// reached them by displacement is reproduced through the named member:
//   * LooseOctree::FrustumTestEntities @0x828B1CA0 reads `*(u32*)(this + 8*(i+16))`
//     == maEntities[i]'s mxTypeFlags  (the FIRST word of the 8-byte node) and
//     `*(Vector4*)(this + 16*(i+5008))` == maEntityBoundingSpheres[i];
//   * LooseOctree::FrustumTestRecursive @0x828CA9D0 walks a node's entity chain
//     through the SAME array, taking `(link - this - 0x80) / 8` as the entity index;
//   * LooseOctree::StartFrustumTestJobs @0x828B23E0 publishes `this + 0x80` and
//     `this + 0x13900` into the job data block as the two pool base pointers.
//
// The X360's virtual table is documented per method below (slot numbers from the
// SpatialPartitionManager's asm dispatches); on the host the calls go through named
// virtuals, which is the project's semantic-parity form.
// ============================================================================

#ifndef CGS_ARTIST_CGSSPATIALPARTITION_H_FILE   // ARTIST's absolute spelling of this header (0x828A9F94 / 0x828AA05C / 0x828A9FFC)
#define CGS_ARTIST_CGSSPATIALPARTITION_H_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"
#endif

namespace rw { struct IResourceAllocator; }
namespace rw { namespace collision { class Volume; } }   // DWARF's `VolRef::Volume` (volume.h:39)

namespace CgsSceneManager
{
    struct SpatialPartitionConstructParams;
    template <u32 KU_MaxResults> struct CoarseQueryResultBuffer;
    namespace SceneManagerIO { struct Frustum; }
}

namespace CgsGeometric { struct Frustum; }

namespace CgsSceneManager
{
    typedef f32 float32_t;   // packet signatures spell the radius float32_t (== f32)

    // DWARF CgsSpatialPartition.h:51 (the 0xFFFF terminator of the node and entity links).
    const u16 KU_SPATIAL_PARTITION_INVALID_ID = 65535;

    // DWARF CgsSpatialPartition.h:102 -- the payload of a node's entity list. The type mask is the word
    // FrustumTestEntities @0x828B1CA0 masks the query's entity-type flags against before it looks at the sphere.
    struct SpatialPartitionEntity
    {
        u32 mxTypeFlags;        // :104  (AllocEntity writes ONLY this word)
    };

    // DWARF CgsSpatialPartition.h:106 / :107: the node's list and its 8-byte element (X360 `this + 0x80 + 8*index`:
    // the payload word, then the u16 next / previous indices into this same pool).
    typedef CgsContainers::IndexedLinkedList<SpatialPartitionEntity, u16>     SpatialPartitionEntityList;   // :106
    typedef CgsContainers::IndexedLinkedListNode<SpatialPartitionEntity, u16> SpatialPartitionEntityNode;   // :107

    // DecFIGS CgsSpatialPartition.h:110; ARTIST stores the owning node address here.
    struct SpatialPartitionEntityInfo
    {
        u32 muSpatialPartitionNodeID;
    };

    struct SpatialPartition
    {
        // The fixed-pool sizing (DWARF/asm-attested constants).
        static const s32 KI_MAX_NUM_ENTITIES = 10000;   // pool capacity

        // The recursive line walk's per-query parameter block -- DWARF CgsSpatialPartition.h:131-139.
        // LooseOctree::LineTestOptimized @0x828CA5F8 builds it on its stack (sp+0x70) and hands it
        // by pointer to TestLineAgainstNodeBoundingBox @0x828B0FC8 and to every level of
        // LineTestRecursive @0x828BCF50, which read it back at these offsets (static_asserted after
        // the class). (Until 2026-09-25 this was an opaque `unsigned char maBytes[0x40]` placeholder,
        // 779b479f; the console block is 0x58 bytes and the DWARF names every field.)
        struct CGS_ALIGN(16) LineTestRecursiveFuncParams
        {
            Vector3  mLineStart;            // +0x00
            Vector3  mLineEnd;              // +0x10
            Vector3  mLineDirection;        // +0x20  (end - start) / |end - start|
            Vector3  mLineReciprocal;       // +0x30  per lane 1 / (end - start); 1 / eps where |d| < eps
            VecFloat mfLineLength;          // +0x40  |end - start| in every lane
            u32      mx32EntityTypeFlags;   // +0x50
            // NOT X360: host pointer width; console +0x54. The 8-byte pointer aligns to +0x58 here.
            CoarseQueryResultBuffer<16384>* mpResultBufferOut;
        };

        // DecFIGS CgsSpatialPartition.h:143-148 and ARTIST 0x828BCE68.
        struct SphereTestRecursiveFuncParams
        {
            Vector3                         mPosition;
            VecFloat                        mfRadius;
            u32                             mx32EntityTypeFlags;
            CoarseQueryResultBuffer<16384>* mpResultBufferOut;
        };

        // The synchronous frustum walk's per-query parameter block -- DWARF CgsSpatialPartition.h:152-158.
        // LooseOctree::FrustumTest @0x828D0270 builds it on its stack (the 128-byte frustum copy at +0x00, the type
        // mask at +0x80, the result buffer at +0x84, the debug counter at +0x88 cleared) and hands it by pointer to every
        // level of FrustumTestRecursive @0x828CA9D0, which counts its visits in muDebugInfo (0x828CA9F0 .. 0x828CAA10).
        struct CGS_ALIGN(16) FrustumTestRecursiveFuncParams
        {
            FrustumTestRecursiveFuncParams(const CgsGeometric::Frustum& lFrustum, u32 lx32EntityTypeFlags,
                                           CoarseQueryResultBuffer<16384>* lpResultBufferOut)
                : mFrustum(lFrustum)
            {
                mpResultBufferOut = lpResultBufferOut;
                mx32EntityTypeFlags = lx32EntityTypeFlags;
                muDebugInfo = 0;
            }

            CgsGeometric::Frustum           mFrustum;              // :154  +0x00
            u32                             mx32EntityTypeFlags;   // :155  +0x80
            // NOT X360: host pointer width; console +0x84.
            CoarseQueryResultBuffer<16384>* mpResultBufferOut;     // :156
            u32                             muDebugInfo;           // :157  console +0x88
        };

        // The recursive volume walk's per-query parameter block -- DWARF CgsSpatialPartition.h:171-176.
        // LooseOctree::VolumeTest @0x828CA910 builds it on its stack (volume +0x00, flags +0x04, buffer
        // +0x08, transform +0x0C) and VolumeTestRecursive @0x828BDE28 hands the octree's volume query the
        // block's own address as its one-entry input-volume array (`stw r28, 0(r11)`) and &mpTransform as
        // its one-entry matrix array (`addi r25, r28, 0xC`). Read by name only (pointers widen on the host).
        // DecFIGS CgsSpatialPartition.h:161-167. ARTIST 0x828CA80C-0x828CA87C
        // places the projection, flags, result pointer and frustum at +0x00, +0x40, +0x44 and +0x50.
        struct CGS_ALIGN(16) FrustumTestVpRecursiveFuncParams
        {
            FrustumTestVpRecursiveFuncParams(const CgsGeometric::Frustum& lFrustum, u32 lx32EntityTypeFlags,
                                             const Matrix44& lViewProjection,
                                             CoarseQueryResultBuffer<16384>* lpResultBufferOut)
                : mViewProjection(lViewProjection)
            {
                mpResultBufferOut = lpResultBufferOut;
                mx32EntityTypeFlags = lx32EntityTypeFlags;
                mFrustum = lFrustum;
                muDebugInfo = 0;
            }

            Matrix44                        mViewProjection;
            u32                             mx32EntityTypeFlags;
            CoarseQueryResultBuffer<16384>* mpResultBufferOut;
            CgsGeometric::Frustum           mFrustum;
            u32                             muDebugInfo;
        };

        struct VolumeTestRecursiveFuncParams
        {
            const rw::collision::Volume*           mpVolume;              // +0x00
            u32                             mx32EntityTypeFlags;   // +0x04
            CoarseQueryResultBuffer<16384>* mpResultBufferOut;     // +0x08
            const Matrix44Affine*           mpTransform;           // +0x0C
        };

        // ---- the X360 vtable, by slot (SpatialPartitionManager's asm dispatches) ----
        // slot  0  Construct(params, allocator)
        // slot  1  Destruct()
        // slot  2  Prepare()
        // slot  3  Release()
        // slot  4  DebugRender(renderStructure)
        // slot  5  SphereTest(entityTypeFlags, centre, radius, resultBufferOut)
        // slot  6  LineTest(entityTypeFlags, lineStart, lineEnd, resultBufferOut)
        // slot  7  FrustumTest(entityTypeFlags, frustum, resultBufferOut)
        // slot  9  FrustumTestVp(entityTypeFlags, frustum, viewProjection, resultBufferOut)
        // slot 10  Update()
        // slot 11  SetEntityPosition(id, position)
        // slot 12  SetEntityRadius(id, radius)
        // slot 13  FrustumTestEntities(frustum, entityTypeFlags, entities, numEntities, resultBufferOut)
        // slot 14  AddEntityToGraph(id)
        // slot 15  RemoveEntityFromGraph(id)
        virtual void Construct(SpatialPartitionConstructParams* lpParams,
                               rw::IResourceAllocator* lpAllocator) = 0;
        virtual void Destruct() = 0;
        virtual bool Prepare() = 0;
        virtual bool Release() = 0;
        virtual void DebugRender(bool lbRenderStructure) = 0;
        // slot  6  LineTest(entityTypeFlags, lineStart, lineEnd, resultBufferOut)
        //   ADDED 2026-09-02 (scene-query wave 1). X360 vtbl+24, dispatched by
        //   SceneManagerModule::ProcessLineTestNearest @0x828D3970 / ProcessLineTestFastDoubleSided
        //   @0x828D3EA0 (`lwz r11,0x280(this) ; lwz r10,0(r11) ; lwz r11,0x18(r10) ; bctrl` with
        //   r4 = mx32EntityTypeFlags, r5 = the coarse result buffer, v1/v2 = start/end). DWARF
        //   CgsSpatialPartition.h:221: `virtual bool LineTest(EntityTypeFlags, Vector3, Vector3,
        //   CoarseQueryResultBufferDefault*)`.
        //
        // slot  5  SphereTest(entityTypeFlags, centre, radius, resultBufferOut)
        //   ADDED 2026-09-11, dispatched by SceneManagerModule::ProcessCoarseSphereTest. The
        //   radius is the argument BETWEEN the centre and the buffer: it is the second scalar
        //   parameter, which is what the call site's argument slots pin it to.
        virtual bool SphereTest(u32 lx32EntityTypeFlags, Vector3 lCentre, float32_t lfRadius,
                                CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        virtual bool LineTest(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                              CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        // slot  7  FrustumTest(entityTypeFlags, frustum, resultBufferOut)
        //   ARTIST 0x828D0270 calls this as vtable+0x1C from the coarse-frustum consumer.
        //   DecFIGS CgsSpatialPartition.h:228 gives the Frustum-reference shape.
        virtual bool FrustumTest(u32 lx32EntityTypeFlags, const CgsGeometric::Frustum& lrFrustum,
                                 CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        // slot  8  VolumeTest(entityTypeFlags, volume, transform, resultBufferOut)
        //   ADDED 2026-09-25 (crash parity FX-FOLLOWUPS). X360 vtbl+0x20; DWARF CgsLooseOctree.h:284
        //   `virtual bool VolumeTest(EntityTypeFlags, const rw::collision::Volume*, const Matrix44Affine*,
        //   CoarseQueryResultBufferDefault*)`; LooseOctree::VolumeTest @0x828CA910 is the one
        //   implementation. Its caller is SceneManagerModule's volume-test dispatch.
        virtual bool VolumeTest(u32 lx32EntityTypeFlags, const rw::collision::Volume* lpVolume,
                                const Matrix44Affine* lpTransform,
                                CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        // slot  9  FrustumTestVp(entityTypeFlags, frustum, viewProjection, resultBufferOut)
        //   ADDED 2026-09-11, dispatched by SceneManagerModule::ProcessCoarseFrustumTestVp with
        //   the query's entity-type flags, its eight swizzled frustum planes, its view-projection
        //   matrix and the coarse result buffer.
        virtual bool FrustumTestVp(u32 lx32EntityTypeFlags, const CgsGeometric::Frustum& lrFrustum,
                                   const Matrix44& lrViewProjection,
                                   CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        virtual void Update() = 0;
        virtual void SetEntityPosition(u16 lu16Id, Vector3 lPosition) = 0;
        virtual void SetEntityRadius(u16 lu16Id, float32_t lfRadius) = 0;
        // slot 13  FrustumTestEntities -- the NARROWING form of the frustum query. It takes an
        //   EXPLICIT array of entity indices (an earlier query's published result run) instead
        //   of a tree root, and re-runs only the per-entity sphere-vs-frustum accept test on
        //   them, pushing the survivors into the caller's result buffer. No traversal, no node
        //   classification: the answer is always a subset of the run it was handed.
        //   Dispatched by SceneManagerModule::ProcessCoarseFrustumTestVp's subset arm.
        virtual void FrustumTestEntities(const CgsGeometric::Frustum& lFrustum,
                                         u32 lx32EntityTypeFlags,
                                         u16* lpEntitiesIn, u32 luNumEntitiesIn,
                                         CoarseQueryResultBuffer<16384>* lpResultBufferOut) = 0;
        virtual void AddEntityToGraph(u16 lu16Id) = 0;
        virtual void RemoveEntityFromGraph(u16 lu16Id) = 0;

        // @ 0x828BA3B0 -- allocate the entity's pool record then splice it into the graph.
        void AddEntity(u16 lu16Id, u32 lxTypeFlags, Vector3 lPosition, float32_t lfRadius);

        // DecFIGS CgsSpatialPartition.h:481. Inlined at 0x828BAF54 in the update queue.
        void RemoveEntity(u16 lu16Index)
        {
            RemoveEntityFromGraph(lu16Index);
            CGS_ASSERT_AT(lu16Index < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES",
                          "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\"
                          "SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.cpp", 147);
        }

        // DWARF CgsSpatialPartition.h:414 / :390 / :398: header-inline members (their asserts carry this header's path and the
        // lines :417 / :392 / :400, in every LooseOctree function that uses them). ARTIST keeps one out-of-line copy of each
        // (0x828AA038 / 0x828A9F68 / 0x828A9FD0) for the sites the compiler leaves a call at.
        //
        // @ 0x828AA038 -- recover a link's pool index from its address: the byte distance from the pool base over the 8-byte
        // stride; the unsigned index is checked before it narrows.
        u16 CalcEntityIndex(const SpatialPartitionEntityNode& lpEntity) const
        {
            // DWARF local :417 luIndex only (ARTIST 0x828AA038: `subf` from the pool base, `srawi 3`): the node's byte distance from
            // the pool base over its 8-byte stride, so the two addresses are compared as integers (uintptr_t).
            const u32 luIndex = static_cast<u32>((reinterpret_cast<uintptr_t>(&lpEntity) - reinterpret_cast<uintptr_t>(maEntities)) /
                                                 sizeof(SpatialPartitionEntityNode));

            CGS_ASSERT_AT(luIndex < static_cast<u32>(KI_MAX_NUM_ENTITIES),
                          "luIndex < (uint32_t)KI_MAX_NUM_ENTITIES", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 417);

            return static_cast<u16>(luIndex);
        }

        // DWARF CgsSpatialPartition.h:368 / :375: the entity's list node (the pool slot of its index) and the pool base.
        // Every LooseOctree function that touches an entity carries the assert on :370 (ARTIST 0x828BB680).
        SpatialPartitionEntityNode& GetEntity(u16 lu16Index)
        {
            CGS_ASSERT_AT(lu16Index < KI_MAX_NUM_ENTITIES,
                          "lu16Index < KI_MAX_NUM_ENTITIES", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 370);

            return maEntities[lu16Index];
        }

        SpatialPartitionEntityNode* GetBaseNode()
        {
            return &maEntities[0];
        }

        // DWARF CgsSpatialPartition.h:423: the info record of an entity node (locals :425 lu16Index, :426 lpEntityInfo).
        SpatialPartitionEntityInfo* GetEntityInfoFromEntity(SpatialPartitionEntityNode& lpEntity)
        {
            u16 lu16Index = CalcEntityIndex(lpEntity);
            SpatialPartitionEntityInfo* lpEntityInfo = GetEntityInfo(lu16Index);
            return lpEntityInfo;
        }

        // DWARF CgsSpatialPartition.h:382: the per-entity info record (the owning node's id); ARTIST has no out-of-line copy
        // and every caller (LooseOctree::SetEntityPosition 0x828C9820, AddEntityInternal ...) carries the assert on :384.
        SpatialPartitionEntityInfo* GetEntityInfo(u16 lu16Index)
        {
            CGS_ASSERT_AT(lu16Index < KI_MAX_NUM_ENTITIES,
                          "lu16Index < KI_MAX_NUM_ENTITIES", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 384);

            return &maEntityInfo[lu16Index];
        }

        // @ 0x828A9F68 / 0x828A9FD0 -- index the bounding-sphere pool.
        CgsGeometric::Sphere& GetEntityBoundingSphere(u16 lu16Index)
        {
            CGS_ASSERT_AT(lu16Index < KI_MAX_NUM_ENTITIES,
                          "lu16Index < KI_MAX_NUM_ENTITIES", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 392);

            return maEntityBoundingSpheres[lu16Index];
        }

        const CgsGeometric::Sphere& GetEntityBoundingSphereConst(u16 lu16Index) const
        {
            CGS_ASSERT_AT(lu16Index < KI_MAX_NUM_ENTITIES,
                          "lu16Index < KI_MAX_NUM_ENTITIES", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 400);

            return maEntityBoundingSpheres[lu16Index];
        }

        // @ 0x828B1078 -- fill the entity's pool record (type mask + bounding sphere) and
        // return it; null when the id is out of range.
        SpatialPartitionEntityNode* AllocEntity(u16 lu16Index, u32 lx32EntityTypeFlags,
                                                Vector3 lPosition, float32_t lfRadius);

    protected:
        // DecFIGS member effective alignment 128; ARTIST addresses maEntities at +0x80.
        CGS_ALIGN(128) SpatialPartitionEntityNode maEntities[KI_MAX_NUM_ENTITIES];                // X360 +0x00080 (DWARF h:354)
        CgsGeometric::Sphere       maEntityBoundingSpheres[KI_MAX_NUM_ENTITIES];   // X360 +0x13900
        SpatialPartitionEntityInfo  maEntityInfo[KI_MAX_NUM_ENTITIES];               // X360 +0x3AA00
    };

    CGS_STATIC_ASSERT(sizeof(SpatialPartition::SphereTestRecursiveFuncParams) == 0x30,
                      "Native sphere query parameter size");
    CGS_STATIC_ASSERT(offsetof(SpatialPartition::SphereTestRecursiveFuncParams, mfRadius) == 0x10,
                      "Native sphere radius offset");
    CGS_STATIC_ASSERT(offsetof(SpatialPartition::SphereTestRecursiveFuncParams, mx32EntityTypeFlags) == 0x20,
                      "Native sphere query flag offset");
    CGS_STATIC_ASSERT(offsetof(SpatialPartition::SphereTestRecursiveFuncParams, mpResultBufferOut) == 0x24,
                      "Native sphere result buffer offset");

    // The line walk's parameter block keeps the console offsets its readers use (LineTestOptimized
    // @0x828CA5F8 stores sp+0x70 + offset; LineTestRecursive @0x828BCF50 loads +0x00 / +0x20 / +0x30
    // / +0x40 / +0x50 / +0x54; TestLineAgainstNodeBoundingBox @0x828B0FC8 loads +0x00 / +0x30). Only
    // the result-buffer pointer moves on x64.
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mLineStart) == 0x00),
                  "LineTestRecursiveFuncParams::mLineStart is at console +0x00");
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mLineEnd) == 0x10),
                  "LineTestRecursiveFuncParams::mLineEnd is at console +0x10");
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mLineDirection) == 0x20),
                  "LineTestRecursiveFuncParams::mLineDirection is at console +0x20");
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mLineReciprocal) == 0x30),
                  "LineTestRecursiveFuncParams::mLineReciprocal is at console +0x30");
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mfLineLength) == 0x40),
                  "LineTestRecursiveFuncParams::mfLineLength is at console +0x40");
    CGS_STATIC_ASSERT((offsetof(SpatialPartition::LineTestRecursiveFuncParams, mx32EntityTypeFlags) == 0x50),
                  "LineTestRecursiveFuncParams::mx32EntityTypeFlags is at console +0x50");
    CGS_STATIC_ASSERT((sizeof(SpatialPartition::LineTestRecursiveFuncParams) == 0x60),
                  "0x58 of console fields rounded to the 16-byte alignment; the widened pointer still fits");
}


namespace CgsSceneManager {
// 0x828BA3B0 -- AddEntity: fill the entity's pool record, then splice it into the
// broad-phase graph. The X360 passes this(r3) + lu16Id(r4) untouched into AllocEntity
// (sub_828B1078); on a successful allocation it dispatches the virtual
// AddEntityToGraph (vtable slot +0x38) with the same id. A null return trips the assert.
inline void SpatialPartition::AddEntity(u16 lu16Id, u32 lxTypeFlags, Vector3 lPosition, float32_t lfRadius)
{
    SpatialPartitionEntityNode* lpNewEntity =
        AllocEntity(lu16Id, lxTypeFlags, lPosition, lfRadius);

    if (lpNewEntity == 0)
    {
        CGS_ASSERT_AT(lpNewEntity != 0,
                   "lpNewEntity != NULL", CGS_ARTIST_CGSSPATIALPARTITION_H_FILE, 461);
    }
    else
    {
        AddEntityToGraph(lu16Id);
    }
}
}
