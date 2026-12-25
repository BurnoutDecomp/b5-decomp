#pragma once

// ===========================================================================
// CgsSceneManager::SceneManagerModule
//   Home: GameShared/GameClasses/SceneManager/CgsSceneManagerModule.{h,cpp}
//
// The top-level scene-management CgsModule. It owns -- by value -- the full stack
// of scene sub-managers (broad-phase spatial partition, the overlap generation /
// culling contact-generation pipeline, the fine intersection test stage, the
// entity / volume / culling-group registries, the triangle cache + collision
// managers) and drives their staged Construct / Prepare / Destruct handshakes, the
// per-frame scene update, and the scene query (coarse + fine) processing.
//
// Layout + member set recovered from the DecFIGS DWARF (CgsSceneManagerModule.h)
// and pinned against the X360 ARTIST asm. The member ORDER and the staged
// behaviour are byte-exact to the asm; the embedded sub-managers are modelled by
// value via their own OWNING home headers (their internal layouts are owned by
// their own TUs). Per the project rule, byte OFFSETS are NOT reproduced on the
// x64 PC compile (pointers widen) -- this is semantic-parity-by-named-member, not
// a byte-match.
//
// X360 functions reconstructed in this TU (CgsSceneManagerModule.cpp):
//   SceneManagerModule::Construct                              @ 0x828D09A0
//   SceneManagerModule::Destruct                              @ 0x828D1640
//   SceneManagerModule::Prepare                               @ 0x828D13E0
//   SceneManagerModule::CreateCullingTable                    @ 0x828BAC90
//   SceneManagerModule::EndUpdateTriangleCache                @ 0x828C7500
//   SceneManagerModule::UpdateContactGeneration               @ 0x828D5CA0
//   SceneManagerModule::ProcessFrustumTestJobResults          @ 0x828C7838
//   SceneManagerModule::ProcessSetVolumeInstanceCullingGroupEvent @ 0x828CF8E8
//   CullingGroupManager::CreateCullingTable                   @ 0x828BAB48 (in CgsCullingGroupManager.h)
// ===========================================================================

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"  // CgsModule::ModuleSingleBuffered (base)
#include "GameShared/GameClasses/SceneManager/CgsSceneQueryId.h"    // SceneQueryId

// Embedded sub-managers (each by value, in DWARF declaration order).
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManager.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsOverlapGenerationModule.h"  // full home of OverlapGenerationModule + OverlapGenerationIO (AddBody producer types)
#include "GameShared/GameClasses/SceneManager/CgsOverlapCullingModule.h"
#include "GameShared/GameClasses/SceneManager/FineIntersectionTestModule/CgsFineIntersectionTestModule.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityManager.h"
#include "GameShared/GameClasses/SceneManager/CgsVolumeManager.h"
#include "GameShared/GameClasses/SceneManager/CgsCullingGroupManager.h"
#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManager.h"
#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionManager.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerDebugComponent.h"

namespace rw { struct IResourceAllocator; }
namespace CgsMemory { class LinearMalloc; }

namespace CgsModule
{
    struct IOBufferStack;
    struct Event;                                   // the VariableEventQueue record base (coarse-queue records)
    template <typename T, s32 N> class EventQueue;  // the typed fixed queues the fine passes drain
}

namespace CgsSceneManager
{
    // Scene-query pipeline pointer/reference parameter types (scene-query wave 1). Pointer use
    // only in the declarations below; the full homes are pulled by CgsSceneManagerModule_wSQ1.cpp.
    namespace SpatialPartitionIO { struct OutputBuffer; }
    namespace SceneManagerIO
    {
        struct TriCacheQueryBuffer;
        struct InEventLineTest;
        struct InEventFrustumTest;
        struct InEventFrustumTestVp;
        struct InEventSphereTest;
        struct InEventVolumeTest;
        class InEventLineTestFine;
        class InEventLineTestNearest;
        struct InEventLineTestFastDoubleSided;
        struct InEventSphereTestFast;
        class InEventVolumeTestDeepest;
        class InEventVolumeTestFine;
        class InEventTriangleCollisionLineTest;
        class InEventTriangleCollisionLineTestNearest;
        struct InEventTriangleCollisionSphereTest;
    }

    // Max in-flight frustum-test job queries the module tracks (DWARF
    // CgsSceneManagerModule.h:84).
    const u32 KU_MAX_FRUSTUM_TEST_JOB_QUERIES = 16;

