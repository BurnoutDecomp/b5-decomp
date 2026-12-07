// ===========================================================================
// CgsSceneManager::SceneManagerModule + CullingGroupManager::CreateCullingTable
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, named members):
//   CullingGroupManager::CreateCullingTable                     @ 0x828BAB48
//   SceneManagerModule::Construct                               @ 0x828D09A0
//   SceneManagerModule::Destruct                               @ 0x828D1640
//   SceneManagerModule::Prepare                                @ 0x828D13E0
//   SceneManagerModule::CreateCullingTable                     @ 0x828BAC90
//   SceneManagerModule::EndUpdateTriangleCache                 @ 0x828C7500
//   SceneManagerModule::ProcessSetVolumeInstanceCullingGroupEvent @ 0x828CF8E8
//   SceneManagerModule::UpdateContactGeneration                @ 0x828D5CA0
//   SceneManagerModule::ProcessFrustumTestJobResults           @ 0x828C7838
//
// Behaviour-faithful to the X360 asm: every store / side-effect / early-out is
// accounted for; member access is by NAME (the asm's huge byte offsets are the
// X360 layout -- on the x64 PC compile the layout differs, per the project's
// semantic-parity rule). Decompiler temporaries / gotos are removed; the repeated
// "register perfmon if not yet registered" and "start/stop perfmon" idioms are
// de-optimised into a helper + a scoped guard.
// ===========================================================================

// The ObjectPool instances reach CgsBitArray.h through a nested "./CgsBitArray.h" include here (ARTIST
// 0x828B6C08 loads the "containers\./CgsBitArray.h" spelling); set before the headers are read.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include <xtl.h>
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsContactGenerationIO.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsOverlapGenerationModule.h"  // OverlapGenerationIO::InputBuffer / InAddBodyEvent (AddBody)
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG culling wave] CgsDev::Log::gpDebugPrint
#include "rw/rwcore_structs.h"   // rw::IResourceAllocator / rw::Resource / rw::ResourceDescriptor
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"                                    // SceneManagerIO::InputBuffer_Update / OutputBuffer / OutCoarseQueryResult
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTestQuery.h"                  // SceneManagerIO::InEventLineTest
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManagerIO.h"  // SpatialPartitionIO::InputBuffer_Update / OutputBuffer
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.h" // LooseOctree (the frustum-test entry points)
#define CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModule.cpp"
// ---- wave Q5 / E1a (2026-08-19): the volume-collision drain legs ------------------------
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsOverlapGenerationModuleIO.h"  // OverlapGenerationIO::InputBuffer (AddBody/RemoveBody producers) + AABBoxRows
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsSceneSweeper.h"               // SceneSweeper::siUpdate_*PerfMon (the perfmon fork repair)
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstance.h"                        // VolumeInstance (mWorldSpaceTransform / miVolumeIndex)
#include "SDKs/EATech/rwcollision/volume_debug_access.h"                                  // rw::collision::Volume::GetBBox (through the per-type descriptor)
#include "rw/math/fpu/scalar_operation.h"                                                 // rw::math::fpu::IsZero (the box tripwires' epsilon)
#include "rw/math/vpu/vector3_operation.h"                                                // rw::math::vpu::Clamp (the transform leg's padding clamp)
#define CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerBridgeFunctions.cpp"
#define CGS_ARTIST_FILE_CGSSPATIALPARTITION_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"
#define CGS_ARTIST_FILE_CGSSPATIALPARTITION_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.cpp"
#include <stdlib.h>   // getenv (BRN_PROP_DIAG, host-only bring-up diagnostic)

// includes folded in from the CgsSceneManagerModule_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"   // VolumeInstanceId (by-value param)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSetPadding.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventClearEntityPadding.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventForceNoPadding.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"                                     // CgsModule::Lock/UnlockBuffersForIO
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_CoarseQueryQueue.h"           // InEventSphereTest / InEventFrustumTestVp
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"                           // CgsGeometric::Frustum
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneQueryResultsQueue.h"     // OutSceneQueryResultsQueue<32768>::AddTriangleCollisionLineTestNearestResult
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsCoarseQueryResultBuffer.h"   // CoarseQueryResultBuffer<16384>
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h" // SpatialPartition::LineTest
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"  // CgsCollision::CollisionGenerator / BaseCollisionGenerator
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"                 // the streamed nearest arm's producer + result iterator
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"          // CgsCollision::CollisionResultList / CollisionResult
#include "GameShared/GameClasses/Geometric/Primitives/CgsLine.h"                                  // CgsGeometric::Line
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                                // CgsGeometric::Sphere (ProcessVolumeTestDeepest's world arm)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventVolumeTestDeepest.h"         // SceneManagerIO::InEventVolumeTestDeepest (the 224-byte record)
static const char KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE[] = "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModule.cpp"; // ARTIST filename 0x820F2FF8
// rw::collision::AABBox is only NAMED in this TU (GetBBox's out-parameter and AddBody's
// pointer parameter). Its real home, vendor/renderware/collision/AABBox.hpp, pulls the SDK
// rw::math::vpu::Vector3 CLASS into a TU that already has the vendor 4-lane POD via
// BrnCommonTypes.h, and the two cannot coexist (measured; the sibling CgsVolumeManager.cpp:54-77
// and PropManager_wQ4_03.cpp:289-301 route around it the same way). What this TU needs is only
// the byte image -- two 16-byte float4 rows, mMin @+0x00 / mMax @+0x10 -- which already has a
// named home here as OverlapGenerationIO::AABBoxRows, pinned by the MOUNTED layout oracle
// PropManager_wQ4_03_embed_check.cpp (it CAN include AABBox.hpp and static_asserts
// sizeof==32 / offsetof(mMin)==0 / offsetof(mMax)==16). A change to AABBox breaks that gate,
// not this reader.
namespace rw { namespace collision { class AABBox; } }

// ---------------------------------------------------------------------------
// rw::collision::Volume::InitializeVTable -- the X360 Construct lazily fills the shared
// per-type volume descriptor table once at scene-manager construction.
//
// ⭐ FORK RETIRED 2026-08-19 (wave Q5 / E1a). A four-line local `class Volume { static int
// InitializeVTable(); };` used to stand here, with a banner saying "there is no shared
// rw::collision::Volume header". There is one now -- SDKs/EATech/rwcollision/volume_debug_access.h,
// included above -- and this TU needs its GetBBox anyway, so the local re-declaration was
// both a gotcha-7 type fork and an outright C2011 against the real home. The real class
// spells the entry point `static RwBool InitializeVTable()` where RwBool is s32, so the
// mangled symbol the caller at Construct binds to is UNCHANGED by this deletion.
// ---------------------------------------------------------------------------

namespace CgsSceneManager
{

// ---------------------------------------------------------------------------
// File-static perfmon handles. The X360 stores each registered monitor's handle in
// a file-scope `si*PerfMon` int (DWARF CgsSceneManagerModule.cpp:50-86), initialised
// to -1 ("not yet registered"). Construct lazily registers each one once.
// ---------------------------------------------------------------------------
s32 siContactGen_UpdatePerfMon                = -1;
s32 siContactGen_GenerateOverlapsPerfMon      = -1;
// ⭐ FORK REPAIRED 2026-08-19 (wave Q5 / E1a; round-2 sweep3 finding D3).
// Three file-local `siSceneSweeper_{SortLists,SweepLists,BuildCollidingPairs}PerfMon`
// statics used to sit here, and Construct registered into THEM while carrying the
// console's own "SceneSweeper::siUpdate_*PerfMon >= 0" assert strings. Those strings are
// the tell: the console's ids are SceneSweeper's OWN class statics
// (CgsSceneSweeper.h:297-299 / .cpp:70-72, X360 dword_82F33F54/_58/_5C), which is where
// SceneSweeper::Update @0x828D5A88 reads them from. With the fork in place the canonical
// statics stayed at their -1 image forever, so the sweeper's three per-phase perfmon
// brackets were permanently dead in this tree while the console's were live -- and the
// registrar's own asserts could never catch it, because they tested the forked copies.
// Not a link duplicate (different mangled symbols), so there was no gate to retire and
// nothing crashed; the repair is that Construct now registers into the real statics.
s32 siContactGen_CullOverlapsPerfMon          = -1;
s32 siContactGen_IOBuffersPerfMon             = -1;
s32 siContactGen_BridgesPerfMon               = -1;
s32 siTriCache_UpdatePerfMon                  = -1;
s32 siTriCache_CachedObj_UpdatePerfMon        = -1;
s32 siTriCache_SetupFillTriangleCachePerfMon  = -1;
s32 siTriCache_FillTriangleCachePerfMon       = -1;
s32 siTriCache_ProcessCollisionResultsPerfMon = -1;
s32 siUpdateScenePerfMon                      = -1;
s32 siProcessSceneQueriesPerfMon              = -1;
s32 siProcessCoarseQueriesPerfMon             = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesPerfMon               = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesLineFinePerfMon       = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesLineNearPerfMon       = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesLineFastDSPerfMon     = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesSphereFastPerfMon     = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesVolFinePerfMon        = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessFineQueriesVolNearPerfMon        = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessTriCollisionLineTestsPerfMon     = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)
s32 siProcessTriCollisionLineTestNearestsPerfMon = -1;   // (file-external since scene-query wave 1: CgsSceneManagerModule_wSQ1.cpp)

// ---------------------------------------------------------------------------
// The swept-motion padding clamp the volume-instance TRANSFORM leg applies to the
// translation delta before it becomes a broad-phase padding
// (BridgeInputSceneUpdateInterfaceToSubModules leg 18).
//
// MEASURED, not inferred: the console splats two rodata floats into the three xyz lanes
// of two stack vectors and leaves the w lane at the stack zero
// (0x828D3530 `lfs f31, flt_82006D70`, 0x828D3554 `lfs f0, flt_82001D9C`, then
//  0x828D3570/0x828D3578/0x828D3580 store f31 and 0x828D355C/0x828D3560/0x828D3568 store f0,
//  with 0x828D3584 / 0x828D357C zeroing the two w lanes), then does
//  `vmaxfp128 v0, delta, minVec` followed by `vminfp v1, v0, maxVec` -- i.e. exactly
//  rw::math::vpu::Clamp. Both words were read out of the shipped image with headless IDA on
//  a private .i64 copy: 0x82006D70 == 0xC0000000 == -2.0f, 0x82001D9C == 0x40000000 == +2.0f
//  (big-endian). The zero w lanes are why the clamped padding's w lane is always 0.
// ---------------------------------------------------------------------------

namespace
{
    // Register one perfmon monitor the first time we see it (handle still -1) and
    // assert it registered. De-optimises the ~25 identical Construct blocks.
    inline void RegisterPerfMonOnce(s32& lriHandle, const char* lpcName, s32 liColour,
                                    f32 lfBudgetMs, s32 liFlags, const char* lpcAssertExpr, s32 liArtistLine)
    {
        if (lriHandle == -1)
        {
            lriHandle = CgsDev::PerfMonCpu::AddMonitor(lpcName, static_cast<CgsDev::PerfMonCpuPage>(liColour), false, lfBudgetMs, liFlags != 0);
            CGS_ASSERT_AT(lriHandle >= 0, lpcAssertExpr, "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModule.cpp", liArtistLine);
        }
    }

    // Start a perfmon region if its handle is valid; stop it on scope exit. Replaces
    // the repeated `if (handle > -1) StartMonitor(handle) ... StopMonitor(handle)`.
    class ScopedPerfMon
    {
    public:
        explicit ScopedPerfMon(s32 liHandle) : miHandle(liHandle)
        {
            if (miHandle > -1)
                CgsDev::PerfMonCpu::StartMonitor(miHandle);
        }
        ~ScopedPerfMon()
        {
            if (miHandle > -1)
                CgsDev::PerfMonCpu::StopMonitor(miHandle);
        }
    private:
        s32 miHandle;
        ScopedPerfMon(const ScopedPerfMon&);
        ScopedPerfMon& operator=(const ScopedPerfMon&);
    };

}

// ===========================================================================
// CullingGroupManager::CreateCullingTable @ 0x828BAB48
//
// Allocate the culling-table backing store through the scene resource allocator and
// initialise it as a 24x24 BitTable (= 84 bytes: 12-byte header + 18 packed words),
// then clear every bit. The X360 builds the rw resource descriptor inline (size 0x54
// = 84, alignment 4), allocates through the allocator's descriptor-allocate vtable
// slot, then BitTable::Initialize's the result. Re-expressed via the named rw types.
// ===========================================================================
void CullingGroupManager::CreateCullingTable(rw::IResourceAllocator* lpSceneAllocator)
{
    CGS_ASSERT_AT(lpSceneAllocator != NULL, "lpSceneAllocator != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1327);

    // Memory requirement for the 24x24 grid: DWARF bittable.h:102 GetResourceDescriptor(rows, columns), which ARTIST
    // folds into the literal {0x54, 4} lane and four {0, 1} lanes.
    const rw::ResourceDescriptor lDescriptor = rw::BitTable::GetResourceDescriptor(24, 24);

    // Allocate the backing store through the scene resource allocator and initialise the bit grid in it. ARTIST copies
    // the ten-word descriptor into a fresh argument slot before the DoAllocate call (0x828BABE8..0x828BAC00) and passes
    // that copy with name 0; passing the local itself, a temporary or the non-const spelling all leave out the copy
    // (72.3, 292 B), so the copy is written out. The Resource is default-constructed (five zero words,
    // 0x828BABA4..0x828BABE0) and assigned from the returned one (0x828BAC24..0x828BAC44).
    rw::Resource lResource;
    lResource = lpSceneAllocator->Allocate(rw::ResourceDescriptor(lDescriptor), 0);
    mpCullingTable = rw::BitTable::Initialize(lResource, 24, 24);

    // ClearTable (DWARF bittable.h:242), inlined.
    mpCullingTable->ClearTable();
}

// ===========================================================================
// SceneManagerModule::CreateCullingTable @ 0x828BAC90
//
// Assert the allocator, then forward to the embedded culling-group manager.
// ===========================================================================
void SceneManagerModule::CreateCullingTable(rw::IResourceAllocator* lpSceneAllocator)
{
    CGS_ASSERT_AT(lpSceneAllocator != NULL,
        "lpSceneAllocator != NULL",
            KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1362 /* ARTIST 0x828BACBC */);

    mCullingGroupManager.CreateCullingTable(lpSceneAllocator);
}

// ===========================================================================
// SceneManagerModule::Construct @ 0x828D09A0  (EXECUTED in boot trace)
//
// Construct the base single-buffered module, reset the prepare/release progression,
// zero the per-sub-manager scratch regions, construct each embedded sub-manager and
// the debug components, and lazily register every CPU perfmon monitor. Finally mark
// the module "new" (base flag) and clear the cached collision-generator pointer.
// ===========================================================================
void SceneManagerModule::Construct()
{
    ModuleSingleBuffered::Construct();

    // Construct leaves prepare at START and release already DONE.
    mePrepareStage = E_SCENEMANAGER_PREPARE_START;     // X360 [+0x268] <- 0
    meReleaseStage = E_SCENEMANAGER_RELEASE_DONE;      // X360 [+0x26C] <- 10

    rw::collision::Volume::InitializeVTable();

    // ⭐ LANDED 2026-08-19 (wave Q5 round-3 integration; the first drive with the volume
    // legs live died in EntityManager::AddVolumeInstance -> VolumeManager::GetVolumeIndexByID
    // with this == NULL). The console's four memsets at 0x828D09CC..0x828D0A28 ARE these
    // two Constructs, inlined: memset(mVolumeManager+0x94808, 0, 0x240) + memset(+0xC1038,
    // 0, 0x278) == mVolumeManager.Construct() (VolumeStore + volume pool), memset(
    // mEntityManager+0x27108, 0, 0x4E8) + memset(+0xCA0E8, 0, 0x278) == the two
    // EntityManager pools, and `stwx r30, r28, 0x125300` @0x828D0A3C stores &mVolumeManager
    // into EntityManager::mpVolumeManager -- the binding EntityManager::Construct's sole
    // parameter exists for (CgsEntityManager.cpp's own banner asked for exactly this line).
    mVolumeManager.Construct();
    mEntityManager.Construct(&mVolumeManager);

    // Construct the embedded sub-managers in declaration order. Construct() on each is
    // the X360's per-region memset + sub-object construction (the asm zero-fills the
    // entity / volume / triangle-collision / cache scratch regions then runs each
    // sub-manager's Construct / vtable construct slot).
    mSpatialPartitionManager.Construct();
    mOverlapGenerator.Construct();          // X360 (**[+0x290])([+0x290])  vtable slot 0
    mOverlapCuller.Construct();             // X360 (**[+0xDC9A0])([+0xDC9A0])
    mFineIntersectionTestModule.Construct();

    // ARTIST 0x828D0A9C..0x828D0AE0 expands TriangleCacheManager::Construct (DWARF
    // CgsTriangleCacheManager.cpp:57) here; its last store is the debug flag at +0x3A82B0.
    mTriangleCacheManager.Construct();

    // ARTIST 0x828D09A0 inlines this manager's initialization here: clear its three
    // scalar/pointer fields, construct the spatial map, then bind the debug component.
    // Prepare later registers that component and constructs mSpacialAllocator.
    mTriangleCollisionManager.Construct();

    // The two "total CG setup" timers are registered unconditionally each Construct
    // (the X360 stores the handle straight into the member; not the lazy si* pattern).
    miTimeInCachedContactGen    = CgsDev::PerfMonCpu::AddMonitor("Total cached CG setup", CgsDev::E_PMP_4, false, 10.0f, true);
    miTimeInNonCachedContactGen = CgsDev::PerfMonCpu::AddMonitor("Total non cached  CG setup", CgsDev::E_PMP_4, false, 10.0f, true);

    // X360 0x828D0B64..0x828D0B68: construct the typed embedded component, then register
    // it before the query/contact perfmon entries.
    mSceneManagerDebugComponent.Construct(this);
    mSceneManagerDebugComponent.Register();

    // Lazily register every contact-generation / triangle-cache / query CPU monitor.
    // Colour 16 = the contact-generation page; colour 17 = the query page.
    RegisterPerfMonOnce(siContactGen_UpdatePerfMon, "UpdateContactGeneration", 16, 10.0f, 0,
                        "siContactGen_UpdatePerfMon >= 0", 134);
    RegisterPerfMonOnce(siContactGen_GenerateOverlapsPerfMon, "   GenerateOverlaps", 16, 10.0f, 0,
                        "siContactGen_GenerateOverlapsPerfMon >= 0", 135);
    // The three SWEEPER phase monitors register into SceneSweeper's own class statics --
    // the ids SceneSweeper::Update @0x828D5A88 actually reads (see the fork note above).
    RegisterPerfMonOnce(SceneSweeper::siUpdate_SortListsPerfMon, "      SortLists", 16, 10.0f, 0,
                        "SceneSweeper::siUpdate_SortListsPerfMon >= 0", 136);
    RegisterPerfMonOnce(SceneSweeper::siUpdate_SweepListsPerfMon, "      SweepLists", 16, 10.0f, 0,
                        "SceneSweeper::siUpdate_SweepListsPerfMon >= 0", 137);
    RegisterPerfMonOnce(SceneSweeper::siUpdate_BuildCollidingPairsPerfMon, "      BuildColPairs", 16, 10.0f, 0,
                        "SceneSweeper::siUpdate_BuildCollidingPairsPerfMon >= 0", 138);
    RegisterPerfMonOnce(siContactGen_CullOverlapsPerfMon, "   CullOverlaps", 16, 10.0f, 0,
                        "siContactGen_CullOverlapsPerfMon >= 0", 139);
    RegisterPerfMonOnce(siContactGen_IOBuffersPerfMon, "   IOBuffers", 16, 10.0f, 0,
                        "siContactGen_IOBuffersPerfMon >= 0", 140);
    RegisterPerfMonOnce(siContactGen_BridgesPerfMon, "   Bridges", 16, 10.0f, 0,
                        "siContactGen_BridgesPerfMon >= 0", 141);
    RegisterPerfMonOnce(siTriCache_UpdatePerfMon, "UpdateTriCacheManager", 16, 10.0f, 0,
                        "siTriCache_UpdatePerfMon >= 0", 144);
    RegisterPerfMonOnce(siTriCache_CachedObj_UpdatePerfMon, "   UpdateCachedObjects", 16, 5.0f, 0,
                        "siTriCache_CachedObj_UpdatePerfMon >= 0", 145);
    RegisterPerfMonOnce(siTriCache_SetupFillTriangleCachePerfMon, "      SetupFillTriCache", 16, 3.0f, 0,
                        "TriangleCacheManager::siSetupFillTriangleCachePerfMon >= 0", 146);
    RegisterPerfMonOnce(siTriCache_FillTriangleCachePerfMon, "      FillTriCache", 16, 3.0f, 0,
                        "TriangleCacheManager::siFillTriangleCachePerfMon >= 0", 147);
    RegisterPerfMonOnce(siTriCache_ProcessCollisionResultsPerfMon, "      ProcessColResults", 16, 3.0f, 0,
                        "TriangleCacheManager::siProcessCollisionResultsPerfMon >= 0", 148);
    RegisterPerfMonOnce(siUpdateScenePerfMon, "[SM] UpdateScene", 17, 15.0f, 0,
                        "siUpdateScenePerfMon >= 0", 151);
    RegisterPerfMonOnce(siProcessSceneQueriesPerfMon, "[SM] ProcessSceneQueries", 17, 15.0f, 0,
                        "siProcessSceneQueriesPerfMon >= 0", 152);
    RegisterPerfMonOnce(siProcessCoarseQueriesPerfMon, "       Coarse", 17, 15.0f, 0,
                        "siProcessCoarseQueriesPerfMon >= 0", 153);
    RegisterPerfMonOnce(siProcessFineQueriesPerfMon, "       Fine", 17, 15.0f, 0,
                        "siProcessFineQueriesPerfMon >= 0", 154);
    RegisterPerfMonOnce(siProcessFineQueriesLineFinePerfMon, "           LineFine", 17, 15.0f, 0,
                        "siProcessFineQueriesLineFinePerfMon >= 0", 155);
    RegisterPerfMonOnce(siProcessFineQueriesLineNearPerfMon, "           LineNear", 17, 15.0f, 0,
                        "siProcessFineQueriesLineNearPerfMon >= 0", 156);
    RegisterPerfMonOnce(siProcessFineQueriesLineFastDSPerfMon, "           LineFastDS", 17, 15.0f, 0,
                        "siProcessFineQueriesLineFastDSPerfMon >= 0", 157);
    RegisterPerfMonOnce(siProcessFineQueriesSphereFastPerfMon, "           SphereFast", 17, 15.0f, 0,
                        "siProcessFineQueriesSphereFastPerfMon >= 0", 158);
    RegisterPerfMonOnce(siProcessFineQueriesVolFinePerfMon, "           VolFine", 17, 15.0f, 0,
                        "siProcessFineQueriesVolFinePerfMon >= 0", 159);
    RegisterPerfMonOnce(siProcessFineQueriesVolNearPerfMon, "           VolNear", 17, 15.0f, 0,
                        "siProcessFineQueriesVolNearPerfMon >= 0", 160);
    RegisterPerfMonOnce(siProcessTriCollisionLineTestsPerfMon, "       TriCollLTs", 17, 15.0f, 0,
                        "siProcessTriCollisionLineTestsPerfMon >= 0", 161);
    RegisterPerfMonOnce(siProcessTriCollisionLineTestNearestsPerfMon, "       TriCollLTNs", 17, 15.0f, 0,
                        "siProcessTriCollisionLineTestNearestsPerfMon >= 0", 162);

    // ARTIST 0x828D13CC..0x828D13D0 marks the module "new" then clears the per-frame
    // cached collision-generator pointer (X360 [+0x3A84D0] <- 0).
    mbIsNewModule = true;
    mpTriangleCacheCollisionGenerator = 0;
}

// ===========================================================================
// SceneManagerModule::Destruct @ 0x828D1640
//
// Destruct the scene-graph (overlap-culling) and overlap-generation modules via
// their vtable destruct slot, zero the sub-manager scratch regions, then destruct
// the base single-buffered module.
// ===========================================================================
void SceneManagerModule::Destruct()
{
    mOverlapCuller.Destruct();      // X360 (*(*[+0xDC9A0]+12))([+0xDC9A0])  vtable destruct slot
    mOverlapGenerator.Destruct();   // X360 (*(*[+0x290]+12))([+0x290])      vtable destruct slot

    mVolumeManager.Destruct();
    mEntityManager.Destruct();
    ModuleSingleBuffered::Destruct();
}

namespace
{
const char KAC_SCENE_STAGE_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModule.h";
}

// ARTIST 828AA4C0 and 828AA520 share the staged lifecycle call convention.
__declspec(noinline) SceneManagerModule::ESceneManagerPrepareStage
operator++(SceneManagerModule::ESceneManagerPrepareStage& leEnumIndex, int)
{
    const SceneManagerModule::ESceneManagerPrepareStage leOld = leEnumIndex;
    leEnumIndex = static_cast<SceneManagerModule::ESceneManagerPrepareStage>(leEnumIndex + 1);
    CGS_ASSERT_AT(leEnumIndex <= SceneManagerModule::E_SCENEMANAGER_PREPARE_DONE,
                  "leEnumIndex <= SceneManagerModule::E_SCENEMANAGER_PREPARE_DONE",
                  KAC_SCENE_STAGE_ASSERT_FILE, 686);
    return leOld;
}

__declspec(noinline) SceneManagerModule::ESceneManagerReleaseStage
operator++(SceneManagerModule::ESceneManagerReleaseStage& leEnumIndex, int)
{
    const SceneManagerModule::ESceneManagerReleaseStage leOld = leEnumIndex;
    leEnumIndex = static_cast<SceneManagerModule::ESceneManagerReleaseStage>(leEnumIndex + 1);
    CGS_ASSERT_AT(leEnumIndex <= SceneManagerModule::E_SCENEMANAGER_RELEASE_DONE,
                  "leEnumIndex <= SceneManagerModule::E_SCENEMANAGER_RELEASE_DONE",
                  KAC_SCENE_STAGE_ASSERT_FILE, 687);
    return leOld;
}

// ARTIST 828D13E0. The failed sub-manager keeps its stage for the next call.
bool SceneManagerModule::Prepare(SpatialPartitionConstructParams* lpConstructParams,
                                 rw::IResourceAllocator* lpSceneAllocator,
                                 rw::IResourceAllocator* lpCacheAllocator,
                                 CgsMemory::LinearMalloc* lpLinearAllocator)
{
    switch (mePrepareStage)
    {
    case E_SCENEMANAGER_PREPARE_DONE:
        mePrepareStage = E_SCENEMANAGER_PREPARE_START;
    case E_SCENEMANAGER_PREPARE_START:
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_MANAGER:
        if (!ModuleSingleBuffered::Prepare())
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_ENTITY_MANAGER:
        if (!mEntityManager.Prepare())
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_VOLUME_MANAGER:
        if (!mVolumeManager.Prepare())
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_CACHE_MANAGER:
        if (!mTriangleCacheManager.Prepare(lpCacheAllocator))
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_TRI_COLLISION_MANAGER:
        if (!mTriangleCollisionManager.Prepare(lpLinearAllocator, 512))
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_SCENE_GRAPH_MODULE:
        if (!mSpatialPartitionManager.Prepare(lpConstructParams, lpSceneAllocator))
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_OVERLAP_GENERATION_MODULE:
        CreateCullingTable(lpSceneAllocator);
        if (!mOverlapGenerator.Prepare(mCullingGroupManager.GetVolumeInstanceCullingGroup(),
                                       mCullingGroupManager.GetCullingTable()))
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_OVERLAP_CULLING_MODULE:
        if (!mOverlapCuller.Prepare(&mEntityManager, &mVolumeManager))
            return false;
        mePrepareStage++;
    case E_SCENEMANAGER_PREPARE_FINE_INTERSECTION_TEST_MODULE:
        if (!mFineIntersectionTestModule.Prepare(&mEntityManager, &mVolumeManager))
            return false;
        mePrepareStage++;
        meReleaseStage = E_SCENEMANAGER_RELEASE_START;
        return true;
    default:
        CGS_FAIL_AT("Unrecognised release state", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 302);
        return false;
    }
}

// ARTIST 828C7220. Cases five through eight only advance the release stage.
bool SceneManagerModule::Release()
{
    switch (meReleaseStage)
    {
    case E_SCENEMANAGER_RELEASE_START:
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_FINE_INTERSECTION_TEST_MODULE:
        if (!mFineIntersectionTestModule.Release())
            return false;
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_OVERLAP_CULLING_MODULE:
        if (!mOverlapCuller.Release())
            return false;
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_OVERLAP_GENERATION_MODULE:
        if (!mOverlapGenerator.Release())
            return false;
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_SCENE_GRAPH_MODULE:
        if (!mSpatialPartitionManager.Release())
            return false;
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_VOLUME_MANAGER:
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_ENTITY_MANAGER:
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_TRI_COLLISION_MANAGER:
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_CACHE_MANAGER:
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_MANAGER:
        if (!ModuleSingleBuffered::Release())
            return false;
        meReleaseStage++;
    case E_SCENEMANAGER_RELEASE_DONE:
        mePrepareStage = E_SCENEMANAGER_PREPARE_START;
        return true;
    default:
        CGS_FAIL_AT("Unrecognised release state", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 427);
        return false;
    }
}

// ARTIST 828C73D8 and DecFIGS CgsSceneManagerModule.cpp:571.
void SceneManagerModule::StartUpdateTriangleCache(CgsModule::IOBufferStack* lpInputBufferStack,
                                                  CgsModule::IOBufferStack* lpOutputBufferStack,
                                                  const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
                                                  BaseCollisionGenerator* lpCollisionGenerator)
{
    CGS_ASSERT_AT(lpInputBufferStack != NULL, "lpInputBufferStack != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 573);
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 574);

    mpTriangleCacheCollisionGenerator = lpCollisionGenerator;

    lpSceneInputBuffer->LockForRead();
    const SceneManagerIO::InSceneUpdateInterface* lpScene = lpSceneInputBuffer->GetInSceneUpdateInterface();
    mTriangleCacheManager.ProcessRemoveFromCacheEvents(*lpScene);
    mTriangleCacheManager.ProcessAddToCacheEvents(lpScene->mAddToCacheQueue);
    mTriangleCollisionManager.ProcessAddPolySoupListEvents(lpScene->mAddPolySoupListQueue);
    mTriangleCollisionManager.ProcessClearPolySoupListEvents(lpScene->mClearPolySoupListsQueue);
    mTriangleCacheManager.ProcessUpdateCachedPositionEvents(lpScene->mUpdateCachedPositionQueue);
    mTriangleCacheManager.StartUpdateTriangleCaches(mpTriangleCacheCollisionGenerator,
                                                    mTriangleCollisionManager.GetPolySoupListSpacialMap());
    lpSceneInputBuffer->UnlockForRead();
}

// ===========================================================================
// SceneManagerModule::EndUpdateTriangleCache @ 0x828C7500
//
// Forward to the triangle-cache manager with the cached collision generator the
// matching StartUpdateTriangleCache stashed, and the triangle-collision scene.
// ===========================================================================
void SceneManagerModule::EndUpdateTriangleCache(CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                                CgsModule::IOBufferStack* /*lpOutputBufferStack*/)
{
    // X360 tail-call: TriangleCacheManager::EndUpdateTriangleCaches(&mTriangleCacheManager,
    //   mpTriangleCacheCollisionGenerator, &mTriangleCollisionManager's collision scene).
    mTriangleCacheManager.EndUpdateTriangleCaches(mpTriangleCacheCollisionGenerator,
                                                  &mTriangleCollisionManager);
}

// ===========================================================================
// SceneManagerModule::ProcessSetVolumeInstanceCullingGroupEvent @ 0x828CF8E8
//
// Resolve the event's volume-instance id to its pool index and store the requested
// culling group on that instance. Asserts the input buffer, that the instance was
// found, and that the index is in range.
//
// ⭐ RETYPED 2026-08-19 (wave Q5 / E1a) -- see the declaration's note. The two fitted
// placeholder parameter types are gone, so the event is now read through its own named
// members (InEventSetVolumeInstanceCullingGroup::mVolumeInstanceId / mCullingGroup)
// instead of a `const u32*` view over the buffer. Behaviour is unchanged: the X360 loads
// the 64-bit id (`ld r4,0(r28)`) and the third word (`lwz r11,8(r28)`), then stores that
// word's low byte with `stbx`.
// ===========================================================================
void SceneManagerModule::ProcessSetVolumeInstanceCullingGroupEvent(
    const SceneManagerIO::InEventSetVolumeInstanceCullingGroup& lrEvent,
    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1080);

    const s32 liVolumeInstIndex = mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolumeInstanceId);
    if (liVolumeInstIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        CGS_ASSERT_AT(liVolumeInstIndex < KI_MAX_NUM_VOLUME_INSTANCES,
                      "liVolumeInstIndex < KI_MAX_NUM_VOLUME_INSTANCES",
                      KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1087);
        mCullingGroupManager.GetVolumeInstanceCullingGroup()[liVolumeInstIndex] =
            static_cast<u8>(lrEvent.mCullingGroup);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1094);
    }
}

