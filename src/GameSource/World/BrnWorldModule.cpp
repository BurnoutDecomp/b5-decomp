// BrnWorld::WorldModule: native lifecycle, update, dispatch, and folded bridges.
// ARTIST controls the member stores, virtual slots, and native operations.
// The corresponding header records the contained layout dependencies.
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"   // CgsGraphics::ShaderConstantTable
#include "GameSource/Graphics/BrnShaderConstantsFrame.h"             // BrnShaderConstantsFrame
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"
#include "GameSource/Physics/BrnPhysicsModuleIO.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
// ADDED 2026-08-27 (showtime S3 wave): HandleGameActions' case-23 arm reads the PrepareForModeAction
// record BY NAME now instead of by X360 word index -- see the banner at that arm.
#include "GameSource/GameState/BrnGameActions.h"             // PrepareForModeAction + GameModeParams
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // native message-filter declarations
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysSharedIO.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attrib::StringToKey
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManager.h"
// ---- the world-drive (Update @0x827D63E8) bridge families -------------------
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h" // the frame collision generator Update carves
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/World/BrnWorldModule.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"   // CgsSystem::TimerStatus{,Interface} -- WorldModule::Update stages the environment frame delta

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"        // VariableEventQueue<4096,16>::AddEvent
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"       // CgsResource::ID::HashString
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"       // BrnResource::GameDataIO::RequestInterface<4096>
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"   // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into LoadAttribSysVault / LoadDistrictMap)

#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"     // DispatchFrame / DispatchList
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::operator- / Magnitude (CalculateVehicleLODs)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // rw::math::vpu::GetVector4_Zero (GenerateDispatchLists)
#include "GameSource/Director/Camera/Utils/CameraUtils.h" // Utils::GetZoomFromFOVDegs (the bring-up LOD zoom)
#include "GameSource/Director/Camera/Camera.h"      // BrnDirector::Camera::KF_DEFAULT_NEAR_CLIP_DISTANCE
#include <cmath>
#include <cstddef>  // offsetof (the VehicleRenderInfo layout pins)
#include <xtl.h>
#include <xboxmath.h>

// includes folded in from the BrnWorldModule_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTest.h"    // InEventLineTestFine
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h"
#include "GameSource/World/BrnWorldModuleIO.h"                                      // BrnWorldIO::UpdateOutputBuffer
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleIO.h"                       // BrnWorld::CrashIO::OutputBuffer_PostPhysics
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficGuiInterface.h" // ScoringVehicleArray
#include "GameShared/GameClasses/Containers/CgsArray.h"                                   // Array<short,25> (the GUI record's byte image)

// The global runtime shader-constant register (X360 symbol mShaderConstantTable;
// same extern as the world-entity TU -- the defining home lands with the shader TU).

// The unity path ARTIST bakes into this file's own asserts (0x820CAA80); the line of each is the
// original BrnWorldModule.cpp line, read from the `li r5` before its FireAssert.
#define CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/BrnWorldModule.cpp"

namespace CgsGraphics { extern ShaderConstantTable mShaderConstantTable; }

namespace renderengine { extern s32 gDisplayWidth; extern s32 gDisplayHeight; }
namespace renderengine { extern s32 gEnvironmentMap; }


using namespace BrnWorld;


WorldModule::WorldModule()
{
    // ARTIST 827E5998: construction is the declared fleet, debug components,
    // and ShadowMap's native sampler/resource constructors. Construct below
    // is the separate engine lifecycle entry, reached through virtual slot 16.
}

// qword_8300E9B8: X360 static initializer @0x82C6A9D8 hashes this exact text;
// WorldModule::Prepare loads the resulting 64-bit key at @0x827D5B6C.
static const u64 gs_uSurfaceListKey = Attrib::StringToKey("340654");

// The eleven scene-query ids this module stamps its coarse frustum queries with, read out of
// the retail data image. Slot 0 is the main view, slots 2..7 the six environment-map faces and
// slots 8..10 the three shadow cascades; slot 1 is present in the table but has no emitter.
// The ids are what the scene manager copies onto each result batch, so they are the ONLY thing
// that keeps this module's results apart from every other module's -- they must stay distinct
// from the traffic module's query ids (a different, much lower range) and from each other.
static CgsSceneManager::SceneQueryId KA_FRUSTUM_QUERY_IDS[11] =
{
    { 0xFF000000u },    // main view
    { 0xFF000001u },    // (no emitter)
    { 0xFF000002u },    // env-map face 0
    { 0xFF000003u },    // env-map face 1
    { 0xFF000004u },    // env-map face 2
    { 0xFF000005u },    // env-map face 3
    { 0xFF000006u },    // env-map face 4
    { 0xFF000007u },    // env-map face 5
    { 0xFF000008u },    // shadow cascade 0
    { 0xFF000009u },    // shadow cascade 1
    { 0xFF00000Au },    // shadow cascade 2
};

// ARTIST GenerateDispatchLists @827D28C8..28F4: r9=11 (object list),
// r10=11 (opaque mesh list), stack=15 (transparent), stack=21 (pre-Z).
// Object list 2 belongs to near traffic casters. Sharing it with the main
// world pass skips the traffic list's initial full constant snapshot, leaving
// its body meshes with the main camera until the next 128-object refresh.
static const s32 KI_WORLD_OBJECT_LIST = 11;  // GDL object list
static const s32 KI_WORLD_SORT_LAYER  = 11;   // -> mesh list: WORLD OPAQUE
static const s32 KI_WORLD_SORT_KEY    = 15;   // -> mesh list: WORLD TRANSPARENT
static const s32 KI_WORLD_PREZ_LIST   = 21;   // -> mesh list: PRE-Z

// ARTIST827D15E0/15F4: clamp all four native lanes, with zeroW in the ceiling.
static void ClampColourToWhiteLevel( Vector3& lrColour, f32 lfWhiteLevel )
{
    const Vector3 lCeiling(lfWhiteLevel, lfWhiteLevel, lfWhiteLevel);
    lrColour = __vminfp(__vmaxfp(lrColour.GetVector(), __vspltisw(0)), lCeiling.GetVector());
}


    // ------------------------------------------------------------------------
    // (The interim cpp-local UpdateOutputBuffer accessor slice was retired 2026-07-24:
    // the real BrnWorldIO::UpdateOutputBuffer home (BrnWorldModuleIO.h, done TU) now
    // provides GetResourceRequestResourceInterface / GetAttribSysVaultRequestInterface.)

    // ========================================================================
    // WorldModule::LoadDistrictMap  @ X360 0x827D11D8   [BODIED]
    //
    // The Districts.dat streaming state machine. Drives meDistrictMapLoadStage through
    //   REQUEST -> RESPONSE -> ACQUIRE_REQUEST -> ACQUIRE_RESPONSE -> DONE,
    // returning false until DONE (stage 4). Each stage write-locks the output buffer,
    // does its one step, unlocks, and returns. (X360 wraps the whole switch in a single
    // LockForWrite/UnlockForWrite per stage -- mirrored exactly below.)
    // ========================================================================
    bool WorldModule::LoadDistrictMap( BrnWorldIO::UpdateOutputBuffer* lpOutput )
    {
        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2202);

        lpOutput->LockForWrite();

        switch (meDistrictMapLoadStage)
        {
            case E_DISTRICT_MAP_LOAD_REQUEST:
            {
                // Clear the response receiver queue, then push a LoadBundle("Districts.dat",
                // pool 5) request onto the output buffer's request interface.
                mReceiverQueue.Clear();
                lpOutput->GetResourceRequestResourceInterface()->LoadBundle(
                    &mReceiverQueue, /*liEventId*/ 1, /*liPoolId*/ 5, "Districts.dat", false);
                meDistrictMapLoadStage = E_DISTRICT_MAP_LOAD_RESPONSE;
                break;
            }

            case E_DISTRICT_MAP_LOAD_RESPONSE:
            {
                // Wait for the load to report at least one response event, then advance.
                if (mReceiverQueue.GetCount() <= 0)
                {
                    break;
                }
                meDistrictMapLoadStage = E_DISTRICT_MAP_ACQUIRE_REQUEST;
                break;
            }

            case E_DISTRICT_MAP_ACQUIRE_REQUEST:
            {
                // Clear the queue and queue an AcquireResourceRequest (event type 4) for the loaded
                // "Districts" resource from pool 5: DWARF's BrnWorldModule.cpp:2237 block calls
                // RequestInterface<4096>::AcquireResource (BrnGameDataRequestQueue.h:289), which
                // ARTIST inlines (asm 0x827D12DC..0x827D1334: the record at sp+0x50 = { queue, 1,
                // 5, the raw zero-extended HashString("Districts") }, AddEvent type 4, size 0x18).
                mReceiverQueue.Clear();
                lpOutput->GetResourceRequestResourceInterface()->AcquireResource(
                    &mReceiverQueue, /*liEventId*/ 1, /*liPoolId*/ 5, "Districts");

                meDistrictMapLoadStage = E_DISTRICT_MAP_ACQUIRE_RESPONSE;
                break;
            }

            case E_DISTRICT_MAP_ACQUIRE_RESPONSE:
            {
                // Wait for the acquire response, then capture the resolved resource handle from
                // the first response event.
                if (mReceiverQueue.GetCount() <= 0)
                {
                    break;
                }
                meDistrictMapLoadStage = E_DISTRICT_MAP_DONE;

                // ⭐ BY-MEMBER HANDLE BIND (2026-08-11, district-map wave). This used to read
                // TWO u32s at a raw payload +24 and widen them into pointers -- the CONSOLE's
                // 32-bit record layout applied to the x64 host, which produces a truncated /
                // garbage handle (the host's response is wider and its handle members are 8-byte
                // pointers, so nothing lives at +24/+28 any more).
                //
                // CONSOLE attestation (pseudocode/asm 0x827D11D8, case 3):
                //   v7 = (count>0) ? mpBuffer + miStartOffset + 8 : 0   // == GetFirstEvent's payload
                //   v8 = v7 + 24;  a1[1541858] = *v8;  a1[1541859] = v8[1];
                // 1541858*4 / 1541859*4 are mDistrictMapResourceHandle.mpResourceMemory /
                // .mpSourceEntry. The record at payload +0x18 IS the AcquireResourceResponse's
                // {mpResourceMemory, mpSourceEntry} pair: PoolModule::DoAcquireResourceRequest
                // @0x828FCD48 builds a 32-byte reply {mpUser@0, miEventId@4, miPoolId@8,
                // mResourceId@16, handle pair@24} and posts it with AddEvent(tag 6, 32). So it is
                // read BY MEMBER off the real response type -- never at the console's literal
                // +0x18/+0x1C, because the host handle pair starts past a wider PoolEvent base.
                // Same idiom as LoadAttribSysVault below, StreetManager::LoadDistrictMap and
                // RaceCarEntityModule::LoadGlobalResources.
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);

                // reinterpret_cast, not static_cast: CgsResource::Events::Event and
                // CgsModule::Event are unrelated roots and the receiver queue hands out the
                // module one. DWARF BrnWorldModule.cpp:2238 (lpAcquireResourceEvent); ARTIST
                // reads the handle pair at +0x18 with no null test (0x827D1394..0x827D13B8).
                const CgsResource::Events::AcquireResourceResponse* lpAcquireResourceEvent =
                    reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);

                mDistrictMapResourceHandle = lpAcquireResourceEvent->GetHandle();
                // DWARF CgsResourceIOEvents.h:816 GetHandle()

                break;
            }

            case E_DISTRICT_MAP_DONE:
            {
                lpOutput->UnlockForWrite();
                return true;
            }

            default:
            {
                CGS_FAIL_AT("Unknown meDistrictMapLoadStage", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2274);
                break;
            }
        }

        // DWARF lists two UnlockForWrite calls: the DONE arm's and this common exit.
        lpOutput->UnlockForWrite();
        return false;
    }

// ============================================================================
// BrnWorld::ShaderLodInfo -- Construct/Update (DWARF BrnShaderLodInfo.h:43/:46;
// the header notes both are the owning world-module TU's work). The X360
// inlines both: Construct's default block inside WorldModule::Construct
// (@0x827CF540, +6175760..+6175804) and Update's broadcast splat at the top of
// WorldModule::GenerateDispatchLists (@0x827D1CE8: v174 = the scalar near
// distance, vspltw lane 0, store to +6175760).
// ============================================================================
namespace BrnWorld
{
void
ShaderLodInfo::Construct()
{
    mMaxBelievableRadius = 1000.0f;
    mfShaderLod1NearDistance = 20.0f;
    mbUseShaderLod = false;
    miEnvMapTechnique = 0;
    miOverrideTechnique = -1;
    mShaderLod1NearDistance = 20.0f;
}

void
ShaderLodInfo::Update()
{
    mShaderLod1NearDistance = mfShaderLod1NearDistance;
}
}   // namespace BrnWorld