    // Coarse / fine query result-buffer kinds (DWARF CgsSceneManagerModule.h:92).
    enum EQueryResultType
    {
        E_QUERY_RESULT_TYPE_COARSE             = 0,
        E_QUERY_RESULT_TYPE_LINE_TEST_FINE     = 1,
        E_QUERY_RESULT_TYPE_LINE_TEST_NEAREST  = 2,
        E_QUERY_RESULT_TYPE_VOLUME_TEST_DEEPEST = 3,
        E_QUERY_RESULT_TYPE_VOLUME_TEST_FINE   = 4,
        E_QUERY_RESULT_TYPE_COUNT              = 5,
    };

    // The contact-generator interface the triangle-cache stage uses. Referenced by
    // pointer only (mpTriangleCacheCollisionGenerator + the Start/EndUpdate APIs).
    // Its real home is Collision/ContactGenerator/CgsCollisionGenerator.h
    // (CgsSceneManager::CgsCollision::BaseCollisionGenerator) -- WorldModule::Update
    // @0x827D63E8 carves one per frame out of the world linear allocator and hands
    // it to StartUpdateTriangleCache.
    namespace CgsCollision { struct BaseCollisionGenerator; }
    typedef CgsCollision::BaseCollisionGenerator BaseCollisionGenerator;

    namespace SceneManagerIO
    {
        struct IOBufferStack;
        struct OutputBuffer;
        struct InputBuffer;
        struct InputBuffer_Update;
        struct InputBuffer_Query;
        // The volume-collision scene events the wave-Q5 round-3 drain legs consume (their
        // full homes are the CgsSceneManagerIO_Event*.h headers; reference parameters only).
        class InEventAddForCollision;
        class InEventRemoveForCollision;
        struct InEventSetPadding;
        class InEventClearEntityPadding;
        struct InEventForceNoPadding;
        // ADDED 2026-08-19 (wave Q5 / E1a): the culling-group leg's own element type. Its
        // home is CgsSceneManagerIO_SceneUpdate.h; a reference parameter needs only this.
        class InEventSetVolumeInstanceCullingGroup;
        class InEventAddVolumeInstanceForCaching;
    }
    struct VolumeInstanceId;   // CgsVolumeInstanceId.h (by-value parameter of UpdateCollisionBody -- see note there)

    // The overlap-generation input buffer the AddBody producer pushes onto. Its full
    // definition lives in ContactGen/CgsOverlapGenerationModule.h (pulled by the .cpp);
    // this TU's header includes only the STUB SceneManager/CgsOverlapGenerationModule.h,
    // so a forward declaration suffices for the pointer parameter.
    namespace OverlapGenerationIO { struct InputBuffer; }

    // wave Q5 round 4 / cluster F1 (2026-08-19). The three BridgeOverlap* declarations below
    // are typed on the console's real buffer types. OverlapGenerationIO::OutputBuffer is
    // already COMPLETE here (ContactGen/CgsOverlapGenerationModule.h, included above, pulls
    // ContactGen/CgsOverlapGenerationModuleIO.h); the two OverlapCullingIO buffers are NOT --
    // SceneManager/CgsOverlapCullingModule.h does not pull ContactGen/CgsOverlapCullingModuleIO.h
    // and pulling it here would cascade the whole culler IO tree into every includer. Pointer
    // parameters only, so a forward declaration suffices (the AGENTS.md cascade-avoidance
    // exception); the bridge TU includes both real homes.
    namespace OverlapGenerationIO { struct OutputBuffer; }
    namespace OverlapCullingIO    { struct InputBuffer; struct OutputBuffer; }

    class SceneManagerModule : public CgsModule::ModuleSingleBuffered
    {
    public:
        // ADDITIVE (WorldModule::GenerateFrustumQueries @0x827DADF8 hands the staged
        // frustum-test queries to the job system through this). Declaration-only.
        void ProcessFrustumTestJobRequests( CgsModule::IOBufferStack* lpInputBufferStack,
                                            CgsModule::IOBufferStack* lpOutputBufferStack,
                                            SceneManagerIO::InputBuffer_Query* lpQueryInput,
                                            SceneManagerIO::OutputBuffer* lpQueryOutput );

        // ---- THE SCENE-QUERY PIPELINE (scene-query wave 1, 2026-09-02) -------------------
        // The two passes ProcessSceneQueries runs and the handlers under them. All bodied in
        // CgsSceneManagerModule_wSQ1.cpp (banner there); the ones marked TRAP are loud
        // CGS_ASSERT(false) stubs carrying their console address, never quiet no-ops.
        // Argument ORDER is the console's register order, read off each call site's asm.

