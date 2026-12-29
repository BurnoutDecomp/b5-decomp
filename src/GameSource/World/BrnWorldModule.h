#pragma once

// Native World-module ownership and lifecycle. ARTIST WorldModule's C++
// constructor (827E5998) names the embedded fleet and vtable order; its engine
// Construct (827CF540) supplies the stage, monitor, and shader-policy defaults.
// DecFIGS corroborates the named member declarations. The contained modules
// must recover their own native layouts before the full World extent closes.

// Order from ARTIST: the world bridge unity's start-up table opens with these headers' constants (0x82CD27A0..0x82CD27F8).
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"     // CgsModule::ModuleSingleBuffered base
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"   // CgsModule::EventReceiverQueue<N,16>
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // CgsResource::ResourceHandle
#include "GameSource/World/DebugComponents/BrnSkyDebugComponent.h"     // EnvironmentSettings::DebugComponent (mSkyDebugComponent)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                 // Camera (mLastCameraInput)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModule.h" // CgsSceneManager::SceneManagerModule
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"     // SceneManagerIO::OutputBuffer (complete type: the
                                                                       // EntityModulePrePhysicsUpdate / dispatch decls below
                                                                       // name its NESTED SceneQueryResultsQueue, which a
                                                                       // forward decl cannot supply -- self-containment fix
                                                                       // surfaced by the world-module mount into BrnGameModule)
#include "GameSource/BurnoutConstants.h"                               // EActiveRaceCarIndex
#include "GameSource/World/BrnWorldSharedConstants.h"                  // BrnWorld::CarControl (maeCarControls)
#include "GameSource/Game/BrnGlobalCpuMonitors.h"                      // BrnCpuMonitors
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/AI/BrnAIModule.h"   // before the traffic and physics modules: their words follow its own in ARTIST (0x8201480C, 0x820BA73C)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo_Inline.h"   // 0x820CA520 (0.5), 0x820CDB68 in the bridges unit
#include "GameSource/World/CrashModule/BrnCrashModule.h"   // 0x820CA524 (5.0), ahead of the physics module's 0x820CA528
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModule.h"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModule.h"
#include "GameSource/World/Trigger/BrnTriggerEntityModule.h"
#include "GameSource/Physics/BrnPhysicsModule.h"
#include "GameSource/World/EnvironmentManager/BrnEnvironmentManager.h"
#include "GameSource/World/CrashModule/BrnCrashModule.h"
#include "GameSource/World/EnvironmentMap/BrnEnvironmentMap.h"
#include "GameSource/World/ShadowMap/BrnShadowMap.h"
#include "GameSource/World/DebugComponents/BrnWorldDebugComponent.h"
#include "GameSource/World/BrnWorldModuleIO.h"
#include "GameSource/World/BrnWorldModuleIO_DispatchInputBuffer.h"   // BrnWorldIO::DispatchInputBuffer
#include "GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.h"  // BrnWorldIO::DispatchOutputBuffer                         // BrnWorldIO::UpdateOutputBuffer (real home)

#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"                      // BrnAI::AIModuleIO::OutputBuffer
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"  // RaceCarEntityModuleIO::InputBuffer_PrePhysics / _PostPhysics
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h"        // PropEntityIO::InputBuffer_PrePhysics
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                                        // BrnPhysics::PhysicsModuleIO::InputBuffer
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleIO.h"        // CrashIO::OutputBuffer_PreScene
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"                                        // AIModuleIO::InputBuffer
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"       // BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene
#include "SharedClasses/BrnSharedConstants.h"                                                // BrnUpdateSet
#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"          // WorldEntityIO::InputBuffer_PreScene
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h"      // TriggerEntityModuleIO::InputBuffer_PreScene

namespace BrnWorldIO { struct DispatchInputBuffer; }
namespace CgsModule { template <class BufferType> struct IOHelper; }
namespace CgsMemory { class LinearMalloc; }
struct BrnShaderConstantsFrame;
namespace BrnTraffic { namespace BrnTrafficIO { struct TrafficToRaceCarInterface_PreScene; class InputBuffer_PostPhysics; class InputBuffer_PostScene; class OutputBuffer_PostScene; class InputBuffer_PreScene; class OutputBuffer_PreScene; class OutputBuffer_PostPhysics; } }
namespace BrnWorld { namespace CrashModuleIO { class OutputBuffer_PostScene; } }
namespace BrnWorld { namespace CrashIO { struct InputBuffer_PostPhysics; struct OutputBuffer_PostPhysics; struct InputBuffer_PreScene; struct OutputBuffer_PreScene; } }
namespace BrnPhysics { namespace PhysicsModuleIO { class OutputBuffer; } }

namespace BrnWorld
{
    // Original ARTIST writable quality LOD table (0x82F307B4).
    extern f32 KA_VEHICLE_QUALITY_LOD_DISTANCE[5];

    // ------------------------------------------------------------------------
    // FilteredEntityData  (DWARF BrnWorldModule.h:86) -- the per-dispatch
    // frustum-filter result buffer: the visible entity ids split by owner
    // category, filled by WorldModule::FilterFrustumTestResults and consumed by
    // each module's GenerateDispatchLists.
    // ------------------------------------------------------------------------
    struct FilteredEntityData : public CgsModule::IOBuffer
    {
        void Construct()   // :89
        {
            maWorldEntityIds.Construct();
            maRaceCarEntityIds.Construct();
            maTrafficEntityIds.Construct();
            maPropEntityIds.Construct();
        }

        void Clear()       // :98
        {
            maWorldEntityIds.Clear();
            maRaceCarEntityIds.Clear();
            maTrafficEntityIds.Clear();
            maPropEntityIds.Clear();
        }

        void Destruct() {} // :107

        CgsContainers::Array<CgsSceneManager::EntityId, 4500u> maWorldEntityIds;    // :109
        CgsContainers::Array<CgsSceneManager::EntityId, 32u>   maRaceCarEntityIds;  // :110
        CgsContainers::Array<CgsSceneManager::EntityId, 650u>  maTrafficEntityIds;  // :111
        CgsContainers::Array<CgsSceneManager::EntityId, 5400u> maPropEntityIds;     // :112
    };
}   // namespace BrnWorld

// ------------------------------------------------------------------------
// WorldModule  (DWARF BrnWorldModule.h:124: `struct WorldModule : public CgsModule::ModuleSingleBuffered`
// at GLOBAL scope, outside any namespace; ARTIST and the PS3 symbols name it WorldModule::<member>)
// ------------------------------------------------------------------------
struct WorldModule : public CgsModule::ModuleSingleBuffered
{
    friend class BrnWorld::WorldDebugComponent;

public:
    // WorldModule() is implicit: ARTIST emits it (0x827E5998) among the compiler-made members.

    // ---- prepare / release / resource / district-map stage enums (DWARF :127..185) ----
    enum EWorldPrepareStage : s32
    {
        eWorldPrepareStart                 = 0,
        eWorldPrepareModule                = 1,
        eWorldPrepareResources             = 2,
        eWorldPrepareSceneModule           = 3,
        eWorldPreparePhysicsModule         = 4,
        eWorldPrepareEnvironmentManager    = 5,
        eWorldPrepareRaceCarEntityModule   = 6,
        eWorldPrepareTrafficEntityModule   = 7,
        eWorldPrepareWorldEntityModule     = 8,
        eWorldPreparePropEntityModule      = 9,
        eWorldPrepareTriggerEntityModule   = 10,
        eWorldPrepareAI                    = 11,
        eWorldPrepareCrashModule           = 12,
        eWorldPrepareEnvmapCameras         = 13,
        eWorldPrepareDebug                 = 14,
        eWorldPrepareDone                  = 15,
    };

    enum EWorldReleaseStage : s32
    {
        eWorldReleaseStart                 = 0,
        eWorldReleaseCrashModule           = 1,
        eWorldReleaseAI                    = 2,
        eWorldReleaseTriggerEntityModule   = 3,
        eWorldReleasePropEntityModule      = 4,
        eWorldReleaseWorldEntityModule     = 5,
        eWorldReleaseTrafficEntityModule   = 6,
        eWorldReleaseRaceCarEntityModule   = 7,
        eWorldReleaseEnvironmentManager    = 8,
        eWorldReleasePhysicsModule         = 9,
        eWorldReleaseSceneModule           = 10,
        eWorldReleaseEnvmapCameras         = 11,
        eWorldReleaseModule                = 12,
        eWorldReleaseDone                  = 13,
    };