// ============================================================================
// Construct  @ 0x827CF540  (DWARF :343 -- Construct(const BrnCpuMonitors&))
//
// Registers the world/physics CPU perf monitors, copies the global CPU-monitor
// handle block, constructs the whole sub-module fleet (X360 virtual-dispatch
// order preserved), then primes the module state. Page ids: 4 == the world
// perf-mon page (KE_WORLD_PERFMON_PAGE), 6 == the physics sub-page.
// ============================================================================
void
WorldModule::Construct( const BrnGame::BrnCpuMonitors& lrCpuMonitors )
{
    CgsModule::ModuleSingleBuffered::Construct();

    mePrepareStage = eWorldPrepareStart;
    meReleaseStage = eWorldReleaseDone;

    {
        using namespace CgsDev;

        miSceneManagerUpdatePM = PerfMonCpu::AddMonitor(
            "Scene manager update", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, true );
        CGS_ASSERT_AT( miSceneManagerUpdatePM >= 0, "miSceneManagerUpdatePM >= 0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 196);

        miSceneManagerQueryPM = PerfMonCpu::AddMonitor(
            "Scene manager queries", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, true );
        CGS_ASSERT_AT( miSceneManagerQueryPM >= 0, "miSceneManagerQueryPM >= 0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 198);

        miSceneManagerFrustumPM = -1;

        miCrashModuleUpdatePM = PerfMonCpu::AddMonitor(
            "Crash module update", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, true );
        CGS_ASSERT_AT( miCrashModuleUpdatePM >= 0, "miCrashModuleUpdatePM >= 0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 202);

        miAIModuleUpdatePM = PerfMonCpu::AddMonitor(
            "AI module update", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, true );
        CGS_ASSERT_AT( miAIModuleUpdatePM >= 0, "miAIModuleUpdatePM >= 0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 205);

        miPhysicsSummaryPM = PerfMonCpu::AddMonitor(
            "Total Physics", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        miPhysicsBridgesPM = PerfMonCpu::AddMonitor(
            "  Physics Bridges", static_cast<PerfMonCpuPage>( 6 ), false, 0.1f, true );
        miSceneModuleUpdateContactsPM = PerfMonCpu::AddMonitor(
            "  Scene upd contacts & tricache", static_cast<PerfMonCpuPage>( 6 ), false, 10.0f, true );
        miPhysicsModuleGenerateSceneQueriesPM = PerfMonCpu::AddMonitor(
            "  Physics gen scene queries", static_cast<PerfMonCpuPage>( 6 ), false, 10.0f, true );
        miPhysicsModulePreSceneUpdatePM = PerfMonCpu::AddMonitor(
            "  Physics pre scene update", static_cast<PerfMonCpuPage>( 6 ), false, 10.0f, true );
        miPhysicsNetworkCatchupPM = PerfMonCpu::AddMonitor(
            "  Network Catchup", static_cast<PerfMonCpuPage>( 6 ), false, 10.0f, true );

        miPhysicsPropSummaryPM = PerfMonCpu::AddMonitor(
            "  Total Prop Entity Module", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        miPhysicsPropBridgePM = PerfMonCpu::AddMonitor(
            "    Prop Bridges", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        miPhysicsPropPreSceneUpdatePM = PerfMonCpu::AddMonitor(
            "    Prop PreScene Update", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        mPropEntityModule.ConstructPreScenePerfMonitors();
        miPhysicsPropPrePhysicsUpdatePM = PerfMonCpu::AddMonitor(
            "    Prop PrePhysics Update", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        miPhysicsPropPostPhysicsUpdatePM = PerfMonCpu::AddMonitor(
            "    Prop PostPhysics Update", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        mPropEntityModule.ConstructPostPhysicsPerfMonitors();
        miPhysicsPropPostScenePM = PerfMonCpu::AddMonitor(
            "    Prop PostScene Update", static_cast<PerfMonCpuPage>( 6 ), false, 20.0f, true );
        miPhysicsModuleUpdatePM = PerfMonCpu::AddMonitor(
            "  Total Physics update", static_cast<PerfMonCpuPage>( 6 ), false, 10.0f, true );

        miWorldModuleDataDumpPM = PerfMonCpu::AddMonitor(
            "File systemd dump update", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, true );
        CGS_ASSERT_AT( miWorldModuleDataDumpPM >= 0, "miWorldModuleDataDumpPM >= 0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 225);

        miRaceCarSceneModuleQueriesTrace = 0;
        miTrafficSceneModuleQueriesTrace = 0;
        miWorldSceneModuleQueriesTrace = 0;
        miPropSceneModuleQueriesTrace = 0;
        miTriggerSceneModuleQueriesTrace = 0;
        miSceneContactsQueriesTrace = 0;
        miSceneUpdateTrace = 0;

        miSceneManagerFrustumTestPM = PerfMonCpu::AddMonitor(
            "Scene manager frustum tests", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miSceneManagerFrustumTestStartJobsPM = PerfMonCpu::AddMonitor(
            "  Start Frustum Test Jobs", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miSceneManagerFrustumTestWaitOnJobsPM = PerfMonCpu::AddMonitor(
            "  Wait on Frustum Test Jobs", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miGenerateDispatchListsPM = PerfMonCpu::AddMonitor(
            "WorldGenerateDispatchLists", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miFrustumTestFilterPM = PerfMonCpu::AddMonitor(
            "FrustumTestFilter", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miPropGenerateDispListClearPM = PerfMonCpu::AddMonitor(
            "Generate Prop Dist List", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miTrafficGenerateDispListClearPM = PerfMonCpu::AddMonitor(
            "Generate Traffic Dist List", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
        miRaceCarGenerateDispListClearPM = PerfMonCpu::AddMonitor(
            "Generate RaceCar Dist List", static_cast<PerfMonCpuPage>( 4 ), false, 10.0f, false );
    }

    mGlobalCpuMonitors = lrCpuMonitors;   // X360: 160-byte copy @ +6167576

    // The fleet, in the X360 virtual-dispatch order.
    mSceneModule.Construct();
    mPhysicsModule.Construct();
    mRaceCarEntityModule.Construct();
    mTrafficEntityModule.Construct();
    mWorldEntityModule.Construct();
    mPropEntityModule.Construct();
    mTriggerEntityModule.Construct();
    mAIModule.Construct();
    mCrashModule.Construct();

    mEnvironmentMap.Construct();
    mEnvironmentManager.Construct();
    mShadowMap.Construct();
    mDebugComponent.Construct( this );

    mbResourcesLoaded = false;
    meResourceState = eResourceAcquireStateNotStarted;

    mReceiverQueue.Construct();

    meVaultResourceStage = E_RESOURCESTAGE_START;
    meDistrictMapLoadStage = E_DISTRICT_MAP_LOAD_REQUEST;

    mfLocalPlayerActiveRaceCarSpeed = 0.0f;
    meLocalPlayerActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>( -1 );

    // The X360 walks the slots with the BurnoutConstants.h:39 enum-bound assert (operator++).
    for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
          leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
          leActiveRaceCarIndex++ )
    {
        maeCarControls[ leActiveRaceCarIndex ] = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
    }

    mbDEBUGPlayerCarAlwaysUnderAIControl = false;   // X360 +6167312 (int store 0)
    mnDEBUGKBToStoreEachFrame = 32;                 // X360 +6167316
    mbStoreKBEachFrame = false;                     // X360 +6167320
    mbRenderFirstEnvMapFaces = true;                // X360 +6167327
    // ⚠ READ THIS BEFORE COSTING THE ENV-MAP PASS. mb30hzEnvironmentMap ships FALSE and
    // NOTHING else in the image writes it (grep below), so GenerateFrustumQueries'
    // schedule at :3482 takes the `!mb30hzEnvironmentMap` arm EVERY frame and all SIX
    // faces refresh every frame -- the "three faces per frame at 30 Hz" half-schedule is
    // the OFF-by-default debug path, not the shipped one.
    //   $ grep -n "mb30hzEnvironmentMap" b5-decomp/src/GameSource/World/BrnWorldModule.cpp
    //   520:    mb30hzEnvironmentMap = false;                   // X360 +6167328
    //   3482:    if ( !mb30hzEnvironmentMap || mbFirstRenderFrame )
    mb30hzEnvironmentMap = false;                   // X360 +6167328
    mbFirstRenderFrame = true;                      // X360 +6167329
    mbForceOnlyBackdrops = false;                   // X360 +6167330
    mbRenderBackdrops = true;                       // X360 +6167331
    mfCarKeyLightMultiplier = 1.175f;               // X360 +6167332
    mfCarAmbientLightMultiplier = 1.175f;           // X360 +6167336

    // The shader-LOD policy defaults (X360 +6175760..+6175804: the inlined
    // ShaderLodInfo::Construct default block -- near-distance 20 and radius 1000 splats, near distance
    // 20.0, env-map technique 0, override -1, shader LOD off). The span is
    // mShaderLodInfo (DWARF pins it at +6175760); mLastCameraInput (+6167744)
    // is NOT touched by the X360 Construct.
    mShaderLodInfo.Construct();

    mbIsInJunkyard = false;                         // X360 +6175808

    { mbIsNewModule = true; }
}

// ============================================================================
// Destruct  @ 0x827BD0F0  (the this-only virtual slot)
//
// The X360 destructs EIGHT sub-modules (no crash-module destruct), clears the
// receiver queue and tears down the environment map.
// ============================================================================
void
WorldModule::Destruct()
{
    CgsModule::ModuleSingleBuffered::Destruct();

    mAIModule.Destruct();
    mRaceCarEntityModule.Destruct();
    mTrafficEntityModule.Destruct();
    mWorldEntityModule.Destruct();
    mPropEntityModule.Destruct();
    mTriggerEntityModule.Destruct();
    mPhysicsModule.Destruct();
    mSceneModule.Destruct();

    mReceiverQueue.Clear();

    mEnvironmentMap.Destruct();
}

// ============================================================================
// ExternalSceneQueriesUpdate  @ 0x827B06C8
// ============================================================================
// A pointer-adjusting tail-jump onto the scene module's virtual slot 17
// (SceneManagerModule::ProcessSceneQueries, `virtual` in DWARF), so the target
// receives the caller's first four arguments verbatim. The fifth (the frame
// update set) is not consumed by the target and stops here.
void
WorldModule::ExternalSceneQueriesUpdate(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpQueryInput,
    CgsSceneManager::SceneManagerIO::OutputBuffer* lpQueryOutput,
    BrnUpdateSet /*lUpdateSet*/ )
{
    mSceneModule.ProcessSceneQueries( lpInputBufferStack, lpOutputBufferStack,
                                      lpQueryInput, lpQueryOutput );
}

// ============================================================================
// UpdatePhysicsNetworkCatchup  @ 0x827B06E0
// ============================================================================
void
WorldModule::UpdatePhysicsNetworkCatchup(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    const BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
    const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
    BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT( lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2305 );     // :2305
    CGS_ASSERT_AT( lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2306 );   // :2306
    CGS_ASSERT_AT( lpPhysicsModuleOutputBuffer != 0, "lpPhysicsModuleOutputBuffer != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2307 ); // :2307

    // X360: PhysicsModule::UpdateNetworkCatchup(this + 1561376, a4, a6) -- the
    // physics INPUT buffer and the frame update set (the output buffer is only
    // null-checked here).
    mPhysicsModule.UpdateNetworkCatchup( lpPhysicsModuleInputBuffer, lUpdateSet );
}

// ============================================================================
// LoadAttribSysVault  @ 0x827D3D08
//
// The AttribSys world-vault streaming machine (meVaultResourceStage):
//   START            -> LoadBundle "WorldVault.bin" (event id 1, pool 7)
//   LOADING_VAULT    -> on reply, acquire "WorldVault" (type-4 request; untagged
//                       hash id + pool 7 in the miPoolId field)
//   ACQUIRING_VAULT  -> on reply, capture the resource handle + register the
//                       vault with the AttribSys request pipe
//   REGISTERING_VAULT-> on reply, done
// ============================================================================
bool
WorldModule::LoadAttribSysVault( BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    lpOutput->LockForWrite();
    CGS_ASSERT_AT( lpOutput, "lpOutput", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2110);

    switch ( meVaultResourceStage )
    {
        case E_RESOURCESTAGE_START:
        {
            lpOutput->GetResourceRequestResourceInterface()->LoadBundle(
                &mReceiverQueue, 1, 7, "WorldVault.bin", false );
            meVaultResourceStage = E_RESOURCESTAGE_LOADING_VAULT;
        }
        // fall through

        case E_RESOURCESTAGE_LOADING_VAULT:
        {
            if ( mReceiverQueue.GetLength() <= 0 )
            {
                break;
            }

            // DWARF BrnWorldModule.cpp:2134 calls RequestInterface<4096>::AcquireResource
            // (BrnGameDataRequestQueue.h:289), which ARTIST inlines (asm 0x827D3DD4..0x827D3E1C:
            // GetResourceRequestInterface first, then the record at sp+0x50 = { queue, 1, 7, the
            // raw zero-extended HashString("WorldVault") } and AddEvent type 4, size 0x18).
            lpOutput->GetResourceRequestResourceInterface()->AcquireResource(
                &mReceiverQueue, /*liEventId*/ 1, /*liPoolId*/ 7, "WorldVault" );

            mReceiverQueue.Clear();
            meVaultResourceStage = E_RESOURCESTAGE_ACQUIRING_VAULT;
            break;
        }

        case E_RESOURCESTAGE_ACQUIRING_VAULT:
        {
            if ( mReceiverQueue.GetLength() <= 0 )
            {
                break;
            }

            const CgsModule::Event* lpEventData = 0;
            s32 liSize = 0;
            mReceiverQueue.GetFirstEvent( &lpEventData, &liSize );

            const CgsResource::Events::AcquireResourceResponse* lpResponse =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>( lpEventData );

            mAttribSysVaultResourceHandle = lpResponse->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()

            // X360 @0x827D3F04-ish: RegisterVault(iface, &mReceiverQueue, handle,
            // r7 = 1 (miEventId), r8 = 0 (E_VAULT_TYPE_RESIDENT)) -- the push helper
            // @0x8229D6C8 stores r7 @+12 (miEventId) and r8 @+16 (meVaultType).
            lpOutput->GetAttribSysVaultRequestInterface()->RegisterVault(
                &mReceiverQueue, mAttribSysVaultResourceHandle,
                /*liEventId*/ 1, CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT );

            mReceiverQueue.Clear();
            meVaultResourceStage = E_RESOURCESTAGE_REGISTERING_VAULT;
            break;
        }

        case E_RESOURCESTAGE_REGISTERING_VAULT:
        {
            if ( mReceiverQueue.GetLength() <= 0 )
            {
                // Waiting for the AttribSysModule's type-3 RegisterVault reply (posted by
                // AttribSysModule::RegisterVault @0x8280EBF0 straight to this receiver
                // queue; the request rode the world output's attrib interface ->
                // LoadWorldModule's Append<2048> into the GameData input -> the GameData
                // pump's "Attrib" module input). Same wait shape as the X360.
                break;
            }

            mReceiverQueue.Clear();
            meVaultResourceStage = E_RESOURCESTAGE_DONE;
            break;
        }

        case E_RESOURCESTAGE_DONE:
        {
            lpOutput->UnlockForWrite();
            return true;
        }

        default:
            break;
    }

    lpOutput->UnlockForWrite();
    return false;
}

// ============================================================================
// Prepare  @ 0x827D53B0
//
// The 15-stage world prepare chain (resumable; false = call again next frame):
//   MODULE -> RESOURCES (vault + district map) -> SCENE (allocators + culling
//   table + one scene tick) -> PHYSICS -> ENVIRONMENT MANAGER -> RACE CAR ->
//   TRAFFIC -> WORLD ENTITY (starts the world streaming) -> PROP -> TRIGGER ->
//   AI -> CRASH -> ENV-MAP CAMERAS -> DEBUG -> DONE.
// Every fail path bridges the sub-module's staged resource requests into the
// world output buffer before returning false, exactly as the X360 does.
// ============================================================================
bool
WorldModule::Prepare( CgsModule::IOBufferStack* lpInputBufferStack,
                      CgsModule::IOBufferStack* lpOutputBufferStack,
                      BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer,
                      BrnResource::GameDataIO::AllocatorList* lpAllocatorList )
{
    switch ( mePrepareStage )
    {
        // ARTIST's jump table has a separate entry for the START stage: 0x827D5474 stores the
        // stage word 0, then falls into the MODULE body (0x827D5478).
        case eWorldPrepareStart:
        {
            mePrepareStage = eWorldPrepareStart;
        }
        // fall through

        case eWorldPrepareModule:
        {
            mePrepareStage = eWorldPrepareModule;

            if ( !CgsModule::ModuleSingleBuffered::Prepare() )
            {
                return false;
            }

            mbResourcesLoaded = false;
            meResourceState = eResourceAcquireStateNotStarted;
            mReceiverQueue.Clear();
            mLastCameraInput.Clear();
        }
        // fall through

        case eWorldPrepareResources:
        {
            mePrepareStage = eWorldPrepareResources;

            if ( !LoadAttribSysVault( lpUpdateOutputBuffer ) ||
                 !LoadDistrictMap( lpUpdateOutputBuffer ) )
            {
                return false;
            }
        }
        // fall through

        case eWorldPrepareSceneModule:
        {
            mePrepareStage = eWorldPrepareSceneModule;

            // The world spatial partition (X360 literal block).
            CgsSceneManager::SpatialPartitionConstructParams lParams;
            lParams.meType     = static_cast<CgsSceneManager::ESpatialPartitionType>( 1 );
            lParams.muDepth    = 3;
            lParams.mCentrePos = Vector3( 0.0f, 0.0f, 0.0f );   // DWARF :396 calls Vector3::Vector3
            lParams.mfBaseSize = 11000.0f;
            lParams.mfLooseness = 0.30000001f;
            lParams.muAdaptiveNodeSplitThreshold = 32;
            lParams.muAdaptiveMaxDepth           = 10;

            rw::IResourceAllocator* lpSceneAllocator =
                lpAllocatorList->GetRWLinearResourceAllocator( 49 );
            CGS_ASSERT_AT( lpSceneAllocator, "lpSceneAllocator", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 415);

            rw::IResourceAllocator* lpPhysicsAllocator =
                lpAllocatorList->GetRWLinearResourceAllocator( 23 );
            CGS_ASSERT_AT( lpPhysicsAllocator, "lpPhysicsAllocator", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 420);

            CgsMemory::LinearMalloc* lpTriangleCollisionAllocator =
                lpAllocatorList->GetLinearAllocator( 61 );
            CGS_ASSERT_AT( lpTriangleCollisionAllocator, "lpTriangleCollisionAllocator", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 424);

            if ( !mSceneModule.Prepare( &lParams, lpSceneAllocator, lpPhysicsAllocator,
                                        lpTriangleCollisionAllocator ) )
            {
                return false;
            }

            // Prime the culling-group table with one scene tick.
            CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInput = 0;
            CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutput = 0;
            lpInputBufferStack->CreateIOBuffer( &lpSceneInput, "Scene" );
            lpOutputBufferStack->CreateIOBuffer( &lpSceneOutput, "Scene" );
            // (CreateIOBuffer<T> runs each buffer's own Construct after the stack alloc,
            //  exactly as the X360 instantiations do -- no hand Construct needed here.)

            // DWARF :429 lists no interface local: every call re-fetches the interface.
            lpSceneInput->LockForWrite();
            lpSceneInput->GetInSceneUpdateInterface()->ClearCullingTable( 1 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 7, 1, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 7, 6, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 7, 5, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 7, 3, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 8, 1, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 8, 6, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 8, 5, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 8, 3, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 7, 9, 0 );
            lpSceneInput->GetInSceneUpdateInterface()->SetCullingGroupPair( 8, 9, 0 );
            lpSceneInput->UnlockForWrite();

            mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                 lpSceneInput, lpSceneOutput, true );

            lpOutputBufferStack->DestroyIOBuffer( &lpSceneOutput );
            lpInputBufferStack->DestroyIOBuffer( &lpSceneInput );
        }
        // fall through

        case eWorldPreparePhysicsModule:
        {
            mePrepareStage = eWorldPreparePhysicsModule;

            CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInput = 0;
            CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutput = 0;
            lpInputBufferStack->CreateIOBuffer( &lpSceneInput, "Scene" );
            lpOutputBufferStack->CreateIOBuffer( &lpSceneOutput, "Scene" );

            lpSceneInput->LockForWrite();
            const bool lbPhysicsPrepared = mPhysicsModule.Prepare(
                lpInputBufferStack, lpOutputBufferStack, lpSceneInput, lpAllocatorList );
            lpSceneInput->UnlockForWrite();

            mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                 lpSceneInput, lpSceneOutput, true );

            lpOutputBufferStack->DestroyIOBuffer( &lpSceneOutput );
            lpInputBufferStack->DestroyIOBuffer( &lpSceneInput );

            if ( !lbPhysicsPrepared )
            {
                return false;
            }
        }
        // fall through

        case eWorldPrepareEnvironmentManager:
        {
            meVaultResourceStage = E_RESOURCESTAGE_LOADING_VAULT;   // X360 +560 = 1
            mePrepareStage = eWorldPrepareEnvironmentManager;

            if ( !mEnvironmentManager.Prepare( lpUpdateOutputBuffer ) )
            {
                return false;
            }

            // The environment-settings debug component rides the sky slot
            // (X360 @0x827D5880: Construct against the environment manager).
            mSkyDebugComponent.Construct( &mEnvironmentManager );
            mSkyDebugComponent.Register();
        }
        // fall through

        case eWorldPrepareRaceCarEntityModule:
        {
            mePrepareStage = eWorldPrepareRaceCarEntityModule;

            RaceCarEntityModuleIO::OutputBuffer_Prepare* lpRaceCarOutput = 0;
            lpOutputBufferStack->CreateIOBuffer( &lpRaceCarOutput, "RaceCar" );
            // (CreateIOBuffer<T> ran OutputBuffer_Prepare::Construct -- X360 instantiation
            //  @0x827B5BA0. FLAG: the PC body is still a minimal slice, and its module
            //  Prepare is boot-gated.)

            if ( !mRaceCarEntityModule.Prepare( lpRaceCarOutput, mDistrictMapResourceHandle ) )
            {
                CgsModule::LockBuffersForIO( lpUpdateOutputBuffer, lpRaceCarOutput );
                BridgeRaceCarResourceRequestsToOutput_Prepare(
                    lpUpdateOutputBuffer, lpRaceCarOutput );
                CgsModule::UnlockBuffersForIO( lpUpdateOutputBuffer, lpRaceCarOutput );
                lpOutputBufferStack->DestroyIOBuffer( &lpRaceCarOutput );
                return false;
            }

            lpOutputBufferStack->DestroyIOBuffer( &lpRaceCarOutput );
        }
        // fall through

        case eWorldPrepareTrafficEntityModule:
        {
            mePrepareStage = eWorldPrepareTrafficEntityModule;

            BrnTraffic::BrnTrafficIO::OutputBuffer_Prepare* lpTrafficOutput = 0;
            lpOutputBufferStack->CreateIOBuffer( &lpTrafficOutput, "Traffic" );

            if ( !mTrafficEntityModule.Prepare( lpTrafficOutput ) )
            {
                CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInput = 0;
                CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutput = 0;
                lpInputBufferStack->CreateIOBuffer( &lpSceneInput, "Scene" );
                lpOutputBufferStack->CreateIOBuffer( &lpSceneOutput, "Scene" );

                CgsModule::LockBuffersForIO( lpSceneInput, lpTrafficOutput );
                BridgeTrafficModuleToSceneModule_Prepare(
                    lpSceneInput, lpTrafficOutput );
                CgsModule::UnlockBuffersForIO( lpSceneInput, lpTrafficOutput );

                mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                     lpSceneInput, lpSceneOutput, true );

                lpOutputBufferStack->DestroyIOBuffer( &lpSceneOutput );
                lpInputBufferStack->DestroyIOBuffer( &lpSceneInput );

                CgsModule::LockBuffersForIO( lpUpdateOutputBuffer, lpTrafficOutput );
                BridgeTrafficResourceRequestsToOutput(
                    lpUpdateOutputBuffer, lpTrafficOutput );
                CgsModule::UnlockBuffersForIO( lpUpdateOutputBuffer, lpTrafficOutput );

                lpOutputBufferStack->DestroyIOBuffer( &lpTrafficOutput );
                return false;
            }

            lpOutputBufferStack->DestroyIOBuffer( &lpTrafficOutput );
        }
        // fall through

        case eWorldPrepareWorldEntityModule:
        {
            mePrepareStage = eWorldPrepareWorldEntityModule;

            // DWARF BrnWorldModule.cpp:660..:662: three IOHelper locals (ctor / dtor carry
            // CgsModuleIOHelper.h:52 / :57's asserts); the helpers' destructors run on both exits.
            CgsModule::IOHelper<WorldEntityIO::OutputBuffer_Prepare> lpWorldModuleOutputBuffer(
                lpOutputBufferStack, "WorldEntityPrepare" );
            CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Update> lpSceneInputBuffer_Update(
                lpInputBufferStack, "Scene" );
            CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneOutputBuffer(
                lpOutputBufferStack, "Scene" );

            if ( !mWorldEntityModule.Prepare( lpWorldModuleOutputBuffer ) )
            {
                CgsModule::LockBuffersForIO( lpUpdateOutputBuffer, lpWorldModuleOutputBuffer );
                BridgeWorldResourceRequestsToOutput_Prepare(
                    lpUpdateOutputBuffer, lpWorldModuleOutputBuffer );
                CgsModule::UnlockBuffersForIO( lpUpdateOutputBuffer, lpWorldModuleOutputBuffer );

                CgsModule::LockBuffersForIO( lpSceneInputBuffer_Update, lpWorldModuleOutputBuffer );
                // The world-entity output is the SOURCE of this bracket, i.e. READ-locked,
                // so the read has to go through the CONST twin (0x827BBBA8, bit 4) --
                // the non-const one (0x827BBC50, bit 3) asserts the WRITE lock.
                {
                    const WorldEntityIO::OutputBuffer_Prepare* lpWorldEntityRead = lpWorldModuleOutputBuffer;
                    lpSceneInputBuffer_Update->GetInSceneUpdateInterface()->Append(
                        *lpWorldEntityRead->GetSceneInputInterface() );
                }
                CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Update, lpWorldModuleOutputBuffer );

                mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                     lpSceneInputBuffer_Update, lpSceneOutputBuffer, true );

                return false;
            }

            // Breaker @0x827D5B60..0x827D5B70: r3 = this->mPhysicsModule.mVehicleManager,
            // r4 = qword_8300E9B8 (StringToKey("340654")). The old PC call targeted an
            // invented no-argument stub, leaving gbReadSurfaceProperties false.
            mPhysicsModule.mVehicleManager.ReadSurfaceProperties(gs_uSurfaceListKey);
        }
        // fall through

        case eWorldPreparePropEntityModule:
        {
            mePrepareStage = eWorldPreparePropEntityModule;

            rw::IResourceAllocator* lpPhysicsAllocator =
                lpAllocatorList->GetRWLinearResourceAllocator( 23 );
            CGS_ASSERT_AT( lpPhysicsAllocator, "lpPhysicsAllocator", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 705);

            PropEntityIO::OutputBuffer_Prepare* lpPropOutput = 0;
            lpOutputBufferStack->CreateIOBuffer( &lpPropOutput, "Prop" );
            // (CreateIOBuffer<T> itself runs PropEntityIO::OutputBuffer_Prepare::Construct
            //  @0x822EFC58 -- X360 instantiation @0x827B5D48. That Construct sets the base
            //  status byte itself (`stb 1, 0(this)` is its first instruction), so no hand
            //  IOBuffer::Construct belongs here either.)

            CgsModule::LockBuffersForIO( lpPropOutput );
            if ( !mPropEntityModule.Prepare( lpPropOutput, lpPhysicsAllocator ) )
            {
                CgsModule::UnlockBuffersForIO( lpPropOutput );
                CgsModule::LockBuffersForIO( lpUpdateOutputBuffer, lpPropOutput );
                BridgePropResourceRequestsToOutput_Prepare(
                    lpUpdateOutputBuffer, lpPropOutput );
                CgsModule::UnlockBuffersForIO( lpUpdateOutputBuffer, lpPropOutput );
                lpOutputBufferStack->DestroyIOBuffer( &lpPropOutput );
                return false;
            }
            CgsModule::UnlockBuffersForIO( lpPropOutput );

            {
                // DWARF :733 / :734: IOHelper locals.
                CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Update> lpSceneInputBuffer(
                    lpInputBufferStack, "Scene" );
                CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneOutputBuffer(
                    lpOutputBufferStack, "Scene" );

                CgsModule::LockBuffersForIO( lpSceneInputBuffer, lpPropOutput );
                BridgePropModuleToSceneModule_Prepare(
                    lpSceneInputBuffer, lpPropOutput );
                CgsModule::UnlockBuffersForIO( lpSceneInputBuffer, lpPropOutput );

                mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                     lpSceneInputBuffer, lpSceneOutputBuffer, true );
            }

            {
                BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsInput = 0;
                lpInputBufferStack->CreateIOBuffer( &lpPhysicsInput, "Physics" );

                CgsModule::LockBuffersForIO( lpPhysicsInput, lpPropOutput );
                BridgePropModuleToPhysicsModule_Prepare(
                    lpPhysicsInput, lpPropOutput );
                CgsModule::UnlockBuffersForIO( lpPhysicsInput, lpPropOutput );

                mPhysicsModule.PropPrepareTypes( lpPhysicsInput );

                lpInputBufferStack->DestroyIOBuffer( &lpPhysicsInput );
            }

            lpOutputBufferStack->DestroyIOBuffer( &lpPropOutput );
        }
        // fall through

        case eWorldPrepareTriggerEntityModule:
        {
            mePrepareStage = eWorldPrepareTriggerEntityModule;

            if ( !mTriggerEntityModule.Prepare() )
            {
                return false;
            }
        }
        // fall through

        case eWorldPrepareAI:
        {
            mePrepareStage = eWorldPrepareAI;

            BrnAI::AIModuleIO::OutputBuffer* lpAIOutput;   // DWARF :790 lpAIOutputBuffer: no initialiser (ARTIST stores no zero)
            lpOutputBufferStack->CreateIOBuffer( &lpAIOutput, "AI" );
            CGS_ASSERT_AT( lpAIOutput, "lpAIOutputBuffer", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 801);

            if ( !mAIModule.Prepare( lpAllocatorList, lpAIOutput ) )
            {
                lpUpdateOutputBuffer->LockForWrite();
                lpAIOutput->LockForRead();
                BridgeAIModuleToOutput( lpUpdateOutputBuffer, lpAIOutput );
                lpAIOutput->UnlockForRead();
                lpUpdateOutputBuffer->UnlockForWrite();
                lpOutputBufferStack->DestroyIOBuffer( &lpAIOutput );
                return false;
            }

            lpOutputBufferStack->DestroyIOBuffer( &lpAIOutput );
        }
        // fall through

        case eWorldPrepareCrashModule:
        {
            mePrepareStage = eWorldPrepareCrashModule;

            // ⭐ GATE RETIRED 2026-08-25 (crash exit). The gate's own text named the defect and it
            // was read as a reason to skip: "the call resolves to the BASE
            // ModuleSingleBuffered::Prepare". It did -- because BrnCrashModule.h declared NO
            // lifecycle at all, so `mCrashModule.Construct()` at line 505 also bound to the base
            // and the module's tunables never left zero (mbClearUpEnabled == 0 alone made the
            // crash countdown unreachable). BrnCrashModule_Lifecycle.cpp lands the real
            // Construct/Prepare/Release/Reset; Construct sets Module::mbIsNewModule, which is what
            // makes every data-structure arm of the base Prepare skip itself. Skipping Prepare was
            // never the fix -- landing Construct is.
            if ( !mCrashModule.Prepare() )
            {
                return false;
            }
        }
        // fall through

        case eWorldPrepareEnvmapCameras:
        {
            mePrepareStage = eWorldPrepareEnvmapCameras;

            mEnvironmentMap.Prepare();
        }
        // fall through

        case eWorldPrepareDebug:
        {
            mDebugComponent.Register();
        }
        // fall through

        case eWorldPrepareDone:
        {
            mePrepareStage = eWorldPrepareDone;

            meLocalPlayerActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>( -1 );
            mfLocalPlayerActiveRaceCarSpeed = 0.0f;

            // DWARF :851 (EActiveRaceCarIndex leActiveRaceCarIndex, advanced by operator++).
            for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                  leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                  leActiveRaceCarIndex++ )
            {
                maeCarControls[ leActiveRaceCarIndex ] = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
            }

            meReleaseStage = eWorldReleaseStart;
            mbIsInJunkyard = false;   // X360 +6175808

            return true;
        }

        default:
        {
            CGS_ASSERT_AT( false, "0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 876);
        }
        break;
    }

    return false;
}

// ============================================================================
// PrepareWorldCollision  @ 0x827C9478
//
// One frame of the WORLD COLLISION prepare -- the scripted load's stage 7. Same
// shape as Prepare's eWorldPrepareWorldEntityModule stage, but driving
// WorldEntityModule::PrepareWorldCollision instead of ::Prepare: create the
// world-entity prepare output + the scene IO pair, run one step of the collision
// prepare under the world-entity buffer's own write lock, and -- while it reports
// "still working" -- bridge the staged resource requests out to the caller's
// update output and push the staged scene requests through the scene manager.
//
// Returns the sub-module's own answer: TRUE == the whole world collision is
// prepared. (LoadingScriptedState::LoadWorldCollision inverts nothing -- it takes
// the true arm to fire EffectsModule::PostWorldPreparePrepare, and the false arm
// to forward the requests, so a "false" here means "call me again next frame".)
//
// ⚠️ Two lock brackets, three accessors, and the console picks a DIFFERENT overload
// in each: under its own LockForWrite it takes the NON-CONST scene-input accessor
// (0x827BBC50, bit 3) and the NON-CONST request accessor (0x822BA180); under the
// LockBuffersForIO read bracket it takes the CONST scene-input accessor
// (0x827BBBA8, bit 4). Getting that wrong is what cost the previous wave 927
// asserts on the sibling scene-manager pair.
// ============================================================================
bool
WorldModule::PrepareWorldCollision( CgsModule::IOBufferStack* lpInputBufferStack,
                                    CgsModule::IOBufferStack* lpOutputBufferStack,
                                    BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    // DWARF BrnWorldModule.cpp:893..:895: three IOHelper locals; the helper's constructor asserts
    // the CreateIOBuffer result (CgsModuleIOHelper.h:52) and its destructor the DestroyIOBuffer
    // result (:57), which is where ARTIST's `li r5, 0x34` / `0x39` asserts come from.
    CgsModule::IOHelper<WorldEntityIO::OutputBuffer_Prepare> lpWorldModuleOutputBuffer(
        lpOutputBufferStack, "WorldEntityPrepare" );
    CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Update> lpSceneInputBuffer_Update(
        lpInputBufferStack, "Scene" );
    CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneOutputBuffer(
        lpOutputBufferStack, "Scene" );

    lpWorldModuleOutputBuffer->LockForWrite();
    // Both accessors are reached through the NON-CONST overloads: this buffer is WRITE-locked
    // here. DWARF lists no locals for them (only :893..:897), so they are call arguments.
    bool lbResult =
        mWorldEntityModule.PrepareWorldCollision( lpWorldModuleOutputBuffer->GetResourceRequestInterface(),
                                                  lpWorldModuleOutputBuffer->GetSceneInputInterface(), true );
    lpWorldModuleOutputBuffer->UnlockForWrite();

    if ( !lbResult )
    {
        CgsModule::LockBuffersForIO( lpOutput, lpWorldModuleOutputBuffer );
        BridgeWorldResourceRequestsToOutput_Prepare(
            lpOutput, lpWorldModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpOutput, lpWorldModuleOutputBuffer );

        CgsModule::LockBuffersForIO( lpSceneInputBuffer_Update, lpWorldModuleOutputBuffer );
        {
            // READ-locked here -> the CONST twin (0x827BBBA8).
            const WorldEntityIO::OutputBuffer_Prepare* lpWorldEntityRead = lpWorldModuleOutputBuffer;
            lpSceneInputBuffer_Update->GetInSceneUpdateInterface()->Append(
                *lpWorldEntityRead->GetSceneInputInterface() );
        }
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Update, lpWorldModuleOutputBuffer );

        // The X360 reaches this through the module's vtable +0x40 on this + 2002304
        // (== &mSceneModule); named here, same as Prepare's WORLDENTITY stage.
        mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                                  lpSceneInputBuffer_Update, lpSceneOutputBuffer, true );
    }

    return lbResult;
}

// ============================================================================
// Release  @ 0x827BCE58  (virtual slot 18; the two IO arguments are unused)
//
// The 13-stage release chain (reverse of Prepare). Each sub-module releases
// through its own resumable Release; the environment manager is nudged by
// stamping its leading stage pair (the X360 inline), and the DONE stage rewinds
// mePrepareStage for the next prepare cycle.
// ============================================================================
bool
WorldModule::Release( CgsModule::IOBufferStack*, BrnWorldIO::UpdateOutputBuffer* )
{
    switch ( meReleaseStage )
    {
        // Same as Prepare: the START stage is its own jump-table entry (0x827BCECC stores 0 and
        // falls into the CRASH MODULE body at 0x827BCED0).
        case eWorldReleaseStart:
        {
            meReleaseStage = eWorldReleaseStart;
        }
        // fall through

        case eWorldReleaseCrashModule:
        {
            meReleaseStage = eWorldReleaseCrashModule;
            if ( !mCrashModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseAI:
        {
            meReleaseStage = eWorldReleaseAI;
            if ( !mAIModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseTriggerEntityModule:
        {
            meReleaseStage = eWorldReleaseTriggerEntityModule;
            if ( !mTriggerEntityModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleasePropEntityModule:
        {
            meReleaseStage = eWorldReleasePropEntityModule;
            if ( !mPropEntityModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseWorldEntityModule:
        {
            meReleaseStage = eWorldReleaseWorldEntityModule;
            if ( !mWorldEntityModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseTrafficEntityModule:
        {
            meReleaseStage = eWorldReleaseTrafficEntityModule;
            if ( !mTrafficEntityModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseRaceCarEntityModule:
        {
            meReleaseStage = eWorldReleaseRaceCarEntityModule;
            if ( !mRaceCarEntityModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseEnvironmentManager:
        {
            meReleaseStage = eWorldReleaseEnvironmentManager;
            // DWARF BrnEnvironmentManager.h:94; PS3 0xA4C844 tests it like the other modules'
            // Release. ARTIST's unity inlines the body (stamping {0, 1}) and folds the test.
            if ( !mEnvironmentManager.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleasePhysicsModule:
        {
            meReleaseStage = eWorldReleasePhysicsModule;
            if ( !mPhysicsModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseSceneModule:
        {
            meReleaseStage = eWorldReleaseSceneModule;
            if ( !mSceneModule.Release() )
            {
                return false;
            }
        }
        // fall through

        case eWorldReleaseEnvmapCameras:
        {
            meReleaseStage = eWorldReleaseEnvmapCameras;
            mEnvironmentMap.Release();
        }
        // fall through

        case eWorldReleaseModule:
        {
            meReleaseStage = eWorldReleaseModule;
            if ( !CgsModule::ModuleSingleBuffered::Release() )
            {
                return false;
            }
            mReceiverQueue.Clear();
        }
        // fall through

        case eWorldReleaseDone:
        {
            mePrepareStage = eWorldPrepareStart;
            meReleaseStage = eWorldReleaseDone;
            return true;
        }

        default:
        {
            CGS_FAIL_AT( "0", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 1101 );   // X360 cpp:1101 (0x827BD0C0)
        }
        break;
    }

    return false;
}

// ============================================================================
// HandleGameActions  @ 0x827C44D8
//
// Drains the world GameAction queue, then bridges the frame's actions into the
// physics and traffic modules (bracketed by the physics / traffic-bridge global
// CPU monitors).
// ============================================================================
void
WorldModule::HandleGameActions(
    BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
    RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarInputBuffer_PreScene,
    WorldEntityIO::InputBuffer_PostPhysics* lpWorldEntityInputBuffer_PostPhysics,
    const BrnWorldIO::UpdateInputBuffer* lpWorldModuleInputBuffer )
{
    (void)lpRaceCarInputBuffer_PreScene;
    (void)lpWorldEntityInputBuffer_PostPhysics;

    {
        // DWARF BrnWorldModule.cpp:4072 .. :4078
        const BrnWorldIO::GameActionQueue* lpInQueue = lpWorldModuleInputBuffer->GetGameActionQueue();
        CGS_ASSERT_AT( lpInQueue, "lpInQueue", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 4087);

        const CgsModule::Event* lpAction;
        s32 liActionSize;
        s32 liActionType = lpInQueue->GetFirstEvent( &lpAction, &liActionSize );

        while ( lpAction )
        {
            switch ( liActionType )
            {
                case 7:   // E_ACTION_SET_PLAYER_CAR_DRIVER: set the player car's control mode
                {
                    // DWARF :4088
                    const BrnGameState::GameStateModuleIO::SetPlayerCarDriverAction* lpSPCDAction =
                        reinterpret_cast<
                            const BrnGameState::GameStateModuleIO::SetPlayerCarDriverAction*>( lpAction );

                    CGS_ASSERT_AT( meLocalPlayerActiveRaceCarIndex != -1,
                        "Unable to set the player car under AI control, as we don't know who they are yet", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 4104);
                    // ARTIST827C4640..4650 continues after the original non-gating assert.
                    maeCarControls[ meLocalPlayerActiveRaceCarIndex ] = lpSPCDAction->meCarControl;
                    break;
                }

                case 8:   // toggle the always-under-AI debug policy
                {
                    mbDEBUGPlayerCarAlwaysUnderAIControl = !mbDEBUGPlayerCarAlwaysUnderAIControl;
                    break;
                }

                case 23:  // E_ACTION_PREPARE_FOR_MODE: game-mode change, derive every car's control policy
                {
                    // DWARF :4103 .. :4108. The record is read through the same accessors
                    // RaceCarEntityModule::HandlePrepareForModeAction uses: 0x10000 is
                    // KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL (BrnGameModeParams.h:154) and
                    // 15 is E_MODE_ONLINE_FREEBURN_LOBBY; IsFirstPrepareForMode() is ARTIST's
                    // `cmpwi 0 / cmpwi 1` pair on the first member (mePrepareForModeStage).
                    // (The earlier word-indexed reads (+2196 / +376) were the console record's
                    // offsets applied to a host struct of another size: serialized layouts are not
                    // host layouts.)
                    const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPFMAction =
                        reinterpret_cast<
                            const BrnGameState::GameStateModuleIO::PrepareForModeAction*>( lpAction );

                    if ( lpPFMAction->IsFirstPrepareForMode() )
                    {
                        EActiveRaceCarIndex leActiveRaceCarIndex;
                        BrnWorld::CarControl leCarControl;

                        if ( lpPFMAction->GetGameModeParams()->GetFlag(
                                 BrnGameState::GameModeParams::KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL ) )
                        {
                            leCarControl = BrnWorld::E_CAR_CONTROL_AI_MODULE;
                        }
                        else
                        {
                            leCarControl =
                                ( static_cast<s32>( lpPFMAction->GetGameModeParams()->GetGameModeType() ) == 15 )
                                    ? BrnWorld::E_CAR_CONTROL_ENTITY_MODULE
                                    : BrnWorld::E_CAR_CONTROL_NONE;
                        }

                        for ( leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                              leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                              leActiveRaceCarIndex++ )
                        {
                            maeCarControls[ leActiveRaceCarIndex ] = leCarControl;
                        }
                    }
                    break;
                }

                case 34:  // E_ACTION_START_PLAYING_MODE: reset every car to player control
                {
                    EActiveRaceCarIndex leActiveRaceCarIndex;   // DWARF :4135
                    for ( leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                          leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                          leActiveRaceCarIndex++ )
                    {
                        maeCarControls[ leActiveRaceCarIndex ] = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
                    }
                    break;
                }

                default:
                    break;
            }

            liActionType = lpInQueue->GetNextEvent( lpAction, &lpAction, &liActionSize );
        }
    }

    {
        using namespace CgsDev;

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
        PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
        PerfMonCpu::StartMonitor( miPhysicsBridgesPM );

        // CgsModuleUtils.h:238 / :248: the single-buffer helpers' lpInputBuffer asserts, inlined.
        CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer );
        BridgeActionsToPhysicsModule(
            lpPhysicsModuleInputBuffer, lpWorldModuleInputBuffer );
        CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer );

        PerfMonCpu::StopMonitor( miPhysicsBridgesPM );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
        PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );
        lpTrafficInputBuffer_PostPhysics->LockForWrite();
        BridgeActionsToTrafficModule(
            lpTrafficInputBuffer_PostPhysics, lpWorldModuleInputBuffer );
        lpTrafficInputBuffer_PostPhysics->UnlockForWrite();
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );
    }
}

// ============================================================================
// EntityModulePrePhysicsUpdate  @ 0x827BD5B8
//
// The per-frame PRE-PHYSICS entity-module spine. For each entity module: bridge
// the scene contacts + the other modules' state into its input buffer, then run
// its pre-physics update. Order (X360): race car -> prop -> traffic -> trigger,
// each bracketed by the global + per-module CPU monitors.
// ============================================================================
void
WorldModule::EntityModulePrePhysicsUpdate(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerModuleInputBuffer_PrePhysics,
    TriggerEntityModuleIO::OutputBuffer_PrePhysics* lpTriggerModuleOutputBuffer_PrePhysics,
    const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld,
    BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
    BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutputBuffer_PrePhysics,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene,
    RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
    RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutputBuffer_PrePhysics,
    PropEntityIO::InputBuffer_PrePhysics* lpPropInputBuffer_PrePhysics,
    PropEntityIO::OutputBuffer_PrePhysics* lpPropOutputBuffer_PrePhysics,
    WorldEntityIO::InputBuffer_PrePhysics* lpWorldInputBuffer_PrePhysics,
    WorldEntityIO::OutputBuffer_PrePhysics* lpWorldOutputBuffer_PrePhysics,
    BrnUpdateSet lUpdateSet )
{
    (void)lpWorldInputBuffer_PrePhysics;
    (void)lpWorldOutputBuffer_PrePhysics;

    CGS_ASSERT_AT( lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3883);
    CGS_ASSERT_AT( lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3884);
    CGS_ASSERT_AT( lpTriggerModuleInputBuffer_PrePhysics != 0, "lpTriggerModuleInputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3885);
    CGS_ASSERT_AT( lpTriggerModuleOutputBuffer_PrePhysics != 0, "lpTriggerModuleOutputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3886);
    CGS_ASSERT_AT( lpSceneContactsFromWorld != 0, "lpSceneContactsFromWorld", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3887);
    CGS_ASSERT_AT( lpTrafficInputBuffer_PrePhysics != 0, "lpTrafficInputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3888);
    CGS_ASSERT_AT( lpTrafficOutputBuffer_PrePhysics != 0, "lpTrafficOutputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3889);
    CGS_ASSERT_AT( lpTrafficOutputBuffer_PostScene != 0, "lpTrafficOutputBuffer_PostScene", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3890);
    CGS_ASSERT_AT( lpRaceCarInputBuffer_PrePhysics != 0, "lpRaceCarInputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3891);
    CGS_ASSERT_AT( lpRaceCarOutputBuffer_PrePhysics != 0, "lpRaceCarOutputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3892);
    CGS_ASSERT_AT( lpPropInputBuffer_PrePhysics != 0, "lpPropInputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3893);
    CGS_ASSERT_AT( lpPropOutputBuffer_PrePhysics != 0, "lpPropOutputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3894);
    CGS_ASSERT_AT( lpWorldInputBuffer_PrePhysics != 0, "lpWorldInputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3895);
    CGS_ASSERT_AT( lpWorldOutputBuffer_PrePhysics != 0, "lpWorldOutputBuffer_PrePhysics", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3896);

    using namespace CgsDev;

    // ---- race car ----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PrePhysics,
                                 lpSceneContactsFromWorld, lpTrafficOutputBuffer_PostScene );
    BridgeSceneContactsToRaceCarModule_PrePhysics(
        lpRaceCarInputBuffer_PrePhysics, lpSceneContactsFromWorld );
    BridgeTrafficToRaceCar_PrePhysics(
        lpRaceCarInputBuffer_PrePhysics, lpTrafficOutputBuffer_PostScene );
    CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PrePhysics,
                                   lpSceneContactsFromWorld, lpTrafficOutputBuffer_PostScene );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    mRaceCarEntityModule.PrePhysicsUpdate(
        lpRaceCarInputBuffer_PrePhysics, lpRaceCarOutputBuffer_PrePhysics, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    // ---- prop --------------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropBridgePM );

    CgsModule::LockBuffersForIO( lpPropInputBuffer_PrePhysics, lpSceneContactsFromWorld );
    BridgeSceneContactsToPropModule_PrePhysics(
        lpPropInputBuffer_PrePhysics, lpSceneContactsFromWorld );
    CgsModule::UnlockBuffersForIO( lpPropInputBuffer_PrePhysics, lpSceneContactsFromWorld );

    PerfMonCpu::StopMonitor( miPhysicsPropBridgePM );

    PerfMonCpu::StartMonitor( miPhysicsPropPrePhysicsUpdatePM );
    mPropEntityModule.PrePhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                        lpPropInputBuffer_PrePhysics,
                                        lpPropOutputBuffer_PrePhysics, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsPropPrePhysicsUpdatePM );

    PerfMonCpu::StopMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

    // ---- traffic -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PrePhysics, lpSceneContactsFromWorld,
                                 lpRaceCarOutputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics );
    BridgeSceneContactsToTrafficModule_PrePhysics(
        lpTrafficInputBuffer_PrePhysics, lpSceneContactsFromWorld );
    BridgeRaceCarModuleToTrafficModule_PrePhysics(
        lpTrafficInputBuffer_PrePhysics, lpRaceCarOutputBuffer_PrePhysics );
    BridgePropModuleToTrafficModule_PrePhysics(
        lpTrafficInputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PrePhysics, lpSceneContactsFromWorld,
                                   lpRaceCarOutputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    mTrafficEntityModule.PrePhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                           lpTrafficInputBuffer_PrePhysics,
                                           lpTrafficOutputBuffer_PrePhysics, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic );

    // ---- trigger -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Triggers );
    mTriggerEntityModule.PrePhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                           lpTriggerModuleInputBuffer_PrePhysics,
                                           lpTriggerModuleOutputBuffer_PrePhysics, lUpdateSet );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Triggers );
}

// ============================================================================
// EntityModulePostSceneUpdate  @ 0x827C3C58
//
// The per-frame POST-SCENE entity-module spine. For race car, traffic, prop and
// trigger in turn: bridge the crash + cross-module state into the module's
// post-scene input, run its post-scene update, then (race car / traffic /
// trigger) round-trip its scene queries through the scene manager and feed the
// results into that module's pre-physics input. Monitor bracketing follows the
// X360 exactly (global UT monitors + the per-module scene-query monitors).
// ============================================================================
void
WorldModule::EntityModulePostSceneUpdate(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerInputBuffer_PrePhysics,
    TriggerEntityModuleIO::InputBuffer_PostScene* lpTriggerInputBuffer_PostScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
    const BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene* lpTrafficToRaceCarInterface_PreScene,
    BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
    RaceCarEntityModuleIO::InputBuffer_PostScene* lpRaceCarInputBuffer_PostScene,
    RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene,
    RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
    // [crash exit 2026-08-25] was `const CrashModuleIO::OutputBuffer_PostScene*` -- a phantom
    // type. This is the crash module's ONE output buffer; the caller below used to
    // reinterpret_cast the real thing into the phantom to satisfy this signature.
    const CrashIO::OutputBuffer_PreScene* lpCrashOutputBuffer_PostScene,
    PropEntityIO::InputBuffer_PostScene* lpPropInputBuffer_PostScene,
    PropEntityIO::OutputBuffer_PostScene* lpPropOutputBuffer_PostScene,
    WorldEntityIO::InputBuffer_PostScene* lpWorldInputBuffer_PostScene,
    WorldEntityIO::OutputBuffer_PostScene* lpWorldOutputBuffer_PostScene,
    BrnUpdateSet lUpdateSet )
{
    (void)lpWorldInputBuffer_PostScene;
    (void)lpWorldOutputBuffer_PostScene;

    CGS_ASSERT_AT( lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3678);
    CGS_ASSERT_AT( lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3679);

    using namespace CgsDev;

    // ---- race car ----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );
    BridgeCrashModuleToRaceCarModule_PostScene(
        lpRaceCarInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );
    lpRaceCarInputBuffer_PostScene->SetTrafficToRaceCarInterface_PreScene(
        lpTrafficToRaceCarInterface_PreScene );
    CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    mRaceCarEntityModule.PostSceneUpdate(
        lpRaceCarInputBuffer_PostScene, lpRaceCarOutputBuffer_PostScene, lUpdateSet );

    // race-car scene queries
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_SQ );
    {
        // DWARF BrnWorldModule.cpp:3682 / :3683 (IOHelper locals; the helper's ctor / dtor carry
        // CgsModuleIOHelper.h:52 / :57's asserts).
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Query> lpSceneInputBuffer_Query(
            lpInputBufferStack, "Scene" );
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneModuleOutputBuffer(
            lpOutputBufferStack, "Scene" );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );
        CgsModule::LockBuffersForIO( lpSceneInputBuffer_Query, lpRaceCarOutputBuffer_PostScene );
        BridgeRaceCarModuleToSceneModule_PostScene(
            lpSceneInputBuffer_Query, lpRaceCarOutputBuffer_PostScene );
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Query, lpRaceCarOutputBuffer_PostScene );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

        PerfMonCpu::StartMonitor( miSceneManagerQueryPM );
        mSceneModule.ProcessSceneQueries( lpInputBufferStack, lpOutputBufferStack,
                                    lpSceneInputBuffer_Query, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miSceneManagerQueryPM );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );
        CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );
        BridgeSceneQueryResultsToRaceCarModule_PrePhysics(
            lpRaceCarInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );
    }
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_SQ );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    // ---- traffic -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PostScene, lpCrashOutputBuffer_PostScene,
                                 lpRaceCarOutputBuffer_PostScene );
    BridgeCrashModuleToTrafficModule_PostScene(
        lpTrafficInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );
    BridgeRaceCarModuleToTrafficModule_PostScene(
        lpTrafficInputBuffer_PostScene, lpRaceCarOutputBuffer_PostScene );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PostScene, lpCrashOutputBuffer_PostScene,
                                   lpRaceCarOutputBuffer_PostScene );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    mTrafficEntityModule.PostSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                          lpTrafficInputBuffer_PostScene,
                                          lpTrafficOutputBuffer_PostScene, lUpdateSet );

    // traffic scene queries
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_SQ );
    {
        // DWARF :3731 / :3732
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Query> lpSceneInputBuffer_Query(
            lpInputBufferStack, "Scene" );
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneModuleOutputBuffer(
            lpOutputBufferStack, "Scene" );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );
        CgsModule::LockBuffersForIO( lpSceneInputBuffer_Query, lpTrafficOutputBuffer_PostScene );
        BridgeTrafficModuleToSceneModule_PostScene(
            lpSceneInputBuffer_Query, lpTrafficOutputBuffer_PostScene );
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Query, lpTrafficOutputBuffer_PostScene );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

        PerfMonCpu::StartMonitor( miSceneManagerQueryPM );
        mSceneModule.ProcessSceneQueries( lpInputBufferStack, lpOutputBufferStack,
                                    lpSceneInputBuffer_Query, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miSceneManagerQueryPM );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );
        // (the traffic variant writes both the post-physics and the pre-physics input buffers: ARTIST
        // locks the post-physics one against the query output (0x827C40D4), the pre-physics one alone
        // with the inlined CgsModuleUtils.h:238 assert (0x827C40E8))
        CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PostPhysics, lpSceneModuleOutputBuffer );
        CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PrePhysics );
        BridgeSceneQueryResultsToTrafficModule_PrePhysics(
            lpTrafficInputBuffer_PrePhysics, lpTrafficInputBuffer_PostPhysics, lpSceneModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PrePhysics );
        CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PostPhysics, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );
    }
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_SQ );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic );

    // ---- prop --------------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropPostScenePM );

    CgsModule::LockBuffersForIO( lpPropInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );
    BridgeCrashModuleToPropModule_PostScene(
        lpPropInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );
    CgsModule::UnlockBuffersForIO( lpPropInputBuffer_PostScene, lpCrashOutputBuffer_PostScene );

    mPropEntityModule.PostSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                       lpPropInputBuffer_PostScene,
                                       lpPropOutputBuffer_PostScene, lUpdateSet );

    PerfMonCpu::StopMonitor( miPhysicsPropPostScenePM );
    PerfMonCpu::StopMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

    // ---- trigger -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Triggers );
    {
        // DWARF :3799
        CgsModule::IOHelper<TriggerEntityModuleIO::OutputBuffer_PostScene> lpTriggerOutputBuffer_PostScene(
            lpOutputBufferStack, "TriggerPostScene" );

        mTriggerEntityModule.PostSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                              lpTriggerInputBuffer_PostScene,
                                              lpTriggerOutputBuffer_PostScene, lUpdateSet );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Triggers_SQ );

        // DWARF :3810 / :3811: the scene helpers share the trigger helper's scope (one block
        // lists all three IOHelper locals), so they are destroyed after the Triggers_SQ stop.
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Query> lpSceneInputBuffer_Query(
            lpInputBufferStack, "Scene" );
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneModuleOutputBuffer(
            lpOutputBufferStack, "Scene" );

        CgsModule::LockBuffersForIO( lpSceneInputBuffer_Query, lpTriggerOutputBuffer_PostScene );
        BridgeTriggerModuleToSceneModule_PostScene(
            lpSceneInputBuffer_Query, lpTriggerOutputBuffer_PostScene );
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Query, lpTriggerOutputBuffer_PostScene );

        PerfMonCpu::StartMonitor( miSceneManagerQueryPM );
        mSceneModule.ProcessSceneQueries( lpInputBufferStack, lpOutputBufferStack,
                                    lpSceneInputBuffer_Query, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miSceneManagerQueryPM );

        CgsModule::LockBuffersForIO( lpTriggerInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );
        BridgeSceneQueryResultsToTriggerModule_PrePhysics(
            lpTriggerInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpTriggerInputBuffer_PrePhysics, lpSceneModuleOutputBuffer );

        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Triggers_SQ );
    }
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Triggers );
}

// ============================================================================
// EntityModulePreSceneUpdate  @ 0x827BD1F0   (DWARF BrnWorldModule.h:398)
//
// The per-frame PRE-SCENE entity-module spine:
//   * race car pre-scene (bracketed by NetworkAIRaceCar + RaceCar UT monitors);
//   * the race-car -> traffic staging (pre-scene + post-scene + post-physics
//     traffic inputs primed from the race-car pre-scene output) and the
//     environment time-of-day copy into the traffic pre-scene input;
//   * traffic pre-scene;
//   * the race-car -> WORLD staging, then the WORLD ENTITY pre-scene -- the PVS
//     zone query + UpdateStream, i.e. the world streamer's per-frame drive. The
//     X360 loads the simulated camera position from this+6167792 (the last
//     director camera's position row) into v1 for the call;
//   * prop pre-scene (race-car + world staged in first), via the prop module's
//     X360 vtbl+68 slot (devirtualised per the PC convention);
//   * the traffic -> trigger staging, then trigger pre-scene (X360 vtbl+64).
// ============================================================================
void
WorldModule::EntityModulePreSceneUpdate(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    TriggerEntityModuleIO::InputBuffer_PreScene* lpTriggerInputBuffer_PreScene,
    TriggerEntityModuleIO::OutputBuffer_PreScene* lpTriggerOutputBuffer_PreScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PreScene* lpTrafficInputBuffer_PreScene,
    BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
    RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarInputBuffer_PreScene,
    RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
    PropEntityIO::InputBuffer_PreScene* lpPropInputBuffer_PreScene,
    PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene,
    WorldEntityIO::InputBuffer_PreScene* lpWorldInputBuffer_PreScene,
    WorldEntityIO::OutputBuffer_PreScene* lpWorldOutputBuffer_PreScene,
    BrnUpdateSet lUpdateSet )
{
    using namespace CgsDev;

    // ---- race car ----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar );

    mRaceCarEntityModule.PreSceneUpdate( lpRaceCarInputBuffer_PreScene,
                                         lpRaceCarOutputBuffer_PreScene, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    // ---- race car -> traffic staging + the env time-of-day copy ------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    // DWARF lists three LockBuffersForIO / UnlockBuffersForIO calls here: the two-buffer form
    // plus the single-buffer form on each of the two other traffic inputs (CgsModuleUtils.h:238 /
    // :248, ARTIST's inlined `li r5, 0xee` / `0xf8` asserts at 0x827BD2B0 .. 0x827BD350).
    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PostScene );
    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PostPhysics );
    BridgeRaceCarModuleToTrafficModule_PreScene(
        lpTrafficInputBuffer_PreScene, lpTrafficInputBuffer_PostScene,
        lpTrafficInputBuffer_PostPhysics, lpRaceCarOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PostPhysics );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PostScene );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );

    // The environment manager's current time-of-day seconds into the traffic
    // input (X360 raw f32 store: trafficPreIn+13072 <- this+1995876).
    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PreScene );
    lpTrafficInputBuffer_PreScene->SetTimeOfDay_Seconds( mEnvironmentManager.GetCurrTimeOfDay() );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PreScene );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    mTrafficEntityModule.PreSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                         lpTrafficInputBuffer_PreScene,
                                         lpTrafficOutputBuffer_PreScene, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic );

    // ---- WORLD entity module (the PVS query + streamer drive) --------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    CgsModule::LockBuffersForIO( lpWorldInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    // A WorldModule METHOD (DWARF BrnWorldModule.h:473), not a `void* lpWorldModule`
    // namespace bridge -- see its banner in Bridges/WorldBridgeRaceCarToWorldModule.cpp.
    BridgeRaceCarModuleToWorldModule_PreScene(
        lpWorldInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpWorldInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );

    // v1 = the last director camera's position row (X360 lvx128 this+6167792).
    mWorldEntityModule.PreSceneUpdate( lpWorldInputBuffer_PreScene,
                                       lpWorldOutputBuffer_PreScene,
                                       mLastCameraInput.GetTransform().wAxis, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- prop --------------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropBridgePM );

    CgsModule::LockBuffersForIO( lpPropInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    BridgeRaceCarModuleToPropModule_PreScene(
        lpPropInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene, lUpdateSet );
    CgsModule::UnlockBuffersForIO( lpPropInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );

    CgsModule::LockBuffersForIO( lpPropInputBuffer_PreScene, lpWorldOutputBuffer_PreScene );
    BridgeWorldModuleToPropModule_PreScene(
        lpPropInputBuffer_PreScene, lpWorldOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpPropInputBuffer_PreScene, lpWorldOutputBuffer_PreScene );

    PerfMonCpu::StopMonitor( miPhysicsPropBridgePM );

    PerfMonCpu::StartMonitor( miPhysicsPropPreSceneUpdatePM );
    // X360 (*(vtbl(mPropEntityModule) + 68)) -- devirtualised.
    mPropEntityModule.PreSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                      lpPropInputBuffer_PreScene,
                                      lpPropOutputBuffer_PreScene, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsPropPreSceneUpdatePM );

    PerfMonCpu::StopMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

    // ---- trigger -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Triggers );

    CgsModule::LockBuffersForIO( lpTriggerInputBuffer_PreScene, lpTrafficOutputBuffer_PreScene );
    BridgeTrafficToTrigger_PreScene(
        lpTriggerInputBuffer_PreScene, lpTrafficOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpTriggerInputBuffer_PreScene, lpTrafficOutputBuffer_PreScene );

    // X360 (*(vtbl(mTriggerEntityModule) + 64)) -- devirtualised.
    mTriggerEntityModule.PreSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                         lpTriggerInputBuffer_PreScene,
                                         lpTriggerOutputBuffer_PreScene, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Triggers );
}