// ===========================================================================
// SceneManagerModule::UpdateContactGeneration @ 0x828D5CA0
//
// The per-frame contact-generation pipeline:
//   generate overlap pairs -> bridge to the culler -> cull -> bridge results to the
//   scene output buffer + the tri-cache. Each stage is bracketed by a CPU perfmon
//   region; the IO buffers are pushed/popped on the in/out buffer stacks.
//
// SCOPE NOTE: the X360 threads the overlap pairs through a chain of sub_823B* helper
// passes (the SceneSweeper sort/sweep/build-colliding-pairs bridge funcs) and reads
// the culler's contact count for a debug log line. Those bridge helpers + the
// truncated-name accessors live in the SceneManager bridge TU; this body reconstructs
// the pipeline at the IO-buffer + named-stage level the SceneManagerModule owns.
// ===========================================================================
void SceneManagerModule::UpdateContactGeneration(CgsModule::IOBufferStack* lpInputBufferStack,
                                                 CgsModule::IOBufferStack* lpOutputBufferStack,
                                                 const SceneManagerIO::InputBuffer_Update*  lpSceneInputBuffer,
                                                 SceneManagerIO::OutputBuffer*  lpSceneOutputBuffer)
{
    ScopedPerfMon lUpdate(siContactGen_UpdatePerfMon);

    CGS_ASSERT_AT(lpInputBufferStack != NULL,  "lpInputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 468);
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 469);
    CGS_ASSERT_AT(lpSceneInputBuffer != NULL,  "lpSceneInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 470);
    CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 471);

    CgsModule::IOBufferStack* lpInStack  = lpInputBufferStack;
    CgsModule::IOBufferStack* lpOutStack = lpOutputBufferStack;

    // --- allocate the pipeline IO buffers on the in/out stacks ---
    OverlapCullingIO::InputBuffer*     lpCullInput   = 0;
    OverlapCullingIO::OutputBuffer*    lpCullOutput  = 0;
    OverlapGenerationIO::OutputBuffer* lpGenOutput   = 0;
    {
        ScopedPerfMon lIoBuffers(siContactGen_IOBuffersPerfMon);
        lpInStack->CreateIOBuffer(&lpCullInput,  "OverlapCulling");
        lpOutStack->CreateIOBuffer(&lpCullOutput, "OverlapCulling");
        lpOutStack->CreateIOBuffer(&lpGenOutput,  "OverlapGeneration");
    }

    // --- generate overlap pairs ---
    {
        ScopedPerfMon lGenerate(siContactGen_GenerateOverlapsPerfMon);
        mOverlapGenerator.GenerateOverlaps(lpGenOutput, &mEntityManager);
    }

    // --- bridge generation -> culling input ---
    {
        ScopedPerfMon lBridges(siContactGen_BridgesPerfMon);
        // ⭐ CASTS RETIRED 2026-08-19 (wave Q5 / E1a, following cluster F1's header retype of
        // the three BridgeOverlap* declarations): the parameters are now the console's real
        // buffer types, so the pointers go through unmodified. The three reinterpret_casts
        // that stood here were the price of the old `(OutputBuffer*, OutputBuffer*)` fitting.
        // The console's 2-buffer lock helper pair around the bridge (sub_823B6FE0 @0x828D5E3C:
        // LockForWrite(cullIn) + LockForRead(genOut); sub_823B7060 @0x828D5E58 unlocks in
        // reverse). Every accessor the bridge calls carries the console's own lock tripwire
        // ('Not locked for reading/writing'), so these brackets are load-bearing, not tidy.
        // (wave Q5 round-3 integration, 2026-08-19; registers resolved in f1.owner.md section 8)
        lpCullInput->LockForWrite();
        lpGenOutput->LockForRead();
        BridgeOverlapGenerationToOverlapCulling(lpCullInput, lpGenOutput);
        lpGenOutput->UnlockForRead();
        lpCullInput->UnlockForWrite();
    }

    // --- the query accumulator the culler writes alongside its output ---
    ContactGenerator::QueryAccumulator* lpQueryAccumulator = 0;
    {
        ScopedPerfMon lIoBuffers(siContactGen_IOBuffersPerfMon);
        lpInStack->CreateIOBuffer(&lpQueryAccumulator, "QueryAccumulator");
    }

    // --- cull the overlaps ---
    {
        ScopedPerfMon lCull(siContactGen_CullOverlapsPerfMon);
        mOverlapCuller.CullOverlaps(lpCullInput, lpCullOutput);
    }

    // --- bridge culler + generation results to the scene output buffer ---
    {
        ScopedPerfMon lBridges(siContactGen_BridgesPerfMon);
        // The console's 3-buffer lock helper pair (sub_823B70E0 @0x828D5F20: LockForWrite(sceneOut)
        // + LockForRead(cullOut) + LockForRead(genOut); sub_823B7190 @0x828D5FB0 unlocks in
        // reverse). Between them the console also prints the debug-only 'Contact count from
        // culler: N' line (0x828D5F48, gated on byte_83085B30 && gxMessageFilterFlags&1).
        lpSceneOutputBuffer->LockForWrite();
        lpCullOutput->LockForRead();
        lpGenOutput->LockForRead();
        BridgeOverlapCullerToOutputBuffer(lpSceneOutputBuffer, lpCullOutput);
        BridgeOverlapGenerationToOutputBuffer(lpSceneOutputBuffer, lpGenOutput);
        lpGenOutput->UnlockForRead();
        lpCullOutput->UnlockForRead();
        lpSceneOutputBuffer->UnlockForWrite();
    }

    // --- tear down the pipeline IO buffers (reverse order) ---
    {
        ScopedPerfMon lIoBuffers(siContactGen_IOBuffersPerfMon);
        lpInStack->DestroyIOBuffer(&lpQueryAccumulator);
        lpInStack->DestroyIOBuffer(&lpCullInput);
        lpOutStack->DestroyIOBuffer(&lpGenOutput);
        lpOutStack->DestroyIOBuffer(&lpCullOutput);
    }

    (void)lpSceneInputBuffer;
}

// ===========================================================================
// SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules @ 0x828D1F88
//   (1614 insns. Console home CgsSceneManagerBridgeFunctions.cpp:58 -- its three
//    null tripwires bake lines :60 / :61 / :62.)
//
// The scene input's InSceneUpdateInterface is a batch of 25 producer queues; this fans
// them out into the sub-modules.
//
// ⭐ WAVE Q5 / CLUSTER E1a (2026-08-19) -- THE VOLUME LEGS LANDED. Until this wave the
// body had only the entity legs and the triangle-cache/poly-soup legs, so every queued
// AddDynamicVolume / AddVolumeInstance / AddForCollision / SetVolumeInstanceTransform
// event was dropped with the frame's buffer and NOTHING in the scene ever became a
// VolumeInstance -- the first of the three missing layers between a registered prop
// volume and a car-vs-prop contact.
//
// ⭐ WAVE Q5 / CLUSTER RMLEG (2026-08-19) -- THE THREE REMOVAL LEGS LANDED (3, 4's volume
// half, 5). All 23 legs are live.
// This closed a LIVE boot assert: with no removal leg, no VolumeInstanceId was ever taken
// out of mVolumeInstanceIdToIndex, so the game re-creating the player car (colour change /
// HIDE_ONLINE remove+create) drove ActiveRaceCar::RemoveFromScene -> RemoveVolumeInstance /
// RemoveVolume / RemoveForCollision / RemoveEntity, all of which were dropped, and the next
// AddToScene fired "2 elements with the same key inserted" in
// IndexedHashTable<VolumeInstanceId,u32,509>::Insert from EntityManager::AddVolumeInstance.
//
// ---- THE CONSOLE'S LEG ORDER (each `bl` read off the raw asm), reproduced below -------
//    1  0x828D20A4  mRemoveVolumeQueue                 -> VolumeManager::RemoveVolume
//    2  0x828D20DC  mRemoveForCollisionQueue           -> ProcessRemoveForCollisionEvent
//    3  0x828D21C4  mRemoveVolumeInstanceQueue         -> EntityManager::RemoveVolumeInstance
//    4  0x828D279C  mRemoveEntityQueue                 -> RemoveAllEntityVolumeInstances
//                   0x828D27B8 partition vtbl+0x3C (RemoveEntityFromGraph)
//                   0x828D2838 EntityManager::RemoveEntity
//    5  0x828D28FC  mRemoveAllEntitiesQueue            -> RemoveAllOwnerVolumeInstances
//    6  0x828D292C  [lbPrepare] mRemoveFromCacheQueue  -> TriangleCacheManager
//    7  0x828D2A10  mAddEntityQueue                    -> EntityManager::AddEntity
//                   0x828D2B70 partition AllocEntity, 0x828D2BAC vtbl+0x38 AddEntityToGraph
//    8  0x828D2C2C  mAddDynamicVolumeQueue             -> VolumeManager::AddDynamicVolume
//    9  0x828D2C78  mAddVolumeInstanceQueue            -> EntityManager::AddVolumeInstance
//   10  0x828D2D28  mAddForCollisionQueue              -> ProcessAddForCollisionEvent
//   11  0x828D2D5C  [lbPrepare] mAddToCacheQueue       -> TriangleCacheManager
//       0x828D2D74  [lbPrepare] mAddPolySoupListQueue  -> TriangleCollisionManager
//       0x828D2D90  [lbPrepare] the INLINED ProcessClearPolySoupListEvents
//   12  0x828D2E64  mReplaceDynamicVolumeQueue         -> VolumeManager::ReplaceDynamicVolume
//   13  0x828D30A0  mSetEntityRadiusQueue              -> partition vtbl+0x30
//   14  0x828D31A8  mClearCullingTableQueue            -> the culling table's own words
//   15  0x828D3230  mSetCullingGroupPairQueue          -> CullingGroupManager::SetCullingGroupPair
//   16  0x828D32D0  mSetVolumeInstanceCullingGroupQueue-> ProcessSetVolumeInstanceCullingGroupEvent
//   17  0x828D34E8  mUpdatePositionQueue               -> partition vtbl+0x2C
//   18  0x828D358C  mSetVolumeInstanceTransformQueue   -> EntityManager::SetVolumeInstanceTransform
//                   0x828D35C8 SetVolumePadding, 0x828D35DC UpdateCollisionBody
//   19  0x828D368C  mSetPaddingQueue                   -> ProcessSetPaddingEvent
//   20  0x828D3730  mClearEntityPaddingQueue           -> ProcessClearEntityPaddingEvent
//   21  0x828D37D4  mForceNoPaddingQueue               -> ProcessForceNoPaddingEvent
//   22  0x828D3874  mAddVolumeInstanceForCachingQueue  -> ProcessAddVolumeInstanceForCachingEvent
//   23  0x828D38A8  [lbPrepare] mUpdateCachedPositionQueue -> TriangleCacheManager
//
// ---- WHAT IS BEHIND `lbPrepare` -- and what is NOT ------------------------------------
// ONLY the four triangle-cache / poly-soup legs (6, 11, 23) are gated. Measured:
//     0x828D1FA4  stb r7, arg_37(r1)          <- lbPrepare, the 5th register argument
//     0x828D290C  lbz r11, arg_37 ; beq       -> skips leg 6
//     0x828D2D44  lwz r11, var_188 ; beq      -> skips leg 11 (the same latched byte)
//     0x828D388C  lwz r11, var_188 ; beq      -> skips leg 23
// EVERY volume leg runs on the per-frame pass. The bridge owns the cache queues on the
// PREPARE passes and StartUpdateTriangleCache @0x828C73D8 owns them per frame; nothing
// double-drains. (Why the cache legs matter at all: VehicleManager::PrepareTriangleCache
// @0x82615BA0 and WorldModule::PrepareWorldCollision @0x827C9478 each stage their events
// into a scene input buffer they create AND destroy inside one call, with
// UpdateScene(..., lbPrepare = TRUE) the only consumer in between -- landed 2026-08-10,
// runtime-witnessed at 396 poly-soup zones + 28 cache registrations.)
//
// ---- THE SPATIAL PARTITION IS PER-LEG, NOT WHOLE-BODY (behaviour preserved) -----------
// The previous revision fetched the partition and `return`ed early when it was null,
// which is a PC guard the console does not have (the console loads module+0x280 and
// calls straight through it). That early return sat ABOVE every volume leg, so wiring
// the volume legs underneath it would have made a missing entity octree silently
// suppress the whole collision-volume registry -- an absent partition has nothing to do
// with volumes. The guard is therefore now per-leg, on exactly the four legs that use
// the partition (4, 7, 13, 17). Behaviour for those four is bit-identical to the early
// return; the volume legs simply no longer depend on it.
//
// ===========================================================================
void SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules(
    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput,
    SpatialPartitionIO::InputBuffer_Update* /*lpSpatialPartitionInput*/,
    const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
    bool lbPrepare)
{
    // The console's three tripwires, in its order (BridgeFunctions.cpp:60/:61/:62). The
    // spatial-partition one is deliberately NOT reproduced: this tree applies the entity
    // legs straight to the partition rather than restaging them through a
    // SpatialPartitionIO::InputBuffer_Update, so UpdateScene never creates that buffer and
    // asserting on it would fire every frame. See UpdateScene's own FLAG.
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 60);
    CGS_ASSERT_AT(lpSceneInputBuffer != NULL, "lpSceneInputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 62);
    if (lpSceneInputBuffer == NULL)
    {
        return;
    }

    const SceneManagerIO::InSceneUpdateInterface* lpScene =
        lpSceneInputBuffer->GetInSceneUpdateInterface();
    if (lpScene == NULL)
    {
        return;
    }

    // Fetched once, used by legs 4 / 7 / 13 / 17 only (see the per-leg note above).
    SpatialPartition* lpPartition = mSpatialPartitionManager.GetSpatialPartition();

    // ---- leg 1: remove volumes (X360 0x828D2084..0x828D20B0) --------------------------
    {
        const s32 liCount = lpScene->mRemoveVolumeQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            // `ld r4, 0(event)` -- the whole 64-bit VolumeId.
            mVolumeManager.RemoveVolume(lpScene->mRemoveVolumeQueue.GetEvent(liEvent).mVolumeId);
        }
    }

    // ---- leg 2: remove-for-collision (X360 0x828D20C4..0x828D20E8) --------------------
    {
        const s32 liCount = lpScene->mRemoveForCollisionQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessRemoveForCollisionEvent(lpScene->mRemoveForCollisionQueue.GetEvent(liEvent),
                                           lpOverlapGenerationInput);
        }
    }

    // ---- leg 3: remove volume instances (X360 0x828D214C..0x828D21FC) -----------------
    // ⭐ LANDED 2026-08-19 (wave Q5 / cluster RMLEG). The console inlines
    // EntityManager::RemoveVolumeInstance(id) here as the trio
    //   0x828D21C4 GetVolumeInstanceIndexByID -> 0x828D21D4 RemoveVolumeInstanceFromEntity
    //   -> 0x828D21E0 mVolumeInstanceIdToIndex.Remove -> 0x828D21EC mVolumeInstancePool.FreeObject
    // and that method (DWARF CgsEntityManager.h:120) now exists, so the leg is three lines.
    // ⚠️ THIS LEG IS THE FIX FOR THE LIVE BOOT ASSERT "2 elements with the same key
    // inserted" in IndexedHashTable<VolumeInstanceId,u32,509>::Insert: without it nothing
    // ever removed a key, so ActiveRaceCar::RemoveFromScene followed by AddToScene (colour
    // change / HIDE_ONLINE remove+create) re-inserted the car's own slot-0 id.
    {
        const s32 liCount = lpScene->mRemoveVolumeInstanceQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            // `ldx r31, r28, r11` -- the whole 64-bit VolumeInstanceId.
            mEntityManager.RemoveVolumeInstance(
                lpScene->mRemoveVolumeInstanceQueue.GetEvent(liEvent).mVolumeInstanceId);
        }
    }

    // ---- leg 4: remove entities (X360 0x828D22B0..0x828D2854) -------------------------
    // X360 order: a slot has to be free before the adds run.
    // ARTIST reads the event flag at 0x828D2784 and removes the volume instances
    // before unlinking the entity from the partition and freeing it.
    // The whole-leg `if (lpPartition != NULL)` is gone: only the graph unlink needs the
    // partition, and a missing octree must not suppress the volume registry (same reasoning
    // as the per-leg partition note in the banner).
    {
        const CgsModule::EventQueue<SceneManagerIO::InEventRemoveEntity, 10000>& lrQueue =
            lpScene->GetRemoveEntityQueue();
        const s32 liCount = lrQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventRemoveEntity& lrEvent = lrQueue.GetEvent(liEvent);
            const u16 lu16EntityIndex = mEntityManager.GetEntityIndexByID(lrEvent.mEntityId);
            if (lu16EntityIndex == KU16_INVALID_ENTITY_INDEX)
            {
                continue;   // never registered (or already retired)
            }
            if (lrEvent.mbRemoveVolumeInstances)                             // 0x828D2784
            {
                RemoveAllEntityVolumeInstances(lu16EntityIndex,
                                               lpOverlapGenerationInput);   // 0x828D279C
            }
            if (lpPartition != NULL)
            {
                lpPartition->RemoveEntityFromGraph(lu16EntityIndex);  // 0x828D27B8
            }
            mEntityManager.RemoveEntity(lu16EntityIndex);         // 0x828D2838
        }
    }

    // ---- leg 5: remove all entities of an owner (X360 0x828D2884..0x828D2908) ---------
    // ⭐ LANDED 2026-08-19 (wave Q5 / cluster RMLEG). One event = one owner byte
    // (`lbzx r4, r11, r31` @0x828D28F8); the whole sweep lives in the callee.
    {
        const s32 liCount = lpScene->mRemoveAllEntitiesQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            RemoveAllOwnerVolumeInstances(
                lpScene->mRemoveAllEntitiesQueue.GetEvent(liEvent).mu8Owner,
                lpOverlapGenerationInput);                                  // 0x828D28FC
        }
    }

    // ---- leg 6: [lbPrepare] the triangle cache's slot RELEASES ------------------------
    // ⭐ ADDED 2026-08-10 (producer wave); the `lbPrepare` gate is the console's own, and
    // the ORDER (release before claim) is what makes a slot released and re-taken in one
    // frame land correctly -- Remove's dev cross-checks depend on it.
    if (lbPrepare)
    {
        mTriangleCacheManager.ProcessRemoveFromCacheEvents(*lpScene);
    }

    // ---- leg 7: add entities ---------------------------------------------------------
    // Note the X360 calls the partition DIRECTLY (module+0x280) for this leg rather than
    // routing it through the spatial-partition update queue -- reproduced.
    if (lpPartition != NULL)
    {
        const CgsModule::EventQueue<SceneManagerIO::InEventAddEntity, 5120>& lrQueue =
            lpScene->GetAddEntityQueue();
        const s32 liCount = lrQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventAddEntity& lrEvent = lrQueue.GetEvent(liEvent);

            const u16 lu16Index = mEntityManager.AddEntity(lrEvent.mEntityId);
            CGS_ASSERT(lu16Index < KI_MAX_NUM_ENTITIES, "Out of bounds entity index from entity ");
            if (lu16Index >= KI_MAX_NUM_ENTITIES)
            {
                continue;
            }

            SpatialPartitionEntityLink* lpNewEntity =
                lpPartition->AllocEntity(lu16Index,
                                         static_cast<u32>(lrEvent.miField14),
                                         lrEvent.mTransformLane,
                                         lrEvent.mfField18);
            if (lpNewEntity == NULL)
            {
                CGS_FAIL_AT("lpNewEntity != NULL", CGS_ARTIST_FILE_CGSSPATIALPARTITION_H, 461);
                continue;
            }
            lpPartition->AddEntityToGraph(lu16Index);
        }
    }

    // ---- leg 8: add dynamic volumes (X360 0x828D2BE8..0x828D2C38) ---------------------
    // `ld r4,0(event)` id, `lbz r5,8(event)` type flags, `r6 = event + 0x10` -- the 128-byte
    // serialised rw collision-volume image the producer memcpy'd in. The console asserts
    // `lpVolume != NULL` (BridgeFunctions.cpp:206) on that INTERIOR pointer, which can only
    // be null if the event itself is; kept as the console has it. AddDynamicVolume's return
    // (the volume-pool index) is discarded here -- the owner learns it through the
    // AddVolumeInstance event it posts next.
    {
        const s32 liCount = lpScene->mAddDynamicVolumeQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventAddDynamicVolume& lrEvent =
                lpScene->mAddDynamicVolumeQueue.GetEvent(liEvent);

            const rw::collision::Volume* lpVolume = lrEvent.mVolumeBuffer.GetVolume();
            CGS_ASSERT_AT(lpVolume != NULL, "lpVolume != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 206);

            mVolumeManager.AddDynamicVolume(lrEvent.mVolumeId, lrEvent.mxVolumeTypeID, lpVolume);
        }
    }

    // ---- leg 9: add volume instances (X360 0x828D2C58..0x828D2C84) --------------------
    // `ld r4,0` id, `ld r5,8` volume id, `r6 = event + 0x10` the world transform.
    {
        const s32 liCount = lpScene->mAddVolumeInstanceQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventAddVolumeInstance& lrEvent =
                lpScene->mAddVolumeInstanceQueue.GetEvent(liEvent);

            mEntityManager.AddVolumeInstance(lrEvent.mVolumeInstanceId,
                                             lrEvent.mVolumeId,
                                             lrEvent.mTransform);
        }
    }

    // ---- leg 10: add-for-collision (X360 0x828D2CB0..0x828D2D38) ----------------------
    // ⭐ THE LEG THE WHOLE WAVE IS ABOUT: this is what turns a registered prop volume into
    // a body the sweep-and-prune broad phase can see.
    {
        const s32 liCount = lpScene->mAddForCollisionQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessAddForCollisionEvent(lpScene->mAddForCollisionQueue.GetEvent(liEvent),
                                        lpOverlapGenerationInput);
        }

        // [DIAG] NOT IN THE X360 BINARY -- the wave's own "did the middle come alive?"
        // line. One-shot on the first event ever drained, then a per-100 running count.
    }

    // ---- leg 11: [lbPrepare] the triangle cache's slot CLAIMS + the static world -------
    // ⭐ The poly-soup registration (and therefore the partition rebuild) runs BEFORE the
    // cache fill, so the first frame that registers a soup list also gets a usable spatial
    // map. Without this leg the 396 InEventAddPolySoupList events WorldModule::
    // PrepareWorldCollision stages were dropped every load and numLeafNodes stayed 0.
    if (lbPrepare)
    {
        mTriangleCacheManager.ProcessAddToCacheEvents(lpScene->mAddToCacheQueue);

        mTriangleCollisionManager.ProcessAddPolySoupListEvents(lpScene->mAddPolySoupListQueue);
        // ⭐ ADDED 2026-08-19 (E1a): the console INLINES ProcessClearPolySoupListEvents right
        // here (0x828D2D78 `lwz r11, scene+0xC7DE8` == mClearPolySoupListsQueue's length word,
        // then FreeAll / PolygonSoupListSpatialMap::Clear / `stw 0, 0x78`). The sibling
        // StartUpdateTriangleCache @0x828C73D8 already calls the real method; this leg was the
        // one omission left in the group and is restored by name, not by the inlined form.
        mTriangleCollisionManager.ProcessClearPolySoupListEvents(lpScene->mClearPolySoupListsQueue);
    }

    // ---- leg 12: replace dynamic volumes (X360 0x828D2E24..0x828D2E70) ----------------
    {
        const s32 liCount = lpScene->mReplaceDynamicVolumeQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventReplaceDynamicVolume& lrEvent =
                lpScene->mReplaceDynamicVolumeQueue.GetEvent(liEvent);

            const rw::collision::Volume* lpVolume = lrEvent.mVolumeBuffer.GetVolume();
            CGS_ASSERT_AT(lpVolume != NULL, "lpVolume != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 280);   // BridgeFunctions.cpp:280

            mVolumeManager.ReplaceDynamicVolume(lrEvent.mVolumeId, lpVolume);
        }
    }

    // ---- leg 13: radius updates ------------------------------------------------------
    if (lpPartition != NULL)
    {
        const CgsModule::EventQueue<SceneManagerIO::InEventSetEntityRadius, 512>& lrQueue =
            lpScene->GetSetEntityRadiusQueue();
        const s32 liCount = lrQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventSetEntityRadius& lrEvent = lrQueue.GetEvent(liEvent);
            const u16 lu16EntityIndex = mEntityManager.GetEntityIndexByID(lrEvent.mEntityId);
            if (lu16EntityIndex != KU16_INVALID_ENTITY_INDEX)
            {
                lpPartition->SetEntityRadius(lu16EntityIndex, lrEvent.mfRadius);
            }
        }
    }

    // ---- leg 14: clear the culling table (X360 0x828D30C4..0x828D31F8) ----------------
    // The console asserts a multiple-clear tripwire on the QUEUE LENGTH (`cmpwi r28,1 ; ble`
    // -> BridgeFunctions.cpp:298) and then walks the queue anyway, filling every packed word
    // of the adjacency grid with -1 when the event's mbCullAll byte is set and with 0 when it
    // is not (`li r9,0xC ; stwx <-1|0>, table, r9 ; addi r9,r9,4` bounded by `lwz r8,8(table)`
    // == muWordCount, i.e. the words start at table+0xC == maBits).
    {
        const s32 liCount = lpScene->mClearCullingTableQueue.GetLength();
        // Console message read out of .rdata (0x820F6B90) rather than copied from IDA's
        // 39-char-truncated listing comment -- including its own typo and trailing newline.
        CGS_ASSERT_AT(liCount <= 1,
                   "Scene manager recieved multiple clear culling table events in one frame\n", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 298);
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventClearCullingTable& lrEvent =
                lpScene->mClearCullingTableQueue.GetEvent(liEvent);

            rw::BitTable::Storage* lpTable = mCullingGroupManager.GetCullingTable();
            if (lpTable == NULL)
            {
                continue;   // PC guard: the console reads module+0x3A6EA0+0x13BC unchecked
            }
            const u32 luFill = lrEvent.mbCullAll ? 0xFFFFFFFFu : 0u;
            for (u32 luWord = 0; luWord < lpTable->muWordCount; ++luWord)
            {
                lpTable->maBits[luWord] = luFill;
            }
        }
    }

    // ---- leg 15: culling-group pairs (X360 0x828D3210..0x828D323C) --------------------
    // PropEntityModule::InitializePropPhysicsData @0x822DA840 posts seven of these, including
    // CARS x PROPS. The adjacency grid this fills is what SceneSweeper::BuildCollidingPairs
    // @0x828C2190 reads to STAMP each pair's mbCull -- it does NOT accept or reject pairs itself;
    // the stamped verdict gates the NARROW phase (CgsOverlapCullingModule.cpp:569,
    // `if (!lPair.mbCull)`). Without this leg the grid keeps whatever leg 14's fill left in it, so
    // every pair carries that one default verdict instead of its own group pair's.
    //
    {
        const s32 liCount = lpScene->mSetCullingGroupPairQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventSetCullingGroupPair& lrEvent =
                lpScene->mSetCullingGroupPairQueue.GetEvent(liEvent);

            mCullingGroupManager.SetCullingGroupPair(lrEvent.mCullingGroupA, lrEvent.mCullingGroupB,
                                                     lrEvent.mbCull);
        }
    }

    // ---- leg 16: per-instance culling group (X360 0x828D3258..0x828D32E0) -------------
    {
        const s32 liCount = lpScene->mSetVolumeInstanceCullingGroupQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessSetVolumeInstanceCullingGroupEvent(
                lpScene->mSetVolumeInstanceCullingGroupQueue.GetEvent(liEvent),
                lpOverlapGenerationInput);
        }
    }

    // ---- leg 17: position updates ----------------------------------------------------
    if (lpPartition != NULL)
    {
        const CgsModule::EventQueue<SceneManagerIO::InEventSetEntityPosition, 1024>& lrQueue =
            lpScene->GetUpdatePositionQueue();
        const s32 liCount = lrQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventSetEntityPosition& lrEvent = lrQueue.GetEvent(liEvent);
            const u16 lu16EntityIndex = mEntityManager.GetEntityIndexByID(EntityId(lrEvent.mEntityId));
            if (lu16EntityIndex != KU16_INVALID_ENTITY_INDEX)
            {
                lpPartition->SetEntityPosition(lu16EntityIndex, lrEvent.mPosition);
            }
        }
    }

    // ---- leg 18: volume-instance transforms (X360 0x828D3534..0x828D35E8) -------------
    // ⭐ THE PER-FRAME MOTION LEG: this is how a moving car's (and a moving prop's) box
    // follows it. Four steps, in the console's order:
    //   1. SetVolumeInstanceTransform overwrites the instance's world matrix and RETURNS the
    //      translation delta (sret in r3 @0x828D3574, this in r4);
    //   2. the delta is clamped lane-wise into the swept-padding range and becomes the
    //      instance's broad-phase padding (`vmaxfp128` against a splat of flt_82006D70 then
    //      `vminfp` against a splat of flt_82001D9C -- both read out of the shipped image:
    //      0xc0000000 == -2.0f and 0x40000000 == +2.0f; the w lane of BOTH bounds is the
    //      stack zero at 0x828D357C/0x828D3584, so the clamped w lane is 0);
    //   3. SetVolumePadding stores it;
    //   4. UpdateCollisionBody re-posts box+padding to the generator's UpdateBody queue.
    //
    // ⚠️ MEASURED REDUNDANCY, recorded rather than smoothed: the console calls
    // GetVolumeInstanceIndexByID TWICE with identical arguments (0x828D354C and 0x828D35A0)
    // and the FIRST result is provably dead -- r3 is overwritten at 0x828D3574 by the sret
    // pointer before any use. It is a pure const hash lookup with no side effects, so the
    // single call below is behaviour-identical.
    {
        const s32 liCount = lpScene->mSetVolumeInstanceTransformQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            const SceneManagerIO::InEventSetVolumeInstanceTransform& lrEvent =
                lpScene->mSetVolumeInstanceTransformQueue.GetEvent(liEvent);

            const Vector3 lPositionDelta =
                mEntityManager.SetVolumeInstanceTransform(lrEvent.mVolumeInstanceId,
                                                          lrEvent.mTransform);

            const s32 liVolumeInstanceIndex =
                mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolumeInstanceId);

            const Vector3 lMinSweptPadding(-2.0f, -2.0f, -2.0f);
            const Vector3 lMaxSweptPadding(2.0f, 2.0f, 2.0f);
            mEntityManager.SetVolumePadding(
                liVolumeInstanceIndex,
                rw::math::vpu::Clamp(lPositionDelta, lMinSweptPadding, lMaxSweptPadding));

            UpdateCollisionBody(liVolumeInstanceIndex, lrEvent.mVolumeInstanceId,
                                lpOverlapGenerationInput);
        }
    }

    // ---- leg 19: explicit padding (X360 0x828D3614..0x828D369C, stride 0x20) ----------
    {
        const s32 liCount = lpScene->mSetPaddingQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessSetPaddingEvent(lpScene->mSetPaddingQueue.GetEvent(liEvent),
                                   lpOverlapGenerationInput);
        }
    }

    // ---- leg 20: clear an entity's padding (X360 0x828D36B8..0x828D3740, stride 4) ----
    {
        const s32 liCount = lpScene->mClearEntityPaddingQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessClearEntityPaddingEvent(lpScene->mClearEntityPaddingQueue.GetEvent(liEvent),
                                           lpOverlapGenerationInput);
        }
    }

    // ---- leg 21: force no padding (X360 0x828D375C..0x828D37E4, stride 8) -------------
    {
        const s32 liCount = lpScene->mForceNoPaddingQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessForceNoPaddingEvent(lpScene->mForceNoPaddingQueue.GetEvent(liEvent),
                                       lpOverlapGenerationInput);
        }
    }

    // ---- leg 22: add volume instance for caching (stride 0x10; not gated) -------------
    {
        const s32 liCount = lpScene->mAddVolumeInstanceForCachingQueue.GetLength();
        for (s32 liEvent = 0; liEvent < liCount; ++liEvent)
        {
            ProcessAddVolumeInstanceForCachingEvent(
                lpScene->mAddVolumeInstanceForCachingQueue.GetEvent(liEvent));
        }
    }

    // ---- leg 23: [lbPrepare] reposition the cached objects ----------------------------
    if (lbPrepare)
    {
        mTriangleCacheManager.ProcessUpdateCachedPositionEvents(lpScene->mUpdateCachedPositionQueue);
    }
}

