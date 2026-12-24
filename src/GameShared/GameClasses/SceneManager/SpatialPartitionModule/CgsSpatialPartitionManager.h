#pragma once

// ===========================================================================
// CgsSceneManager::SpatialPartitionManager
//   Home: GameShared/GameClasses/SceneManager/SpatialPartitionModule/
//         CgsSpatialPartitionManager.{h,cpp}
//
// The SceneManager's broad-phase (coarse) spatial partition -- a LooseOctree of
// the scene's collidable volumes, used for the frustum/sphere/line coarse
// queries. Embedded BY VALUE in CgsSceneManager::SceneManagerModule
// (mSpatialPartitionManager @ X360 +0x270); the embedded part is small (a handful
// of words -- prepare/release stage, two debug-text coords, the active octree
// pointer and its type), the octree storage itself is allocated through the rw
// resource allocator in Prepare.
//
// Member layout + method shapes are DWARF-attested (CgsSpatialPartitionManager.h),
// gated on the X360 ARTIST ledger:
//   Prepare            @ 0x828CFFA8
//   Release            @ 0x828AA860
//   ProcessUpdateQueue @ 0x828BAE50
// ===========================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "BrnCommonTypes.h"   // Vector3
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"   // SpatialPartition (the header-inline LineTest calls its virtual)

namespace rw { struct IResourceAllocator; }

namespace CgsSceneManager
{
    // Forward decls -- the manager only holds a SpatialPartition* and consumes the
    // update-input buffer by pointer; their real homes are the sibling headers, pulled
    // into the .cpp only (keeps this header -- and everything that embeds the manager --
    // light).
    struct SpatialPartition;
    namespace SpatialPartitionIO { struct InputBuffer_Update; }

    // DWARF canonical home is CgsSpatialPartition.h:61 (namespace CgsSceneManager). It is
    // not yet defined by that (shared) header, so it is modelled here -- the manager is the
    // TU that actually stores/branches on it (Prepare selects the partition kind from the
    // construct params). Values are DWARF-attested.
    enum ESpatialPartitionType
    {
        E_SPATIAL_PARTITION_TYPE_SPHERE_TREE  = 0,
        E_SPATIAL_PARTITION_TYPE_LOOSE_OCTREE = 1,
        E_SPATIAL_PARTITION_TYPE_COUNT        = 2,
    };

    // Coarse-query construct parameters. The SceneManagerModule receives one by pointer
    // from its caller and threads it straight into Prepare; only the leading partition-type
    // selector is read here (DWARF CgsSpatialPartition.h:84 -> meType @ +0x00). The rest of
    // its layout (volume budgets / world bounds) is owned by the SpatialPartition TUs.
    struct SpatialPartitionConstructParams
    {
        // RECONCILED 2026-07-28 against LooseOctree::Construct @0x828C99D8, which reads
        // the block field by field (params +0x04 -> muDepth, +0x10 -> mCentrePos,
        // +0x20 -> mfBaseSize, +0x24 -> mfLooseness, +0x28 -> the adaptive split
        // threshold, +0x2C -> the adaptive max depth). WorldModule::Prepare @0x827D53B0
        // stages {type 1, depth 3, centre (0,0,0), 11000.0, 0.3, 32, 10}; the values are
        // unchanged, only the NAMES (which were inferred) are now attested.
        ESpatialPartitionType meType;      // +0x00 (X360 stages 1 == LOOSE_OCTREE)
        u32   muDepth;                     // +0x04 (3) -- static tree LEVELS
        Vector3 mCentrePos;                // +0x10 ({0,0,0}) -- the root node's centre
        f32   mfBaseSize;                  // +0x20 (11000.0f) -- the root's FULL size
        f32   mfLooseness;                 // +0x24 (0.3f) -- max admissible entity
                                           //   DIAMETER as a fraction of a node's size
        u32   muAdaptiveNodeSplitThreshold;// +0x28 (32)
        u32   muAdaptiveMaxDepth;          // +0x2C (10)
    };