        // @ 0x828CE770 -- coarse pass: stack a SpatialPartitionIO::OutputBuffer, lock, dispatch.
        void ProcessCoarseQueries( CgsModule::IOBufferStack* lpInputBufferStack,
                                   CgsModule::IOBufferStack* lpOutputBufferStack,
                                   SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                   SceneManagerIO::OutputBuffer* lpSceneOutputBuffer );
        // @ 0x828CDB80 -- walk the coarse queue, switch on the record type id (0..4).
        void ProcessCoarseSpatialPartitionQueries( const SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                                   SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                                   SceneManagerIO::OutputBuffer* lpSceneOutputBuffer );
        void ProcessCoarseLineTest( SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                    const SceneManagerIO::InEventLineTest& lrQuery,
                                    SceneManagerIO::OutputBuffer* lpSceneOutputBuffer ); // @0x828C6D78
        // One coarse SPHERE query: broad-phase it, re-emit the hit indices as one
        // scene-output event.
        void ProcessCoarseSphereTest( SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                      const SceneManagerIO::InEventSphereTest& lCommand,
                                      SceneManagerIO::OutputBuffer* lpSceneOutputBuffer ); // @0x828C6B48
        void ProcessCoarseVolumeTest( const SceneManagerIO::InEventVolumeTest& lrQuery,
                                      SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                      SceneManagerIO::OutputBuffer* lpSceneOutputBuffer ); // @0x828C62C0
        void ProcessCoarseFrustumTest( SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                       const SceneManagerIO::InEventFrustumTest& lrQuery,
                                       SceneManagerIO::OutputBuffer* lpSceneOutputBuffer ); // @0x828C6918
        // One coarse view-projection FRUSTUM query. The two arrays are the
        // dispatcher's per-pass scratch, carried across the queue's queries so a query may
        // narrow an earlier one's result run instead of walking the tree again: slot i holds
        // that earlier query's written-result count (-1 == none) and the start of its run in
        // the coarse result buffer.
        void ProcessCoarseFrustumTestVp( SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                         const SceneManagerIO::InEventFrustumTestVp& lRequest,
                                         s32* lpaiNumUnionTestResults,
                                         u16** lpapUnionTestResults,
                                         SceneManagerIO::OutputBuffer* lpSceneOutputBuffer ); // @0x828C6518

        // @ 0x828D5608 -- fine pass: stack the three pass buffers + a CollisionGenerator, lock,
        // run ProcessFineQueriesDirectly, tear down in reverse.
        void ProcessFineQueries( CgsModule::IOBufferStack* lpInputBufferStack,
                                 CgsModule::IOBufferStack* lpOutputBufferStack,
                                 SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                 SceneManagerIO::OutputBuffer* lpSceneOutputBuffer );
        // @ 0x828D4F80 -- the six fine loops, the tri-collision merge, the three tri passes.
        void ProcessFineQueriesDirectly( const SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                         CgsCollision::BaseCollisionGenerator* lpCollisionGenerator,
                                         SceneManagerIO::TriCacheQueryBuffer* lpTriCacheQueryBuffer,
                                         SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                         FineIntersectionTestIO::OutputBuffer* lpFineTestOutputBuffer,
                                         SceneManagerIO::OutputBuffer* lpSceneOutputBuffer );
        void ProcessLineTestFine( CgsCollision::BaseCollisionGenerator*, SceneManagerIO::TriCacheQueryBuffer*,
                                  SpatialPartitionIO::OutputBuffer*, const SceneManagerIO::InEventLineTestFine&,
                                  SceneManagerIO::OutputBuffer*, FineIntersectionTestIO::OutputBuffer* );
        // @ 0x828D38C0 -- the nearest line test (world-only short-cut / octree + fine module / world race).
        void ProcessLineTestNearest( CgsCollision::BaseCollisionGenerator* lpCollisionGenerator,
                                     SceneManagerIO::TriCacheQueryBuffer* lpTriCacheQueryBuffer,
                                     SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
                                     const SceneManagerIO::InEventLineTestNearest& lCommand,
                                     SceneManagerIO::OutputBuffer* lpSceneOutputBuffer );
        void ProcessLineTestFastDoubleSided( CgsCollision::BaseCollisionGenerator*, SceneManagerIO::TriCacheQueryBuffer*,
                                             SpatialPartitionIO::OutputBuffer*, const SceneManagerIO::InEventLineTestFastDoubleSided&,
                                             SceneManagerIO::OutputBuffer* );
        void ProcessSphereTestFast( CgsCollision::BaseCollisionGenerator*, SceneManagerIO::TriCacheQueryBuffer*,
                                    const SceneManagerIO::InEventSphereTestFast&, SpatialPartitionIO::OutputBuffer*,
                                    SceneManagerIO::OutputBuffer* );
        void ProcessVolumeTestDeepest( CgsCollision::BaseCollisionGenerator*, SceneManagerIO::TriCacheQueryBuffer*,
                                       const SceneManagerIO::InEventVolumeTestDeepest&, SpatialPartitionIO::OutputBuffer*,
                                       SceneManagerIO::OutputBuffer* );
        void ProcessFineVolumeTest( const SceneManagerIO::InEventVolumeTestFine&, SpatialPartitionIO::OutputBuffer*,
                                    SceneManagerIO::OutputBuffer*, FineIntersectionTestIO::OutputBuffer* );
        void ProcessTriangleCollisionLineTests( CgsCollision::BaseCollisionGenerator*,
                                                const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionLineTest>*,
                                                SceneManagerIO::OutputBuffer* );
        // The world line tests, synchronously (< 100) or through the poly-soup tester jobs (>= 100).
        void ProcessTriangleCollisionLineTestNearests( CgsCollision::BaseCollisionGenerator*,
                                                       const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionLineTestNearest>*,
                                                       SceneManagerIO::OutputBuffer* );
        void ProcessTriangleCollisionSphereTests( CgsCollision::BaseCollisionGenerator*,
                                                  const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionSphereTest>*,
                                                  SceneManagerIO::OutputBuffer* );                                         // never implemented; asserts when non-empty