// ARTIST 828D4C28. Each stack destroys its typed scene buffers in reverse order.
void SceneManagerModule::UpdateScene(CgsModule::IOBufferStack* lpInputBufferStack,
                                    CgsModule::IOBufferStack* lpOutputBufferStack,
                                    const SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
                                    SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
                                    bool lbPrepare)
{
    ScopedPerfMon lUpdateScene(siUpdateScenePerfMon);

    CGS_ASSERT_AT(lpInputBufferStack != NULL, "lpInputBufferStack != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 728);
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 729);
    CGS_ASSERT_AT(lpSceneInputBuffer != NULL, "lpSceneInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 730);
    CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 731);

    SpatialPartitionIO::InputBuffer_Update* lpPartitionInput = NULL;
    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput = NULL;
    SpatialPartitionIO::OutputBuffer* lpPartitionOutput = NULL;
    OverlapGenerationIO::OutputBuffer* lpOverlapGenerationOutput = NULL;

    lpInputBufferStack->CreateIOBuffer(&lpPartitionInput, "SpatialPartition");
    lpInputBufferStack->CreateIOBuffer(&lpOverlapGenerationInput, "OverlapGeneration");
    lpOutputBufferStack->CreateIOBuffer(&lpPartitionOutput, "SpatialPartition");
    lpOutputBufferStack->CreateIOBuffer(&lpOverlapGenerationOutput, "OverlapGeneration");

    lpSceneInputBuffer->LockForRead();
    lpPartitionInput->LockForWrite();
    lpOverlapGenerationInput->LockForWrite();
    BridgeInputSceneUpdateInterfaceToSubModules(lpOverlapGenerationInput, lpPartitionInput,
                                              lpSceneInputBuffer, lbPrepare);
    lpOverlapGenerationInput->UnlockForWrite();
    lpPartitionInput->UnlockForWrite();
    lpSceneInputBuffer->UnlockForRead();

    mSpatialPartitionManager.UpdateScene(lpPartitionInput);
    mOverlapGenerator.Update(lpOverlapGenerationInput);

    lpSceneOutputBuffer->LockForWrite();
    lpSceneOutputBuffer->GetTriangleCacheInterface()->SetTriangleCacheManager(&mTriangleCacheManager);
    lpSceneOutputBuffer->UnlockForWrite();

    lpInputBufferStack->DestroyIOBuffer(&lpOverlapGenerationInput);
    lpInputBufferStack->DestroyIOBuffer(&lpPartitionInput);
    lpOutputBufferStack->DestroyIOBuffer(&lpOverlapGenerationOutput);
    lpOutputBufferStack->DestroyIOBuffer(&lpPartitionOutput);
}

// ===========================================================================
// SceneManagerModule::ProcessSceneQueries @ 0x828D57D0  (X360 vtbl+68)
//
// THIS FUNCTION IS THE SOURCE OF THE ENTIRE TRIANGLE-CACHE CHAIN. Its last step is the
// ONLY write of a TriangleCacheManager* into a TriangleCacheInterface that reaches the
// physics module: every hop after it is an Append that ADOPTS an already-set pointer, so
// without it the physics side would read an interface whose mpTriangleCacheManager had
// never been written ("mpTriangleCacheManager != NULL", then an AV inside
// GetTrianglesForCachedObject on the traction-line leg).
//
// The X360 shell (CgsSceneManagerModule.cpp:806..), step for step:
//   1. StartMonitor(dword_82F33ECC);
//   2. four null tripwires (:806/:807/:808/:809);
//   3. StartMonitor(dword_82F33ED0); ProcessCoarseQueries @0x828CE770; StopMonitor;
//   4. StartMonitor(dword_82F33ED4); ProcessFineQueries   @0x828D5608; StopMonitor;
//   5. LockForWrite(sceneOut);
//      GetTriangleCacheInterface()          -- 0x828D592C -> SceneManagerIO::Output
//                                              @0x828AFAF8 (write-locked, +217164)
//      SetTriangleCacheManager(&mTriangleCacheManager)
//                                           -- 0x828D5920 addis r31,r28,0x3B ;
//                                              0x828D5928 addi r31,r31,-0x7DA0  == this+0x3A8260
//                                              0x828D5934 the inlined ":1268" tripwire
//                                              0x828D5960 stw r31, 0(r30)
//      UnlockForWrite(sceneOut); StopMonitor.
//
// ⭐ STEPS 3 AND 4 LANDED 2026-09-02 (scene-query wave 1): ProcessCoarseQueries @0x828CE770 and
// ProcessFineQueries @0x828D5608 are REAL in CgsSceneManagerModule_wSQ1.cpp and are called below
// under their own monitors exactly where the console calls them. The FLAG that stood here ("they
// are a no-op on this build anyway ... BridgePhysicsSceneQueriesToScene is still an inert gate")
// was the DELETE-WHEN nobody fired: the bridge is real now too (WorldBridgePhysicsToScene.cpp),
// so the race car's above-ground rays reach the fine pass every frame.
// ===========================================================================
void SceneManagerModule::ProcessSceneQueries(CgsModule::IOBufferStack* lpInputBufferStack,
                                             CgsModule::IOBufferStack* lpOutputBufferStack,
                                             SceneManagerIO::InputBuffer_Query* lpQueryInput,
                                             SceneManagerIO::OutputBuffer* lpQueryOutput)
{
    ScopedPerfMon lProcessSceneQueries(siProcessSceneQueriesPerfMon);

    CGS_ASSERT_AT(lpInputBufferStack != NULL,  "lpInputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 806);    // :806
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 807);   // :807
    CGS_ASSERT_AT(lpQueryInput != NULL,        "lpSceneInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 808);    // :808
    CGS_ASSERT_AT(lpQueryOutput != NULL,       "lpSceneOutputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 809);   // :809

    // Step 3 (0x828D58A0..0x828D58D8): the coarse pass under its own monitor. DWARF's call list holds two
    // StartMonitor / StopMonitor pairs next to the one SceneManagerPerfMonHelper local (:804): ARTIST reads the
    // index again at the stop (0x828D58CC `lwz r3, 0x3ed0(r31)`), so these two are explicit pairs.
    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StartMonitor(siProcessCoarseQueriesPerfMon);
    ProcessCoarseQueries(lpInputBufferStack, lpOutputBufferStack, lpQueryInput, lpQueryOutput);
    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StopMonitor(siProcessCoarseQueriesPerfMon);

    // Step 4 (0x828D58DC..0x828D5914): the fine pass under its own monitor.
    if (siProcessFineQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StartMonitor(siProcessFineQueriesPerfMon);
    ProcessFineQueries(lpInputBufferStack, lpOutputBufferStack, lpQueryInput, lpQueryOutput);
    if (siProcessFineQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StopMonitor(siProcessFineQueriesPerfMon);

    // Step 5: publish the triangle-cache manager on the scene output. This is the handoff
    // the world bridges then carry into the physics vehicle input and the world output.
    lpQueryOutput->LockForWrite();
    lpQueryOutput->GetTriangleCacheInterface()->SetTriangleCacheManager(&mTriangleCacheManager);
    lpQueryOutput->UnlockForWrite();
}

// DWARF CgsSceneManagerModule.cpp:38 (printed without `extern`: internal linkage). The 32 words are the image's, 0x82F33E48..0x82F33EC4:
// query 0 runs on job 0, queries 1..3 on job 1, 4..6 on job 2, 7..31 on job 3.
static u32 KA_FRUSTUM_QUERY_JOB_INDEX[32] =
{
    0,
    1, 1, 1,
    2, 2, 2,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3
};

// ===========================================================================
// SceneManagerModule::ProcessFrustumTestJobRequests @ 0x828C7628
//
// Walk the frame's staged coarse-query events and hand each one to the octree's job
// system, then kick the jobs (DWARF CgsSceneManagerModule.cpp:1421..:1467; locals liId :1434, liSize :1435, lpEvent
// :1436, luQueryIndex :1439, the reference lRequest :1443; the PS3 line table gives each statement's line):
//   :1425..:1428  four null tripwires
//   :1430         StartMonitor(siProcessCoarseQueriesPerfMon), read again at the StopMonitor (ARTIST 0x828C7810)
//   :1438         liId = GetCoarseQueryQueue()->GetFirstEvent(&lpEvent, &liSize)
//   :1440         for each event: assert(liId == E_IN_EVENT_FRUSTUM_TEST_VP) :1442;
//                 maFrustumTestJobQueryIds[luQueryIndex] = lRequest.mQueryId :1445;
//                 assert(KA_FRUSTUM_QUERY_JOB_INDEX is non-decreasing) :1448 (no bound on luQueryIndex);
//                 LooseOctree::AddJobFrustumTest(flags, &frustum, &viewProjection,
//                                                KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex]) :1455;
//                 liId = GetCoarseQueryQueue()->GetNextEvent(lpEvent, &lpEvent, &liSize) :1457
//   :1464         LooseOctree::StartFrustumTestJobs()
//
// The per-query id array is what ProcessFrustumTestJobResults stamps each result batch
// with, so the batches come back in submission order. The partition pointer is read from
// the manager at each call (ARTIST 0x828C77C4 / 0x828C7808 reload mpSpatialPartition).
// ===========================================================================
void SceneManagerModule::ProcessFrustumTestJobRequests(CgsModule::IOBufferStack* lpInputBufferStack,
                                                       CgsModule::IOBufferStack* lpOutputBufferStack,
                                                       SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                                       SceneManagerIO::OutputBuffer* lpSceneOutputBuffer)
{
    ScopedPerfMon lProcessSceneQueries(siProcessSceneQueriesPerfMon);

    CGS_ASSERT_AT(lpInputBufferStack != NULL,  "lpInputBufferStack != NULL", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1425);
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1426);
    CGS_ASSERT_AT(lpSceneInputBuffer != NULL,  "lpSceneInputBuffer != NULL", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1427);
    CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1428);

    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StartMonitor(siProcessCoarseQueriesPerfMon);

    s32                     liId;
    s32                     liSize;
    const CgsModule::Event* lpEvent;
    u32                     luQueryIndex;

    lpSceneInputBuffer->LockForRead();

    liId = lpSceneInputBuffer->GetCoarseQueryQueue()->GetFirstEvent(&lpEvent, &liSize);
    luQueryIndex = 0;
    while (liId >= 0)
    {
        CGS_ASSERT_AT(liId == SceneManagerIO::E_IN_EVENT_FRUSTUM_TEST_VP,
                      "liId == SceneManagerIO::E_IN_EVENT_FRUSTUM_TEST_VP", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1442);

        const SceneManagerIO::InEventFrustumTestVp& lRequest =
            *static_cast<const SceneManagerIO::InEventFrustumTestVp*>(lpEvent);

        maFrustumTestJobQueryIds[luQueryIndex] = lRequest.mQueryId;

        CGS_ASSERT_AT(luQueryIndex == 0 || KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex - 1] <= KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex],
                      "luQueryIndex == 0 || KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex-1] <= KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex]",
                      CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1448);

        static_cast<LooseOctree*>(mSpatialPartitionManager.GetSpatialPartition())->AddJobFrustumTest(
            lRequest.mx32EntityTypeFlags,
            &lRequest.mFrustum,
            &lRequest.mViewProjection,
            KA_FRUSTUM_QUERY_JOB_INDEX[luQueryIndex]);

        liId = lpSceneInputBuffer->GetCoarseQueryQueue()->GetNextEvent(lpEvent, &lpEvent, &liSize);
        ++luQueryIndex;
    }

    lpSceneInputBuffer->UnlockForRead();

    static_cast<LooseOctree*>(mSpatialPartitionManager.GetSpatialPartition())->StartFrustumTestJobs();

    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StopMonitor(siProcessCoarseQueriesPerfMon);
}

// ===========================================================================
// SceneManagerModule::ProcessFrustumTestJobResults @ 0x828C7838
//
// Drain the loose-octree frustum-test job results into the scene output event queue.
// Bracketed by the ProcessSceneQueries + Coarse perfmon regions. For each batch of
// coarse results the octree produced, allocate a variable event in the scene output
// queue and copy the resolved entity ids out, asserting each index/id is valid.
//
// SCOPE NOTE: the per-result entity-id resolution + the variable-event queue copy go
// through the SpatialPartition coarse-result-buffer + EntityManager accessors whose
// X360 names are truncated in the IDB (CgsSceneManager::Scen / SceneManager /
// CoarseQueryResultBuffer<16384>::GetBatchByOffset). The buffer plumbing the
// SceneManagerModule owns is reconstructed here; the truncated-name accessors are the
// documented boundary (their full homes are the SpatialPartition / Entity TUs).
// ===========================================================================
void SceneManagerModule::ProcessFrustumTestJobResults(CgsModule::IOBufferStack* lpInputBufferStack,
                                                      CgsModule::IOBufferStack* lpOutputBufferStack,
                                                      SceneManagerIO::InputBuffer_Query*  lpSceneInputBuffer,
                                                      SceneManagerIO::OutputBuffer*  lpSceneOutputBuffer)
{
    ScopedPerfMon lProcessSceneQueries(siProcessSceneQueriesPerfMon);

    CGS_ASSERT_AT(lpInputBufferStack != NULL, "lpInputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1478);
    CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1479);
    CGS_ASSERT_AT(lpSceneInputBuffer != NULL,  "lpSceneInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1480);
    CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1481);
    (void)lpInputBufferStack;

    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StartMonitor(siProcessCoarseQueriesPerfMon);

    // The X360 opens with the W+R helper sub_823B6FE0(sceneOut, sceneIn): the scene
    // OUTPUT is write-locked (the results ring is about to be filled) and the scene INPUT
    // read-locked; the tail unlocks both.
    CgsModule::IOBufferStack* lpOutStack = lpOutputBufferStack;

    // The octree writes its frustum-test results into a SpatialPartition output buffer
    // pushed on the output stack; the SceneManagerModule reads the resolved entity ids
    // out and re-emits them into the scene output event queue.
    SpatialPartitionIO::OutputBuffer* lpResultBuffer = 0;
    lpOutStack->CreateIOBuffer(&lpResultBuffer, "SpacialPartition");
    CgsModule::LockBuffersForIO(lpSceneOutputBuffer, lpSceneInputBuffer);

    lpResultBuffer->LockForWrite();

    CoarseQueryResultBuffer<16384>* lpResults = lpResultBuffer->GetCoarseResultBuffer();
    LooseOctree* lpOctree =
        static_cast<LooseOctree*>(mSpatialPartitionManager.GetSpatialPartition());
    u32 luNumResults = 0;
    lpOctree->WaitForFrustumTestJobResults(lpResults);

    // One scene-output event per coarse-result BATCH, stamped with that query's id (the
    // batches come back in submission order, so batch i belongs to query i):
    //   Event* e = queue.AllocateEvent(0, 4 * (numResults + 3));
    //   e[0] = query id; e[1] = e[2] = numResults; e[3..] = one EntityId per result
    // (the octree hands back pool INDICES, so each is resolved through the entity
    // manager on the way out).
    {
        u32 luOffset      = 0;
        for (u32 luBatch = 0; luBatch < lpResults->GetNumBatches(); ++luBatch)
        {
            const SceneQueryId lQueryId = maFrustumTestJobQueryIds[luBatch];

            const u16* lpu16Results =
                lpResults->GetBatchByOffset(luOffset, &luOffset, &luNumResults);
            CGS_ASSERT_AT(lpu16Results != NULL, "lpu16Results != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1513);
            SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpQueue =
                lpSceneOutputBuffer->GetResultsQueue();
            const s32 liNumResults = static_cast<s32>(luNumResults);
            EntityId* lpIds = lpQueue->AllocateCoarseResult(lQueryId, liNumResults, liNumResults);
            if (liNumResults > 0)
            {
                for (u32 luResult = 0; luResult < luNumResults; ++luResult)
                {
                    const EntityId lId = mEntityManager.GetEntityIdByIndex(lpu16Results[luResult]);
                    CGS_ASSERT_AT(lId != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID",
                                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1530);

                    lpIds[luResult] = lId;
                }
            }
        }
    }

    lpResultBuffer->UnlockForWrite();

    const char* lpcModuleUtilsFile = "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h";
    CGS_ASSERT_AT(lpSceneOutputBuffer, "lpInputBuffer", lpcModuleUtilsFile, 272);
    CGS_ASSERT_AT(lpSceneInputBuffer, "lpOutputBuffer0", lpcModuleUtilsFile, 273);
    lpSceneInputBuffer->UnlockForRead();
    lpSceneOutputBuffer->UnlockForWrite();

    lpOutStack->DestroyIOBuffer(&lpResultBuffer);
    if (siProcessCoarseQueriesPerfMon > -1)
        CgsDev::PerfMonCpu::StopMonitor(siProcessCoarseQueriesPerfMon);
}

// ===========================================================================
// SceneManagerModule::AddBody @ 0x828BA498
//
// Producer side of the overlap-generation add-body path: queue a 64-byte InAddBody
// request on the overlap-generation input buffer, then record the object's culling
// group in the culling-group manager's per-object array.
//
// The X360 emits this function with OverlapGenerationIO::InputBuffer::AddBody inlined
// into it, which is why the whole event assembly is visible here store-for-store:
//     ld/std x4 off r6 -> mAabb  +0x00..+0x1F   (the caller's rw::collision::AABBox)
//     stw r7           -> mCullGroup            +0x20
//     stw r5           -> muIndex               +0x24
//     stw r8           -> meBodyState           +0x28
//     std r9           -> mVolumeInstanceID     +0x30
// then the truncated `CgsSceneMana(a2)` callee -- the non-const
// OverlapGenerationIO::InputBuffer::GetAddBodyQueue accessor @0x828B0188 (== a2+16,
// the queue is the first member after the IOBuffer status byte) -- and
// BaseEventQueue<InAddBody>::AddEvent @0x828B85D8, which copies the 64 bytes wholesale.
// ⚠️ CORRECTED 2026-08-18 (D1): the previous banner claimed the +0x20 culling-group lane
// "sits inside the event's leading AABB span" and therefore had no named field. It does
// not -- the box ends at +0x1F and +0x20 is InAddBody::mCullGroup (DWARF
// CgsOverlapGenerationModuleIO.h:57). That misreading is what produced the 36-byte
// maAABBox stand-in the wave retired.
// The trailing index assert is a non-gating tripwire; the culling-group byte store runs
// unconditionally after it (X360 stbx past the blt).
// ===========================================================================
void SceneManagerModule::AddBody(OverlapGenerationIO::InputBuffer* lpOverlapGenerationInputBuffer,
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
                  KAC_SCENE_STAGE_ASSERT_FILE, 758);
    mCullingGroupManager.GetVolumeInstanceCullingGroup()[luObjectIndex] =
        static_cast<u8>(lCullingGroup);
}

// ===========================================================================
// SceneManagerModule::ProcessAddForCollisionEvent @ 0x828CE898  (487 insns)
//   console home CgsSceneManagerModule.cpp:937; its asserts bake lines 939 / 955-961 / 977
//
// ⭐ THE EVENT THAT PUTS A VOLUME INTO THE BROAD PHASE. PropCellManager::
// AddPropToContactGeneration @0x822DF6C8 and ActiveRaceCar::AddToCollision @0x822D41F0 both
// end in InSceneUpdateInterface::AddForCollision; this is the consumer that turns that queued
// request into an OverlapGeneration InAddBody.
//
// X360 body, step for step:
//   assert(lpOverlapGenerationInputBuffer != NULL)                          (:939)
//   liIndex = mEntityManager.GetVolumeInstanceIndexByID(event.mVolumeInstanceId)
//                                                         (`ld r4,0x10(r26)` @0x828CE8E8)
//   if (liIndex == -1) { assert("Volume instance not found for volume instance id ") (:977);
//                        return; }                          (the 0x828CEF98 arm)
//   mEntityManager.SetVolumeForCollision(event.mVolumeInstanceId, true)   -- sets the
//                                        VolumeInstance COLLIDABLE bit (mx8Flags bit 0)
//   lpInstance = mEntityManager.GetVolumeInstance(liIndex)   (sub_828B9FD8 @0x828CE91C)
//   lpVolume   = mVolumeManager.GetRwVolume(lpInstance->miVolumeIndex)  (`lwz r4,0x5C(r31)`)
//   lpVolume->GetBBox(&lpInstance->mWorldSpaceTransform, /*tight*/1, lBox)
//        -- dispatched through the rwcollision per-TYPE descriptor at volume+0x40, slot
//           +0x04 (`lwz r11,0x40(r3) ; lwz r11,4(r11) ; mtctr ; bctrl` @0x828CE934). NOTE
//           the transform argument is the VOLUME INSTANCE POINTER itself: mWorldSpaceTransform
//           is the record's first 64 bytes, so &instance == &instance.mWorldSpaceTransform.
//           The RwBool result is not tested (same as every other GetBBox call site).
//   six dev tripwires on that box + the instance's matrix, then
//   AddBody(lpInput, liIndex, &lBox, event.mCullGroup, event.GetBodyState(),
//           event.mVolumeInstanceId)                                    (0x828CEF74)
//   mEntityManager.SetVolumePadding(liIndex, event.mPadding)  (`lvx128 v1, r0, r26` -- the
//                                                              event's own first 16 bytes)
//
// ---- the six tripwires, in the console's order and on the console's lanes --------------
//   :955 "Invalid transform for volume instance id "  -- FOUR `lvx128` + per-lane
//        `vcmpeqfp.` self-compares over the instance's matrix rows at +0x00/+0x10/+0x20/+0x30,
//        lanes x/y/z of each; the four row results are ANDed (`v66 & v52 & v38 & v24`). A
//        self-compare is the NaN test, so this is "no lane of the world matrix is NaN".
//   :956/:957/:958 "Bounding box with zero width|height|depth for volume instance id "
//        -- `vsubfp max-min ; vandc <sign bit> ; vcmpgtfp` against a splat of *0x820F25D0
//        (== FLT_EPSILON), i.e. !IsZero(extent), on lanes 0/1/2 respectively.
//   :959/:960/:961 "Inside out bounding box for volume instance id " -- `vcmpgefp. max,min`
//        with CR6 "all true", on lanes 0 (X), 2 (Z), 1 (Y). The X/Z/Y order is the console's
//        own and is NOT a transcription slip; the identical six-tripwire block in
//        VolumeManager::AddDynamicVolume @0x828D1708 has the same order and the DWARF names
//        its comparators operator<=<VectorAxisX>, <VectorAxisZ>, <VectorAxisY>.
// Every one is non-gating: the console fires the assert and falls through to AddBody.
//
// The console streams the offending VolumeInstanceId onto each message through StrStream;
// CGS_ASSERT takes a plain string here, so the message stops at the string -- the same
// reduction every other reconstructed TU makes (and the reason the strings keep their
// trailing space).
//
// PRE-CONDITION: GetBBox dispatches through rw::collision::gVolumeVTable[type], which
// rw::collision::Volume::InitializeVTable fills. The six descriptor records with their bound
// method slots live in vendor/renderware/collision/VolumeVTables.cpp, and their getBBox slots
// are among the bound ones (see that file's banner for the per-slot census). A null guard
// the console does not have would only hide breakage, so there is none.
// ===========================================================================
void SceneManagerModule::ProcessAddForCollisionEvent(
    const SceneManagerIO::InEventAddForCollision& lrEvent,
    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 939);  // :939

    const s32 liVolumeInstanceIndex =
        mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolumeInstanceId);
    if (liVolumeInstanceIndex == KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        CGS_FAIL_AT("Volume instance not found for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 955);             // :977
        return;
    }

    mEntityManager.SetVolumeForCollision(lrEvent.mVolumeInstanceId, true);

    VolumeInstance* lpVolumeInstance = mEntityManager.GetVolumeInstance(liVolumeInstanceIndex);
    const rw::collision::Volume* lpVolume = mVolumeManager.GetRwVolume(lpVolumeInstance->miVolumeIndex);

    // The box is the AABBox byte image (see the include note at the top of this TU).
    OverlapGenerationIO::AABBoxRows lBox;
    lpVolume->GetBBox(
        &lpVolumeInstance->mWorldSpaceTransform, 1,
        *reinterpret_cast<rw::collision::AABBox*>(&lBox));

    // rw::math::vpu::IsValid(Vector3) IS the console's per-row test: lanes X/Y/Z, each a
    // `vcmpeqfp.` self-equality (a NaN never equals itself). Four rows, ANDed.
    const Matrix44Affine& lrTransform = lpVolumeInstance->mWorldSpaceTransform;
    const bool lbTransformValid =
        rw::math::vpu::IsValid(lrTransform.xAxis) && rw::math::vpu::IsValid(lrTransform.yAxis) &&
        rw::math::vpu::IsValid(lrTransform.zAxis) && rw::math::vpu::IsValid(lrTransform.wAxis);
    CGS_ASSERT_AT(lbTransformValid, "Invalid transform for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 956);               // :955

    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lBox.mMax.mV.x - lBox.mMin.mV.x),
               "Bounding box with zero width for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 957);                      // :956
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lBox.mMax.mV.y - lBox.mMin.mV.y),
               "Bounding box with zero height for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 958);                     // :957
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lBox.mMax.mV.z - lBox.mMin.mV.z),
               "Bounding box with zero depth for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 959);                      // :958
    CGS_ASSERT_AT(lBox.mMin.mV.x <= lBox.mMax.mV.x, "Inside out bounding box for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 960);// :959
    CGS_ASSERT_AT(lBox.mMin.mV.z <= lBox.mMax.mV.z, "Inside out bounding box for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 961);// :960
    CGS_ASSERT_AT(lBox.mMin.mV.y <= lBox.mMax.mV.y, "Inside out bounding box for volume instance id ", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 977);// :961

    AddBody(lpOverlapGenerationInput,
            static_cast<u32>(liVolumeInstanceIndex),
            reinterpret_cast<const rw::collision::AABBox*>(&lBox),
            lrEvent.mCullGroup,
            lrEvent.GetBodyState(),
            lrEvent.mVolumeInstanceId);

    mEntityManager.SetVolumePadding(liVolumeInstanceIndex, lrEvent.mPadding);
}

// ===========================================================================
// SceneManagerModule::ProcessAddVolumeInstanceForCachingEvent
//   its asserts bake source lines 1010 / 1013-1019 /
//   1021 / 1022 / 1026
//
// Leg 22 of BridgeInputSceneUpdateInterfaceToSubModules. On this build the handler is a
// validation pass only: it looks the instance up, computes the volume's world AABBox the
// same way ProcessAddForCollisionEvent does, and runs the tripwires below. Nothing is
// written: the shipping function returns straight after the last tripwire, so the
// triangle cache is fed by the AddToCache legs, not by this event.
//
//   instance not found                       -> "Volume instance not found...", return
//   the instance's collidable bit (mx8Flags bit 0) clear
//                                            -> "Trying to add volume instance <id> to cache
//                                               manager when it isn't collidable"
//   the world matrix rows' X/Y/Z lanes       -> "Invalid transform..."
//   |max - min| not above epsilon, X/Y/Z     -> zero width / height / depth
//   max >= min on X, then Z, then Y          -> "Inside out bounding box..."
//   meCacheOptions < E_NUM_CACHE_OPTIONS
//   meCacheOptions != E_DO_NOT_ADD_TO_CACHE_MANAGER
// Every tripwire except the first is non-gating. As in the sibling above, the console
// streams the VolumeInstanceId into each message; CGS_ASSERT carries the text up to the id.
// ===========================================================================
void SceneManagerModule::ProcessAddVolumeInstanceForCachingEvent(
    const SceneManagerIO::InEventAddVolumeInstanceForCaching& lrEvent)
{
    const s32 liVolumeInstanceIndex =
        mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolumeInstanceId);
    if (liVolumeInstanceIndex == KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        CGS_FAIL("Volume instance not found for volume instance id ");
        return;
    }

    VolumeInstance* lpVolumeInstance = mEntityManager.GetVolumeInstance(liVolumeInstanceIndex);
    const rw::collision::Volume* lpVolume = mVolumeManager.GetRwVolume(lpVolumeInstance->miVolumeIndex);

    OverlapGenerationIO::AABBoxRows lBox;
    lpVolume->GetBBox(
        &lpVolumeInstance->mWorldSpaceTransform, 1,
        *reinterpret_cast<rw::collision::AABBox*>(&lBox));

    CGS_ASSERT(lpVolumeInstance->IsCollidable(),
               "Trying to add volume instance ");

    const Matrix44Affine& lrTransform = lpVolumeInstance->mWorldSpaceTransform;
    const bool lbTransformValid =
        rw::math::vpu::IsValid(lrTransform.xAxis) && rw::math::vpu::IsValid(lrTransform.yAxis) &&
        rw::math::vpu::IsValid(lrTransform.zAxis) && rw::math::vpu::IsValid(lrTransform.wAxis);
    CGS_ASSERT(lbTransformValid, "Invalid transform for volume instance id ");

    CGS_ASSERT(!rw::math::fpu::IsZero(lBox.mMax.mV.x - lBox.mMin.mV.x),
               "Bounding box with zero width for volume instance id ");
    CGS_ASSERT(!rw::math::fpu::IsZero(lBox.mMax.mV.y - lBox.mMin.mV.y),
               "Bounding box with zero height for volume instance id ");
    CGS_ASSERT(!rw::math::fpu::IsZero(lBox.mMax.mV.z - lBox.mMin.mV.z),
               "Bounding box with zero depth for volume instance id ");
    CGS_ASSERT(lBox.mMin.mV.x <= lBox.mMax.mV.x, "Inside out bounding box for volume instance id ");
    CGS_ASSERT(lBox.mMin.mV.z <= lBox.mMax.mV.z, "Inside out bounding box for volume instance id ");
    CGS_ASSERT(lBox.mMin.mV.y <= lBox.mMax.mV.y, "Inside out bounding box for volume instance id ");

    CGS_ASSERT_AT(lrEvent.meCacheOptions < SceneManagerIO::E_NUM_CACHE_OPTIONS,
               "lEvent.meCacheOptions < SceneManagerIO::E_NUM_CACHE_OPTIONS", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1021);
    CGS_ASSERT(lrEvent.meCacheOptions != SceneManagerIO::E_DO_NOT_ADD_TO_CACHE_MANAGER,
               "lEvent.meCacheOptions != SceneManagerIO::E_DO_NOT_ADD_TO_CACHE_MANAGER");
}

// ===========================================================================
// SceneManagerModule::ProcessRemoveForCollisionEvent @ 0x828CF828  (48 insns)
//   console home CgsSceneManagerModule.cpp:1045; asserts bake lines 1047 and 1060
//
// The mirror of the above, and the ONLY thing that takes a body back out of the sweeper:
//   assert(lpOverlapGenerationInputBuffer != NULL)                        (:1047)
//   liIndex = mEntityManager.GetVolumeInstanceIndexByID(event.mVolumeInstanceId)
//                                                       (`ld r4,0(r31)` @0x828CF870)
//   if (liIndex == -1) { assert("Volume instance not found") (:1060); return; }  -- GATING:
//        0x828CF888 `beq cr6, loc_828CF8C4` jumps PAST everything to the epilogue.
//   mEntityManager.SetVolumeForCollision(id, false)   -- clears the COLLIDABLE bit
//   lpInput->RemoveBody(liIndex, id)   -- the console inlines the producer here:
//        `std r11, var_40` (the id at InRemoveBody +0x00), `stw r29, var_38` (the index at
//        +0x08), sub_828B02D8 == the non-const GetRemoveBodyQueue, then
//        BaseEventQueue<InRemoveBody>::AddEvent @0x828B8888.
//
void SceneManagerModule::ProcessRemoveForCollisionEvent(
    const SceneManagerIO::InEventRemoveForCollision& lrEvent,
    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1047);

    const s32 liVolumeInstanceIndex = mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolumeInstanceId);
    if (liVolumeInstanceIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        mEntityManager.SetVolumeForCollision(lrEvent.mVolumeInstanceId, false);
        lpOverlapGenerationInput->RemoveBody(static_cast<u32>(liVolumeInstanceIndex),
                                             lrEvent.mVolumeInstanceId);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1060);
    }
}