    class SpatialPartitionManager
    {
    public:
        // Multi-step prepare handshake over the scene graph (DWARF
        // CgsSpatialPartitionManager.h). Prepare advances through these each call.
        enum ESpatialPartitionPrepareStage
        {
            E_SCENE_GRAPH_PREPARE_START                 = 0,
            E_SCENE_GRAPH_PREPARE_MANAGER               = 1,
            E_SCENE_GRAPH_PREPARE_CONSTRUCT_SCENE_GRAPH = 2,
            E_SCENE_GRAPH_PREPARE_SCENE_GRAPH           = 3,
            E_SCENE_GRAPH_PREPARE_DONE                  = 4,
        };

        // Multi-step release handshake (DWARF CgsSpatialPartitionManager.h). Release
        // advances through these each call.
        enum ESpatialPartitionReleaseStage
        {
            E_SCENE_GRAPH_RELEASE_START       = 0,
            E_SCENE_GRAPH_RELEASE_SCENE_GRAPH = 1,
            E_SCENE_GRAPH_RELEASE_MANAGER     = 2,
            E_SCENE_GRAPH_RELEASE_DONE        = 3,
        };

        void Construct();

        // @ 0x828CFFA8 -- prepare the octree. The X360 build passes the construct params and
        // the scene resource allocator; the staged handshake carves + Constructs the octree
        // then drives its own Prepare. Returns success.
        bool Prepare(SpatialPartitionConstructParams* lpConstructParams,
                     rw::IResourceAllocator*          lpSceneAllocator);

        // @ 0x828AA860 -- staged release of the active partition (Release then Destruct on
        // failure), resetting the prepare stage when done. Returns success.
        bool Release();

        // @ 0x828C9948 -- the per-frame scene update: read-lock the input buffer, drain
        // its update queue into the partition, then run the partition's own Update.
        void UpdateScene(SpatialPartitionIO::InputBuffer_Update* lpInputBuffer);

        // DWARF CgsSpatialPartitionManager.h:73, header-inline (the same shape as LineTest below).
        bool SphereTest(u32 lx32EntityTypeFlags, Vector3 lCentre, f32 lfRadius,
                        CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            return mpSpatialPartition->SphereTest(lx32EntityTypeFlags, lCentre, lfRadius, lpResultBuffer);
        }

        // DWARF CgsSpatialPartitionManager.h:76, header-inline: ARTIST has no function of this name; its callers
        // evaluate the arguments, then read mpSpatialPartition and call the partition's virtual (ProcessLineTestFastDoubleSided
        // 0x828D3DB0: GetCoarseResultBuffer first, `lwz r11,0x280(r25)` after it, slot 0x18).
        bool LineTest(u32 lx32EntityTypeFlags, Vector3 lLineStart, Vector3 lLineEnd,
                      CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            return mpSpatialPartition->LineTest(lx32EntityTypeFlags, lLineStart, lLineEnd, lpResultBuffer);
        }

        // DWARF CgsSpatialPartitionManager.h:79 / :82, header-inline like SphereTest / LineTest.
        bool FrustumTest(u32 lx32EntityTypeFlags, const CgsGeometric::Frustum& lFrustum,
                         CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            return mpSpatialPartition->FrustumTest(lx32EntityTypeFlags, lFrustum, lpResultBuffer);
        }

        bool VolumeTest(u32 lx32EntityTypeFlags, const rw::collision::Volume* lpVolume,
                        const Matrix44Affine* lpTransform,
                        CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            return mpSpatialPartition->VolumeTest(lx32EntityTypeFlags, lpVolume, lpTransform, lpResultBuffer);
        }

        // DWARF CgsSpatialPartitionManager.h:85 / :88, header-inline like the two above: the handler evaluates the
        // arguments (the coarse result buffer getter first), then the partition pointer is read and its virtual called
        // (ProcessCoarseFrustumTestVp 0x828C6518: `lwz r11,0x280(r19)` after GetCoarseResultBuffer, slots 0x24 / 0x34).
        bool FrustumTestVp(u32 lx32EntityTypeFlags, const CgsGeometric::Frustum& lFrustum,
                           const Matrix44& lViewProjection,
                           CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            return mpSpatialPartition->FrustumTestVp(lx32EntityTypeFlags, lFrustum, lViewProjection, lpResultBuffer);
        }