// ============================================================================
// EntityModulePostPhysicsUpdate  @ 0x827D3F10   (DWARF BrnWorldModule.h:407)
//
// The per-frame POST-PHYSICS entity-module spine: race car, traffic, prop
// (X360 vtbl+80), the WORLD ENTITY module (the collision-world validate
// protocol + the streamer's GameData request flush) and the crash module, each
// staged from the physics module's output buffer first.
// ============================================================================
void
WorldModule::EntityModulePostPhysicsUpdate(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
    BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics,
    RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpRaceCarInputBuffer_PostPhysics,
    RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics,
    CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
    CrashIO::OutputBuffer_PostPhysics* lpCrashOutputBuffer_PostPhysics,
    PropEntityIO::InputBuffer_PostPhysics* lpPropInputBuffer_PostPhysics,
    PropEntityIO::OutputBuffer_PostPhysics* lpPropOutputBuffer_PostPhysics,
    WorldEntityIO::InputBuffer_PostPhysics* lpWorldInputBuffer_PostPhysics,
    WorldEntityIO::OutputBuffer_PostPhysics* lpWorldOutputBuffer_PostPhysics,
    BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT( lpPhysicsModuleOutputBuffer != 0, "lpPhysicsModuleOutputBuffer != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3992 ); // :3992

    using namespace CgsDev;

    // ---- race car ----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    BridgePhysicsModuleToRaceCarModule_PostPhysics(
        lpRaceCarInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

    mRaceCarEntityModule.PostPhysicsUpdate( lpRaceCarInputBuffer_PostPhysics,
                                            lpRaceCarOutputBuffer_PostPhysics, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    // ---- traffic -----------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    CgsModule::LockBuffersForIO( lpTrafficInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    BridgePhysicsModuleToTrafficModule_PostPhysics(
        lpTrafficInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpTrafficInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic_Bridge );

    mTrafficEntityModule.PostPhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                            lpTrafficInputBuffer_PostPhysics,
                                            lpTrafficOutputBuffer_PostPhysics, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Traffic );

    // ---- prop --------------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsPropBridgePM );

    CgsModule::LockBuffersForIO( lpPropInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    BridgePhysicsModuleToPropModule_PostPhysics(
        lpPropInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpPropInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );

    PerfMonCpu::StopMonitor( miPhysicsPropBridgePM );

    PerfMonCpu::StartMonitor( miPhysicsPropPostPhysicsUpdatePM );
    // ARTIST 0x827D4108: lwz r11, 0x50(vtable) / bctrl -- PostPhysicsUpdate is virtual in DWARF
    // (BrnPropEntityModule.cpp:1701), and the XDK dispatches a member subobject's virtual call.
    mPropEntityModule.PostPhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                         lpPropInputBuffer_PostPhysics,
                                         lpPropOutputBuffer_PostPhysics, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsPropPostPhysicsUpdatePM );

    PerfMonCpu::StopMonitor( miPhysicsPropSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

    // ---- WORLD entity module (validate protocol + streamer request flush) --
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    mWorldEntityModule.PostPhysicsUpdate( lpWorldInputBuffer_PostPhysics,
                                          lpWorldOutputBuffer_PostPhysics, lUpdateSet );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- crash -------------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_CrashManager );

    CgsModule::LockBuffersForIO( lpCrashInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer,
                                 lpTrafficOutputBuffer_PostPhysics );
    BridgePhysicsModuleToCrashModule_PostPhysics(
        lpCrashInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
    BridgeTrafficToCrashModule_PostPhysics(
        lpCrashInputBuffer_PostPhysics, lpTrafficOutputBuffer_PostPhysics );
    CgsModule::UnlockBuffersForIO( lpCrashInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer,
                                   lpTrafficOutputBuffer_PostPhysics );

    mCrashModule.PostPhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                    lpCrashInputBuffer_PostPhysics,
                                    lpCrashOutputBuffer_PostPhysics, lUpdateSet );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_CrashManager );
}

// ============================================================================
// UpdateForBootUpVideo  @ 0x827CFDE0   (DWARF BrnWorldModule.h:361)
//
// The trimmed world update the game module runs while the boot-up video plays
// (updateSet & 0x20): drain the world in-event queue into the traffic
// post-physics input, run the world-entity validation protocol, tick traffic
// post-physics, then flush the world-entity resource requests + status and the
// traffic GUI events into the update output.
// ============================================================================
void
WorldModule::UpdateForBootUpVideo( BrnUpdateSet lUpdateSet,
                                   CgsModule::IOBufferStack* lpInputBufferStack,
                                   CgsModule::IOBufferStack* lpOutputBufferStack,
                                   const BrnWorldIO::UpdateInputBuffer* lpUpdateInputBuffer,
                                   BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer )
{
    CgsModule::IOHelper<WorldEntityIO::OutputBuffer_PostPhysics> lWorldEntityOutput_PostPhysics(
        lpOutputBufferStack, "WorldEntityPostPhysics" );
    CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics> lTrafficInput_PostPhysics(
        lpInputBufferStack, "TrafficPostPhysics" );
    CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics> lTrafficOutput_PostPhysics(
        lpOutputBufferStack, "TrafficPostPhysics" );

    // Drain the world in-event queue into the traffic post-physics action queue.
    // FLAG cross-home cast (the committed bridge precedent): the traffic input's
    // game-action member is an opaque 13328-byte storage stand-in, but it IS the
    // same CgsModule::VariableEventQueue<13312,16> the world input publishes (the
    // X360 calls VariableEventQueue<13312,16>::Append on it directly).
    lpUpdateInputBuffer->LockForRead();
    lTrafficInput_PostPhysics->LockForWrite();
    reinterpret_cast<BrnWorldIO::GameActionQueue*>(
        lTrafficInput_PostPhysics->GetGameActionQueue() )->Append(
            *lpUpdateInputBuffer->GetGameActionQueue() );
    lTrafficInput_PostPhysics->UnlockForWrite();
    lpUpdateInputBuffer->UnlockForRead();

    // The world-entity validation protocol.
    // FLAG cross-home cast: BrnWorldIO::WorldEntityRequestInterface and
    // WorldEntityIO::RequestInterface model the SAME X360 payload (the world
    // module's update input carries the world-entity module's own request
    // interface verbatim); the X360 passes the pointer straight through.
    lpUpdateInputBuffer->LockForRead();
    mWorldEntityModule.ProcessValidationRequests(
        reinterpret_cast<const WorldEntityIO::RequestInterface*>(
            lpUpdateInputBuffer->GetWorldEntityRequestInterface() ) );
    lpUpdateInputBuffer->UnlockForRead();

    lWorldEntityOutput_PostPhysics->LockForWrite();
    mWorldEntityModule.UpdateCollisionValidation( lWorldEntityOutput_PostPhysics );
    lWorldEntityOutput_PostPhysics->UnlockForWrite();

    mTrafficEntityModule.PostPhysicsUpdate( lpInputBufferStack, lpOutputBufferStack,
                                            lTrafficInput_PostPhysics,
                                            lTrafficOutput_PostPhysics, lUpdateSet );

    // Flush the world-entity requests + status and the traffic GUI events out.
    lWorldEntityOutput_PostPhysics->LockForWrite();
    lTrafficOutput_PostPhysics->LockForWrite();
    lpUpdateOutputBuffer->LockForWrite();

    // The source is write-locked above; these mutable accessors match the X360 calls
    // at 0x822BA810 and 0x822BA8B8.
    lpUpdateOutputBuffer->GetResourceRequestResourceInterface()->Append(
        *lWorldEntityOutput_PostPhysics->GetResourceRequestInterface());
    lpUpdateOutputBuffer->SetWorldEntityStatusInterface(
        lWorldEntityOutput_PostPhysics->GetStatusInterface());
    BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics::GuiEventInputQueue* const lpTrafficGuiEvents =
        lTrafficOutput_PostPhysics->GetGuiEventQueue();
    lpUpdateOutputBuffer->GetGuiEventQueue()->Append(*lpTrafficGuiEvents);
    lpUpdateOutputBuffer->UnlockForWrite();
    lTrafficOutput_PostPhysics->UnlockForWrite();
    lWorldEntityOutput_PostPhysics->UnlockForWrite();
}