// ===========================================================================
// SceneManagerModule::RemoveAllEntityVolumeInstances @ 0x828CD9A0
//   (DWARF CgsSceneManagerModule.h:439, console body CgsSceneManagerBridgeFunctions.cpp:430)
//
// ⭐ WAVE Q5 / CLUSTER RMLEG (2026-08-19) -- LANDED. This is the volume half of drain
// leg 4 and the per-entity worker of leg 5, both parked by round 3 (cluster E1a, §P2).
//
// Walk the entity's singly-linked volume-instance chain and retire EVERY instance on it:
// take each collidable one off the broad phase, then unlink + free the record.
//
// ---- THE X360 SPINE, store for store -------------------------------------------------
//   0x828CD9AC  r30 = this + 0x1A2480  == &mEntityManager (reached by NAME here)
//   0x828CD9C0  bl GetFirstEntityVolumeInstance(lu16EntityIndex /*r4, passed through*/,
//                                               &liVolumeInstanceIndex /*r5 = stack out*/)
//   0x828CD9CC  null instance -> return
//   loc_828CD9E4 (the loop head):
//   0x828CD9E4  lbz r11,0x6A(r31) ; clrlwi r11,r11,31   == VolumeInstance::IsCollidable()
//   0x828CD9F0  not collidable -> skip straight to the unlink at loc_828CDA24
//   0x828CDA00  bl SetVolumeForCollisionByIndex(liVolumeInstanceIndex, false)
//   0x828CDA04  ld r11,0x50(r31)  == the record's mUserID (the VolumeInstanceId)
//   0x828CDA14/0x828CDA0C  std id / stw index -> a stack InRemoveBody { id +0x00, index +0x08 }
//   0x828CDA18  bl 0x828B02D8 == OverlapGenerationIO::InputBuffer::GetRemoveBodyQueue
//   0x828CDA20  bl EventQueue<InRemoveBody,16384>::AddEvent
//               -- the two together ARE InputBuffer::RemoveBody(index, id), which this tree
//               already has out of line (CgsOverlapGenerationModuleIO_InputBuffer.cpp:133).
//   0x828CDA28  ld r28,0x50(r31)   -- the id re-read BEFORE the record is disturbed
//   0x828CDA30  bl RemoveVolumeInstanceFromEntity(index)   ] EntityManager::
//   0x828CDA3C  bl IndexedHashTable<...,509>::Remove(id)   ]   RemoveVolumeInstanceByIndex
//   0x828CDA48  bl ObjectPool<VolumeInstance,5048,int>::FreeObject(index) ] (id, index)
//   0x828CDA4C  lwz r4,0x60(r31)   -- miNextEntityVolumeInstance, read off the JUST-FREED
//               record (FreeObject only clears the occupancy bit, it does not scrub the
//               slot) -- reproduced, this is the console's own iteration
//   0x828CDA58  bl GetVolumeInstance(next) ; loop while non-null
//
// ⚠️ The three-call trio at the tail is NOT open-coded here: it is exactly
// EntityManager::RemoveVolumeInstanceByIndex (DWARF h:126), landed this same wave in
// CgsEntityManager.cpp because two of its three calls touch private EntityManager members.
// That ownership -- nothing else -- is why this function sat parked.
// ===========================================================================
void SceneManagerModule::RemoveAllEntityVolumeInstances(
    u16 lu16EntityIndex, OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    const EntityManager& lrEntityManager = mEntityManager;
    s32 liFirstVolumeInstanceIndex;
    const VolumeInstance* lpVolumeInstance =
        lrEntityManager.GetFirstEntityVolumeInstance(lu16EntityIndex, &liFirstVolumeInstanceIndex);

    if (lpVolumeInstance != NULL)
    {
        s32 liVolumeInstanceIndex = liFirstVolumeInstanceIndex;
        do
        {
            if (lpVolumeInstance->IsCollidable())
            {
                mEntityManager.SetVolumeForCollisionByIndex(liVolumeInstanceIndex, false);
                lpOverlapGenerationInput->RemoveBody(static_cast<u32>(liVolumeInstanceIndex),
                                                     lpVolumeInstance->mUserID);
            }

            mEntityManager.RemoveVolumeInstanceByIndex(lpVolumeInstance->mUserID, liVolumeInstanceIndex);
            lpVolumeInstance =
                lrEntityManager.GetNextEntityVolumeInstance(lpVolumeInstance, &liVolumeInstanceIndex);
        }
        while (lpVolumeInstance != NULL);
    }
}

// ===========================================================================
// SceneManagerModule::RemoveAllOwnerVolumeInstances @ 0x828CDA70
//   (DWARF CgsSceneManagerModule.h:442, console body CgsSceneManagerBridgeFunctions.cpp:460)
//
// ⭐ WAVE Q5 / CLUSTER RMLEG (2026-08-19) -- LANDED. Drain leg 5's whole body: retire
// EVERY entity whose EntityId owner byte matches, volumes first. This is what an
// InSceneUpdateInterface::RemoveAllEntities(owner) request resolves to.
//
// ---- THE X360 SPINE ------------------------------------------------------------------
//   0x828CDA84  r29 = this + 0x1A2480 == &mEntityManager (== &mEntityPool, its first member)
//   0x828CDA94  bl ObjectPool<SceneManagerEntity,10000,int>::GetFirstObjectIndex
//               -- reached here by NAME through EntityManager::GetFirstEntityIndex (DWARF
//                  h:216), landed this wave; the pool is private.
//   0x828CDA9C  -1 -> return
//   loc_828CDAC0 (the loop head):
//   0x828CDAC0  r31 = index & 0xFFFF
//   0x828CDAC8  assert "lu16Index < KI_MAX_NUM_ENTITIES" (line 301)
//   0x828CDAF0  bl `Scen`(&em, index) -> &mEntityPool[index] ; lwz 0(r3) ; srwi r11,r11,24
//               == EntityId::GetOwner() -- read through GetEntityIdByIndex here, which
//               carries that same bound assert.
//   0x828CDB00  owner mismatch -> next entity
//   0x828CDB10  bl SceneManagerModule::RemoveAllEntityVolumeInstances(index, inputBuffer)
//   0x828CDB14  lwz r3,0x280(this) ; vtable +0x3C ; bctrl
//               == SpatialPartition::RemoveEntityFromGraph(index) -- the SAME slot drain
//                  leg 4 calls at 0x828D27B8.
//   0x828CDB30  assert "lu16Index < KI_MAX_NUM_ENTITIES" (line 147, same string)
//   0x828CDB58  bl EntityManager::RemoveEntity(index)
//   0x828CDB64  bl GetNextObjectIndex(r28 /* the ORIGINAL, pre-mask index */) ; loop
//
// ⚠️ MUTATING THE POOL MID-WALK IS THE CONSOLE'S OWN PATTERN and is safe: the scan
// resumes strictly ABOVE the index just handed to it, so clearing that slot's occupancy
// bit in RemoveEntity cannot make the walk skip or repeat a slot.
// ⚠️ ORDER IS LOAD-BEARING and is the same as leg 4's: volumes off the broad phase and out
// of the id table FIRST, then the graph, then the entity slot. RemoveAllEntityVolumeInstances
// needs the entity slot still allocated (GetFirstEntityVolumeInstance asserts on it).
// ===========================================================================
void SceneManagerModule::RemoveAllOwnerVolumeInstances(
    u8 lu8Owner, OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    // DWARF CgsSceneManagerBridgeFunctions.cpp:463: one local, liEntityIndex (int32_t); every callee takes it as
    // the u16 the declarations say (ARTIST 0x828CDB2C masks it again before the second tripwire).
    s32 liEntityIndex;

    for (liEntityIndex = mEntityManager.GetFirstEntityIndex();                   // 0x828CDA94
         liEntityIndex != -1;                                                     // 0x828CDA9C
         liEntityIndex = mEntityManager.GetNextEntityIndex(liEntityIndex))        // 0x828CDB64
    {
        // 0x828CDAF0: the owner byte is EntityId bits [31..24].
        if (mEntityManager.GetEntityIdByIndex(liEntityIndex).GetOwner() != lu8Owner)
        {
            continue;                                                             // 0x828CDB00
        }

        RemoveAllEntityVolumeInstances(liEntityIndex, lpOverlapGenerationInput);   // 0x828CDB10

        mSpatialPartitionManager.GetSpatialPartition()->RemoveEntityFromGraph(liEntityIndex); // 0x828CDB28

        CGS_ASSERT_AT(static_cast<u16>(liEntityIndex) < KI_MAX_NUM_ENTITIES,
                   "lu16Index < KI_MAX_NUM_ENTITIES", CGS_ARTIST_FILE_CGSSPATIALPARTITION_CPP, 147);                            // 0x828CDB30
        mEntityManager.RemoveEntity(liEntityIndex);                               // 0x828CDB58
    }
}

}  // namespace CgsSceneManager

// ============================================================================
// FOLDED FROM CgsSceneManagerModule_wQ5_01.cpp (wave Q5) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ===========================================================================
// CgsSceneManager::SceneManagerModule -- wave Q5 cluster E1b (2026-08-19)
//   THE PADDING / COLLISION-BODY RE-POST LEG of the scene-update drain.
//
// Partfile of GameShared/GameClasses/SceneManager/CgsSceneManagerModule.cpp
// (declarations live in CgsSceneManagerModule.h, which is owned by cluster E1a;
// this TU only DEFINES four of its already-declared members so the two owners of
// the drain can land in parallel without touching one another's file).
//
// X360 ARTIST functions reconstructed here, store-for-store:
//   SceneManagerModule::ProcessSetPaddingEvent          @ 0x828CF9A8  (46 insns)
//   SceneManagerModule::ProcessClearEntityPaddingEvent  @ 0x828CFA60 (136 insns)
//   SceneManagerModule::ProcessForceNoPaddingEvent      @ 0x828CFC80  (46 insns)
//   SceneManagerModule::UpdateCollisionBody             @ 0x828C7528  (63 insns)
//
// ⚠️ UpdateCollisionBody @0x828C7528 is an EXPORT HOLE: it has no
// .ida-exports/BURNOUT_X360_ARTIST.XEX/0x828C7528.json and no progress/identity.json
// row. Its disassembly + pseudocode were recovered by the wave-Q5 scout's headless-IDA
// run on a PRIVATE copy of the .i64 and live in scratchpad/waveQ5/q5_out.json (entry
// req == "0x828c7528"); every instruction quoted below is from that dump. The other
// three DO have per-address JSON.
//
// WHY THIS LEG EXISTS AT ALL (the wave's point). The broad-phase sweeper only knows a
// body's world AABB + its sweep padding from what the SceneManagerModule pushes onto
// OverlapGenerationIO::InputBuffer. UpdateCollisionBody is the one producer of
// mUpdateBodyQueue: it re-measures a volume instance's world box through the rwcollision
// per-type GetBBox and re-posts it together with the instance's padding lane. The three
// padding events are its only callers besides the drain
// (BridgeInputSceneUpdateInterfaceToSubModules @0x828D1F88 idx 1429 / 1473 / 1514 / 1555).
//
// SOURCE LADDER USED
//   rung 1  ARTIST asm  -- every store, branch, early-out and call target below.
//   rung 2  DecFIGS DWARF -- signatures (CgsSceneManagerModule.h:337/340/343/346) and
//           the local NAMES/TYPES, transcribed from
//           references/DecFIGS/dwarfdump/_compile/CgsSceneManagerUnity.cpp:17821 /
//           :17907 / :17942 / :18017 (lAabb, lpVolInst, lpVolume, lPadding, lZero,
//           lu16EntityIdx, liVolumeInstIndex, lVolId, liVolumeInstIndex).
//   rung 3  LegacySrc -- not consulted; this file has no LegacySrc counterpart.
//
// ASSERT MESSAGES + BAKED LINES (all from CgsSceneManagerModule.cpp on the console;
// the string constant is aDP4B5MainBurno_415 == ".../scenemanager/CgsSceneManagerModule.cpp"):
//   0x45B == 1115  "lpOverlapGenerationInputBuffer != NULL"   ProcessSetPaddingEvent
//   0x469 == 1129  "Volume instance not found"                ProcessSetPaddingEvent
//   0x478 == 1144  "lpOverlapGenerationInputBuffer != NULL"   ProcessClearEntityPaddingEvent
//   0x47E == 1150  "Entity not found (ClearPadding): "        ProcessClearEntityPaddingEvent
//   0x48D == 1165  "Volume instance not found"                ProcessClearEntityPaddingEvent
//   0x4A5 == 1189  "lpOverlapGenerationInputBuffer != NULL"   ProcessForceNoPaddingEvent
//   0x4B3 == 1203  "Volume instance not found"                ProcessForceNoPaddingEvent
//   0x4C9 == 1225  "lpOverlapGenerationInputBuffer != NULL"   UpdateCollisionBody
//   0x4E7 == 1255  "Volume instance not found"                UpdateCollisionBody
// The console streams the offending id onto the two "... : " messages through
// CgsDev::StrStream; CGS_ASSERT in this tree takes a plain string (CgsAssert.h), so the
// message stops at the string -- the same treatment every other reconstructed TU gives
// (see CgsVolumeManager.cpp's banner).
//
// CONSOLE OFFSETS, FOR PROVENANCE ONLY -- nothing below is spelled as an offset:
//   this + 0x1A2480 (`addis 0x1A ; addi 0x2480`)  == mEntityManager
//   this + 0x2C7800 (`addis 0x2C ; addi 0x7800`)  == mVolumeManager
//   this + 0x1C9A80 (`lis 0x1C ; ori 0x9A80`)     == mEntityManager.mVolumeInstancePool
//                                                    (0x1A2480 + 0x27600), reached by the
//                                                    inlined GetVolumeInstanceIdByIndex
// Both match the member map in CgsSceneManagerModule.h:308/309.
// ===========================================================================

namespace CgsSceneManager
{

// ---------------------------------------------------------------------------
// SceneManagerModule::UpdateCollisionBody @ 0x828C7528  (63 insns; export hole --
//   dump: scratchpad/waveQ5/q5_out.json, DWARF CgsSceneManagerModule.h:346 /
//   body CgsSceneManagerModule.cpp:1223)
//
// SIGNATURE FROM THE ASM (not from Hex-Rays, which renders it `(int,int,int,int)`):
//   r3 = this
//   r4 = liVolumeInstanceIndex   -- `cmpwi cr6, r30, -1` => a SIGNED 32-bit index
//   r5 = lVolumeInstanceID       -- moved whole into r6 for UpdateBody's `std`, and every
//                                   caller loads it with a 64-bit `ld`, so it is the whole
//                                   packed 8-byte VolumeInstanceId BY VALUE (DWARF h:346
//                                   spells exactly `VolumeInstanceId`, not a reference)
//   r6 = lpOverlapGenerationInputBuffer
//
// BODY, instruction by instruction:
//   0x828C7548  cmplwi r27,0 / bne         -- assert lpOverlapGenerationInputBuffer != NULL (:1225)
//   0x828C7570  cmpwi  r30,-1 / beq 0x828C7600
//                                          -- the -1 arm only fires the "Volume instance
//                                             not found" assert (:1255) and returns; there
//                                             is no work on that path
//   0x828C7588  bl sub_828B9FD8            -- mEntityManager.GetVolumeInstance(index).
//                                             sub_828B9FD8 is the NON-const overload (it
//                                             calls the non-const ObjectPool operator[]
//                                             @0x828B7348); a non-const member reaching a
//                                             non-const member => plain member access here.
//   0x828C7590  lbz 0x6A / clrlwi ,31 / beq -> return
//                                          -- `if (!lpVolInst->IsCollidable()) return;`
//                                             (VolumeInstance::mx8Flags bit 0, pinned in
//                                             CgsVolumeInstance.h)
//   0x828C75A4  lwz r4,0x5C(r31)           -- lpVolInst->miVolumeIndex
//   0x828C75AC  bl VolumeManager::GetRwVolume
//   0x828C75B0  lwz r11,0x40(r3) ; lwz r11,4(r11) ; bctrl  with r3=volume, r4=r31,
//               r5=1, r6=&var_60
//                                          -- lpVolume->GetBBox(&lpVolInst->
//                                             mWorldSpaceTransform, /*tight*/1, lAabb).
//                                             ⚠️ r4 is the VolumeInstance POINTER: the
//                                             transform is that record's FIRST member
//                                             (CgsVolumeInstance.h +0x00), so the console's
//                                             `&instance` IS `&instance.mWorldSpaceTransform`.
//                                             This is NOT C++ virtual dispatch -- +0x40 is
//                                             the rwcollision per-TYPE descriptor and +0x04
//                                             inside it is getBBox (volume_debug_access.h).
//   0x828C75D4  bl sub_828B9FD8            -- GetVolumeInstance(index) a SECOND time. Kept:
//                                             the console really does call it twice (the
//                                             DWARF call list names EntityManager::
//                                             GetVolumeInstance twice for this function), and
//                                             it is an out-of-line, non-pure call the
//                                             compiler could not have CSE'd away.
//   0x828C75F0  lvx128 v1, r11, 0x40       -- lPadding = thatInstance->mPadding
//   0x828C75F4  bl OverlapGenerationIO::InputBuffer::UpdateBody
//                                             r3=buffer, r4=index, r5=&lAabb, r6=id, v1=padding
//
// ARGUMENT ORDER OF UpdateBody -- WHY (index, aabb, padding, id) AND NOT (…, id, padding).
// The Xenon ABI gives vector parameters their own register file (v1..) and they do NOT
// consume a GPR argument slot. So the GPR slots r4/r5/r6 are arguments 1, 2 and 4 while
// v1 is argument 3 -- which is exactly the DWARF declaration
// `UpdateBody(uint32_t, AABBox*, Vector3, VolumeInstanceId)` already landed at
// CgsOverlapGenerationModuleIO.h:223. Cross-check on the same convention in this very
// file: EntityManager::SetVolumePadding(int32_t, Vector3) is called from
// ProcessSetPaddingEvent with r4 = index and v1 = padding and NO r5 -- one GPR slot for
// one GPR argument. Had a vector consumed a slot, UpdateBody's id would have landed in
// r7, not r6.
//
// ⚠️ NO NULL GUARD ON lpVolInst, DELIBERATELY. EntityManager::GetVolumeInstance returns
// NULL for an unallocated slot, and the console dereferences the result unconditionally
// (`lbz r11,0x6A(r31)` with no test). A guard the binary does not have is new behaviour
// and would silently swallow a real breakage; reproduced as-is.
// ---------------------------------------------------------------------------
void SceneManagerModule::UpdateCollisionBody(s32 liVolumeInstanceIndex,
                                             VolumeInstanceId lVolumeInstanceID,
                                             OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1225);

    if (liVolumeInstanceIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        // DWARF CgsSceneManagerModule.cpp:1230 -- `const VolumeInstance * lpVolInst`.
        const VolumeInstance* lpVolInst = mEntityManager.GetVolumeInstance(liVolumeInstanceIndex);

        if (!lpVolInst->IsCollidable())
        {
            return;
        }

        // DWARF :1231 -- `const rw::collision::Volume * lpVolume`.
        const rw::collision::Volume* lpVolume = mVolumeManager.GetRwVolume(lpVolInst->miVolumeIndex);

        // DWARF :1229 -- `AABBox lAabb`. rw::collision::AABBox is only NAMED in this TU: its
        // real home (vendor/renderware/collision/AABBox.hpp) pulls the SDK
        // rw::math::vpu::Vector3 CLASS into a TU that already has the vendor 4-lane POD via
        // BrnCommonTypes.h, and the two cannot coexist -- a PRE-EXISTING Vector3 fork reported
        // by three earlier readers (CgsVolumeManager.cpp:54-77, CgsSceneSweeper_wQ5_01.cpp:26-53,
        // PropManager_wQ4_03.cpp:289-301). OverlapGenerationIO::AABBoxRows is the byte image of
        // AABBox already declared for exactly this purpose in the header this TU includes
        // (two 16-byte corner rows, pinned by the mounted layout oracle
        // PropManager_wQ4_03_embed_check.cpp), so no new local fork is minted here.
        OverlapGenerationIO::AABBoxRows lAabb;

        lpVolume->GetBBox(
            &lpVolInst->mWorldSpaceTransform,
            1,
            *reinterpret_cast<rw::collision::AABBox*>(&lAabb));

        {
            // DWARF opens an inner block at :1237 for `Vector3 lPadding` -- and the asm's
            // second GetVolumeInstance call is inside it.
            const Vector3 lPadding =
                mEntityManager.GetVolumeInstance(liVolumeInstanceIndex)->mPadding;

            lpOverlapGenerationInput->UpdateBody(static_cast<u32>(liVolumeInstanceIndex),
                                                 reinterpret_cast<const rw::collision::AABBox*>(&lAabb),
                                                 lPadding,
                                                 lVolumeInstanceID);
        }
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1255);
    }
}

// ---------------------------------------------------------------------------
// SceneManagerModule::ProcessSetPaddingEvent @ 0x828CF9A8  (46 insns)
//   DWARF CgsSceneManagerModule.h:337, body CgsSceneManagerModule.cpp:1113,
//   local :1117 `int32_t liVolumeInstIndex`.
//
// Drain leg for InSceneUpdateInterface::mSetPaddingQueue (idx 1473 of
// BridgeInputSceneUpdateInterfaceToSubModules).
//
//   0x828CF9C4  cmplwi r27,0 / bne          -- assert the input buffer (:1115)
//   0x828CF9F0  ld r4, 0(r30)               -- lrEvent.mVolInstanceId. A 64-bit `ld` off
//                                              the event's FIRST byte: the whole packed
//                                              VolumeInstanceId (CgsSceneManagerIO_EventSetPadding.h)
//   0x828CF9FC  bl EntityManager::GetVolumeInstanceIndexByID
//   0x828CFA04  cmpwi r31,-1 / beq 0x828CFA3C
//                                           -- miss arm: assert (:1129) and nothing else
//   0x828CFA18  lvx128 v1, r30, 0x10        -- lrEvent.mPadding (the event's +0x10 lane)
//   0x828CFA1C  bl EntityManager::SetVolumePadding(index, padding)
//   0x828CFA24  ld r5, 0(r30)               -- re-read the id for the call below
//   0x828CFA30  bl SceneManagerModule::UpdateCollisionBody(index, id, buffer)
// ---------------------------------------------------------------------------
void SceneManagerModule::ProcessSetPaddingEvent(const SceneManagerIO::InEventSetPadding& lrEvent,
                                                OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1115);

    const s32 liVolumeInstIndex =
        mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolInstanceId);

    if (liVolumeInstIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        mEntityManager.SetVolumePadding(liVolumeInstIndex, lrEvent.mPadding);

        UpdateCollisionBody(liVolumeInstIndex, lrEvent.mVolInstanceId, lpOverlapGenerationInput);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1129);
    }
}

// ---------------------------------------------------------------------------
// SceneManagerModule::ProcessForceNoPaddingEvent @ 0x828CFC80  (46 insns)
//   DWARF CgsSceneManagerModule.h:343, body CgsSceneManagerModule.cpp:1187,
//   local :1191 `int32_t liVolumeInstIndex`.
//
// Drain leg for InSceneUpdateInterface::mForceNoPaddingQueue (idx 1555).
//
//   0x828CFC9C  cmplwi r30,0 / bne          -- assert the input buffer (:1189)
//   0x828CFCC8  ld r4, 0(r28)               -- lrEvent.mVolInstanceId (8-byte id, the
//                                              event's only field)
//   0x828CFCD0  bl EntityManager::GetVolumeInstanceIndexByID
//   0x828CFCD8  cmpwi r31,-1 / beq 0x828CFD14  -- miss arm: assert (:1203) only
//   0x828CFCE4  stw r31, var_40(r1)         -- the console builds the one-word
//   0x828CFCEC  bl sub_828B0380             --   InForceNoPadding on the stack, fetches
//   0x828CFCF4  bl InForceNoPadding::AddEvent --  the write-locked queue and appends:
//                                              i.e. InputBuffer::ForceNoPadding(index),
//                                              inlined. De-inlined back to the member the
//                                              DWARF declares (CgsOverlapGenerationModuleIO.h:216,
//                                              body already landed by cluster D1) -- the
//                                              DWARF call list for THIS function names
//                                              `OverlapGenerationIO::InputBuffer::ForceNoPadding`
//                                              explicitly.
//   0x828CFD00  ld r5, 0(r28)               -- re-read the id
//   0x828CFD08  bl SceneManagerModule::UpdateCollisionBody(index, id, buffer)
// ---------------------------------------------------------------------------
void SceneManagerModule::ProcessForceNoPaddingEvent(const SceneManagerIO::InEventForceNoPadding& lrEvent,
                                                    OverlapGenerationIO::InputBuffer* lpOverlapGenerationInput)
{
    CGS_ASSERT_AT(lpOverlapGenerationInput != NULL, "lpOverlapGenerationInputBuffer != NULL",
                  KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1189);

    const s32 liVolumeInstIndex =
        mEntityManager.GetVolumeInstanceIndexByID(lrEvent.mVolInstanceId);

    if (liVolumeInstIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        lpOverlapGenerationInput->ForceNoPadding(static_cast<u32>(liVolumeInstIndex));

        UpdateCollisionBody(liVolumeInstIndex, lrEvent.mVolInstanceId, lpOverlapGenerationInput);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 1203);
    }
}

// ---------------------------------------------------------------------------
// SceneManagerModule::ProcessClearEntityPaddingEvent @ 0x828CFA60  (136 insns)
//   DWARF CgsSceneManagerModule.h:340, body CgsSceneManagerModule.cpp:1142.
//   Locals (DWARF): :1145 `Vector3 lZero`, :1146 `const VolumeInstance * lpVolInst`,
//   :1147 `uint16_t lu16EntityIdx`, :1148 `int32_t liVolumeInstIndex`, and inside the
//   loop body :1158 `VolumeInstanceId lVolId`.
//
// Drain leg for InSceneUpdateInterface::mClearEntityPaddingQueue (idx 1514). Walks an
// ENTITY's whole volume-instance chain and zeroes every instance's sweep padding.
//
//   0x828CFA84  cmplwi r21,0 / bne              -- assert the input buffer (:1144)
//   0x828CFAC0  lfs f0, flt_82001CC0 (== 0.0f)
//   0x828CFAC8  stfs x3 + stw 0                 -- lZero = {0,0,0,0}; loaded back into
//                                                  v127 at 0x828CFBCC and re-used for
//                                                  every iteration
//   0x828CFAB0  lwz r4, 0(r28)                  -- lrEvent.mEntity (a 4-byte EntityId --
//                                                  note the `lwz`, NOT the `ld` the two
//                                                  VolumeInstanceId events use)
//   0x828CFAD8  bl <IndexedHashTable<EntityId,u16,541>::Get>
//   0x828CFAE0..0x828CFAE8  r26 = element ? *(u16*)element : -1
//                                               -- i.e. EntityManager::GetEntityIndexByID,
//                                                  inlined. De-inlined back to the member
//                                                  (the DWARF call list names it).
//   0x828CFAEC  clrlwi/cmplwi 0xFFFF / bne      -- assert "Entity not found (ClearPadding): "
//                                                  (:1150). ⚠️ NOT A GATE: the miss path
//                                                  falls straight through to the walk with
//                                                  lu16EntityIdx == 0xFFFF. Faithful.
//   0x828CFB94  bl EntityManager::GetFirstEntityVolumeInstance(lu16EntityIdx,
//                                                              &liVolumeInstIndex)
//   0x828CFB9C  cmplwi r27,0 / beq -> return    -- the walk is a plain `while (inst)`
//   loop body @0x828CFBD0:
//     cmpwi r31,-1 / beq 0x828CFC3C             -- the -1 arm fires assert (:1165) only
//     0x828CFBD8..0x828CFC1C                    -- the inlined EntityManager::
//                                                  GetVolumeInstanceIdByIndex(liVolumeInstIndex):
//                                                  the SAME bounds assert (baked file
//                                                  aDP4B5MainBurno_439 == CgsEntityManager.h,
//                                                  line 0x159 == 345, message "liIndex <
//                                                  KI_MAX_NUM_VOLUME_INSTANCES &..."), the
//                                                  CONST pool operator[] @0x828B71E8 and
//                                                  `ld 0x50` == VolumeInstance::mUserID.
//                                                  De-inlined to the member @0x828B9E10.
//     0x828CFC20  bl EntityManager::SetVolumePadding(liVolumeInstIndex, lZero)
//     0x828CFC34  bl SceneManagerModule::UpdateCollisionBody(liVolumeInstIndex, lVolId, buffer)
//   loop tail @0x828CFC54:
//     lwz r4,0x60(r27)                          -- lpVolInst->miNextEntityVolumeInstance
//     bl EntityManager::GetVolumeInstance (0x828B9F28, the CONST overload)
//     bne -> loop body                          -- i.e. EntityManager::
//                                                  GetNextEntityVolumeInstance, inlined --
//                                                  see the note below.
//
// ⚠️ MISSING DECLARATION, REPORTED NOT EDITED. The loop tail is DWARF's
// `EntityManager::GetNextEntityVolumeInstance(const VolumeInstance*, int32_t*) const`
// (declared CgsEntityManager.h:120, body CgsEntityManager.h:465 -- a header inline with
// NO out-of-line X360 symbol, which is why the asm shows its two steps in place). This
// tree's CgsEntityManager.h does not declare it (the wave-Q5 A2 owner listed it as
// deliberately out of scope, entmgr.owner.md section on omissions), and CgsEntityManager.*
// is read-only for this cluster -- so the console's own inlined form is what is written
// here, and the exact declaration to add is reported in scratchpad/waveQ5/e1b.owner.md.
// Re-de-inline this to the member the moment that declaration lands.
//
// ⚠️ WHY THE `const EntityManager&` ALIAS. `GetVolumeInstance` is OVERLOADED on constness
// (const @0x828B9F28 / non-const @0x828B9FD8) and the two X360 symbols say which one each
// caller used: this function's xrefs list 0x828B9F28 (const) and the const pool
// operator[] 0x828B71E8, because the console reaches both through the CONST helpers
// GetNextEntityVolumeInstance / GetVolumeInstanceIdByIndex. Plain `mEntityManager.` from a
// non-const member would silently pick the NON-const overload -- a different X360 symbol
// than the binary calls. The alias keeps the call targets honest; delete it when
// GetNextEntityVolumeInstance is declared.
// ---------------------------------------------------------------------------
void SceneManagerModule::ProcessClearEntityPaddingEvent(const SceneManagerIO::InEventClearEntityPadding& lEvent,
                                                        OverlapGenerationIO::InputBuffer* lpOverlapGenerationInputBuffer)
{
    CGS_ASSERT_AT(lpOverlapGenerationInputBuffer != NULL, "lpOverlapGenerationInputBuffer != NULL", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1144);

    // DWARF CgsSceneManagerModule.cpp:1145..:1148: lZero (the float3 constructor, ARTIST 0x828CFAC0..0x828CFAD4: one 0.0f
    // load, three stfs and a zero w word), lpVolInst, lu16EntityIdx, liVolumeInstIndex; :1158 lVolId.
    Vector3 lZero(0.0f, 0.0f, 0.0f);
    const VolumeInstance* lpVolInst;
    u16 lu16EntityIdx;
    s32 liVolumeInstIndex;

    // A miss yields KU16_INVALID_ENTITY_INDEX (0xFFFF) and the tripwire fires (streamed, line :1150, ARTIST 0x828CFB6C li r5, 0x47e),
    // but it does not stop the walk.
    lu16EntityIdx = mEntityManager.GetEntityIndexByID(lEvent.mEntity);
    CGS_ASSERT_STREAM_AT(lu16EntityIdx != KU16_INVALID_ENTITY_INDEX, "Entity not found (ClearPadding): " << CgsDev::E_PRINTMODE_HEX << lEvent.mEntity,
                         CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1150);

    lpVolInst = mEntityManager.GetFirstEntityVolumeInstance(lu16EntityIdx, &liVolumeInstIndex);
    while (lpVolInst != NULL)
    {
        if (liVolumeInstIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
        {
            const VolumeInstanceId lVolId = mEntityManager.GetVolumeInstanceIdByIndex(liVolumeInstIndex);

            mEntityManager.SetVolumePadding(liVolumeInstIndex, lZero);

            UpdateCollisionBody(liVolumeInstIndex, lVolId, lpOverlapGenerationInputBuffer);
        }
        else
        {
            CGS_FAIL_AT("Volume instance not found", CGS_ARTIST_CGSSCENEMANAGERMODULE_FILE, 1165);
        }

        lpVolInst = mEntityManager.GetNextEntityVolumeInstance(lpVolInst, &liVolumeInstIndex);
    }
}

}