    enum EResourceAcquireState : s32
    {
        eResourceAcquireStateNotStarted = 0,
        eResourceAcquireStateRequested  = 1,
        eResourceAcquireStateAcquired   = 2,
    };

    enum EResourceAcquireStage : s32
    {
        E_RESOURCESTAGE_START             = 0,
        E_RESOURCESTAGE_LOADING_VAULT     = 1,
        E_RESOURCESTAGE_ACQUIRING_VAULT   = 2,
        E_RESOURCESTAGE_REGISTERING_VAULT = 3,
        E_RESOURCESTAGE_DONE              = 4,
    };

    enum DistrictMapLoadStage : s32
    {
        E_DISTRICT_MAP_LOAD_REQUEST     = 0,
        E_DISTRICT_MAP_LOAD_RESPONSE    = 1,
        E_DISTRICT_MAP_ACQUIRE_REQUEST  = 2,
        E_DISTRICT_MAP_ACQUIRE_RESPONSE = 3,
        E_DISTRICT_MAP_DONE             = 4,
    };

    // The environment-settings tuning page (BrnSkyDebugComponent.h:55 --
    // the real EnvironmentSettings::DebugComponent subclass; Prepare
    // Constructs it against the environment manager).
    typedef BrnWorld::EnvironmentSettings::DebugComponent SkyDebugComponent;

    // ARTIST vtable 820D1388 retains ModuleSingleBuffered's first three
    // slots. Destruct overrides slot 3; the typed world lifecycle adds
    // slots 16..19 below.
    void Destruct()  ;

    // DWARF :358 (virtual). @0x827D63E8 -- the real per-frame world UPDATE
    // spine (the X360 vtable+76 slot the game module's DoUpdate_World and the
    // loading spine dispatch through): input bridging, the four entity-module
    // phase spines (pre-scene -> post-scene -> pre-physics -> post-physics)
    // interleaved with the scene manager / physics / AI / crash module
    // updates, then the output bridges and the environment-manager /
    // environment-map tail. lpFrameAllocator is the per-frame world linear
    // allocator (FreeAll'd by the caller each frame); the one Malloc carves
    // the frame's triangle-cache collision generator (336896 = generator
    // object 74752 + 0x40000 result buffer).

    // DWARF :361. @0x827CFDE0 -- the trimmed update the game module runs
    // while the boot-up video plays (updateSet & 0x20).
    void UpdateForBootUpVideo( BrnUpdateSet lUpdateSet,
                               CgsModule::IOBufferStack* lpInputBufferStack,
                               CgsModule::IOBufferStack* lpOutputBufferStack,
                               const BrnWorldIO::UpdateInputBuffer* lpUpdateInputBuffer,
                               BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer );

    // ====================================================================
    // X360 WorldModule methods (DWARF-declared). BODIED so far: Construct,
    // Destruct, ExternalSceneQueriesUpdate, UpdatePhysicsNetworkCatchup,
    // LoadDistrictMap. The remaining spine/builders are added as their
    // pseudocode is transcribed (see scratch/wem_recon_checkpoint.md).
    // ====================================================================

    // DWARF :343 (virtual). @0x827CF540 -- construct the fleet, register the
    // world/physics perf monitors, copy the global CPU-monitor handle block.
    virtual void Construct( const BrnGame::BrnCpuMonitors& lrCpuMonitors );

    virtual bool Prepare( CgsModule::IOBufferStack* lpInputBufferStack,
                          CgsModule::IOBufferStack* lpOutputBufferStack,
                          BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer,
                          const BrnResource::GameDataIO::AllocatorList* lpAllocatorList );

    // DecFIGS :940 carries these IO arguments. ARTIST 827BCE58 does not
    // read them, but the overload is the distinct virtual slot 18.
    virtual bool Release( CgsModule::IOBufferStack* lpInputBufferStack,
                          BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer );

    virtual void Update( BrnUpdateSet lUpdateSet,
                         CgsModule::IOBufferStack* lpInputBufferStack,
                         CgsModule::IOBufferStack* lpOutputBufferStack,
                         const BrnWorldIO::UpdateInputBuffer* lpUpdateInputBuffer,
                         BrnWorldIO::UpdateOutputBuffer* lpUpdateOutputBuffer,
                         CgsMemory::LinearMalloc* lpFrameAllocator );

    // @0x827BD0F0 -- the virtual Destruct() body (declared with the base
    // overrides above): destruct eight sub-modules (AI, race car, traffic,
    // world entity, prop, trigger, physics, scene -- the X360 does NOT
    // destruct the crash module), clear the receiver queue, destruct the
    // environment map.

    // @0x827B06C8 -- forward the scene module's external-queries update.
    // The caller (the game module's director update) passes the two buffer
    // stacks, the query input buffer, the scene output buffer and the frame
    // update set. The scene-side target consumes the first four; the update set
    // stops here, which is why it is accepted and not forwarded.
    void ExternalSceneQueriesUpdate(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpQueryInput,
        CgsSceneManager::SceneManagerIO::OutputBuffer* lpQueryOutput,
        BrnUpdateSet lUpdateSet );

    // @0x827B06E0 -- forward the physics network catch-up (buffer-stack args
    // asserted non-null, then mPhysicsModule.UpdateNetworkCatchup).
    // @0x827D1CE8 -- the DISPATCH-thread render feed: junkyard-lighting latch,
    // shader-constant setup, effects generation, the frustum-result filter, and
    // the per-module GenerateDispatchLists calls (race car / traffic / WORLD /
    // prop, then the six env-map faces and the shadow cascades).
    void GenerateDispatchLists(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        BrnWorldIO::DispatchInputBuffer* lpDispatchInputBuffer,
        BrnWorldIO::DispatchOutputBuffer* lpDispatchOutputBuffer,
        const BrnUpdateSet* lpUpdateSet );

    // (PublishWorldShadingConstantsBringUp RETIRED 2026-08-16 -- the real producer
    // SetupShaderConstantsBeforeRendering @0x827D1410 below publishes a superset of its
    // slots. See the retirement note in BrnWorldModule.cpp.)

    // @0x827DADF8 -- stage this frame's frustum-test queries for the scene
    // manager: the main camera frustum, the six environment-map face frusta
    // (alternating halves under the 30Hz env-map policy) and the three shadow
    // cascades, then hand them to the frustum-test job system.
    // SIGNATURE RECONCILED 2026-07-28 (culling wave): six args, with the dispatch
    // OUTPUT buffer and the update set BY POINTER -- BrnGameModule::DoDispatch
    // @0x823DC458 clears bit 7 in place (`updateSet &= ~0x80`) when the game-data
    // output reports live streaming, and both this producer and GenerateDispatchLists
    // read that same word.
    void GenerateFrustumQueries(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        const BrnWorldIO::DispatchInputBuffer* lpDispatchInputBuffer,
        BrnWorldIO::DispatchOutputBuffer* lpDispatchOutputBuffer,
        const BrnUpdateSet* lpUpdateSet );

    // @0x827BD1F0 (DWARF :398) -- the per-frame PRE-SCENE entity-module
    // spine: race car pre-scene, the race-car -> traffic staging (+ the
    // environment time-of-day copy into the traffic input), traffic
    // pre-scene, the race-car -> WORLD staging, the WORLD ENTITY pre-scene
    // (the PVS zone query + UpdateStream -- the world streamer's per-frame
    // drive), prop pre-scene, then the traffic -> trigger staging and the
    // trigger pre-scene.
    void EntityModulePreSceneUpdate(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PreScene* lpTriggerInputBuffer_PreScene,
        BrnWorld::TriggerEntityModuleIO::OutputBuffer_PreScene* lpTriggerOutputBuffer_PreScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PreScene* lpTrafficInputBuffer_PreScene,
        BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarInputBuffer_PreScene,
        BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
        BrnWorld::PropEntityIO::InputBuffer_PreScene* lpPropInputBuffer_PreScene,
        BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene,
        BrnWorld::WorldEntityIO::InputBuffer_PreScene* lpWorldInputBuffer_PreScene,
        BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldOutputBuffer_PreScene,
        BrnUpdateSet lUpdateSet );