// ============================================================================
// Update  @ 0x827D63E8   (DWARF BrnWorldModule.h:358 -- the X360 vtable+76 slot)
//
// The real per-frame world UPDATE spine. Frame shape (X360, reproduced in
// order):
//   1. create the frame IO buffers (physics / scene / trigger / AI / traffic /
//      crash) and carve the frame's triangle-cache collision generator from the
//      per-frame world linear allocator (one 336896-byte Malloc: the generator
//      object + its 0x40000 result buffer);
//   2. debug component + player-vehicle-controls copies;
//   3. input bridges (physics / crash / game actions / race car / entity
//      modules), then the PRE-SCENE spine and the pre-scene output bridges;
//   4. crash pre-scene; the pre-scene -> scene/physics staging;
//   5. physics cached positions; StartUpdateTriangleCache; the scene manager
//      UpdateScene pass; the POST-SCENE spine (in EntityModulePostSceneUpdate);
//      AI update; physics network catch-up; the PRE-PHYSICS spine;
//   6. physics post-scene + scene queries round-trip + physics update + the
//      second scene UpdateScene pass (post-physics);
//   7. the POST-PHYSICS spine (world streamer request flush rides it), the
//      output bridges, the environment manager/map tail and the player-car
//      position/speed latch.
// ============================================================================
void
WorldModule::Update( BrnUpdateSet lUpdateSet,
                     CgsModule::IOBufferStack* lpInputBufferStack,
                     CgsModule::IOBufferStack* lpOutputBufferStack,
                     const BrnWorldIO::UpdateInputBuffer* lpWorldModuleInputBuffer,
                     BrnWorldIO::UpdateOutputBuffer* lpWorldModuleOutputBuffer,
                     CgsMemory::LinearMalloc* lpScratchBuffer )
{
    using namespace CgsDev;

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    CGS_ASSERT_AT( lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 1248);   // X360 cpp:1248
    CGS_ASSERT_AT( lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 1249); // X360 cpp:1249

    // ---- the frame IO buffers (DWARF BrnWorldModule.cpp:1248..:1268: sixteen IOHelper locals;
    // each helper's ctor / dtor carries CgsModuleIOHelper.h:52 / :57's asserts) ----------------
    CgsModule::IOHelper<BrnPhysics::PhysicsModuleIO::InputBuffer>  lpPhysicsModuleInputBuffer( lpInputBufferStack, "Physics" );
    CgsModule::IOHelper<BrnPhysics::PhysicsModuleIO::OutputBuffer> lpPhysicsModuleOutputBuffer( lpOutputBufferStack, "Physics" );

    CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer> lpSceneModuleOutputBuffer( lpOutputBufferStack, "Scene" );

    CgsModule::IOHelper<TriggerEntityModuleIO::InputBuffer_PreScene>   lpTriggerInputBuffer_PreScene( lpInputBufferStack, "TriggerPreScene" );
    CgsModule::IOHelper<TriggerEntityModuleIO::OutputBuffer_PreScene>  lpTriggerOutputBuffer_PreScene( lpOutputBufferStack, "TriggerPreScene" );
    CgsModule::IOHelper<TriggerEntityModuleIO::InputBuffer_PostScene>  lpTriggerInputBuffer_PostScene( lpInputBufferStack, "TriggerPostScene" );
    CgsModule::IOHelper<TriggerEntityModuleIO::OutputBuffer_PostScene> lpTriggerOutputBuffer_PostScene( lpOutputBufferStack, "TriggerPostScene" );
    CgsModule::IOHelper<TriggerEntityModuleIO::InputBuffer_PrePhysics>  lpTriggerInputBuffer_PrePhysics( lpInputBufferStack, "TriggerPrePhysics" );
    CgsModule::IOHelper<TriggerEntityModuleIO::OutputBuffer_PrePhysics> lpTriggerOutputBuffer_PrePhysics( lpOutputBufferStack, "TriggerPrePhysics" );

    CgsModule::IOHelper<BrnAI::AIModuleIO::OutputBuffer> lpAIOutputBuffer( lpOutputBufferStack, "AI" );

    CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::InputBuffer_PostScene>   lpTrafficInputBuffer_PostScene( lpInputBufferStack, "TrafficPostScene" );
    CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics> lpTrafficInputBuffer_PostPhysics( lpInputBufferStack, "TrafficPostPhysics" );

    CgsModule::IOHelper<CrashIO::InputBuffer_PreScene>      lpCrashModuleInputBuffer_PreScene( lpInputBufferStack, "CrashPreScene" );
    CgsModule::IOHelper<CrashIO::OutputBuffer_PreScene>     lpCrashModuleOutputBuffer_PreScene( lpOutputBufferStack, "CrashPreScene" );
    CgsModule::IOHelper<CrashIO::InputBuffer_PostPhysics>   lpCrashModuleInputBuffer_PostPhysics( lpInputBufferStack, "CrashPostPhysics" );
    CgsModule::IOHelper<CrashIO::OutputBuffer_PostPhysics>  lpCrashModuleOutputBuffer_PostPhysics( lpOutputBufferStack, "CrashPostPhysics" );

    // ---- the frame's triangle-cache collision generator --------------------
    // ONE carve from the per-frame scratch allocator: the generator object at the
    // base + its 0x40000-byte collision result region. The console literal is
    // 336896 == 74752 + 0x40000, and 74752 == 0x12400 is precisely the X360
    // sizeof(BaseCollisionGenerator).
    CgsSceneManager::CgsCollision::BaseCollisionGenerator* lpCollisionGenerator =
        static_cast<CgsSceneManager::CgsCollision::BaseCollisionGenerator*>(
            lpScratchBuffer->Malloc( sizeof( CgsSceneManager::CgsCollision::BaseCollisionGenerator ) + 0x40000 ) );
    lpCollisionGenerator->Construct();

    EActiveRaceCarIndex lePlayerActiveRaceCarIndex;   // DWARF :1273

    // The pre-scene / post-scene / pre-physics raw buffer pointers (DWARF :1275..:1292); ARTIST
    // stores the twelve zeros together, in this order.
    PropEntityIO::OutputBuffer_PreScene*              lpPropOutputBuffer_PreScene = 0;
    PropEntityIO::OutputBuffer_PostScene*             lpPropOutputBuffer_PostScene = 0;
    WorldEntityIO::OutputBuffer_PreScene*             lpWorldEntityOutputBuffer_PreScene = 0;
    WorldEntityIO::OutputBuffer_PostScene*            lpWorldEntityOutputBuffer_PostScene = 0;
    RaceCarEntityModuleIO::OutputBuffer_PreScene*     lpRaceCarOutputBuffer_PreScene = 0;
    RaceCarEntityModuleIO::OutputBuffer_PostScene*    lpRaceCarOutputBuffer_PostScene = 0;
    RaceCarEntityModuleIO::InputBuffer_PrePhysics*    lpRaceCarInputBuffer_PrePhysics = 0;
    BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene*  lpTrafficOutputBuffer_PreScene = 0;
    BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene = 0;
    BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics = 0;
    PropEntityIO::InputBuffer_PrePhysics*             lpPropInputBuffer_PrePhysics = 0;
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update = 0;

    lpOutputBufferStack->CreateIOBuffer( &lpRaceCarOutputBuffer_PreScene, "RaceCarPreScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpTrafficOutputBuffer_PreScene, "TrafficPreScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpPropOutputBuffer_PreScene, "PropPreScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpWorldEntityOutputBuffer_PreScene, "WorldEntityPreScene" );
    lpInputBufferStack->CreateIOBuffer( &lpRaceCarInputBuffer_PrePhysics, "RaceCarPrePhysics" );
    lpInputBufferStack->CreateIOBuffer( &lpTrafficInputBuffer_PrePhysics, "TrafficPrePhysics" );
    lpInputBufferStack->CreateIOBuffer( &lpPropInputBuffer_PrePhysics, "PropPrePhysics" );
    lpInputBufferStack->CreateIOBuffer( &lpSceneInputBuffer_Update, "SceneInput_Update" );

    lpWorldModuleInputBuffer->LockForRead();

    // ---- debug component (excluded from the frame totals) -------------------
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_TotalUpdate );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_EachUpdate );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_DebugManager );

    mDebugComponent.Update( lpWorldModuleInputBuffer->GetDebugController() );
    lpWorldModuleOutputBuffer->LockForWrite();
    lpWorldModuleOutputBuffer->SetWorldWantsDebugControllerFocus(
        mDebugComponent.GetWantsDebugControllerFocus() );
    lpWorldModuleOutputBuffer->UnlockForWrite();

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_DebugManager );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_EachUpdate );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_TotalUpdate );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    lpWorldModuleOutputBuffer->LockForWrite();
    lpWorldModuleOutputBuffer->SetPlayerVehicleControls(
        lpWorldModuleInputBuffer->GetPlayerVehicleControls());
    lpWorldModuleOutputBuffer->UnlockForWrite();

    // ---- input bridges ------------------------------------------------------
    CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer );
    BridgeInputToPhysicsModule( lpPhysicsModuleInputBuffer, lpWorldModuleInputBuffer );
    CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer );

    CgsModule::LockBuffersForIO( lpCrashModuleInputBuffer_PreScene );
    BridgeInputToCrashModule( lpCrashModuleInputBuffer_PreScene, lpWorldModuleInputBuffer );
    CgsModule::UnlockBuffersForIO( lpCrashModuleInputBuffer_PreScene );

    HandleGameActions( lpPhysicsModuleInputBuffer, lpTrafficInputBuffer_PostPhysics, 0, 0, lpWorldModuleInputBuffer );

    BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene lTrafficToRaceCarInterface_PreScene;   // DWARF :1295

    // ---- pre-scene inputs + the input fan-out (DWARF :1368..:1371) ------------
    {
        CgsModule::IOHelper<RaceCarEntityModuleIO::InputBuffer_PreScene>    lpRaceCarInputBuffer_PreScene( lpInputBufferStack, "RaceCarPreScene" );
        CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::InputBuffer_PreScene> lpTrafficInputBuffer_PreScene( lpInputBufferStack, "TrafficPreScene" );
        CgsModule::IOHelper<PropEntityIO::InputBuffer_PreScene>             lpPropInputBuffer_PreScene( lpInputBufferStack, "PropPreScene" );
        CgsModule::IOHelper<WorldEntityIO::InputBuffer_PreScene>            lpWorldEntityInputBuffer_PreScene( lpInputBufferStack, "WorldEntityPreScene" );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );
        CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PreScene );
        BridgeActionsToRaceCarModule( lpRaceCarInputBuffer_PreScene, lpWorldModuleInputBuffer );
        CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PreScene );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RaceCar_Bridge );

        lpRaceCarInputBuffer_PreScene->LockForWrite();
        lpRaceCarInputBuffer_PrePhysics->LockForWrite();
        lpTrafficInputBuffer_PreScene->LockForWrite();
        lpTriggerInputBuffer_PreScene->LockForWrite();
        lpTriggerInputBuffer_PostScene->LockForWrite();
        lpWorldEntityInputBuffer_PreScene->LockForWrite();
        lpPropInputBuffer_PreScene->LockForWrite();
        BridgeInputToEntityModules(
            lpTriggerInputBuffer_PreScene, lpTriggerInputBuffer_PostScene, lpTrafficInputBuffer_PreScene,
            lpRaceCarInputBuffer_PreScene, lpRaceCarInputBuffer_PrePhysics, lpWorldEntityInputBuffer_PreScene,
            lpPropInputBuffer_PreScene, lpWorldModuleInputBuffer );
        lpPropInputBuffer_PreScene->UnlockForWrite();
        lpWorldEntityInputBuffer_PreScene->UnlockForWrite();
        lpTriggerInputBuffer_PostScene->UnlockForWrite();
        lpTriggerInputBuffer_PreScene->UnlockForWrite();
        lpTrafficInputBuffer_PreScene->UnlockForWrite();
        lpRaceCarInputBuffer_PrePhysics->UnlockForWrite();
        lpRaceCarInputBuffer_PreScene->UnlockForWrite();

        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

        // ---- PRE-SCENE spine ------------------------------------------------
        EntityModulePreSceneUpdate(
            lpInputBufferStack, lpOutputBufferStack,
            lpTriggerInputBuffer_PreScene, lpTriggerOutputBuffer_PreScene,
            lpTrafficInputBuffer_PreScene, lpTrafficOutputBuffer_PreScene,
            lpTrafficInputBuffer_PostScene, lpTrafficInputBuffer_PostPhysics,
            lpRaceCarInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene,
            lpPropInputBuffer_PreScene, lpPropOutputBuffer_PreScene,
            lpWorldEntityInputBuffer_PreScene, lpWorldEntityOutputBuffer_PreScene,
            lUpdateSet );

        // ---- pre-scene output bridges ---------------------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

        CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpPropOutputBuffer_PreScene );
        BridgePropToOutput_PreScene( lpWorldModuleOutputBuffer, lpPropOutputBuffer_PreScene );
        CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpPropOutputBuffer_PreScene );

        CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpWorldEntityOutputBuffer_PreScene,
                                     lpRaceCarOutputBuffer_PreScene );
        BridgeWorldEntityInfoToOutput( lpWorldModuleOutputBuffer, lpWorldEntityOutputBuffer_PreScene );
        BridgeRaceCarEntityInfoToOutput_PreScene( lpWorldModuleOutputBuffer, lpRaceCarOutputBuffer_PreScene );
        BridgeTrafficEntityInfoToOutput_PreScene( lpWorldModuleOutputBuffer, lpTrafficOutputBuffer_PreScene );
        CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpWorldEntityOutputBuffer_PreScene,
                                       lpRaceCarOutputBuffer_PreScene );

        // Snapshot the traffic -> race-car pre-scene interface before its buffer dies (the 544-byte
        // block ARTIST memcpy's to the stack for the post-scene spine).
        lpTrafficOutputBuffer_PreScene->LockForRead();
        {
            // DWARF :1423. The CONST read-lock accessor (0x827BB090, h:185): the buffer is read-locked
            // here and the non-const twin asserts 'Not locked for writing'.
            const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpConstOutputBuffer = lpTrafficOutputBuffer_PreScene;
            lTrafficToRaceCarInterface_PreScene = *lpConstOutputBuffer->GetTrafficToRaceCarInterface_PreScene();
        }
        lpTrafficOutputBuffer_PreScene->UnlockForRead();

        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );
    }

    // ---- crash pre-scene ----------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    PerfMonCpu::StartMonitor( miCrashModuleUpdatePM );

    CgsModule::LockBuffersForIO( lpCrashModuleInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    BridgeEntityModulesToCrashModule_PreScene(
        lpCrashModuleInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpCrashModuleInputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene );

    mCrashModule.PreSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                 lpCrashModuleInputBuffer_PreScene, lpCrashModuleOutputBuffer_PreScene, lUpdateSet );

    PerfMonCpu::StopMonitor( miCrashModuleUpdatePM );

    // ---- pre-scene -> scene / physics staging -------------------------------
    CgsModule::LockBuffersForIO( lpSceneInputBuffer_Update, lpTriggerOutputBuffer_PreScene,
                                 lpTrafficOutputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene,
                                 lpPropOutputBuffer_PreScene, lpWorldEntityOutputBuffer_PreScene );
    BridgeEntityModulesToSceneModule_PreScene(
        lpSceneInputBuffer_Update, lpTriggerOutputBuffer_PreScene, lpTrafficOutputBuffer_PreScene,
        lpRaceCarOutputBuffer_PreScene, lpPropOutputBuffer_PreScene, lpWorldEntityOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Update, lpTriggerOutputBuffer_PreScene,
                                   lpTrafficOutputBuffer_PreScene, lpRaceCarOutputBuffer_PreScene,
                                   lpPropOutputBuffer_PreScene, lpWorldEntityOutputBuffer_PreScene );

    CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer, lpRaceCarOutputBuffer_PreScene,
                                 lpPropOutputBuffer_PreScene );
    BridgeEntityModulesToPhysicsModule_PreScene(
        lpPhysicsModuleInputBuffer, lpRaceCarOutputBuffer_PreScene, lpPropOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer, lpRaceCarOutputBuffer_PreScene,
                                   lpPropOutputBuffer_PreScene );

    lpOutputBufferStack->DestroyIOBuffer( &lpWorldEntityOutputBuffer_PreScene );
    lpOutputBufferStack->DestroyIOBuffer( &lpPropOutputBuffer_PreScene );
    lpOutputBufferStack->DestroyIOBuffer( &lpTrafficOutputBuffer_PreScene );

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- physics cached positions -------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    lpSceneInputBuffer_Update->LockForWrite();
    mPhysicsModule.UpdateCachedPositions( lpSceneInputBuffer_Update );
    lpSceneInputBuffer_Update->UnlockForWrite();
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );

    // ---- triangle cache + the first scene UpdateScene pass ------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    PerfMonCpu::StartMonitor( miSceneModuleUpdateContactsPM );

    lpCollisionGenerator->Prepare(
        reinterpret_cast<u8*>( lpCollisionGenerator ) + sizeof( CgsSceneManager::CgsCollision::BaseCollisionGenerator ), 0x40000 );
    mSceneModule.StartUpdateTriangleCache( lpInputBufferStack, lpOutputBufferStack,
                                           lpSceneInputBuffer_Update, lpCollisionGenerator );

    PerfMonCpu::StopMonitor( miSceneModuleUpdateContactsPM );

    PerfMonCpu::StartMonitor( miSceneManagerUpdatePM );
    // ARTIST dispatches UpdateScene through the vtable (+64, slot 16).
    mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                              lpSceneInputBuffer_Update, lpSceneModuleOutputBuffer, false );
    lpSceneInputBuffer_Update->LockForWrite();
    lpSceneInputBuffer_Update->GetInSceneUpdateInterface()->Clear();
    lpSceneInputBuffer_Update->UnlockForWrite();
    PerfMonCpu::StopMonitor( miSceneManagerUpdatePM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- contact generation --------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miSceneModuleUpdateContactsPM );
    {
        const bool lbSimPaused = ( lUpdateSet & 1 ) != 0;   // DWARF :1512
        if ( !lbSimPaused )
        {
            // vtable +72 (slot 18).
            mSceneModule.UpdateContactGeneration( lpInputBufferStack, lpOutputBufferStack,
                                                  lpSceneInputBuffer_Update, lpSceneModuleOutputBuffer );
        }
    }
    mSceneModule.EndUpdateTriangleCache( lpInputBufferStack, lpOutputBufferStack );
    PerfMonCpu::StopMonitor( miSceneModuleUpdateContactsPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    lpInputBufferStack->DestroyIOBuffer( &lpSceneInputBuffer_Update );

    lpOutputBufferStack->CreateIOBuffer( &lpTrafficOutputBuffer_PostScene, "TrafficPostScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpRaceCarOutputBuffer_PostScene, "RaceCarPostScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpPropOutputBuffer_PostScene, "PropPostScene" );
    lpOutputBufferStack->CreateIOBuffer( &lpWorldEntityOutputBuffer_PostScene, "WorldEntityPostScene" );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- POST-SCENE spine (DWARF :1553..:1555) ---------------------------------
    {
        CgsModule::IOHelper<RaceCarEntityModuleIO::InputBuffer_PostScene> lpRaceCarInputBuffer_PostScene( lpInputBufferStack, "RaceCarPostScene" );
        CgsModule::IOHelper<PropEntityIO::InputBuffer_PostScene>          lpPropInputBuffer_PostScene( lpInputBufferStack, "PropPostScene" );
        CgsModule::IOHelper<WorldEntityIO::InputBuffer_PostScene>         lpWorldEntityInputBuffer_PostScene( lpInputBufferStack, "WorldEntityPostScene" );

        EntityModulePostSceneUpdate(
            lpInputBufferStack, lpOutputBufferStack,
            lpTriggerInputBuffer_PrePhysics, lpTriggerInputBuffer_PostScene,
            lpTrafficInputBuffer_PostScene,
            &lTrafficToRaceCarInterface_PreScene,
            lpTrafficOutputBuffer_PostScene, lpTrafficInputBuffer_PrePhysics, lpTrafficInputBuffer_PostPhysics,
            lpRaceCarInputBuffer_PostScene, lpRaceCarOutputBuffer_PostScene, lpRaceCarInputBuffer_PrePhysics,
            // [crash exit 2026-08-25] the crash module's one output buffer: the post-scene crash
            // bridges read the PRE-SCENE output.
            lpCrashModuleOutputBuffer_PreScene,
            lpPropInputBuffer_PostScene, lpPropOutputBuffer_PostScene,
            lpWorldEntityInputBuffer_PostScene, lpWorldEntityOutputBuffer_PostScene,
            lUpdateSet );
    }

    // ---- AI update (DWARF :1584) -----------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI );

    {
        CgsModule::IOHelper<BrnAI::AIModuleIO::InputBuffer> lpAIInputBuffer( lpInputBufferStack, "AIInput" );

        CgsModule::LockBuffersForIO( lpAIInputBuffer, lpTrafficOutputBuffer_PostScene,
                                     lpRaceCarOutputBuffer_PostScene, lpSceneModuleOutputBuffer,
                                     lpRaceCarOutputBuffer_PreScene );
        BridgeInputToAIModule( lpAIInputBuffer, lpWorldModuleInputBuffer );
        BridgeTrafficModuleToAIModule_Update( lpAIInputBuffer, lpTrafficOutputBuffer_PostScene );
        BridgeRaceCarModuleToAIModule_PostScene( lpAIInputBuffer, lpRaceCarOutputBuffer_PostScene );
        BridgeRaceCarModuleToAIModule_PreScene( lpAIInputBuffer, lpRaceCarOutputBuffer_PreScene );
        CgsModule::UnlockBuffersForIO( lpAIInputBuffer, lpTrafficOutputBuffer_PostScene,
                                       lpRaceCarOutputBuffer_PostScene, lpSceneModuleOutputBuffer,
                                       lpRaceCarOutputBuffer_PreScene );

        // ARTIST 0x827D74FC..0x827D753C refreshes ownership before StoreDrivenCarData.
        // The management event resets the route/PID once; this latch keeps subsequent
        // frames from overwriting the handoff with "human driving" again.
        mAIModule.SetAIDrivesPlayer( maeCarControls[meLocalPlayerActiveRaceCarIndex] == E_CAR_CONTROL_AI_MODULE );

        // ARTIST 0x827D750C..0x827D7540: AIModule::SetCamera inlined as Camera::operator=
        // (mAIModule's camera = mLastCameraInput), before the AIModule Update dispatch.
        mAIModule.SetCamera( mLastCameraInput );

        PerfMonCpu::StartMonitor( miAIModuleUpdatePM );
        // vtable +68 (slot 17): AIModule::Update is the first own virtual after the base's sixteen.
        mAIModule.Update( lpInputBufferStack, lpOutputBufferStack, lpAIInputBuffer, lpAIOutputBuffer,
                          lUpdateSet );
        PerfMonCpu::StopMonitor( miAIModuleUpdatePM );
    }

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    lpOutputBufferStack->DestroyIOBuffer( &lpWorldEntityOutputBuffer_PostScene );
    lpOutputBufferStack->DestroyIOBuffer( &lpPropOutputBuffer_PostScene );
    lpOutputBufferStack->DestroyIOBuffer( &lpRaceCarOutputBuffer_PostScene );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- physics network catch-up -------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsNetworkCatchupPM );
    UpdatePhysicsNetworkCatchup( lpInputBufferStack, lpOutputBufferStack,
                                 lpPhysicsModuleInputBuffer, lpPhysicsModuleOutputBuffer, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsNetworkCatchupPM );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );

    // ---- pre-physics buffers + AI staging (DWARF :1639..:1643) ---------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    {
        CgsModule::IOHelper<RaceCarEntityModuleIO::OutputBuffer_PrePhysics>    lpRaceCarOutputBuffer_PrePhysics( lpOutputBufferStack, "RaceCarPrePhysics" );
        CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics> lpTrafficOutputBuffer_PrePhysics( lpOutputBufferStack, "TrafficPrePhysics" );
        CgsModule::IOHelper<PropEntityIO::OutputBuffer_PrePhysics>             lpPropOutputBuffer_PrePhysics( lpOutputBufferStack, "PropPrePhysics" );
        CgsModule::IOHelper<WorldEntityIO::InputBuffer_PrePhysics>             lpWorldEntityInputBuffer_PrePhysics( lpInputBufferStack, "WorldEntityPrePhysics" );
        CgsModule::IOHelper<WorldEntityIO::OutputBuffer_PrePhysics>            lpWorldEntityOutputBuffer_PrePhysics( lpOutputBufferStack, "WorldEntityPrePhysics" );

        lpRaceCarInputBuffer_PrePhysics->LockForWrite();
        lpPropInputBuffer_PrePhysics->LockForWrite();
        lpAIOutputBuffer->LockForRead();
        BridgeAIToEntityModules_PrePhysics(
            lpRaceCarInputBuffer_PrePhysics, lpPropInputBuffer_PrePhysics, lpAIOutputBuffer );
        lpAIOutputBuffer->UnlockForRead();
        lpPropInputBuffer_PrePhysics->UnlockForWrite();
        lpRaceCarInputBuffer_PrePhysics->UnlockForWrite();
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

        // ---- PRE-PHYSICS spine -----------------------------------------------
        EntityModulePrePhysicsUpdate(
            lpInputBufferStack, lpOutputBufferStack,
            lpTriggerInputBuffer_PrePhysics, lpTriggerOutputBuffer_PrePhysics,
            lpSceneModuleOutputBuffer,
            lpTrafficInputBuffer_PrePhysics, lpTrafficOutputBuffer_PrePhysics,
            lpTrafficOutputBuffer_PostScene,
            lpRaceCarInputBuffer_PrePhysics, lpRaceCarOutputBuffer_PrePhysics,
            lpPropInputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics,
            lpWorldEntityInputBuffer_PrePhysics, lpWorldEntityOutputBuffer_PrePhysics,
            lUpdateSet );

        // ---- pre-physics -> physics / output staging -------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
        CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer, lpTrafficOutputBuffer_PrePhysics,
                                     lpRaceCarOutputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics );
        BridgeEntityModulesToPhysicsModule_PrePhysics(
            lpPhysicsModuleInputBuffer, lpTrafficOutputBuffer_PrePhysics, lpRaceCarOutputBuffer_PrePhysics,
            lpPropOutputBuffer_PrePhysics );
        CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer, lpTrafficOutputBuffer_PrePhysics,
                                       lpRaceCarOutputBuffer_PrePhysics, lpPropOutputBuffer_PrePhysics );

        CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpRaceCarOutputBuffer_PrePhysics,
                                     lpTrafficOutputBuffer_PrePhysics, lpTriggerOutputBuffer_PrePhysics );
        BridgeEntityModulesToOutput_PrePhysics(
            lpWorldModuleOutputBuffer, lpRaceCarOutputBuffer_PrePhysics, lpTrafficOutputBuffer_PrePhysics,
            lpTriggerOutputBuffer_PrePhysics );
        CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpRaceCarOutputBuffer_PrePhysics,
                                       lpTrafficOutputBuffer_PrePhysics, lpTriggerOutputBuffer_PrePhysics );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );
    }

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    lpOutputBufferStack->DestroyIOBuffer( &lpTrafficOutputBuffer_PostScene );
    lpOutputBufferStack->DestroyIOBuffer( &lpRaceCarOutputBuffer_PreScene );
    lpInputBufferStack->DestroyIOBuffer( &lpPropInputBuffer_PrePhysics );
    lpInputBufferStack->DestroyIOBuffer( &lpTrafficInputBuffer_PrePhysics );
    lpInputBufferStack->DestroyIOBuffer( &lpRaceCarInputBuffer_PrePhysics );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- physics post-scene + scene queries + physics update -----------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsBridgesPM );
    CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer, lpAIOutputBuffer, lpCrashModuleOutputBuffer_PreScene );
    BridgeAIModuleToPhysicsModule( lpPhysicsModuleInputBuffer, lpAIOutputBuffer );
    BridgeCrashModuleToPhysicsModule( lpPhysicsModuleInputBuffer, lpCrashModuleOutputBuffer_PreScene );
    CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer, lpAIOutputBuffer, lpCrashModuleOutputBuffer_PreScene );
    PerfMonCpu::StopMonitor( miPhysicsBridgesPM );

    PerfMonCpu::StartMonitor( miPhysicsModulePreSceneUpdatePM );
    mPhysicsModule.PostSceneUpdate( lpInputBufferStack, lpOutputBufferStack,
                                    lpPhysicsModuleInputBuffer, lpPhysicsModuleOutputBuffer, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsModulePreSceneUpdatePM );

    {
        CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Query> lpSceneInputBuffer_PhysicsQueries(
            lpInputBufferStack, "SceneInput_PhysicsQueries" );   // DWARF :1734

        PerfMonCpu::StartMonitor( miPhysicsModuleGenerateSceneQueriesPM );
        mPhysicsModule.GenerateSceneQueries( lpPhysicsModuleOutputBuffer, lUpdateSet );
        PerfMonCpu::StopMonitor( miPhysicsModuleGenerateSceneQueriesPM );

        PerfMonCpu::StartMonitor( miPhysicsBridgesPM );
        CgsModule::LockBuffersForIO( lpSceneInputBuffer_PhysicsQueries, lpPhysicsModuleOutputBuffer );
        BridgePhysicsSceneQueriesToScene( lpSceneInputBuffer_PhysicsQueries, lpPhysicsModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_PhysicsQueries, lpPhysicsModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miPhysicsBridgesPM );

        PerfMonCpu::StartMonitor( miSceneManagerQueryPM );
        // vtable +68 (slot 17).
        mSceneModule.ProcessSceneQueries( lpInputBufferStack, lpOutputBufferStack,
                                          lpSceneInputBuffer_PhysicsQueries, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miSceneManagerQueryPM );

        PerfMonCpu::StartMonitor( miPhysicsBridgesPM );
        CgsModule::LockBuffersForIO( lpPhysicsModuleInputBuffer, lpSceneModuleOutputBuffer );
        BridgeSceneQueryResultsToPhysics( lpPhysicsModuleInputBuffer, lpSceneModuleOutputBuffer );
        BridgeSceneModuleToOutput( lpWorldModuleOutputBuffer, lpSceneModuleOutputBuffer );
        BridgeScenePotentialContactsToPhysics( lpPhysicsModuleInputBuffer, lpSceneModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpPhysicsModuleInputBuffer, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miPhysicsBridgesPM );
    }

    PerfMonCpu::StartMonitor( miPhysicsModuleUpdatePM );
    mPhysicsModule.Update( lpInputBufferStack, lpOutputBufferStack, lpPhysicsModuleInputBuffer,
                           lpPhysicsModuleOutputBuffer, lUpdateSet );
    PerfMonCpu::StopMonitor( miPhysicsModuleUpdatePM );

    PerfMonCpu::StartMonitor( miPhysicsBridgesPM );
    lpInputBufferStack->CreateIOBuffer( &lpSceneInputBuffer_Update, "SceneInput_Update" );
    CgsModule::LockBuffersForIO( lpSceneInputBuffer_Update, lpPhysicsModuleOutputBuffer );
    BridgePhysicsSceneUpdateToScene( lpSceneInputBuffer_Update, lpPhysicsModuleOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Update, lpPhysicsModuleOutputBuffer );
    PerfMonCpu::StopMonitor( miPhysicsBridgesPM );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );

    // ---- environment tail ----------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    // ARTIST calls slot 0 of the sky debug component's vtable (the per-frame virtual Update of the
    // environment-settings tuning page).
    mSkyDebugComponent.Update();

    // The camera's time-of-day request (BrnCameraEffects.h:148 / :151, consumed at 0x827D7CEC /
    // 0x827D7D10): HOURS of the day, converted to seconds with `* 60.0f * 60.0f`.
    if ( mLastCameraInput.GetEffects().IsTimeOfDaySet() )
    {
        const f32 lfMinutes = mLastCameraInput.GetEffects().GetTimeOfDay() * 60.0f;
        mEnvironmentManager.SetTimeOfDay_Seconds( lfMinutes * 60.0f );
    }

    // ARTIST reads GetTimerStatusInterface() twice (0x827D7D1C..0x827D7D60): once for the running
    // flag (sim status +12), once more for the step (sim status +8 * +4).
    if ( lpWorldModuleInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->IsRunning() )
    {
        mEnvironmentManager.SetCurrentTimeStep(
            lpWorldModuleInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep() );
    }
    else
    {
        mEnvironmentManager.SetCurrentTimeStep( 0.0f );
    }

    mEnvironmentManager.Update( mfLocalPlayerActiveRaceCarSpeed, lpWorldModuleOutputBuffer,
                                mLastCameraInput.GetTransform().wAxis );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- AI post-physics (DWARF :1836) ---------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI );

    {
        CgsModule::IOHelper<BrnAI::AIModuleIO::InputBuffer_PostPhysics> lpAIInputBuffer_PostPhysics(
            lpInputBufferStack, "AIInputPostPhysics" );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );
        CgsModule::LockBuffersForIO( lpAIInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
        BridgePhysicsModuleToAIModule_PostPhysics( lpAIInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpAIInputBuffer_PostPhysics, lpPhysicsModuleOutputBuffer );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );

        PerfMonCpu::StartMonitor( miAIModuleUpdatePM );
        mAIModule.PostPhysicsUpdate( lpAIInputBuffer_PostPhysics );
        PerfMonCpu::StopMonitor( miAIModuleUpdatePM );
    }

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- post-physics buffers (DWARF :1856..:1863) ----------------------------
    {
        CgsModule::IOHelper<RaceCarEntityModuleIO::OutputBuffer_PostPhysics>    lpRaceCarOutputBuffer_PostPhysics( lpOutputBufferStack, "RaceCarPostPhysics" );
        CgsModule::IOHelper<BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics> lpTrafficOutputBuffer_PostPhysics( lpOutputBufferStack, "TrafficPostPhysics" );
        CgsModule::IOHelper<PropEntityIO::OutputBuffer_PostPhysics>             lpPropOutputBuffer_PostPhysics( lpOutputBufferStack, "PropPostPhysics" );
        CgsModule::IOHelper<WorldEntityIO::OutputBuffer_PostPhysics>            lpWorldEntityOutputBuffer_PostPhysics( lpOutputBufferStack, "WorldEntityPostPhysics" );

        CgsModule::IOHelper<RaceCarEntityModuleIO::InputBuffer_PostPhysics>     lpRaceCarInputBuffer_PostPhysics( lpInputBufferStack, "RaceCarPostPhysics" );
        CgsModule::IOHelper<PropEntityIO::InputBuffer_PostPhysics>              lpPropInputBuffer_PostPhysics( lpInputBufferStack, "PropPostPhysics" );
        CgsModule::IOHelper<WorldEntityIO::InputBuffer_PostPhysics>             lpWorldEntityInputBuffer_PostPhysics( lpInputBufferStack, "WorldEntityPostPhysics" );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

        // ---- AI -> entity modules post-physics ------------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI );
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );
        CgsModule::LockBuffersForIO( lpRaceCarInputBuffer_PostPhysics, lpAIOutputBuffer );
        BridgeAIToEntityModules_PostPhysics( lpRaceCarInputBuffer_PostPhysics, lpAIOutputBuffer );
        CgsModule::UnlockBuffersForIO( lpRaceCarInputBuffer_PostPhysics, lpAIOutputBuffer );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

        // ---- world-entity action staging ------------------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
        CgsModule::LockBuffersForIO( lpWorldEntityInputBuffer_PostPhysics );
        BridgeActionsToWorldModule( lpWorldEntityInputBuffer_PostPhysics, lpWorldModuleInputBuffer );
        CgsModule::UnlockBuffersForIO( lpWorldEntityInputBuffer_PostPhysics );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

        // ---- POST-PHYSICS spine (streamer request flush rides it) -----------
        EntityModulePostPhysicsUpdate(
            lpInputBufferStack, lpOutputBufferStack,
            lpPhysicsModuleOutputBuffer,
            lpTrafficInputBuffer_PostPhysics, lpTrafficOutputBuffer_PostPhysics,
            lpRaceCarInputBuffer_PostPhysics, lpRaceCarOutputBuffer_PostPhysics,
            lpCrashModuleInputBuffer_PostPhysics, lpCrashModuleOutputBuffer_PostPhysics,
            lpPropInputBuffer_PostPhysics, lpPropOutputBuffer_PostPhysics,
            lpWorldEntityInputBuffer_PostPhysics, lpWorldEntityOutputBuffer_PostPhysics,
            lUpdateSet );

        // ---- post-physics -> scene / output staging --------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
        CgsModule::LockBuffersForIO( lpSceneInputBuffer_Update, lpTrafficOutputBuffer_PostPhysics,
                                     lpRaceCarOutputBuffer_PostPhysics, lpPropOutputBuffer_PostPhysics,
                                     lpWorldEntityOutputBuffer_PostPhysics );
        BridgeEntityModulesToScene_PostPhysics(
            lpSceneInputBuffer_Update, lpTrafficOutputBuffer_PostPhysics, lpRaceCarOutputBuffer_PostPhysics,
            lpPropOutputBuffer_PostPhysics, lpWorldEntityOutputBuffer_PostPhysics );
        CgsModule::UnlockBuffersForIO( lpSceneInputBuffer_Update, lpTrafficOutputBuffer_PostPhysics,
                                       lpRaceCarOutputBuffer_PostPhysics, lpPropOutputBuffer_PostPhysics,
                                       lpWorldEntityOutputBuffer_PostPhysics );

        CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpTrafficOutputBuffer_PostPhysics,
                                     lpRaceCarOutputBuffer_PostPhysics, lpPropOutputBuffer_PostPhysics,
                                     lpWorldEntityOutputBuffer_PostPhysics );
        BridgeEntityModulesToOutput_PostPhysics(
            lpWorldModuleOutputBuffer, lpTrafficOutputBuffer_PostPhysics, lpRaceCarOutputBuffer_PostPhysics,
            lpPropOutputBuffer_PostPhysics, lpWorldEntityOutputBuffer_PostPhysics );
        CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpTrafficOutputBuffer_PostPhysics,
                                       lpRaceCarOutputBuffer_PostPhysics, lpPropOutputBuffer_PostPhysics,
                                       lpWorldEntityOutputBuffer_PostPhysics );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );
    }

    // ---- the second scene UpdateScene pass (post-physics) -------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    PerfMonCpu::StartMonitor( miSceneManagerUpdatePM );
    mSceneModule.UpdateScene( lpInputBufferStack, lpOutputBufferStack,
                              lpSceneInputBuffer_Update, lpSceneModuleOutputBuffer, true );
    PerfMonCpu::StopMonitor( miSceneManagerUpdatePM );
    lpInputBufferStack->DestroyIOBuffer( &lpSceneInputBuffer_Update );
    lpWorldModuleInputBuffer->UnlockForRead();
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- output bridges ------------------------------------------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );
    CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpAIOutputBuffer );
    BridgeAIModuleToOutput( lpWorldModuleOutputBuffer, lpAIOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpAIOutputBuffer );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI_Bridge );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_AI );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_NetworkAIRaceCar );

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StartMonitor( miPhysicsSummaryPM );
    PerfMonCpu::StartMonitor( miPhysicsBridgesPM );
    CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpPhysicsModuleOutputBuffer );
    BridgePhysicsToOutput( lpWorldModuleOutputBuffer, lpPhysicsModuleOutputBuffer );
    CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpPhysicsModuleOutputBuffer );
    PerfMonCpu::StopMonitor( miPhysicsBridgesPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_Physics );
    PerfMonCpu::StopMonitor( miPhysicsSummaryPM );

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    CgsModule::LockBuffersForIO( lpWorldModuleOutputBuffer, lpCrashModuleOutputBuffer_PostPhysics );
    BridgeCrashModuleToOutput( lpWorldModuleOutputBuffer, lpCrashModuleOutputBuffer_PostPhysics );
    CgsModule::UnlockBuffersForIO( lpWorldModuleOutputBuffer, lpCrashModuleOutputBuffer_PostPhysics );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );

    // ---- player-car position/speed latch + environment map -------------------
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_World );
    lpWorldModuleOutputBuffer->LockForRead();
    {
        // The replay interface is selected when the update set carries 0x100.
        const BrnWorldIO::UpdateOutputBuffer::RCEntityActiveRaceCarOutputInterface*
            lpActiveRaceCars = ( ( lUpdateSet & 0x100 ) == 0 )
                ? lpWorldModuleOutputBuffer->GetActiveRaceCarOutputInterface()
                : lpWorldModuleOutputBuffer->GetReplayActiveRaceCarOutputInterface();

        if ( lpActiveRaceCars->IsPlayerCarActive() )
        {
            lePlayerActiveRaceCarIndex = lpActiveRaceCars->GetPlayerActiveRaceCarIndex();

            // ARTIST calls the out-of-line GetRaceCarState three times (0x827D85A8 / 0x827D85D4 /
            // 0x827D85F8, none cached): both position consumers read the player's transform position.
            // The second store is ShadowMap::mShadowMapFocusPoint (+0x14E0),
            // inside the embedded shadow map, rather than a second World field.
            mEnvironmentMap.Update( lpActiveRaceCars->GetRaceCarState( lePlayerActiveRaceCarIndex )->mTransform.Pos() );
            mShadowMap.UpdateShadowMapFocusPoint( lpActiveRaceCars->GetRaceCarState( lePlayerActiveRaceCarIndex )->mTransform.Pos() );

            // |linear velocity| -> the player speed member (X360 vmsum3fp + vrsqrte
            // + Newton refinement == rw::math::vpu::Magnitude).
            mfLocalPlayerActiveRaceCarSpeed =
                rw::math::vpu::Magnitude( lpActiveRaceCars->GetRaceCarState( lePlayerActiveRaceCarIndex )->mLinearVelocity );
        }
    }
    lpWorldModuleOutputBuffer->UnlockForRead();

    // The data-dump monitor pair (X360 start/stop back-to-back -- the dump body
    // itself is compiled out of the ARTIST build).
    PerfMonCpu::StartMonitor( miWorldModuleDataDumpPM );
    PerfMonCpu::StopMonitor( miWorldModuleDataDumpPM );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_World );
}