// ============================================================================
// FOLDED FROM CgsSceneManagerModule_wSQ1.cpp (wave SQ1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =============================================================================
// GameShared/GameClasses/SceneManager/CgsSceneManagerModule_wSQ1.cpp
//
// THE SCENE-QUERY PIPELINE -- the two passes SceneManagerModule::ProcessSceneQueries
// @0x828D57D0 runs over a query input buffer, and the fine-query dispatchers under them.
// Scene-query wave 1 (2026-09-02). Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic
// parity, not byte match); every constant below is read out of the image, never guessed.
//
//   SceneManagerModule::ProcessCoarseQueries                  @ 0x828CE770   (73 insns)   REAL
//   SceneManagerModule::ProcessCoarseSpatialPartitionQueries  @ 0x828CDB80   (79 insns)   REAL (dispatcher)
//   SceneManagerModule::ProcessFineQueries                    @ 0x828D5608   (114 insns)  REAL
//   SceneManagerModule::ProcessFineQueriesDirectly            @ 0x828D4F80   (418 insns)  REAL
//   SceneManagerModule::ProcessLineTestNearest                @ 0x828D38C0   (315 insns)  REAL
//   SceneManagerModule::ProcessTriangleCollisionLineTestNearests  (234 insns)  REAL (direct and streamed arms)
//   SceneManagerModule::ProcessCoarseSphereTest                             REAL
//   SceneManagerModule::ProcessCoarseFrustumTestVp                          REAL (tree-walk arm), narrowing arm LOUD
//   -- and, as loud traps, the three coarse handlers this build has no producer for yet
//      (see the block near the end of the file).
//
// The two coarse handlers landed 2026-09-11, when the traffic module's post-scene stage
// started posting its player-centred sphere query and its per-race-car AI frustum queries and
// the world bridge began carrying them: both arms of the coarse dispatcher then ran into an
// unreconstructed consumer every frame.
//
// ⭐ WHY THIS TU EXISTS. Every race car posts one 10 m "nearest" down-ray per frame
// (VehicleManager::GenerateAboveGroundLineTests @0x82633990, entity-type flags == 2 == the
// WORLD bit). Its answer -- AboveGroundTestResult.mbValid -- is guard 8 of UpdateDriftState
// @0x8261F94C, and until this TU existed the ray had NO consumer on this build:
// WorldModule::BridgePhysicsSceneQueriesToScene was an inert gate and ProcessSceneQueries
// skipped both passes. Measured last wave: 134 drift entries, 134 exits, all guard 8;
// mbValid == 0 on every frame of the session. The chain this file closes is
//   GenerateAboveGroundLineTests -> BridgePhysicsSceneQueriesToScene (type 6 -> the query
//   buffer's nearest-line queue) -> ProcessSceneQueries -> ProcessFineQueries ->
//   ProcessFineQueriesDirectly -> ProcessLineTestNearest (world-only: park the test on the
//   TriCacheQueryBuffer) -> ProcessTriangleCollisionLineTestNearests (line vs the static
//   poly-soup world) -> OutSceneQueryResultsQueue::AddTriangleCollisionLineTestNearestResult
//   (record type 2) -> BridgeSceneQueryResultsToPhysics -> ProcessAboveGroundLineTestsResults.
//
// ⛔ WHAT THIS WAVE DOES NOT LAND (named, not hidden):
//   * (LANDED in wave 1b, same day, b5 c6cb403f) BaseCollisionGenerator::
//     CollideLineAgainstPolySoupListNearest @0x828131C0 -- the ray-vs-world kernel over
//     PolygonSoupListSpatialMap::RunQuery @0x82843A80 and CgsGeometric::
//     IntersectLinePolygonSoupNearestSingleSided @0x8283BC98 -- is now a BODY for lines under
//     20 m (CgsCollisionGenerator_wSQ1.cpp + CgsPolygonSoupTests_LineNearest.cpp). Measured:
//     2165 HIT / 0 MISS, mbValid 274/274, drift held 97 frames, exit guard 4 (run sq1_drift2).
//     Only its 20 m+ arm (sub_82843E98) is still a loud trap.
//   * the octree arm's callees live in their own TUs; the race car's world-only rays never
//     reach them.
//
// Image constants (tools/re/x360rd.py, corroborated against each other and the asm):
//   dword_82F33E44 = 0x00000064 (100)       the job-arm threshold in ProcessTriangleCollisionLineTestNearests
//   dword_82F33F64 = 0xFFFFFFFF             EntityId::KU_INVALID_ENTITY_ID (the invalid exclude id)
//   qword_82F33F70 = 0xFFFFFFFFFFFFFFFF     VolumeInstanceId::KU_INVALID_ID
//   flt_82001CC0   = 0.0f                   the "no hit" line parameter
//   flt_82001C98   = 1.0f / flt_820F259C = FLT_MAX  (fine-module constants, not used here)
// =============================================================================

namespace CgsSceneManager
{
    // The pass monitors, registered by SceneManagerModule::Construct (CgsSceneManagerModule.cpp,
    // X360 dword_82F33ED0..dword_82F33EF4 -- "       Coarse" / "       Fine" / the six
    // "           Line*/Sphere*/Vol*" sub-monitors / "       TriCollLTs" / "       TriCollLTNs").
    extern s32 siProcessCoarseQueriesPerfMon;                  // dword_82F33ED0
    extern s32 siProcessFineQueriesPerfMon;                    // dword_82F33ED4
    extern s32 siProcessFineQueriesLineFinePerfMon;            // dword_82F33ED8
    extern s32 siProcessFineQueriesLineNearPerfMon;            // dword_82F33EDC
    extern s32 siProcessFineQueriesLineFastDSPerfMon;          // dword_82F33EE0
    extern s32 siProcessFineQueriesSphereFastPerfMon;          // dword_82F33EE4
    extern s32 siProcessFineQueriesVolFinePerfMon;             // dword_82F33EE8  ("VolFine" == ProcessFineVolumeTest)
    extern s32 siProcessFineQueriesVolNearPerfMon;             // dword_82F33EEC  ("VolNear" == ProcessVolumeTestDeepest)
    extern s32 siProcessTriCollisionLineTestsPerfMon;          // dword_82F33EF0
    extern s32 siProcessTriCollisionLineTestNearestsPerfMon;   // dword_82F33EF4

    namespace
    {
        // The console brackets each pass with `if (id > -1) StartMonitor(id)` ... `if (id > -1)
        // StopMonitor(id)` (a literal `cmpwi cr6, r3, -1 ; ble` before every call).
        inline void StartPassMonitor(s32 liMonitor) { if (liMonitor > -1) CgsDev::PerfMonCpu::StartMonitor(liMonitor); }
        inline void StopPassMonitor(s32 liMonitor)  { if (liMonitor > -1) CgsDev::PerfMonCpu::StopMonitor(liMonitor); }

        // Per-pass query counters. X360 .bss dword_83084860 .. dword_8308488C: each fine pass
        // adds its queue length (`lwz r10 ; add r10, r10, count ; stw r10`), and
        // ProcessTriangleCollisionLineTestNearests keeps a high-water mark. They are the scene
        // manager's per-frame statistics. The debug page binds these exact producer cells and
        // the component Update clears them each frame. Names here document their ARTIST roles;
        // nothing keys on the console addresses.
        s32 siStat_NumLineTestFine          = 0;   // dword_83084860
        s32 siStat_NumLineTestNearest       = 0;   // dword_83084864
        s32 siStat_NumLineTestFastDS        = 0;   // dword_83084868
        s32 siStat_NumSphereTestFast        = 0;   // dword_8308486C
        s32 siStat_NumFineVolumeTest        = 0;   // dword_83084870
        s32 siStat_NumVolumeTestDeepest     = 0;   // dword_83084874
        s32 siStat_NumTriColLineTestsIn     = 0;   // dword_83084878  (input buffer's own, before the merge)
        s32 siStat_NumTriColLineTestNearIn  = 0;   // dword_8308487C
        s32 siStat_NumTriColLineTests       = 0;   // dword_83084880  (after the merge)
        s32 siStat_NumTriColLineTestNear    = 0;   // dword_83084884
        s32 siStat_MaxTriColLineTest        = 0;   // dword_83084888  (high-water mark, ProcessTriangleCollisionLineTests)
        s32 siStat_MaxTriColLineTestNear    = 0;   // dword_8308488C  (high-water mark)

        // The result capacity both callers of BaseCollisionGenerator::CollideLineAgainstPolySoupList
        // hand it (`li r6, 0x20` at 0x828CDFBC in ProcessLineTestFine and 0x828C7064 in
        // ProcessTriangleCollisionLineTests). No DWARF name; the literal is the console's.
        const u16 KU16_MAX_WORLD_LINE_TEST_RESULTS = 0x20;

        // Bit 1 of a query's entity-type flags: the WORLD bit (the `cmplwi r11, 2` world-only
        // short-cut and the `rlwinm r11, r11, 0,30,30` mask of ProcessLineTestFine @0x828CDD0C /
        // 0x828CDF5C -- the same two tests ProcessLineTestNearest makes).
        const u32 KU_FINE_LINE_TEST_WORLD_TYPE_FLAG = 2u;

        // The two invalid-id sentinels the dispatchers stamp on a MISS result, read from the
        // image (see the file banner). Spelled through the id types' own constants so the two
        // homes cannot drift apart.
        inline EntityId InvalidEntityId()                 { return K_INVALID_ENTITY_ID; }                      // dword_82F33F64 (loaded, not folded)
        inline VolumeInstanceId InvalidVolumeInstanceId() { VolumeInstanceId l; l.SetInvalid(); return l; }   // qword_82F33F70

        // The job-arm threshold of ProcessTriangleCollisionLineTestNearests (dword_82F33E44,
        // .data, image value 0x64). Below it the tests run synchronously on the calling thread.
        const s32 KI_MIN_TRI_COL_LINE_TEST_NEARESTS_FOR_JOB = 100;

        // The streamed arm asks for one result per line (the stream creator and the dispatcher
        // are both handed 1).
        const s32 KI_STREAMED_NEAREST_RESULTS_PER_LINE = 1;

        // One line's block in that stream's result buffer, as the arm reads it: the hit count
        // (its first word, tested unsigned) and, 16 bytes in, the first 112-byte hit record --
        // the 16 + 112 * N block CreateCollideLineAgainstPolySoupStream sizes.
        struct LineStreamResultBlock
        {
            u32                                  muNumResults;    // +0x00
            u32                                  mauPad[3];       // +0x04
            CgsGeometric::PolySoupLineNearestResult maFirstResult; // +0x10
        };
        CGS_STATIC_ASSERT((offsetof(LineStreamResultBlock, maFirstResult) == 0x10), "the hit record follows a 16-byte header");
        CGS_STATIC_ASSERT((sizeof(CgsGeometric::Line) == 32), "a line command is the stream's 32-byte record");

        // The console's empty-result line parameter (flt_82001CC0).
        const f32 KF_NO_HIT_LINE_PARAM = 0.0f;

        // Bit 1 of a query's entity-type flags -- the WORLD bit. The coarse broad phase does
        // not hold the world, so both coarse handlers with a producer trip on it.
        const u32 KX_COARSE_QUERY_WORLD_TYPE_BIT = 2;
        const char KAC_COARSE_BRIDGE_ARTIST_FILE[] =
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerBridgeFunctions.cpp";

        // How many result-run seats the coarse VP frustum pass carries across one queue walk
        // (the two 16-byte scratch blocks the dispatcher seeds are four s32 / four pointers).
        const s32 KI_COARSE_FRUSTUM_QUERY_SEATS = 4;