        // @ 0x828D4C28 -- the X360 vtbl+64 entry: fan the scene input's update
        // interface out into the spatial-partition + overlap-generation sub-modules,
        // tick both, and publish the triangle-cache manager on the scene output.
        // WorldModule::Prepare @0x827D53B0 drives it once per stage (lbPrepare set)
        // and WorldModule::Update @0x827D63E8 twice per frame (pre-scene / post-
        // physics). RENAMED 2026-07-27 from the placeholder name "Update": the X360
        // symbol literally named SceneManagerModule::Update @0x827E1F28 is the
        // "Don't use this function. Use UpdateScene(), UpdateSceneQueries() and
        // UpdateContactGeneration() instead" assert (CgsSceneManagerModule.h:276).
        virtual void UpdateScene( CgsModule::IOBufferStack* lpInputBufferStack,
                          CgsModule::IOBufferStack* lpOutputBufferStack,
                          const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
                          SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
                          bool lbPrepare );

        // @ 0x828D57D0 -- the X360 vtbl+68 entry (slot 17): run this frame's staged scene
        // queries (coarse pass then fine pass, each under its own CPU monitor) and
        // publish the triangle-cache manager on the scene output. The entity-module
        // spines round-trip one query batch per module through it.
        // `virtual` in DWARF (CgsSceneManagerModule.cpp:802), declared after UpdateScene as
        // there; ARTIST has no direct call of 0x828D57D0 (no xrefs) and reaches it only through
        // the vtable: WorldModule::ExternalSceneQueriesUpdate 0x827B06C8 is `lwz vptr; lwz 0x44;
        // mtctr; bctr` on mSceneModule.
        virtual void ProcessSceneQueries( CgsModule::IOBufferStack* lpInputBufferStack,
                                          CgsModule::IOBufferStack* lpOutputBufferStack,
                                          SceneManagerIO::InputBuffer_Query* lpQueryInput,
                                          SceneManagerIO::OutputBuffer* lpQueryOutput );

        // @ 0x828D5CA0 -- the per-frame contact generation pass (generate -> cull ->
        // bridge -> tri-cache), vtbl+72 (slot 18). `virtual` in DWARF (CgsSceneManagerModule.cpp:464),
        // the entry after ProcessSceneQueries; WorldModule::Update 0x827D71A8 dispatches it
        // through slot +0x48. Takes the in/out IO buffer stacks + the scene in/out buffers.
        virtual void UpdateContactGeneration(CgsModule::IOBufferStack* lpInputBufferStack,
                                             CgsModule::IOBufferStack* lpOutputBufferStack,
                                             const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
                                             SceneManagerIO::OutputBuffer*  lpSceneOutputBuffer);

        // @ 0x828C73D8 -- begin this frame's triangle-cache update: latch the
        // frame's collision generator (carved from the world's per-frame linear
        // allocator by WorldModule::Update @0x827D63E8) and kick the cache
        // manager's per-frame cache refresh.
        void StartUpdateTriangleCache( CgsModule::IOBufferStack* lpInputBufferStack,
                                       CgsModule::IOBufferStack* lpOutputBufferStack,
                                       const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
                                       BaseCollisionGenerator* lpCollisionGenerator );