// ============================================================================
// FilterFrustumTestResults  @ 0x827BDA60
//
// Split one coarse-query RESULT record (SceneManagerIO::OutCoarseQueryResult:
// { SceneQueryId, numResults, numResultsAttempted, EntityId ids[] }) into the four
// per-owner id arrays the modules' GenerateDispatchLists consume. All four arrays
// are cleared first (the X360 stores 0 straight into each array's count word), then
// every id is dispatched on its OWNER byte:
//     1, 0x21 -> race car (32)      2 -> traffic (650)
//     3, 0x22 -> prop (5400)        5 -> WORLD (4500)
// Any other owner is dropped. Each append is guarded by the array's own capacity --
// the X360 compares the live count against the capacity and SKIPS the append when
// full rather than growing (a full array silently stops collecting).
// (The X360 reads the owner as the first byte of the big-endian 4-byte id; on the
// host that is EntityId::GetOwner(), the id's top 8 bits -- same value.)
// ============================================================================
void
WorldModule::FilterFrustumTestResults(
    const CgsModule::Event* lpFrustumTestResult,
    CgsContainers::Array<CgsSceneManager::EntityId, 4500u>& laWorldEntityIdsOut,
    CgsContainers::Array<CgsSceneManager::EntityId, 32u>& laRaceCarEntityIdsOut,
    CgsContainers::Array<CgsSceneManager::EntityId, 650u>& laTrafficEntityIdsOut,
    CgsContainers::Array<CgsSceneManager::EntityId, 5400u>& laPropEntityIdsOut )
{
    const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpResult =
        static_cast< const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* >(
            lpFrustumTestResult );

    // DWARF BrnWorldModule.cpp:4455..:4458. ARTIST reads the result's count and id pointer
    // (0x827BDA70 / 0x827BDA84) before the four Clear stores.
    const CgsSceneManager::EntityId* lpaEntities = lpResult->GetEntityIds();
    const s32 liNumVisibleEntities = lpResult->miNumResults;

    laWorldEntityIdsOut.Clear();
    laRaceCarEntityIdsOut.Clear();
    laTrafficEntityIdsOut.Clear();
    laPropEntityIdsOut.Clear();

    for ( s32 liInstanceCount = 0; liInstanceCount < liNumVisibleEntities; ++liInstanceCount )
    {
        const EEntityTypeID leEntityTypeID = static_cast<EEntityTypeID>( lpaEntities[ liInstanceCount ].GetOwner() );

        // ARTIST lays the case blocks out world, race car, traffic, prop (jump table 0x82035634 +
        // -0x2498 / -0x2478 / -0x2438 / -0x2418).
        switch ( leEntityTypeID )
        {
            case E_ENTITYTYPE_WORLD_GRAPHICS:
                if ( laWorldEntityIdsOut.GetLength() < 4500u )
                {
                    laWorldEntityIdsOut.Append( lpaEntities[ liInstanceCount ] );
                }
                break;

            case E_ENTITYTYPE_RACECAR:
            case E_ENTITYTYPE_REPLAY_RACECAR:
                if ( laRaceCarEntityIdsOut.GetLength() < 32u )
                {
                    laRaceCarEntityIdsOut.Append( lpaEntities[ liInstanceCount ] );
                }
                break;

            case E_ENTITYTYPE_TRAFFIC_VEHICLE:
                if ( laTrafficEntityIdsOut.GetLength() < 650u )
                {
                    laTrafficEntityIdsOut.Append( lpaEntities[ liInstanceCount ] );
                }
                break;

            case E_ENTITYTYPE_PROP:
            case 0x22:
                if ( laPropEntityIdsOut.GetLength() < 5400u )
                {
                    laPropEntityIdsOut.Append( lpaEntities[ liInstanceCount ] );
                }
                break;

            default:
                break;
        }
    }
}
// ============================================================================
// The vehicle LOD policy tables + debug toggles  (X360 .data / .bss)
//
// Registered as debug-tunables by BrnWorld::RaceCarEntityModuleDebugComponent::
// OnActivate @0x822C2538 under "Graphics/Vehicles.../LODs..." -- the five quality
// bands as "Quality LOD 0".."Quality LOD 4" and the five aggressive bands as
// "Aggressive LOD 0".."Aggressive LOD 4", all with SetRange(0, 300) + SetStep(1);
// the three bools through the bool-registration helper and the fixed-LOD index
// through the int one with range [0, 4]. Tunable => NOT const, exactly as the
// console keeps them in writable data.
//
// NOTE: the shipped Quality and Aggressive tables are BYTE-IDENTICAL, so the blend
// below is a no-op in the retail build. They are kept as two tables because the
// binary keeps two, they sit at two distinct addresses, and both are separately
// tunable at runtime.
//
// (A previous RE note claiming 20/30/40/50/60 for these bands was never verified
// against the image and is WRONG -- the values below are the recovered bytes.)
// ============================================================================
static const u32 KU_NUM_VEHICLE_LODS = 5;

namespace BrnWorld
{
f32 KA_VEHICLE_QUALITY_LOD_DISTANCE[ KU_NUM_VEHICLE_LODS ] =     // X360 0x82F307B4
    { 10.0f, 22.0f, 35.0f, 50.0f, 70.0f };
f32 KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[ KU_NUM_VEHICLE_LODS ] =  // X360 0x82F307C8
    { 10.0f, 22.0f, 35.0f, 50.0f, 70.0f };

bool sbUseDynamicLods    = true;   // X360 byte_82F307DC  (initialised data, shipped 0x01)
bool sbUseFixedLods      = false;  // X360 byte_8300E114  (zero-init segment)
bool sbUseAggressiveLods = false;  // X360 byte_8300E115  (zero-init segment)
s32  siFixedVehicleLod   = 0;      // X360 dword_8300E118 (zero-init segment, range [0,4])
}   // namespace BrnWorld

// The crowding-metric blend constants (X360 flt_82004744 / flt_820CC1CC, loaded by
// the `fsubs f13,f31,f0` + `fmuls f0,f13,f0` pair @0x827C3930..0x827C3938).
// 0.76923078f == 1/1.3.
static const f32 KF_LOD_BLEND_BIAS  = 0.2f;
static const f32 KF_LOD_BLEND_SCALE = 0.76923078f;

// The one console byte offset this body depends on that is not already pinned in its
// owning TU (ActiveRaceCar::mRenderParams @+2016 and RenderParams::mLOD @+5120 --
// together the `stw r9, 0x1BE0(r3)` == +7136 store -- are pinned by the
// static_asserts in BrnActiveRaceCarRenderParams.cpp). VehicleRenderInfo is a public
// standard-layout record, so its two touched fields can be pinned right here:
// `lfs f0, 4(r3)` reads mfDistanceSq and `stw r9, 8(r3)` writes mLOD.
CGS_STATIC_ASSERT(( offsetof( BrnTraffic::VehicleRenderInfo, mfDistanceSq ) == 4),
               "VehicleRenderInfo::mfDistanceSq @ +0x04 (X360 lfs f0, 4(r3) @0x827C3BF8)" );
CGS_STATIC_ASSERT(( offsetof( BrnTraffic::VehicleRenderInfo, mLOD ) == 8),
               "VehicleRenderInfo::mLOD @ +0x08 (X360 stw r9, 8(r3) @0x827C3C34)" );

// ============================================================================
// CalculateVehicleLODs  @ 0x827C3778
//
// ⭐ THIS FUNCTION IS THE ONLY PER-FRAME WRITER OF ActiveRaceCar::RenderParams::mLOD.
// Without it every race car renders at the LOD that RenderParams::Reset seeds --
// E_STATE_LOD_4, the coarsest of the five -- permanently, and every body part whose
// model carries only 2 or 3 states fails DoesStateExist(4) and does not render at all.
// Reset's `4` is console-faithful (the console Reset stores 4 into +5120): it is the
// deliberate "past every threshold" fallback that THIS function is expected to lift
// off every frame.
//
// Shape (X360, read instruction for instruction; locals and scopes are DWARF's,
// _compile/BrnWorldUnity.cpp BrnWorldModule.cpp:2598..:2655):
//   * both input arrays are length-checked through Array<>::GetLength (the two
//     "Array used before Construct/Clear was called" assert sites @0x827C37C4 /
//     @0x827C37EC over the count words at +0x80 and +0x300);
//   * per visible race car: decode the entity id's entity index
//     (`rlwinm r4, r11, 0x16, 0x12, 0x1f` == EntityId::GetEntityIndex), fetch the
//     ActiveRaceCar (an out-of-line call: its streamed range assert keeps the header-inline
//     body out of line, 0x822A34A8) and take the distance from the camera to its body
//     transform's translation row (`lvx128 v0, r0, r11` with r11 = car + 0x810 ==
//     2016 (mRenderParams) + 48 (mBodyTransform.wAxis)) with rw::math::vpu::Magnitude
//     (vsubfp + vmsum3fp128 + vrsqrtefp, two Newton steps, the vcmpeqfp/vsel zero guard);
//   * lfRenderingCostEstimate = SUM of 1/distance over the visible race cars AND
//     the traffic render infos (traffic distance = fpu::Sqrt of the cached squared
//     distance). It is a CROWDING metric: the closer/more numerous the vehicles, the
//     larger it gets;
//   * the blend factor: 0 normally, (cost - 0.2) * (1/1.3) when Use Dynamic LODs is
//     on, 1 when Use Aggressive LODs is on. NOT clamped to [0,1] on console;
//   * lafLODDistances[i] = Lerp(quality[i], aggressive[i], alpha) * lfZoomFactor, the
//     rw::math::vpu::Lerp over three VecFloats and a scalar fmuls by the zoom per band
//     (@0x827C3A18/3A34/3A4C/3AB4/3AC4) -- a zoomed-in camera (zoom > 1) pushes every
//     band further out so distant cars keep their detail;
//   * classify: liLod = 4; for (i = 0; i < 5; ++i) if (dist < band[i]) { liLod = i;
//     break; }. The console spells it as the `fcmpu / blt` + `cmplwi r11, 5` loop
//     @0x827C3B84..0x827C3BA8 -- STRICT `<`, and the 4 fallback is the register
//     preload `mr r9, r26` with r26 == 4;
//   * store: race car -> mRenderParams.mLOD (`stw r9, 0x1BE0(r3)` == +7136 ==
//     2016 + 5120), traffic -> VehicleRenderInfo::mLOD (`stw r9, 8(r3)`);
//   * the PLAYER's own car is then forced to LOD 0 unconditionally (`lwzx r4` from
//     raceCarModule + 0x182F8, `blt` skip when negative, then `li r11,0` +
//     `stw r11, 0x1BE0(r3)` -- an INTEGER zero store, not a float one). This leg
//     runs only in the dynamic branch; the fixed-LOD branch overrides it.
// With the shipped tables and zoom 1 the resulting bands are
//   LOD0 < 10 m | LOD1 10-22 | LOD2 22-35 | LOD3 35-50 | LOD4 >= 50.
// ============================================================================
void
WorldModule::CalculateVehicleLODs(
    Vector3 lCameraPos,
    f32 lfZoomFactor,
    CgsContainers::Array<CgsSceneManager::EntityId, 32u>& laRaceCarEntityIDs,
    CgsContainers::Array<BrnTraffic::VehicleRenderInfo, 64u>& laTrafficRenderInfos )
{
    s32 liRaceCarCount = static_cast< s32 >( laRaceCarEntityIDs.GetLength() );
    s32 liTrafficCount = static_cast< s32 >( laTrafficRenderInfos.GetLength() );

    f32 lafRaceCarDistances[ 32 ];
    f32 lfRenderingCostEstimate = 0.0f;

    // ---- pass 1: per-race-car distance + the crowding metric ----------------
    for ( s32 liRaceCarIndex = 0; liRaceCarIndex < liRaceCarCount; liRaceCarIndex++ )
    {
        CgsSceneManager::EntityId lEntityID =
            laRaceCarEntityIDs[ static_cast< u32 >( liRaceCarIndex ) ];
        ActiveRaceCar* lpRaceCar = mRaceCarEntityModule.GetActiveRaceCar(
            static_cast< EActiveRaceCarIndex >( lEntityID.GetEntityIndex() ) );
        const Vector3& lVehiclePosition =
            lpRaceCar->GetRenderParams()->GetBodyTransform().Pos();

        lafRaceCarDistances[ liRaceCarIndex ] = Magnitude( lCameraPos - lVehiclePosition );
        lfRenderingCostEstimate += 1.0f / lafRaceCarDistances[ liRaceCarIndex ];
    }

    // ---- pass 2: the traffic half of the crowding metric --------------------
    for ( s32 liTrafficIndex = 0; liTrafficIndex < liTrafficCount; liTrafficIndex++ )
    {
        lfRenderingCostEstimate +=
            1.0f / rw::math::fpu::Sqrt< f32 >( laTrafficRenderInfos[ static_cast< u32 >( liTrafficIndex ) ].mfDistanceSq );
    }

    // ---- this frame's band set ----------------------------------------------
    f32 lafLODDistances[ KU_NUM_VEHICLE_LODS ];
    float lfAlpha = 0.0f;
    if ( sbUseDynamicLods )
    {
        lfAlpha = ( lfRenderingCostEstimate - KF_LOD_BLEND_BIAS ) * KF_LOD_BLEND_SCALE;
    }
    else if ( sbUseAggressiveLods )
    {
        lfAlpha = 1.0f;
    }

    for ( u32 luIndex = 0; luIndex < KU_NUM_VEHICLE_LODS; luIndex++ )
    {
        lafLODDistances[ luIndex ] =
            Lerp( VecFloat( KA_VEHICLE_QUALITY_LOD_DISTANCE[ luIndex ] ),
                  VecFloat( KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[ luIndex ] ),
                  VecFloat( lfAlpha ) );
        lafLODDistances[ luIndex ] *= lfZoomFactor;
    }

    // ---- publish ------------------------------------------------------------
    if ( sbUseFixedLods )
    {
        for ( s32 liRaceCarIndex = 0; liRaceCarIndex < liRaceCarCount; liRaceCarIndex++ )
        {
            CgsSceneManager::EntityId lEntityID =
                laRaceCarEntityIDs[ static_cast< u32 >( liRaceCarIndex ) ];
            ActiveRaceCar* lpRaceCar = mRaceCarEntityModule.GetActiveRaceCar(
                static_cast< EActiveRaceCarIndex >( lEntityID.GetEntityIndex() ) );
            lpRaceCar->GetRenderParams()->SetLOD(
                static_cast< CgsGraphics::Model::State >( siFixedVehicleLod ) );
        }

        for ( s32 liTrafficIndex = 0; liTrafficIndex < liTrafficCount; liTrafficIndex++ )
        {
            laTrafficRenderInfos[ static_cast< u32 >( liTrafficIndex ) ].mLOD =
                static_cast< CgsGraphics::Model::State >( siFixedVehicleLod );
        }
    }
    else
    {
        for ( s32 liRaceCarIndex = 0; liRaceCarIndex < liRaceCarCount; liRaceCarIndex++ )
        {
            CgsSceneManager::EntityId lEntityID =
                laRaceCarEntityIDs[ static_cast< u32 >( liRaceCarIndex ) ];
            ActiveRaceCar* lpRaceCar = mRaceCarEntityModule.GetActiveRaceCar(
                static_cast< EActiveRaceCarIndex >( lEntityID.GetEntityIndex() ) );
            CgsGraphics::Model::State lLOD = CgsGraphics::Model::E_STATE_LOD_4;
            for ( u32 lLODIndex = 0; lLODIndex < KU_NUM_VEHICLE_LODS; lLODIndex++ )
            {
                if ( lafRaceCarDistances[ liRaceCarIndex ] < lafLODDistances[ lLODIndex ] )
                {
                    lLOD = static_cast< CgsGraphics::Model::State >( lLODIndex );
                    break;
                }
            }
            lpRaceCar->GetRenderParams()->SetLOD( lLOD );
        }

        // The player's own car always renders at the finest LOD (DWARF names the member
        // E3HACK_PlayerCarToLOD_0; ARTIST inlines it, 0x827C3BC0..0x827C3BDC).
        mRaceCarEntityModule.E3HACK_PlayerCarToLOD_0();

        for ( s32 liTrafficIndex = 0; liTrafficIndex < liTrafficCount; liTrafficIndex++ )
        {
            BrnTraffic::VehicleRenderInfo& lTrafficRenderInfo =
                laTrafficRenderInfos[ static_cast< u32 >( liTrafficIndex ) ];
            f32 lCameraToCarDistance = rw::math::fpu::Sqrt< f32 >( lTrafficRenderInfo.mfDistanceSq );
            CgsGraphics::Model::State lLOD = CgsGraphics::Model::E_STATE_LOD_4;
            for ( u32 lLODIndex = 0; lLODIndex < KU_NUM_VEHICLE_LODS; lLODIndex++ )
            {
                if ( lCameraToCarDistance < lafLODDistances[ lLODIndex ] )
                {
                    lLOD = static_cast< CgsGraphics::Model::State >( lLODIndex );
                    break;
                }
            }
            lTrafficRenderInfo.mLOD = lLOD;
        }
    }
}