        // The common tail all implemented coarse handlers share, written out once: publish one finished coarse
        // batch as a single variable-size event on the scene output's results queue. The
        // broad phase answers in entity pool INDICES, so each is resolved to its public id on
        // the way out; the event is three header words plus one id per result, which is the
        // size the queue is asked for.
        void EmitCoarseQueryResult(EntityManager&                lrEntityManager,
                                   SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
                                   SceneQueryId                  lQueryId,
                                   s32                           liNumResults,
                                   s32                           liNumAttempted,
                                   const u16*                    lpu16Results)
        {
            SceneManagerIO::OutCoarseQueryResult* lpResult =
                static_cast<SceneManagerIO::OutCoarseQueryResult*>(
                    lpSceneOutputBuffer->GetSceneQueryResultsQueueForWrite()->AllocateEvent(
                        SceneManagerIO::OutCoarseQueryResult::KI_EVENT_TYPE,
                        static_cast<s32>(4 * (liNumResults + 3))));

            lpResult->mQueryId              = lQueryId;
            lpResult->miNumResults          = liNumResults;
            lpResult->miNumResultsAttempted = liNumAttempted;

            EntityId* lpIds = lpResult->GetEntityIds();
            for (s32 liResult = 0; liResult < liNumResults; ++liResult)
            {
                const u16 lu16Index = lpu16Results[liResult];
                CGS_ASSERT(lu16Index < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");

                const EntityId lId = lrEntityManager.GetEntityIdByIndex(lu16Index);
                CGS_ASSERT(lId != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID");

                lpIds[liResult] = lId;
            }
        }

        // A CgsGeometric::Line is two 16-byte lanes; the console fills them with whole-lane
        // `lvx128/stvx128` copies of the query's mLineStart/mLineEnd (all four floats, w included).
        inline Vector3Plus LaneCopy(const Vector3& lrLane)
        {
            Vector3Plus lOut;
            lOut.mV = lrLane.mV;
            return lOut;
        }
        inline Vector3 ZeroLane() { Vector3 lZero; lZero.SetZero(); return lZero; }   // vspltisw v0, 0
        // The literal zero ids the tri-collision pass stamps (`li r5, 0 ; li r6, 0`).
        inline VolumeInstanceId ZeroVolumeInstanceId() { VolumeInstanceId l; l.muId = 0; return l; }

        // [DIAG] host-only, opt-in (BRN_SCENE_QUERY_DIAG=1), capped at 64 lines: what each deepest-volume query
        // answered (ProcessVolumeTestDeepest @0x828D4460). NOT IN THE X360 BINARY; nothing behavioural.
        // world: the world test's result count (-1 = no world bit); cand: the coarse candidates (-1 = a world hit
        // answered first); excl: the exclude index (0xFFFF = none).
        void NoteVolumeTestDeepest(u32 luQueryId, u32 lx32Flags, s32 liWorldResults, s32 liCandidates,
                                   u16 lu16ExcludeEntityIndex, bool lbExcludeParts,
                                   const SceneManagerIO::OutEventVolumeTestDeepestResult& lrPosted)
        {
            static s32 siLines = 0;
            ++siLines;
            *CgsDev::Log::gpDebugPrint
                << "[scene-query] deepest q=" << luQueryId << " flags=" << lx32Flags
                << " world=" << liWorldResults << " cand=" << liCandidates
                << " excl=" << static_cast<u32>(lu16ExcludeEntityIndex) << " parts=" << (lbExcludeParts ? 1 : 0)
                << " -> depth=" << lrPosted.mfDepth << " hit=" << (lrPosted.mbIntersection ? 1 : 0) << "\n";
        }
    }

    // =========================================================================================
    // ProcessCoarseQueries @ 0x828CE770  (CgsSceneManagerModule.cpp:847..)
    //
    //   four null tripwires (:847/:848/:849/:850, non-gating)
    //   0x828CE83C  CreateIOBuffer<SpatialPartitionIO::OutputBuffer>(lpOutputBufferStack, "SpacialPartition")
    //   0x828CE848  LockBuffersForIO(lpSceneOutput /*write*/, lpSceneInput /*read*/)   (sub_823B6FE0)
    //   0x828CE854  LockForWrite(spatialPartitionOut)
    //   0x828CE868  ProcessCoarseSpatialPartitionQueries(this, lpSceneInput, spatialPartitionOut, lpSceneOutput)
    //   0x828CE870  UnlockForWrite(spatialPartitionOut)
    //   0x828CE87C  UnlockBuffersForIO(lpSceneOutput, lpSceneInput)                  (sub_823B7060)
    //   0x828CE888  DestroyIOBuffer<SpatialPartitionIO::OutputBuffer>(lpOutputBufferStack, ...)
    // =========================================================================================
    // Keep the page attached to the producer-owned cells above. Registration order and captions
    // follow SceneManagerDebugComponent::OnActivate @ 0x828AB568; these are live pointers, not copies.
    void SceneManagerModule::RegisterDebugPageCounters(SceneManagerDebugComponent& lrComponent)
    {
        lrComponent.RegisterVariable(&siStat_NumLineTestFine,          "Num fine LTs");
        lrComponent.RegisterVariable(&siStat_NumLineTestNearest,       "Num fine LTNs");
        lrComponent.RegisterVariable(&siStat_NumLineTestFastDS,        "Num fine LTFDSs");
        lrComponent.RegisterVariable(&siStat_NumSphereTestFast,        "Num fine STFs");
        lrComponent.RegisterVariable(&siStat_NumFineVolumeTest,        "Num fine VTs");
        lrComponent.RegisterVariable(&siStat_NumVolumeTestDeepest,     "Num fine VTNs");
        lrComponent.RegisterVariable(&siStat_NumTriColLineTestsIn,     "Num generated Triangle LTs");
        lrComponent.RegisterVariable(&siStat_NumTriColLineTestNearIn,  "Num generated Triangle LTNs");
        lrComponent.RegisterVariable(&siStat_NumTriColLineTests,       "Total triangle LTs");
        lrComponent.RegisterVariable(&siStat_NumTriColLineTestNear,    "Total triangle LTNs");
        lrComponent.RegisterVariable(&siStat_MaxTriColLineTest,        "Max triangle LTs");
        lrComponent.RegisterVariable(&siStat_MaxTriColLineTestNear,    "Max triangle LTNs");

        lrComponent.SetReadOnly(&siStat_NumLineTestFine, true);
        lrComponent.SetReadOnly(&siStat_NumLineTestNearest, true);
        lrComponent.SetReadOnly(&siStat_NumLineTestFastDS, true);
        lrComponent.SetReadOnly(&siStat_NumSphereTestFast, true);
        lrComponent.SetReadOnly(&siStat_NumFineVolumeTest, true);
        lrComponent.SetReadOnly(&siStat_NumVolumeTestDeepest, true);
        lrComponent.SetReadOnly(&siStat_NumTriColLineTestsIn, true);
        lrComponent.SetReadOnly(&siStat_NumTriColLineTestNearIn, true);
        lrComponent.SetReadOnly(&siStat_NumTriColLineTests, true);
        lrComponent.SetReadOnly(&siStat_NumTriColLineTestNear, true);
        lrComponent.SetReadOnly(&siStat_MaxTriColLineTest, true);
        lrComponent.SetReadOnly(&siStat_MaxTriColLineTestNear, true);
    }

    // X360 0x828AB500 stores zero to dword_83084860..dword_8308488C on each component update.
    void SceneManagerModule::ResetDebugPageCounters()
    {
        siStat_NumLineTestFine = 0;
        siStat_NumLineTestNearest = 0;
        siStat_NumLineTestFastDS = 0;
        siStat_NumSphereTestFast = 0;
        siStat_NumFineVolumeTest = 0;
        siStat_NumVolumeTestDeepest = 0;
        siStat_NumTriColLineTestsIn = 0;
        siStat_NumTriColLineTestNearIn = 0;
        siStat_NumTriColLineTests = 0;
        siStat_NumTriColLineTestNear = 0;
        siStat_MaxTriColLineTest = 0;
        siStat_MaxTriColLineTestNear = 0;
    }

    void SceneManagerModule::ProcessCoarseQueries(CgsModule::IOBufferStack* lpInputBufferStack,
                                                  CgsModule::IOBufferStack* lpOutputBufferStack,
                                                  SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                                  SceneManagerIO::OutputBuffer* lpSceneOutputBuffer)
    {
        CGS_ASSERT_AT(lpInputBufferStack != NULL, "lpInputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 847);
        CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 848);
        CGS_ASSERT_AT(lpSceneInputBuffer != NULL, "lpSceneInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 849);
        CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 850);

        SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer(&lpSpatialPartitionOutputBuffer, "SpacialPartition");

        CgsModule::LockBuffersForIO(lpSceneOutputBuffer, lpSceneInputBuffer);
        lpSpatialPartitionOutputBuffer->LockForWrite();

        ProcessCoarseSpatialPartitionQueries(lpSceneInputBuffer, lpSpatialPartitionOutputBuffer,
                                             lpSceneOutputBuffer);

        lpSpatialPartitionOutputBuffer->UnlockForWrite();
        CgsModule::UnlockBuffersForIO(lpSceneOutputBuffer, lpSceneInputBuffer);

        lpOutputBufferStack->DestroyIOBuffer(&lpSpatialPartitionOutputBuffer);
    }

    // =========================================================================================
    // ProcessCoarseSpatialPartitionQueries @ 0x828CDB80  (CgsSceneManagerBridgeFunctions.cpp)
    //
    // Walk the query input's COARSE queue (VariableEventQueue, read-locked getter @0x828AF270)
    // and dispatch each record on its type id:
    //   0 -> ProcessCoarseLineTest(this, spOut, event, sceneOut)          @0x828C6D78
    //   1 -> ProcessCoarseSphereTest(this, spOut, event, sceneOut)        @0x828C6B48
    //   2 -> ProcessCoarseVolumeTest(this, event, spOut, sceneOut)        @0x828C62C0
    //   3 -> ProcessCoarseFrustumTest(this, spOut, event, sceneOut)       @0x828C6918
    //   4 -> ProcessCoarseFrustumTestVp(this, spOut, event, previousCounts, previousRuns, sceneOut)
    //        -- the two 16-byte stack blocks the console memsets to 0xFF and 0x00 before the
    //           loop are that pass's four-seat scratch: four s32 result counts seeded to -1
    //           and four result-run pointers seeded to null (see the handler).
    //   default -> ignored.
    // The coarse getter is re-fetched for GetNextEvent every iteration (the console calls
    // SceneManagerIO::InputBuffer_Query::GetCoarseQueryQueue again at 0x828CDC98).
    //
    // The case numbers are the console's raw jump-table indices. They pin the plain
    // VOLUME == 2 and FRUSTUM == 3 ids; the live emitters pin SPHERE == 1 and
    // FRUSTUM_VP == 4. The queue header records those same ids. No ARTIST producer/use
    // attests plain VolumeTest or FrustumTest enqueue methods, so those APIs stay absent.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseSpatialPartitionQueries(
        const SceneManagerIO::InputBuffer_Query*  lpSceneInputBuffer,
        SpatialPartitionIO::OutputBuffer*         lpSpatialPartitionOutputBuffer,
        SceneManagerIO::OutputBuffer*             lpSceneOutputBuffer)
    {
        // DWARF CgsSceneManagerBridgeFunctions.cpp:493..:498: the two four-seat arrays (aggregate-initialised: ARTIST stores
        // the four nulls, then the four -1 seeds, 0x828CDBA0..0x828CDBCC), liId, liSize and lpEvent (no initialisers: ARTIST
        // stores nothing for the last two). The VP pass fills a seat when its query claims one and reads a seat when its
        // query narrows an earlier one.
        const u16* lapUnionTestResults[4] = { 0, 0, 0, 0 };
        s32        laiNumUnionTestResults[4] = { -1, -1, -1, -1 };
        s32                     liId;
        s32                     liSize;
        const CgsModule::Event* lpEvent;

        liId = lpSceneInputBuffer->GetCoarseQueryQueue()->GetFirstEvent(&lpEvent, &liSize);
        while (liId >= 0)
        {
            // The PS3 line table lays the arms out as 0 (:512), 1 (:520), 3 (:527), 4 (:535), 2 (:543).
            switch (liId)
            {
            case 0:
            {
                // The variable queue exposes a generic Event pointer; ARTIST's record is the
                // DecFIGS InEventLineTest payload.
                const SceneManagerIO::InEventLineTest& lCommand = *reinterpret_cast<const SceneManagerIO::InEventLineTest*>(lpEvent);
                ProcessCoarseLineTest(lpSpatialPartitionOutputBuffer, lCommand, lpSceneOutputBuffer);
                break;
            }
            case 1:
            {
                const SceneManagerIO::InEventSphereTest& lCommand = *static_cast<const SceneManagerIO::InEventSphereTest*>(lpEvent);
                ProcessCoarseSphereTest(lpSpatialPartitionOutputBuffer, lCommand, lpSceneOutputBuffer);
                break;
            }
            case 3:
            {
                const SceneManagerIO::InEventFrustumTest& lRequest = *static_cast<const SceneManagerIO::InEventFrustumTest*>(lpEvent);
                ProcessCoarseFrustumTest(lpSpatialPartitionOutputBuffer, lRequest, lpSceneOutputBuffer);
                break;
            }
            case 4:
                ProcessCoarseFrustumTestVp(lpSpatialPartitionOutputBuffer, lpEvent,
                                           laiNumUnionTestResults, lapUnionTestResults,
                                           lpSceneOutputBuffer);
                break;
            case 2:
            {
                const SceneManagerIO::InEventVolumeTest& lRequest = *static_cast<const SceneManagerIO::InEventVolumeTest*>(lpEvent);
                ProcessCoarseVolumeTest(lRequest, lpSpatialPartitionOutputBuffer, lpSceneOutputBuffer);
                break;
            }
            default:
                break;
            }

            liId = lpSceneInputBuffer->GetCoarseQueryQueue()->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // =========================================================================================
    // ProcessFineQueries @ 0x828D5608  (CgsSceneManagerModule.cpp:880..)
    //
    //   four null tripwires (:880/:881/:882/:883)
    //   0x828D56E0  CreateIOBuffer<SpatialPartitionIO::OutputBuffer>(outStack, "SpacialPartition")
    //   0x828D56F4  CreateIOBuffer<FineIntersectionTestIO::OutputBuffer>(outStack, "FineTest")
    //   0x828D5708  CreateIOBuffer<SceneManagerIO::TriCacheQueryBuffer>(outStack, "TriCacheQuery")
    //   0x828D5714  LockBuffersForIO(sceneOut /*write*/, sceneIn /*read*/)
    //   0x828D5720  LockForWrite(spatialPartitionOut)
    //   0x828D572C  LockForWrite(fineTestOut)
    //   0x828D5740  CreateIOBuffer<CgsCollision::CollisionGenerator>(INPUT stack, "Contact Generator")
    //   0x828D5758  BaseCollisionGenerator::Prepare(gen, gen + 0x12400, 0x200000)
    //               == CollisionGenerator::Prepare() (the embedded 2 MB results arena; the
    //               same inlined pair VehicleManager::StartVehicleContactGeneration emits)
    //   0x828D5778  ProcessFineQueriesDirectly(this, sceneIn, gen, triCacheQuery, spOut, fineOut, sceneOut)
    //   0x828D5784  DestroyIOBuffer<CollisionGenerator>(INPUT stack, ...)
    //   0x828D578C  UnlockForWrite(spatialPartitionOut)
    //   0x828D5794  UnlockForWrite(fineTestOut)
    //   0x828D57A0  UnlockBuffersForIO(sceneOut, sceneIn)
    //   0x828D57AC  DestroyIOBuffer<TriCacheQueryBuffer>(outStack)
    //   0x828D57B8  DestroyIOBuffer<FineIntersectionTestIO::OutputBuffer>(outStack)
    //   0x828D57C4  DestroyIOBuffer<SpatialPartitionIO::OutputBuffer>(outStack)
    //   (note: the TriCacheQuery buffer is NOT lock-bracketed here -- ProcessFineQueriesDirectly
    //    write-locks it itself.)
    // =========================================================================================
    void SceneManagerModule::ProcessFineQueries(CgsModule::IOBufferStack* lpInputBufferStack,
                                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                                SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer,
                                                SceneManagerIO::OutputBuffer* lpSceneOutputBuffer)
    {
        CGS_ASSERT_AT(lpInputBufferStack != NULL,  "lpInputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 880);    // :880
        CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 881);   // :881
        CGS_ASSERT_AT(lpSceneInputBuffer != NULL,  "lpSceneInputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 882);    // :882
        CGS_ASSERT_AT(lpSceneOutputBuffer != NULL, "lpSceneOutputBuffer != NULL", KAC_CGS_SCENE_MANAGER_MODULE_ASSERT_FILE, 883);   // :883

        SpatialPartitionIO::OutputBuffer*      lpSpatialPartitionOutputBuffer = 0;
        FineIntersectionTestIO::OutputBuffer*  lpFineTestOutputBuffer         = 0;
        SceneManagerIO::TriCacheQueryBuffer*   lpTriCacheQueryBuffer          = 0;
        lpOutputBufferStack->CreateIOBuffer(&lpSpatialPartitionOutputBuffer, "SpacialPartition");
        lpOutputBufferStack->CreateIOBuffer(&lpFineTestOutputBuffer, "FineTest");
        lpOutputBufferStack->CreateIOBuffer(&lpTriCacheQueryBuffer, "TriCacheQuery");

        CgsModule::LockBuffersForIO(lpSceneOutputBuffer, lpSceneInputBuffer);
        lpSpatialPartitionOutputBuffer->LockForWrite();
        lpFineTestOutputBuffer->LockForWrite();

        CgsCollision::CollisionGenerator* lpCollisionGenerator;
        lpInputBufferStack->CreateIOBuffer(&lpCollisionGenerator, "Contact Generator");
        lpCollisionGenerator->Prepare();

        ProcessFineQueriesDirectly(lpSceneInputBuffer, lpCollisionGenerator, lpTriCacheQueryBuffer,
                                   lpSpatialPartitionOutputBuffer, lpFineTestOutputBuffer,
                                   lpSceneOutputBuffer);

        lpInputBufferStack->DestroyIOBuffer(&lpCollisionGenerator);

        lpSpatialPartitionOutputBuffer->UnlockForWrite();
        lpFineTestOutputBuffer->UnlockForWrite();
        CgsModule::UnlockBuffersForIO(lpSceneOutputBuffer, lpSceneInputBuffer);

        lpOutputBufferStack->DestroyIOBuffer(&lpTriCacheQueryBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpFineTestOutputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpSpatialPartitionOutputBuffer);
    }

    // =========================================================================================
    // ProcessFineQueriesDirectly @ 0x828D4F80  (CgsSceneManagerBridgeFunctions.cpp:579..)
    //
    //   four null tripwires (:579 sceneIn / :580 spatialPartitionOut / :581 fineTestOut / :582 sceneOut)
    //   0x828D5044  LockForWrite(triCacheQuery)
    //   six passes, each `StartMonitor ; n = queue.GetLength() ; stat += n ; for i < n:
    //   handler(queue.GetEvent(i)) ; StopMonitor`, in this order:
    //     LineFine   (0x828AF318 / GetEvent 0x828ACED0 stride 64)  -> ProcessLineTestFine
    //     LineNear   (0x828AF3C0 / GetEvent 0x828ACF78 stride 64)  -> ProcessLineTestNearest
    //     LineFastDS (0x828AF468 / inline GetEvent stride 64)      -> ProcessLineTestFastDoubleSided
    //     SphereFast (0x828AF510 / GetEvent 0x828AD020)            -> ProcessSphereTestFast
    //     VolNear    (0x828AF5B8 / inline GetEvent stride 224)     -> ProcessVolumeTestDeepest
    //     VolFine    (0x828AF660 / inline GetEvent stride 224)     -> ProcessFineVolumeTest
    //   (each inline GetEvent carries the three CgsBaseEventQueue.h:272/:274/:275 tripwires
    //    -- the queue's own GetEvent does that on the host)
    //   0x828D54D4..0x828D5560  stats += the input buffer's own tri-collision queue lengths, then
    //                           MERGE the input buffer's three tri-collision queues onto the
    //                           TriCacheQueryBuffer's (BaseEventQueue<T>::Append x3:
    //                           sub_828B9668 LineTest, sub_828B9758 LineTestNearest, and the
    //                           InEventTriangleCollisionSphereTest Append @0x828B9848)
    //   0x828D5568..0x828D55A8  stats += the merged lengths
    //   0x828D55BC  ProcessTriangleCollisionLineTests(this, gen, triCacheQuery.LineTestQueue, sceneOut)
    //   0x828D55D8  ProcessTriangleCollisionLineTestNearests(this, gen, triCacheQuery.NearestQueue, sceneOut)
    //   0x828D55F4  ProcessTriangleCollisionSphereTests(this, gen, triCacheQuery.SphereQueue, sceneOut)
    //   0x828D55FC  UnlockForWrite(triCacheQuery)
    //
    // The per-pass queue length is read ONCE before each loop (`lwz r28, 8(r3)`), so handlers
    // that push more work onto the SAME queue are not re-walked -- reproduced with a hoisted
    // count. (None of the six handlers appends to its own input queue; the nearest handler
    // pushes onto the TriCacheQueryBuffer, which is drained after the merge below.)
    // =========================================================================================
    void SceneManagerModule::ProcessFineQueriesDirectly(
        const SceneManagerIO::InputBuffer_Query*   lpSceneInputBuffer,
        CgsCollision::BaseCollisionGenerator*      lpCollisionGenerator,
        SceneManagerIO::TriCacheQueryBuffer*       lpTriCacheQueryBuffer,
        SpatialPartitionIO::OutputBuffer*          lpSpatialPartitionOutputBuffer,
        FineIntersectionTestIO::OutputBuffer*      lpFineTestOutputBuffer,
        SceneManagerIO::OutputBuffer*              lpSceneOutputBuffer)
    {
        CGS_ASSERT_AT(lpSceneInputBuffer != NULL,             "lpSceneInputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 579);              // :579
        CGS_ASSERT_AT(lpSpatialPartitionOutputBuffer != NULL, "lpSpatialPartitionOutputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 580);  // :580
        CGS_ASSERT_AT(lpFineTestOutputBuffer != NULL,         "lpFineTestOutputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 581);          // :581
        CGS_ASSERT_AT(lpSceneOutputBuffer != NULL,            "lpSceneOutputBuffer != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 582);             // :582

        // DWARF CgsSceneManagerBridgeFunctions.cpp:586 / :587 (function scope), and one reference local per pass
        // (lCommand :600 / :611 / :622, lRequest :633 / :644 / :655) bound to the queue's GetEvent.
        s32 liId;
        s32 liSize;

        lpTriCacheQueryBuffer->LockForWrite();

        // ---- LineFine -----------------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesLineFinePerfMon);
        liSize = lpSceneInputBuffer->GetFineLineTestQueue()->GetLength();
        siStat_NumLineTestFine += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventLineTestFine& lCommand = lpSceneInputBuffer->GetFineLineTestQueue()->GetEvent(liId);
            ProcessLineTestFine(lpCollisionGenerator, lpTriCacheQueryBuffer,
                                    lpSpatialPartitionOutputBuffer,
                                    &lCommand,
                                    lpSceneOutputBuffer, lpFineTestOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesLineFinePerfMon);

        // ---- LineNear -----------------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesLineNearPerfMon);
        liSize = lpSceneInputBuffer->GetFineLineTestNearestQueue()->GetLength();
        siStat_NumLineTestNearest += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventLineTestNearest& lCommand = lpSceneInputBuffer->GetFineLineTestNearestQueue()->GetEvent(liId);
            ProcessLineTestNearest(lpCollisionGenerator, lpTriCacheQueryBuffer,
                                       lpSpatialPartitionOutputBuffer,
                                       &lCommand,
                                       lpSceneOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesLineNearPerfMon);

        // ---- LineFastDS ---------------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesLineFastDSPerfMon);
        liSize = lpSceneInputBuffer->GetFineLineTestFastDoubleSidedQueue()->GetLength();
        siStat_NumLineTestFastDS += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventLineTestFastDoubleSided& lCommand = lpSceneInputBuffer->GetFineLineTestFastDoubleSidedQueue()->GetEvent(liId);
            ProcessLineTestFastDoubleSided(lpCollisionGenerator, lpTriCacheQueryBuffer,
                                               lpSpatialPartitionOutputBuffer,
                                               lCommand,
                                               lpSceneOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesLineFastDSPerfMon);

        // ---- SphereFast ---------------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesSphereFastPerfMon);
        liSize = lpSceneInputBuffer->GetFineSphereTestFastQueue()->GetLength();
        siStat_NumSphereTestFast += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventSphereTestFast& lRequest = lpSceneInputBuffer->GetFineSphereTestFastQueue()->GetEvent(liId);
            ProcessSphereTestFast(lpCollisionGenerator, lpTriCacheQueryBuffer,
                                      &lRequest,
                                      lpSpatialPartitionOutputBuffer, lpSceneOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesSphereFastPerfMon);

        // ---- VolNear (deepest) --------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesVolNearPerfMon);
        liSize = lpSceneInputBuffer->GetFineVolumeTestDeepestQueue()->GetLength();
        siStat_NumVolumeTestDeepest += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventVolumeTestDeepest& lRequest = lpSceneInputBuffer->GetFineVolumeTestDeepestQueue()->GetEvent(liId);
            ProcessVolumeTestDeepest(lpCollisionGenerator, lpTriCacheQueryBuffer,
                                         &lRequest,
                                         lpSpatialPartitionOutputBuffer, lpSceneOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesVolNearPerfMon);

        // ---- VolFine ------------------------------------------------------------------------
        StartPassMonitor(siProcessFineQueriesVolFinePerfMon);
        liSize = lpSceneInputBuffer->GetFineVolumeTestQueue()->GetLength();
        siStat_NumFineVolumeTest += liSize;
        for (liId = 0; liId < liSize; ++liId)
        {
            const SceneManagerIO::InEventVolumeTestFine& lRequest = lpSceneInputBuffer->GetFineVolumeTestQueue()->GetEvent(liId);
            ProcessFineVolumeTest(&lRequest,
                                      lpSpatialPartitionOutputBuffer, lpSceneOutputBuffer,
                                      lpFineTestOutputBuffer);
        }
        StopPassMonitor(siProcessFineQueriesVolFinePerfMon);

        // ---- merge the input buffer's own triangle-collision tests onto the pass buffer ------
        siStat_NumTriColLineTestsIn    += lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue()->GetLength();
        siStat_NumTriColLineTestNearIn += lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue()->GetLength();

        lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue()->Append(
            *lpSceneInputBuffer->GetTriangleCollisionLineTestQueue());                     // sub_828B9668
        lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue()->Append(
            *lpSceneInputBuffer->GetTriangleCollisionLineTestNearestQueue());              // sub_828B9758
        lpTriCacheQueryBuffer->GetTriangleCollisionSphereTestQueue()->Append(
            *lpSceneInputBuffer->GetTriangleCollisionSphereTestQueue());                   // @0x828B9848

        siStat_NumTriColLineTests    += lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue()->GetLength();
        siStat_NumTriColLineTestNear += lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue()->GetLength();

        // ---- the three triangle-collision passes ---------------------------------------------
        ProcessTriangleCollisionLineTests(lpCollisionGenerator,
                                          lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue(),
                                          lpSceneOutputBuffer);
        ProcessTriangleCollisionLineTestNearests(lpCollisionGenerator,
                                                 lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue(),
                                                 lpSceneOutputBuffer);
        ProcessTriangleCollisionSphereTests(lpCollisionGenerator,
                                            lpTriCacheQueryBuffer->GetTriangleCollisionSphereTestQueue(),
                                            lpSceneOutputBuffer);

        lpTriCacheQueryBuffer->UnlockForWrite();
    }

    // =========================================================================================
    // ProcessLineTestNearest @ 0x828D38C0  (CgsSceneManagerBridgeFunctions.cpp:1198..)
    //
    // r3 = this, r4 = lpCollisionGenerator, r5 = lpTriCacheQueryBuffer, r6 = lpSpatialPartitionOut,
    // r7 = lpQuery (InEventLineTestNearest, 64 bytes), r8 = lpSceneOutputBuffer.
    //
    // 1. WORLD-ONLY SHORT-CUT (0x828D38F4): if mx32EntityTypeFlags == 2 (exactly the world bit)
    //    build an InEventTriangleCollisionLineTestNearest {start, end, queryId} and AddEvent it on
    //    the TriCacheQueryBuffer's nearest queue (write-locked getter @0x828AFC48); return. The
    //    race car's above-ground rays take this arm every frame.
    // 2. Otherwise run the COARSE octree line query into the spatial-partition output's coarse
    //    result buffer: BeginResultsBatch; mpSpatialPartition->LineTest(flags, start, end, buf)
    //    (vtbl+24); read written / attempted / batch pointer; EndResultsBatch.
    // 3. Resolve the exclude entity: if mExcludeEntityId != KU_INVALID_ENTITY_ID look it up
    //    (EntityManager id->index, `short_5(this+2661568, id)` is the table probe); a missing
    //    entity streams "Entity not found (LineTestNearest): <id>" (:1198). Then the two
    //    consistency tripwires (:1201 query-id echo, :1203 attempted == written).
    // 4. If the coarse pass produced candidates -- and they are not ONLY the excluded entity --
    //    build the fine-module query {start, end, queryId, candidate indices, count,
    //    excludeIndex, volumeTypeFlags, excludeParts = (meExclusionMode == 1)} and run
    //    FineIntersectionTestModule::ComputeLineTestNearest (this+0x148C40); keep the result
    //    when it reports an intersection.
    // 5. If the world bit is NOT set (0x828D3B34..): publish the fine result if any (record type 2
    //    via the typed AddEvent, VolumeInstanceId/EntityId resolved through the EntityManager's
    //    index->id lookups), else the EMPTY result (zero position/normal, invalid ids, param 0.0,
    //    mbIntersection 0).
    // 6. If the world bit IS set: with no fine result, park the test on the TriCacheQueryBuffer
    //    exactly as in step 1. With a fine result, ALSO test the line against the static world
    //    synchronously (CollideLineAgainstPolySoupListNearest on &mTriangleCollisionManager --
    //    this+0x3A82C0 IS the TriangleCollisionManager, whose first member is the
    //    PolygonSoupListSpatialMap -- then Finish); if the world produced a result AND the fine
    //    hit's line parameter is greater than the world hit's (vcmpgtfp on the +0x50 lane, ALL
    //    lanes), publish the world hit through AddTriangleCollisionLineTestNearestResult with
    //    the invalid entity / volume-instance ids; otherwise publish the fine result (step 5).
    // =========================================================================================
    void SceneManagerModule::ProcessLineTestNearest(
        CgsCollision::BaseCollisionGenerator*          lpCollisionGenerator,
        SceneManagerIO::TriCacheQueryBuffer*           lpTriCacheQueryBuffer,
        SpatialPartitionIO::OutputBuffer*              lpSpatialPartitionOutputBuffer,
        const SceneManagerIO::InEventLineTestNearest*  lpQuery,
        SceneManagerIO::OutputBuffer*                  lpSceneOutputBuffer)
    {
        // The world bit of the entity-type flags (the `rlwinm r11, r11, 0,30,30` mask @0x828D3B38
        // and the `cmplwi r11, 2` equality @0x828D38F4).
        static const u32 KU_ENTITY_TYPE_FLAG_WORLD = 2u;

        // ---- 1. world-only: hand the test straight to the triangle-collision pass ------------
        if (lpQuery->mx32EntityTypeFlags == KU_ENTITY_TYPE_FLAG_WORLD)
        {
            SceneManagerIO::InEventTriangleCollisionLineTestNearest lTriangleTest;
            lTriangleTest.mLineStart = lpQuery->mLineStart;   // stvx128 +0x00
            lTriangleTest.mLineEnd   = lpQuery->mLineEnd;     // stvx128 +0x10
            lTriangleTest.mQueryId   = lpQuery->mQueryId;     // stw     +0x20
            lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue()->AddEvent(lTriangleTest);

            return;
        }

        // ---- 2. the coarse octree pass -------------------------------------------------------
        CoarseQueryResultBuffer<16384>* lpCoarseResults = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer();
        lpCoarseResults->BeginResultsBatch();
        mSpatialPartitionManager.LineTest(lpQuery->mx32EntityTypeFlags,
                                                                 lpQuery->mLineStart, lpQuery->mLineEnd,
                                                                 lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());
        const SceneQueryId lCoarseQueryId    = lpQuery->mQueryId;   // `lwz r24, 0x20(r31)` after the call
        const s32  liNumResultsWritten       = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumResultsAttempted     = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpau16ResultsBatch        = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        // ---- 3. the exclude entity ------------------------------------------------------------
        const bool lbExcludeParts = (lpQuery->meExclusionMode == SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        u16 lu16ExcludeEntityIndex = 0xFFFF;
        if (lpQuery->mExcludeEntityId != InvalidEntityId())
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lpQuery->mExcludeEntityId);
            // :1198 -- "Entity not found (LineTestNearest): <id>" (the console streams the id).
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != 0xFFFF,
                                 "Entity not found (LineTestNearest): " << CgsDev::E_PRINTMODE_HEX << lpQuery->mExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1198);
        }
        CGS_ASSERT_AT(lpQuery->mQueryId.mId == lCoarseQueryId.mId,
                   "lpInputQuery->mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1201);                        // :1201
        CGS_ASSERT_AT(liNumResultsAttempted == liNumResultsWritten,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1203);   // :1203

        // ---- 4. the fine module over the candidates -------------------------------------------
        FineIntersectionTestIO::OutEventLineTestNearestResult  lFineResult;
        const FineIntersectionTestIO::OutEventLineTestNearestResult* lpFineResult = 0;   // r22
        if (liNumResultsWritten != 0 &&
            !(liNumResultsWritten == 1 && lu16ExcludeEntityIndex == lpau16ResultsBatch[0]))
        {
            FineIntersectionTestIO::InEventLineTestNearest lFineQuery;
            lFineQuery.mLineStart              = lpQuery->mLineStart;                  // +0x00
            lFineQuery.mLineEnd                = lpQuery->mLineEnd;                    // +0x10
            lFineQuery.mQueryId                = lpQuery->mQueryId;                    // +0x20
            lFineQuery.mpau16EntityIndices     = lpau16ResultsBatch;                   // +0x24
            lFineQuery.mu16NumEntities         = static_cast<u16>(liNumResultsWritten);// +0x28
            lFineQuery.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;               // +0x2A
            lFineQuery.mxVolumeTypeFlags       = lpQuery->mxVolumeTypeFlags;           // +0x2C
            lFineQuery.mbExcludeParts          = lbExcludeParts;                       // +0x2D

            mFineIntersectionTestModule.ComputeLineTestNearest(&lFineQuery, &lFineResult);
            if (lFineResult.mbIntersection)
            {
                lpFineResult = &lFineResult;
            }
        }

        SceneManagerIO::OutSceneQueryResultsQueue<32768>* lpResultsQueue = lpSceneOutputBuffer->GetResultsQueue();

        // ---- 6. the world bit is set: the static world competes with the fine hit ------------
        if ((lpQuery->mx32EntityTypeFlags & KU_ENTITY_TYPE_FLAG_WORLD) != 0)
        {
            if (lpFineResult == 0)
            {
                SceneManagerIO::InEventTriangleCollisionLineTestNearest lTriangleTest;   // 0x828D3B54..
                lTriangleTest.mLineStart = lpQuery->mLineStart;
                lTriangleTest.mLineEnd   = lpQuery->mLineEnd;
                lTriangleTest.mQueryId   = lpQuery->mQueryId;
                lpTriCacheQueryBuffer->GetTriangleCollisionLineTestNearestQueue()->AddEvent(lTriangleTest);
                return;
            }

            CgsGeometric::Line lLine;                                     // the two lanes at sp+0xC0/0xD0
            lLine.mStart = LaneCopy(lpQuery->mLineStart);
            lLine.mEnd   = LaneCopy(lpQuery->mLineEnd);
            const u16 lu16ResultList = lpCollisionGenerator->CollideLineAgainstPolySoupListNearest(
                lLine, mTriangleCollisionManager.GetPolySoupListSpacialMap(), 0, 0);   // 0x828D3BB0
            lpCollisionGenerator->Finish();                                             // 0x828D3BBC

            CgsCollision::CollisionResultList lResultList = lpCollisionGenerator->GetResultList(lu16ResultList);
            if (lResultList.mu16NumResults != 0)                                        // lhz 0xC
            {
                const CgsCollision::CollisionResult* lpWorldResult = lResultList.GetResult(0);
                if (lpWorldResult != 0)
                {
                    // 0x828D3C00..0x828D3C3C: splat the fine hit's mfLineParam and vcmpgtfp it
                    // against the world result's +0x50 lane; the CR6 "all lanes true" bit decides.
                    // +0x50 is the line-parameter lane of the CollisionResult record (the same
                    // offset AddTriangleCollisionLineTestNearestResult reads as mfLineParam); the
                    // record has no field-level DWARF in the corpus, so this is the documented
                    // raw read the tree already uses for it.
                    const Vector4& lrWorldParamLane =
                        *reinterpret_cast<const Vector4*>(reinterpret_cast<const u8*>(lpWorldResult) + 0x50);
                    const f32 lfFineParam = lpFineResult->mfLineParam;
                    const bool lbWorldIsNearer = (lfFineParam > lrWorldParamLane.mV.x) &&
                                                 (lfFineParam > lrWorldParamLane.mV.y) &&
                                                 (lfFineParam > lrWorldParamLane.mV.z) &&
                                                 (lfFineParam > lrWorldParamLane.mV.w);
                    if (lbWorldIsNearer)
                    {
                        // 0x828D3C44..0x828D3C90: the world hit wins.
                        CgsCollision::CollisionResultList lWinningList = lpCollisionGenerator->GetResultList(lu16ResultList);
                        lpResultsQueue->AddTriangleCollisionLineTestNearestResult(
                            lpQuery->mQueryId, InvalidEntityId(), InvalidVolumeInstanceId(),
                            lWinningList.GetResult(0), true);
                        return;
                    }
                }
            }
            // fall through: the fine hit stands (LABEL_27 with lpFineResult != 0)
        }

        // ---- 5. publish: the fine hit, or the empty result ------------------------------------
        SceneManagerIO::OutEventLineTestNearestResult lResult;
        if (lpFineResult == 0)
        {
            // 0x828D3CA8..0x828D3D00: the EMPTY record.
            lResult.mPosition         = ZeroLane();                  // vspltisw v0, 0
            lResult.mNormal           = ZeroLane();
            lResult.mVolumeInstanceId = InvalidVolumeInstanceId();   // qword_82F33F70
            lResult.mQueryId          = lpQuery->mQueryId;
            lResult.mEntityId         = InvalidEntityId();           // dword_82F33F64
            lResult.mfLineParam       = KF_NO_HIT_LINE_PARAM;        // flt_82001CC0
            lResult.mu16MaterialTag   = 0;
            lResult.mu16GroupTag      = 0;
            lResult.mbIntersection    = false;
        }
        else
        {
            // 0x828D3D14..0x828D3DA0: the fine hit, its pool indices resolved back to ids.
            lResult.mVolumeInstanceId = mEntityManager.GetVolumeInstanceIdByIndex(
                                            static_cast<s32>(lpFineResult->muVolumeInstanceIndex));
            lResult.mEntityId         = mEntityManager.GetEntityIdByIndex(lpFineResult->mu16EntityIndex);
            lResult.mQueryId          = lpQuery->mQueryId;
            lResult.mPosition         = lpFineResult->mPosition;
            lResult.mNormal           = lpFineResult->mNormal;
            lResult.mfLineParam       = lpFineResult->mfLineParam;
            lResult.mu16MaterialTag   = lpFineResult->mu16MaterialTag;
            lResult.mu16GroupTag      = lpFineResult->mu16GroupTag;
            lResult.mbIntersection    = true;
        }
        lpResultsQueue->AddEvent<SceneManagerIO::OutEventLineTestNearestResult>(lResult, 2);
    }

    // =========================================================================================
    // ProcessTriangleCollisionLineTestNearests @ 0x828D4880  (the TriCollLTNs pass)
    //
    // r3 = this, r4 = lpCollisionGenerator, r5 = the merged nearest queue, r6 = lpSceneOutputBuffer.
    //
    //   StartMonitor(dword_82F33EF4)
    //   dword_8308488C = max(dword_8308488C, queue.length)                  (high-water mark)
    //   if (queue.length >= dword_82F33E44 /*100*/)  -> the JOB arm (0x828D48F0..0x828D4A70):
    //       stream = the generator's line-vs-poly-soup stream (sub_82810FE8 == the
    //       CgsCollisionGenerator.cpp:695/:715 "Failed to allocate stream producer/buffers"
    //       creator); one 112-byte command per test through DataStreamCommandPoster;
    //       RunCollideLineAgainstPolySoupList(gen, &mTriangleCollisionManager, stream, 1, 1, 0)
    //       fans the batches out to PolygonSoupTesterEntry jobs; then one
    //       AddTriangleCollisionLineTestNearestResult per test from the result iterator.
    //   else                                          -> the DIRECT arm (0x828D4A80..0x828D4B30):
    //       for each test: line = {event.mLineStart, event.mLineEnd};
    //           idx = CollideLineAgainstPolySoupListNearest(gen, &line, &mTriangleCollisionManager, 0, 0);
    //           Finish();
    //           list = GetResultList(idx)  (the :303 "luIndex < mu16NumUsedResultLists" tripwire,
    //                                       then the four-word copy)
    //           if (list.mu16NumResults != 0)   (`HIWORD(v21)` == the +0xC halfword)
    //               result = GetResultList(idx).GetResult(0)  (the :143 "lu16Index < mu16NumResults" tripwire)
    //               AddTriangleCollisionLineTestNearestResult(queue, event.mQueryId, 0, 0, result, true)
    //           else
    //               AddTriangleCollisionLineTestNearestResult(queue, event.mQueryId, 0, 0, NULL, false)
    //   StopMonitor(dword_82F33EF4)
    //
    // ⚠️ On the MISS path the console passes entity id 0 and volume-instance id 0 -- NOT the
    // invalid sentinels ProcessLineTestNearest uses (`li r5,0 ; li r6,0` at 0x828D4A38 /
    // 0x828D4B10). Reproduced literally: the consumer keys on mbIntersection, not on the ids.
    //
    // The JOB arm is reached only with >= 100 world line tests in ONE query pass; this build's
    // producers post one per live race car.
    // =========================================================================================
    void SceneManagerModule::ProcessTriangleCollisionLineTestNearests(
        CgsCollision::BaseCollisionGenerator*                                  lpCollisionGenerator,
        const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionLineTestNearest>* lpQueue,
        SceneManagerIO::OutputBuffer*                                          lpSceneOutputBuffer)
    {
        StartPassMonitor(siProcessTriCollisionLineTestNearestsPerfMon);

        if (lpQueue->GetLength() > siStat_MaxTriColLineTestNear)
        {
            siStat_MaxTriColLineTestNear = lpQueue->GetLength();
        }

        if (lpQueue->GetLength() >= KI_MIN_TRI_COL_LINE_TEST_NEARESTS_FOR_JOB)
        {
            // The streamed arm: one 32-byte line command per test, the poly-soup tester jobs
            // over the whole stream (one result per line, nearest, single-sided), then one
            // published result per test in queue order. The queue length is re-read on every
            // iteration of both loops.
            CgsMemory::SimpleDataStreamProducer* lpStream =
                lpCollisionGenerator->CreateCollideLineAgainstPolySoupStream(lpQueue->GetLength(),
                                                                             KI_STREAMED_NEAREST_RESULTS_PER_LINE);
            for (s32 li = 0; li < lpQueue->GetLength(); ++li)
            {
                const SceneManagerIO::InEventTriangleCollisionLineTestNearest& lrTest = lpQueue->GetEvent(li);

                CgsGeometric::Line lLine;
                lLine.mStart = LaneCopy(lrTest.mLineStart);
                lLine.mEnd   = LaneCopy(lrTest.mLineEnd);

                void* lpCommand = 0;
                lpStream->AllocateCommand(&lpCommand);
                *static_cast<CgsGeometric::Line*>(lpCommand) = lLine;     // 4 x ld/std
            }

            lpStream->Begin();
            lpCollisionGenerator->RunCollideLineAgainstPolySoupStream(mTriangleCollisionManager.GetPolySoupListSpacialMap(),
                                                                      lpStream, KI_STREAMED_NEAREST_RESULTS_PER_LINE,
                                                                      true, false);
            lpStream->End();

            CgsMemory::SimpleDataStreamResultIterator lResultIterator = lpStream->GetResultIterator();
            for (s32 li = 0; li < lpQueue->GetLength(); ++li)
            {
                const SceneManagerIO::InEventTriangleCollisionLineTestNearest& lrTest = lpQueue->GetEvent(li);

                // A line's result block: its hit count, then (from +0x10) the hit record.
                const LineStreamResultBlock* lpBlock =
                    static_cast<const LineStreamResultBlock*>(lResultIterator.GetCurrent());
                const bool lbHit = (lpBlock->muNumResults != 0);
                const CgsCollision::CollisionResult* lpHit =
                    lbHit ? reinterpret_cast<const CgsCollision::CollisionResult*>(&lpBlock->maFirstResult) : 0;

                lpSceneOutputBuffer->GetResultsQueue()->AddTriangleCollisionLineTestNearestResult(
                    lrTest.mQueryId, EntityId(0u), ZeroVolumeInstanceId(), lpHit, lbHit);

                lResultIterator.GetNext();
            }
        }
        else
        {
            const s32 liCount = lpQueue->GetLength();
            for (s32 li = 0; li < liCount; ++li)
            {
                const SceneManagerIO::InEventTriangleCollisionLineTestNearest& lrTest = lpQueue->GetEvent(li);

                CgsGeometric::Line lLine;                                  // lvx/stvx at sp+0x90/0xA0
                lLine.mStart = LaneCopy(lrTest.mLineStart);
                lLine.mEnd   = LaneCopy(lrTest.mLineEnd);
                const u16 lu16ResultList = lpCollisionGenerator->CollideLineAgainstPolySoupListNearest(
                    lLine, mTriangleCollisionManager.GetPolySoupListSpacialMap(), 0, 0);
                lpCollisionGenerator->Finish();

                CgsCollision::CollisionResultList lResultList = lpCollisionGenerator->GetResultList(lu16ResultList);
                SceneManagerIO::OutSceneQueryResultsQueue<32768>* lpResultsQueue = lpSceneOutputBuffer->GetResultsQueue();
                if (lResultList.mu16NumResults != 0)
                {
                    CgsCollision::CollisionResultList lHitList = lpCollisionGenerator->GetResultList(lu16ResultList);
                    const CgsCollision::CollisionResult* lpHit = lHitList.GetResult(0);
                    lpResultsQueue->AddTriangleCollisionLineTestNearestResult(
                        lrTest.mQueryId, EntityId(0u), ZeroVolumeInstanceId(), lpHit, true);
                }
                else
                {
                    lpResultsQueue->AddTriangleCollisionLineTestNearestResult(
                        lrTest.mQueryId, EntityId(0u), ZeroVolumeInstanceId(), 0, false);
                }
            }
        }

        StopPassMonitor(siProcessTriCollisionLineTestNearestsPerfMon);
    }

    // =========================================================================================
    // THE TWO COARSE HANDLERS WITH A PRODUCER ON THIS BUILD.
    //
    // Both follow the same four acts, which is the coarse pass's whole contract:
    //   BeginResultsBatch on the spatial-partition output buffer's coarse result buffer;
    //   run the broad phase, which pushes one u16 ENTITY INDEX per hit into that batch;
    //   read the batch back (written count, attempted count, run start) and EndResultsBatch;
    //   allocate one variable-size event on the scene output's results queue and copy the run
    //     out as public EntityIds -- three header words then one id per result.
    // The attempted count is carried separately because the result buffer caps what it stores:
    // a consumer that sees attempted > results knows its answer was truncated.
    //
    // Both also open with the same tripwire. Bit 1 of a query's entity-type flags is the WORLD
    // bit, and the broad phase does not hold the world: a coarse query that asks for it is a
    // producer bug, not an empty answer.
    // =========================================================================================

    // =========================================================================================
    // ProcessCoarseSphereTest
    //
    // One coarse sphere query. Its producer is the traffic module's player-centred "nearby
    // traffic" request, whose results feed the traffic AI on the following frame.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseSphereTest(
        SpatialPartitionIO::OutputBuffer*        lpSpatialPartitionOutputBuffer,
        const SceneManagerIO::InEventSphereTest& lrQuery,
        SceneManagerIO::OutputBuffer*            lpSceneOutputBuffer)
    {
        // DWARF CgsSceneManagerBridgeFunctions.cpp:898..:933 (the Frustum twin's layout, :850..:884): the query is the
        // reference `lCommand`, the tripwire at :898 (ARTIST li r5, 0x382), locals lOutEvent :911, lpResult :921,
        // lpEntityIds :923, liI :928, lID :932. No other local: with the exact Frustum / Volume twins' two extra locals
        // (the coarse result buffer pointer, the query id) this body measures 95.7, without them 92.9 (D20: DWARF lists neither).
        CGS_ASSERT_STREAM_AT((lrQuery.mx32EntityTypeFlags & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                             "World volume tests not currently supported\n", KAC_COARSE_BRIDGE_ARTIST_FILE, 898);

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();

        mSpatialPartitionManager.SphereTest(
            lrQuery.mx32EntityTypeFlags, lrQuery.mCentre, lrQuery.mfRadius,
            lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());

        // The PS3 line table puts the query id LAST here (:915, after the batch pointer :914); the line test's is first (:960).
        SpatialPartitionIO::OutEventCoarseTestResult lOutEvent;                                   // :911
        lOutEvent.miNumResultsStored = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        lOutEvent.miActualNumResults = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        lOutEvent.mpau16Results      = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lOutEvent.mQueryId           = lrQuery.mQueryId;

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        const SpatialPartitionIO::OutEventCoarseTestResult* lpResult = &lOutEvent;                // :921
        EntityId* lpEntityIds = lpSceneOutputBuffer->GetResultsQueue()->AllocateCoarseResult(     // :923
            lpResult->mQueryId, lpResult->miNumResultsStored, lpResult->miActualNumResults);
        for (s32 liI = 0; liI < lpResult->miNumResultsStored; ++liI)                              // :928
        {
            const EntityId lID = mEntityManager.GetEntityIdByIndex(lpResult->mpau16Results[liI]);
            CGS_ASSERT_AT(lID != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", KAC_COARSE_BRIDGE_ARTIST_FILE, 933);
            lpEntityIds[liI] = lID;
        }
    }

    // =========================================================================================
    // ProcessCoarseFrustumTestVp
    //
    // One coarse view-projection frustum query. Its producer is the per-race-car AI visibility
    // query -- a wide, shallow slab centred ahead of the car.
    //
    // The query's flag word carries an optional four-seat relationship with the OTHER queries in
    // the same pass: bit i CLAIMS seat i for this query (its result run is published into the
    // seat for later queries to reuse), and bit 4+i says this query is a SUBSET of seat i -- it
    // skips the tree entirely and re-tests only the entities that seat already holds. The first
    // matching bit wins; with no bits set the query is a plain tree walk that claims nothing.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseFrustumTestVp(
        SpatialPartitionIO::OutputBuffer* lpSpatialPartitionOutputBuffer,
        const CgsModule::Event*           lpEvent,
        s32*                              lpaPreviousNumResults,
        const u16**                       lpaPreviousResults,
        SceneManagerIO::OutputBuffer*     lpSceneOutputBuffer)
    {
        const SceneManagerIO::InEventFrustumTestVp& lrQuery =
            *static_cast<const SceneManagerIO::InEventFrustumTestVp*>(lpEvent);

        CGS_ASSERT((lrQuery.mx32EntityTypeFlags & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                   "World volume tests not currently supported");

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();

        // Which seat this query relates to, and how.
        s32  liClaimedSeat = -1;
        bool lbNarrowed    = false;
        if (lrQuery.mxQueryFlags != 0)
        {
            for (s32 liSeat = 0; liSeat < KI_COARSE_FRUSTUM_QUERY_SEATS; ++liSeat)
            {
                if (((1u << liSeat) & lrQuery.mxQueryFlags) != 0)
                {
                    liClaimedSeat = liSeat;
                    break;
                }
                if (((16u << liSeat) & lrQuery.mxQueryFlags) != 0)
                {
                    CGS_ASSERT_AT(lpaPreviousNumResults[liSeat] != -1,
                               "Bad subset index. No matching union test found", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 787);

                    // The narrowing form: re-test seat i's published result run against this
                    // query's frustum instead of walking the tree. The run still lives in the
                    // coarse result buffer -- BeginResultsBatch only moved the write cursor
                    // past it -- so the earlier pointer stays valid for the whole pass.
                    // Note the argument order: the frustum leads, the entity-type flags follow,
                    // and the run is (pointer, count) in that order.
                    mSpatialPartitionManager.GetSpatialPartition()->FrustumTestEntities(
                        lrQuery.mFrustum,
                        lrQuery.mx32EntityTypeFlags,
                        lpaPreviousResults[liSeat],
                        lpaPreviousNumResults[liSeat],
                        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());

                    lbNarrowed = true;
                    break;
                }
            }
        }

        if (!lbNarrowed)
        {
            mSpatialPartitionManager.GetSpatialPartition()->FrustumTestVp(
                lrQuery.mx32EntityTypeFlags,
                lrQuery.mFrustum,
                lrQuery.mViewProjection,
                lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());

            if (liClaimedSeat != -1)
            {
                lpaPreviousNumResults[liClaimedSeat] =
                    lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
                lpaPreviousResults[liClaimedSeat] =
                    lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
            }
        }

        const SceneQueryId lQueryId = lrQuery.mQueryId;

        const s32  liNumResults   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumAttempted = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpu16Results   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        EmitCoarseQueryResult(mEntityManager, lpSceneOutputBuffer, lQueryId, liNumResults,
                              liNumAttempted, lpu16Results);
    }

    // =========================================================================================
    // ProcessTriangleCollisionSphereTests -- the pass that was never implemented.
    // =========================================================================================
    void SceneManagerModule::ProcessTriangleCollisionSphereTests(CgsCollision::BaseCollisionGenerator*,
                                                                 const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionSphereTest>* lpQueue,
                                                                 SceneManagerIO::OutputBuffer*)
    {
        // NOT a trap: this IS the console's body. The triangle-collision sphere pass was never
        // implemented in the shipping build -- the handler reads its queue length and, if
        // anything was queued, logs the request and fires "not supported yet". An empty queue
        // is silent. Its two siblings in the same pass are real handlers; this one never was.
        if (lpQueue->GetLength() > 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Triangle collision sphere test requested\n";
            }
            CGS_FAIL_STREAM_AT("Triangle sphere tests not supported yet\n",
                               "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerBridgeFunctions.cpp", 2032);
        }
    }

    // =========================================================================================
    // ProcessCoarseLineTest @0x828C6D78. The handler has a complete ARTIST body even though
    // this build has no mounted producer for the generic coarse-line record.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseLineTest(
        SpatialPartitionIO::OutputBuffer*       lpSpatialPartitionOutputBuffer,
        const SceneManagerIO::InEventLineTest&  lrQuery,
        SceneManagerIO::OutputBuffer*           lpSceneOutputBuffer)
    {
        // DWARF CgsSceneManagerBridgeFunctions.cpp:947..:981 (the Frustum twin's layout): the query is the reference
        // `lCommand`, the tripwire at :947 (ARTIST li r5, 0x3b3), locals lOutEvent :959, lpResult :969, lpEntityIds :971,
        // liI :976, lID :980. No other local: with the two extra locals of the Frustum / Volume twins (the coarse result
        // buffer pointer, the query id) this body measures 97.2, without them 90.1 (D20: DWARF lists neither).
        CGS_ASSERT_STREAM_AT((lrQuery.mx32EntityTypeFlags & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                             "World volume tests not currently supported\n", KAC_COARSE_BRIDGE_ARTIST_FILE, 947);

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();

        mSpatialPartitionManager.LineTest(
            lrQuery.mx32EntityTypeFlags, lrQuery.mLineStart, lrQuery.mLineEnd,
            lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());

        SpatialPartitionIO::OutEventCoarseTestResult lOutEvent;                                   // :959
        lOutEvent.mQueryId           = lrQuery.mQueryId;                                          // :960
        lOutEvent.miNumResultsStored = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        lOutEvent.miActualNumResults = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        lOutEvent.mpau16Results      = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        const SpatialPartitionIO::OutEventCoarseTestResult* lpResult = &lOutEvent;                // :969
        EntityId* lpEntityIds = lpSceneOutputBuffer->GetResultsQueue()->AllocateCoarseResult(     // :971
            lpResult->mQueryId, lpResult->miNumResultsStored, lpResult->miActualNumResults);
        for (s32 liI = 0; liI < lpResult->miNumResultsStored; ++liI)                              // :976
        {
            const EntityId lID = mEntityManager.GetEntityIdByIndex(lpResult->mpau16Results[liI]);  // :980
            CGS_ASSERT_AT(lID != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", KAC_COARSE_BRIDGE_ARTIST_FILE, 981);
            lpEntityIds[liI] = lID;
        }
    }

    // =========================================================================================
    // ProcessCoarseVolumeTest @0x828C62C0.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseVolumeTest(
        const SceneManagerIO::InEventVolumeTest& lrQuery,
        SpatialPartitionIO::OutputBuffer*         lpSpatialPartitionOutputBuffer,
        SceneManagerIO::OutputBuffer*             lpSceneOutputBuffer)
    {
        CGS_ASSERT_STREAM_AT((static_cast<u32>(lrQuery.mx32EntityTypeFlags) & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                             "World volume tests not currently supported\n", KAC_COARSE_BRIDGE_ARTIST_FILE, 698);

        const rw::collision::Volume* lpVolume = lrQuery.mVolumeBuffer.GetVolume();
        CGS_ASSERT_AT(lpVolume != NULL, "lpVolume != NULL", KAC_COARSE_BRIDGE_ARTIST_FILE, 703);

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();

        CoarseQueryResultBuffer<16384>* lpCoarseResultBuffer =
            lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer();
        mSpatialPartitionManager.GetSpatialPartition()->VolumeTest(
            static_cast<u32>(lrQuery.mx32EntityTypeFlags), lpVolume, &lrQuery.mTransform,
            lpCoarseResultBuffer);

        const SceneQueryId lQueryId = lrQuery.mQueryId;
        const s32  liNumResults   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumAttempted = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpu16Results   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        SceneManagerIO::OutCoarseQueryResult lOutEvent;
        lOutEvent.mQueryId = lQueryId;
        lOutEvent.miNumResults = liNumResults;
        lOutEvent.miNumResultsAttempted = liNumAttempted;

        SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpQueue =
            lpSceneOutputBuffer->GetResultsQueue();
        SceneManagerIO::OutCoarseQueryResult* lpResult =
            static_cast<SceneManagerIO::OutCoarseQueryResult*>(
                lpQueue->AllocateEvent(
                    SceneManagerIO::OutCoarseQueryResult::KI_EVENT_TYPE,
                    sizeof(SceneManagerIO::OutCoarseQueryResult) + liNumResults * sizeof(EntityId)));

        *lpResult = lOutEvent;

        EntityId* lpEntityIds = lpResult->GetEntityIds();
        for (s32 liI = 0; liI < liNumResults; ++liI)
        {
            const EntityId lID = mEntityManager.GetEntityIdByIndex(lpu16Results[liI]);
            CGS_ASSERT_AT(lID != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", KAC_COARSE_BRIDGE_ARTIST_FILE, 738);
            lpEntityIds[liI] = lID;
        }
    }

    // =========================================================================================
    // ProcessCoarseFrustumTest @0x828C6918.
    // =========================================================================================
    void SceneManagerModule::ProcessCoarseFrustumTest(
        SpatialPartitionIO::OutputBuffer*          lpSpatialPartitionOutputBuffer,
        const SceneManagerIO::InEventFrustumTest&  lrQuery,
        SceneManagerIO::OutputBuffer*              lpSceneOutputBuffer)
    {
        CGS_ASSERT_STREAM_AT((lrQuery.mx32EntityTypeFlags & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                             "World volume tests not currently supported\n", KAC_COARSE_BRIDGE_ARTIST_FILE, 850);

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();

        CoarseQueryResultBuffer<16384>* lpCoarseResultBuffer =
            lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer();
        mSpatialPartitionManager.GetSpatialPartition()->FrustumTest(
            lrQuery.mx32EntityTypeFlags, lrQuery.mFrustum,
            lpCoarseResultBuffer);

        const SceneQueryId lQueryId = lrQuery.mQueryId;
        const s32  liNumResults   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumAttempted = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpu16Results   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();

        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        SceneManagerIO::OutCoarseQueryResult lOutEvent;
        lOutEvent.mQueryId = lQueryId;
        lOutEvent.miNumResults = liNumResults;
        lOutEvent.miNumResultsAttempted = liNumAttempted;

        SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpQueue =
            lpSceneOutputBuffer->GetResultsQueue();
        SceneManagerIO::OutCoarseQueryResult* lpResult =
            static_cast<SceneManagerIO::OutCoarseQueryResult*>(
                lpQueue->AllocateEvent(
                    SceneManagerIO::OutCoarseQueryResult::KI_EVENT_TYPE,
                    sizeof(SceneManagerIO::OutCoarseQueryResult) + liNumResults * sizeof(EntityId)));

        *lpResult = lOutEvent;

        EntityId* lpEntityIds = lpResult->GetEntityIds();
        for (s32 liI = 0; liI < liNumResults; ++liI)
        {
            const EntityId lID = mEntityManager.GetEntityIdByIndex(lpu16Results[liI]);
            CGS_ASSERT_AT(lID != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", KAC_COARSE_BRIDGE_ARTIST_FILE, 884);
            lpEntityIds[liI] = lID;
        }
    }
    // =========================================================================================
    // ProcessLineTestFine @ 0x828CDCD0  (CgsSceneManagerBridgeFunctions.cpp:1048..:1134)
    // The PS3 twin (DecFIGS 0xC99344) supplied the names and the assert texts.
    //
    // r3 = this, r4 = lpCollisionGenerator, r5 = lpTriCacheQueryBuffer, r6 = lpSpatialPartitionOut,
    // r7 = lpQuery (the DWARF passes `const InEventLineTestFine&`; the pointer is the same
    // register), r8 = lpSceneOutputBuffer, r9 = lpFineTestOutputBuffer.
    //
    // 1. WORLD-ONLY SHORT-CUT (0x828CDCF0..0x828CDD50): mx32EntityTypeFlags == 2 -> an
    //    InEventTriangleCollisionLineTest {start, end, queryId} on the TriCacheQueryBuffer's line
    //    queue (write-locked getter 0x828AFBA0, AddEvent 0x828B7C38); return. The place-on-track
    //    drop test (PlaceOnTrackManager::PostSceneUpdate, flags 2) takes this arm.
    // 2. the coarse octree pass (0x828CDD54..0x828CDDD0): BeginResultsBatch ; the partition's
    //    LineTest (vtbl+0x18 on this+0x280) with flags / start / end ; `lwz r24, 0x20` (the query
    //    id again) ; written / attempted / batch pointer ; EndResultsBatch.
    // 3. the exclude entity (0x828CDDD4..0x828CDED0): lbExcludeParts = (meExclusionMode == 1)
    //    (`addi -1 ; cntlzw ; rlwinm 27,31,31`) ; index 0xFFFF unless mExcludeEntityId !=
    //    K_INVALID_ENTITY_ID (dword_82F33F64), then the id->index probe (0x828CBC58 on this+0x289CC0)
    //    and "Entity not found (LineTestFine): " << id (:1048, li r5 0x418) on a miss ; the two
    //    consistency tripwires :1052 (0x41C) and :1054 (0x41E).
    // 4. candidates that are not ONLY the excluded entity (0x828CDED4..0x828CDF54): the fine module's
    //    record {start, end, queryId, candidate indices, (u16)count, exclude index, volume flags
    //    (lbz +0x30), excludeParts} ; ComputeLineTestFine(this+0x148C40, &rec, &out,
    //    GetLineTestIntersectionArray() (0x828B09E0)) ; keep out.miNumResults / out.mpaResults.
    // 5. the WORLD bit (flags & 2, 0x828CDF58..0x828CE024): with no entity result, park the test on
    //    the TriCacheQueryBuffer exactly as in 1 and return ; otherwise run the line against the
    //    static world NOW -- CollideLineAgainstPolySoupList(gen, &line, this+0x3A82C0, 0x20, 0, 0),
    //    Finish, n = GetResultList(idx).mu16NumResults (`lhz 0xC`), and when n > 0 the records =
    //    GetResultList(idx).GetResult(0) (0x828A9EF8).
    // 6. publish (0x828CE028..0x828CE31C): no hit at all -> AddLineTestFineResult(id, 0)
    //    (0x828C4A08) ; otherwise ONE type-1 event of world + entity records (the same four
    //    instructions inlined): the WORLD hits first (112-byte source stride: +0x40 position, +0x30
    //    normal, +0x50 t, the +0x60 tag's halves; ids K_INVALID_VOLUME_INSTANCE_ID (qword_82F33F70)
    //    and K_INVALID_ENTITY_ID; the console unrolls this by four), then the ENTITY hits (the whole
    //    64-byte record copied, 8 x ld/std, then mEntityId REPLACED by the public id of the pool
    //    index the fine module left in its low half -- `clrlwi 16` -- ObjectPool bound :301 and
    //    "lID != K_INVALID_ENTITY_ID" :1134 (0x46E)).
    //
    // Below this body, each in its own TU: the partition's LineTest
    // (LooseOctree::LineTestOptimized), FineIntersectionTestModule::ComputeLineTestFine, and the two
    // Geometric kernels under CollideLineAgainstPolySoupList. Arm 1 reaches none of them here.
    // =========================================================================================
    void SceneManagerModule::ProcessLineTestFine(
        CgsCollision::BaseCollisionGenerator*      lpCollisionGenerator,
        SceneManagerIO::TriCacheQueryBuffer*       lpTriCacheQueryBuffer,
        SpatialPartitionIO::OutputBuffer*          lpSpatialPartitionOutputBuffer,
        const SceneManagerIO::InEventLineTestFine* lpQuery,
        SceneManagerIO::OutputBuffer*              lpSceneOutputBuffer,
        FineIntersectionTestIO::OutputBuffer*      lpFineTestOutputBuffer)
    {
        // ---- 1. world-only: hand the test straight to the triangle-collision pass ------------
        if (lpQuery->mx32EntityTypeFlags == KU_FINE_LINE_TEST_WORLD_TYPE_FLAG)
        {
            SceneManagerIO::InEventTriangleCollisionLineTest lTriangleTest;
            lTriangleTest.mLineStart = lpQuery->mLineStart;   // stvx128 +0x00
            lTriangleTest.mLineEnd   = lpQuery->mLineEnd;     // stvx128 +0x10
            lTriangleTest.mQueryId   = lpQuery->mQueryId;     // stw     +0x20
            lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue()->AddEvent(lTriangleTest);
            return;
        }

        // ---- 2. the coarse octree pass -------------------------------------------------------
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();
        mSpatialPartitionManager.LineTest(lpQuery->mx32EntityTypeFlags,
                                                                 lpQuery->mLineStart, lpQuery->mLineEnd,
                                                                 lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());
        const SceneQueryId lCoarseQueryId    = lpQuery->mQueryId;   // `lwz r24, 0x20(r31)` after the call
        const s32  liNumResultsWritten       = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumResultsAttempted     = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpau16ResultsBatch        = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        // ---- 3. the exclude entity ------------------------------------------------------------
        const bool lbExcludeParts = (lpQuery->meExclusionMode == SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        u16 lu16ExcludeEntityIndex = 0xFFFF;
        if (lpQuery->mExcludeEntityId != InvalidEntityId())
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lpQuery->mExcludeEntityId);
            // :1048 -- "Entity not found (LineTestFine): <id>" (the console streams the id in hex).
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != 0xFFFF,
                                 "Entity not found (LineTestFine): " << CgsDev::E_PRINTMODE_HEX << lpQuery->mExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1048);
        }
        CGS_ASSERT_AT(lpQuery->mQueryId.mId == lCoarseQueryId.mId,
                   "lpInputQuery->mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1052);                        // :1052
        CGS_ASSERT_AT(liNumResultsAttempted == liNumResultsWritten,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1054);   // :1054

        // ---- 4. the fine module over the candidates -------------------------------------------
        s32                         liNumEntityResults = 0;   // r14
        const LineTestIntersection* lpaEntityResults   = 0;   // sp+0x58
        if (liNumResultsWritten != 0 &&
            !(liNumResultsWritten == 1 && lu16ExcludeEntityIndex == lpau16ResultsBatch[0]))
        {
            FineIntersectionTestIO::InEventLineTestFine lFineQuery;
            lFineQuery.mLineStart              = lpQuery->mLineStart;                   // +0x00
            lFineQuery.mLineEnd                = lpQuery->mLineEnd;                     // +0x10
            lFineQuery.mQueryId                = lpQuery->mQueryId;                     // +0x20
            lFineQuery.mpau16EntityIndices     = lpau16ResultsBatch;                    // +0x24
            lFineQuery.mu16NumEntities         = static_cast<u16>(liNumResultsWritten); // +0x28
            lFineQuery.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;                // +0x2A
            lFineQuery.mxVolumeTypeFlags       = lpQuery->mxVolumeTypeFlags;            // +0x2C (lbz +0x30)
            lFineQuery.mbExcludeParts          = lbExcludeParts;                        // +0x2D

            FineIntersectionTestIO::OutEventLineTestFineResult lFineResult;
            mFineIntersectionTestModule.ComputeLineTestFine(&lFineQuery, &lFineResult,
                                                            lpFineTestOutputBuffer->GetLineTestIntersectionArray());
            liNumEntityResults = lFineResult.miNumResults;   // lwz 0x64(r1)
            lpaEntityResults   = lFineResult.mpaResults;     // lwz 0x68(r1)
        }

        // ---- 5. the world bit: the static world answers too ------------------------------------
        s32                                            liNumWorldResults = 0;   // r17
        const CgsGeometric::PolySoupLineNearestResult* lpaWorldResults   = 0;   // sp+0x50
        if ((lpQuery->mx32EntityTypeFlags & KU_FINE_LINE_TEST_WORLD_TYPE_FLAG) != 0)
        {
            if (liNumEntityResults == 0)
            {
                SceneManagerIO::InEventTriangleCollisionLineTest lTriangleTest;   // 0x828CDF78..
                lTriangleTest.mLineStart = lpQuery->mLineStart;
                lTriangleTest.mLineEnd   = lpQuery->mLineEnd;
                lTriangleTest.mQueryId   = lpQuery->mQueryId;
                lpTriCacheQueryBuffer->GetTriangleCollisionLineTestQueue()->AddEvent(lTriangleTest);
                return;
            }

            CgsGeometric::Line lLine;                                     // sp+0x70 / sp+0x80
            lLine.mStart = LaneCopy(lpQuery->mLineStart);
            lLine.mEnd   = LaneCopy(lpQuery->mLineEnd);
            const u16 lu16ResultList = lpCollisionGenerator->CollideLineAgainstPolySoupList(
                lLine, mTriangleCollisionManager.GetPolySoupListSpacialMap(),
                KU16_MAX_WORLD_LINE_TEST_RESULTS, 0, 0);                  // 0x828CDFD8
            lpCollisionGenerator->Finish();                               // 0x828CDFE4

            liNumWorldResults = lpCollisionGenerator->GetResultList(lu16ResultList).mu16NumResults;   // lhz 0xC
            if (liNumWorldResults > 0)
            {
                // The list holds the kernel's 112-byte LineTestResult records (DWARF typedef of
                // IntersectLinePolygonSoupResult); GetResult(0) is the array base.
                CgsCollision::CollisionResultList lWorldList = lpCollisionGenerator->GetResultList(lu16ResultList);
                lpaWorldResults = reinterpret_cast<const CgsGeometric::PolySoupLineNearestResult*>(lWorldList.GetResult(0));
            }
        }

        // ---- 6. publish ----------------------------------------------------------------------
        SceneManagerIO::OutSceneQueryResultsQueue<32768>* lpResultsQueue = lpSceneOutputBuffer->GetResultsQueue();
        if (liNumWorldResults == 0 && liNumEntityResults == 0)
        {
            lpResultsQueue->AddLineTestFineResult(lpQuery->mQueryId, 0);   // 0x828CE048
            return;
        }

        LineTestIntersection* lpaIntersections =
            lpResultsQueue->AddLineTestFineResult(lpQuery->mQueryId, liNumWorldResults + liNumEntityResults);

        for (s32 liWorld = 0; liWorld < liNumWorldResults; ++liWorld)
        {
            const CgsGeometric::PolySoupLineNearestResult& lrSource = lpaWorldResults[liWorld];
            LineTestIntersection&                          lrRecord = lpaIntersections[liWorld];

            lrRecord.mPosition         = lrSource.mPosition;                           // src+0x40 -> +0x00
            lrRecord.mNormal           = lrSource.mNormal;                             // src+0x30 -> +0x10
            lrRecord.mVolumeInstanceId = InvalidVolumeInstanceId();                    // qword_82F33F70 -> +0x20
            lrRecord.mEntityId         = InvalidEntityId();                            // dword_82F33F64 -> +0x28
            lrRecord.mfLineParam       = lrSource.mLineParam.mV.x;                        // src+0x50 -> +0x2C
            lrRecord.mu16MaterialTag   = static_cast<u16>(lrSource.mau32Tag[0] >> 16); // lhz src+0x60 -> +0x30
            lrRecord.mu16GroupTag      = static_cast<u16>(lrSource.mau32Tag[0]);       // lwz src+0x60 -> sth +0x32
        }

        for (s32 liEntity = 0; liEntity < liNumEntityResults; ++liEntity)
        {
            const LineTestIntersection& lrSource = lpaEntityResults[liEntity];

            // `lwz r11, 0x28(r29) ; clrlwi r31, r11, 16` -- the fine module leaves the POOL INDEX
            // in the id word's low half; it is resolved back to the public id on the way out.
            const u16      lu16EntityIndex = static_cast<u16>(static_cast<u32>(lrSource.mEntityId));
            const EntityId lId             = mEntityManager.GetEntityIdByIndex(lu16EntityIndex);
            CGS_ASSERT_AT(lId != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1134);   // :1134

            LineTestIntersection& lrRecord = lpaIntersections[liNumWorldResults + liEntity];
            lrRecord           = lrSource;   // 8 x ld/std -- the whole 64-byte record
            lrRecord.mEntityId = lId;        // stw r31, 0x28(r28)
        }
    }
    // =========================================================================================
    // ProcessLineTestFastDoubleSided @ 0x828D3DB0  (its asserts bake source lines)
    //
    // A yes/no line test against both faces of the static world and the entities. The answer is
    // posted through the results queue's header-inline AddLineTestFastDoubleSidedResult (DWARF
    // CgsSceneManagerModuleIO.h:90): ARTIST inlines it at four sites that share one AddEvent tail.
    //   1. the WORLD bit (:1327): the line runs against the poly-soup map double-sided and Finish.
    //      Any result answers TRUE at once; a miss on a world-ONLY query (flags == 2) answers FALSE;
    //      a miss on a mixed query falls through to the entities.
    //   2. the coarse octree LineTest into a stack record (DWARF lOutEvent :1364, read back through
    //      lpCoarseResult :1374), then the exclude entity ("Entity not found
    //      (LineTestFastDoubleSided): <id>", :1383) and the two consistency tripwires (:1386 / :1388).
    //   3. no candidate, or exactly the excluded one: FALSE. Otherwise the fine module's NEAREST line
    //      test over the candidates (DWARF lFineResult :1391, lFineTest :1395); its hit byte is the answer.
    // The query is the reference `lCommand` the dispatcher binds (ProcessFineQueriesDirectly :600 ..),
    // read through the local pointer lpInputQuery (:1324).
    // =========================================================================================
    void SceneManagerModule::ProcessLineTestFastDoubleSided(CgsCollision::BaseCollisionGenerator*                  lpCollisionGenerator,
                                                            SceneManagerIO::TriCacheQueryBuffer*                   /*lpTriCacheQueryBuffer*/,
                                                            SpatialPartitionIO::OutputBuffer*                      lpSpatialPartitionOutputBuffer,
                                                            const SceneManagerIO::InEventLineTestFastDoubleSided&  lCommand,
                                                            SceneManagerIO::OutputBuffer*                          lpSceneOutputBuffer)
    {
        // The world bit of the entity-type flags (bit 1).
        static const u32 KU_ENTITY_TYPE_FLAG_WORLD = 2u;

        const SceneManagerIO::InEventLineTestFastDoubleSided* lpInputQuery = &lCommand;   // :1324

        // ---- 1. the world bit: the static world answers first -------------------------------------
        // DWARF lists luResultIndex :1331 and lLine :1332 in a block of their own; ARTIST's frame (0x170) keeps lLine
        // apart from lFineTest's slot (ARTIST 0x828D3E08 / 0x828D4010), which a block-local lLine does not (0x150: the
        // two share one slot), so the pair is declared at function scope here.
        u16                luResultIndex;                                       // :1331
        CgsGeometric::Line lLine;                                               // :1332
        if ((lpInputQuery->mx32EntityTypeFlags & KU_ENTITY_TYPE_FLAG_WORLD) != 0)
        {
            lLine.mStart = LaneCopy(lpInputQuery->mLineStart);
            lLine.mEnd   = LaneCopy(lpInputQuery->mLineEnd);
            luResultIndex = lpCollisionGenerator->TestLineAgainstPolySoupListDoubleSided(
                lLine, mTriangleCollisionManager.GetPolySoupListSpacialMap(), 0, 0);   // :1334
            lpCollisionGenerator->Finish();                                     // :1335

            if (lpCollisionGenerator->GetResultList(luResultIndex).mu16NumResults != 0)   // :1338
            {
                lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, true);
                return;
            }
            if (lpInputQuery->mx32EntityTypeFlags == KU_ENTITY_TYPE_FLAG_WORLD)   // :1345
            {
                lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, false);
                return;
            }
        }

        // ---- 2. the coarse octree pass ------------------------------------------------------------
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();      // :1354
        mSpatialPartitionManager.LineTest(lpInputQuery->mx32EntityTypeFlags,
                                          lpInputQuery->mLineStart, lpInputQuery->mLineEnd,
                                          lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());   // :1361

        SpatialPartitionIO::OutEventCoarseTestResult lOutEvent;                            // :1364
        lOutEvent.mQueryId           = lpInputQuery->mQueryId;                             // :1365
        lOutEvent.miNumResultsStored = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();     // :1367
        lOutEvent.miActualNumResults = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();   // :1368
        lOutEvent.mpau16Results      = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();          // :1369
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();        // :1372
        const SpatialPartitionIO::OutEventCoarseTestResult* lpCoarseResult = &lOutEvent;   // :1374

        // ---- the exclude entity ---------------------------------------------------------------------
        const bool lbExcludeParts = (lpInputQuery->meExclusionMode == SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);   // :1376
        EntityId   lExcludeEntityId = lpInputQuery->mExcludeEntityId;                      // :1377
        u16        lu16ExcludeEntityIndex = 0xFFFF;                                        // :1378
        if (lExcludeEntityId != K_INVALID_ENTITY_ID)                                       // :1380 (ARTIST reads the global dword_82F33F64)
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lExcludeEntityId);
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != 0xFFFF,
                                 "Entity not found (LineTestFastDoubleSided): " << CgsDev::E_PRINTMODE_HEX << lExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1383);       // :1383
        }
        CGS_ASSERT_AT(lpInputQuery->mQueryId.mId == lpCoarseResult->mQueryId.mId,
                   "lpInputQuery->mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1386);
        CGS_ASSERT_AT(lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1388);

        // ---- 3. the fine module's nearest test over the candidates --------------------------------
        FineIntersectionTestIO::OutEventLineTestNearestResult lFineResult;                 // :1391
        if (lpCoarseResult->miNumResultsStored == 0)
        {
            lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, false);
        }
        else if (lpCoarseResult->miNumResultsStored == 1 && lu16ExcludeEntityIndex == lpCoarseResult->mpau16Results[0])
        {
            lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, false);
        }
        else
        {
            // The statement order is the PS3 line table's (:1396 .. :1403).
            FineIntersectionTestIO::InEventLineTestNearest lFineTest;                      // :1395
            lFineTest.mQueryId                = lpInputQuery->mQueryId;                     // :1396 +0x20
            lFineTest.mxVolumeTypeFlags       = lpInputQuery->mxVolumeTypeFlags;            // :1397 +0x2C
            lFineTest.mpau16EntityIndices     = lpCoarseResult->mpau16Results;              // :1398 +0x24
            lFineTest.mu16NumEntities         = static_cast<u16>(lpCoarseResult->miNumResultsStored);   // :1399 +0x28
            lFineTest.mLineStart              = lpInputQuery->mLineStart;                   // :1400 +0x00
            lFineTest.mLineEnd                = lpInputQuery->mLineEnd;                     // :1401 +0x10
            lFineTest.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;                     // :1402 +0x2A
            lFineTest.mbExcludeParts          = lbExcludeParts;                             // :1403 +0x2D

            mFineIntersectionTestModule.ComputeLineTestNearest(&lFineTest, &lFineResult);
            if (lFineResult.mbIntersection)
            {
                lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, true);
            }
            else
            {
                lpSceneOutputBuffer->GetResultsQueue()->AddLineTestFastDoubleSidedResult(lpInputQuery->mQueryId, false);
            }
        }
    }
    // ProcessSphereTestFast is bodied in CgsSceneManagerModule_wBT_01.cpp (it needs the vendor
    // rw::collision::SphereVolume, which cannot share this TU's volume header).
    // =========================================================================================
    // ProcessVolumeTestDeepest @ 0x828D4460 -- RECONSTRUCTED 2026-09-25 (crash parity FX-FOLLOWUPS, item 2); it was a
    // CGS_ASSERT(false) trap. The deepest-penetration volume query -- the director camera's "am I inside geometry"
    // sphere (flags 30). Caller: ProcessFineQueriesDirectly @0x828D4F80, the VolNear pass. Asserts are
    // CgsSceneManagerBridgeFunctions.cpp (0x820F41B8).
    //   r3 = this (r20), r4 = lpCollisionGenerator (r27), r5 = the TriCacheQueryBuffer (NOT read), r6 = the event
    //   (r31), r7 = lpSpatialPartitionOutputBuffer (r30), r8 = lpSceneOutputBuffer (r18).
    // The event is read BY NAME (REVIEW-K, 2026-09-25; the DWARF members of CgsSceneManagerIO_FineQuery.h:101-109, beside
    // the opaque payload in CgsSceneManagerIO_EventVolumeTestDeepest.h, pinned there to its producer's stores
    // @0x822170B0): mTransform +0x00 (4 rows), mQueryId +0x40, mx32EntityTypeFlags +0x44, mExcludeEntityId +0x48,
    // meExclusionMode +0x4C, mVolumeBuffer +0x50 (the 128-byte rw collision volume image), mxVolumeTypeFlags +0xD0.
    //
    // 1. THE WORLD, when the flags carry the world bit (0x828D4480 `lwz 0x44 ; rlwinm 0,30,30`):
    //    0x828D44A8  the volume must be a sphere (`lwz 0x90(ev) ; lwz 0(r11) ; cmpwi 1` -- its descriptor's typeID),
    //                else the stream assert "Currently only support sphere tests against world\n" (0x820F6DB8, :1557);
    //                the test runs either way
    //    0x828D4514  sphere = {the event transform's translation + the volume's relative translation (vaddfp; xyz),
    //                the volume's radius (+0x50; vspltw + vrlimi128 mask 1 into w)}
    //    0x828D4560  TestSphereAgainstPolySoupList(&sphere, this+0x3A82C0 -- the TriangleCollisionManager's map, 0, 0),
    //                Finish, GetResultList: a non-zero count (lhz +0xC) posts {query id, 0.0f (flt_82001CC0), 1} as
    //                AddEvent type 5 and RETURNS; a miss falls through to the entities
    // 2. THE ENTITIES:
    //    0x828D45C4  "lpVolume != NULL" (0x820F5A70, :1594) on event+0x50
    //    0x828D45F4  BeginResultsBatch; this+0x280 (the spatial partition) slot 8 VolumeTest(flags, the volume, the
    //                transform, the coarse buffer); the query id re-read (r21); GetNumResultsWritten; the inlined
    //                GetNumResultsAttempted (its :348 batch assert); GetResultsBatch; EndResultsBatch
    //    0x828D46A4  exclude index 0xFFFF; an exclude id != dword_82F33F64 is looked up in the entity table
    //                (this+0x289CC0); not found -> "Entity not found (VolumeTestDeepest): " (0x820F6D90, :1626; the
    //                console streams the id after it); exclude parts = (mode == 1) (`cntlzw(mode - 1)`, bit 5)
    //    0x828D4740  "lpInputQuery->mQueryId == lpCoarseResult->mQueryId" (:1629), "lpCoarseResult->miActualNumResults
    //                == lpCoarseResult->miNumResultsStored" (:1632)
    //    0x828D478C  no candidate, or exactly one and it is the excluded entity -> {query id, 0.0f, 0}
    //    0x828D47AC  else the fine query on the stack (the transform, the 0x80-byte volume copy (memcpy), the id, the
    //                candidates, their count, the exclude index, the volume-type flags, exclude parts) ->
    //                ComputeVolumeTestDeepest (this+0x148C40) -> {its id, its depth, its hit}
    //    both        AddEvent<OutEventVolumeTestDeepestResult>(record, 5) on the scene output's results queue
    // =========================================================================================
    void SceneManagerModule::ProcessVolumeTestDeepest(CgsCollision::BaseCollisionGenerator*           lpCollisionGenerator,
                                                      SceneManagerIO::TriCacheQueryBuffer*            /*lpTriCacheQueryBuffer*/,
                                                      const SceneManagerIO::InEventVolumeTestDeepest* lpQuery,
                                                      SpatialPartitionIO::OutputBuffer*               lpSpatialPartitionOutputBuffer,
                                                      SceneManagerIO::OutputBuffer*                   lpSceneOutputBuffer)
    {
        // The volume image the fine query copies: `li r5, 0x80 ; bl memcpy` @0x828D47B0, the event's whole mVolumeBuffer.
        static const u32 KU_EVENT_VOLUME_SIZE       = 0x80;
        // The world bit of the entity-type flags (`rlwinm r11, r11, 0,30,30` @0x828D448C).
        static const u32 KU_ENTITY_TYPE_FLAG_WORLD  = 2u;
        // flt_82001CC0: the depth a world hit and a no-candidate miss publish.
        static const f32 KF_NO_DEPTH                = 0.0f;
        // The results-queue event type of the deepest result (`li r5, 5` @0x828D45A4 / 0x828D486C).
        static const s32 KI_VOLUME_TEST_DEEPEST_RESULT_EVENT = 5;
        CGS_STATIC_ASSERT((sizeof(FineIntersectionTestIO::InEventVolumeTestDeepest().mVolumeBuffer) == KU_EVENT_VOLUME_SIZE),
                      "the fine query's volume slot is the event's 0x80-byte volume image");
        CGS_STATIC_ASSERT((sizeof(lpQuery->mVolumeBuffer) == KU_EVENT_VOLUME_SIZE), "the event's volume image is 0x80 bytes");
        CGS_STATIC_ASSERT((sizeof(lpQuery->mTransform) == sizeof(Matrix44Affine)), "the event's transform is a Matrix44Affine");

        const Matrix44Affine& lrTransform = lpQuery->mTransform;
        const u32 lx32EntityTypeFlags = lpQuery->mx32EntityTypeFlags;
        const rw::collision::Volume* lpSlotVolume = lpQuery->mVolumeBuffer.GetVolume();
        // DecFIGS volume.h:39 aliases the SDK Volume type to rw::collision::Volume.
        const rw::collision::Volume* lpVolume = lpSlotVolume;
        const SceneQueryId lQueryId = lpQuery->mQueryId;

        SceneManagerIO::OutSceneQueryResultsQueue<32768>* lpResultsQueue = lpSceneOutputBuffer->GetResultsQueue();

        s32 liWorldResults = -1;   // [DIAG] the witness only: the world test's result count, -1 = no world bit

        // ---- 1. the world bit: the static world answers first ---------------------------------------------------
        if ((lx32EntityTypeFlags & KU_ENTITY_TYPE_FLAG_WORLD) != 0)
        {
            CGS_ASSERT(lpVolume->GetType() == static_cast<u32>(rw::collision::VOLUMETYPESPHERE),
                       "Currently only support sphere tests against world\n");                          // :1557

            const Matrix44Affine& lrVolumeTransform = *lpVolume->GetRelativeTransform();
            CgsGeometric::Sphere lSphere;                                                              // var_170
            lSphere.mData.mV = __vaddfp(lrTransform.wAxis.mV, lrVolumeTransform.wAxis.mV); // 828D4534
            lSphere.mData.mV.w = lpVolume->GetRadius();                                       // lvlx +0x50 ; vspltw

            const u16 lu16ResultList = lpCollisionGenerator->TestSphereAgainstPolySoupList(
                &lSphere, mTriangleCollisionManager.GetPolySoupListSpacialMap(), 0, 0);                // 0x828D4560
            lpCollisionGenerator->Finish();                                                           // 0x828D456C
            const CgsCollision::CollisionResultList lResultList = lpCollisionGenerator->GetResultList(lu16ResultList);
            liWorldResults = lResultList.mu16NumResults;                                              // [DIAG]
            if (lResultList.mu16NumResults != 0)                                                      // lhz 0xC
            {
                SceneManagerIO::OutEventVolumeTestDeepestResult lWorldResult;                        // var_190
                lWorldResult.mQueryId       = lQueryId;
                lWorldResult.mfDepth        = KF_NO_DEPTH;
                lWorldResult.mbIntersection = true;
                NoteVolumeTestDeepest(lQueryId.mId, lx32EntityTypeFlags, liWorldResults, -1, 0xFFFF, false,
                                      lWorldResult);                                                  // [DIAG]
                lpResultsQueue->AddEvent<SceneManagerIO::OutEventVolumeTestDeepestResult>(
                    lWorldResult, KI_VOLUME_TEST_DEEPEST_RESULT_EVENT);
                return;
            }
        }

        // ---- 2. the coarse octree pass over the entities --------------------------------------------------------
        CGS_ASSERT_AT(lpVolume != 0, "lpVolume != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1594);                                               // :1594

        CoarseQueryResultBuffer<16384>* lpCoarseResults = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer();
        lpCoarseResults->BeginResultsBatch();
        mSpatialPartitionManager.GetSpatialPartition()->VolumeTest(lx32EntityTypeFlags,
                                                                   lpSlotVolume,
                                                                   &lrTransform,
                                                                   lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());
        SceneQueryId lCoarseQueryId;                                                                  // `lwz r21, 0x40(r31)` after the call
        lCoarseQueryId.mId = lpQuery->mQueryId.mId;
        const s32  liNumResultsWritten   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumResultsAttempted = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpau16ResultsBatch    = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        // ---- 3. the exclude entity ------------------------------------------------------------------------------
        const EntityId lExcludeEntityId = lpQuery->mExcludeEntityId;                                // +0x48
        const bool     lbExcludeParts   = (lpQuery->meExclusionMode                                           // +0x4C
                                           == SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        u16 lu16ExcludeEntityIndex = 0xFFFF;
        if (lExcludeEntityId != InvalidEntityId())
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lExcludeEntityId);
            // :1626 -- "Entity not found (VolumeTestDeepest): <id>" (the console streams the id after the text).
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != 0xFFFF,
                                 "Entity not found (VolumeTestDeepest): " << CgsDev::E_PRINTMODE_HEX << lExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1626);
        }
        CGS_ASSERT_AT(lQueryId.mId == lCoarseQueryId.mId,
                   "lpInputQuery->mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1629);                             // :1629
        CGS_ASSERT_AT(liNumResultsAttempted == liNumResultsWritten,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1632);       // :1632

        // ---- 4. the fine module over the candidates, or the empty answer --------------------------------------
        SceneManagerIO::OutEventVolumeTestDeepestResult lResult;                                     // var_1A0
        if (liNumResultsWritten != 0 &&
            !(liNumResultsWritten == 1 && lu16ExcludeEntityIndex == lpau16ResultsBatch[0]))
        {
            FineIntersectionTestIO::InEventVolumeTestDeepest lFineQuery;                             // var_160
            lFineQuery.mTransform = lrTransform;                                                     // +0x00, four rows
            std::memcpy(&lFineQuery.mVolumeBuffer, &lpQuery->mVolumeBuffer, KU_EVENT_VOLUME_SIZE);  // +0x40
            lFineQuery.mQueryId                = lQueryId;                                            // +0xC0
            lFineQuery.mpau16EntityIndices     = lpau16ResultsBatch;                                  // +0xC4
            lFineQuery.mu16NumEntities         = static_cast<u16>(liNumResultsWritten);               // +0xC8
            lFineQuery.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;                              // +0xCA
            lFineQuery.mxVolumeTypeFlags       = lpQuery->mxVolumeTypeFlags;                          // +0xCC
            lFineQuery.mbExcludeParts          = lbExcludeParts;                                      // +0xCD

            // The native result is populated by ComputeVolumeTestDeepest (0x828D4824).
            FineIntersectionTestIO::OutEventVolumeTestDeepestResult lFineResult;
            mFineIntersectionTestModule.ComputeVolumeTestDeepest(&lFineQuery, &lFineResult);         // 0x828D4824
            lResult.mQueryId       = lFineResult.mQueryId;
            lResult.mfDepth        = lFineResult.mfDepth;
            lResult.mbIntersection = lFineResult.mbIntersection;
        }
        else
        {
            lResult.mQueryId       = lQueryId;                                                       // 0x828D4848
            lResult.mfDepth        = KF_NO_DEPTH;
            lResult.mbIntersection = false;
        }
        NoteVolumeTestDeepest(lQueryId.mId, lx32EntityTypeFlags, liWorldResults, liNumResultsWritten,
                              lu16ExcludeEntityIndex, lbExcludeParts, lResult);                       // [DIAG]
        lpResultsQueue->AddEvent<SceneManagerIO::OutEventVolumeTestDeepestResult>(lResult,
                                                                                   KI_VOLUME_TEST_DEEPEST_RESULT_EVENT);
    }
    // =========================================================================================
    // ProcessFineVolumeTest  (its asserts bake source lines)
    //
    // The fine volume query: every entity whose volumes overlap the query volume. The VolFine
    // pass of ProcessFineQueriesDirectly feeds it. Unlike the deepest test it never asks the
    // static world: a query carrying the world bit only trips the  stream assert and runs
    // over the entities anyway.
    //   1. "World volume tests not currently supported\n" when the flags carry the world bit;
    //      "lpVolume != NULL" on the event's volume image.
    //   2. the coarse octree pass: BeginResultsBatch; the partition's VolumeTest(flags, the
    //      volume, the event transform, the coarse buffer); the query id re-read; written /
    //      attempted / batch; EndResultsBatch.
    //   3. the exclude entity (index 0xFFFF unless the id resolves; "Entity not found
    //      (FineVolumeTest): ", the console streams the id after it); exclude parts =
    //      (mode == E_EXCLUDE_ALL_CHILD_PARTS); the two consistency tripwires.
    //   4. no candidate, or exactly the excluded one: a type-6 record {query id, 0 entities}.
    //      Otherwise the fine module's query (transform, the 0x80-byte volume copy, id,
    //      candidates, count, exclude index, volume-type flags, exclude parts) runs through
    //      ComputeVolumeTestFine into the fine output buffer's entity buffer, and ONE type-6
    //      record carries the module's {query id, count} followed by one public EntityId per
    //      hit, each pool index bounds-checked  and resolved ("lID != K_INVALID_ENTITY_ID",
    // ).
    // =========================================================================================
    void SceneManagerModule::ProcessFineVolumeTest(const SceneManagerIO::InEventVolumeTestFine* lpQuery,
                                                   SpatialPartitionIO::OutputBuffer*           lpSpatialPartitionOutputBuffer,
                                                   SceneManagerIO::OutputBuffer*               lpSceneOutputBuffer,
                                                   FineIntersectionTestIO::OutputBuffer*       lpFineTestOutputBuffer)
    {
        // The volume image the fine query copies (an 0x80-byte memcpy).
        static const u32 KU_EVENT_VOLUME_SIZE = 0x80;
        // The results-queue event type of the fine volume result.
        static const s32 KI_VOLUME_TEST_FINE_RESULT_EVENT = 6;
        CGS_STATIC_ASSERT((sizeof(FineIntersectionTestIO::InEventVolumeTestFine().mVolumeBuffer) == KU_EVENT_VOLUME_SIZE),
                      "the fine query's volume slot is the event's 0x80-byte volume image");
        CGS_STATIC_ASSERT((sizeof(lpQuery->mTransform) == sizeof(Matrix44Affine)), "the event's transform is a Matrix44Affine");

        CGS_ASSERT((lpQuery->mx32EntityTypeFlags & KX_COARSE_QUERY_WORLD_TYPE_BIT) == 0,
                   "World volume tests not currently supported\n");

        // The event's transform rows are a Matrix44Affine image (see the event header).
        const Matrix44Affine& lrTransform = *reinterpret_cast<const Matrix44Affine*>(lpQuery->mTransform);
        const rw::collision::Volume* lpVolume =
            reinterpret_cast<const rw::collision::Volume*>(&lpQuery->mVolumeBuffer);
        CGS_ASSERT_AT(lpVolume != 0, "lpVolume != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1681);

        // ---- 2. the coarse octree pass --------------------------------------------------------
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();
        mSpatialPartitionManager.GetSpatialPartition()->VolumeTest(lpQuery->mx32EntityTypeFlags,
                                                                   lpVolume,
                                                                   &lrTransform,
                                                                   lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());
        SceneQueryId lCoarseQueryId;
        lCoarseQueryId.mId = lpQuery->mQueryId.mId;
        const s32  liNumResultsWritten   = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumResultsAttempted = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpau16ResultsBatch    = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        // ---- 3. the exclude entity ------------------------------------------------------------
        const EntityId lExcludeEntityId = EntityId(lpQuery->mExcludeEntityId);
        const bool     lbExcludeParts   = (lpQuery->meExclusionMode
                                           == static_cast<u32>(SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS));
        u16 lu16ExcludeEntityIndex = 0xFFFF;
        if (lExcludeEntityId != InvalidEntityId())
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lExcludeEntityId);
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != 0xFFFF,
                                 "Entity not found (FineVolumeTest): " << CgsDev::E_PRINTMODE_HEX << lExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1713);
        }
        CGS_ASSERT_AT(lpQuery->mQueryId.mId == lCoarseQueryId.mId,
                   "lpInputQuery->mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1716);
        CGS_ASSERT_AT(liNumResultsAttempted == liNumResultsWritten,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1719);

        // ---- 4. publish -----------------------------------------------------------------------
        if (liNumResultsWritten == 0 ||
            (liNumResultsWritten == 1 && lu16ExcludeEntityIndex == lpau16ResultsBatch[0]))
        {
            SceneManagerIO::OutEventVolumeTestFineResult* lpResult =
                static_cast<SceneManagerIO::OutEventVolumeTestFineResult*>(
                    lpSceneOutputBuffer->GetSceneQueryResultsQueueForWrite()->AllocateEvent(
                        KI_VOLUME_TEST_FINE_RESULT_EVENT,
                        static_cast<s32>(sizeof(SceneManagerIO::OutEventVolumeTestFineResult))));
            lpResult->mQueryId      = lpQuery->mQueryId;
            lpResult->miNumEntities = 0;
            return;
        }

        FineIntersectionTestIO::InEventVolumeTestFine lFineQuery;
        lFineQuery.mTransform = lrTransform;                                                        // +0x00, four rows
        std::memcpy(&lFineQuery.mVolumeBuffer, &lpQuery->mVolumeBuffer, KU_EVENT_VOLUME_SIZE);     // +0x40
        lFineQuery.mQueryId                = lpQuery->mQueryId;                                     // +0xC0
        lFineQuery.mpau16EntityIndices     = lpau16ResultsBatch;                                    // +0xC4
        lFineQuery.mu16NumEntities         = static_cast<u16>(liNumResultsWritten);                 // +0xC8
        lFineQuery.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;                                // +0xCA
        lFineQuery.mxVolumeTypeFlags       = lpQuery->mxVolumeTypeFlags;                            // +0xCC
        lFineQuery.mbExcludeParts          = lbExcludeParts;                                        // +0xCD

        FineIntersectionTestIO::OutEventVolumeTestFineResult lFineResult;
        mFineIntersectionTestModule.ComputeVolumeTestFine(&lFineQuery, &lFineResult,
                                                          lpFineTestOutputBuffer->GetEntityBuffer());

        const s32 liNumEntities = lFineResult.miNumEntities;
        SceneManagerIO::OutEventVolumeTestFineResult* lpResult =
            static_cast<SceneManagerIO::OutEventVolumeTestFineResult*>(
                lpSceneOutputBuffer->GetSceneQueryResultsQueueForWrite()->AllocateEvent(
                    KI_VOLUME_TEST_FINE_RESULT_EVENT, static_cast<s32>(4 * (liNumEntities + 2))));
        lpResult->miNumEntities = liNumEntities;
        lpResult->mQueryId      = lFineResult.mQueryId;

        EntityId* lpIds = lpResult->GetEntityIds();
        for (s32 liEntity = 0; liEntity < liNumEntities; ++liEntity)
        {
            const u16 lu16Index = lFineResult.mpuResults[liEntity];
            CGS_ASSERT(lu16Index < KI_MAX_NUM_ENTITIES, "lu16Index < KI_MAX_NUM_ENTITIES");

            const EntityId lId = mEntityManager.GetEntityIdByIndex(lu16Index);
            CGS_ASSERT_AT(lId != K_INVALID_ENTITY_ID, "lID != K_INVALID_ENTITY_ID", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1761);

            lpIds[liEntity] = lId;
        }
    }
    // =========================================================================================
    // ProcessTriangleCollisionLineTests @ 0x828C6FB0  (the TriCollLTs pass)
    // RECONSTRUCTED 2026-09-24 (crash parity FX-SCENEMGR) -- it was a trap on a non-empty queue.
    //
    // r3 = this, r4 = lpCollisionGenerator, r5 = the merged line-test queue, r6 = lpSceneOutputBuffer.
    //   0x828C6FD0  StartMonitor(dword_82F33EF0) when > -1
    //   0x828C6FE4  dword_83084888 = max(dword_83084888, queue.length)     (high-water mark)
    //   for i < queue.length -- the length is RE-READ each iteration (`lwz r11, 8(r23)` @0x828C71F4):
    //     0x828C7050  event = queue.GetEvent(i) (0x828AD0D0)
    //     0x828C7068  line = {event.mLineStart, event.mLineEnd} (lvx/stvx128 to sp+0x80 / 0x90)
    //     0x828C7088  idx = CollideLineAgainstPolySoupList(gen, &line, this+0x3A82C0 (the
    //                 TriangleCollisionManager's PolygonSoupListSpatialMap), 0x20, 0, 0) ; Finish
    //     0x828C7098  GetResultList(idx) -- the :303 "luIndex < mu16NumUsedResultLists" tripwire and
    //                 the four-word copy ; `lhz 0x6C(r1)` == its mu16NumResults
    //     != 0:       n = GetResultList(idx).mu16NumResults ; results = GetResultList(idx).GetResult(0)
    //                 (two more :303 tripwires, then :143 "lu16Index < mu16NumResults")
    //     == 0:       n = 0, results = NULL
    //     0x828C71D8  AddTriangleCollisionLineTestResult(GetResultsQueue(sceneOut) (0x828AF900),
    //                 event.mQueryId, EntityId 0, VolumeInstanceId 0, results, n) (0x828C4A60)
    //   0x828C7208  StopMonitor
    // Unlike the Nearest pass there is NO job arm, and the ids are the literal zeros (r26 / r25).
    // Every record of a queued test is answered, an empty one included.
    // =========================================================================================
    void SceneManagerModule::ProcessTriangleCollisionLineTests(CgsCollision::BaseCollisionGenerator*                                    lpCollisionGenerator,
                                                               const CgsModule::BaseEventQueue<SceneManagerIO::InEventTriangleCollisionLineTest>* lpQueue,
                                                               SceneManagerIO::OutputBuffer*                                            lpSceneOutputBuffer)
    {
        StartPassMonitor(siProcessTriCollisionLineTestsPerfMon);

        if (lpQueue->GetLength() > siStat_MaxTriColLineTest)
        {
            siStat_MaxTriColLineTest = lpQueue->GetLength();
        }

        for (s32 li = 0; li < lpQueue->GetLength(); ++li)
        {
            const SceneManagerIO::InEventTriangleCollisionLineTest& lrTest = lpQueue->GetEvent(li);

            CgsGeometric::Line lLine;                                  // lvx/stvx at sp+0x80/0x90
            lLine.mStart = LaneCopy(lrTest.mLineStart);
            lLine.mEnd   = LaneCopy(lrTest.mLineEnd);
            const u16 lu16ResultList = lpCollisionGenerator->CollideLineAgainstPolySoupList(
                lLine, mTriangleCollisionManager.GetPolySoupListSpacialMap(),
                KU16_MAX_WORLD_LINE_TEST_RESULTS, 0, 0);
            lpCollisionGenerator->Finish();

            s32                                            liNumResults = 0;   // r31
            const CgsGeometric::PolySoupLineNearestResult* lpaResults   = 0;   // r30
            if (lpCollisionGenerator->GetResultList(lu16ResultList).mu16NumResults != 0)
            {
                liNumResults = lpCollisionGenerator->GetResultList(lu16ResultList).mu16NumResults;
                // The list holds the kernel's 112-byte LineTestResult records (DWARF typedef of
                // IntersectLinePolygonSoupResult); GetResult(0) is the array base.
                CgsCollision::CollisionResultList lHitList = lpCollisionGenerator->GetResultList(lu16ResultList);
                lpaResults = reinterpret_cast<const CgsGeometric::PolySoupLineNearestResult*>(lHitList.GetResult(0));
            }

            lpSceneOutputBuffer->GetResultsQueue()->AddTriangleCollisionLineTestResult(
                lrTest.mQueryId, EntityId(0u), ZeroVolumeInstanceId(), lpaResults, liNumResults);
        }

        StopPassMonitor(siProcessTriCollisionLineTestsPerfMon);
    }
}

// FOLDED FROM CgsSceneManagerModule_wBT_01.cpp
// ===========================================================================
// CgsSceneManagerModule_wBT_01.cpp  (GameShared/GameClasses/SceneManager)
//
// SceneManagerModule::ProcessSphereTestFast, the fast sphere query of the fine pass.
//
// It lives beside CgsSceneManagerModule.cpp rather than in it because it builds a real
// rw::collision::SphereVolume (SphereVolume::Initialize), whose home is
// vendor/renderware/collision/CollisionVolume.hpp. The parent TU reads volumes through
// SDKs/EATech/rwcollision/volume_debug_access.h, and the two headers each define
// rw::collision::Volume, so they cannot share a translation unit.
// ===========================================================================

#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModule.h"

#include <cstring>   // std::memcpy (the fine query's volume copy)

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/rwcore_structs.h"                                                                   // rw::Resource
#include "vendor/renderware/collision/CollisionVolume.hpp"                                       // rw::collision::SphereVolume
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"                               // SceneManagerIO::OutputBuffer
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModuleIO.h"                         // SceneManagerIO::OutEventSphereTestFastResult
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSphereTest.h"               // SceneManagerIO::InEventSphereTestFast
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneQueryResultsQueue.h"        // OutSceneQueryResultsQueue<32768>
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManagerIO.h"   // SpatialPartitionIO::OutputBuffer
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsCoarseQueryResultBuffer.h"     // CoarseQueryResultBuffer<16384>
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"   // SpatialPartition::VolumeTest
#include "GameShared/GameClasses/SceneManager/FineIntersectionTestModule/CgsFineIntersectionTestModuleIO.h"   // FineIntersectionTestIO::InEventVolumeTestDeepest
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"   // BaseCollisionGenerator::TestSphereAgainstPolySoupList
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"            // CgsCollision::CollisionResultList
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                                  // CgsGeometric::Sphere

namespace CgsSceneManager
{
    // =========================================================================================
    // ProcessSphereTestFast  (its asserts bake source lines)
    //
    // A yes/no sphere test against the static world and the entities (results-queue type 4).
    //   1. the WORLD bit: TestSphereAgainstPolySoupList on the event's sphere lane (tags 0, 0),
    //      Finish. Any result answers TRUE at once; a miss on a world-ONLY query (flags == 2)
    //      answers FALSE; a mixed query falls through to the entities.
    //   2. the query sphere becomes a real collision volume: SphereVolume::Initialize of the
    //      event radius in a 0x80-byte block through a zeroed rw::Resource whose lane 0 is the
    //      block ("lpVolume != NULL" ; the console also default-constructs an unread
    //      five-lane rw::ResourceDescriptor beside it), placed by a transform with identity
    //      axes whose translation row is the event's whole sphere lane (radius in w).
    //   3. the coarse octree VolumeTest of that volume; the query id re-read; written /
    //      attempted / batch.
    //   4. the exclude entity ("Entity not found (SphereTestFast): ", the console streams
    //      the id after it) and the two tripwires ( -- this handler's own "lRequest"
    //      spelling -- and).
    //   5. no candidate, or exactly the excluded one: FALSE. Otherwise the fine module's
    //      DEEPEST volume test of the sphere volume over the candidates; its hit byte is the
    //      answer. The record carries the event's query id either way.
    // =========================================================================================
    void SceneManagerModule::ProcessSphereTestFast(CgsCollision::BaseCollisionGenerator*         lpCollisionGenerator,
                                                   SceneManagerIO::TriCacheQueryBuffer*          /*lpTriCacheQueryBuffer*/,
                                                   const SceneManagerIO::InEventSphereTestFast*  lpQuery,
                                                   SpatialPartitionIO::OutputBuffer*             lpSpatialPartitionOutputBuffer,
                                                   SceneManagerIO::OutputBuffer*                 lpSceneOutputBuffer)
    {
        // The world bit of the entity-type flags (bit 1).
        static const u32 KU_ENTITY_TYPE_FLAG_WORLD = 2u;
        // The results-queue event type of the fast sphere result.
        static const s32 KI_SPHERE_TEST_FAST_RESULT_EVENT = 4;
        // The stack block the sphere volume is built in, and the slice the fine query copies.
        static const u32 KU_SPHERE_VOLUME_BLOCK_SIZE = 0x80;
        // The exclude-index sentinel.
        static const u16 KU16_NO_EXCLUDE_ENTITY_INDEX = 0xFFFF;
        CGS_STATIC_ASSERT((sizeof(FineIntersectionTestIO::InEventVolumeTestDeepest().mVolumeBuffer) == KU_SPHERE_VOLUME_BLOCK_SIZE),
                      "the fine query's volume slot is one 0x80-byte block");

        SceneManagerIO::OutEventSphereTestFastResult lResult;
        lResult.mQueryId = lpQuery->mQueryId;

        // ---- 1. the world bit: the static world answers first -------------------------------------
        if ((lpQuery->mx32EntityTypeFlags & KU_ENTITY_TYPE_FLAG_WORLD) != 0)
        {
            CgsGeometric::Sphere lSphere;                                   // the whole lane
            lSphere.mData.mV = lpQuery->mSpherePosPlusRadius.mV;
            const u16 lu16ResultList = lpCollisionGenerator->TestSphereAgainstPolySoupList(
                &lSphere, mTriangleCollisionManager.GetPolySoupListSpacialMap(), 0, 0);
            lpCollisionGenerator->Finish();

            if (lpCollisionGenerator->GetResultList(lu16ResultList).mu16NumResults != 0)
            {
                lResult.mbIntersection = true;
                lpSceneOutputBuffer->GetResultsQueue()->AddEvent<SceneManagerIO::OutEventSphereTestFastResult>(
                    lResult, KI_SPHERE_TEST_FAST_RESULT_EVENT);
                return;
            }
            if (lpQuery->mx32EntityTypeFlags == KU_ENTITY_TYPE_FLAG_WORLD)
            {
                lResult.mbIntersection = false;
                lpSceneOutputBuffer->GetResultsQueue()->AddEvent<SceneManagerIO::OutEventSphereTestFastResult>(
                    lResult, KI_SPHERE_TEST_FAST_RESULT_EVENT);
                return;
            }
        }

        // ---- 2. the query sphere as a collision volume --------------------------------------------
        CGS_ALIGN(16) u8 laVolumeMemory[KU_SPHERE_VOLUME_BLOCK_SIZE];
        rw::Resource lVolumeResource;                                       // zeroed lanes
        lVolumeResource.m_baseResources[0] = laVolumeMemory;
        const rw::collision::SphereVolume* lpVolume =
            rw::collision::SphereVolume::Initialize(lVolumeResource, lpQuery->mSpherePosPlusRadius.mV.w);

        Matrix44Affine lTransform;
        lTransform.xAxis.mV.x = 1.0f; lTransform.xAxis.mV.y = 0.0f; lTransform.xAxis.mV.z = 0.0f; lTransform.xAxis.mV.w = 0.0f;
        lTransform.yAxis.mV.x = 0.0f; lTransform.yAxis.mV.y = 1.0f; lTransform.yAxis.mV.z = 0.0f; lTransform.yAxis.mV.w = 0.0f;
        lTransform.zAxis.mV.x = 0.0f; lTransform.zAxis.mV.y = 0.0f; lTransform.zAxis.mV.z = 1.0f; lTransform.zAxis.mV.w = 0.0f;
        lTransform.wAxis.mV.x = lpQuery->mSpherePosPlusRadius.mV.x;
        lTransform.wAxis.mV.y = lpQuery->mSpherePosPlusRadius.mV.y;
        lTransform.wAxis.mV.z = lpQuery->mSpherePosPlusRadius.mV.z;
        lTransform.wAxis.mV.w = lpQuery->mSpherePosPlusRadius.mV.w;

        CGS_ASSERT_AT(lpVolume != 0, "lpVolume != NULL", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1475);

        // ---- 3. the coarse octree pass ------------------------------------------------------------
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->BeginResultsBatch();
        mSpatialPartitionManager.GetSpatialPartition()->VolumeTest(lpQuery->mx32EntityTypeFlags,
                                                                   lpVolume,
                                                                   &lTransform,
                                                                   lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer());
        const SceneQueryId lCoarseQueryId    = lpQuery->mQueryId;
        const s32  liNumResultsWritten       = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsWritten();
        const s32  liNumResultsAttempted     = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetNumResultsAttempted();
        const u16* lpau16ResultsBatch        = lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->GetResultsBatch();
        lpSpatialPartitionOutputBuffer->GetCoarseResultBuffer()->EndResultsBatch();

        // ---- 4. the exclude entity ----------------------------------------------------------------
        const bool lbExcludeParts = (lpQuery->meExclusionMode == SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        u16 lu16ExcludeEntityIndex = KU16_NO_EXCLUDE_ENTITY_INDEX;
        EntityId lInvalidEntityId;
        lInvalidEntityId.SetInvalid();
        if (lpQuery->mExcludeEntityId != lInvalidEntityId)
        {
            lu16ExcludeEntityIndex = mEntityManager.GetEntityIndexByID(lpQuery->mExcludeEntityId);
            CGS_ASSERT_STREAM_AT(lu16ExcludeEntityIndex != KU16_NO_EXCLUDE_ENTITY_INDEX,
                                 "Entity not found (SphereTestFast): " << CgsDev::E_PRINTMODE_HEX << lpQuery->mExcludeEntityId,
                                 CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1506);
        }
        CGS_ASSERT_AT(lpQuery->mQueryId.mId == lCoarseQueryId.mId,
                   "lRequest.mQueryId == lpCoarseResult->mQueryId", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1509);
        CGS_ASSERT_AT(liNumResultsAttempted == liNumResultsWritten,
                   "lpCoarseResult->miActualNumResults == lpCoarseResult->miNumResultsStored", CGS_ARTIST_SCENEMANAGERBRIDGEFUNCTIONS_FILE, 1512);

        // ---- 5. the fine module's deepest test over the candidates --------------------------------
        bool lbIntersection = false;
        if (liNumResultsWritten != 0 &&
            !(liNumResultsWritten == 1 && lu16ExcludeEntityIndex == lpau16ResultsBatch[0]))
        {
            FineIntersectionTestIO::InEventVolumeTestDeepest lFineQuery;
            lFineQuery.mTransform = lTransform;                                                         // +0x00
            std::memcpy(&lFineQuery.mVolumeBuffer, lpVolume, KU_SPHERE_VOLUME_BLOCK_SIZE);             // +0x40
            lFineQuery.mQueryId                = lpQuery->mQueryId;                                     // +0xC0
            lFineQuery.mpau16EntityIndices     = lpau16ResultsBatch;                                    // +0xC4
            lFineQuery.mu16NumEntities         = static_cast<u16>(liNumResultsWritten);                 // +0xC8
            lFineQuery.mu16ExcludeEntityIndex  = lu16ExcludeEntityIndex;                                // +0xCA
            lFineQuery.mxVolumeTypeFlags       = lpQuery->mxVolumeTypeFlags;                            // +0xCC
            lFineQuery.mbExcludeParts          = lbExcludeParts;                                        // +0xCD

            // ARTIST 828D43CC..442C passes the stack result without initializing it;
            // the fine query writes the hit byte that this handler reads.
            FineIntersectionTestIO::OutEventVolumeTestDeepestResult lFineResult;
            mFineIntersectionTestModule.ComputeVolumeTestDeepest(&lFineQuery, &lFineResult);
            lbIntersection = lFineResult.mbIntersection;
        }

        lResult.mbIntersection = lbIntersection;
        lpSceneOutputBuffer->GetResultsQueue()->AddEvent<SceneManagerIO::OutEventSphereTestFastResult>(
            lResult, KI_SPHERE_TEST_FAST_RESULT_EVENT);
    }
}

#undef CGS_ARTIST_FILE_CGSSPATIALPARTITION_H
#undef CGS_ARTIST_FILE_CGSSPATIALPARTITION_CPP