        // Staged prepare progression (DWARF CgsSceneManagerModule.h:180). Construct
        // leaves the module at START; Prepare advances one stage per resumable call.
        enum ESceneManagerPrepareStage
        {
            E_SCENEMANAGER_PREPARE_START                       = 0,
            E_SCENEMANAGER_PREPARE_MANAGER                     = 1,
            E_SCENEMANAGER_PREPARE_ENTITY_MANAGER              = 2,
            E_SCENEMANAGER_PREPARE_VOLUME_MANAGER              = 3,
            E_SCENEMANAGER_PREPARE_CACHE_MANAGER               = 4,
            E_SCENEMANAGER_PREPARE_TRI_COLLISION_MANAGER       = 5,
            E_SCENEMANAGER_PREPARE_SCENE_GRAPH_MODULE          = 6,
            E_SCENEMANAGER_PREPARE_OVERLAP_GENERATION_MODULE   = 7,
            E_SCENEMANAGER_PREPARE_OVERLAP_CULLING_MODULE      = 8,
            E_SCENEMANAGER_PREPARE_FINE_INTERSECTION_TEST_MODULE = 9,
            E_SCENEMANAGER_PREPARE_DONE                        = 10,
        };

        // Staged release progression (DWARF CgsSceneManagerModule.h:195).
        enum ESceneManagerReleaseStage
        {
            E_SCENEMANAGER_RELEASE_START                       = 0,
            E_SCENEMANAGER_RELEASE_FINE_INTERSECTION_TEST_MODULE = 1,
            E_SCENEMANAGER_RELEASE_OVERLAP_CULLING_MODULE      = 2,
            E_SCENEMANAGER_RELEASE_OVERLAP_GENERATION_MODULE   = 3,
            E_SCENEMANAGER_RELEASE_SCENE_GRAPH_MODULE          = 4,
            E_SCENEMANAGER_RELEASE_VOLUME_MANAGER              = 5,
            E_SCENEMANAGER_RELEASE_ENTITY_MANAGER              = 6,
            E_SCENEMANAGER_RELEASE_TRI_COLLISION_MANAGER       = 7,
            E_SCENEMANAGER_RELEASE_CACHE_MANAGER               = 8,
            E_SCENEMANAGER_RELEASE_MANAGER                     = 9,
            E_SCENEMANAGER_RELEASE_DONE                        = 10,
        };

        // ---- lifecycle (CgsModule virtuals) ----
        void Construct() ;   // @ 0x828D09A0
        bool Release();     // @ 0x828C7220
        void Destruct() ;    // @ 0x828D1640
        void Update()
        {
            CGS_FAIL_AT("Don't use this function. Use UpdateScene(), UpdateSceneQueries() and UpdateContactGeneration() instead",
                          "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsSceneManagerModule.h", 276);
        }

        // @ 0x828D13E0 -- staged, resumable prepare of every sub-manager. The X360
        // threads four resources: the coarse construct params, the scene resource
        // allocator (spatial partition + culling table), the cache resource
        // allocator (triangle cache), and the linear allocator (triangle collision).
        bool Prepare(SpatialPartitionConstructParams* lpConstructParams,
                     rw::IResourceAllocator*          lpSceneAllocator,
                     rw::IResourceAllocator*          lpCacheAllocator,
                     CgsMemory::LinearMalloc*         lpLinearAllocator);

        // @ 0x828C7838 -- gather the loose-octree frustum-test job results into the
        // scene output event queue.
        // RECONCILED 2026-07-24: the X360 callers (WorldModule::GenerateDispatchLists
        // @0x827D1CE8 / GenerateFrustumQueries @0x827DADF8) stack-allocate the third
        // argument as an InputBuffer_Query (CreateIOBuffer<InputBuffer_Query>), so the
        // query-input parameter is typed as such (was OutputBuffer*).
        void ProcessFrustumTestJobResults(CgsModule::IOBufferStack* lpInputBufferStack,
                                          CgsModule::IOBufferStack* lpOutputBufferStack,
                                          SceneManagerIO::InputBuffer_Query* lpQueryInputBuffer,
                                          SceneManagerIO::OutputBuffer*  lpQueryOutputBuffer);

        // @ 0x828C7500 -- finish the triangle-cache update for this frame.
        void EndUpdateTriangleCache(CgsModule::IOBufferStack* lpInputBufferStack,
                                    CgsModule::IOBufferStack* lpOutputBufferStack);

    protected:
        // @ 0x828CF8E8 -- apply a "set volume-instance culling group" scene event.
        //
        // RETYPED 2026-08-19 (wave Q5 / E1a). Both parameters were fitted placeholders
        // (`const SceneManagerIO::InputBuffer&` / `SceneManagerIO::OutputBuffer*`) chosen
        // before the element type and the generator input buffer had homes; the body then
        // had to walk the event through a `const u32*` view. DWARF CgsSceneManagerModule.h:334
        // spells it `(const InEventSetVolumeInstanceCullingGroup &, InputBuffer *)`, and the
        // X360 drain @0x828D32C0 passes `mSetVolumeInstanceCullingGroupQueue`'s 16-byte
        // element (stride 0x10) plus the SAME lpOverlapGenerationInputBuffer every other
        // Process*Event leg gets. Both types now exist, so the placeholders are retired.
        // This TU is the only caller and the only definition (no gate anywhere).
        void ProcessSetVolumeInstanceCullingGroupEvent(
            const SceneManagerIO::InEventSetVolumeInstanceCullingGroup& lrEvent,
            OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);