// ============================================================================
// GenerateFrustumQueries  @ 0x827DADF8
//
// Runs only when the update set selects frustum testing (bit 7). Stages this
// frame's coarse frustum queries into the scene manager's query input buffer
// (locals and scopes are DWARF's, _compile/BrnWorldUnity.cpp, BrnWorldModule.cpp
// :2727..:2870):
//   * the main camera frustum (the world/entity visibility query),
//   * the six environment-map cube faces -- under the 30Hz env-map policy only
//     one half is refreshed per frame (faces 0-2 then 3-5, toggling through
//     mbRenderFirstEnvMapFaces),
//   * the three shadow-map cascades (when the shadow map is enabled),
// then hands the staged queries to the frustum-test job system.
// ============================================================================
void
WorldModule::GenerateFrustumQueries(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    const BrnWorldIO::DispatchInputBuffer* lpInput,
    BrnWorldIO::DispatchOutputBuffer* /*lpOutput*/,
    const BrnUpdateSet* lpUpdateSet )
{
    // Frustum testing is selected by update-set bit 7. (SIGNATURE RECONCILED
    // 2026-07-28: the X360 passes six args -- the dispatch OUTPUT buffer and the update
    // set BY POINTER, `&updateSet`, because BrnGameModule::DoDispatch @0x823DC458 clears
    // bit 7 in place when the streamer reports live streaming and both producers read the
    // same word; DWARF spells it `const BrnUpdateSet& lUpdateSet`.)
    if ( *lpUpdateSet & 0x80 )
    {
        using namespace CgsDev;

        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer_Query = 0;
        CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer = 0;

        // The frame's graphics camera: a function-local static (ARTIST 0x8300FD50, guard word
        // 0x8300FEC0 bit 0 right behind it; the empty constructor leaves only the guard).
        static CgsGraphics::Camera lCgsCamera;

        // ---- which environment-map faces refresh this frame -------------------
        if ( mb30hzEnvironmentMap && !mbFirstRenderFrame )
        {
            // Alternate halves: faces 0-2 one frame, 3-5 the next.
            const bool lbFirstHalf = mbRenderFirstEnvMapFaces;

            mabEnvMapFaceRender[ 0 ] = lbFirstHalf;
            mabEnvMapFaceRender[ 1 ] = lbFirstHalf;
            mabEnvMapFaceRender[ 2 ] = lbFirstHalf;
            mabEnvMapFaceRender[ 3 ] = !lbFirstHalf;
            mabEnvMapFaceRender[ 4 ] = !lbFirstHalf;
            mabEnvMapFaceRender[ 5 ] = !lbFirstHalf;

            mbRenderFirstEnvMapFaces = !lbFirstHalf;
        }
        else
        {
            mabEnvMapFaceRender[ 0 ] = true;
            mabEnvMapFaceRender[ 1 ] = true;
            mabEnvMapFaceRender[ 2 ] = true;
            mabEnvMapFaceRender[ 3 ] = true;
            mabEnvMapFaceRender[ 4 ] = true;
            mabEnvMapFaceRender[ 5 ] = true;
        }

        lpInputBufferStack->CreateIOBuffer( &lpSceneInputBuffer_Query, "Scene" );
        lpOutputBufferStack->CreateIOBuffer( &lpSceneModuleOutputBuffer, "Scene" );

        lpInput->LockForRead();

        const BrnDirector::Camera::Camera* lpBrnCamera = lpInput->GetCameraInput();

        // Construct, then the empty Prepare (PS3 GenerateFrustumQueries calls Camera::Construct
        // and Camera::Prepare; ARTIST 0x827DAF64 / 0x827DAF6C: the second is the 0x8284CB38 fold).
        lCgsCamera.Construct();
        lCgsCamera.Prepare();
        lpBrnCamera->CopyToCgsCamera( &lCgsCamera );

        // ---- shadow-map cascade cameras ---------------------------------------
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderShadowMap );
        if ( mShadowMap.GetRenderShadowMapView() )
        {
            // The X360 r4 IS the DIRECTOR camera input (asm-proven in the
            // CalculateShadowMapCameras reconstruction).
            mShadowMap.CalculateShadowMapCameras( mEnvironmentManager.CalcKeyLightDirection(),
                                                  lpBrnCamera );
        }
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderShadowMap );

        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_FrustumTesting );

        // Recycle both query buffers for this frame.
        lpSceneInputBuffer_Query->Destruct();
        lpSceneInputBuffer_Query->Construct();
        lpSceneModuleOutputBuffer->Destruct();
        lpSceneModuleOutputBuffer->Construct();

        lpSceneInputBuffer_Query->LockForWrite();

        {
            CgsGraphics::CameraRwFrustum lFrustum;
            CgsGeometric::Frustum lCgsFrustum;

            // ---- the main camera query ----------------------------------------
            lCgsCamera.GetFrustumPerspective( lFrustum, false );
            lCgsFrustum.SetFromRwFrustum( lFrustum );

            // The computed backdrops word rides the ENTITY-TYPE mask; the query flags are zero.
            u32 luFrustumTestFlags = 0;
            if ( !mbForceOnlyBackdrops )
            {
                luFrustumTestFlags = 0x400;
            }
            if ( mbRenderBackdrops )
            {
                luFrustumTestFlags |= 0x1000;
            }
            lpSceneInputBuffer_Query->GetCoarseQueryQueue()->FrustumTestVp(
                KA_FRUSTUM_QUERY_IDS[ 0 ],
                luFrustumTestFlags,
                lCgsFrustum,
                lCgsCamera.GetViewProjectionMatrix(),
                0u );

            // ---- the six environment-map face queries --------------------------
            if ( lpInput->GetRenderSwitches()->mbRenderEnvironmentMap )
            {
                CgsGraphics::CameraRwFrustum laFaceFrusta[ 6 ];

                // Every rendered face's frustum first (lbNegateNearFar = true, ARTIST 0x827DB100
                // `li r5, 1` against the main view's `li r5, 0`)...
                for ( u32 luFace = 0; luFace < 6; luFace++ )
                {
                    if ( mabEnvMapFaceRender[ luFace ] )
                    {
                        mEnvironmentMap.GetCamera( static_cast< BrnGraphics::EEnvironmentMapFace >( luFace ) )
                            ->GetFrustumPerspective( laFaceFrusta[ luFace ], true );
                    }
                }

                // ...then each face's own projected camera and its query.
                for ( u32 luFace = 0; luFace < 6; luFace++ )
                {
                    if ( mabEnvMapFaceRender[ luFace ] )
                    {
                        CgsGraphics::Camera lEnvMapCgsCamera;
                        CgsGraphics::Camera lFixedCamera;

                        lEnvMapCgsCamera = *mEnvironmentMap.GetCamera(
                            static_cast< BrnGraphics::EEnvironmentMapFace >( luFace ) );
                        lEnvMapCgsCamera.Clone( &lFixedCamera );
                        lFixedCamera.UpdatePerspectiveProjectionMatrix();
                        lCgsFrustum.SetFromRwFrustum( laFaceFrusta[ luFace ] );

                        lpSceneInputBuffer_Query->GetCoarseQueryQueue()->FrustumTestVp(
                            KA_FRUSTUM_QUERY_IDS[ 2 + luFace ],
                            0x400,
                            lCgsFrustum,
                            lFixedCamera.GetViewProjectionMatrix(),
                            0u );
                    }
                }
            }
        }

        // ---- the three shadow cascades ----------------------------------------
        //
        // This leg calls NEITHER Camera::GetFrustumPerspective NOR Frustum::SetFromRwFrustum
        // (ASM @0x827DB250..0x827DB300): it submits each cascade's camera view-projection
        // and the ShadowMap's own per-cascade cull volume maFrustum[i], the light-space
        // optimal view volume CalculateShadowMapCameras filled a few hundred instructions earlier.
        if ( mShadowMap.GetRenderShadowMapView() &&
             lpInput->GetRenderSwitches()->mbRenderShadowMap )
        {
            for ( u32 luI = 0; luI < 3; luI++ )
            {
                const CgsGraphics::Camera& lCgsShadowCamera =
                    *mShadowMap.GetCgsShadowMapCamera( static_cast< s32 >( luI ) );

                lpSceneInputBuffer_Query->GetCoarseQueryQueue()->FrustumTestVp(
                    KA_FRUSTUM_QUERY_IDS[ 8 + luI ],
                    0x80,
                    mShadowMap.GetFrustum( luI ),
                    lCgsShadowCamera.GetViewProjectionMatrix(),
                    0u );
            }
        }

        lpSceneInputBuffer_Query->UnlockForWrite();

        // ---- hand the staged queries to the frustum-test jobs ------------------
        PerfMonCpu::StartMonitor( miSceneManagerFrustumTestPM );
        PerfMonCpu::StartMonitor( miSceneManagerFrustumTestStartJobsPM );
        mSceneModule.ProcessFrustumTestJobRequests( lpInputBufferStack, lpOutputBufferStack,
                                                    lpSceneInputBuffer_Query, lpSceneModuleOutputBuffer );
        PerfMonCpu::StopMonitor( miSceneManagerFrustumTestStartJobsPM );
        PerfMonCpu::StopMonitor( miSceneManagerFrustumTestPM );

        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_FrustumTesting );

        lpInput->UnlockForRead();

        lpInputBufferStack->DestroyIOBuffer( &lpSceneInputBuffer_Query );
        lpOutputBufferStack->DestroyIOBuffer( &lpSceneModuleOutputBuffer );

        mbFirstRenderFrame = false;
    }
}

// ============================================================================
// GenerateDispatchLists  @ 0x827D1CE8  (DWARF BrnWorldModule.cpp:2931..:3400, locals :2931..:3075)
//
// The DISPATCH-thread render feed (called from BrnGameModule::DoDispatch).
// Frame shape (X360, reproduced in order):
//   * refresh the shader-LOD policy block, copy the frame camera into the function's static
//     CgsGraphics::Camera and latch the junkyard lighting from the camera's junkyard flag;
//   * when the update set selects rendering (bit 7): stage the frame's global shader
//     constants + fog / key light / irradiance; generate the environment effects and cache
//     the prop graphics lists;
//   * collect the frustum-test job results, hand the main view's result event to every
//     module's dispatch input and fetch the next event;
//   * traffic pre-dispatch + the per-vehicle LOD policy + the render bridge;
//   * run each enabled module's GenerateDispatchLists (race car, traffic, WORLD, props), then
//     the six environment-map faces (each with its own result event), then the shadow maps.
// ============================================================================
void
WorldModule::GenerateDispatchLists(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    BrnWorldIO::DispatchInputBuffer* lpInput,
    BrnWorldIO::DispatchOutputBuffer* lpOutput,
    const BrnUpdateSet* lUpdateSet )
{
    using namespace CgsDev;

    Matrix44 lCameraViewProjection;                                                          // :2931
    Vector3 lCameraPosition;                                                                 // :2932
    Vector3 lCameraDirection;                                                                // :2933
    // :2934. A function-local static, as GenerateFrustumQueries' camera is: ARTIST's object
    // sits at 0x8300FB40 with its init guard at 0x8300FCB0 (0x827D1DA8..0x827D1DC8: the guard
    // bit is set and no constructor runs; Construct() / Prepare() are called further down).
    static CgsGraphics::Camera lCgsCamera;
    BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer;                         // :2936
    Vector4 lFogScattering;                                                                  // :2938
    Vector4 lFogColourPlusWhiteLevel;                                                        // :2939
    Vector3 lKeyLightColour;                                                                 // :2940
    Matrix44 lQuadricIrradianceA;                                                            // :2941
    Matrix44 lQuadricIrradianceB;                                                            // :2942
    f32 lfWhiteLevel;                                                                        // :2943
    u32 lxRendererFlags;                                                                     // :2972

    CGS_ASSERT_AT( lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2939);
    CGS_ASSERT_AT( lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2940);

    // Refresh the shader-LOD policy block (the broadcast splat of the near
    // distance -- ShaderLodInfo::Update()).
    mShaderLodInfo.Update();

    lpInput->LockForRead();

    const BrnDirector::Camera::Camera* lpBrnCamera = lpInput->GetCameraInput();             // :2947

    // ---- junkyard lighting latch (camera flag 22, E_FLAG_IN_JY_CAMERA = 0x400000) ----
    // CameraState::IsFlagSet inline: `ld r11, 0x140(r19) ; rlwinm r11, r11, 0, 9, 9 ; cmpldi`
    // (0x827D1DE0..0x827D1DF8).
    if ( lpBrnCamera->GetState().IsFlagSet( BrnDirector::Camera::CameraState::E_FLAG_IN_JY_CAMERA ) )
    {
        if ( !mbIsInJunkyard )
        {
            mEnvironmentManager.EnableJunkyardLightingSetup();
        }
        mbIsInJunkyard = true;
    }
    else
    {
        if ( mbIsInJunkyard )
        {
            mEnvironmentManager.DisableJunkyardLightingSetup();
        }
        mbIsInJunkyard = false;
    }

    lpDispatchThreadInputBuffer = lpInput->GetDispatchThreadInputBuffer();
    CGS_ASSERT_AT( lpDispatchThreadInputBuffer->IsWriteBuffer(),
                "lpDispatchThreadInputBuffer->IsWriteBuffer()", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 2984);
    lpDispatchThreadInputBuffer->LockForWrite();

    lxRendererFlags = 0;
    mLastCameraInput = *lpBrnCamera;

    if ( ( *lUpdateSet & 0x80 ) == 0 )
    {
        lpInput->UnlockForRead();
        lpDispatchThreadInputBuffer->SetRendererFlags( 0 );
        lpDispatchThreadInputBuffer->UnlockForWrite();
        return;
    }

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );

    // ---- the dispatch-pass IO buffer set (:2989..:2999) ---------------------
    FilteredEntityData* lpFilteredEntityData = 0;
    BrnTraffic::BrnTrafficIO::InputBuffer_Dispatch* lpTrafficInputBuffer_Dispatch = 0;
    PropEntityIO::InputBuffer_Dispatch* lpPropInputBuffer_Dispatch = 0;
    RaceCarEntityModuleIO::InputBuffer_GenerateDispatchLists* lpRaceCarInputBuffer = 0;
    BrnTraffic::BrnTrafficIO::InputBuffer_PreDispatch* lpTrafficVisibleEntityBuffer = 0;
    BrnTraffic::BrnTrafficIO::OutputBuffer_PreDispatch* lpTrafficRenderInfoBuffer = 0;
    CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer_Query = 0;
    CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer = 0;
    CgsModule::IOHelper<WorldEntityIO::InputBuffer_GenerateDispatchLists> lpWorldEntityInputBuffer( lpInputBufferStack, "WorldEntity" );

    lpInputBufferStack->CreateIOBuffer( &lpTrafficInputBuffer_Dispatch, "TrafficDispatch" );
    lpInputBufferStack->CreateIOBuffer( &lpPropInputBuffer_Dispatch, "PropDispatch" );
    lpInputBufferStack->CreateIOBuffer( &lpSceneInputBuffer_Query, "Scene" );
    lpOutputBufferStack->CreateIOBuffer( &lpSceneModuleOutputBuffer, "Scene" );
    lpInputBufferStack->CreateIOBuffer( &lpRaceCarInputBuffer, "RaceCar" );
    lpInputBufferStack->CreateIOBuffer( &lpFilteredEntityData, "Filtered Entity Data" );
    lpInputBufferStack->CreateIOBuffer( &lpTrafficVisibleEntityBuffer, "TrafficVisibleEntities" );
    lpOutputBufferStack->CreateIOBuffer( &lpTrafficRenderInfoBuffer, "TrafficRenderInfos" );

    // The dispatch camera rebuilt from the frame camera; its view-projection also seeds the
    // dispatch thread's occlusion camera (DWARF SetOcclusionViewProjectionMatrix: ARTIST's
    // inline copy of the four rows, 0x827D2004..0x827D2070).
    // Construct(), NOT Release(): sub_827F94E8 == Camera::Construct() (see the CgsCamera.cpp
    // banner); the empty 0x8284CB38 that follows it is Camera::Prepare().
    lCgsCamera.Construct();
    lCgsCamera.Prepare();
    lpBrnCamera->CopyToCgsCamera( &lCgsCamera );
    lCameraViewProjection = lCgsCamera.GetViewProjectionMatrix();
    lCameraPosition = lpBrnCamera->GetTransform().wAxis;
    lCameraDirection = lpBrnCamera->GetTransform().zAxis;
    lpDispatchThreadInputBuffer->SetOcclusionViewProjectionMatrix( lCameraViewProjection );

    // ---- global shader constants for the frame -----------------------------
    // X360 @0x827D2074-0x827D20B8. The argument order is the asm's, not the pseudocode's:
    // (viewProjection, cameraTransform, GAME time, SIM time, frame, output buffer). The
    // camera transform argument is the director Camera* itself on the console -- its
    // mTransform is the object's first member -- which is what GetTransform() returns here.
    lpOutput->LockForWrite();
    SetupShaderConstantsBeforeRendering(
        lCameraViewProjection,
        lpBrnCamera->GetTransform(),
        lpInput->GetGameTime(),
        lpInput->GetSimTime(),
        lpInput->GetShaderConstantsFrame(),
        lpOutput );
    lpOutput->UnlockForWrite();

    lpOutput->LockForRead();
    lFogScattering           = lpOutput->GetFogScattering();
    lFogColourPlusWhiteLevel = lpOutput->GetFogColourPlusWhiteLevel();
    lKeyLightColour          = lpOutput->GetKeyLightColour();
    lQuadricIrradianceA      = lpOutput->GetQuadricIrradianceA();
    lQuadricIrradianceB      = lpOutput->GetQuadricIrradianceB();
    lfWhiteLevel             = lpOutput->GetWhiteLevel();
    lpOutput->UnlockForRead();

    // ---- environment effects + prop graphics cache -------------------------
    // (the main-screen span pauses across the FX pass, then brackets the cache)
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderFX );
    mEnvironmentManager.GenerateEffects(
        lpInput->GetEffectsFrame( 0 ),
        lpInput->GetEffectsFrame( 1 ),
        lpInput->GetEffectsFrame( 2 ),
        lpInput->GetEffectsFrame( 3 ) );
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderFX );

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );
    mPropEntityModule.CachePropGraphicsLists();
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );

    const CgsSceneManager::SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpFrustumTestResultsQueue;   // :3071
    const CgsModule::Event* lpFrustumResultEvent = 0;                                        // :3072
    s32 liEventId;                                                                           // :3073
    s32 liFrustumTestEventSize = 0;                                                          // :3074
    // :3075. The LOD zoom scale never drops below 1: fpu::Max<float> (X360 fsubs / fsel, the
    // 1.0f is the plain .rdata literal at 0x82001C98).
    f32 lfMainCameraZoomFactor = rw::math::fpu::Max( lpBrnCamera->GetLodZoomFactor(), 1.0f );

    // ---- collect the frustum-test results ----------------------------------
    // (X360 brackets the collect with the global UT_FrustumTesting monitor,
    //  +6167656 -- not the module-local scene-manager one)
    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_FrustumTesting );
    PerfMonCpu::StartMonitor( miSceneManagerFrustumTestPM );
    PerfMonCpu::StartMonitor( miSceneManagerFrustumTestWaitOnJobsPM );
    mSceneModule.ProcessFrustumTestJobResults( lpInputBufferStack, lpOutputBufferStack,
                                               lpSceneInputBuffer_Query, lpSceneModuleOutputBuffer );
    PerfMonCpu::StopMonitor( miSceneManagerFrustumTestWaitOnJobsPM );
    PerfMonCpu::StopMonitor( miSceneManagerFrustumTestPM );

    {
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpConstSceneOutputBuffer = lpSceneModuleOutputBuffer;   // :3106
        lpConstSceneOutputBuffer->LockForRead();
        lpFrustumTestResultsQueue = lpConstSceneOutputBuffer->GetResultsQueue();
        liEventId = lpFrustumTestResultsQueue->GetFirstEvent( &lpFrustumResultEvent, &liFrustumTestEventSize );
    }
    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_FrustumTesting );

    PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );
    {
        const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpFrustumTestResult =   // :3126
            static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>( lpFrustumResultEvent );
        CGS_ASSERT_AT( lpFrustumTestResult->mQueryId.mId == KA_FRUSTUM_QUERY_IDS[ 0 ].mId,
                    "lpFrustumTestResult->mQueryId == KA_FRUSTUM_QUERY_IDS[ FrustumQuery_MainView ]", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3143);

        // ---- filter the main-view result by owner category -----------------
        PerfMonCpu::StartMonitor( miFrustumTestFilterPM );
        FilterFrustumTestResults( lpFrustumTestResult,
                                  lpFilteredEntityData->maWorldEntityIds,
                                  lpFilteredEntityData->maRaceCarEntityIds,
                                  lpFilteredEntityData->maTrafficEntityIds,
                                  lpFilteredEntityData->maPropEntityIds );
        PerfMonCpu::StopMonitor( miFrustumTestFilterPM );

        // ---- every module's dispatch input receives the main view's result ----
        lpWorldEntityInputBuffer->LockForWrite();
        lpWorldEntityInputBuffer->GetSceneResultQueue()->Clear();
        lpWorldEntityInputBuffer->GetSceneResultQueue()->AddEvent( lpFrustumResultEvent, liEventId, liFrustumTestEventSize );
        lpWorldEntityInputBuffer->UnlockForWrite();

        lpRaceCarInputBuffer->LockForWrite();
        lpRaceCarInputBuffer->GetSceneResultQueue()->Clear();
        lpRaceCarInputBuffer->GetSceneResultQueue()->AddEvent( lpFrustumResultEvent, liEventId, liFrustumTestEventSize );
        lpRaceCarInputBuffer->UnlockForWrite();

        lpTrafficInputBuffer_Dispatch->LockForWrite();
        lpTrafficInputBuffer_Dispatch->GetSceneResultQueue()->Clear();
        lpTrafficInputBuffer_Dispatch->GetSceneResultQueue()->AddEvent( lpFrustumResultEvent, liEventId, liFrustumTestEventSize );
        lpTrafficInputBuffer_Dispatch->UnlockForWrite();

        lpPropInputBuffer_Dispatch->LockForWrite();
        lpPropInputBuffer_Dispatch->GetSceneResultQueue()->Clear();
        lpPropInputBuffer_Dispatch->GetSceneResultQueue()->AddEvent( lpFrustumResultEvent, liEventId, liFrustumTestEventSize );
        lpPropInputBuffer_Dispatch->UnlockForWrite();
    }

    // The next event is the first environment-map face's (then the shadow maps').
    liEventId = lpFrustumTestResultsQueue->GetNextEvent( lpFrustumResultEvent, &lpFrustumResultEvent, &liFrustumTestEventSize );

    // ---- traffic pre-dispatch + the vehicle LOD policy ---------------------
    lpTrafficVisibleEntityBuffer->Construct();
    lpTrafficRenderInfoBuffer->Construct();
    lpTrafficVisibleEntityBuffer->maTrafficEntityIds = lpFilteredEntityData->maTrafficEntityIds;
    lpTrafficVisibleEntityBuffer->mCameraPosition = lCameraPosition;

    lpTrafficVisibleEntityBuffer->LockForRead();
    lpTrafficRenderInfoBuffer->LockForWrite();
    mTrafficEntityModule.PreDispatchUpdate( lpTrafficVisibleEntityBuffer, lpTrafficRenderInfoBuffer );
    // `addi r22, r19, 4` @0x827D24B0 -- the array INSIDE the output buffer, not the buffer.
    CalculateVehicleLODs( lpBrnCamera->GetTransform().Pos(), lfMainCameraZoomFactor,
                          lpFilteredEntityData->maRaceCarEntityIds,
                          lpTrafficRenderInfoBuffer->maTrafficRenderInfos );
    lpTrafficRenderInfoBuffer->UnlockForWrite();
    lpTrafficVisibleEntityBuffer->UnlockForRead();

    // ---- the render bridge into every module's dispatch input --------------
    lpWorldEntityInputBuffer->LockForWrite();
    lpPropInputBuffer_Dispatch->LockForWrite();
    lpRaceCarInputBuffer->LockForWrite();
    lpTrafficInputBuffer_Dispatch->LockForWrite();
    BridgeWorldModuleToEntityModules_Render( lpTrafficInputBuffer_Dispatch, lpRaceCarInputBuffer,
                                             lpWorldEntityInputBuffer, lpPropInputBuffer_Dispatch,
                                             lpInput );
    lpTrafficInputBuffer_Dispatch->UnlockForWrite();
    lpRaceCarInputBuffer->UnlockForWrite();
    lpPropInputBuffer_Dispatch->UnlockForWrite();
    lpWorldEntityInputBuffer->UnlockForWrite();

    // ---- camera + fog/key-light shader constants ---------------------------
    // (X360 @0x827BACA8 = the vector setter (id + the vector in v1), @0x827BAD78
    //  = the matrix setter. Ids: 8 = view position, 3 = view-projection, 34 =
    //  modified view-projection, 9 = the UNCLAMPED key light, 12 = the clamped
    //  key light, 18/19 = quadric irradiance.)
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 8, lpBrnCamera->GetTransform().Pos() );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 3, lCameraViewProjection );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 34, lCgsCamera.GetViewProjectionMatrixModified() );

    {
        // Car passes (DWARF :3215..:3218): the key light + irradiance scaled by the car
        // multipliers (this+0x5E1B24 / +0x5E1B28); id 9 takes the unclamped colour, id 12 the
        // [0, white level] clamp.
        Vector3 lScaledKeyLightColour = lKeyLightColour * mfCarKeyLightMultiplier;
        Matrix44 lScaledQuadricIrradianceA( lQuadricIrradianceA.xAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceA.yAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceA.zAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceA.wAxis * mfCarAmbientLightMultiplier );
        Matrix44 lScaledQuadricIrradianceB( lQuadricIrradianceB.xAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceB.yAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceB.zAxis * mfCarAmbientLightMultiplier,
                                            lQuadricIrradianceB.wAxis * mfCarAmbientLightMultiplier );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 9, lScaledKeyLightColour );
        Vector3 lScaledKeyLightColourClamped = rw::math::vpu::Clamp( lScaledKeyLightColour,
            rw::math::vpu::GetVector3_Zero(), Vector3( lfWhiteLevel, lfWhiteLevel, lfWhiteLevel ) );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 12, lScaledKeyLightColourClamped );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 18, lScaledQuadricIrradianceA );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 19, lScaledQuadricIrradianceB );

        if ( lpInput->GetRenderSwitches()->mbRenderRaceCars )
        {
            PerfMonCpu::StartMonitor( miRaceCarGenerateDispListClearPM );
            mRaceCarEntityModule.GenerateDispatchLists(
                lpRaceCarInputBuffer, lpFilteredEntityData->maRaceCarEntityIds,
                lFogScattering, lFogColourPlusWhiteLevel, lCameraPosition,
                KI_RACE_CAR_OBJECT_LIST, KI_RACE_CAR_OPAQUE_MESH_LIST,
                KI_RACE_CAR_TRANSPARENT_MESH_LIST, false );
            PerfMonCpu::StopMonitor( miRaceCarGenerateDispListClearPM );
        }

        if ( lpInput->GetRenderSwitches()->mbRenderTraffic )
        {
            PerfMonCpu::StartMonitor( miTrafficGenerateDispListClearPM );
            // Arg 2 is the array INSIDE the buffer (`addi r22, r19, 4` @0x827D24B0). The four
            // vectors the call site loads into v1..v4 are fog scattering / fog colour + white
            // level / camera POSITION / camera FORWARD (@0x827D27F8..0x827D2810). The three
            // ints are liModelOnlyDisplayList / liOpaqueList / liTransparentList, in order.
            mTrafficEntityModule.GenerateDispatchLists(
                lpTrafficInputBuffer_Dispatch, lpTrafficRenderInfoBuffer->maTrafficRenderInfos,
                lFogScattering, lFogColourPlusWhiteLevel,
                lCameraPosition, lCameraDirection,
                12, 19, 20, mLastCameraInput );
            PerfMonCpu::StopMonitor( miTrafficGenerateDispListClearPM );
        }
    }

    // World passes: the unscaled key light (id 9 unclamped, id 12 clamped) +
    // the unscaled irradiance.
    {
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 9, lKeyLightColour );
        Vector3 lKeyLightColourClamped = rw::math::vpu::Clamp( lKeyLightColour,
            rw::math::vpu::GetVector3_Zero(), Vector3( lfWhiteLevel, lfWhiteLevel, lfWhiteLevel ) );   // :3275
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 12, lKeyLightColourClamped );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 18, lQuadricIrradianceA );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 19, lQuadricIrradianceB );
    }

    if ( lpInput->GetRenderSwitches()->mbRenderWorld )
    {
        PerfMonCpu::StartMonitor( miGenerateDispatchListsPM );
        mWorldEntityModule.GenerateDispatchLists(
            lpWorldEntityInputBuffer, lpFilteredEntityData->maWorldEntityIds,
            lCameraViewProjection, lCameraPosition,
            lCameraDirection, lfMainCameraZoomFactor, &mShaderLodInfo,
            KI_WORLD_OBJECT_LIST, KI_WORLD_SORT_LAYER, KI_WORLD_SORT_KEY,
            KI_WORLD_PREZ_LIST, false );
        PerfMonCpu::StopMonitor( miGenerateDispatchListsPM );
    }

    if ( lpInput->GetRenderSwitches()->mbRenderProps )
    {
        PerfMonCpu::StartMonitor( miPropGenerateDispListClearPM );
        mPropEntityModule.GenerateDispatchLists(
            lpPropInputBuffer_Dispatch, lpFilteredEntityData->maPropEntityIds,
            lCameraViewProjection, lCameraPosition,
            // The trailing pair is (lbRenderingEnvironmentMap, lbRenderCoronas). X360
            // @0x827D294C..58 writes @0x6F = 0 / @0x77 = 1 for the main view.
            lfMainCameraZoomFactor, &mShaderLodInfo, 11, 11, 15, false, true );
        PerfMonCpu::StopMonitor( miPropGenerateDispListClearPM );
    }

    PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderMainScreen );

    // ---- the six environment-map faces -------------------------------------
    if ( lpInput->GetRenderSwitches()->mbRenderEnvironmentMap )
    {
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderEnvMap );

        if ( mbIsInJunkyard )
        {
            mShadowMap.SetConstantsForEnvmap();
        }

        BrnShaderConstantsFrame* lpShaderContantsFrame = lpInput->GetShaderConstantsFrame();   // :3347 (sic)
        lpShaderContantsFrame->SetEnvMapViewPosition( lCameraPosition );

        for ( u32 luFace = 0; luFace < 6; luFace++ )                                             // :3346
        {
            lpDispatchThreadInputBuffer->SetEnvMapFaceRender( luFace, mabEnvMapFaceRender[ luFace ] );

            if ( mabEnvMapFaceRender[ luFace ] )
            {
                CgsGraphics::Camera lCgsCameraEnvFace;                                           // :3367
                const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpFrustumTestResult;   // :3382

                CGS_ASSERT_AT( lpFrustumResultEvent, "lpFrustumResultEvent", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3383 );
                lpFilteredEntityData->Construct();
                lCgsCameraEnvFace = *mEnvironmentMap.GetCamera( static_cast<BrnGraphics::EEnvironmentMapFace>( luFace ) );

                lpFrustumTestResult =
                    static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>( lpFrustumResultEvent );
                CGS_ASSERT_AT( lpFrustumTestResult->mQueryId.mId == KA_FRUSTUM_QUERY_IDS[ 2 + luFace ].mId,
                    "lpFrustumTestResult->mQueryId == KA_FRUSTUM_QUERY_IDS[ FrustumQuery_EnvMap0 + luFace ]",
                    CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3399 );

                PerfMonCpu::StartMonitor( miFrustumTestFilterPM );
                FilterFrustumTestResults( lpFrustumTestResult,
                                          lpFilteredEntityData->maWorldEntityIds,
                                          lpFilteredEntityData->maRaceCarEntityIds,
                                          lpFilteredEntityData->maTrafficEntityIds,
                                          lpFilteredEntityData->maPropEntityIds );
                PerfMonCpu::StopMonitor( miFrustumTestFilterPM );

                lpWorldEntityInputBuffer->LockForWrite();
                lpWorldEntityInputBuffer->GetSceneResultQueue()->Clear();
                lpWorldEntityInputBuffer->GetSceneResultQueue()->AddEvent( lpFrustumResultEvent, liEventId, liFrustumTestEventSize );
                lpWorldEntityInputBuffer->UnlockForWrite();

                lpWorldEntityInputBuffer->LockForWrite();
                CgsGraphics::DispatchFrame* lpWorldModuleDispatchFrame = lpInput->GetDispatchFrame();   // :3404
                lpWorldEntityInputBuffer->SetDispatchFrame( lpWorldModuleDispatchFrame );
                lpWorldEntityInputBuffer->UnlockForWrite();

                // X360 id-8 payload: `lvx128 v1, r30, r20`, r20 = 6170304 == WorldModule +
                //  6168096 (maEnvMapCameras[6] end) == mEnvironmentMap.mCameraPosition -- the
                //  cube centre EnvironmentMap::Update was handed, NOT the dispatch camera.
                CgsGraphics::mShaderConstantTable.SetShaderConstantData( 8, mEnvironmentMap.mCameraPosition );
                CgsGraphics::mShaderConstantTable.SetShaderConstantData( 3, lCgsCameraEnvFace.GetViewProjectionMatrix() );
                CgsGraphics::mShaderConstantTable.SetShaderConstantData( 34, lCgsCameraEnvFace.GetViewProjectionMatrixModified() );

                PerfMonCpu::StartMonitor( miGenerateDispatchListsPM );
                mWorldEntityModule.GenerateDispatchListsForEnvironmentMap(
                    lpWorldEntityInputBuffer, lpFilteredEntityData->maWorldEntityIds,
                    lCgsCameraEnvFace.GetViewProjectionMatrix(), lCameraPosition,
                    &mShaderLodInfo, 5 + luFace, 5 + luFace, 5 + luFace );
                PerfMonCpu::StopMonitor( miGenerateDispatchListsPM );

                PerfMonCpu::StartMonitor( miPropGenerateDispListClearPM );
                mPropEntityModule.GenerateDispatchLists(
                    lpPropInputBuffer_Dispatch, lpFilteredEntityData->maPropEntityIds,
                    lCgsCameraEnvFace.GetViewProjectionMatrix(), lCameraPosition,
                    // Env-map face: X360 @0x827D2C58..70 writes @0x6F = 1 / @0x77 = 0 --
                    // rendering the environment map, and no coronas on it. The LOD zoom is the
                    // literal 1.0f (f30, the constant the zoom clamp above loads from 0x82001C98).
                    1.0f, &mShaderLodInfo, 5 + luFace, 5 + luFace, 5 + luFace, true, false );
                PerfMonCpu::StopMonitor( miPropGenerateDispListClearPM );

                // The far plane the console's cube faces are re-projected with before the face's
                // view-projection is published (0x827D2C88..0x827D2CA8; 10000.0f is the plain
                // .rdata literal at 0x82005D9C).
                lCgsCameraEnvFace.SetFarClipPlane( 10000.0f );
                lCgsCameraEnvFace.SetPerspectiveProjectionMatrixRightHanded();
                lpShaderContantsFrame->SetEnvMapViewProjectionMatrix(
                    static_cast<BrnGraphics::EEnvironmentMapFace>( luFace ),
                    lCgsCameraEnvFace.GetViewProjectionMatrix() );

                liEventId = lpFrustumTestResultsQueue->GetNextEvent( lpFrustumResultEvent, &lpFrustumResultEvent, &liFrustumTestEventSize );
            }
        }

        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderEnvMap );
    }

    // ---- shadow map ---------------------------------------------------------
    if ( mShadowMap.GetRenderShadowMapView() &&
         lpInput->GetRenderSwitches()->mbRenderShadowMap )
    {
        PerfMonCpu::StartMonitor( mGlobalCpuMonitors.miUT_RenderShadowMap );
        GenerateShadowMapDispatchLists(
            lpBrnCamera, lfMainCameraZoomFactor, lpInput,
            lpSceneModuleOutputBuffer, lpWorldEntityInputBuffer, lpRaceCarInputBuffer,
            lpTrafficInputBuffer_Dispatch, lpPropInputBuffer_Dispatch, lpFilteredEntityData, &lxRendererFlags,
            lpFrustumTestResultsQueue, lpFrustumResultEvent, liFrustumTestEventSize, lpTrafficRenderInfoBuffer );
        PerfMonCpu::StopMonitor( mGlobalCpuMonitors.miUT_RenderShadowMap );
    }

    // ---- teardown -----------------------------------------------------------
    lpSceneModuleOutputBuffer->UnlockForRead();
    lpInput->UnlockForRead();

    lpInputBufferStack->DestroyIOBuffer( &lpTrafficVisibleEntityBuffer );
    lpOutputBufferStack->DestroyIOBuffer( &lpTrafficRenderInfoBuffer );
    lpInputBufferStack->DestroyIOBuffer( &lpFilteredEntityData );
    lpInputBufferStack->DestroyIOBuffer( &lpRaceCarInputBuffer );
    lpInputBufferStack->DestroyIOBuffer( &lpSceneInputBuffer_Query );
    lpOutputBufferStack->DestroyIOBuffer( &lpSceneModuleOutputBuffer );
    lpInputBufferStack->DestroyIOBuffer( &lpPropInputBuffer_Dispatch );
    lpInputBufferStack->DestroyIOBuffer( &lpTrafficInputBuffer_Dispatch );

    lpDispatchThreadInputBuffer->SetRendererFlags( 0 );
    CGS_ASSERT_AT( lpDispatchThreadInputBuffer->IsWriteBuffer(),
                "lpDispatchThreadInputBuffer->IsWriteBuffer()", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 3541 );
    lpDispatchThreadInputBuffer->UnlockForWrite();
}