        void FrustumTestEntities(const CgsGeometric::Frustum& lFrustum, u32 lx32EntityTypeFlags,
                                 u16* lpu16Entities, u32 luNumEntities,
                                 CoarseQueryResultBuffer<16384>* lpResultBuffer)
        {
            mpSpatialPartition->FrustumTestEntities(lFrustum, lx32EntityTypeFlags, lpu16Entities,
                                                    luNumEntities, lpResultBuffer);
        }

        // DWARF CgsSpatialPartitionManager.h:173 / :178 / :184 / :190. ARTIST expands the four in
        // SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules (0x828D2B68, 0x828D27A8, 0x828D34D8, 0x828D3088).
        void AddEntity(u16 lu16Index, u32 lx32EntityTypeFlags, Vector3 lPosition, f32 lfRadius)
        {
            mpSpatialPartition->AddEntity(lu16Index, lx32EntityTypeFlags, lPosition, lfRadius);
        }
        void RemoveEntity(u16 lu16Index)
        {
            mpSpatialPartition->RemoveEntity(lu16Index);
        }
        void SetEntityPosition(u16 lu16Index, Vector3 lPosition)
        {
            GetSpatialPartition()->SetEntityPosition(lu16Index, lPosition);
        }
        void SetEntityRadius(u16 lu16Index, f32 lfRadius)
        {
            GetSpatialPartition()->SetEntityRadius(lu16Index, lfRadius);
        }

        // The active partition (SceneManagerModule's frustum-test entry points call it
        // as a concrete LooseOctree*, exactly as the X360 does through module+0x280).
        SpatialPartition*       GetSpatialPartition()       { return mpSpatialPartition; }
        const SpatialPartition* GetSpatialPartition() const { return mpSpatialPartition; }

    private:
        // @ 0x828BAE50 -- drain the inbound update queue (Add/Remove/SetPosition/SetRadius
        // events) into the active partition. Called by UpdateScene.
        void ProcessUpdateQueue(const SpatialPartitionIO::InputBuffer_Update* lpInputBuffer);

        ESpatialPartitionPrepareStage mePrepareStage;         // +0x00 (SMM byte +0x270)
        ESpatialPartitionReleaseStage meReleaseStage;         // +0x04
        s32                           miTextX;                // +0x08 (debug-render text pos)
        s32                           miTextY;                // +0x0C
        SpatialPartition*             mpSpatialPartition;     // +0x10 (allocator-backed octree)
        ESpatialPartitionType         meSpatialPartitionType; // +0x14
    };

    // Post-increment stage advance -- the X360 emits these as distinct namespace-scope
    // operators (DWARF CgsSpatialPartitionManager.h:228/229); Prepare/Release call them to
    // step their handshake stages.
    inline SpatialPartitionManager::ESpatialPartitionPrepareStage
    operator++(SpatialPartitionManager::ESpatialPartitionPrepareStage& lreStage, int)
    {
        const SpatialPartitionManager::ESpatialPartitionPrepareStage leOld = lreStage;
        const s32 liNextStage = static_cast<s32>(leOld) + 1;
        lreStage = static_cast<SpatialPartitionManager::ESpatialPartitionPrepareStage>(liNextStage);
        CGS_ASSERT_AT(liNextStage <= SpatialPartitionManager::E_SCENE_GRAPH_PREPARE_DONE,
                      "leEnumIndex <= SpatialPartitionManager::E_SCENE_GRAPH_PREPARE_DONE",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\"
                      "SpatialPartitionModule/CgsSpatialPartitionManager.h", 228);
        return leOld;
    }

    inline SpatialPartitionManager::ESpatialPartitionReleaseStage
    operator++(SpatialPartitionManager::ESpatialPartitionReleaseStage& lreStage, int)
    {
        const SpatialPartitionManager::ESpatialPartitionReleaseStage leOld = lreStage;
        const s32 liNextStage = static_cast<s32>(leOld) + 1;
        lreStage = static_cast<SpatialPartitionManager::ESpatialPartitionReleaseStage>(liNextStage);
        CGS_ASSERT_AT(liNextStage <= SpatialPartitionManager::E_SCENE_GRAPH_RELEASE_DONE,
                      "leEnumIndex <= SpatialPartitionManager::E_SCENE_GRAPH_RELEASE_DONE",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\"
                      "SpatialPartitionModule/CgsSpatialPartitionManager.h", 229);
        return leOld;
    }
}