    // @0x827D3F10 (DWARF :407) -- the per-frame POST-PHYSICS entity-module
    // spine: race car, traffic, prop, WORLD ENTITY (the collision-world
    // validate protocol + the streamer's GameData request flush) and crash,
    // each staged from the physics module's output.
    void EntityModulePostPhysicsUpdate(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpRaceCarInputBuffer_PostPhysics,
        BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics,
        BrnWorld::CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
        BrnWorld::CrashIO::OutputBuffer_PostPhysics* lpCrashOutputBuffer_PostPhysics,
        BrnWorld::PropEntityIO::InputBuffer_PostPhysics* lpPropInputBuffer_PostPhysics,
        BrnWorld::PropEntityIO::OutputBuffer_PostPhysics* lpPropOutputBuffer_PostPhysics,
        BrnWorld::WorldEntityIO::InputBuffer_PostPhysics* lpWorldInputBuffer_PostPhysics,
        BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics* lpWorldOutputBuffer_PostPhysics,
        BrnUpdateSet lUpdateSet );

    // @0x827C3C58 -- the per-frame POST-SCENE entity-module spine: for each
    // entity module, bridge the crash/cross-module state in, run its post-scene
    // update, then round-trip its scene queries through the scene manager and
    // feed the results back into the module's pre-physics input.
    void EntityModulePostSceneUpdate(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerInputBuffer_PrePhysics,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PostScene* lpTriggerInputBuffer_PostScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
        const BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene* lpTrafficToRaceCarInterface_PreScene,
        BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,     // DWARF BrnWorldModule.cpp:3675's order: pre- before post-physics
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PostScene* lpRaceCarInputBuffer_PostScene,
        BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutputBuffer_PostScene,   // [crash exit] was the phantom PostScene type
        BrnWorld::PropEntityIO::InputBuffer_PostScene* lpPropInputBuffer_PostScene,
        BrnWorld::PropEntityIO::OutputBuffer_PostScene* lpPropOutputBuffer_PostScene,
        BrnWorld::WorldEntityIO::InputBuffer_PostScene* lpWorldInputBuffer_PostScene,    // DWARF's last two buffers: unused by the body,
        BrnWorld::WorldEntityIO::OutputBuffer_PostScene* lpWorldOutputBuffer_PostScene,  // but the stack slots shift lUpdateSet (0x1b6)
        BrnUpdateSet lUpdateSet );

    // @0x827BD5B8 -- the per-frame PRE-PHYSICS entity-module spine: bridge
    // scene contacts + cross-module state into each entity module, then tick
    // race car -> prop -> traffic -> trigger (each bracketed by its CPU
    // monitors). The X360 takes the full 40-buffer frame set; the buffers this
    // body actually touches are named here (the rest are the caller's other
    // phase buffers -- see WorldModule::Update).
    void EntityModulePrePhysicsUpdate(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerModuleInputBuffer_PrePhysics,
        BrnWorld::TriggerEntityModuleIO::OutputBuffer_PrePhysics* lpTriggerModuleOutputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld,
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutputBuffer_PrePhysics,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutputBuffer_PrePhysics,
        BrnWorld::PropEntityIO::InputBuffer_PrePhysics* lpPropInputBuffer_PrePhysics,
        BrnWorld::PropEntityIO::OutputBuffer_PrePhysics* lpPropOutputBuffer_PrePhysics,
        BrnWorld::WorldEntityIO::InputBuffer_PrePhysics* lpWorldInputBuffer_PrePhysics,
        BrnWorld::WorldEntityIO::OutputBuffer_PrePhysics* lpWorldOutputBuffer_PrePhysics,
        BrnUpdateSet lUpdateSet );

    // @0x827BCE58 -- the virtual Release() body (declared with the base
    // overrides above): the 13-stage world release chain (reverse of Prepare:
    // crash -> AI -> trigger -> prop -> world entity -> traffic -> race car ->
    // environment manager -> physics -> scene -> env map -> base module).
    // Resumable: false = call again.

    // @0x827C44D8 -- drain the world GameAction queue (player-car AI control,
    // debug toggles, game-mode car-control policy) and bridge the actions into
    // the physics + traffic modules.
    void HandleGameActions(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarInputBuffer_PreScene,
        BrnWorld::WorldEntityIO::InputBuffer_PostPhysics* lpWorldEntityInputBuffer_PostPhysics,
        const BrnWorldIO::UpdateInputBuffer* lpWorldModuleInputBuffer );

    // RETYPED 2026-07-27 (world-drive wave) against the X360 body @0x827B06E0
    // and its Update call site: the two middle arguments are the physics
    // module's INPUT and OUTPUT buffers (not step/flag counters), and the last
    // is the frame update set -- the body forwards (input, updateSet) to
    // PhysicsModule::UpdateNetworkCatchup.
    void UpdatePhysicsNetworkCatchup(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        const BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
        BrnUpdateSet lUpdateSet );

    // @0x827D53B0 -- the 15-stage world prepare chain: base module -> vault +
    // district map -> scene manager (allocators + culling table) -> physics ->
    // environment manager -> race car -> traffic -> WORLD ENTITY (starts the
    // world streaming) -> prop -> trigger -> AI -> crash -> env-map cameras ->
    // debug -> done. Resumable: one stage (or more) per call; false = call again.

    // @0x827C9478 -- one frame of the WORLD COLLISION prepare (the scripted load's
    // stage 7, LoadingScriptedState::LoadWorldCollision @0x823E73E0). Drives
    // WorldEntityModule::PrepareWorldCollision through the same buffer trio Prepare's
    // WORLDENTITY stage uses. Resumable: false = call again next frame.
    // Arity + parameter NAMES confirmed against the DecFIGS DWARF
    // (BrnWorldModule.h:349 -- `bool PrepareWorldCollision(IOBufferStack*,
    // IOBufferStack*, UpdateOutputBuffer*)`, body BrnWorldUnity.cpp:11577 naming them
    // lpInputBufferStack / lpOutputBufferStack / lpOutput).
    bool PrepareWorldCollision( CgsModule::IOBufferStack* lpInputBufferStack,
                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                BrnWorldIO::UpdateOutputBuffer* lpOutput );

private:
    // @0x827A52B0 (DWARF BrnWorldModule.h:473 -- `void BridgeRaceCarModuleToWorldModule_
    // PreScene(InputBuffer_PreScene*, const OutputBuffer_PreScene*)`, i.e. a WorldModule
    // METHOD with `this` implicit). Latch the race-car module's pre-scene active-race-car
    // output interface into the world-entity pre-scene input buffer, then publish the
    // player active-race-car index + the per-car rival control markers into THIS object.
    //
    // (DWARF declares every WorldModule::Bridge* a member: `this` is the world module the bridge reads
    // meLocalPlayerActiveRaceCarIndex / maeCarControls / mLastCameraInput from, by name.)
    void BridgeRaceCarModuleToWorldModule_PreScene(
        BrnWorld::WorldEntityIO::InputBuffer_PreScene* lpWorldInputBuffer_PreScene,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene );

    // @0x827C96D8 (DWARF BrnWorldModule.cpp:4193) -- the shadow-map dispatch feed: one pass per
    // shadow map over the filtered world / race car / traffic / prop sets. Fourteen parameters
    // (DWARF; the world-entity input buffer arrives as the caller's IOHelper local). The PS3
    // prototype agrees: lpBrnCamera, lfMainCameraZoomFactor, lpInput, lpSceneModuleOutputBuffer,
    // lpWorldEntityInputBuffer, lpRaceCarInputBuffer, lpTrafficInputBuffer_Dispatch,
    // lpPropInputBuffer_Dispatch, lpFilteredEntityData, lpxRendererFlagsOut,
    // lpFrustumTestResultsQueueIn, lpFrustumTestEventIn, liFrustumTestEventSize,
    // lpTrafficRenderInfoBuffer.
    void GenerateShadowMapDispatchLists(
        const BrnDirector::Camera::Camera* lpBrnCamera,
        const f32 lfMainCameraZoomFactor,
        const BrnWorldIO::DispatchInputBuffer* lpInput,
        CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer,
        CgsModule::IOHelper<BrnWorld::WorldEntityIO::InputBuffer_GenerateDispatchLists>& lpWorldEntityInputBuffer,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_GenerateDispatchLists* lpRaceCarInputBuffer,
        BrnTraffic::BrnTrafficIO::InputBuffer_Dispatch* lpTrafficInputBuffer_Dispatch,
        BrnWorld::PropEntityIO::InputBuffer_Dispatch* lpPropInputBuffer_Dispatch,
        BrnWorld::FilteredEntityData* lpFilteredEntityData,
        u32* lpxRendererFlagsOut,
        const CgsSceneManager::SceneManagerIO::OutputBuffer::OutSmSceneQueryResultsQueue* lpFrustumTestResultsQueueIn,
        const CgsModule::Event* lpFrustumTestEventIn,
        s32 liFrustumTestEventSize,
        BrnTraffic::BrnTrafficIO::OutputBuffer_PreDispatch* lpTrafficRenderInfoBuffer );