// ============================================================================
// GenerateShadowMapDispatchLists  @ 0x827C96D8  (DWARF BrnWorldModule.cpp:4193, locals :4198..:4358)
//
// One pass per shadow map (three when mbRenderMultipleShadowMaps, else one). Each pass filters
// the frustum-test result of its own query into the entity lists, seeds the enabled modules'
// scene-result queues with it, re-runs the render bridge, binds the shadow map camera's shader
// constants and drives the race car / traffic / world / prop dispatch feeds.
// ============================================================================
void
WorldModule::GenerateShadowMapDispatchLists(
    const BrnDirector::Camera::Camera* lpBrnCamera,
    const f32 lfMainCameraZoomFactor,
    const BrnWorldIO::DispatchInputBuffer* lpInput,
    CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer,
    CgsModule::IOHelper<WorldEntityIO::InputBuffer_GenerateDispatchLists>& lpWorldEntityInputBuffer,
    RaceCarEntityModuleIO::InputBuffer_GenerateDispatchLists* lpRaceCarInputBuffer,
    BrnTraffic::BrnTrafficIO::InputBuffer_Dispatch* lpTrafficInputBuffer_Dispatch,
    PropEntityIO::InputBuffer_Dispatch* lpPropInputBuffer_Dispatch,
    FilteredEntityData* lpFilteredEntityData,
    u32* lpxRendererFlagsOut,
    const CgsSceneManager::SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpFrustumTestResultsQueueIn,
    const CgsModule::Event* lpFrustumTestEventIn,
    s32 liFrustumTestEventSize,
    BrnTraffic::BrnTrafficIO::OutputBuffer_PreDispatch* lpTrafficRenderInfoBuffer )
{
    using namespace CgsDev;

    // :4198 / :4202. ARTIST stores 3 and then, when only one map renders, 1 over it
    // (0x827C9714 / 0x827C9734).
    u32 luShadowMapIndex;
    u32 luNumShadowMapsToRender = KU_NUM_SHADOW_MAPS;
    if ( !mShadowMap.GetRenderMultipleShadowMaps() )
    {
        luNumShadowMapsToRender = 1;
    }

    const CgsModule::Event* lpEvent = lpFrustumTestEventIn;   // :4210
    s32 liEventId = -1;                                       // :4211
    s32 liEventSize = liFrustumTestEventSize;                 // :4212

    for ( luShadowMapIndex = 0; luShadowMapIndex < luNumShadowMapsToRender; ++luShadowMapIndex )
    {
        mShadowMap.SetCurrentShadowMap( luShadowMapIndex );
        lpFilteredEntityData->Construct();

        Matrix44 lCameraViewProjection;    // :4221
        Vector3 lCameraPosition;           // :4222
        Vector3 lCameraDirection;          // :4223

        const CgsGraphics::Camera& lCgsCamera = *mShadowMap.GetCgsShadowMapCamera( static_cast<s32>( luShadowMapIndex ) );  // :4225
        lCameraViewProjection = lCgsCamera.GetViewProjectionMatrix();
        lCameraPosition = lpBrnCamera->GetTransform().wAxis;
        lCameraDirection = lpBrnCamera->GetTransform().zAxis;

        bool lbRenderRaceCars = mShadowMap.GetRenderRaceCarsIntoShadowMap() &&
                                lpInput->GetRenderSwitches()->mbRenderRaceCars;    // :4232
        bool lbRenderTraffic = mShadowMap.GetRenderTrafficIntoShadowMap() &&
                               lpInput->GetRenderSwitches()->mbRenderTraffic;      // :4233
        bool lbRenderProps = mShadowMap.GetRenderPropsIntoShadowMap() &&
                             lpInput->GetRenderSwitches()->mbRenderProps;          // :4234
        bool lbRenderWorld = lpInput->GetRenderSwitches()->mbRenderWorld;          // :4235

        lbRenderRaceCars = lbRenderRaceCars && ( luShadowMapIndex == 0 || !mShadowMap.GetRenderRaceCarsNearOnly() );
        lbRenderTraffic = lbRenderTraffic && ( luShadowMapIndex == 0 || !mShadowMap.GetRenderTrafficNearOnly() );
        lbRenderProps = lbRenderProps && ( luShadowMapIndex == 0 || !mShadowMap.GetRenderPropsNearOnly() );

        CGS_ASSERT_AT( lpEvent, "lpEvent", CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 4269 );
        {
            const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpFrustumTestResult =   // :4256
                static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>( lpEvent );
            CGS_ASSERT_AT( lpFrustumTestResult->mQueryId.mId == KA_FRUSTUM_QUERY_IDS[ 8 + luShadowMapIndex ].mId,
                "lpFrustumTestResult->mQueryId == KA_FRUSTUM_QUERY_IDS[ FrustumQuery_Shadowmap0 + luShadowMapIndex ]",
                CGS_ARTIST_UNITY_BRNWORLDMODULE_CPP_FILE, 4273 );
        }

        PerfMonCpu::StartMonitor( miFrustumTestFilterPM );
        FilterFrustumTestResults( lpEvent,
                                  lpFilteredEntityData->maWorldEntityIds,
                                  lpFilteredEntityData->maRaceCarEntityIds,
                                  lpFilteredEntityData->maTrafficEntityIds,
                                  lpFilteredEntityData->maPropEntityIds );
        PerfMonCpu::StopMonitor( miFrustumTestFilterPM );

        // Seed the enabled modules' dispatch inputs with this map's result.
        lpWorldEntityInputBuffer->LockForWrite();
        lpRaceCarInputBuffer->LockForWrite();
        lpTrafficInputBuffer_Dispatch->LockForWrite();
        lpPropInputBuffer_Dispatch->LockForWrite();
        lpWorldEntityInputBuffer->GetSceneResultQueue()->Clear();
        lpRaceCarInputBuffer->GetSceneResultQueue()->Clear();
        lpTrafficInputBuffer_Dispatch->GetSceneResultQueue()->Clear();
        lpPropInputBuffer_Dispatch->GetSceneResultQueue()->Clear();
        if ( mShadowMap.GetRenderWorldIntoShadowMap() && lpInput->GetRenderSwitches()->mbRenderWorld )
        {
            lpWorldEntityInputBuffer->GetSceneResultQueue()->AddEvent( lpEvent, liEventId, liEventSize );
        }
        if ( lbRenderRaceCars )
        {
            lpRaceCarInputBuffer->GetSceneResultQueue()->AddEvent( lpEvent, liEventId, liEventSize );
        }
        if ( lbRenderTraffic )
        {
            lpTrafficInputBuffer_Dispatch->GetSceneResultQueue()->AddEvent( lpEvent, liEventId, liEventSize );
        }
        if ( lbRenderProps )
        {
            lpPropInputBuffer_Dispatch->GetSceneResultQueue()->AddEvent( lpEvent, liEventId, liEventSize );
        }
        lpWorldEntityInputBuffer->UnlockForWrite();
        lpRaceCarInputBuffer->UnlockForWrite();
        lpTrafficInputBuffer_Dispatch->UnlockForWrite();
        lpPropInputBuffer_Dispatch->UnlockForWrite();

        liEventId = lpFrustumTestResultsQueueIn->GetNextEvent( lpEvent, &lpEvent, &liEventSize );

        // The render bridge for this map.
        lpWorldEntityInputBuffer->LockForWrite();
        lpTrafficInputBuffer_Dispatch->LockForWrite();
        lpRaceCarInputBuffer->LockForWrite();
        lpPropInputBuffer_Dispatch->LockForWrite();
        BridgeWorldModuleToEntityModules_Render( lpTrafficInputBuffer_Dispatch, lpRaceCarInputBuffer,
                                                 lpWorldEntityInputBuffer, lpPropInputBuffer_Dispatch,
                                                 lpInput );
        lpPropInputBuffer_Dispatch->UnlockForWrite();
        lpRaceCarInputBuffer->UnlockForWrite();
        lpTrafficInputBuffer_Dispatch->UnlockForWrite();
        lpWorldEntityInputBuffer->UnlockForWrite();

        mShadowMap.SetRenderingShadowMap( true );

        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 8, lCameraPosition );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 3, lCameraViewProjection );
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 34, lCgsCamera.GetViewProjectionMatrixModified() );

        // :4333..:4336. Front-face lists are the map's index + 2; the back-face lists are the index
        // itself for the first two maps and index + 2 for the third (ARTIST 0x827C9C8C..0x827C9CB0).
        u32 luModelBackFaceCullList = luShadowMapIndex;
        u32 luModelFrontFaceCullList = luShadowMapIndex + 2;
        u32 luMeshBackFaceCullList = luShadowMapIndex;
        u32 luMeshFrontFaceCullList = luShadowMapIndex + 2;
        if ( luShadowMapIndex >= 2 )
        {
            luModelBackFaceCullList = luShadowMapIndex + 2;
            luMeshBackFaceCullList = luShadowMapIndex + 2;
        }

        // :4358, an `s` static: ARTIST reads a .data byte (0x82F30E34, value 1) at 0x827C9CD0.
        static bool sbCullHack = true;

        PerfMonCpu::StartMonitor( miRaceCarGenerateDispListClearPM );
        if ( lbRenderRaceCars )
        {
            // The fog vectors are rw::math::vpu::GetVector4_Zero() (DWARF constants_operation_inline.h:184, a
            // BrnWorldUnity member): one vspltisw 0 in ARTIST (0x827C9CF8).
            mRaceCarEntityModule.GenerateDispatchLists(
                lpRaceCarInputBuffer, lpFilteredEntityData->maRaceCarEntityIds,
                rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(),
                lCameraPosition, luModelFrontFaceCullList, luMeshFrontFaceCullList, luMeshFrontFaceCullList,
                luShadowMapIndex != 0 && sbCullHack && !mbIsInJunkyard );
        }
        PerfMonCpu::StopMonitor( miRaceCarGenerateDispListClearPM );

        PerfMonCpu::StartMonitor( miTrafficGenerateDispListClearPM );
        if ( lbRenderTraffic )
        {
            mTrafficEntityModule.GenerateDispatchLists(
                lpTrafficInputBuffer_Dispatch, lpTrafficRenderInfoBuffer->maTrafficRenderInfos,
                rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(),
                lCameraPosition, lCameraDirection,
                luModelFrontFaceCullList, luMeshFrontFaceCullList, luMeshFrontFaceCullList, *lpBrnCamera );
        }
        PerfMonCpu::StopMonitor( miTrafficGenerateDispListClearPM );

        PerfMonCpu::StartMonitor( miGenerateDispatchListsPM );
        if ( mShadowMap.GetRenderWorldIntoShadowMap() && lbRenderWorld )
        {
            mWorldEntityModule.GenerateDispatchLists(
                lpWorldEntityInputBuffer, lpFilteredEntityData->maWorldEntityIds,
                lCameraViewProjection, lCameraPosition, lCameraDirection, lfMainCameraZoomFactor,
                &mShaderLodInfo, luModelBackFaceCullList, luMeshBackFaceCullList, luMeshBackFaceCullList,
                -1, false );
        }
        PerfMonCpu::StopMonitor( miGenerateDispatchListsPM );

        PerfMonCpu::StartMonitor( miPropGenerateDispListClearPM );
        if ( lbRenderProps )
        {
            mPropEntityModule.GenerateDispatchLists(
                lpPropInputBuffer_Dispatch, lpFilteredEntityData->maPropEntityIds,
                lCameraViewProjection, lCameraPosition, lfMainCameraZoomFactor,
                &mShaderLodInfo, luModelBackFaceCullList, luMeshBackFaceCullList, luMeshBackFaceCullList,
                false, false );
        }
        PerfMonCpu::StopMonitor( miPropGenerateDispListClearPM );

        mShadowMap.SetRenderingShadowMap( false );
    }
}

// =============================================================================
// GenerateShaderConstantsForQuadricIrradiance  @ X360 sub_827B0790   [BODIED]
//
// NAME: the export leaves it unnamed (sub_827B0790, no symbol), but the DecFIGS DWARF
// names it and its whole local set --
// references/DecFIGS/dwarfdump/GameSource/World/BrnWorldModule.cpp:36 (source line 2321):
//     void GenerateShaderConstantsForQuadricIrradiance(
//              const rw::math::vpu::Matrix44& lIrradianceMatrixR,
//              const rw::math::vpu::Matrix44& lIrradianceMatrixG,
//              const rw::math::vpu::Matrix44& lIrradianceMatrixB,
//              Matrix44& lOutQuadricMatrix0, Matrix44& lOutQuadricMatrix1 )
// (the _compile rendering spells the two out-params `const Matrix44&`; they are WRITTEN
// -- 0x827B0B08..0x827B0B48 store eight rows through r6/r7 -- so the const is the known
// lossy half of that rendering, exactly as it is for CalculateVehicleLODs' arrays.)
// Its locals, in DWARF declaration order (cpp:2323..2401 / 2331..2349):
//     Vector4 lIrradiance_1;  Matrix44 lIrradiance_x_y_z_xx;  Matrix44 lIrradiance_xy_yz_zx_yy;
//     const Matrix44* laIrradianceMatrices[3];  Matrix44 lIrradianceQuadricForShaderA/B;
//     uint32_t luChannel; const Matrix44& lIrradianceMatrix;
//     float Cxx, Cyy, Czz, C1, Cx, Cy, Cz, Cxy, Cyz, Czx;
// Its only caller is WorldModule::SetupShaderConstantsBeforeRendering @0x827D1410
// (`bl sub_827B0790` @0x827D1780, the single xref).
//
// WHAT THE ASM DOES. Three inputs = the per-channel (R,G,B) order-2 SH IRRADIANCE
// MATRICES GlobalIrradianceManager::ComputeIrradianceMatrix builds; two outputs = the
// pair of Matrix44 "quadrics" shader constants 18/19 carry, in the form the pixel shaders
// evaluate as
//     E_c(n) = A[0][c]
//            + dot( A[c+1], (n.x, n.y, n.z, n.x*n.x) )
//            + dot( B[c]  , (n.x*n.y, n.y*n.z, n.z*n.x, n.y*n.y) )
//
// r3/r4/r5 are stashed as the three-entry pointer array laIrradianceMatrices
// (@0x827B079C/0x827B07A4/0x827B07B4 -> var_1F8/var_1F4/var_1F0) and the body is a
// three-iteration loop (`addi r8,r8,4` / `cmpwi r8,0xC` / `blt` @0x827B0A18..0x827B0AE0)
// that indexes it with `lwzx r10, r8, r10` @0x827B0878.
//
// Per channel the loop reads exactly TEN elements of the matrix (rows are 16-byte lanes;
// the reads are lvx + a vperm splat, or an lfs off the row copy):
//     row0.x  @var_110[0]   (0x827B08C0)   -> Cxx base    == m00
//     row1.y  @var_D0 +4    (0x827B09D4)   -> Cyy base    == m11
//     row2.z  @var_170+8    (0x827B093C)   -> Czz         == m22
//     row3.w  @var_C0 +0xC  (0x827B08DC)   -> C1  base    == m33
//     row0.w  (vperm w-splat @0x827B089C)  -> Cx  = 2*m03
//     row1.w  (vperm w-splat @0x827B08F4)  -> Cy  = 2*m13
//     row2.w  (vperm w-splat @0x827B08D0)  -> Cz  = 2*m23
//     row0.y  (vperm y-splat @0x827B0954)  -> Cxy = 2*m01
//     row1.z  (vperm z-splat @0x827B0A0C)  -> Cyz = 2*m12
//     row2.x  (vperm x-splat @0x827B0A28)  -> Czx = 2*m20
// the six 2.0f multipliers are six separate (2,0,0,0) stack VecFloats built from
// flt_82001D9C (== 2.0f, DATA_DUMP: `40000000 3F000000 ...`), one per product -- i.e. six
// occurrences of a literal 2.0f in the source that the compiler did not CSE.
//
// and folds Czz into the constant + the two square terms:
//     Cxx -= Czz  (`fsubs f11, f11, f13` @0x827B0940)
//     Cyy -= Czz  (`fsubs f13, f11, f13` @0x827B09EC)
//     C1  += Czz  (`fadds f12, f12, f13` @0x827B094C)
// which is the n.x^2 + n.y^2 + n.z^2 == 1 identity used to drop the z^2 term:
//     m00 x^2 + m11 y^2 + m22 z^2 == (m00-m22) x^2 + (m11-m22) y^2 + m22
// So the packed form is EXACTLY n^T M n for a unit normal (round-trip verified to 4.4e-15 (double)
// over 20000 random unit normals x 3 channels -- work/quadric_roundtrip.py).
//
// The three per-channel results land in
//     lIrradiance_1[luChannel]              (the accumulate-into-a-stack-vector idiom at
//                                            var_1C0: store the running vector, overwrite
//                                            lane luChannel with `stfsx f12, r8, r28`
//                                            @0x827B09D8, reload -- rw's Vector4::SetElem)
//     lIrradiance_x_y_z_xx   row luChannel+1  (var_B0 + luChannel*16, @0x827B09BC)
//     lIrradiance_xy_yz_zx_yy row luChannel   (var_70 + luChannel*16, @0x827B0A70)
// and the tail (@0x827B0AE4..0x827B0B48) assembles the two outputs:
//     A = lIrradiance_x_y_z_xx with row 0 replaced by lIrradiance_1
//     B = lIrradiance_xy_yz_zx_yy with row 3 = (0,0,0,1)  (unk_82181530, the identity's
//         fourth row -- DATA_DUMP pins it at 00000000 00000000 00000000 3F800000)
// The unused working rows are never read. The final stores use the three live
// rows and the explicit constant/identity rows, in original output-store order.
// =============================================================================
namespace BrnWorld
{
void
GenerateShaderConstantsForQuadricIrradiance( const rw::math::vpu::Matrix44& lIrradianceMatrixR,
                                           const rw::math::vpu::Matrix44& lIrradianceMatrixG,
                                           const rw::math::vpu::Matrix44& lIrradianceMatrixB,
                                           Matrix44& lOutQuadricMatrix0,
                                           Matrix44& lOutQuadricMatrix1 )
{
    Vector4 lIrradiance_1;
    lIrradiance_1.SetZero();
    Matrix44 lIrradiance_x_y_z_xx;
    Matrix44 lIrradiance_xy_yz_zx_yy;
    Vector4* const lapLinearRows[3] = { &lIrradiance_x_y_z_xx.yAxis,
        &lIrradiance_x_y_z_xx.zAxis, &lIrradiance_x_y_z_xx.wAxis };
    Vector4* const lapCrossRows[3] = { &lIrradiance_xy_yz_zx_yy.xAxis,
        &lIrradiance_xy_yz_zx_yy.yAxis, &lIrradiance_xy_yz_zx_yy.zAxis };
    const Matrix44* const laIrradianceMatrices[3] =
        { &lIrradianceMatrixR, &lIrradianceMatrixG, &lIrradianceMatrixB };
    for (u32 luChannel = 0; luChannel < 3; ++luChannel)
    {
        const Matrix44& m = *laIrradianceMatrices[luChannel];
        const f32 Czz = m.zAxis.GetZ().GetFloat();
        const f32 Cxx = m.xAxis.GetX().GetFloat() - Czz;
        const f32 Cyy = m.yAxis.GetY().GetFloat() - Czz;
        const f32 C1 = m.wAxis.GetW().GetFloat() + Czz;
        // These six products are VMX on ARTIST, before their scalar extraction.
        const Vector4 lTwo(2.0f, 2.0f, 2.0f, 2.0f);
        const Vector4 lCx(__vmulfp(__vspltw(m.xAxis.GetVector(), 3), lTwo.GetVector()));
        const Vector4 lCy(__vmulfp(__vspltw(m.yAxis.GetVector(), 3), lTwo.GetVector()));
        const Vector4 lCz(__vmulfp(__vspltw(m.zAxis.GetVector(), 3), lTwo.GetVector()));
        const Vector4 lCxy(__vmulfp(__vspltw(m.xAxis.GetVector(), 1), lTwo.GetVector()));
        const Vector4 lCyz(__vmulfp(__vspltw(m.yAxis.GetVector(), 2), lTwo.GetVector()));
        const Vector4 lCzx(__vmulfp(__vspltw(m.zAxis.GetVector(), 0), lTwo.GetVector()));
        const f32 Cx = lCx.GetX().GetFloat();
        const f32 Cy = lCy.GetX().GetFloat();
        const f32 Cz = lCz.GetX().GetFloat();
        const f32 Cxy = lCxy.GetX().GetFloat();
        const f32 Cyz = lCyz.GetX().GetFloat();
        const f32 Czx = lCzx.GetX().GetFloat();
        lIrradiance_1.SetComponent(luChannel, C1);
        *lapLinearRows[luChannel] = Vector4(Cx, Cy, Cz, Cxx);
        *lapCrossRows[luChannel] = Vector4(Cxy, Cyz, Czx, Cyy);
    }
    // Preserve the original row-store order, including B.w before B.xyz.
    lOutQuadricMatrix0.xAxis = lIrradiance_1;
    lOutQuadricMatrix0.yAxis = lIrradiance_x_y_z_xx.yAxis;
    lOutQuadricMatrix0.zAxis = lIrradiance_x_y_z_xx.zAxis;
    lOutQuadricMatrix0.wAxis = lIrradiance_x_y_z_xx.wAxis;
    lOutQuadricMatrix1.wAxis = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
    lOutQuadricMatrix1.xAxis = lIrradiance_xy_yz_zx_yy.xAxis;
    lOutQuadricMatrix1.yAxis = lIrradiance_xy_yz_zx_yy.yAxis;
    lOutQuadricMatrix1.zAxis = lIrradiance_xy_yz_zx_yy.zAxis;
}
}   // namespace BrnWorld