        // @ 0x828BAC90 -- build the culling-group adjacency table from the scene
        // resource allocator (forwards to mCullingGroupManager).
        void CreateCullingTable(rw::IResourceAllocator* lpSceneAllocator);

        // @ 0x828BA498 -- push an add-body request onto the overlap-generation input
        // buffer's add-body queue and record the object's culling group. lpAabb is the
        // 32-byte world box, block-copied whole into the queued 64-byte InAddBody event.
        //
        // RETYPED 2026-08-19 (wave Q5 / E1a), taking up the request cluster D1 left in the
        // body's banner (CgsSceneManagerModule.cpp). The last three parameters were
        // pre-recovery placeholders that the body had to undo by cast. DWARF
        // CgsSceneManagerModule.h:322 spells
        //     AddBody(InputBuffer *, uint32_t, AABBox *, InEventAddForCollision::CullingGroup,
        //             rw::physics::BodyState, VolumeInstanceId)
        // and the X360 register usage agrees store-for-store (0x828BA4A4 `ld` x4 off r6 = the
        // box; 0x828BA4E0 `stw r7` -> InAddBody::mCullGroup +0x20; 0x828BA4DC `stw r5` ->
        // muIndex +0x24; 0x828BA4E4 `stw r8` -> meBodyState +0x28; 0x828BA4E8 `std r9` ->
        // mVolumeInstanceID +0x30). `luVolumeHandle` was NEVER a volume handle: it is the
        // STATIC/FROZEN/ACTIVE tag SceneSweeper::AddObject three-way dispatches on.
        // The only caller is ProcessAddForCollisionEvent, in this same TU; no gate exists.
        void AddBody(OverlapGenerationIO::InputBuffer* lpOverlapGenerationInputBuffer,
                     u32 luObjectIndex,
                     const rw::collision::AABBox* lpAabb,
                     OverlapGenerationIO::InAddBody::CullingGroup lCullingGroup,
                     rw::physics::BodyState leBodyState,
                     VolumeInstanceId lVolumeInstanceId);