    // ---- dispatch helpers (ledger-'reviewed' PHANTOMS -- no bodies were ever
    //      committed; declared for the dispatch feed, reconstruct from the
    //      addresses noted). ----
    // @0x827BDA60 -- split a frustum-test result event's entity ids by owner
    // category into the filtered-entity buffer.
    void FilterFrustumTestResults(
        const CgsModule::Event* lpFrustumTestResult,
        CgsContainers::Array<CgsSceneManager::EntityId, 4500u>& laWorldEntityIdsOut,
        CgsContainers::Array<CgsSceneManager::EntityId, 32u>& laRaceCarEntityIdsOut,
        CgsContainers::Array<CgsSceneManager::EntityId, 650u>& laTrafficEntityIdsOut,
        CgsContainers::Array<CgsSceneManager::EntityId, 5400u>& laPropEntityIdsOut );

    // @0x827C3778 -- derive this frame's per-vehicle LOD set from the render
    // budget (the KA_VEHICLE_*_LOD_DISTANCE policy tables). BODIED in
    // BrnWorldModule.cpp; see the banner there for the asm attestation.
    //
    // ⭐ SIGNATURE CORRECTED 2026-08-12 (vehicle-LOD wave). This used to read
    // `void CalculateVehicleLODs( Vector3 )` -- THREE arguments short, and the
    // body it gated could therefore never be written. The X360 prologue
    // @0x827C3778 settles it: `mr r25,r3` (this), `vmr128 v124,v1` (the camera
    // position -- a VMX register argument), `fmr f28,f1` (the LOD zoom factor),
    // `mr r28,r5` / `mr r24,r6` (the two arrays). r4 is UNTOUCHED: on PPC the
    // float argument RESERVES its GPR slot without using it, which is exactly
    // why the arrays land in r5/r6 and why a register-counting read of this
    // prologue loses lfZoomFactor. The DecFIGS DWARF names all four
    // (BrnWorldModule.h:428 / _compile/BrnWorldUnity.cpp:7973).
    //
    // CONSTNESS: BOTH arrays are non-const references. The DWARF _compile
    // rendering spells them `const&`, but that rendering is lossy -- the DWARF
    // HEADER dump (BrnWorldModule.h:428) spells both non-const, and the asm
    // agrees on both counts:
    //   * the body WRITES the traffic array (`stw r9, 8(r3)` into each
    //     VehicleRenderInfo::mLOD, @0x827C3C34 / @0x827C3B38);
    //   * it reaches the race-car id array through the NON-CONST Array<>::GetItem
    //     overload -- the three `bl` sites @0x827C3848 / @0x827C3AE8 / @0x827C3B5C
    //     all target 0x827BA878, whose assert line is CgsArray.h:556 (non-const).
    //     The const overload is a separate symbol (0x822AFAB8, CgsArray.h:538)
    //     whose only caller is RaceCarEntityModule::GenerateDispatchLists. The
    //     split is already documented in Array_EntityId_32.cpp:11-13.
    void CalculateVehicleLODs(
        Vector3 lCameraPos,
        f32 lfZoomFactor,
        CgsContainers::Array<CgsSceneManager::EntityId, 32u>& laRaceCarEntityIDs,
        CgsContainers::Array<BrnTraffic::VehicleRenderInfo, 64u>& laTrafficRenderInfos );

    // @0x827D1410 -- stage the frame's global shader constants before any
    // dispatch-list generation. BODIED (post-fx step 9).
    //
    // ⭐ SIGNATURE CORRECTED 2026-08-16 (env-manager go-live wave). This used to read
    // `void SetupShaderConstantsBeforeRendering( BrnShaderConstantsFrame*, f32 lfSimTime,
    // f32 lfGameTime )` -- THREE arguments short, and the two floats in the WRONG ORDER,
    // which is why the body it gated could never be written. Hex-Rays renders the X360
    // function as `int SetupShaderConstantsBeforeRendering()` (zero parameters); the
    // prologue and the single call site settle it.
    //   * @0x827D1410-0x827D151C: `mr r24,r4` (the view-projection), `mr r25,r5` (the
    //     camera transform -- `lvx128 v125, r25, 0x30` later reads its Pos row),
    //     `stfs f1, var_3D0` / `stfs f2, var_3C0`, `mr r26,r8` (the frame),
    //     `mr r22,r9` (the dispatch output buffer). r6 and r7 are NEVER touched: on PPC
    //     a float argument RESERVES its GPR slot without using it, so the two floats are
    //     parameters 4 and 5 and the two pointers land in r8/r9, not r6/r7.
    //   * the caller, WorldModule::GenerateDispatchLists @0x827D1CE8, loads them at
    //     @0x827D2098-0x827D20AC: r4 = a local Matrix44 copied out of gDispatchCamera
    //     +0x80..0xB0 (== GetViewProjectionMatrix), r5 = the director Camera* (whose
    //     mTransform is at +0x00, i.e. the Camera* IS the Matrix44Affine&),
    //     f1 = DispatchInputBuffer::GetGameTime(), f2 = GetSimTime() (`fmr f2,f31`),
    //     r8 = GetShaderConstantsFrame(), r9 = the output buffer it LockForWrite's.
    //   * DecFIGS DWARF names all six: GameSource/World/BrnWorldModule.h:677 and
    //     _compile/BrnWorldUnity.cpp:7634 (source BrnWorldModule.cpp:2436).
    //
    // The CALLER owns both locks: every frame setter the console emitted out-of-line
    // asserts `true == mbLockedForWriting`, and GenerateDispatchLists brackets the call
    // with the output buffer's IOBuffer::LockForWrite / UnlockForWrite.
    void SetupShaderConstantsBeforeRendering(
        const rw::math::vpu::Matrix44& lCameraViewProjection,
        const rw::math::vpu::Matrix44Affine& lCameraTransform,
        f32 lfGameTime, f32 lfSimTime,
        BrnShaderConstantsFrame* lpOutputShaderConstants,
        BrnWorldIO::DispatchOutputBuffer* lpOutputBuffer );

    // (called between the module dispatch feeds) -- forward the world module's
    // render-side state into the entity modules' dispatch inputs.
    void BridgeWorldModuleToEntityModules_Render(
        BrnTraffic::BrnTrafficIO::InputBuffer_Dispatch* lpTrafficDispatchInput,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_GenerateDispatchLists* lpRaceCarDispatchInput,
        BrnWorld::WorldEntityIO::InputBuffer_GenerateDispatchLists* lpWorldDispatchInput,
        BrnWorld::PropEntityIO::InputBuffer_Dispatch* lpPropDispatchInput,
        const BrnWorldIO::DispatchInputBuffer* lpDispatchInputBuffer );

    // @0x827D3D08 -- the AttribSys world-vault streaming state machine
    // (load WorldVault.bin -> acquire "WorldVault" -> register with AttribSys).
    bool LoadAttribSysVault( BrnWorldIO::UpdateOutputBuffer* lpOutput );

    // Private District-map streaming state machine (DWARF cpp:2186). BODIED.
    bool LoadDistrictMap( BrnWorldIO::UpdateOutputBuffer* lpOutput );

    // ---- the bridge members (DWARF BrnWorldModule.h:535..:1021, private; the bodies live in World/Bridges/) ----

    // BrnWorldModule.h:535
    // @ 0x827AB300
    void BridgeTrafficModuleToSceneModule_Prepare(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_Prepare* lpTrafficOutputBuffer_Prepare);

    // BrnWorldModule.h:540
    // @ 0x827AB388
    void BridgePropModuleToSceneModule_Prepare(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
        const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare);