// =============================================================================
// WorldModule::SetupShaderConstantsBeforeRendering  @ X360 0x827D1410   [BODIED]
//
// The frame's GLOBAL shading publish: ask the environment manager for the blended
// sky / scattering / key-light / cloud / irradiance set, then write it into (a) the
// global runtime shader-constant register CgsGraphics::mShaderConstantTable, (b) the
// renderer's per-frame BrnShaderConstantsFrame, and (c) the world module's dispatch
// OUTPUT buffer (the copy the per-pass car/world legs of GenerateDispatchLists read
// back). Its only console caller is WorldModule::GenerateDispatchLists @0x827D1CE8
// (`bl` @0x827D20B0, the single xref).
//
// ---- SIGNATURE (asm prologue + DWARF, NOT the pseudocode) --------------------------
// DecFIGS references/DecFIGS/dwarfdump/GameSource/World/BrnWorldModule.h:677 and
// _compile/BrnWorldUnity.cpp:7634 (source BrnWorldModule.cpp:2436):
//     void WorldModule::SetupShaderConstantsBeforeRendering(
//              const rw::math::vpu::Matrix44&       lCameraViewProjection,
//              const rw::math::vpu::Matrix44Affine& lCameraTransform,
//              const float32_t                      lfGameTime,
//              const float32_t                      lfSimTime,
//              BrnShaderConstantsFrame*             lpOutputShaderConstants,
//              DispatchOutputBuffer*                lpOutputBuffer )
// The prologue agrees and pins the PPC slot assignment: r3=this, r4->r24, r5->r25,
// f1 (slot 4, its GPR r6 SKIPPED), f2 (slot 5, r7 SKIPPED), r8->r26, r9->r22. The call
// site closes it: @0x827D2098-0x827D20AC loads r4 = the local Matrix44 copied out of
// gDispatchCamera+0x80..0xB0 (GetViewProjectionMatrix), r5 = the director Camera* (whose
// mTransform is at +0x00, so the Camera* IS the Matrix44Affine&), f1 = GetGameTime(),
// f2 = GetSimTime() (`fmr f2, f31`), r8 = GetShaderConstantsFrame(), r9 = the dispatch
// OUTPUT buffer that is LockForWrite'd around the call. Hex-Rays renders the whole thing
// as `int SetupShaderConstantsBeforeRendering()` -- ZERO parameters -- which is why the
// pre-existing PC declaration (frame, simTime, gameTime) was three arguments short AND
// had the two floats the wrong way round.
//
// ⚠ The two floats are (GAME, SIM) in that order. The old PC decl said (sim, game).
//
// ---- THE 26 OUT-PARAMS OF EnvironmentManager::GenerateShaderConstants @0x827D0098 ----
// DWARF BrnEnvironmentManager.h:398 gives the 26 reference types; this caller's STORE
// SITES give what each one is. The X360 parameter area is 8-BYTE slots (PPC64), base
// r1+0x14, so the stack arguments are slot n at 0x14+(n-1)*8 -- 0x54, 0x5C, ... 0xE4,
// exactly the 19 `stw` targets @0x827D1488..0x827D1544. Hex-Rays assumes 4-byte slots and
// therefore invents 62 arguments (v122..v140 are its uninitialised phantom args 9..27).
//
//  #  reg/slot  local(sp)  DWARF type + name                where THIS function stores it
//  -- --------- ---------- -------------------------------- ---------------------------------
//   1 r4        var_2B0    Vector4& lSky_TopColourDrk       frame +0x2B0 mTopColourDrk
//   2 r5        var_260    Vector4& lSky_HorColourPow       table 33 (SkyReflectionColour);
//                                                           frame +0x2C0 mHorColourPow
//   3 r6        var_250    Vector4& lSky_SunColourPow       frame +0x2D0 mSunColourPow
//   4 r7        var_2F0    Vector3& lSky_HorBleedSclPow     frame +0x2E0 mHorBleedSclPow
//   5 r8        var_1B0    Vector4& lScatt_HorColourPow     (NOT CONSUMED HERE)
//   6 r9        var_3E0    Vector4& lScatt_TopColourDrk     .xyz -> lFogColourPlusWhiteLevel
//                                                           (table 28 + output SetFogColour...)
//   7 r10       var_1C0    Vector4& lScatt_SunColourPow     (NOT CONSUMED HERE)
//   8 sp+0x54   var_1A0    Vector3& lScatt_HorBleedSclPow   (NOT CONSUMED HERE)
//   9 sp+0x5C   var_2A0    Vector4& lScatt_Coeffs           table 27 (ScattCoeffs);
//                                                           frame +0x2F0; output SetFogScattering
//  10 sp+0x64   var_270    Vector3& lKeyLightDirection      table 10; frame +0x220;
//                                                           output SetKeyLightDirection
//  11 sp+0x6C   var_290    Vector3& lKeyLightColour         table 9; table 12 (clamped);
//                                                           frame +0x230; output SetKeyLightColour
//  12 sp+0x74   var_2D0    Vector3& lKeyLightSpecularColour table 11
//  13 sp+0x7C   var_1E0    Vector3& laCloudLiteColours[0]   frame +0x260 mCloudLiteColour0 (w=1)
//  14 sp+0x84   var_1D0    Vector3& laCloudLiteColours[1]   (NOT CONSUMED HERE)
//  15 sp+0x8C   var_200    Vector3& laCloudDarkColours[0]   frame +0x250 mCloudDarkColour0 (w=1)
//  16 sp+0x94   var_1F0    Vector3& laCloudDarkColours[1]   (NOT CONSUMED HERE)
//  17 sp+0x9C   var_240    Vector4& laCloudScaleAndOffsets[0] frame +0x270
//  18 sp+0xA4   var_360    Vector2& lCloudOpacity           frame +0x2A0 = (x, y, 0, 0)
//  19 sp+0xAC   var_350    Vector2& lCloudNegativeDensity   frame +0x280 = (1-x, 1-y, 0, 0)
//  20 sp+0xB4   var_340    Vector2& lCloudFeathering        frame +0x290 = (1/x, 1/y, 0, 0)
//  21 sp+0xBC   var_3B0    float32_t& lfWhiteLevel          f31 everywhere; frame +0x318;
//                                                           table 28.w / 29; output SetWhiteLevel
//  22 sp+0xC4   var_110    Matrix44& lIrradianceMatrixR     -> the quadric packer (r3)
//  23 sp+0xCC   var_150    Matrix44& lIrradianceMatrixG     -> the quadric packer (r4)
//  24 sp+0xD4   var_190    Matrix44& lIrradianceMatrixB     -> the quadric packer (r5)
//  25 sp+0xDC   var_2C0    Vector3& lAverageIrradianceColour output SetAverageIrradianceColour
//  26 sp+0xE4   var_280    Vector3& lUnbiasedKeyLightDirection frame +0x300
//
// THREE INDEPENDENT NAME CONFIRMATIONS that the ordering above is right, not guessed:
//   * #19 is named lCloudNegativeDensity and the store is 1 - it, into mCloudLayerDensity;
//   * #20 is named lCloudFeathering and the store is 1 / it, into mCloudLayerInvFeather;
//   * #15/#13 land in mCloudDarkColour0 / mCloudLiteColour0 respectively, which is what
//     tells lite from dark (they are otherwise the same type in adjacent slots).
//
// ---- WHAT IS PUBLISHED --------------------------------------------------------------
//  mShaderConstantTable slots (in the console's write order):
//     8  ViewPosition            = lCameraTransform.Pos()  (`lvx128 v125, r25, 0x30`)
//     9  KeyLightColour          = lKeyLightColour
//    10  KeyLightDirection       = lKeyLightDirection
//    11  KeyLightSpecularColour  = lKeyLightSpecularColour
//    12  KeyLightClampedColour   = min(max(colour,0), whiteLevel) (`vmaxfp128`+`vminfp`,
//                                  the clamp vector being (wl,wl,wl,0) so .w comes out 0)
//    13  Time                    = (lSimTime, lGameTime, 0, 0)     <-- x is SIM, y is GAME
//     0..4  the five ENGINE matrix slots, reset to the IDENTITY (five inlined
//           GetMatrix44_Identity temporaries built from gIVector + unk_82181510/20/30,
//           whose four rows DATA_DUMP pins as (1,0,0,0)/(0,1,0,0)/(0,0,1,0)/(0,0,0,1)).
//           Slot 3 is ViewProjection: GenerateDispatchLists re-publishes 3/34 from the
//           dispatch camera IMMEDIATELY after this call, which is why resetting it here
//           is harmless -- and why this call must stay AHEAD of that publish.
//    18/19 IrradianceQuadricA/B  = GenerateShaderConstantsForQuadricIrradiance(R,G,B)
//    27  ScattCoeffs             = lScatt_Coeffs
//    28  FogColourPlusWhiteLevel = (lScatt_TopColourDrk.xyz, whiteLevel)
//    29  HDRConstants            = (whiteLevel, 1/whiteLevel, 0, 0)
//    33  SkyReflectionColour     = lSky_HorColourPow
//  the BrnShaderConstantsFrame, in the console's store order:
//    +0x000 ViewProjection, +0x050 CameraTransform, +0x040 ViewPosition,
//    +0x220 KeyLightDirection, +0x230 KeyLightColour, +0x2B0 TopColourDrk,
//    +0x2C0 HorColourPow, +0x2D0 SunColourPow, +0x2E0 HorBleedSclPow,
//    +0x250 CloudDarkColour0, +0x260 CloudLiteColour0, +0x270 CloudTexScaleAndOffsets0,
//    +0x2A0 CloudLayerOpacity, +0x280 CloudLayerDensity, +0x290 CloudLayerInvFeather,
//    +0x310 CloudDistanceCurve, +0x314 GameTime, +0x318 WhiteLevel,
//    +0x2F0 FogScattering, +0x300 UnbiasedKeyLightDirection.
//    mCloudLayerRadii (+0x240) is the ONE frame member this function does not write.
//  the DispatchOutputBuffer: FogColourPlusWhiteLevel, FogScattering, KeyLightDirection,
//    KeyLightColour, QuadricIrradianceA, QuadricIrradianceB, AverageIrradianceColour,
//    WhiteLevel -- all eight members, in that order.
//
// LOCK DISCIPLINE. The console does NOT open either lock here: every frame setter it
// emitted out-of-line carries `Assert(true == mbLockedForWriting)` (twelve surviving
// checks of this+0x31C, the redundant ones CSE'd away), i.e. the CALLER must have the
// frame write-locked, and GenerateDispatchLists brackets the call with the output
// buffer's IOBuffer::LockForWrite / UnlockForWrite (@0x827D2074 / @0x827D20B8).
//
// PERF MONITORS: none. The asm contains no PerfMonCpu call; the UT_RenderMainScreen /
// UT_RenderFX brackets around it live in the caller.
//
// +0x310 mfCloudDistanceCurve comes from `lfsx f30, r23, 0x1E7650` -- WorldModule +
// 0x1E7650 == mEnvironmentManager (WorldModule+0x1E6F60) + 0x6F0, which the committed
// BrnEnvironmentManager.h:211 already names mfCloudDistanceCurve (Construct seeds 1.0f).
// The console reads the member directly; the PC reads it through the accessor added for
// this wave (the member is private in the recon header).
// =============================================================================
void
WorldModule::SetupShaderConstantsBeforeRendering( const rw::math::vpu::Matrix44& lCameraViewProjection,
                                                  const rw::math::vpu::Matrix44Affine& lCameraTransform,
                                                  const f32 lfGameTime,
                                                  const f32 lfSimTime,
                                                  BrnShaderConstantsFrame* lpOutputShaderConstants,
                                                  BrnWorldIO::DispatchOutputBuffer* lpOutputBuffer )
{
    // DWARF BrnWorldModule.cpp:2436..:2439. ARTIST builds both VecFloats in memory (0x827D1434 / 0x827D143C: the
    // float at lane 0, three zero stores) and lTime from the zero vector with SetX then SetY (vrlimi128 masks 8 / 4,
    // 0x827D14E8 / 0x827D1558): x is the SIM time, y the GAME time.
    VecFloat lSimTime;
    VecFloat lGameTime;
    Vector4 lTime;
    Vector3 lCameraPosition;
    lSimTime = lfSimTime;
    lGameTime = lfGameTime;
    lTime.SetZero();
    lTime.SetX( lSimTime );
    lTime.SetY( lGameTime );

    // `lvx128 v125, r25, 0x30` -- the camera transform's translation row.
    lCameraPosition = lCameraTransform.Pos();

    // ---- the environment manager's blended set (DWARF :2453..:2476) -------------------
    Vector4  lSky_TopColourDrk;
    Vector4  lSky_HorColourPow;
    Vector4  lSky_SunColourPow;
    Vector3  lSky_HorBleedSclPow;
    Vector4  lScatt_HorColourPow;
    Vector4  lScatt_TopColourDrk;
    Vector4  lScatt_SunColourPow;
    Vector3  lScatt_HorBleedSclPow;
    Vector4  lScatt_Coeffs;
    Vector3  lKeyLightDirection;
    Vector3  lKeyLightColour;
    Vector3  lKeyLightSpecularColour;
    Vector3  laCloudLiteColours[ 2 ];
    Vector3  laCloudDarkColours[ 2 ];
    Vector4  laCloudScaleAndOffsets[ 2 ];
    Vector2  lCloudOpacity;
    Vector2  lCloudNegativeDensity;
    Vector2  lCloudFeathering;
    Matrix44 lIrradianceMatrixR;
    Matrix44 lIrradianceMatrixG;
    Matrix44 lIrradianceMatrixB;
    Vector3  lAverageIrradianceColour;
    Vector3  lUnbiasedKeyLightDirection;
    f32      lfWhiteLevel;

    // The 26 out-params, in the asm's argument order (see the table in the banner). The
    // console leaves every one of them UNINITIALISED on entry -- GenerateShaderConstants
    // writes all 26 unconditionally.
    mEnvironmentManager.GenerateShaderConstants(
        lSky_TopColourDrk, lSky_HorColourPow, lSky_SunColourPow, lSky_HorBleedSclPow,
        lScatt_HorColourPow, lScatt_TopColourDrk, lScatt_SunColourPow, lScatt_HorBleedSclPow,
        lScatt_Coeffs,
        lKeyLightDirection, lKeyLightColour, lKeyLightSpecularColour,
        laCloudLiteColours[ 0 ], laCloudLiteColours[ 1 ],
        laCloudDarkColours[ 0 ], laCloudDarkColours[ 1 ],
        laCloudScaleAndOffsets[ 0 ],
        lCloudOpacity, lCloudNegativeDensity, lCloudFeathering,
        lfWhiteLevel,
        lIrradianceMatrixR, lIrradianceMatrixG, lIrradianceMatrixB,
        lAverageIrradianceColour, lUnbiasedKeyLightDirection );

    // `vmaxfp128 v13, v126, v127` (v127 == 0) then `vminfp v1, v13, v0` with
    // v0 = (whiteLevel, whiteLevel, whiteLevel, 0.0f) -- so the w lane comes out 0
    // whatever the manager left in it. DWARF :2505 is the first statement after the call: ARTIST builds the
    // ceiling's lanes (0x827D1578..0x827D1594) before the first SetShaderConstantData.
    Vector3 lKeyLightClampedColour = rw::math::vpu::Clamp( lKeyLightColour,
        rw::math::vpu::GetVector3_Zero(), Vector3( lfWhiteLevel, lfWhiteLevel, lfWhiteLevel ) );

    ::ShaderConstantTable& lrTable = CgsGraphics::mShaderConstantTable;

    // ---- the global shader-constant register -----------------------------------------
    lrTable.SetShaderConstantData(  8, lCameraPosition );
    lrTable.SetShaderConstantData(  9, lKeyLightColour );
    lrTable.SetShaderConstantData( 10, lKeyLightDirection );
    lrTable.SetShaderConstantData( 11, lKeyLightSpecularColour );

    lrTable.SetShaderConstantData( 12, lKeyLightClampedColour );

    lrTable.SetShaderConstantData( 13, lTime );

    // The five ENGINE matrix slots, reset to the identity for the frame: five unrolled calls
    // (0x827D160C..0x827D1728), each on its own identity temporary built from the four unit-axis rows
    // (DWARF lists GetMatrix44_Identity five times and no local for it). INTERIM: rwmath has no
    // rw::math::vpu::GetMatrix44_Identity yet (constants_operation_inline.h:235, request world r13); with
    // `lrTable.SetShaderConstantData( N, rw::math::vpu::GetMatrix44_Identity() )` the function is exact in
    // BrnWorldUnity (measured with a local stand-in); the one reused local keeps the instructions but not
    // the frame layout (the five temporaries pool into one slot that lQuadricIrradianceB then shares).
    Matrix44 lIdentity;
    lIdentity.SetIdentity(); lrTable.SetShaderConstantData( 0, lIdentity );
    lIdentity.SetIdentity(); lrTable.SetShaderConstantData( 1, lIdentity );
    lIdentity.SetIdentity(); lrTable.SetShaderConstantData( 2, lIdentity );
    lIdentity.SetIdentity(); lrTable.SetShaderConstantData( 3, lIdentity );
    lIdentity.SetIdentity(); lrTable.SetShaderConstantData( 4, lIdentity );

    Matrix44 lQuadricIrradianceA;
    Matrix44 lQuadricIrradianceB;
    GenerateShaderConstantsForQuadricIrradiance( lIrradianceMatrixR, lIrradianceMatrixG,
                                                 lIrradianceMatrixB,
                                                 lQuadricIrradianceA, lQuadricIrradianceB );
    lrTable.SetShaderConstantData( 18, lQuadricIrradianceA );
    lrTable.SetShaderConstantData( 19, lQuadricIrradianceB );

    // xyz copied lane by lane (0x827D17A8..0x827D17D4: three lfs / stfs), the white level in w; the HDR vector
    // is (white level, 1 / white level, 0, 0) (flt_82001C98 == 1.0f, flt_82001CC0 == 0.0f). ARTIST builds both
    // before the slot 27 call (0x827D17A8..0x827D17F4 precede the `bl` at 0x827D17F8), and the HDR vector takes
    // lScatt_TopColourDrk's stack slot once that is dead.
    Vector4 lFogColourPlusWhiteLevel( lScatt_TopColourDrk.GetX(), lScatt_TopColourDrk.GetY(),
                                      lScatt_TopColourDrk.GetZ(), lfWhiteLevel );
    Vector4 lHDRConstants( lfWhiteLevel, 1.0f / lfWhiteLevel, 0.0f, 0.0f );

    lrTable.SetShaderConstantData( 27, lScatt_Coeffs );
    lrTable.SetShaderConstantData( 28, lFogColourPlusWhiteLevel );
    lrTable.SetShaderConstantData( 29, lHDRConstants );

    Vector4 lSkyReflectionColour = lSky_HorColourPow;
    lrTable.SetShaderConstantData( 33, lSkyReflectionColour );

    // ---- the renderer's per-frame constants frame (caller holds the write lock) -------
    lpOutputShaderConstants->SetViewProjectionMatrix( lCameraViewProjection );
    lpOutputShaderConstants->SetCameraTransform( lCameraTransform );
    lpOutputShaderConstants->SetViewPosition( lCameraPosition );
    lpOutputShaderConstants->SetKeyLightDirection( lKeyLightDirection );
    lpOutputShaderConstants->SetKeyLightColour( lKeyLightColour );
    lpOutputShaderConstants->SetTopColourDrk( lSky_TopColourDrk );
    lpOutputShaderConstants->SetHorColourPow( lSkyReflectionColour );
    lpOutputShaderConstants->SetSunColourPow( lSky_SunColourPow );
    lpOutputShaderConstants->SetHorBleedSclPow( lSky_HorBleedSclPow );

    // The two cloud colours go in as Vector4 with w == 1.0f: the console stores a 16-byte
    // vector built at var_3C0 by copying the Vector3 and then `stfs f29, var_3B4` with
    // f29 == flt_82001C98 == 1.0f (@0x827D19C8/0x827D19CC and @0x827D1A10/0x827D1A14).
    lpOutputShaderConstants->SetCloudDarkColour0(Vector4(laCloudDarkColours[0], 1.0f));
    lpOutputShaderConstants->SetCloudLiteColour0(Vector4(laCloudLiteColours[0], 1.0f));
    lpOutputShaderConstants->SetCloudTextureScaleAndOffsets0( laCloudScaleAndOffsets[ 0 ] );

    lpOutputShaderConstants->SetCloudLayerOpacity( Vector4( lCloudOpacity.mV.v[0],
                                                           lCloudOpacity.mV.v[1], 0.0f, 0.0f ) );
    lpOutputShaderConstants->SetCloudLayerDensity( Vector4( 1.0f - lCloudNegativeDensity.mV.v[0],
                                                           1.0f - lCloudNegativeDensity.mV.v[1],
                                                           0.0f, 0.0f ) );
    lpOutputShaderConstants->SetCloudLayerInvFeather( Vector4( 1.0f / lCloudFeathering.mV.v[0],
                                                              1.0f / lCloudFeathering.mV.v[1],
                                                              0.0f, 0.0f ) );
    lpOutputShaderConstants->SetCloudDistanceCurve( mEnvironmentManager.GetCloudDistanceCurve() );

    lpOutputShaderConstants->SetFogScattering( lScatt_Coeffs );
    lpOutputShaderConstants->SetGameTime( lGameTime );
    lpOutputShaderConstants->SetWhiteLevel( lfWhiteLevel );
    lpOutputShaderConstants->SetUnbiasedKeyLightDirection( lUnbiasedKeyLightDirection );

    // ---- the dispatch output buffer (caller holds the IOBuffer write lock) -----------
    lpOutputBuffer->SetFogColourPlusWhiteLevel( lFogColourPlusWhiteLevel );
    lpOutputBuffer->SetFogScattering( lScatt_Coeffs );
    lpOutputBuffer->SetKeyLightDirection( lKeyLightDirection );
    lpOutputBuffer->SetKeyLightColour( lKeyLightColour );
    lpOutputBuffer->SetQuadricIrradianceA( lQuadricIrradianceA );
    lpOutputBuffer->SetQuadricIrradianceB( lQuadricIrradianceB );
    lpOutputBuffer->SetAverageIrradianceColour( lAverageIrradianceColour );
    lpOutputBuffer->SetWhiteLevel( lfWhiteLevel );
}

// (PublishWorldShadingConstantsBringUp RETIRED 2026-08-16, env-manager go-live wave.
//  Its ten hard-coded shader-constant slots -- 9/10/11/12/13/18/19/27/28/29/33, derived
//  offline from the shipped noon keyframe ENV_KF_Paradise_ingame_junk_city_1200 -- are a
//  STRICT SUBSET of what the real console producer publishes, and that producer is now
//  reconstructed and live: WorldModule::SetupShaderConstantsBeforeRendering @0x827D1410,
//  called from GenerateDispatchListsBringUp immediately before the 8/3/34 camera-constant
//  publish. Coverage, slot by slot:
//     9 KeyLightColour, 10 KeyLightDirection, 11 KeyLightSpecularColour,
//    12 KeyLightClampedColour, 13 Time, 18/19 IrradianceQuadricA/B, 27 ScattCoeffs,
//    28 FogColourPlusWhiteLevel, 29 HDRConstants, 33 SkyReflectionColour -- all published,
//    plus 8 ViewPosition and the engine matrix slots 0..4 the bring-up never wrote.
//  The bring-up's shadow block was already retired 2026-08-12; the real producer does not
//  write c14..c17 at all, so that retirement now holds by construction.
//
//  EXPECTED VISUAL DELTA, so it is not misread as a regression: the KEY LIGHT DIRECTION
//  moves. The bring-up chose (0.406, -0.812, 0.419); the real value is
//  EnvironmentSettings::ComputeKeyLightDirection @0x82678AB0 at the manager's time of day
//  with the keyframe rig angles (rig 45 deg, tilt 20 deg at horizon / 50 deg at midday) --
//  (-0.60917, -0.66981, -0.42458) at 12:00 and (-0.424578, -0.669810, -0.609170) at the
//  Construct default 13:00 exactly (46800.0 s; the shipped log's tod=46800.9 reads
//  (-0.42452, -0.66982, -0.60920)). (CORRECTED 2026-08-20, DMV look-dev wave: the Z lane was
//  POSITIVE here until ComputeKeyLightDirection's two row-vector products were un-transposed
//  -- see the XMMatrixRotationX/Y vpermwi128 decode in BrnEnvironmentUtil.cpp. The sun
//  therefore now travels the mirrored-in-Z arc, which is the console's.)
//  The world's shading AND the shadow direction change accordingly, and the sun in
//  the sky dome only agrees once BrnRendererModule::PublishSkyConstantsBringUp is retired
//  in favour of gBrnWorldShaderConstantsFrameBringUp.
//  The other documented delta is IrradianceQuadricB row 3: the bring-up carried (0,0,0,0),
//  the console writes (0,0,0,1). Nothing consumes that row.)