        // ---- wave Q5 round 3 (2026-08-19): the volume-collision drain legs, DWARF
        // CgsSceneManagerModule.h:864-905 (declaration-seeded by the conductor so the two
        // file-disjoint owners of CgsSceneManagerModule.cpp and CgsSceneManagerModule_wQ5_01.cpp
        // compile against one header; bodies land in those TUs). Signatures are the DWARF's.
        // @ 0x828CE898 (.cpp:937)  -- AddForCollision: EntityManager::SetVolumeForCollision +
        //   AddBody with the volume's world AABBox.
        void ProcessAddForCollisionEvent(const SceneManagerIO::InEventAddForCollision& lrEvent,
                                         OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        // @ 0x828CF828 (.cpp:1045) -- RemoveForCollision: InRemoveBody::AddEvent + clear the flag.
        void ProcessRemoveForCollisionEvent(const SceneManagerIO::InEventRemoveForCollision& lrEvent,
                                            OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        // @ 0x828CF9A8 (.cpp:1113) / 0x828CFA60 (.cpp:1142) / 0x828CFC80 (.cpp:1187) -- the three
        //   padding events; each ends in UpdateCollisionBody.
        void ProcessSetPaddingEvent(const SceneManagerIO::InEventSetPadding& lrEvent,
                                    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        void ProcessClearEntityPaddingEvent(const SceneManagerIO::InEventClearEntityPadding& lrEvent,
                                            OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        void ProcessForceNoPaddingEvent(const SceneManagerIO::InEventForceNoPadding& lrEvent,
                                        OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        void ProcessAddVolumeInstanceForCachingEvent(const SceneManagerIO::InEventAddVolumeInstanceForCaching& lrEvent);
        // @ 0x828C7528 (.cpp:1223; export hole, headless-IDA dump in scratchpad/waveQ5/q5_out*.json)
        //   -- re-post a body's world AABBox + padding to the overlap generator's UpdateBody
        //   queue. DWARF: (int32_t liVolumeInstanceIndex, VolumeInstanceId, InputBuffer*).
        //   VolumeInstanceId is passed BY VALUE (8-byte id); the owner of the body completes the
        //   type via CgsVolumeInstanceId.h in the .cpp -- a by-value parameter of an incomplete
        //   type is legal in a declaration.
        void UpdateCollisionBody(s32 liVolumeInstanceIndex, VolumeInstanceId lVolumeInstanceId,
                                 OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);

        // ---- wave Q5 / cluster RMLEG (2026-08-19): the two ENTITY-WIDE / OWNER-WIDE volume
        // removals. DWARF CgsSceneManagerModule.h:439 / :442 (console bodies
        // CgsSceneManagerBridgeFunctions.cpp:430 / :460); X360 @0x828CD9A0 / @0x828CDA70.
        // Both were in progress/identity.json with NO body anywhere in the tree until now --
        // they are the volume half of drain leg 4 and the whole of drain leg 5, parked by
        // round 3 (see the drain's banner). The DWARF's second parameter is the SAME
        // OverlapGenerationIO::InputBuffer the rest of the drain threads through: both bodies
        // post an InRemoveBody through it (0x828CDA20 InRemoveBody::AddEvent, reached via
        // 0x828B02D8 == the non-const InputBuffer::GetRemoveBodyQueue).
        //   :439  RemoveAllEntityVolumeInstances(uint16_t lu16EntityIndex, InputBuffer*)
        //   :442  RemoveAllOwnerVolumeInstances(uint8_t lu8Owner,          InputBuffer*)
        void RemoveAllEntityVolumeInstances(u16 lu16EntityIndex,
                                            OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);
        void RemoveAllOwnerVolumeInstances(u8 lu8Owner,
                                           OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput);

        // ---- Bodies in the console's own home, CgsSceneManagerBridgeFunctions.cpp (every
        // assert in all three bakes that path).
        //
        // NOT both `SceneManagerIO::OutputBuffer*` -- that is wrong for four of the six. The
        // types below are the DWARF's (CgsSceneManagerModule.h:407-428 -- `(OutputBuffer*, const
        // OutputBuffer*)` / `(InputBuffer*, const OutputBuffer*)`) disambiguated by the accessor
        // each body actually calls:
        //   BridgeOverlapGenerationToOverlapCulling @0x828BA538 -> 0x828B07E8 (OverlapCullingIO::
        //     InputBuffer::GetOverlappingPairQueue, WRITE, baked CgsOverlapCullingModuleIO.h:91)
        //     + 0x828B0428 (OverlapGenerationIO::OutputBuffer::GetOverlappingPairQueue const,
        //     READ, baked CgsOverlapGenerationModuleIO.h:266)
        //   BridgeOverlapCullerToOutputBuffer @0x828BA8C8 -> 0x828AF9A8 (SceneManagerIO::
        //     OutputBuffer::GetPotentialContactQueue, WRITE, :632) + 0x828B0890
        //     (OverlapCullingIO::OutputBuffer::GetContactQueue const, READ, :128)
        //   BridgeOverlapGenerationToOutputBuffer @0x828BA6A0 -> 0x828AFA50 (SceneManagerIO::
        //     OutputBuffer::GetOverlapPairsQueue, WRITE, :633) + 0x828B0428
        void BridgeOverlapGenerationToOverlapCulling(
            OverlapCullingIO::InputBuffer* lpOverlapCullingInputBuffer,
            const OverlapGenerationIO::OutputBuffer* lpOverlapGenerationOutputBuffer);
        void BridgeOverlapCullerToOutputBuffer(
            SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
            const OverlapCullingIO::OutputBuffer* lpOverlapCullingOutputBuffer);
        void BridgeOverlapGenerationToOutputBuffer(
            SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
            const OverlapGenerationIO::OutputBuffer* lpOverlapGenerationOutputBuffer);

        // @ 0x828D1F88 -- fan the scene input's InSceneUpdateInterface out into the
        // sub-modules: the entity legs (entity-manager slots + the spatial partition), the
        // triangle-cache / poly-soup legs, and -- as of wave Q5 / E1a (2026-08-19) -- the
        // VOLUME legs that turn queued AddDynamicVolume / AddVolumeInstance /
        // AddForCollision events into live scene volume instances and overlap-generation
        // bodies. The body carries the per-leg SCOPE note, including the three legs that
        // are still parked and exactly what each one is waiting on.
        void BridgeInputSceneUpdateInterfaceToSubModules(
            OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput,
            SpatialPartitionIO::InputBuffer_Update* lpSpatialPartitionInput,
            const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
            bool lbPrepare);

    private:
        // The debug component draws straight out of the entity and volume managers.
        friend class SceneManagerDebugComponent;

        // Resets the scene-query statistics (the cells the query producers update) once per component update.
        // The counter storage is owned by this translation unit; OnActivate binds the same cells.
        static void ResetDebugPageCounters();

        // ---- members (DWARF order; offsets pinned to the X360 asm in comments) ----
        SceneQueryId maFrustumTestJobQueryIds[KU_MAX_FRUSTUM_TEST_JOB_QUERIES];  // X360 +0x228

        ESceneManagerPrepareStage mePrepareStage;  // X360 +0x268 (Prepare iterates this)
        ESceneManagerReleaseStage meReleaseStage;  // X360 +0x26C

        SpatialPartitionManager     mSpatialPartitionManager;     // X360 +0x270
        OverlapGenerationModule     mOverlapGenerator;            // X360 +0x290
        OverlapCullingModule        mOverlapCuller;               // X360 +0xDC9A0
        FineIntersectionTestModule  mFineIntersectionTestModule;  // X360 +0x148C40
        EntityManager               mEntityManager;               // X360 +0x1A2480
        VolumeManager               mVolumeManager;               // X360 +0x2C7800
        CullingGroupManager         mCullingGroupManager;         // X360 +0x3A6EA0
        TriangleCacheManager        mTriangleCacheManager;        // X360 +0x3A8260
        TriangleCollisionManager    mTriangleCollisionManager;    // X360 +0x3A82C0

        BaseCollisionGenerator*     mpTriangleCacheCollisionGenerator;  // X360 +0x3A84D0

        s32 miTimeInCachedContactGen;     // X360 +0x3A84D4
        s32 miTimeInNonCachedContactGen;  // X360 +0x3A84D8

        // DWARF CgsSceneManagerModule.h:679; X360 +0x3A84E0. This is the real by-value
        // component type. Its host layout follows the host pointer width; the X360 offset is
        // evidence for member order only.
        SceneManagerDebugComponent mSceneManagerDebugComponent;
    };
}

#ifndef CGS_ARTIST_CGSSCENEMANAGERMODULE_H_FILE
#define CGS_ARTIST_CGSSCENEMANAGERMODULE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModule.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSceneManager {
inline void SceneManagerModule::AddBody(OverlapGenerationIO::InputBuffer* lpOverlapGenerationInputBuffer,
                                 u32                          luObjectIndex,
                                 const rw::collision::AABBox* lpAabb,
                                 OverlapGenerationIO::InAddBody::CullingGroup lCullingGroup,
                                 rw::physics::BodyState       leBodyState,
                                 VolumeInstanceId             lVolumeInstanceId)
{
    // ⭐ REWRITTEN 2026-08-18 (wave Q5 cluster D1, OverlapGenerationModuleIO owner).
    // What used to be here was a hand-assembled 64-byte image poked through a u8* view
    // (four qword copies, then `*(u32*)(bytes + 0x20) = luCullingGroup`), because the
    // event type was a stand-in whose `u8 maAABBox[0x24]` swallowed the culling-group
    // word. That stand-in is retired: OverlapGenerationIO::InAddBody now has the DWARF
    // field set (mAabb / mCullGroup / muIndex / meBodyState / mVolumeInstanceID) and the
    // assembly itself lives where the console put it -- InputBuffer::AddBody
    // (CgsOverlapGenerationModuleIO.h:200), which the X360 inlines into THIS function.
    // So this body is now the console's own two halves, in order: the producer call, then
    // the culling-group bookkeeping.
    //
    // ⭐ SIGNATURE RETYPED 2026-08-19 (wave Q5 cluster E1a), taking up the request D1 left
    // here: the last three parameters were pre-recovery placeholders that this body had to
    // undo by cast (`const void*` / a u32 misnamed luVolumeHandle / a bare u64). They are
    // now the DWARF's and the X360 register usage's own types, so the casts are gone and
    // the compiler -- not a comment -- enforces that a BodyState never arrives where a
    // culling group belongs. See the declaration in CgsSceneManagerModule.h.
    lpOverlapGenerationInputBuffer->AddBody(luObjectIndex, lpAabb, lCullingGroup,
                                            leBodyState, lVolumeInstanceId);

    // Record the object's culling group (non-gating index tripwire, then the store
    // runs unconditionally -- X360 stbx sits past the assert's branch).
    CGS_ASSERT_AT(luObjectIndex < static_cast<u32>(SceneSweeper::KU_MAX_NUM_OBJECTS),
                  "luObjectIndex < (uint32_t)SceneSweeper::KU_MAX_NUM_OBJECTS",
                  CGS_ARTIST_CGSSCENEMANAGERMODULE_H_FILE, 758);
    mCullingGroupManager.GetVolumeInstanceCullingGroup()[luObjectIndex] =
        static_cast<u8>(lCullingGroup);
}
}