    // BrnWorldModule.h:545
    void BridgePropModuleToPhysicsModule_Prepare(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare);

    // BrnWorldModule.h:556
    // @ 0x827ADF88 (this TU, WorldBridgeInputToEntityModules.cpp:46)
    void BridgeInputToEntityModules(
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PreScene*  lpTriggerInput_PreScene,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PostScene* lpTriggerInput_PostScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PreScene*         lpTrafficInputBuffer_PreScene,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene*  lpRaceCarInputBuffer_PreScene,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        BrnWorld::WorldEntityIO::InputBuffer_PreScene*          lpWorldEntityInputBuffer_PreScene,
        BrnWorld::PropEntityIO::InputBuffer_PreScene*           lpPropEntityInputBuffer_PreScene,
        const BrnWorldIO::UpdateInputBuffer*                    lpWorldInput);

    // BrnWorldModule.h:561
    // @ 0x827A8C58 (this TU, WorldBridgeInputToEntityModules.cpp:183) -- scan the
    // world input's vehicle-driver update queue and latch the per-race-car
    // "received network driver controls" flags.
    void CheckForNetworkDriverControlsReceived(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarInputBuffer_PreScene,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:566
    // @ 0x827AB738
    void BridgeInputToAIModule(
        BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:571
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU -- their
    //      addresses sit immediately below BridgeInputToEntityModules) -------
    // WorldModule::Update @0x827D63E8's first input bridge: stage the world
    // input's physics-facing state into the physics module's input buffer.
    void BridgeInputToPhysicsModule(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:576
    // @ 0x827ADEE8 -- stage the crash module's pre-scene input: the player
    // vehicle-controls word (+59), the crash network input interface, the game
    // action queue, the vehicle-driver interface and the timer status.
    void BridgeInputToCrashModule(
        BrnWorld::CrashIO::InputBuffer_PreScene* lpCrashInputBuffer_PreScene,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:582
    // @ 0x827A5060
    void BridgeEntityModulesToCrashModule_PreScene(
        BrnWorld::CrashIO::InputBuffer_PreScene* lpCrashInputBuffer_PreScene,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene);

    // BrnWorldModule.h:587
    void BridgeCrashModuleToPhysicsModule(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutput_PreScene);

    // BrnWorldModule.h:592
    void BridgeCrashModuleToTrafficModule_PostScene(
        BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
        const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutputBuffer);

    // BrnWorldModule.h:597
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU) --------------
    // @ 0x827AD708 -- latch the traffic module's post-physics crash view into
    // the crash module's post-physics input buffer (the crash leg of
    // WorldModule::EntityModulePostPhysicsUpdate @0x827D3F10).
    void BridgeTrafficToCrashModule_PostPhysics(
        BrnWorld::CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics);

    // BrnWorldModule.h:606
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU): the three
    //      pre-scene hand-offs WorldModule::EntityModulePreSceneUpdate
    //      @0x827BD1F0 runs. ----
    // @ 0x827A50E0 -- prime the traffic module's pre-scene / post-scene /
    // post-physics inputs from the race-car pre-scene output.
    void BridgeRaceCarModuleToTrafficModule_PreScene(
        BrnTraffic::BrnTrafficIO::InputBuffer_PreScene* lpTrafficInputBuffer_PreScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene);

    // BrnWorldModule.h:611
    // @ 0x827AD788 (WorldBridgeEntityModulesToEntityModules.cpp:46; DWARF BrnWorldModule.h:470) --
    // merge the traffic module's pre-scene trigger-management output into the trigger pre-scene
    // input buffer.
    void BridgeTrafficToTrigger_PreScene(
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PreScene* lpTriggerInputBuffer_PreScene,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene);

    // BrnWorldModule.h:621
    // @ 0x827AACF8 -- stage the world-entity pre-scene output (the streamed
    // world's prop-relevant state) into the prop module's pre-scene input.
    void BridgeWorldModuleToPropModule_PreScene(
        BrnWorld::PropEntityIO::InputBuffer_PreScene* lpPropInputBuffer_PreScene,
        const BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldOutputBuffer_PreScene);

    // BrnWorldModule.h:631
    // @ 0x827A4FA0
    void BridgeRaceCarModuleToAIModule_PreScene(
        BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene);

    // BrnWorldModule.h:636
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU -- the AI input
    //      staging block of WorldModule::Update @0x827D63E8) ------------------
    // @ 0x827AD688 (WorldBridgeEntityModulesToAI.cpp:60) -- append the race-car
    // post-scene output's AI-module request interface into the AI input buffer.
    void BridgeRaceCarModuleToAIModule_PostScene(
        BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene);

    // BrnWorldModule.h:641
    // @ 0x827A5020 -- latch the traffic post-scene output's traffic-AI interface
    // into the AI input buffer.
    void BridgeTrafficModuleToAIModule_Update(
        BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene);

    // BrnWorldModule.h:652
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU): the two
    //      per-FRAME entity-modules -> scene merges WorldModule::Update
    //      @0x827D63E8 runs (pre-scene staging + the post-physics restage). ----
    // @ 0x827AB490 -- merge every entity module's pre-scene scene-update output
    // (trigger / traffic / race car / prop / world entity) into the scene
    // manager's update input buffer.
    void BridgeEntityModulesToSceneModule_PreScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
        const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PreScene* lpTriggerOutputBuffer_PreScene,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
        const BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene,
        const BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldEntityOutputBuffer_PreScene);

    // BrnWorldModule.h:659
    // @ 0x827AAC70
    // ---- The three post-scene crash bridges (callers in
    //      WorldModule::EntityModulePostSceneUpdate @0x827C3C58, which receives the crash
    //      OutputBuffer_PreScene in argument slot 38). Each is a straight two-call sequence
    //      handing one of that buffer's embedded interfaces to the target module's
    //      post-scene input: @0x827AD5A0 race car, @0x827AD5E0 traffic, @0x827AAD78 props. ----
    void BridgeCrashModuleToRaceCarModule_PostScene(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PostScene* lpRaceCarInputBuffer_PostScene,
        const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutputBuffer);

    // BrnWorldModule.h:669
    // @ 0x827AB410
    // ---- ADDITIVE DECLS (callers in WorldModule::EntityModulePostSceneUpdate
    //      @0x827C3C58; PHANTOMS -- reconstruct from @0x827ADDC8 / @0x827ADE70 /
    //      @0x827A8B70: each stages the module's scene queries into the scene
    //      query input buffer. ----
    void BridgeRaceCarModuleToSceneModule_PostScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene);

    // BrnWorldModule.h:674
    void BridgeTrafficModuleToSceneModule_PostScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene);

    // BrnWorldModule.h:687
    void BridgeTriggerModuleToSceneModule_PostScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
        const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PostScene* lpTriggerOutputBuffer_PostScene);

    // BrnWorldModule.h:699
    // ---- ADDITIVE (same console TU) --------------
    // @ 0x827A8D20 -- stage the physics module's generated scene queries into the
    // scene manager's query input buffer (WorldModule::Update's physics/scene round
    // trip). Bodied in WorldBridgePhysicsToScene.cpp.
    void BridgePhysicsSceneQueriesToScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer_Query,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:704
    // @ 0x827ABA40
    void BridgePhysicsSceneUpdateToScene(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:717
    void BridgeSceneQueryResultsToRaceCarModule_PrePhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);

    // BrnWorldModule.h:723
    // @ 0x827ABAC8
    // ---- ADDITIVE DECLS (attested callers in WorldModule::EntityModulePrePhysicsUpdate
    //      @0x827BD5B8; ledger-'reviewed' PHANTOMS -- no body was ever committed.
    //      Reconstruct from @0x827ABBD0 / @0x827ABCB0 / @0x827ABC50 (each appends the
    //      scene output's contact queues into the module's pre-physics input). ----
    // PHANTOMS (callers in EntityModulePostSceneUpdate @0x827C3C58):
    //   @0x827ABB50 traffic (3-buffer form), @0x827ABD30 trigger.
    //
    // ---- STATUS ---------------------------------------------------------------------------
    //   @0x827ABCB0 prop     BODIED -- WorldBridgePropModule.cpp (the split-out TU that owns
    //                        all five prop bridges).
    //   @0x827ABC50 traffic  BODIED -- WorldBridgeSceneToEntityModules.cpp (this header's TU).
    //   race car             BODIED -- WorldBridgeSceneToEntityModules.cpp. It depends on
    //                        `mPotentialContactQueue.Construct();` in
    //                        RaceCarEntityModuleIO::InputBuffer_PrePhysics::Construct --
    //                        see the body's banner in the .cpp.
    // DWARF _compile/BrnWorldBridgesUnity.cpp:9109: (PrePhysics, PostPhysics, lpSceneModuleOutputBuffer).
    void BridgeSceneQueryResultsToTrafficModule_PrePhysics(
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);

    // BrnWorldModule.h:736
    void BridgeSceneQueryResultsToTriggerModule_PrePhysics(
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneQueryOutput);

    // BrnWorldModule.h:742
    // @ 0x827A51F0 (WorldBridgeEntityModulesToEntityModules.cpp:69; DWARF BrnWorldModule.h:566) --
    // latch the traffic module's post-scene traffic->race-car interface into the race-car
    // pre-physics input.
    // ---- ADDITIVE DECLS (attested callers in WorldModule::EntityModulePrePhysicsUpdate
    //      @0x827BD5B8; ledger-'reviewed' PHANTOMS. Reconstruct from @0x827A5270
    //      (race car -> traffic) and @0x827AEA70 (prop -> traffic). ----
    // PHANTOM (caller in EntityModulePostSceneUpdate @0x827C3C58) -- reconstruct
    // from @0x827AD828 (race-car post-scene state -> traffic post-scene input).
    void BridgeRaceCarModuleToTrafficModule_PostScene(
        BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene);

    // BrnWorldModule.h:748
    // @ 0x827A8E88 -- scene query results -> physics input.
    void BridgeSceneQueryResultsToPhysics(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutputBuffer);

    // BrnWorldModule.h:760
    // @ 0x827ABD80 -- the scene's potential-contact pairs -> physics input.
    void BridgeScenePotentialContactsToPhysics(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutputBuffer);

    // BrnWorldModule.h:765
    // Source parameter named from the console's own assert string at 0x827ABC24
    // ("lpSceneModuleOutputBuffer != NULL"), not from the traffic twin below (which has no
    // asserts and therefore no attested name).
    void BridgeSceneContactsToRaceCarModule_PrePhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);

    // BrnWorldModule.h:770
    void BridgeSceneContactsToTrafficModule_PrePhysics(
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld);

    // BrnWorldModule.h:779
    void BridgeSceneContactsToPropModule_PrePhysics(
        BrnWorld::PropEntityIO::InputBuffer_PrePhysics* lpPropInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld);

    // BrnWorldModule.h:785
    void BridgeTrafficToRaceCar_PrePhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene);

    // BrnWorldModule.h:790
    void BridgeRaceCarModuleToTrafficModule_PrePhysics(
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutputBuffer_PrePhysics);

    // BrnWorldModule.h:797
    // @ 0x827AD540
    void BridgeAIToEntityModules_PrePhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        BrnWorld::PropEntityIO::InputBuffer_PrePhysics* lpPropInputBuffer_PrePhysics,
        const BrnAI::AIModuleIO::OutputBuffer* lpAIOutputBuffer);

    // BrnWorldModule.h:804
    // @ 0x827AADB8
    void BridgeEntityModulesToPhysicsModule_PreScene(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
        const BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene);

    // BrnWorldModule.h:811
    // @ 0x827AAEC0
    void BridgeEntityModulesToPhysicsModule_PrePhysics(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutputBuffer_PrePhysics,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutputBuffer_PrePhysics,
        const BrnWorld::PropEntityIO::OutputBuffer_PrePhysics* lpPropOutputBuffer_PrePhysics);

    // BrnWorldModule.h:817
    // @ 0x827AE9D0
    void BridgePhysicsModuleToRaceCarModule_PostPhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpRaceCarInputBuffer_PostPhysics,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:822
    // @ 0x827AB8B0
    void BridgePhysicsModuleToCrashModule_PostPhysics(
        BrnWorld::CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:827
    // @ 0x827AB910
    void BridgePhysicsModuleToTrafficModule_PostPhysics(
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:832
    // @ 0x827AB998
    void BridgePhysicsModuleToPropModule_PostPhysics(
        BrnWorld::PropEntityIO::InputBuffer_PostPhysics* lpPropInputBuffer_PostPhysics,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:837
    void BridgePropModuleToTrafficModule_PrePhysics(
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        const BrnWorld::PropEntityIO::OutputBuffer_PrePhysics* lpPropOutputBuffer_PrePhysics);

    // BrnWorldModule.h:842
    // @ 0x827A5680
    void BridgePhysicsModuleToAIModule_PostPhysics(
        BrnAI::AIModuleIO::InputBuffer_PostPhysics* lpAIModuleInputBuffer_PostPhysics,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer);

    // BrnWorldModule.h:847
    // The AI -> physics staging run just before the physics post-scene update.
    void BridgeAIModuleToPhysicsModule(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnAI::AIModuleIO::OutputBuffer* lpAIOutputBuffer);

    // BrnWorldModule.h:852
    // @ 0x827A4F58 -- latch the AI race-car interface into the race-car module's
    // post-physics input buffer.
    void BridgeAIToEntityModules_PostPhysics(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpRaceCarInputBuffer_PostPhysics,
        const BrnAI::AIModuleIO::OutputBuffer* lpAIOutputBuffer);

    // BrnWorldModule.h:860
    // @ 0x827AB608 -- the post-physics restage (traffic / race car / prop /
    // world entity) into the scene manager's update input buffer.
    void BridgeEntityModulesToScene_PostPhysics(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics,
        const BrnWorld::PropEntityIO::OutputBuffer_PostPhysics* lpPropOutputBuffer_PostPhysics,
        const BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics* lpWorldEntityOutputBuffer_PostPhysics);

    // BrnWorldModule.h:875
    void BridgeSceneModuleToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutputBuffer);

    // BrnWorldModule.h:882
    // @ 0x827AEDE0 -- forward race-car + traffic entity info to output and copy the
    // trigger module's overlap-output interface into the world output buffer.
    void BridgeEntityModulesToOutput_PrePhysics(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutput_PrePhysics,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutput_PrePhysics,
        const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PrePhysics* lpTriggerOutput_PrePhysics);

    // BrnWorldModule.h:890
    // The post-physics output fan-in (the world-entity leg carries the
    // streamer's staged GameData resource requests + the status interface).
    void BridgeEntityModulesToOutput_PostPhysics(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutput_PostPhysics,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutput_PostPhysics,
        const BrnWorld::PropEntityIO::OutputBuffer_PostPhysics* lpPropOutput_PostPhysics,
        const BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics* lpWorldEntityOutput_PostPhysics);

    // BrnWorldModule.h:895
    void BridgeAIModuleToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnAI::AIModuleIO::OutputBuffer* lpAIOutputBuffer);

    // BrnWorldModule.h:900
    // The race-car POST-PHYSICS resource-request flush: appends the race-car module's
    // PostPhysics resource-request ring into the world resource-request interface, inside
    // the world module's race-car bridge CPU monitor. Called from
    // BridgeEntityModulesToOutput_PostPhysics. lpWorldModule is the BrnWorld::WorldModule.
    void BridgeRaceCarResourceRequestsToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics);

    // BrnWorldModule.h:905
    void BridgeRaceCarResourceRequestsToOutput_Prepare(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_Prepare* lpRaceCarOutputBuffer_Prepare);

    // BrnWorldModule.h:910
    void BridgeTrafficResourceRequestsToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_Prepare* lpTrafficOutputBuffer_Prepare);

    // BrnWorldModule.h:915
    // @ 0x827AD950 -- append the race-car Prepare output's resource-request ring
    // (VariableEventQueue<8192,16>) into the world resource-request interface
    // (VariableEventQueue<4096,16>).
    // ---- ADDITIVE DECLS (attested callers in WorldModule::Prepare @0x827D53B0;
    //      the ledger marks these three 'reviewed' but no body was ever committed --
    //      the same phantom pattern as the WorldEntityModule drivers. Bodies follow
    //      the committed sibling append-forward pattern; reconstruct from
    //      @0x827ADA28 / @0x827AD9D8 / @0x827AD480 when this TU is next opened.) ----
    void BridgeWorldResourceRequestsToOutput_Prepare(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnWorld::WorldEntityIO::OutputBuffer_Prepare* lpWorldEntityOutputBuffer_Prepare);

    // BrnWorldModule.h:925
    // @ 0x827AF1D0 -- append the prop Prepare output's resource-request ring
    // (VariableEventQueue<1024,16>) into the world resource-request interface
    // (VariableEventQueue<4096,16>).
    void BridgePropResourceRequestsToOutput_Prepare(
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare);

    // BrnWorldModule.h:930
    // @ 0x827AF258
    void BridgePropToOutput_PreScene(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutput_PreScene);

    // BrnWorldModule.h:935
    // @ 0x827AEB18
    void BridgePhysicsToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsOutputBuffer);

    // BrnWorldModule.h:940
    // @ 0x827A5510 -- stage the race-car pre-scene output into the prop
    // module's pre-scene input.
    void BridgeRaceCarModuleToPropModule_PreScene(
        BrnWorld::PropEntityIO::InputBuffer_PreScene* lpPropInputBuffer_PreScene,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
        BrnUpdateSet lUpdateSet);

    // BrnWorldModule.h:945
    void BridgeCrashModuleToPropModule_PostScene(
        BrnWorld::PropEntityIO::InputBuffer_PostScene* lpPropInputBuffer_PostScene,
        const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutputBuffer);

    // BrnWorldModule.h:950
    // @ 0x827AF318
    void BridgeRaceCarEntityInfoToOutput_PreScene(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutput_PreScene);

    // BrnWorldModule.h:955
    // Sibling pre-physics info bridges called by BridgeEntityModulesToOutput_PrePhysics.
    // They live in this same original TU but carry their own X360 addresses / ledger
    // entries; declared here (definitions land with their own reconstructions).
    void BridgeRaceCarEntityInfoToOutput_PrePhysics(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutput_PrePhysics);

    // BrnWorldModule.h:960
    void BridgeTrafficCarEntityInfoToOutput_PrePhysics(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutput_PrePhysics);

    // BrnWorldModule.h:965
    // @ 0x827ADC38 -- ⭐ THE RACE-CAR OUTPUT-INTERFACE TRANSFER. Copies the race-car
    // module's four published interfaces (live + replay active-race-car, live + replay
    // global) out of its PostPhysics output buffer into the world update-output buffer,
    // then appends its game-event queue. This is the ONLY path by which a race car's
    // per-frame state leaves the race-car module, and therefore the middle link of the
    // chain that ends at the director's per-car VehicleInfo.
    // BODIED in WorldBridgeEntityModulesToOutput.cpp (called from
    // BridgeEntityModulesToOutput_PostPhysics, as on the console).
    void BridgeRaceCarEntityInfoToOutput_PostPhysics(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutput_PostPhysics);

    // BrnWorldModule.h:975
    // (X360 sibling of the _PrePhysics traffic-info bridge; same TU.)
    void BridgeTrafficEntityInfoToOutput_PreScene(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutput_PreScene);

    // BrnWorldModule.h:980
    // ====================================================================
    // ADDITIVE (world-drive wave 2026-07-27): the per-frame ...ToOutput set
    // WorldModule::Update @0x827D63E8 drives. Every one of these lives in
    // this same X360 TU (their addresses cluster in the 0x827AD..0x827AF
    // band next to the committed siblings). Signatures come from the Update
    // call sites; the leading lpWorldModule arg is the X360 r3.
    // ====================================================================
    // @ 0x827ADD78 -- the STREAMER-CRITICAL pre-scene world-entity flush:
    // append the world-entity module's out-event queue into the update
    // output's game-event queue, then forward its sound world-load events.
    // BODIED in WorldBridgeEntityModulesToOutput.cpp.
    void BridgeWorldEntityInfoToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldEntityOutput_PreScene);

    // BrnWorldModule.h:985
    void BridgeCrashModuleToOutput(
        BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
        const BrnWorld::CrashIO::OutputBuffer_PostPhysics* lpCrashOutput_PostPhysics);

    // BrnWorldModule.h:1006
    // ---- ADDITIVE (world-drive wave 2026-07-27; same X360 TU) --------------
    // @ 0x827ABF40 -- forward the race-car-relevant game actions into the
    // race-car module's pre-scene input buffer (WorldModule::Update's input
    // fan-out, before the pre-scene spine).
    void BridgeActionsToRaceCarModule(
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarModuleInputBuffer,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:1011
    // @ 0x827ABFF0 -- forward the traffic-relevant game actions (type ids 13,23,28,29,30,
    // 34,39,47,73,75,77,97,98,99,100,110,143,192,225,226,236,244; X360 switch @0x827AC0A4).
    void BridgeActionsToTrafficModule(
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficModuleInputBuffer,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:1016
    // @ 0x827AC488 (WorldBridgeToEntityModules.cpp:178) -- clear the world-entity
    // module's post-physics game-action queue, then forward every type-192 game
    // action (the world/streamer action) verbatim into it. BODIED in
    // WorldBridgeToEntityModules.cpp.
    void BridgeActionsToWorldModule(
        BrnWorld::WorldEntityIO::InputBuffer_PostPhysics* lpWorldEntityInputBuffer_PostPhysics,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // BrnWorldModule.h:1021
    // @ 0x827AC568 -- forward the physics-relevant game actions (type ids 7,11,23,34,37,
    // 39,42,43,65,97,98,99,116,135,138,146,176,198; X360 switch @0x827AC61C).
    void BridgeActionsToPhysicsModule(
        BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
        const BrnWorldIO::UpdateInputBuffer* lpWorldInput);

    // ---- members (DWARF :277..:339 order; X360 offsets as comments) ------------
    EWorldPrepareStage    mePrepareStage;          // :277 (X360 +552)
    EWorldReleaseStage    meReleaseStage;          // :278 (+556)
    EResourceAcquireStage meVaultResourceStage;    // :279 (+560)
    DistrictMapLoadStage  meDistrictMapLoadStage;  // :280 (+564)

    // ---- the by-value sub-module fleet (DWARF :282..:299) ----------------------
    BrnWorld::RaceCarEntityModule                        mRaceCarEntityModule;  // :282 (+640)
    BrnTraffic::TrafficEntityModule            mTrafficEntityModule;  // :283 (+100992)
    BrnWorld::WorldEntityModule                          mWorldEntityModule;    // :284 (+598656)
    BrnWorld::PropEntityModule                           mPropEntityModule;     // :285 (+629888)
    BrnWorld::TriggerEntityModule                        mTriggerEntityModule;  // :286 (+1495168)
    BrnPhysics::PhysicsModule                  mPhysicsModule;        // :288 (+1561376)
    BrnWorld::EnvironmentSettings::EnvironmentManager    mEnvironmentManager;   // :290 (+1994592)
    SkyDebugComponent                          mSkyDebugComponent;    // :292
    CgsSceneManager::SceneManagerModule        mSceneModule;          // :295 (+2002304)
    BrnAI::AIModule                            mAIModule;             // :297 (+5837568)
    BrnWorld::CrashModule                                mCrashModule;          // :299 (+6160416)

    CgsModule::EventReceiverQueue<1024, 16>    mReceiverQueue;        // :301 (+6166216)

    bool                  mbResourcesLoaded;                 // :304 (+6167264)
    EResourceAcquireState meResourceState;                   // :305 (+6167268)
    EActiveRaceCarIndex   meLocalPlayerActiveRaceCarIndex;   // :307 (+6167272)
    f32                   mfLocalPlayerActiveRaceCarSpeed;   // :308 (+6167276)
    // The control-mode selector per active car (Construct primes every slot to
    // E_CAR_CONTROL_ENTITY_MODULE).
    BrnWorld::CarControl  maeCarControls[8];                 // :309 (+6167280)
    bool                  mbDEBUGPlayerCarAlwaysUnderAIControl; // :310
    s32                   mnDEBUGKBToStoreEachFrame;         // :313 (+6167312)
    bool                  mbStoreKBEachFrame;                // :314
    bool                  mabEnvMapFaceRender[6];            // :317
    bool                  mbRenderFirstEnvMapFaces;          // :318
    bool                  mb30hzEnvironmentMap;              // :319
    bool                  mbFirstRenderFrame;                // :320
    bool                  mbForceOnlyBackdrops;              // :322
    bool                  mbRenderBackdrops;                 // :323
    f32                   mfCarKeyLightMultiplier;           // :324 (+6167332, 1.175)
    f32                   mfCarAmbientLightMultiplier;       // :325 (+6167336, 1.175)

    BrnWorld::WorldDebugComponent   mDebugComponent;                   // :330 (+6167344)

    CgsResource::ResourceHandle mAttribSysVaultResourceHandle; // :333
    CgsResource::ResourceHandle mDistrictMapResourceHandle;    // :334

    // ---- CPU perf-monitor handles (DWARF :222..:321; registered by Construct) --
    s32 miSceneManagerUpdatePM;                    // (+6167440)
    s32 miSceneManagerQueryPM;                     // (+6167444)
    s32 miSceneManagerFrustumPM;                   // (+6167448, primed -1)
    s32 miCrashModuleUpdatePM;                     // (+6167452)
    s32 miSceneModuleUpdateContactsPM;             // (+6167456)
    s32 miAIModuleUpdatePM;                        // (+6167460)
    s32 miPhysicsSummaryPM;                        // (+6167464)
    s32 miPhysicsBridgesPM;                        // (+6167468)
    s32 miPhysicsNetworkCatchupPM;                 // (+6167472)
    s32 miPhysicsModulePreSceneUpdatePM;           // (+6167476)
    s32 miPhysicsModuleGenerateSceneQueriesPM;     // (+6167480)
    s32 miPhysicsModuleUpdatePM;                   // (+6167484)
    s32 miPhysicsPropSummaryPM;                    // (+6167488)
    s32 miPhysicsPropBridgePM;                     // (+6167492)
    s32 miPhysicsPropPreSceneUpdatePM;             // (+6167496)
    s32 miPhysicsPropPrePhysicsUpdatePM;           // (+6167500)
    s32 miPhysicsPropPostPhysicsUpdatePM;          // (+6167504)
    s32 miPhysicsPropPostScenePM;                  // (+6167508)
    s32 miWorldModuleDataDumpPM;                   // (+6167512)
    s32 miRaceCarSceneModuleQueriesTrace;          // (+6167516, 0)
    s32 miTrafficSceneModuleQueriesTrace;          // (+6167520, 0)
    s32 miWorldSceneModuleQueriesTrace;            // (+6167524, 0)
    s32 miPropSceneModuleQueriesTrace;             // (+6167528, 0)
    s32 miTriggerSceneModuleQueriesTrace;          // (+6167532, 0)
    s32 miSceneContactsQueriesTrace;               // (+6167536, 0)
    s32 miSceneUpdateTrace;                        // (+6167540, 0)
    s32 miSceneManagerFrustumTestPM;               // (+6167544)
    s32 miSceneManagerFrustumTestStartJobsPM;      // (+6167548)
    s32 miSceneManagerFrustumTestWaitOnJobsPM;     // (+6167552)
    s32 miGenerateDispatchListsPM;                 // (+6167556)
    s32 miFrustumTestFilterPM;                     // (+6167560)
    s32 miPropGenerateDispListClearPM;             // (+6167564)
    s32 miTrafficGenerateDispListClearPM;          // (+6167568)
    s32 miRaceCarGenerateDispListClearPM;          // (+6167572)

    BrnGame::BrnCpuMonitors    mGlobalCpuMonitors; // (+6167576, 160-byte ctor copy)
    // The last director camera the dispatch pass consumed (X360 +6167744;
    // GenerateDispatchLists copies the frame camera into it each dispatch).
    BrnDirector::Camera::Camera mLastCameraInput;
    BrnGraphics::EnvironmentMap mEnvironmentMap;   // (+6168096)
    BrnWorld::ShadowMap                  mShadowMap;         // (+6170336)

    // DWARF :336 (X360 +6175760): the world shader-LOD policy block --
    // GenerateDispatchLists refreshes it (the broadcast-splat of
    // mfShaderLod1NearDistance) and hands it to the world/prop dispatch feeds.
    BrnWorld::ShaderLodInfo mShaderLodInfo;

    bool mbIsInJunkyard;                           // :339 (X360 +6175808)

    void LockNativeLayout_()
    {
        // ARTIST CheckClassSizes 823BD62C/634 supplies the independent extent.
        // Constructor 827E5998, Construct 827CF540 and original users supply the starts.
        // Parent boundaries do not establish each child's independent sizeof.
        CGS_STATIC_ASSERT((sizeof(WorldModule) == 0x5E3C80), "ARTIST world extent");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mePrepareStage) == 0x228), "ARTIST world prepare stage");
        CGS_STATIC_ASSERT((offsetof(WorldModule, meReleaseStage) == 0x22C), "ARTIST world release stage");
        CGS_STATIC_ASSERT((offsetof(WorldModule, meVaultResourceStage) == 0x230), "ARTIST world vault stage");
        CGS_STATIC_ASSERT((offsetof(WorldModule, meDistrictMapLoadStage) == 0x234), "ARTIST world district stage");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mRaceCarEntityModule) == 0x280), "ARTIST world race cars");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mTrafficEntityModule) == 0x18A80), "ARTIST world traffic");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mWorldEntityModule) == 0x92280), "ARTIST world entities");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mPropEntityModule) == 0x99C80), "ARTIST world props");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mTriggerEntityModule) == 0x16D080), "ARTIST world triggers");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mPhysicsModule) == 0x17D320), "ARTIST world physics");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mEnvironmentManager) == 0x1E6F60), "ARTIST world environment");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mSkyDebugComponent) == 0x1E8BD0), "ARTIST world sky debug");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mSceneModule) == 0x1E8D80), "ARTIST world scene");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mAIModule) == 0x591300), "ARTIST world AI");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mCrashModule) == 0x5E0020), "ARTIST world crash");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mReceiverQueue) == 0x5E16C8), "ARTIST world receiver queue");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbResourcesLoaded) == 0x5E1AE0), "ARTIST world resources loaded");
        CGS_STATIC_ASSERT((offsetof(WorldModule, meResourceState) == 0x5E1AE4), "ARTIST world resource state");
        CGS_STATIC_ASSERT((offsetof(WorldModule, meLocalPlayerActiveRaceCarIndex) == 0x5E1AE8), "ARTIST world player index");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mfLocalPlayerActiveRaceCarSpeed) == 0x5E1AEC), "ARTIST world player speed");
        CGS_STATIC_ASSERT((offsetof(WorldModule, maeCarControls) == 0x5E1AF0), "ARTIST world car controls");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbDEBUGPlayerCarAlwaysUnderAIControl) == 0x5E1B10), "ARTIST world debug AI control");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mnDEBUGKBToStoreEachFrame) == 0x5E1B14), "ARTIST world stored KB count");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbStoreKBEachFrame) == 0x5E1B18), "ARTIST world store each frame");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mabEnvMapFaceRender) == 0x5E1B19), "ARTIST world environment faces");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbRenderFirstEnvMapFaces) == 0x5E1B1F), "ARTIST world first environment faces");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mb30hzEnvironmentMap) == 0x5E1B20), "ARTIST world environment rate");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbFirstRenderFrame) == 0x5E1B21), "ARTIST world first render frame");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbForceOnlyBackdrops) == 0x5E1B22), "ARTIST world force backdrops");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbRenderBackdrops) == 0x5E1B23), "ARTIST world render backdrops");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mfCarKeyLightMultiplier) == 0x5E1B24), "ARTIST world car key multiplier");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mfCarAmbientLightMultiplier) == 0x5E1B28), "ARTIST world car ambient multiplier");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mDebugComponent) == 0x5E1B30), "ARTIST world debug component");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mGlobalCpuMonitors) == 0x5E1C18), "ARTIST world CPU monitors");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mLastCameraInput) == 0x5E1CC0), "ARTIST world camera");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mEnvironmentMap) == 0x5E1E20), "ARTIST world environment map");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mShadowMap) == 0x5E26E0), "ARTIST world shadow map");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mShaderLodInfo) == 0x5E3C10), "ARTIST world shader LOD");
        CGS_STATIC_ASSERT((offsetof(WorldModule, mbIsInJunkyard) == 0x5E3C40), "ARTIST world junkyard flag");
    }
};
