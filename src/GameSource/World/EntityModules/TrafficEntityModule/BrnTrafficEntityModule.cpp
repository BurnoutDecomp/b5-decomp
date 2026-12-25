// ============================================================================
// BrnTraffic::TrafficEntityModule -- the traffic entity module, a
// CgsModule::ModuleSingleBuffered subclass that owns and ticks the traffic-vehicle fleet
// through the scene-update interface.
//
// Nothing here strides or offsets by an X360 byte value; every body reads a named member.
// The console's offset/element arithmetic stays as the per-function attestation comment,
// because that is what proves which member each line resolves to.
//
// The remainder of the class (constructor, the VMX update/spawn/avoidance pipelines, the
// methods reaching still-partial sub-aggregates, and the helper whose floor constant
// flt_82001CC0 is unattested) is declaration-only and FLAGged in the header.
// ============================================================================

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"   // 0x8208C644 (UpdateExtremeSwerving 0x8273EA3C)
#define CGS_ARTIST_CGSFASTBITARRAY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsFastBitArray.h"
#define CGS_ARTIST_ABS_BRNTRAFFICHULL_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficHull.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"
#define CGS_ARTIST_FILE_BRNTRAFFICSTATICPARAM_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficStaticParam.h"
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModule.h"
#define CGS_ARTIST_FILE_BRNTRAFFICSECTION_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"
#define CGS_ARTIST_FILE_BURNOUTCONSTANTS_H "..\\..\\..\\GameSource\\BurnoutConstants.h"
#define CGS_ARTIST_FILE_CGSENTITYID_H "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"
#define CGS_ARTIST_FILE_BRNTRAFFICVEHICLE_H "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "rw/math/fpu/trig.h"   // rw::math::fpu::DegToRad (KF_TRAFFIC_AVOIDANCE_FEELERS_ANGLE)

#include "GameShared/GameClasses/Core/CgsCoreConstants.h"                   // CgsCore::KF_MPH_TO_MPS / KF_MPS_TO_MPH (the namespace-scope constants below)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
// ARTIST 0x82CD236C..0x82CD23A0: the whole game module's shared constants, then CgsLineTests.h's.
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // CgsDev::Log::gpDebugPrint / CgsDev::Message::gxMessageFilterFlags
#include "rw/math/fpu/scalar_operation.h"                     // rw::math::fpu::Max (CalcDesiredSpeed)

#include <cstddef>   // offsetof / size_t
#include <algorithm> // std::sort (RecalculateActiveHulls' std::_Sort of the active hulls)
#include <new>       // placement new for the separately allocated debug component

// includes folded in from the BrnTrafficEntityModule_w*.cpp partfiles (2026-09-15)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficLightManager.h"
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"          // BrnTraffic::TrafficData (+ mTrafficLights)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"     // CgsResource::ResourcePtr<T>
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/Containers/CgsBitArray.h"             // CgsContainers::BitArray<N>
#include "SharedClasses/Traffic/BrnTrafficVehicleAsset.h"              // BrnTraffic::VehicleAsset
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"               // BrnTraffic::VehicleTypeData
#include "SharedClasses/DataLists/VehicleList.h"                       // BrnResource::VehicleList
#include "SharedClasses/DataLists/VehicleListEntry.h"                  // BrnResource::VehicleListEntry
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h" // the spec Prepare reads
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"   // EventReceiverQueue<4096,16>
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"            // GetGameDataEvent
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"   // RequestInterface<4096>::LoadVehicle (LoadData expands it)
#include "GameSource/Resource/SharedIO/BrnAssetIds.h"                  // BrnResource::EAssetSet
#include "GameShared/GameClasses/Core/CgsID.h"                         // CgsIDUnCompress, KI_CGSID_STRING_LEN
#include "GameShared/GameClasses/SceneManager/CgsVolumeId.h"           // CgsSceneManager::VolumeId
#include "vendor/renderware/collision/CollisionVolume.hpp"             // rw::collision::BoxVolume
#include "rw/rwcore_structs.h"                                         // rw::Resource
#include <cstring>   // strstr (the CgsIDUnCompress space truncation)
#include "SharedClasses/Traffic/BrnTrafficPvs.h"                // Pvs (UpdateRaceCarHulls' grid walk)
#include "SharedClasses/Traffic/BrnTrafficHull.h"               // Hull, StaticTrafficVehicle
#include "SharedClasses/Traffic/BrnTrafficFlowType.h"           // FlowType
#include "SharedClasses/Traffic/BrnTrafficSection.h"            // Section (the generator lane walk)
#include "SharedClasses/Traffic/BrnTrafficSectionFlow.h"        // SectionFlow (per-section spawn rate)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"
#include "GameShared/GameClasses/Algorithms/CgsShuffle.h"        // CgsAlgorithms::Shuffle (Reset pool shuffles)
#include <cmath>
#include <float.h>
#include <xtl.h>
#include <xboxmath.h>
#include <algorithm>   // std::min / std::max (UpdateGiveUpManoeuvre's vmaxfp128 / vminfp128 clamps)
#include "rw/math/vpu/matrix44affine_operation.h"               // rw::math::vpu::IsValid
#include <cfloat>    // FLT_MAX (the KF_MAX_FLOAT tuning seed)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h" // KU_INVALID_HULL
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"// CgsModule::Event / AddEvent / Append
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"   // MakeTrafficEntityId, KU_TRAFFIC_SCENE_ENTITY_TYPE_FLAG
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"       // Param::IsZombie
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"     // Vehicle, GetVehicleSpecies
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"
#include "rw/math/vpu/vector2_operation.h"          // MagnitudeSquared, Cross (Avoidance_CalculateDistancePosVelToOrigin)
#include "rw/math/vpu/vector3_operation.h"          // Magnitude
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficHullRuntime.h"
#include "SharedClasses/Traffic/BrnTrafficVehicleTraits.h"      // VehicleTraits
#include "rw/math/vpu/vector4_operation.h"                    // Splat
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"
#include "SharedClasses/Traffic/Junctions/BrnTrafficStopLine.h"  // StopLine
#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h" // JunctionLogicBox / TrafficLightController (UpdateEventStarts)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMathsUtils.h" // IsPointWithinSquishedCone
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicalVehicleInfo.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"
#include "GameSource/Jobs/Traffic/TrafficCommon.h"          // UpdateVehiclesJobParams
#include "GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.h"   // UpdateVehiclesJob
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"                       // KU_ENTITYTYPE_TRAFFIC_VEHICLE
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleTrafficIOInterfaces.h"      // AddCrashingTrafficEvent
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"
#include "rw/physics/rigidbody.h"                                                         // rw::physics::ACTIVE_BODY
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"                 // TrafficRemovedEvent
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventOutOverlapPair.h"
#include "GameSource/World/Traffic/BrnVehicleSoaData.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/GameState/BrnGameActions.h"                       // PrepareForModeAction
#include "GameSource/GameState/BrnGameEvents.h"                        // StreamingCompleteEvent (arm 192 + its latched answer)
#include "GameSource/GameState/TriggerQueryManager/BrnKillzoneAction.h" // KillzoneAction (arm 110)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficLogger.h" // Logger (mpLogger)
#include "GameSource/Resource/BrnResourceAllocator.h"                  // BrnResource::GetDebugAllocator (the Logger allocation)
#include "GameSource/GameState/BrnGameStateSharedIO.h"                 // EGameModeType
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"
#include "BrnTrafficEntityModule.h"
#include "BrnTrafficEntityModuleIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarToTrafficInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficAIInterfaces.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_CoarseQueryQueue.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h"
#include "GameSource/World/BrnEntityTypes.h"                                       // EEntityTypeID
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"                 // OutCoarseQueryResult
#include "GameShared/GameClasses/Numeric/CgsPolynomial.h"                          // CgsNumeric::SolveQuadratic (leap/stomp producer)
#include "GameSource/Math/BrnMathUtils.h"                                          // BrnMath::Magnitude2D (leap/stomp producer)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h" // CgsDev::DebugInterface (leap/stomp debug view)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"  // CgsDev::DebugRender::DrawSphere
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h" // CrashModeScoring::GetVehicleScoreData (leap/stomp score leg)
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"                          // LightTrigger, KU_LIGHT_TRIGGER_ID_OWNER_TAG (ManageTriggers)
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"                       // KU_MAX_HULLS (ManageTriggers)
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h" // BrnWorld::CheckVehicleForPowerPark (GenerateNearbyParkedTrafficOutput)

#define CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficParam.h"
// One literal (the original's __FILE__), not a named array: a named array is a separate .rdata
// object the XDK anchors other TU constants on (CalcDesiredSpeed 0x82717A18 loads
// KF_PARAM_BRAKE_LIGHT_ACCEL off its own lis, ours off the array base).
#define KAC_ARTIST_ASSERT_SOURCE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" \
    "../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"
#define CGS_ARTIST_ASSERT_HEADER_TRAFFIC \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficToRaceCarInterface.h"

// BrnTrafficEntityModule.h's asserts use the header's own literal BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE:
// ARTIST keeps one pooled copy of the path, shared with the inlined header accessors (e.g.
// GetTrafficPhysicsInfoForVehicl 0x82714514: one r27 for GetVehicle h:2459 and h:2500..2510).

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule_Constants.h"   // DWARF :85..:414, ARTIST slots 0x82CD23A4..0x82CD2450

namespace BrnTraffic
{
    namespace
    {
        // Five-lane resource request used by the console's DebugComponent and
        // DEBUG_VehicleFuzzyLogic allocations. X360 DoAllocate returns the same resource
        // shape; the host uses its current DebugAllocator and the first base-resource lane.
        void* AllocateTrafficDebugResource(size_t luSize, u32 luAlignment)
        {
            rw::BaseResourceDescriptors<5> lDescriptor;
            for (u32 luLane = 0; luLane < 5; ++luLane)
            {
                lDescriptor.m_baseResourceDescriptors[luLane].m_size = 0;
                lDescriptor.m_baseResourceDescriptors[luLane].m_alignment = 1;
            }
            lDescriptor.m_baseResourceDescriptors[0].m_size = static_cast<u32>(luSize);
            lDescriptor.m_baseResourceDescriptors[0].m_alignment = luAlignment;

            const rw::Resource lResource = BrnResource::GetDebugAllocator()->DoAllocate(
                reinterpret_cast<const rw::ResourceDescriptor&>(lDescriptor), 0);
            return lResource.m_baseResources[0];
        }
    }
}
namespace BrnTraffic
{
namespace
{
    // Console displacements for the members read below, kept as attestation only. They are
    // 32-bit-pointer values and never valid on this LP64 host; every read is by name.
    //   0x300 meState (:607) . 0x304 meStartingUpState (:608) . 0x310 meTearingDownState (:611)
    //   0x53790 mTrafficLightManager (:661) . 0x71840 mpData (:752)
    //   0x717DD mbPlayingShowtimeMode (:716) . 0x729FC miPerfMon_PrePhysicsUpdate (:898)

    // BrnUpdateSet bit 0 == "the simulation did not step this frame", measured here as
    // `clrlwi r29,r29,31` on the r8 parameter at 0x8274C6C0.
    const BrnUpdateSet KU_UPDATESET_SIM_PAUSED = 0x1;

    // One-shot leg gate, one named line per console leg with no body in the tree.
    // [DIAG] NOT IN THE X360 BINARY.

}
}
namespace BrnTraffic
{
namespace
{

    // Console offsets for the named members below, attestation only. They are 32-bit-pointer
    // displacements and never valid on this LP64 host.
    //   0x2F0  mePrepareStage (:602)    0x2F4  meReleaseStage (:603)   0x2F8 meResourceStage (:604)
    //   0x300  meState (:607)           0x304  meStartingUpState (:608)
    //   0x308  meRunningState (:609)    0x30C  meRunningStateToUseAfterStartup (:610)
    //   0x314  mReceiverQueue (:613)    0x71840 mpData (:752)
    //   0x713A0 maTrafficPhysicsInfoListBits (:686)   0x71B32 mbInReplay (:757)
    // (the last two are the stage-0 zero stores -- see the attestation in Prepare stage 0).

    // The resource-request ids the console bakes into LoadData case 0 / case 1
    // (`LoadTrafficLanes(&mReceiverQueue, 1, 5)`, `cmpwi r10,0x37`, `cmpwi ...,1`). Same
    // three values, same names, as BrnDirectorWorldMap.cpp:51-52 and
    // BrnTriggerQueryManager_Prepare.cpp:71 -- which is the corroboration that 0x37 is the
    // traffic-lanes response and not some other data reply.
    const s32 KI_DATA_ACQUIRE_REQUEST       = 1;
    const s32 KI_LANE_DATA_POOL_ID          = 5;
    const s32 KI_RESPONSE_GET_TRAFFIC_LANES = 55;   // 0x37

    // The vehicle-list request's event id: GetVehicleList passes literal 0 and the reply stage
    // asserts the payload's miEventId is 0 (.cpp:1108).
    const s32 KI_VEHICLE_LIST_REQUEST = 0;

    // The receiver-record KIND word both asset drains guard against (.cpp:1214 for ATTRIBS,
    // :1291 for PHYSICS). Same word position as EVENT_GET_TRAFFIC_LANES (55) and
    // EVENT_GET_SURFACE_LIST (66); 50 is the LoadGameData "asset is resident" reply. Promote
    // it to BrnGameDataEvents.h beside its two siblings when a wave that owns that header runs.
    const s32 KI_RESPONSE_LOAD_GAMEDATA_ASSET = 50;

    // The pool every per-vehicle-type asset request is posted to. Both inlined LoadVehicle
    // expansions store the literal 1 into the record's miPoolId
    // (`v149 = 1`, record +0x08) == BrnResource::E_POOL_PHYSICS.
    const s32 KI_VEHICLE_ASSET_POOL_ID = 1;

    // Prepare stage 3's two shrink constants, read into VMX splats at 0x8274A66C..0x8274A688.
    // 0.49000001f is a frame immediate; unk_820BA4C4 == 0.44f is dumped rodata (the four floats
    // at 0x820BA4BC are 50000 / 1.0 / 0.44 / 20.0), not a placeholder zero.
    //
    // SHIP-vs-REFERENCE, asm wins: LegacySrc subtracts a fixed KF_VEHICLE_BBOX_FATNESS
    // (BrnTrafficEntityModule.cpp:395-411); the ship clamps per vehicle type,
    //     fatness = min( 0.44f, 0.49f * min( halfX, halfY, halfZ ) )
    // which is what keeps the three `>= 0.0f` asserts satisfiable for a small vehicle type.

    // `addi r11, r28, 0x24` @0x8274A834 -- the scene VOLUME key for vehicle type N is
    // N + 36, zero-extended to the 64-bit VolumeId (`clrldi r11, r11, 32`), i.e. owner byte
    // 0. LegacySrc spells the base `KU_HACK_BASE_VOLUME_ID` and the name is kept.
    // (KU_HACK_BASE_VOLUME_ID: DWARF BrnTrafficTweakConstants.h:46.)

    // `li r29, 8` @0x8274A684 -- the VolumeTypeFlags AddDynamicVolume tags each traffic
    // vehicle-type box with. LegacySrc names it E_ENTITYTYPEFLAG_TRAFFIC_VEHICLE and
    // BrnEntityTypes.h gives it 0x00000008, so reference and ship agree. That enum has no home
    // in this tree, so the immediate is named rather than decomposed, the same way
    // BrnActiveRaceCar_wQ5_01.cpp names KU8_RACECAR_VOLUME_TYPE_FLAG == 1.
    const u8 KU8_TRAFFIC_VEHICLE_VOLUME_TYPE_FLAG = 8u;

    // The console's stack scratch for the box image. AddDynamicVolume block-copies 128 bytes
    // FROM the volume pointer (`li r5, 0x80` @0x822B1534), so the block must stay at least
    // that large. 4,096 is the console's own size (LegacySrc's `Vector3 laResourceBuffer[256]`)
    // and is kept.
    const size_t KU_VOLUME_SCRATCH_BYTES = 4096;

    // One-shot leg gate, one named line per console leg with no body in the tree.
    // NOT IN THE X360 BINARY.



    // LAYOUT: mReceiverQueue (BrnTrafficEntityModule.h:751) and mTrafficLightManager (:816) are
    // ordinary named members, so the compiler places them and declaration order is the whole
    // fact. What _AssertLayout pins is the ORDER of the ten-member state block this ladder
    // reads, the run ending `meTearingDownState before mReceiverQueue`.
}
}
namespace BrnTraffic
{
namespace
{
    // NAMED LEG GATE. One line per console leg with no body in this tree, logged once per
    // process. [DIAG] NOT IN THE X360 BINARY.


    const u32 KU_NETCRASH_FNV_BASIS = 2166136261u;
    const u32 KU_NETCRASH_FNV_PRIME = 16777619u;
    // CgsNumeric::Random's live state: the eight-word ring (+0x00), muSeed (+0x20) and
    // muOldestBufferIndex (+0x28); the tail up to the 16-byte alignment is padding.
    const u32 KU_NETCRASH_RANDOM_STATE_BYTES = 0x2C;

    const u32 KU_NETCRASH_NEAR_LAST   = 1200u;
    const u32 KU_NETCRASH_NEAR_PERIOD = 10u;
    const s32 KI_NETCRASH_NEAR_MAX_LINES = 91;

    u32 NetCrashFnv(u32 luHash, const void* lpData, u32 luBytes)
    {
        const u8* const lpBytes = static_cast<const u8*>(lpData);
        for (u32 luIndex = 0; luIndex < luBytes; ++luIndex)
        {
            luHash = (luHash ^ lpBytes[luIndex]) * KU_NETCRASH_FNV_PRIME;
        }
        return luHash;
    }

    // The X360 immediates this file needs that are not rodata reads. Each is an instruction
    // operand, recovered rather than guessed.

    // FillNewHull @0x82743600 / PickVehicleToSpawn @0x827235F8 both draw a 1..100 roll with
    // the same magic-division sequence (`mulhwu r,x,0x51EB851F ; srwi r,r,5 ; mulli r,r,100`
    // -- strength-reduced `% 100`), then `+ 1`. De-optimised back to the modulo it came from.
    const u32 KU_PERCENTAGE_ROLL_MODULUS = 100u;

    // ARTIST 82723880..827238B0 compares the full CgsID for TUSRV01 (the RV).
    // Showtime accepts unequal IDs, overriding the normal bus/truck percentage gate.
    const u64 KU_SHOWTIME_EXCLUDED_VEHICLE_ASSET_ID = 0xBF2EA6A46A160000ull;

    // StaticVehicles_RemoveDeadParam @0x827163D0 appends `{ luParam, 5 }` to the static
    // purgatory list. 5 == KU_PURGATORY_TIME_OFFLINE == KU_PURGATORY_TIME_ONLINE
    // (BrnTrafficConstants.h, both already attested at 5), which is why the console can bake
    // one immediate for both cases.
    const u16 KU_STATIC_PURGATORY_DECISION_FRAMES = 5u;


    // FillNewHull @0x82743878 flt_820BA8BC. Per-car forward jitter, as a fraction of spacing.

    // 0x82722FE8: the per-second bulb-warmth step UpdateEffects @0x82756D48 takes.


    // FillNewHull @0x82743698 flt_82001C98, the same clamp pair CalcTimeToNextGeneration
    // @0x82721B08 uses: raise the scaled rate to this floor, never above the section's own.

    // SpawnNewTraffic's generator half @0x82748?? -- the headway a generator demands behind the
    // section's first param, expressed in seconds of lane speed (`fmuls f0, mfSpeed, 2.0`).

    // Construct's tuning block writes each member as one 16-byte store; these two spell the
    // `vspltw`-then-`stvx128` and the lane-wise forms. [DIAG-FREE] pure de-inlining.
    inline void SetTuningSplat(VecFloat& lrOut, f32 lfValue)
    {
        lrOut = VecFloat(lfValue);
    }

    inline void SetTuningLanes(Vector4& lrOut, f32 lfX, f32 lfY, f32 lfZ, f32 lfW)
    {
        lrOut.mV.x = lfX;
        lrOut.mV.y = lfY;
        lrOut.mV.z = lfZ;
        lrOut.mV.w = lfW;
    }
}

// ============================================================================
// SECTION 3 -- density.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateDensity  @ 0x82716318
//
//   mfTrafficAmountScale = mfGameModeDensityScale;                 ; +464924 <- +464916
//   if (!mbAllowDivergentBehaviour && mfGameModeDensityScale > 0)  ; lbzx +464871
//       mfTrafficAmountScale =
//           lerp(flt_82F2FDE0, flt_82F2FDDC, (mActiveHulls.GetLength() - 9) * 0.015873017);
//
// The first line is what the parked chain depends on. The online arm thins the traffic as
// more hulls are switched on: 0.7 at 9 active hulls (one race car's full set) down to 0.3 at
// 72 (the whole pool), linear in between. The two endpoints are plain initialised data (no
// startup writer), the 9 and the 1/63 slope are constants. The `> 0` test is NaN-false, as
// the console's `ble` skip is.
// ----------------------------------------------------------------------------
// DWARF BrnTrafficEntityModule.cpp:274..:277 (file scope): the active-hull range is const (9 / 72 on PS3;
// ARTIST reads the 9 from its TU block, 0x820BA8A0), the two densities are plain tweakable data
// (.data 0x82F2FDDC = 0.3 / 0x82F2FDE0 = 0.7, in declaration order).
static f32 KF_DENSITY_MIN_TRAFFIC_DENSITY = 0.3f;  // :276 (internal: ARTIST anchors both off one base)
static f32 KF_DENSITY_MAX_TRAFFIC_DENSITY = 0.7f;  // :277

// ============================================================================
// SECTION 7 -- the active-hull set.
// ============================================================================

// DWARF lists BrnTraffic::UInt16IsLargerOrEqualWrapped(uint16_t, uint16_t) as a file-local function of this .cpp
// (per-file dump cpp:463, no locals, no call list); ARTIST holds no copy of it and materialises its result in the
// caller (0x827346B8 subfc / subfe: `(u16)(a - b) < 0x7FFF`).
static bool UInt16IsLargerOrEqualWrapped(u16 lu16A, u16 lu16B)
{
    // Two returns: the XDK then keeps the bool the caller tests (0x827346BC..0x827346D0); one `return a < b;` folds into the branch.
    if (static_cast<u16>(lu16A - lu16B) < 0x7FFFu)
    {
        return true;
    }
    return false;
}

namespace
{
    // UpdateEventStarts' online grid clear (0x82743D40 / 0x82743D44): KillAllTrafficInCylinder's radius
    // f1 = flt_820BA5E8 == 30.0f (0x41F00000) and height f2 = flt_820BA5E4 == 10.0f (0x41200000), x360rd.
}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T1 was dropped here -- this TU defines it once, above)
}
}
namespace BrnTraffic
{
namespace
{
    // One-shot leg gate, same pattern as the sibling partfiles. [DIAG] NOT IN THE X360 BINARY.

}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T1 was dropped here -- this TU defines it once, above)

    // 0x8274E694 `cmplwi r11, 0x64` is KU_START_PROTECT_UPDATE_FRAME_ONLINE == 100, already in
    // BrnTrafficConstants.h:153; the canonical one is used below.
}
}
namespace BrnTraffic
{
namespace
{


    // ---- SpawnShowtimeTraffic tuning -------------------------------------------------
    // 0x827430F4 flt_820BA86C. Sim seconds between showtime top-ups.
    // 0x82743300 flt_820BA7E4. The showtime base generation rate. The section's own
    // authored SectionFlow::muVehiclesPerMinute is NOT used -- only tested for zero.

}
}
namespace BrnTraffic
{
namespace
{
    // NAMED LEG GATE, file-local. NOT IN THE X360 BINARY.


    // ---- the generation tuning constants, recovered per call site -------------------------
    // AddGenerator @0x82734C18 flt_820BA4D0. Each generator on a hull is phase-shifted by this
    // fraction of its own period so a freshly activated hull does not emit every car at once.

    // (KF_GENERATOR_PHASE_SHIFT: DWARF BrnTrafficTweakConstants.h:59.)

// (fold: an identical definition of KF_MIN_VEHICLES_PER_MINUTE was dropped here -- this TU defines it once, above)

    // CalcTimeToNextGeneration @0x82721BD0 flt_820BA7DC. Divide-by-zero guard on the rate.

    // CalcTimeToNextGeneration @0x82721C14 flt_820BA5B4 and the inlined RandomFloat range
    // flt_820138AC == 0.40000004 == (1.2f - 0.8f) in f32, which fixes the max exactly
    // (the same min/range pair renders as `x * 0.40000004 + 0.80000001` at 0x826F99C0).
    // (KF_MIN/MAX_GENERATION_FACTOR: DWARF BrnTrafficTweakConstants.h:60/:61.)
}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T2 was dropped here -- this TU defines it once, above)

    // .rdata literals this TU reads by value.


}

// ----------------------------------------------------------------------------
// BrnTraffic::Neighbour::ConvertOurParameterToTheirs  @0x82705710 (EXPORT HOLE: named bl
// sites in UpdateParams_UpdatePlan @0x82737CE8 and UpdateParams_HandleLaneChanges
// @0x82725880, no per-function JSON). Body as in LegacySrc
// (SharedClasses/Traffic/BrnTrafficSection.h:323), whose three asserts are kept.
// ----------------------------------------------------------------------------
f32 Neighbour::ConvertOurParameterToTheirs(f32 lfOurParam) const
{
    CGS_ASSERT_STREAM_AT(lfOurParam >= static_cast<f32>(muOurStartRung),
                         "Parameter has a bad param for lane change: " << lfOurParam, CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 345);
    CGS_ASSERT_STREAM_AT(lfOurParam < static_cast<f32>(muOurStartRung + muSharedLength),
                         "Parameter has a bad param for lane change: " << lfOurParam, CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 346);

    f32 lfTheirParam;
    s32 liDelta = muTheirStartRung - muOurStartRung;
    lfTheirParam = lfOurParam + static_cast<f32>(liDelta);

    CGS_ASSERT_STREAM_AT(lfTheirParam >= 0.0f, "Param has negative param after lane change: " << lfTheirParam, CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 352);
    return lfTheirParam;
}
}
namespace BrnTraffic
{
namespace
{


    // CalcAcceleration's E_BEHAVIOUR_SLOWING_FOR_CRASH arm (@0x82717870..0x82717898).
    // ⚠️⚠️ BOTH ARE ZERO ON THE CONSOLE AND THAT IS NOT A PLACEHOLDER -- see the banner on
    // UpdateParams_CalcAcceleration below. Their dyn-init thunks multiply flt_830180B0
    // (m/s -> mph, 2.2369363f) by 80.0f and 2.0f, but the CRT runs those two thunks 527
    // initialiser slots BEFORE the one that computes flt_830180B0, so both products are
    // taken against its image 0.0f. Do not "restore" 178.955f / 4.4739f: that is the value
    // the source intended and NOT the value the shipped game computes, and it would make the
    // slow-for-crash arm accelerate.
    // (now KF_CALCACCEL_MAX_SYMP_CRASH_SPEED / KF_CALCACCEL_MAX_SYMP_CRASH_ACCEL at the top of this file, DWARF :310 / :311.)


    // UpdatePlan's lane-change arm (@0x827381D8 / @0x827382DC) and FindNearestParamInFront
    // (@0x827252C4 / 0x82725840).
    const u32 KU_FIND_NEAREST_MAX_EXTRA_SECTIONS   = 9;
    const u32 KU_FIND_NEAREST_MAX_MERGING_SECTIONS = 3;

    // UpdateParams_PrecalcBehaviourParams @0x82717C48. Every literal below is the value IDA
    // folds for the named .rdata symbol in that function's listing.
    const u32 KU_PARAM_NUM_BEHAVIOUR_SCORES     = 6;      // the ProcessParamRules output count
    const u32 KU_PARAM_BUSY_PHYSICAL_TRAFFIC_COUNT = 5;   // 0x827180E8 cmplwi r11, 5

    // UpdateParam_CheckIfNeedToSlow @0x82738468 / DoesParamNeedToStopForStopline @0x827249F8.
    // (KF_STOP_LINE_REACTION_DISTANCE: DWARF BrnTrafficTweakConstants.h:171.)
    // (KF_PARAM_NEXT_PARAM_TIME_THRESHOLD: DWARF BrnTrafficTweakConstants.h:72.)
    // (KF_PARAM_AVOIDANCE_BIAS: DWARF BrnTrafficTweakConstants.h:70.)
    // mxEffectAndHistoryState bit 0, set/cleared by UpdateParams_CalcDesiredSpeed
    // (`stb r11, 0x1A(r20)` at 0x82717A4C / 0x82717A60): the brake-light effect bit.
    const u8 KX_EFFECT_BRAKING = 0x01;

    inline VecFloat SplatLane(f32 lfValue)
    {
        const VecFloat lLane(lfValue);
        return lLane;
    }
}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T2 was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)

    // LegacySrc KF_MAX_DIST_ACROSS_LANE_lhs, folded by the ship into `ring * 1.4f -
    // flt_820BA4D0(0.7f)` at 0x8273ABB0. Deliberately NOT the module member
    // KF_MAX_DIST_ACROSS_LANE (DWARF :802): the spawn path uses the literal.
}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)

}
}
namespace BrnTraffic
{
namespace
{

    // flt_820BA5E4 (the module's shared 10.0f). Below this speed a param does not start a
    // sympathetic crash -- there is nothing to chain off.

    // The race-car EntityId BuildListOfCrashingThings packs at 0x82737B78 (`slwi r11,r30,10`
    // then `oris r11,r11,0x100`). Same 14/10 split as MakeTrafficEntityId, owner byte 1 --
    // the same pair UpdateExtremeSwerving uses in _wT3_02.cpp.
    const u32 KU_RACE_CAR_PART_INDEX_SHIFT = 10;
    const u32 KU_RACE_CAR_OWNER_PACKED     = 0x01000000u;
    const u32 KU_NUM_BITS_FOR_ENTITY_NUM   = 14;

    // The same two owner bytes, unpacked (GetSympCrashingTargetPos @0x82708C24 `srwi r11,id,24`
    // then `cmplwi 2` / `cmplwi 1`).
    const u32 KU_ENTITY_OWNER_RACE_CAR = 1;
    const u32 KU_ENTITY_OWNER_TRAFFIC  = 2;

    // A showtime list entry only becomes a crash magnet with this bit set
    // (`lbz r11, 4(r29) ; rlwinm r11,r11,0,30,30` @0x82737C40). The producer is
    // GeneratePotentialLeapedAndStompedCarsOutput @0x8271F298 (`ori r11, r11, 2` at 0x8271F9B0,
    // a crash spike running and the car on screen within 50 m); it also rebuilds the list and
    // its count every frame. Nothing in the image names the bit -- so it stays the console's own
    // literal rather than an invented enumerator. DebugComponent::DrawShowtime @0x8275CA58 tests
    // the same bit.
    const u8 KU_SHOWTIME_INFO_FLAG_CRASH_MAGNET = 0x02u;


// (fold: an identical definition of SplatLane was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)
}
}
namespace BrnTraffic
{
namespace
{
    // SafeRequestMakeVehiclePhysical's sympathetic-crash seed, 0x8274B340..0x8274B348.
    // The modulus is the 0x446F8657 magic-multiply reciprocal's divisor and the split is the
    // literal `cmpwi r11, 0x32`. Deliberately NOT shared with the identically-valued pair in
    // _wT3_02.cpp: that seat's split is a computed percentage (slider*35 + 30) and this one is a
    // hard 50, so they are two different constants that happen to share a modulus.
    const u32 KU_SYMP_CRASH_PERCENT_MODULUS   = 101u;
    const s32 KI_SYMP_CRASH_ACCELERATE_PERCENT = 50;

    // ---- the two maNewCrashedVehicles drains --------------------------------------------
    // The 14/10 traffic entity-id split MakeTrafficEntityId packs (BrnTrafficConstants.h),
    // unpacked.
    // (KU_ENTITY_INDEX_SHIFT / KU_ENTITY_INDEX_MASK live in BrnTrafficConstants.h.)
    // (KU8_TRAFFIC_ENTITY_OWNER now lives beside MakeTrafficVolumeInstanceId in BrnTrafficConstants.h.)

    inline u32 EntityIndexOf(CgsSceneManager::EntityId lId)
    {
        return (static_cast<u32>(lId) >> KU_ENTITY_INDEX_SHIFT) & KU_ENTITY_INDEX_MASK;
    }

    // MakeTrafficVolumeInstanceId: its home is BrnTrafficConstants.h (DWARF :163, body in the header at
    // :165), where the console's KillDyingVehicleEntity 0x8272F678..0x8272F68C derivation now lives.
    // (Crash parity FX-NETCRASH 2026-09-24: this anonymous-namespace copy was folded there, because
    // CrashModule::HandleNetworkCrashingTraffic needs the same helper from another TU.)
    //
    // At THIS file's own call site the console folds the build differently again --
    // GenerateCrashedVehicleEvents 0x827202C0 `sldi r27, r29, 32`, shifting the whole victim
    // EntityId (owner 2 and the index already packed by MakeTrafficEntityId) into the high
    // dword. That produces the identical 64-bit value: (2<<24 | idx<<10) << 32 ==
    // 2 << 56 | idx << 42.

    // GenerateCrashedVehicleEvents' three literal arguments, `li r31,3` / `li r11,4` /
    // `li r11,1` at 0x827204E4 / 0x827205CC / 0x827205C4.
    // FLAG (name inferred, value asm-literal): culling group 3 has no symbol anywhere in this
    // tree -- the named neighbours are 0 WORLD, 2 CARS, 7 PROPS, 8 PARTS, 9 the detached-part
    // group (BrnPropEntityModule.cpp / BrnPhysicalWheel.cpp), and 3 is the one ordinary traffic
    // does NOT use: UpdateCollidableVehicles (_wT4_01.cpp) registers a driving car in group 2.
    // So a car that has just started crashing is moved into its own group.
    const s32 KI_CULLING_GROUP_CRASHED_TRAFFIC = 3;

// (fold: an identical definition of KU_HACK_BASE_VOLUME_ID was dropped here -- this TU defines it once, above)
}
}
namespace BrnTraffic
{
namespace
{
    // DWARF BrnTrafficEntityModule.cpp:249 / :250 (namespace BrnTraffic consts): flt_820BA86C == 2.0f
    // (the value a side timer is RESET to when it starts accumulating) and flt_82004014 == 0.1f (the
    // threshold). UpdateVehicleStuckTimers(TrafficPhysicsInfo*) (DWARF h:1869) passes both to the
    // header-inline-declared UpdateVehicleStuckSideTime itself (lfs at 0x82708DA0 / 0x82708D9C); its
    // one caller GenerateDriverInputs @0x827492F8 sets neither f1 nor f2.

    // The two bits of TrafficPhysicsInfo::muContactSideFlags the console tests (`li r5, 1` then
    // `li r5, 2` at 0x82708D94 / 0x82708DB0), paired with mfStuckTimeFront (+0xFCC) and
    // mfStuckTimeBack (+0xFD0) in that order.

    // GenerateDriverInputs' own RODATA, dumped headless from the ARTIST image:
    //   flt_820047C8 == 0.05f  stuck-timer threshold that forces gas/brake to zero and re-sends
    //   flt_820BA5E4 == 10.0f  mfTimeNotDriving after which the car gives up
    //   flt_820BA8BC == 0.3f   per-frame gas ramp on the Showtime divergent-behaviour leg
    //   flt_82001C98 == 1.0f (f30)   flt_82001CC0 == 0.0f (f31)




    // ---- the normal-physical driving leg's own RODATA (headless idat) --------
    // CalculateDriverGasBrake @0x82718CD8
    // CalculateAndSetSteering @0x82718E48. The threshold is lane 3 of unk_8300CBE0, a dyn-init
    // .data vector recovered from its thunk at 0x82C66E50: {0.2, 1.0, 0.94, 0.6}.
    // DriveTowardsTarget @0x8273DFC0
    // flt_8300C950, a dyn-init product recovered from its thunk at 0x82C66C30:
    // flt_82F31928 (0.44704, mph->m/s) * flt_820BA5E4 (10.0) == 10 mph in m/s.

    // ---- UpdateRecoveringFromSlam @0x8273E778 ----
    // flt_82005548 (0x8273E868). Read out of the image: `x360rd.py 82005548` -> 40200000 == 2.5f.
    // Seconds of PHYSICAL life for which a shoved car drives on the recorded slam direction
    // before it falls through to DriveTowardsTarget.

    // ---- UpdateExtremeSwerving @0x8273E8D0's own RODATA (headless idat) ----
    //   flt_8200473C  == 0.4f    the crash-slider level below which the arm just drives
    //   unk_8300C9F0  == splat(1600.0f), dyn-init thunk 0x82C66C50 from flt_820BA810 (1600) --
    //                            a SQUARED distance, so 40 m to the local player's car
    //   flt_820BA5B4  == 0.8f    per-frame roll that keeps a far car driving instead of crashing
    //   flt_82009D58  == 35.0f / flt_820BA5E8 == 30.0f  the (slider*35 + 30) percentage split
    //                            between the two sympathetic-crash styles
// (fold: an identical definition of KU_SYMP_CRASH_PERCENT_MODULUS was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KU_RACE_CAR_PART_INDEX_SHIFT was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KU_RACE_CAR_OWNER_PACKED was dropped here -- this TU defines it once, above)

    // ---- TryClearupOffscreenTraffic @0x8273C4C8's own constants ----------------------------
    // unk_8300CC80 is a .bss splat, so it reads 0 by definition; recovered through its
    // dyn-init thunk, which is itself an EXPORT HOLE (no per-function JSON) and was read out
    // of the image with tools/re/ppcdis.py:
    //   0x82C662F8  lfs f0, -0x2AF4(r11)   ; r11 == 0x82010000  ->  flt_8200D50C
    //   0x82C66308  addi r11, r11, -0x3380 ;                    ->  unk_8300CC80
    //   0x82C6630C  vspltw v0, v0, 0 ; stvx128 v0, r0, r11
    // and tools/re/x360rd.py reads 0x8200D50C == 22500.0f. It is a SQUARED distance: 150 m.
    // The two showtime-only bands, read straight out of .rdata (x360rd):

    // 0x8273C95C..0x8273C998 compares the vehicle asset's CgsID against two baked 64-bit
    // literals, assembled `lis/ori` into the high word and `insrdi ...,32,0` into the low:
    //   0xBF2E42A8A7700000 and 0xBF2E42A99B940000.
    // Decoded with the project's own CgsID packing (tools/volatility CgsIDUtilities, base-40)
    // they are the two US BUSES, "TUSB01" and "TUSB02" -- the only traffic types the showtime
    // mid-band cull spares. FLAG (name inferred from the decode, not from a symbol).
    const CgsID KX_VEHICLE_ID_BUS_01 = 0xBF2E42A8A7700000ULL;   // "TUSB01"
    const CgsID KX_VEHICLE_ID_BUS_02 = 0xBF2E42A99B940000ULL;   // "TUSB02"

// (fold: an identical definition of KU_ENTITY_INDEX_SHIFT was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KU_ENTITY_INDEX_MASK was dropped here -- this TU defines it once, above)

// (fold: an identical definition of EntityIndexOf was dropped here -- this TU defines it once, above)

    inline VecFloat SplatDrive(f32 lfValue)
    {
        const VecFloat lLane(lfValue);
        return lLane;
    }

    inline Vector3 ZeroVector3()
    {
        Vector3 lZero;
        lZero.SetZero();
        return lZero;
    }

// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)


    // clearupKills is NOT a partition member and the printed line says so.
    // TryClearupOffscreenTraffic does not demote directly: it calls RemoveVehicle, which
    // only MARKS the param, and the actual StopVehicleBeingPhysical comes a frame or more
    // later through KillDyingVehicleEntity. So the partition of giDemoteCalls is
    // recycle + return + killDying, and clearupKills is reported beside it as the upstream
    // cause of most of the killDying column -- lagged, so the two never have to agree.


    // [DIAG] NOT IN THE X360 BINARY -- the [T-static-clearup] witness of GenerateDriverInputs'
    // static section (FX-TRAFFIC4 item 1): first visit per vehicle, every clear-up, a census.


    // One-shot gate banner -- NOT IN THE X360 BINARY. Retire with the last gate below.

}

// ============================================================================================
// FX-TRAFFIC4 item 3 (crash parity wave 5, 2026-09-24) -- the avoidance steering.
//
// DriveTowardsTarget @0x8273DFC0 steers every driving physical car through
// CalculateAndSetSteeringUsingAvoidance @0x8273D258 (the call at 0x8273E56C) unless it is in the
// first three seconds of an extreme swerve, and pulls the handbrake to 0.5 when the risk that
// call reports reaches 0.7 (0x8273E71C). The call was a gate falling back to plain target
// steering with a zero scale, and nothing under it had a body:
//   PrecalculateAvoidanceFeelerData            @0x82708E78  DWARF h:1890 (Reset, 0x8272D7E8)
//   Avoidance_GetBestVehicleDirection          @0x8272C248  h:1899
//   Avoidance_CalculateFeelers                 inlined      h:1902 (0x8272C344..0x8272C4EC)
//   Avoidance_CalculatePassingScore            @0x827199B8  h:1893
//   Avoidance_CalculateDistancePosVelToOrigin  @0x82708DD0  h:1896
//   Convert3DVectorTo2D                        inlined      BrnTrafficMathsUtils.h:191
//   GetAvoidPassImpactTimeMax .. GetAvoidMaxOverallRisk     inlined      h:1113..:1128
// so a driving car steered straight at its target through whatever was in the way, never
// pulled the handbrake, and its steering record never took CalculateAndSetSteering's 1.3
// high-risk scale.
//
// THE PIPELINE. Five feelers: straight ahead and 15 / 30 degrees to either side (maFeelerCosSin
// holds (cos, sin) of 75 and 60 degrees). Each is flown at the car's own speed against every
// lane of every mCachedCollidableList packet -- the race cars and the avoidable traffic that
// UpdateCollidableVehicles @0x827302C8 cached, pad lanes parked at FLT_MAX -- and keeps its
// worst passing score. A pass scores 0 when the other car is more than 3 m above or below,
// coincident, moving with us, or further than t = |relPos|^2 / |relVel|^2 = 4; otherwise
// (4 - t) * 10 + (10 - min(|miss distance|, 10)). Each feeler adds
// (1 - clamp01(dot(feeler, target))) * 10 for being off course; the car takes the feeler with
// the lowest total (the first one on a tie), and the risk is the mean total over 50, clamped to
// [0, 1]. At risk 0.2 or more, and 1 m or more from the target, the steering direction becomes
// the best feeler (dot >= 0.94) or moves toward it by mfSimTimeStep (dot < 0.94);
// CalculateAndSetSteering then scales the record by 1.3 from risk 0.6.
//
// VMX->portable, this file's convention: vrefp / vrsqrtefp + Newton steps are an exact 1/x or
// 1/sqrt, XMVectorSin / XMVectorCos are std::sin / std::cos. A vmaddfp / vmaddfp128 whose operands
// are all plain values is FUSED -- one rounding, std::fma lane by lane (crash parity FX-NETCRASH,
// REVIEW_G item 4, 2026-09-24: 0x8272C40C / 0x8272C424 the + feelers, 0x82719B5C the passing
// score, 0x8273D33C the steering blend). The Newton steps' vnmsubfp / vmaddfp stay inside the
// exact-reciprocal convention: from an exact estimate their fused result IS the rounded 1/x.
// vmaxfp / vminfp keep a NaN operand (AvoidVmxMax / AvoidVmxMin), and every compare keeps the
// console's NaN polarity (a NaN fails a vcmp*fp. all-lanes test).
// ============================================================================================
namespace
{
    // PrecalculateAvoidanceFeelerData's two floats: flt_820BA254 == 0x3FC90FDB (pi / 2) and
    // flt_82F2FDFC == 0x3E860A92 (15 degrees in radians), the DWARF's
    // BrnTraffic::KF_TRAFFIC_AVOIDANCE_FEELERS_ANGLE (PS3 bytes 3E 86 0A 92).
    // DWARF BrnTrafficConstants.h:118 `const float32_t`; ARTIST holds it in .data with no CRT
    // writer, rwmath's DegToRad folded at compile time (15 * DEGREES_TO_RADIANS == 3E860A92).
    const f32 KF_TRAFFIC_AVOIDANCE_FEELERS_ANGLE = rw::math::fpu::DegToRad(15.0f);   // flt_82F2FDFC

    // vmaxfp / vminfp: a NaN operand is the result (rw::math::vpu::Max / Min are ternaries that
    // hand back the other operand).
    inline f32 AvoidVmxMax(f32 lfA, f32 lfB)
    {
        if (lfA != lfA) { return lfA; }
        if (lfB != lfB) { return lfB; }
        return (lfA > lfB) ? lfA : lfB;
    }

    inline f32 AvoidVmxMin(f32 lfA, f32 lfB)
    {
        if (lfA != lfA) { return lfA; }
        if (lfB != lfB) { return lfB; }
        return (lfA < lfB) ? lfA : lfB;
    }

    // One vehicle's lane of a CollidableVehicleInfo4 member (the console's lvsl / vspltw lane
    // splat at 0x8272C5CC / 0x8272C61C), by name like SetLane rather than by pointer arithmetic.
    inline f32 AvoidPacketLane(const Vector4& lrMember, u32 luLane)
    {
        switch (luLane)
        {
        case 0:  return lrMember.mV.x;
        case 1:  return lrMember.mV.y;
        case 2:  return lrMember.mV.z;
        default: return lrMember.mV.w;
        }
    }

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witnesses, capped: the first
    // KI_AVOID_QUIET_DIAG_CAP avoidance calls below the 0.2 risk gate, every call at or above it
    // up to KI_AVOID_DIAG_CAP, and each handbrake pull up to KI_AVOID_HANDBRAKE_DIAG_CAP.


}

// --------------------------------------------------------------------------------------------
// BrnTraffic::Convert3DVectorTo2D  (DWARF BrnTrafficMathsUtils.h:191, `void Convert3DVectorTo2D(
// const Vector3 l3DVector, const Vector2& l2DVector)`), declared in BrnTrafficMathsUtils.h. No
// out-of-line body in either build: its X360 reader, Avoidance_CalculatePassingScore @0x827199B8,
// inlines it as one vperm through unk_82CDA450 == {00010203, 18191A1B, 00010203, 00010203}
// (0x82719AF4 / 0x82719AF8, both operands the same vector) -- the XZ ground plane as a Vector2:
// lane 0 = x, lane 1 = z, lanes 2 and 3 = x again. Defined here, beside that reader.
// --------------------------------------------------------------------------------------------
void Convert3DVectorTo2D(Vector3 l3DVector, Vector2& l2DVector)
{
    l2DVector = Vector2(l3DVector.X(), l3DVector.Z());
}

// ============================================================================================
// FX-TRAFFIC3 item 1b (crash parity wave 5, 2026-09-24) -- CC-2's BACK-OFF: the stuck test and
// the stuck-reverse manoeuvre.
//
// CC-2 (e179f6a2) made the contact sides reach mfStuckTimeFront / mfStuckTimeBack, so the wedge
// arm cuts gas and brake after 0.05 s. The two legs after it were still gates:
//   CheckIfPhysicalVehicleIsStuck @0x8272C010 (DWARF h:1863), called by DriveTowardsTarget at
//     0x8273E150 (true -> 0x8273E75C: no driving this frame) and by UpdateGiveUpManoeuvre
//   UpdateStuckReverseManoeuvre   @0x82719430 (DWARF h:1395), called by GenerateDriverInputs'
//     STUCK_REVERSE arm at 0x827493C8
// so a car pinned at its nose sat with its pedals cut for ever and never backed off.
// ============================================================================================
namespace
{
    // DWARF BrnTrafficUnity `KF_MIN_TIME_FOR_STUCK` (PS3 0x404CCCCD). X360 flt_820BA868 == 3.2f,
    // read at 0x8272C11C against both side timers.

    // DWARF `KF_VEHICLE_STUCK_REVERSE_CHANCE` (PS3 0x3ECCCCCD). X360 flt_8200473C == 0.4f, compared
    // at 0x8272C1DC with a RandomFloat(0, 100) draw (the range is flt_820BA5C8 == 100.0f, read at
    // 0x8272C1C0): a PERCENT, so a front-stuck car starts reversing on 0.4 % of its tests.

    // DWARF BrnTrafficEntityModule.cpp:378 `kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W`:
    // the .bss vector unk_8300C9C0, filled by the CRT thunk at 0x82C66E08..0x82C66E4C from
    // flt_820BA5F4 (3.0), flt_820C0800 (0.866 == 0x3F5DB22D), flt_820BA86C (2.0), flt_82001CC0 (0.0).
    // (the vector now sits with the file's other namespace-scope constants at the top of this file, DWARF order.)

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witnesses, capped: every stuck response
    // other than NONE, the first KI_STUCK_NONE_DIAG_CAP NONE responses and as many live timers
    // still below the threshold, and each stuck-reverse car's start / phase change / end
    // (per-vehicle last-logged phase).


}

// ============================================================================================
// FX-TRAFFIC4 item 2 (crash parity wave 5, 2026-09-24) -- the THREE-POINT TURN.
//
// DriveTowardsTarget starts it (0x8273E6B0 SetCurrentManoeuvre(E_MANOEUVRE_3_POINT_TURN) when the
// target is more than 15 m BEHIND the car, the car is in no manoeuvre and its param faces the other
// way), and GenerateDriverInputs' jump-table arm for manoeuvre 2 (0x82749500) drives it. The arm was a
// gate: the car kept the zero-control record, so it sat still until the ten-second no-driving latch
// made it give up. Update3PointTurnManoeuvre @0x827190B0 had no body in the tree.
// ============================================================================================
namespace
{

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witnesses of the manoeuvre, capped: each
    // car's first phase-0 frame, its phase change and the end (per-vehicle last-logged state).


}
}
namespace BrnTraffic
{
namespace
{
    // The traffic owner byte MakeTrafficEntityId packs (BrnTrafficConstants.cpp: owner(2) << 24)
    // and the 14-bit index field above the 10-bit part field. The console reads them back inline
    // as `HIBYTE(id)` and `(id >> 10) & 0x3FFF`; spelled here through the same geometry rather
    // than re-derived, because ::EntityId in this tree is the raw packed word.
    // The owner byte is read back the same way on the volume-instance side:
    // `srwi r11, r30, 24 ; cmplwi r11, 2` at 0x8274B44C / 0x8274B474 (wave T4's copy of this
    // constant, folded away here by issue #20 -- same value, same type).
    const u32 KU_TRAFFIC_ENTITY_OWNER      = 2u;
    const u32 KU_ENTITY_OWNER_SHIFT        = 24u;
// (fold: an identical definition of KU_ENTITY_INDEX_SHIFT was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KU_ENTITY_INDEX_MASK was dropped here -- this TU defines it once, above)

    // uint8_t, as CgsSceneManager::EntityId::GetOwner (DWARF CgsEntityId.h:57) returns it: ARTIST reads the
    // owner of an id in memory as one byte (DEBUG_RenderContactPoint 0x82708304 lbz).
    inline u8 EntityOwnerOf(CgsSceneManager::EntityId lId) { return static_cast<u8>(static_cast<u32>(lId) >> KU_ENTITY_OWNER_SHIFT); }
// (fold: an identical definition of EntityIndexOf was dropped here -- this TU defines it once, above)

}
}

// ============================================================================
// FX-TRAFFIC3 (crash parity wave 5, 2026-09-24, CC-1) -- the post-wreck traffic clear.
//
//   TrafficEntityModule::HandleResetRaceCarEvents @0x82742CE8 (58 insns, DWARF h:1446)
//
// It had no body and PostPhysicsUpdate's RUNNING arm never made the console's call at 0x8274EA5C.
// The producer was live all along -- VehicleManager::ProcessResetEvents posts a RaceCarResetEvent
// for every reset (BrnVehicleManager_WriteOutVehicleStats.cpp, 0x82617E28) and the manager output
// interface reaches this buffer every frame -- and KillAllTrafficInCylinder is bodied, so only the
// consumer was missing: after a wreck the player was put back on the road with the traffic (parked
// cars included) still standing on and around the reset point.
// The PS3 twin (DecFIGS 0x939344) is the same body.
// ============================================================================
namespace BrnTraffic
{
namespace
{
    // DWARF BrnTrafficEntityModule.cpp:119 / :120 / :122 (`const float32_t`), plain .rdata read
    // with x360rd: the offline radius, the shared half-height, and the online radius, loaded at
    // 0x82742DB0 / 0x82742D90 / 0x82742DA8 off one base (r31 = flt_820BA5E4).

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witness of each consumed reset, capped.


}
}

// ============================================================================
// FX-TRAFFIC3 (crash parity wave 5, 2026-09-24, CC-2) -- the contact-side detector.
//
//   TrafficEntityModule::HandleContactPoints      @0x827340C0 (190 insns, DWARF h:1462)
//   TrafficEntityModule::ProcessContactPoint      @0x82720C68 (150 insns, DWARF h:1470)
//   TrafficEntityModule::DEBUG_RenderContactPoint @0x827082B8 ( 51 insns, DWARF h:1920)
//
// None of the three had a body and PostPhysicsUpdate's RUNNING arm never made the call the
// console makes at 0x8274EA68. So TrafficPhysicsInfo::muContactSideFlags stayed 0 and
// mfStuckTimerDebounce never moved: UpdateVehicleStuckTimers never grew mfStuckTimeFront /
// mfStuckTimeBack, and GenerateDriverInputs' wedge arm (0x827496C8, stuck > 0.05 s -> gas and
// brake forced to 0) could not fire. A traffic car the player pinned at its nose or tail kept
// driving into him.
//
// The PS3 twins (DecFIGS 0x95E0DC / 0x95DBDC) name every constant and local used below.
// ============================================================================
namespace BrnTraffic
{
namespace
{
    // DWARF BrnTrafficEntityModule.cpp:238 / :240 -- `const VecFloat`. Both are .bss splats
    // (a .bss slot reads 0 off the image by definition) filled by CRT thunks, which run in
    // definition order:
    //   0x82C669B8  lfs flt_82004018 (0.75) ; lvlx ; vspltw ; stvx128 -> unk_8300CCF0
    //   0x82C669E0  lfs flt_820BA540 (0.9)  ; ...                    -> unk_8300CA00
    //   0x82C66A08  lfs flt_82004018 (0.75) ; ...                    -> unk_8300CC10
    // i.e. KF_CONTACT_FRONT_BACK (:238), KF_CONTACT_SIDE (:239), KF_CONTACT_DISCARD_SIDE (:240).
    // ProcessContactPoint reads unk_8300CC10 for its sideways test (0x82720E10) and
    // unk_8300CCF0 for both front/back tests (0x82720E40); the PS3 twin loads
    // KF_CONTACT_DISCARD_SIDE and KF_CONTACT_FRONT_BACK at the same two sites. KF_CONTACT_SIDE
    // has no reader anywhere in the image (findinit: its writer is its only site) and is not
    // carried. Typed as DWARF declares them (`const VecFloat`, :238 / :240): the splat is constructed by the
    // thunk and read back with lvx128, and the tests below are the VMX compares (ProcessContactPoint's DWARF
    // locals lfDirDot / lfRightDot are VecFloat, its calls rw::math::vpu::Abs<VecFloat> and operator*<VectorAxisX/Z>).
    // (KF_CONTACT_FRONT_BACK / KF_CONTACT_SIDE / KF_CONTACT_DISCARD_SIDE now sit at the top of this file, DWARF order.)

    // DWARF BrnTrafficEntityModule.cpp:241 `const float32_t`. Both stores load it as
    // `lfs f0, flt_82001C98` (1.0) at 0x82720E68 / 0x82720EA0; the PS3 twin stores 1.0.

    // DEBUG_RenderContactPoint's arrow: `lfs f0, flt_8200426C` (5.0) splatted into the
    // vmaddfp at 0x8270835C. The PS3 twin builds the same splat from an immediate
    // (0x40A00000), i.e. a literal in the source; named here for the citation.

    // rw::RGBA::RGBA @0x821F05B0 packs (a<<24)|(b<<16)|(g<<8)|r, and DEBUG_RenderContactPoint
    // passes the folded words in r4 (`lis r4,-0x100 ; ori 0xFF00 / 0xFFFF`):
    // RGBA(0,255,0,255) against the world, RGBA(255,255,0,255) against anything else.
    // KU_DEBUG_CONTACT_WORLD_COLOUR retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 255, 0, 255), the immediate the u32 constant gave
    // KU_DEBUG_CONTACT_OTHER_COLOUR retired (no DWARF name): its 1 use(s) spell rw::RGBA(255, 255, 0, 255), the immediate the u32 constant gave

    // [DIAG] NOT IN THE X360 BINARY. BRN_TRAFFIC_DIAG witnesses for the live check: the side
    // flags this detector raises and the frames that carried traffic contacts at all (so a run
    // without a [T-contact-side] line can tell "no contact" from "no flag"). Capped.


}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of KU_TRAFFIC_ENTITY_OWNER was dropped here -- this TU defines it once, above)

    inline u32 GetEntityWordOwner(u32 luEntityWord)
    {
        return luEntityWord >> 24;
    }

    // `extrwi r29, r4, 14, 8` == the EntityId's 14-bit entity index at bit 10.
    inline u32 GetEntityWordIndex(u32 luEntityWord)
    {
        return (luEntityWord >> 10) & 0x3FFFu;
    }
}
}
namespace BrnTraffic
{

namespace
{
    // ---- recovered constants (provenance in the file banner) -----------------------------

// (fold: an identical definition of KF_JUNCTION_FUP_MAX_RADIUS_SQ was dropped here -- this TU defines it once, above)

    // BrnTrafficEntityModule.cpp:345/:346/:347 (DecFIGS). The three per-vehicle scores.
    // DWARF types them `const VecFloat` (:345 / :346 / :347): dynamic-initialised splats, read back with lvx128.
    // (KF_JUNCTION_FUP_PHYSICAL_SCORE / _FATAL_SCORE / _NOT_DRIVING_SCORE now sit at the top of this file, DWARF order:
    //  unk_8300CC50 @0x82C66CF0, unk_8300CEC0 @0x82C66D18, unk_8300C9D0 @0x82C66D40.)

    // BrnTrafficEntityModule.cpp:349 (DecFIGS). flt_820BA8F8, plain .rdata.

    // BrnTrafficEntityModule.cpp:351 (DecFIGS). unk_8300CB00, dyn-init @0x82C66D68.
    // 14400 m^2 == 120 m from the behaviour centre (the DWARF locals in
    // JunctionFUP_StopOffscreenTraffic call it lBCToVehicle -- "BC" is that centre, which the
    // module keeps as mCameraLastFrame's Pos row, X360 +0x728C0).
    // (KF_JUNCTION_FUP_FAR_FROM_BEHAVIOUR_CENTRE_SQ, DWARF :351 `const VecFloat`, now sits at the top of this file.)

    // BrnTrafficEntityModule.cpp:353/:354 (DecFIGS). flt_82001C98 / flt_820BA62C.

    // KF_JUNCTION_FUP_SCORE_NEEDS_ACTION / _ONLINE_SCORE_NEEDS_ACTION: BrnTrafficConstants.h (DWARF h:130 / :131). The physical-kill
    // arm below spells the second test inline (0x82745B3C..0x82745B70), honouring mbDEBUGOverrideJunctionFUP as the console does.

    // ---- the crash-slider set, all plain .rdata ------------------------------------------
    // flt_820BC59C == 0.011111111f == 1/90, the reciprocal of (MAX_SCORE - ZERO_POINT).


    typedef CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> TrafficBitArray;

    // The tree's standard "this leg is not reconstructed" probe: one line, once.


// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)
}
}
namespace BrnTraffic
{
namespace
{
    // ---- the console's own .rdata literals -------------------------------------------------
    // ⛔ INIT-ORDER CHECKED, BOTH EDGES (2026-08-29). Neither of these is a dyn-init splat:
    // a scan of the ASSEMBLY of all 30,084 exported ARTIST functions finds ZERO store
    // instructions referencing either symbol, so no CRT thunk writes them and no thunk can
    // observe a half-built dependency. They are plain static .rdata, and the image byte IS
    // the shipped value -- which also means "recovering a truer value" would be the WRONG
    // move here. Values cross-confirmed against independent consumers that fold the same
    // symbol (flt_8200426C: 101 functions, e.g. BehaviourRig::Parameters::Construct;
    // flt_820BA590: DoesParamNeedToStopForStopline and UpdateSympatheticCrashing).

    // flt_8200426C -- `lfs f13` @0x82735A58 / @0x82735CE0, compared against Param::mfSpeed.

    // flt_820BA590 -- held in f31 across the whole body (@0x82735580), splatted into the
    // vector compare at 0x82736154. Metres from mCameraLastFrame.

}
}
namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of KF_CRASH_SLIDER_SPIKE_SCORE was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KF_CRASH_SLIDER_SPIKE_DECAY was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KF_CRASH_SLIDER_SPIKE_FACTOR was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KF_CRASH_SLIDER_SPIKE_GAP was dropped here -- this TU defines it once, above)
// (fold: an identical definition of KF_CRASH_SLIDER_SPIKE_GAP_VARIATION was dropped here -- this TU defines it once, above)

    // The ordinary (non-showtime) slider: it has to earn its score.

    // `lfs f13, flt_820BA5C8` @0x827481BC then fctiwz, clamped to [0, 100] by the
    // srawi/and/andi sign-mask pair at 0x827481CC..0x827481F8. GameModeParams carries the
    // large-vehicle share as a 0..1 probability; the module keeps it as a 0..100 integer.
    const s32 KI_LARGE_VEHICLE_PERCENT_MAX   = 100;
}
}
namespace BrnTraffic
{

namespace
{
    // The two scene-query ids this module registers for its own coarse queries. Both are
    // image .data constants read back from the retail build; the matching result consumers
    // (ProcessNearbyTrafficSceneQueryResults / StoreAISceneResultsForNextFrame) compare against
    // the same two words, the AI one as a base plus the active-race-car index.
    // DWARF BrnTrafficEntityModule.cpp:95 `const SceneQueryId K_TRAFFIC_VOLUME_QUERY_ID` (internal linkage); ARTIST
    // 0x82747950 / 0x82726E44 load it from .data 0x82F2FE7C (value 99).
    const CgsSceneManager::SceneQueryId K_TRAFFIC_VOLUME_QUERY_ID = 99u;
    // DWARF BrnTrafficEntityModule.cpp:129 / :130 `const SceneQueryId K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID` / `K_MAX_...` (internal
    // linkage). SceneQueryId is a class (CgsSceneQueryId.h:63..:65), so the MIN object is constant-initialised into .data
    // (0x82F2FE8C == 0x7ACE) and every use reads it back through operator uint32_t; the MAX object is built by a dynamic
    // initialiser, the CRT thunk 0x82C66740..0x82C66750 (`lwz 0x82F2FE8C ; addi +0x23 ; stw` into .bss 0x8300CB54) == MIN + 35.
    // The drain's range test is `cmplw id, MIN ; blt` then `cmplw id, MAX ; bgt` (0x827284A4..B4), both ends inclusive.
    // Only MIN + 0..7 are ever posted (AIPostSceneQueryRequests' eight cars).
    // (K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID / K_MAX_AI_TRAFFIC_VOLUME_QUERY_ID now sit at the top of this file, DWARF order.)

    // The sphere query around the frame camera: radius, and the entity-type mask it carries.
    const u32 KU_NEARBY_TRAFFIC_ENTITY_TYPES  = 12u;

    // The per-race-car AI query camera: a wide, shallow slab centred ahead of the car.
    // How far back along the car's At axis the query camera sits.
    const u32 KU_AI_QUERY_ENTITY_TYPES          = 8u;

    // The traffic-vehicle entity owner. FLAG: BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE has no
    // home in the tree yet; the literal matches the same spelling already used by
    // BrnCrashModeScoring.cpp. Fold both onto the enum when it lands.
    const u32 KU_OWNER_TRAFFIC_VEHICLE = 2u;
}
}
namespace BrnTraffic
{

namespace
{
// (fold: an identical definition of KU_NEARBY_TRAFFIC_SPHERE_QUERY_ID was dropped here -- this TU defines it once, above)

    // The player has to be moving for a pass to count as a near miss at all.
    // ...and has to pass this close. Traffic and race cars carry different bounds.

    // Showtime keeps at most this many traffic horns sounding at once, and only for cars
    // inside a flat disc about the player's ground position. The radius is carried squared.
    const u32 KI_MAX_HOOTING_VEHICLES           = 10;


// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

}
}

// ============================================================================
// TrafficEntityModule::GeneratePotentialLeapedAndStompedCarsOutput  @0x8271F298  (479 insns)
//
// CHAIN-STOMPEES part (a) (crash parity, lane FX-TRAFFIC2, 2026-09-24). Before this the body did
// not exist, so AddPotentialStompee (xrefs_to: this function only) never ran, the race-car
// module's Showtime leap/stomp target assist read an empty stompee list, the Showtime vehicle
// list stayed empty (no Showtime crash magnet ever reached the crash module), the player's
// ground position / mis-bounce timer never moved, and the GUI's potential scorees stayed empty.
//
// Sources, in ladder order: the ARTIST asm (0x8271F298..0x8271FA10, read instruction by
// instruction; the pseudocode's register allocation failed), DecFIGS 0x91D530 (the same body with
// the helpers it inlines named: FastBitArray<601>::IsBitSet, KF_SCORE_HEIGHT_TWEAK_BY_VEHICLE_CLASS,
// the IsPlayerCarActive accessors), and the DWARF variable hints
// (dwarfdump _compile/BrnTrafficUnity.cpp:7320) for every local's name and every inlined call:
// ClearStompees, GetPlayerRaceCarState, CgsNumeric::SolveQuadratic, Magnitude2D, Max<float>,
// GetPlayerPosition, GetFirstUnusedShowtimeVehicleInfo, GetLinearVelocity, AddPotentialStompee,
// GetVehicleType, AddPotentialScoree, and the debug block's DebugInterface/DrawSphere.
//
// Member map (every one already named in BrnTrafficEntityModule.h, read by name):
//   +0x717DD mbPlayingShowtimeMode     +0x713FC mfSimTimeStep      +0x72378 mfCrashSliderCrashScoreFactor
//   +0x72380 maShowtimeVehicleInfoList +0x72480 muShowtimeVehicleInfoCount
//   +0x72490 mShowtimePlayerLandingPos2D  +0x724A0 mShowtimePlayerGroundPos  +0x724BC mfShowtimeMisBounceTimer
//   +0x72874 mbDEBUGShowtimeStuff      +0x2A80 + 128*i maVehicles[i] (mxFlags at +5)
//   +0x1ECB0 + 64*i maVehicleTransforms[i].Pos()   +0x28460 mVehicleSoaData.mVehiclesRenderedLastFrame
//   RaceCarState +0x1E0/+0x1E8 mAboveGroundTestResult.mfVerticalDistance/.mbValid,
//   +0x220 mTransform.Pos(), +0x330 mLinearVelocity.
// ⚠️ +0x72378 is the crash slider's FACTOR, not its final value: UpdateCrashSlider @0x82715A18
// stores score/decay/factor/final at +0x72370/+0x72374/+0x72378/+0x7237C (0x82715AE0..AF0,
// 0x82715C24). The factor is 10.0 inside a crash spike and 1.5 after it, so the crash-magnet
// test below (factor > 1.5) reads "is a crash spike running".
// ============================================================================

namespace BrnTraffic
{
namespace   // the leap/stomp producer's file-scope constants (DWARF BrnTrafficEntityModule.cpp)
{
    // :135. The image carries only its square: the score test compares with flt_820BD6B0 ==
    // 2025.0 == 45.0 * 45.0 exactly (0x8271F648 `lfs f27` ; 0x8271F844 `fcmpu f29, f27 ; bge`).

    // :136. flt_820BA7E4 == 20.0: the half-width of the landing ring (0x8271F520 `lfs f13` ->
    // `fsubs f12, f0, f13` / `fadds f0, f0, f13`) and the first debug sphere's radius (0x8271F5CC).

    // :137 `const float32_t[4]`. The table at 0x820BA7E8..0x820BA7F4 (x360rd: 1.6, 3.2, 4.0, 4.5),
    // indexed by the vehicle's VehicleClass (0x8271F8B4 `addi r10, r30, 0x204` + class * 4).

    // :234. flt_820BA858 == 2500.0 (0x8271F990 `lfs f0, 0x274(r30)` ; `fcmpu f29, f0 ; bgt`); the
    // second debug sphere is drawn at its square root (0x8271F5E8 `lfd dbl_820BD6B8` == 2500.0 ;
    // `fsqrts`).

    // :235. flt_820BA8DC == 4.0 (0x8271F358 `lfs f13` ; 0x8271F364 `fcmpu f0, f13` ; `bge`).
}
}

// ============================================================================
// FX-TRAFFIC3 item 4 (crash parity wave 5, 2026-09-24) -- the Power Parking PRODUCER.
//
//   TrafficEntityModule::GenerateNearbyParkedTrafficOutput @0x8271FA18 (116 insns, DWARF h:1302)
//
// It had no body; PreSceneUpdate made the console's call at 0x8274AB14 through a named gate. Its
// consumer (RaceCarEntityModule::ProcessPowerParking @0x822CDF10) reads the five members back through
// TrafficToRaceCarInterface_PreScene::GetNearbyParkedTrafficData; BrnWorld::CheckVehicleForPowerPark
// @0x822B1FA0 (FX-RCEM4, fd8d4ce1) does the measuring. PS3 twin DecFIGS 0x918D18.
// ============================================================================
namespace BrnTraffic
{
namespace
{
    // StaticTrafficVehicle::muFlags bit 0 -- the record FillNewHull @0x82743600 spawns only while
    // mbAllowDivergentBehaviour (`(muFlags & 1) != 0` skip). The DWARF member is a plain uint8_t with
    // no enum, so the bit is named here, not invented as an enumerator. Tested at 0x8271FB18.
    const u8 KU8_STATIC_VEHICLE_FLAG_DIVERGENT_ONLY = 0x01u;

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witnesses (capped): the gate state once,
    // then each publish, and each change of the dry-run count (below).


    // [DIAG] NOT IN THE X360 BINARY -- BRN_PARKED_DRYRUN. The gate's only producer is
    // RaceCarEntityModule::ProcessPowerParking @0x822CDF10 (RaceCarToTrafficInterface bit 0,
    // E_FLAG_PLAYER_IS_POWER_PARKING), which has no PC body yet, so on PC the gate never opens. With
    // this set, a closed gate still runs the measuring loop on the frames the player car is active and
    // SKIPS THE PUBLISH, so a live run can show this body on real parked cars. Unset (the default),
    // a closed gate is the console's `beq out`.
}
}


#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"

#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

namespace BrnTraffic
{
namespace
{
    // NAMED LEG GATE, file-local by the sibling partfiles' convention. NOT IN THE X360 BINARY.
    inline void LogMissingLeg(bool& lrbAlreadyLogged, const char* lpcLegNameAndReason)
    {
        if (lrbAlreadyLogged)
        {
            return;
        }
        lrbAlreadyLogged = true;

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
        }
    }

    // MakeTrafficVolumeInstanceId (and KU8_TRAFFIC_ENTITY_OWNER) live in BrnTrafficConstants.h (DWARF
    // :163, body in the header at :165). This file mirrored them as an anonymous-namespace copy until
    // crash parity FX-NETCRASH (2026-09-24) folded both copies into that header, which
    // CrashModule::HandleNetworkCrashingTraffic also needs. The console builds the id inline both
    // times it needs one here (0x8272ED60/0x8272ED88: the owner word, then
    // VolumeInstanceId::SetEntityIDEntityIndex).
}
}


#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT


#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficDebugComponent.h"   // mpDebugComponent->Destruct()

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT + MessageAt

namespace BrnTraffic
{
    // ========================================================================
    // TrafficEntityModule::Release (vtable slot 2, 47 insns). Re-entered from
    // WorldModule::Release stage eWorldReleaseTrafficEntityModule until it returns true.
    //
    //   START    meReleaseStage = MANAGER (+0x2F4), fall into MANAGER
    //   MANAGER  if (!ModuleSingleBuffered::Release()) return false;
    //            mReceiverQueue.Clear() (+0x314);
    //            maTrafficPhysicsInfoListBits <- 0 (one 64-bit store at +0x713A0);
    //            meReleaseStage = DONE, fall into DONE
    //   DONE     mePrepareStage = E_PREPARESTAGE_START (+0x2F0); return true
    //   other    assert "0"; return false
    // ========================================================================
    #define CGS_ARTIST_TRAFFIC_ENTITY_FILE \
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"
}


#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMathsUtils.h"   // IsPointWithinSquishedCone

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

#include "rw/math/vpu/vector3_operation.h"   // Dot, Magnitude, operator-/*, operator!=

#include <cfloat>    // FLT_MAX
#include <cmath>     // std::sqrt, fabsf

namespace BrnTraffic
{
namespace
{
    // KillTrafficOnStartGridWholeSale's cylinder: the radius and height literals it loads, 200.0f
    // (0x43480000) and 10.0f (0x41200000). HandlePrepareForModeAction's inlined copy loads the same
    // two words.


}
}

#include <xtl.h>
// ============================================================================
// BrnTrafficEntityModule_ProcessDeformationData.cpp -- the physics -> traffic DEFORMATION
// readback (traffic-deformation wave, 2026-09-02).
//
//   TrafficEntityModule::ProcessDeformationData   @0x8271DEB0 (883)   COMPLETE
//   BrnTraffic::SetGlassFractureConstants         @0x82714848 (53)    COMPLETE
//
// Source of truth: the X360 ARTIST asm (every offset below is the console's), the PS3 DecFIGS
// twin @0x960C84 for the signature and the two constant NAMES (its plain-AltiVec body is the
// same code: `vmaddfp` with a zero addend where the X360 has `vmulfp128`), and the DWARF for
// every member name. The LegacySrc reference predates traffic deformation and has no such function.
//
// WHAT IT DOES. The deformation system publishes, per frame and per deformable model, a
// parallel set of tables in DeformationOutputInterfaceForEntityModules -- skin (verlet)
// offsets, wheel physical states, light-locator tables -- plus a detached-part event queue and
// a glass smash/crack event queue. The race car's ReadUpdatedActiveRaceCarDataFromPhysics
// consumes the RACECAR-owned entries (legs L2..L6); THIS is the traffic module's consumer of
// the TRAFFIC_VEHICLE-owned ones, and it writes everything into the promoted car's
// TrafficPhysicsInfo, which RenderTrafficCar reads. Without it a traffic car's physics body
// dents (its sensors move) but the skinned mesh never receives the offsets -- "traffic doesn't
// really deform".
//
// CONSOLE SHAPE (one function, five legs, in this order):
//   A. StartMonitor(miPerfMon_ProcessDeformation)                            0x8271DEF0
//   B. for i in [0, miNumSkinnedModels):                                     0x8271DFF0..0x8271E970
//        B1. skin entry i owned by a traffic vehicle and that vehicle IsPhysical():
//            copy 128 offsets into maSkinningOffsets_Scratch, lane-wise max;   0x8271E240..0x8271E280
//            if IsAlive(): fatal test against the type's bbox               0x8271E284..0x8271E340
//        B2. base id i owned by a traffic vehicle, IsPhysical(), parts index >= 0:
//            four wheel transforms + mabWheelExists; exists && !attached => fatal
//                                                                           0x8271E430..0x8271E5FC
//        B3. locator entry i owned by a traffic vehicle and IsPhysical():
//            miNumLightLocators, the light-locator positions and tag types   0x8271E8E8..0x8271E958
//   C. zero every record's detached-part count                              0x8271E974..0x8271E990
//   D. detached-part render events -> the owning record's compact queue     0x8271E99C..0x8271EB20
//   E. glass smash/crack events -> mafGlassPaneFractureAmounts + flags       0x8271EB24..0x8271EC54
//   F. StopMonitor                                                           0x8271EC60
//
// THE TWO CONSTANTS. unk_8300CF80 / unk_8300CB10 are .bss vectors written by two dyn-init
// thunks in the XEX2 basefile (the same recovery the render TU's four constants went
// through): @0x82C663E8 and @0x82C66410 each `lfs f0, 0x4014(0x82000000)` -> `vspltw` ->
// `stvx128` to their .bss slot, and 0x82004014 reads 0x3DCCCCCD == 0.1f. The PS3 names them
// BrnTraffic::KF_MAX_DEFORMATION_FOR_FATAL_WIDTH_PERC / _LENGTH_PERC. Both are 0.1 -- a
// traffic car whose largest skin offset reaches a tenth of its full width (x) or length (z)
// is fatally crashing.
// ============================================================================

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"

#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // DeformationOutputInterfaceForEntityModules, SkinData, VehicleLocatorOutput, the two queues
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h"        // VehicleLocatorData
#include "GameShared/GameClasses/Physics/Deformation/BrnWheelPhysicalStates.h"           // WheelPhysicalStates
#include "GameSource/World/BrnEntityTypes.h"                                             // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"                          // ShaderConstantTable
#include "GameShared/GameClasses/Core/CgsAssert.h"                                       // CGS_ASSERT
#include "rw/math/vpu/vector4_operation.h"                                               // rw::math::vpu::Max
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"


// The global runtime shader-constant register (X360 symbol mShaderConstantTable; bodied by the
// CgsShaderConstants TU). Same extern the traffic render TU carries.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

namespace BrnTraffic
{

// ----------------------------------------------------------------------------------------
// BrnTraffic::SetGlassFractureConstants  @0x82714848 (53 instructions)  -- COMPLETE
//
// The traffic module's copy of BrnWorld::SetGlassFractureConstants @0x822BD280: identical
// store-for-store (constant 30 = {(1-s)*inv, inv, 0, 0} with inv = s > 0 ? 1/s : 0; constant
// 31 = the UV-offset vector verbatim, held in v127; constant 32 = {uv.x, uv.x*eq, uv.y,
// uv.y*eq}). The fdivs/fmuls/fsubs are single precision; IDA renders the two f32 arguments
// as doubles.
// ----------------------------------------------------------------------------------------
void SetGlassFractureConstants( f32 lfFractureStrength,
                                f32 lfEqualisationFactor,
                                const Vector2& lvUVScale,
                                Vector4 lvUVOffsets )
{
    // 0x82714870 `fcmpu cr6, f1, 0.0 ; ble` -> the 0.0 arm, else `fdivs f13, 1.0, f1`.
    const f32 lfInverseStrength =
        ( lfFractureStrength > 0.0f ) ? ( 1.0f / lfFractureStrength ) : 0.0f;

    const Vector4 lv4Fracture( ( 1.0f - lfFractureStrength ) * lfInverseStrength,
                                  lfInverseStrength,
                                  0.0f,
                                  0.0f );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 30, lv4Fracture );

    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 31, lvUVOffsets );

    const Vector4 lv4UVScale( lvUVScale.mV.x,
                                 lvUVScale.mV.x * lfEqualisationFactor,
                                 lvUVScale.mV.y,
                                 lvUVScale.mV.y * lfEqualisationFactor );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 32, lv4UVScale );
}
}

// ============================================================================
// BrnTrafficEntityModule_ProcessTrafficTypeRequests.cpp
//
// TrafficEntityModule::ProcessTrafficTypeRequests @0x8272B880 -- the ANSWERING half of the
// traffic-type query, and the middle of the three hops that decide whether a takedown is a
// "takedown car" / "takedown van" / "takedown bus".
//
// THE CHAIN, END TO END:
//   * PRODUCER OF THE REQUEST. VehicleManager::SetRaceCarCrashing's owner==2 arm (the crashing
//     car was hit by a TRAFFIC vehicle) republishes that traffic car's GLOBAL entity index onto
//     VehicleManagerOutputInterface::mTrafficTypeRequestQueue @+0x750, via
//     AddRemappedEntityIdEvent (BrnVehicleManagerOutputInterface.cpp).
//   * CARRIER. WorldModule::BridgePhysicsModuleToTrafficModule_PostPhysics @0x827AB910 leg 2
//     copies the whole VehicleManagerOutputInterface -- mTrafficTypeRequestQueue included, its
//     operator= Clear()+Append()s it -- into the traffic module's InputBuffer_PostPhysics.
//   * THIS FUNCTION. TrafficEntityModule::PostPhysicsUpdate @0x8274EEA4..0x8274EEC4 fetches
//     `GetVehicleManagerOutputInterface() + 0x750` and the output buffer's
//     GetTrafficTypeResponseQueue() (the WRITE overload @0x82711EE0) and calls it.
//   * CONSUMERS. The response queue rides WorldBridgeEntityModulesToOutput leg 7 @0x827AF02C
//     into UpdateOutputBuffer::mTrafficTypeResponseQueue, then BridgeWorldToGameState into
//     GameStateModule's takedown cache, and lands as TakedownManager::DetectStandardTakedown's
//     `lpLastTrafficTypeResponseQueue`. There, GetTakedownTypeFromTrafficVehicleIndex
//     @0x82366288 matches the crasher's entity index against muVehicleIndex and maps meType ->
//     E_TAKEDOWN_TYPE_INTO_CAR / _INTO_VAN / _INTO_BUS. With this queue empty it falls to
//     E_VEHICLECLASS_CAR *and* fires "Missing traffic vehicle check!" (BrnTakedownManager.cpp:842).
//
// ⚠️ THIS FUNCTION IS AN ARTIST EXPORT HOLE -- no 0x8272B880.json, no ledger row, no
// pseudocode. The body below is transcribed from the 96 instructions read out of the image with
// `python tools/re/ppcdis.py 0x8272B880`, cross-checked against the PS3 twin
// (.ida-exports/Burnout_External_PS3.ELF/0x4C4C1C.json), whose mangled name
// `_ZN10BrnTraffic19TrafficEntityModule26ProcessTrafficTypeRequestsEPKN9CgsModule10EventQueueItLi32EEEPNS2_INS_12BrnTrafficIO19TrafficTypeResponseELi32EEE`
// gives the exact signature, and against the DWARF declaration
// (BrnTrafficEntityModule.h:1809 / BrnTrafficEntityModule.cpp:15533).
//
// THE X360 BODY, instruction for instruction:
//   8272B8A0  lwz   r11, 8(r26)          -- lpRequestQueue->GetLength(), re-read each iteration
//   8272B8A8  ble   cr6, <return>           (0x8272B9F0 reloads it and 0x8272B9FC re-compares)
//   8272B8EC  bl    EventQueue<u16,32>::GetEvent(r26, i)
//   8272B8F0  lhz   r11, 0(r3)           -- the requested vehicle index
//   8272B8F8  cmplwi r31, 0x258 / assert -- 600 == KU_MAX_TOTAL_TRAFFIC, BrnTrafficEntityModule.h:2459
//   8272B8FC  sth   r11, 0x50(r1)        -- response.muVehicleIndex, stored UNCONDITIONALLY,
//                                           before the alive test, at record offset +0
//   8272B91C  addi  r11, r31, 0x55 / slwi 7 / add r25
//                                        -- &maVehicles[index] (base element 85, stride 128)
//   8272B928  lbz   5(r30) & 1 / beq     -- Vehicle::IsAlive()  (E_FLAG_ALIVE)
//   8272B93C  lbz   0(r30)               -- Vehicle::GetVehicleType()
//   8272B948  lhz   0x16(r3) / assert    -- < mpData->muNumVehicleTypes, baked .cpp line 15763
//   8272B970  lbz   5(r30) & 1 / assert  -- "IsAlive()", BrnTrafficVehicle.h:786
//   8272B9B0  lwz   0x2C(r11)            -- mpData->mpaVehicleTypes
//   8272B9B4  add   r31, r11, type*8     -- &mpaVehicleTypes[type]  (stride 8)
//   8272B9B8  lbz   3(r31) / stw 0x54(r1)-- muVehicleClass -> response.meType (record +4)
//   8272B9C4  lbz   5(r31)               -- muAssetId
//   8272B9CC  lwz   0x34(r3) / ldx       -- mpData->mpaVehicleAssets[assetId].GetVehicleId()
//   8272B9D4  std   0x58(r1)             -- -> response.mTypeId (record +8)
//   8272B9DC  stw/std r17(==0)           -- the NOT-alive arm: class 0 and id 0
//   8272B9EC  bl    EventQueue<TrafficTypeResponse,32>::AddEvent(r18, &response)
//
// Every console offset above is provenance for WHICH member; nothing below is offset arithmetic.
// mpaVehicleTypes +3 / +5 are muVehicleClass / muAssetId (SharedClasses/Traffic/
// BrnTrafficVehicleType.h:92/:94), exactly as the two sibling lookups in
// _wG_NearbyTrafficResults.cpp and _wQ7_02.cpp already spell them.
//
// The "IsAlive()" tripwire is reproduced at the USE SITE rather than inside
// Vehicle::GetVehicleType(), which is this tree's standing convention for this accessor
// (BrnTrafficVehicle.h:370 -- "no IsAlive guard inside the getter, since the caller asserts
// IsAlive() at each use site"; same disposition as _SympatheticCrash.cpp:214).
//
// ⛔ THE NOT-ALIVE ARM IS NOT AN ERROR PATH AND MUST NOT BE SKIPPED. The console appends a
// response for EVERY request, alive or not -- a dead slot answers class 0
// (E_VEHICLECLASS_CAR) and a zero CgsID. Dropping it would desynchronise nothing by itself,
// but it WOULD make the miss silent on the consumer side, which is exactly the failure this
// wave is here to remove.
// ============================================================================

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficTypeInterface.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"  // TrafficTypeRequestQueue
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"                      // TrafficData
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"                           // VehicleTypeData, VehicleClass
#include "GameShared/GameClasses/Module/CgsEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cstdlib>                                                                 // std::getenv
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"

// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/TrafficEntityModule/
//   BrnTrafficEntityModule_Render.cpp
//
// The TRAFFIC render leg, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BrnTraffic::TrafficEntityModule::PreDispatchUpdate     @ 0x8274D900   (EXPORT HOLE)
//   BrnTraffic::TrafficEntityModule::GenerateDispatchLists @ 0x8273B280
//   BrnTraffic::TrafficEntityModule::RenderTrafficCar      @ 0x82728B08   (3,252 ln)
//   BrnTraffic::TrafficEntityModule::RenderTrafficLightCoronas @ 0x8271EC80 (EXPORT HOLE; L3 2026-09-27)
//
// All three parameter lists are the DecFIGS DWARF's
// (dwarfdump/_compile/BrnTrafficUnity.cpp :19315 / :23926 / :23103), each cross-checked
// against the X360 call site and the callee prologue.
//
// The render model follows the ship, not the LegacySrc reference. The reference
// (BrnTrafficEntityModule.cpp:8497) is the structural key, mapping one-for-one onto ship
// pseudocode :633-656, but its IO contract is stale twice over: it computes visibility and LOD
// inline over a stack RenderSortInfo[600] where the ship splits that into PreDispatchUpdate ->
// Array<VehicleRenderInfo,64> -> WorldModule::CalculateVehicleLODs -> GenerateDispatchLists,
// and it submits through CgsGraphics::Model::Render where the ship uses
// DrawRenderable::AddToBin + DispatchList::Submit into the three dispatch lists (12 object /
// 19 opaque mesh / 20 transparent mesh). So this file mirrors BrnRaceCarEntityModule_Render.cpp:
// same packet shape, technique-bit scheme, instanced wheel draw and shadow-pass split.
//
// NAMED GATES, each with its blocker:
//   G2 a physical traffic car RENDERS: its wheels come from
//      TrafficPhysicsInfo::maWheelTransforms; its main-view blobby-shadow producer uses the
//      road-test normal/height and VehicleTypeRuntime bounds when PhysicsInfo is present;
//   G3 the glass-fracture reset + the damaged-vehicle budget leg;
//   G4 the detached-body-part override table;
//   G6 BrnBlobbyShadowBuffer::AddShadow -- main-view producer recovered from the ARTIST
//      VehicleTypeRuntime bounds, vehicle transform and optional physics road-test normal;
//   G7 RenderTrafficLightCoronas' replay-playback source (the serialiser at module +0x724C0).
// PreDispatchUpdate is otherwise real, including the FastBitArray duplicate suppression and the
// species-dispatched liveness predicate; GenerateDispatchLists submits vehicle coronas;
// RenderTrafficCar's entry gates, asset/spec resolution, paint colour, body transform, shader
// constants 20/21/22/23/24/26, body-part loop and wheel loop are real.
//
// THE FOUR "UNRECOVERED" .rodata CONSTANTS ARE NOW RECOVERED (2026-08-23, wheel-blur bug wave).
// unk_8300D000 (the constant-24 scale), unk_8300C9A0 / unk_8300C8F0 (the wheel-blur speed scale
// pair) and unk_8300CC60 (the blur technique threshold) do read zero in the shipped image, and
// this file was right that they are seeded by unnamed MSVC dyn-init thunks in 0x82C6xxxx that no
// per-function export carries. They were read out of the DECRYPTED XEX2 BASEFILE instead -- no
// .i64 walk needed: decrypt (devkit key) + de-"basic"-compress the basefile at load address
// 0x82000000, scan .text for the instruction that materialises each address, and follow the
// thunk's `lfs` to its .rodata literal. Per-constant evidence sits at each definition below.
// ============================================================================

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#define CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"

#include "GameShared/GameClasses/Graphics/CgsModel.h"                       // Model / Renderable / State
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"             // ShaderConstantTable
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"         // DispatchFrame / DispatchBin / DispatchList
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h" // DrawRenderable::AddToBin
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // CgsDev::Log::gpDebugPrint
#include "GameSource/World/ShadowMap/BrnShadowMap.h"                        // BrnWorld::ShadowMap
#include "SharedClasses/World/BrnVehicleGraphicsSpec.h"                     // BrnVehicle::GraphicsSpec
#include "SharedClasses/World/BrnWheelGraphicsSpec.h"                       // BrnWheel::GraphicsSpec
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"               // TrafficData
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"                    // VehicleTypeData::muAssetId
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                // CgsSceneManager::EntityId
#include "rw/math/vpu/matrix44affine_operation.h"                           // Mult / MakeRotationX/Y/Z
#include "rw/math/vpu/vector3_operation.h"                                  // GetVector3_YAxis
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                     // CgsGraphics::Camera (RenderTrafficLightCoronas)
#include "SharedClasses/Traffic/BrnTrafficPvs.h"                           // Pvs::GetHullIndexForPoint / ForIndices (the same)

#include <algorithm>
#include <float.h>
#include <cmath>    // powf / sqrtf
#include <cstdlib>  // getenv / atoi ([tdef-upload] witness, opt-in)
#include <cstdio>
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule_Constants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo_Inline.h"
// The global runtime shader-constant register (X360 symbol mShaderConstantTable; bodied by
// the CgsShaderConstants TU). Same extern the sibling render TUs carry.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

// [DIAG] the renderer's present counter -- BRN_FRAME_DUMP names its BMPs bb_<guPresentCount>.bmp,
// so a [tdef-upload] line stamped with it names the very frame file its upload is drawn in.
// NOT X360. Same extern BrnUpdateVehiclesJob.cpp carries.
namespace renderengine { extern u32 guPresentCount; }

// dword_82CDB4A0 -- "Graphics/Vehicles.../Wheels to Render", shipped value 4. It is
// DELIBERATELY NON-STATIC in BrnRaceCarEntityModule_Render.cpp because THIS function shares
// it (the console re-reads it at pseudocode :2218 and :2798), so it is declared, not
// re-minted, here.
extern s32 giWheelsToRender;

namespace BrnTraffic
{

// ============================================================================
// FILE-SCOPE CONSTANTS
// ============================================================================

// The console's wheel matrix / pointer stack arrays are four entries long, which is also
// the debug variable's upper bound (identical to the race car's KU_WHEELS_TO_RENDER_MAX).
static const s32 KI_TRAFFIC_WHEELS_TO_RENDER_MAX = 4;

// The verlet-offset array length shader constant 22 declares (128 registers). Same block the
// race car publishes; see the deliberate-deviation note at the publish site.
static const u32 KU_VERLET_OFFSET_COUNT = 128u;

// g_NullVerletOffsets -- the reference names this global verbatim
// (`SetShaderConstantArrayData( E_VERLET_OFFSETS, g_NullVerletOffsets )`). In the
// LegacySrc reference traffic never deformed and this all-zero block was the only one it published;
// the SHIP publishes the live TrafficPhysicsInfo::maSkinningOffsets_Scratch block for a
// deforming car (see the deforming arm in RenderTrafficCar) and this zero block is the PC
// backend's stand-in for "not published" on every other car (deviation noted at the site).
// Zero-initialised here, which is the value, not a stand-in.
static const Vector4 gaNullVerletOffsets[ KU_VERLET_OFFSET_COUNT ] = {};

// ---- the four unrecovered dyn-init constants (see the file banner) ----------------------
// ---- RECOVERED 2026-08-23 (wheel-blur bug wave) -----------------------------------------
// All four do read zero in the shipped image and ARE written by unnamed dyn-init thunks in
// 0x82C6xxxx that no per-function export carries -- so the old "unrecoverable without an .i64
// xref walk" note was half right. The missing half: the thunks are plainly visible in the
// DECRYPTED XEX2 BASEFILE. Decrypt (devkit key) + de-"basic"-compress the basefile at load
// address 0x82000000, scan .text for the instruction that materialises each .bss address, and
// follow the thunk's `lfs` to its .rodata literal. Each definition below carries its thunk.

// unk_8300D000 -- `lvx128 v0, r0, unk_8300D000 ; vmulfp128 v1, v118, v0` @ pseudocode :1291,
// i.e. constant 24 == lRearLights * splat(this).
// RECOVERED = 8.0f. Dyn-init thunk @0x82C66758:
//     lis r11,0x820C / lfs f0, flt_820BA8E0 (0x41000000 == 8.0f) / lis r11,0x8301 /
//     stfs f0,-0x10(r1) / lvlx v0,r0,r10 / addi r11,r11,0xD000 (-> 0x8300D000) /
//     vspltw v0,v0,0 / stvx128 v0,r0,r11 / blr
// The race car's positional twin (unk_82FAD990 -> flt_82004C88) also measures 8.0f; that
// agreement is now a CROSS-CHECK, not the evidence -- this global was read on its own.
// SubmitCoronasForVehicle supplies the rear-light vector before the draw pass.

// unk_8300C9A0 and 0x8300C8F0 (BrnWorld::KVF_BLURRED_WHEEL_VELOCITY_RECIP) -- the wheel-spin blur pair:
//   `vmulfp128 v124, v117, unk_8300C9A0` (v117 == Vehicle::GetSpeed())   @0x8272A9CC
//   `vmulfp128 v0,   v124, unk_8300C8F0` -> vminfp against 1.0f -> constant 25 lane X.
// RECOVERED:
//   unk_8300C9A0 = 3.3333333f  -- dyn-init @0x82C66C78 from flt_8205873C (0x40555555).
//        That is 1 / 0.3, i.e. metres-per-second -> radians-per-second for a 0.3 m traffic
//        wheel, which is what makes v124 an ANGULAR VELOCITY and lets it be compared against
//        the same 30 rad/s threshold the race car uses.
//   unk_8300C8F0 = 1.0f / 30.0f == 0.033333335f -- dyn-init @0x82C65C48, which READS
//        unk_8300CC60 back, divides flt_82001C98 (1.0f) by it and splats the quotient. It is
//        literally the reciprocal of the threshold below, so the product
//        (speed * 3.3333) * (1/30) is `angularVelocity / 30` -- the race car's divide,
//        strength-reduced to a multiply.

// 0x8300CC60 (BrnWorld::KVF_BLURRED_WHEEL_VELOCITY) -- `vcmpgtfp128. v0, unk_8300CC60, v124` @0x8272AA10: a wheel turning slower
// than this selects the non-blurred technique (the exact shape of the race car's
// test on its own copy).
// RECOVERED = 30.0f. Dyn-init thunk @0x82C65C20 from flt_820BA5E8 (0x41F00000 == 30.0f) --
// the SAME number, reached the same way, as the race car's unk_82FAD6F0 (flt_8201499C).
// WITH IT AT 0.0f THE TEST WAS `0 > 0`, FALSE, so lu8WheelTechnique never left 0 (the BLURRED
// variant) and every traffic wheel rendered blurred, parked cars included -- the traffic half
// of the reported "wheels in the junkyard are blurred" bug.

// ARTIST 0x82728D88 reads 0x820BA5E8 for replay speed. The two speed
// limits in the road-noise ramp are 30 and 100 mph multiplied by 0x82F31928.

// The wheel matrix products accumulate each XYZ coefficient over the right
// operand's rows. Translation starts with the right operand's translation.
static __vector4 MultiplyWheelBasisRow(__vector4 lvRow, const Matrix44Affine& lrRight)
{
    __vector4 lvResult = __vmulfp(__vspltw(lvRow, 0), lrRight.xAxis.mV);
    lvResult = __vmaddfp(__vspltw(lvRow, 1), lrRight.yAxis.mV, lvResult);
    return __vmaddfp(__vspltw(lvRow, 2), lrRight.zAxis.mV, lvResult);
}

static Matrix44Affine MultiplyWheelTransform(const Matrix44Affine& lrLeft,
                                             const Matrix44Affine& lrRight)
{
    Matrix44Affine lResult;
    lResult.xAxis.mV = MultiplyWheelBasisRow(lrLeft.xAxis.mV, lrRight);
    lResult.yAxis.mV = MultiplyWheelBasisRow(lrLeft.yAxis.mV, lrRight);
    lResult.zAxis.mV = MultiplyWheelBasisRow(lrLeft.zAxis.mV, lrRight);
    const __vector4 lvRow = lrLeft.wAxis.mV;
    __vector4 lvTranslation = __vmaddfp(__vspltw(lvRow, 0), lrRight.xAxis.mV, lrRight.wAxis.mV);
    lvTranslation = __vmaddfp(__vspltw(lvRow, 1), lrRight.yAxis.mV, lvTranslation);
    lResult.wAxis.mV = __vmaddfp(__vspltw(lvRow, 2), lrRight.zAxis.mV, lvTranslation);
    return lResult;
}

static Matrix44Affine ScaleWheelTransform(const Vector3& lrScale, const Matrix44Affine& lrTransform)
{
    Matrix44Affine lScale;
    const __vector4 lvZero = __vspltisw(0);
    lScale.xAxis.mV = __vrlimi(lvZero, lrScale.mV, 8, 0);
    lScale.yAxis.mV = __vrlimi(lvZero, lrScale.mV, 4, 0);
    lScale.zAxis.mV = __vrlimi(lvZero, lrScale.mV, 2, 0);
    lScale.wAxis.mV = lvZero;
    return MultiplyWheelTransform(lScale, lrTransform);
}

// DWARF BrnTrafficEntityModule.cpp:13722 `bool BrnTraffic::_CompareRenderInfos(const VehicleRenderInfo&,
// const VehicleRenderInfo&)` (file-local: the dump does not mark it extern; PS3 0x914494 names the
// parameters). std::sort takes it as a plain function pointer: ARTIST's instances are
// std::_Sort / _Median / _Med3 / ... <VehicleRenderInfo*, bool (__cdecl*)(const VehicleRenderInfo&,
// const VehicleRenderInfo&)> (e.g. 0x8274C3E8, 0x8272CC60), and PreDispatchUpdate passes the
// function's address in r6 (0x82708BF0, an unexported 32-byte leaf: lfs 4(r3) / lfs 4(r4) / fcmpu / blt).
static bool _CompareRenderInfos(const VehicleRenderInfo& lRenderInfo0, const VehicleRenderInfo& lRenderInfo1)
{
    return lRenderInfo0.mfDistanceSq < lRenderInfo1.mfDistanceSq;
}
}

namespace BrnTraffic
{
// ============================================================================
// RenderTrafficCar  @ 0x82728B08
//
// Submit ONE traffic car's body-part and wheel draws into the frame's vehicle lists.
//
// ---- THE PROLOGUE, READ OFF THE ASM (@0x82728B24..0x82728B98), NOT THE PSEUDOCODE ----
//   r3 this / r4 DispatchFrame (spilled arg_1C) / r5 luEntityIdx / r6 BlobbyShadowBuffer /
//   r7 liModelOnlyDisplayList (arg_6C) / r8 liOpaqueList (arg_74) / r9 liTransparentList
//   (arg_7C) / r10 ShadowMap; v1 -> v120 = lCameraPosition, v2 spilled to r1+0x980 =
//   lFogScattering, v3 -> v119 = lFogColourPlusWhiteLevel, v4 = lFrontLights,
//   v5 -> v118 = lRearLights; stack var_914 = lLOD, var_8EC = the shared budget pointer.
//   The DWARF (:23103) names every one of those and agrees exactly.
//
// ---- THE TWO ENTRY GATES ------------------------------------------------------------
//   `lbzx r9, r25, 0x725E8` @0x82728B80 -> module +468456 == mbTrafficIsHidden (DWARF :789).
//        Non-zero BAILS THE WHOLE FUNCTION (bne -> the epilogue).
//   `lbzx r11, r25, 0x72520` @0x82728BEC -> module +468256 selects the REPLAY-SERIALISER pose
//        source (BrnReplays::TrafficEntitySerialiser lives at +468160; the arm calls
//        GetVehicleData / GetPhysicsInfo / GetVehicleTransform on it).
//
// ---- THE LIVE ARM (@0x82728BF8 onward) ----------------------------------------------
//   GetVehicle(idx) -> flags byte at +5: bit0 (ALIVE) and bit1 must BOTH be set, else bail;
//   bit3 (PHYSICAL) -> GetTrafficPhysicsInfoForVehicl (asserting non-null, :15106) and the
//   "not physical" latch cleared. Then GetVehicleType, GetVehicleTransform,
//   GetPitch_Roll_Steering_WheelRot and GetSpeed in the original.
// ============================================================================
void
TrafficEntityModule::RenderTrafficCar( CgsGraphics::DispatchFrame* lpDispatchFrame,
                                       u32 luEntityIdx,
                                       Vector3 lCameraPosition,
                                       Vector4 lFogScattering,
                                       Vector4 lFogColourPlusWhiteLevel,
                                       BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowRenderer,
                                       s32 liModelOnlyDisplayList,
                                       s32 liOpaqueList,
                                       s32 liTransparentList,
                                       BrnWorld::ShadowMap* lpShadowMap,
                                       CgsGraphics::Model::State lLOD,
                                       Vector4 lFrontLights,
                                       Vector4 lRearLights,
                                       s32* lpiUpdatedNumDamagedVehiclesRendered )
{
    CGS_ASSERT( lpDispatchFrame != 0, "lpDispatchFrame" );
    CGS_ASSERT( lpShadowMap != 0, "lpShadowMap" );
    CGS_ASSERT( lpiUpdatedNumDamagedVehiclesRendered != 0,
                "lpiUpdatedNumDamagedVehiclesRendered" );

    // ---- entry gate 1: the whole function ---------------------------------
    if ( mbTrafficIsHidden )
    {
        return;
    }

    const Vehicle* lpVehicle = 0;
    const TrafficPhysicsInfo* lpPhysicsInfo = 0;
    bool lbNotPhysical;
    u32 luVehicleType;
    Matrix44Affine lBodyTransform;
    Vector4 lPitchRollSteerWheel;
    VecFloat lvfVehicleSpeed;

    // ARTIST 0x82728CFC..0x82728DE4. The signed slot and the physical
    // state bit are independent: the slot can be absent on a physical car.
    if (mbReplayPlayback)
    {
        const BrnReplays::TrafficVehicleDataRecord* lpVehicleData =
            mTrafficEntitySerialiser.GetVehicleData(luEntityIdx);
        const s8 liPhysicsIndex = lpVehicleData->miPhysicsIndex;
        if (liPhysicsIndex >= 0)
        {
            lpPhysicsInfo = mTrafficEntitySerialiser.GetPhysicsInfo(liPhysicsIndex);
            if (!lpPhysicsInfo)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("lpPhysicsInfo",
                    CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/"
                    "TrafficEntityModule/BrnTrafficEntityModule.cpp", 15125));
                CgsDev::Assert::EndAssert();
            }
        }
        luVehicleType = lpVehicleData->muVehicleType;
        const Matrix44Affine& lrRecordedTransform =
            mTrafficEntitySerialiser.GetVehicleTransform(luEntityIdx)->mTransform;
        lBodyTransform.xAxis.mV = lrRecordedTransform.xAxis.mV;
        lBodyTransform.yAxis.mV = lrRecordedTransform.yAxis.mV;
        lBodyTransform.zAxis.mV = lrRecordedTransform.zAxis.mV;
        lBodyTransform.wAxis.mV = lrRecordedTransform.wAxis.mV;
        lPitchRollSteerWheel.mV = __vspltisw(0);
        lvfVehicleSpeed = VecFloat(30.0f /* 0x820BA5E8 */);
        lbNotPhysical = (lpVehicleData->muFlags & BrnReplays::TrafficVehicleDataRecord::E_FLAG_NOT_PHYSICAL) != 0;
    }
    else
    {
        lpVehicle = GetVehicle(luEntityIdx);
        if (!lpVehicle || !lpVehicle->IsAlive() || (lpVehicle->GetFlags() & 0x02u) == 0u)
        {
            return;
        }

        lbNotPhysical = !lpVehicle->IsPhysical();
        if (!lbNotPhysical)
        {
            lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luEntityIdx);
            CGS_ASSERT_AT(lpPhysicsInfo != 0, "lpPhysicsInfo", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15106); // ARTIST .cpp:15106
        }
        luVehicleType = lpVehicle->GetVehicleType();
    }

    // ---- the asset id, the streamer gates, the two specs -------------------
    // Maps one-for-one onto ship pseudocode :633-656.
    CGS_ASSERT( mpData.HasMemoryResource(), "mpData" );
    const TrafficData* lpData = mpData.operator->();
    CGS_ASSERT( luVehicleType < lpData->muNumVehicleTypes,
                "lpVehicle->muVehicleType < mpData->muNumVehicleTypes" );

    const u32 luAssetId = static_cast< u32 >( lpData->mpaVehicleTypes[ luVehicleType ].muAssetId );

    // Unconditional, and BEFORE the loaded test: this is what feeds the streamer's 64-bit
    // per-asset rendering history, i.e. what makes an asset the module has been trying to draw
    // become a streaming priority. Skipping it would starve the very asset that is missing.
    mStreamer.NotifyAssetRenderedThisFrame( luAssetId );

    if ( !mStreamer.IsTrafficAssetLoaded( luAssetId ) || mbDEBUGDontRenderMeshes )
    {
        return;
    }

    const BrnVehicle::GraphicsSpec* lpGraphicsSpec      = mStreamer.GetGraphicsSpec( luAssetId );
    const BrnWheel::GraphicsSpec*   lpWheelGraphicsSpec = mStreamer.GetWheelGraphicsSpec( luAssetId );
    if ( lpGraphicsSpec == 0 || lpWheelGraphicsSpec == 0 )
    {
        return;
    }

    // ARTIST 0x82728EA8..0x82728EC0 binds a local alias from the resource handle.
    const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> lpPhysicsSpec(
        static_cast<const CgsResource::BaseResourcePtr&>(maTrafficVehiclePhysicsSpecs[luVehicleType]));

    const CgsGraphics::Model* lpWheelModel = lpWheelGraphicsSpec->GetWheelModel();
    CGS_ASSERT_AT( lpWheelModel != 0, "lpWheelModel" , CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15163);

    // ARTIST 0x82728EF8 retains this runtime record from the paint path through AddShadow. The
    // recovered producer reads its bbox offset, half-size and axle offsets before fog and draw.
    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime( luVehicleType );

    if (lpVehicle)
    {
        lBodyTransform = maVehicleTransforms[luEntityIdx];
        lPitchRollSteerWheel = lpVehicle->GetPitch_Roll_Steering_WheelRot();
        lvfVehicleSpeed = lpVehicle->GetSpeed();
    }
    const f32 lfPitch    = lPitchRollSteerWheel.mV.x;
    const f32 lfRoll     = lPitchRollSteerWheel.mV.y;
    const f32 lfSteering = lPitchRollSteerWheel.mV.z;
    const f32 lfWheelRot = lPitchRollSteerWheel.mV.w;

    const Matrix44Affine lBodyRollTransform =
        rw::math::vpu::Mult(
            rw::math::vpu::Mult( rw::math::vpu::MakeRotationX( lfPitch ),
                                 rw::math::vpu::MakeRotationZ( lfRoll ) ),
            lBodyTransform );

    // ---- the shadow-pass selector (identical to the race car's) ------------
    const bool lbShadowPass = lpShadowMap->IsRenderingShadowMap()
                           && lpShadowMap->IsUsingZOnlyRenderingPath();

    // ARTIST 827293B8..82729554: submit the main-view ground shadow.
    if (!lpShadowMap->IsRenderingShadowMap())
    {
        const Vector3 lOffset = lpVehicleTypeRuntime->GetBBoxOffset();
        const Vector3 lHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();
        const Vector4 lAxles = lpVehicleTypeRuntime->GetCabPivot_TrailerPivot_BackAxle_FwdAxle();
        const __vector4 lOffsetZ = __vspltw(lOffset.mV, 2);
        const __vector4 lHalfZ = __vspltw(lHalfSize.mV, 2);
        __vector4 lPacked = __vrlimi(lAxles.mV, __vaddfp(lOffsetZ, lHalfZ), 8, 0);
        lPacked = __vrlimi(lPacked, __vsubfp(lOffsetZ, lHalfZ), 4, 0);
        CGS_ASSERT_AT(lOffset.mV.x < 0.1f, "Vehicle has asymmetric bounding box round Z", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15187);
        const Vector4 lExtents(lPacked);
        const rw::math::vpu::VecFloat lWidth(__vspltw(lHalfSize.mV, 0));
        if (lbNotPhysical)
        {
            const rw::math::vpu::VecFloat lHeight(__vspltisw(0));
            lpBlobbyShadowRenderer->AddShadow(lBodyTransform, lExtents, lWidth, lHeight);
        }
        else if (lpPhysicsInfo != 0)
        {
            const __vector4 lNormal = lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV;
            const __vector4 lForward = lBodyTransform.zAxis.mV;
            const __vector4 lNormalYZX = __vpermwi(lNormal, 0x63);
            const __vector4 lForwardYZX = __vpermwi(lForward, 0x63);
            __vector4 lRight = __vmulfp(lForward, lNormalYZX);
            lRight = __vnmsubfp(lForwardYZX, lNormal, lRight);
            lRight = __vpermwi(lRight, 0x63);
            __vector4 lNewForward = __vmulfp(lNormal, __vpermwi(lRight, 0x63));
            lNewForward = __vnmsubfp(lNormalYZX, lRight, lNewForward);
            lNewForward = __vpermwi(lNewForward, 0x63);
            const __vector4 lHeightVector = __vspltw(lNormal, 3);
            const __vector4 lUp = __vrlimi(__vspltisw(0), __vcfsx(__vspltisw(1), 0), 4, 0);
            Matrix44Affine lShadowTransform;
            lShadowTransform.xAxis.mV = lRight;
            lShadowTransform.yAxis.mV = lNormal;
            lShadowTransform.zAxis.mV = lNewForward;
            lShadowTransform.wAxis.mV = __vsubfp(lBodyTransform.wAxis.mV, __vmulfp(lUp, lHeightVector));
            lpBlobbyShadowRenderer->AddShadow(lShadowTransform, lExtents, lWidth,
                                               rw::math::vpu::VecFloat(lHeightVector));
        }
    }

    // ---- the deforming-vehicle arm: glass-fracture reset, the LIVE verlet block, the
    //      damaged-vehicle budget and the technique index (0x82729794..0x8272984C) ------------
    // G3 CLOSED 2026-09-02 (traffic-deformation wave). The console:
    //     if ( physicsInfo && physicsInfo->mbIsDeforming            // `lbz 0xFE5(info)`
    //          && *lpiUpdatedNumDamagedVehiclesRendered < 5 )
    //     {
    //         ++*lpiUpdatedNumDamagedVehiclesRendered;
    //         BrnTraffic::SetGlassFractureConstants( 0.0f, 1.0f, {0,0}, {0,0,0,0} ); // f31, f30, v127
    //         SetShaderConstantArrayData( 22, &physicsInfo->maSkinningOffsets_Scratch[0] ); // info+0x530
    //         SetShaderConstantData( 23, {0,0,0,0} );
    //         technique = shadow ? 3 : 0;
    //     }
    //     else
    //     {
    //         BrnTraffic::SetGlassFractureConstants( 0.0f, 1.0f, {0,0}, {0,0,0,0} );
    //         technique = shadow ? 2 : 1;
    //     }
    // The callee is the traffic module's OWN SetGlassFractureConstants @0x82714848 (not the
    // BrnWorld twin the old note named), bodied in
    // BrnTrafficEntityModule_ProcessDeformationData.cpp; mbIsDeforming is OR-accumulated by
    // HandleExternalResponses and the skinning offsets are copied by ProcessDeformationData
    // (both live), so the arm's three inputs all exist on this build now.
    //
    // The technique index is two bits, exactly the race car's scheme: bit 0 == "not
    // deforming", bit 1 == "shadow pass".
    Vector2 lv2NoFractureUVScale;
    lv2NoFractureUVScale.mV = __vspltisw(0);
    const Vector4 lv4NoFractureUVOffsets(__vspltisw(0));
    const bool lbDeforming = (lpPhysicsInfo != 0)
        && lpPhysicsInfo->mbIsDeforming
        && (*lpiUpdatedNumDamagedVehiclesRendered < 5);
    u8 lu8Technique;
    if ( lbDeforming )
    {
        ++*lpiUpdatedNumDamagedVehiclesRendered;
        SetGlassFractureConstants( 0.0f, 1.0f, lv2NoFractureUVScale, lv4NoFractureUVOffsets );

        CgsGraphics::mShaderConstantTable.SetShaderConstantArrayData(
            22, lpPhysicsInfo->maSkinningOffsets_Scratch);
        const Vector4 lv4DamageConstants(__vspltisw(0));
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(23, lv4DamageConstants);
        lu8Technique = lbShadowPass ? 3u : 0u;
    }
    else
    {
        SetGlassFractureConstants( 0.0f, 1.0f, lv2NoFractureUVScale, lv4NoFractureUVOffsets );
        lu8Technique = lbShadowPass ? 2u : 1u;
    }

    // ---- shader constants 20 / 21: the paint ------------------------------
    // Both slots take the same vector on traffic (`vmr128 v1, v121` twice, pseudocode
    // :1284-:1288), unlike the race car, which publishes a separate pearlescent tint. The vector
    // is VehicleTypeRuntime::PickPaintColourForVehicle(luEntityIdx, numColours,
    // mpData->mpaPaintColours), seeded by the vehicle index so a parked car keeps its colour.
    const Vector4 lv4PaintColour = lpVehicleTypeRuntime->PickPaintColourForVehicle(
        luEntityIdx, lpData->GetNumPaintColours(), lpData->mpaPaintColours);
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 20, lv4PaintColour );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 21, lv4PaintColour );

    // ---- shader constant 24: the self-illumination mask -------------------
    // `lvx128 v0, r0, unk_8300D000 ; vmulfp128 v1, v118, v0 ; SetShaderConstantData(24)`
    // (pseudocode :1289-:1294) with v118 == lRearLights, the 5th vector argument. Traffic derives
    // its lamp emission from the corona producer's out-vector, where the race car uses per-car
    // brake/reverse booleans, which is why the DWARF names the pair lFrontLights / lRearLights.
    // FLAG: the scale is one of this file's four unrecovered dyn-init constants; see its
    // declaration at the head of the file for the consequence.
    // FLAG: lFrontLights has no observed consumer in the reconstructed legs (only v5 is re-homed
    // at the prologue). Carried rather than dropped, because SubmitCoronasForVehicle writes both
    // and a leg inside one of the gates above presumably reads it. Do not delete it to silence
    // the warning.
    (void)lFrontLights;
    {
        const Vector4 lv4SelfIlluminationMask(__vmulfp(lRearLights.mV, KVF_SELFILLUMINATION_MULTIPLER.mV));
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 24, lv4SelfIlluminationMask );
    }

    // ---- shader constant 26: the per-car FOG blend ------------------------
    // The console inlines a powf (the vlogefp / vexptefp pair plus the polynomial refinement
    // over the .rodata coefficient vectors at 0x82000BD0..0x82000C20, pseudocode :700-:1177);
    // The existing scalar reconstruction below remains unverified against that VMX pipeline:
    //     t = powf( saturate( distance * scattering.x - scattering.y ), scattering.z )
    //         * scattering.w
    //     constant26 = { fogColour.xyz * t, 1 - t }        (`vrlimi128 v1, v13, 1, 0`)
    // The distance is camera -> car, which the race car receives ready-made and traffic
    // computes here from lCameraPosition (that is what v120 is for).
    {
        const f32 lfDX = lBodyTransform.wAxis.mV.x - lCameraPosition.mV.x;
        const f32 lfDY = lBodyTransform.wAxis.mV.y - lCameraPosition.mV.y;
        const f32 lfDZ = lBodyTransform.wAxis.mV.z - lCameraPosition.mV.z;
        const f32 lfCameraDistance = sqrtf( lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ );

        f32 lfBlend = lfCameraDistance * lFogScattering.mV.x - lFogScattering.mV.y;
        if ( lfBlend < 0.0f ) { lfBlend = 0.0f; }
        if ( lfBlend > 1.0f ) { lfBlend = 1.0f; }
        const f32 lfFog = powf( lfBlend, lFogScattering.mV.z ) * lFogScattering.mV.w;

        const Vector4 lv4Fog(lFogColourPlusWhiteLevel.mV.x * lfFog,
                             lFogColourPlusWhiteLevel.mV.y * lfFog,
                             lFogColourPlusWhiteLevel.mV.z * lfFog, 1.0f - lfFog);
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 26, lv4Fog );
    }

    // ========================================================================
    // THE BODY-PART LOOP
    //
    // G4 (detached parts). Before the loop the console builds a 128-slot lookup from part index
    // to detached-part record (pseudocode :1319-:1345, asserting luPartCount < 128 at :15368 and
    // luDetachedPartIndex < luPartCount at :15374) and, for a part that has a record, takes the
    // record's four matrix rows as the world matrix instead of composing the locator. BLOCKER:
    // the detached-part queue is TrafficPhysicsInfo::mDetachedPartQueue, which nothing on this
    // build ever fills -- detached parts are the deformation wave, not this one. A car with no
    // detached parts takes the composed path below, which is the console's own else-arm.
    // DELETE-WHEN traffic deformation lands.
    // ========================================================================
    {
        const u32 luPartCount = lpGraphicsSpec->muPartsCount;
        CGS_ASSERT( luPartCount < 128u, "luPartCount < 128" );

        for ( u32 luPartIdx = 0; luPartIdx < luPartCount; ++luPartIdx )
        {
            const CgsGraphics::Model* lpModel = lpGraphicsSpec->GetPartModel( luPartIdx );
            if ( lpModel == 0 )
            {
                continue;
            }
            const CgsGraphics::Model::State lePartLod = lLOD;
            if ( !lpModel->DoesStateExist( lePartLod ) )
            {
                continue;
            }

            // World matrix = partLocator * bodyRollTransform. The asm broadcasts each locator
            // row component (vspltw) and accumulates against the three body rotation rows,
            // seeding the translation row with the body translation -- i.e. exactly
            // rw::math::vpu::Mult with the LOCATOR on the left, the same order the race car's
            // body-part loop uses and the same order the reference spells.
            const Matrix44Affine lPartWorldMatrix =
                rw::math::vpu::Mult( lpGraphicsSpec->GetPartLocators()[ luPartIdx ],
                                     lBodyRollTransform );

            const CgsGraphics::Renderable* lpRenderable = lpModel->GetRenderable( lePartLod );
            CGS_ASSERT( lpRenderable != 0, "Missing renderable in a model" );
            if ( lpRenderable == 0 )
            {
                continue;
            }

            CgsGraphics::DispatchList* lpDispatchList =
                lpDispatchFrame->GetList( liModelOnlyDisplayList );
            CGS_ASSERT( lpDispatchList != 0, "lpDispatchList" );
            if ( lpDispatchList == 0 )
            {
                continue;
            }

            // Bind the part's world matrix for this draw's shader constants (the console's
            // `sub_822B33B8(&mShaderConstantTable, 0, ...)` at pseudocode :1501/:1675).
            CgsGraphics::mShaderConstantTable.SetShaderConstantData( 0, lPartWorldMatrix );

            const bool lbFirstInList = ( lpDispatchList->GetCount() & 0x7F ) == 0;

            lpDispatchFrame->GetBin().BeginPacket();
            if ( lbShadowPass )
            {
                // Shadow variant (pseudocode :1508): BOTH mesh lists are the OPAQUE one and
                // the draw is Z-only. Trailer bytes preZList 0xFF / preZTechnique 0 /
                // instanceCount 0 / excludeMeshBits 0 -- traffic has no damage-flag mask.
                CgsGraphics::DrawRenderable::AddToBin(
                    lpRenderable, lpDispatchFrame, lbFirstInList,
                    static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liOpaqueList ),
                    1, lu8Technique, true,
                    0xFFu, 0u, 0, 0u );
            }
            else
            {
                // Camera variant (pseudocode :1682).
                CgsGraphics::DrawRenderable::AddToBin(
                    lpRenderable, lpDispatchFrame, lbFirstInList,
                    static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liTransparentList ),
                    1, lu8Technique, false,
                    0xFFu, 0u, 0, 0u );
            }

            lpDispatchList->Submit( 0, lpDispatchFrame->GetBin().EndPacket() );
        }
    }

    // ARTIST 0x8272A984..0x8272B800, including the non-instanced wheel model path.
    const CgsGraphics::Model::State lWheelLOD =
        (lLOD > CgsGraphics::Model::E_STATE_LOD_1) ? lLOD : CgsGraphics::Model::E_STATE_LOD_1;
    if (!lpWheelModel->DoesStateExist(lWheelLOD))
        return;

    const __vector4 lvZero = __vspltisw(0);
    const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
    const __vector4 lvAngularVelocity = __vmulfp(lvfVehicleSpeed.mV,
        KVF_APPROX_WHEEL_RADIUS_RECIP.mV);
    const __vector4 lvBlur = __vminfp(__vmulfp(lvAngularVelocity,
        BrnWorld::KVF_BLURRED_WHEEL_VELOCITY_RECIP.mV), lvOne);
    const Vector4 lWheelBlur(__vrlimi(lvZero, lvBlur, 8, 0));
    CgsGraphics::mShaderConstantTable.SetShaderConstantData(25, lWheelBlur);

    unsigned int luCompare;
    __vcmpgtfpR(BrnWorld::KVF_BLURRED_WHEEL_VELOCITY.mV, lvAngularVelocity, &luCompare);
    u8 lu8WheelTechnique = (luCompare & 0x80u) ? 1u : 0u;

    Matrix44Affine laWheelTransforms[KI_TRAFFIC_WHEELS_TO_RENDER_MAX];
    const Matrix44Affine* lapWheelTransforms[KI_TRAFFIC_WHEELS_TO_RENDER_MAX] = {0, 0, 0, 0};
    Vector4 laWheelConstants[CgsGraphics::Model::KU_MAX_INSTANCES_PER_GROUP];
    for (u32 luEntry = 0; luEntry < CgsGraphics::Model::KU_MAX_INSTANCES_PER_GROUP; ++luEntry)
        laWheelConstants[luEntry].mV = lvZero;
    s32 liWheelCount = 0;
    u32 luWheelLimit = static_cast<u32>(giWheelsToRender);
    if (lpPhysicsInfo)
    {
        // Both live and replay physics records supply the same existence flags
        // at +0xFC8 and world-space transforms at +0xD30.
        for (u8 luWheel = 0; luWheel < luWheelLimit; ++luWheel)
        {
            if (!lpPhysicsInfo->mabWheelExists[luWheel])
                continue;

            const BrnPhysics::Deformation::WheelSpec* lpWheel = lpPhysicsSpec->GetWheelSpec(luWheel);
            laWheelTransforms[liWheelCount] =
                ScaleWheelTransform(lpWheel->mScale, lpPhysicsInfo->maWheelTransforms[luWheel]);
            lapWheelTransforms[liWheelCount] = &laWheelTransforms[liWheelCount];
            laWheelConstants[liWheelCount].mV = lWheelBlur.mV;
            ++liWheelCount;
            luWheelLimit = static_cast<u32>(giWheelsToRender);
        }
    }
    else
    {
        const __vector4 lvBiasedSpeed = __vmulfp(__vsubfp(lvfVehicleSpeed.mV,
            KVF_VEHICLE_MIN_ROAD_NOISE_SPEED.mV), KVF_VEHICLE_ROAD_NOISE_RANGE_RECIP.mV);
        const __vector4 lvMaxRoadNoise = __vmulfp(__vminfp(lvOne, __vmaxfp(lvZero, lvBiasedSpeed)),
            KVF_VEHICLE_ROAD_NOISE_AMPLITUDE_SCALE.mV);
        const __vector4 lvRoadUp = rw::math::vpu::GetVector3_YAxis().mV;

        // 0x8272AA4C reads the translation of the model-to-handling transform.
        const Matrix44Affine& lrModelToHandling = lpPhysicsSpec->mCarModelSpaceToHandlingBodySpaceTransform;
        const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        Matrix44Affine lFrontWheel = MultiplyWheelTransform(
            rw::math::vpu::MakeRotationX(lfWheelRot + KAF_FRONT_WHEEL_ROTATION_OFFSET),
            rw::math::vpu::MakeRotationY(-lfSteering));
        Matrix44Affine lRearWheel = rw::math::vpu::MakeRotationX(lfWheelRot);
        lFrontWheel.wAxis.mV = __vxor(lrModelToHandling.wAxis.mV, lvSign);
        lRearWheel.wAxis.mV = lFrontWheel.wAxis.mV;
        lFrontWheel = MultiplyWheelTransform(lFrontWheel, lBodyTransform);
        lRearWheel = MultiplyWheelTransform(lRearWheel, lBodyTransform);

        for (u8 luWheel = 0; luWheel < luWheelLimit; ++luWheel)
        {
            const BrnPhysics::Deformation::WheelSpec* lpWheel = lpPhysicsSpec->GetWheelSpec(luWheel);
            // The effect RNG's vector draw advances once per wheel, even when
            // the road-noise amplitude is zero. The vertical offset is squared.
            const __vector4 lvUnitRandom = mEffectRand.RandomVecFloat().mV;
            const __vector4 lvSignedRandom = __vsubfp(__vaddfp(lvUnitRandom, lvUnitRandom), lvOne);
            const __vector4 lvNoise = __vmulfp(lvSignedRandom, lvMaxRoadNoise);
            const __vector4 lvWheelPosition =
                __vmaddfp(lvRoadUp, __vmulfp(lvNoise, lvNoise), lpWheel->mPosition.mV);

            Matrix44Affine lWheel = (luWheel < 2) ? lFrontWheel : lRearWheel;
            if ((luWheel & 1u) == 0)
            {
                const __vector4 lvNegativeOne = __vcfsx(__vspltisw(-1), 0);
                lWheel.xAxis.mV = __vmulfp(lWheel.xAxis.mV, lvNegativeOne);
                lWheel.zAxis.mV = __vmulfp(lWheel.zAxis.mV, lvNegativeOne);
            }
            lWheel = ScaleWheelTransform(lpWheel->mScale, lWheel);
            lWheel.wAxis.mV = __vaddfp(lWheel.wAxis.mV, MultiplyWheelBasisRow(lvWheelPosition, lBodyTransform));

            laWheelTransforms[luWheel] = lWheel;
            lapWheelTransforms[luWheel] = &laWheelTransforms[luWheel];
            laWheelConstants[luWheel].mV = lWheelBlur.mV;
            luWheelLimit = static_cast<u32>(giWheelsToRender);
        }

        // ARTIST 0x8272B268 always submits four in this arm. A smaller
        // debug count leaves null pointers in the instanced submission.
        liWheelCount = KI_TRAFFIC_WHEELS_TO_RENDER_MAX;
    }

    if (lbShadowPass)
        lu8WheelTechnique = 2;
    if (liWheelCount == 0)
        return;

    const bool lbInstancing = lpWheelModel->GetFlag(CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER);
    // The shader provider uploads five stream vectors for at most four
    // wheels. The main-view stack slot after the four held the half-size.
    if (lbInstancing && !lpShadowMap->IsRenderingShadowMap())
        laWheelConstants[KI_TRAFFIC_WHEELS_TO_RENDER_MAX].mV = lpVehicleTypeRuntime->GetBBoxHalfSize().mV;

    const s32 liDrawCount = lbInstancing ? 1 : liWheelCount;
    for (s32 liWheel = 0; liWheel < liDrawCount; ++liWheel)
    {
        if (!lbInstancing)
            CgsGraphics::mShaderConstantTable.SetShaderConstantData(25, laWheelConstants[liWheel]);

        const CgsGraphics::Renderable* lpWheelRenderable = lpWheelModel->GetRenderable(lWheelLOD);
        CGS_ASSERT(lpWheelRenderable != 0, "lpRenderable");
        CgsGraphics::DispatchList* lpWheelList = lpDispatchFrame->GetList(liModelOnlyDisplayList);
        CGS_ASSERT(lpWheelList != 0, "lpDispatchList");

        if (lbInstancing)
            CgsGraphics::Model::SetupShaderConstantsForInstancing(liWheelCount, lapWheelTransforms, laWheelConstants);
        else
            CgsGraphics::mShaderConstantTable.SetShaderConstantData(0, laWheelTransforms[liWheel]);

        const bool lbFirst = (lpWheelList->GetCount() & 0x7F) == 0;
        lpDispatchFrame->GetBin().BeginPacket();
        CgsGraphics::DrawRenderable::AddToBin(
            lpWheelRenderable, lpDispatchFrame, lbFirst,
            static_cast<s8>(liOpaqueList), static_cast<s8>(liTransparentList),
            lbInstancing ? 0 : 1, lu8WheelTechnique, lbShadowPass,
            0xFFu, 0u, lbInstancing ? liWheelCount : 0, 0u);
        lpWheelList->Submit(0, lpDispatchFrame->GetBin().EndPacket());
    }
}

// ============================================================================================
// FX-TRAFFIC3 item 1c (crash parity wave 5, 2026-09-24) -- the GIVE_UP manoeuvre.
//
// UpdateGiveUpManoeuvre @0x8273EB60 (DWARF h:1392) was a GenerateDriverInputs gate (0x82749528)
// although three routes start the manoeuvre: the ten-second no-driving latch at 0x8274979C and
// CheckIfPhysicalVehicleIsStuck's both-ends arm (both at phase 1), and DriveTowardsTarget's slam
// give-up (phase 0). A given-up car kept the zero-control record for ever instead of braking to
// a stop, waiting out 4 s and handing itself back as a NORMAL physical car.
// ============================================================================================
// --------------------------------------------------------------------------------------------
// @0x8273EB60  TrafficEntityModule::UpdateGiveUpManoeuvre   (DWARF BrnTrafficUnity :16690..)
//   DWARF locals: lpVehicle; phase 1 block: lpPhysInfo, lbStuckFront, lbStuckBack, lbStillStuck.
//   0x8273EB98  "lpDriverControls" (.cpp 16907) ; GetVehicle inlined (.h 2459)
//   0x8273EBF8  manoeuvre == GIVE_UP (.cpp 16910) ; IsOfStandardSpecies (.cpp 16911)
//   0x8273EC50  GetCurrentManoeuvrePhase (extsb ; cmplwi 1): 0 -> 0x8273ED00, 1 -> 0x8273EDE4,
//               anything else -> the streamed "Invalid phase for E_MANOEUVRE_GIVE_UP: " << phase
//               (.cpp 16973)
//   phase 0     Abs(GetSpeed()) > 1.0 (flt_82001C98, all lanes): brake against the motion --
//               mfGas = Min(Max(-speed, 0), 1), mfSteering = 0.5 (flt_820BA62C),
//               mfBrake = Min(Max(speed, 0), 1), one GetSpeed call each; else
//               SetCurrentManoeuvrePhase(1) + ResetManoeuvreTime(0) and FALL INTO phase 1
//   phase 1     time (+0x60) < 4.0 (flt_820BA8DC, `blt`): mfGas = mfBrake = mfSteering = 0;
//               else IsStuckFront && IsStuckBack -> ResetManoeuvreTime(0) (wait again); else
//               lbStillStuck = CheckIfPhysicalVehicleIsStuck && manoeuvre == GIVE_UP; if not ->
//               SetIndicatingLeft(0), SetIndicatingRight(0), mfTimeNotDriving (+0xFD8) = 0,
//               SetPhysicalReason(5 == E_PHYSICALREASON_NORMAL)
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateGiveUpManoeuvre(u32 luVehicle,
                                                BrnPhysics::Vehicle::BrnTrafficDriverControls* lpDriverControls)
{
    CGS_ASSERT_AT(lpDriverControls != 0, "lpDriverControls", CGS_ARTIST_FILE, 16907);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_GIVE_UP,
                  "lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_GIVE_UP", CGS_ARTIST_FILE, 16910);
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(), "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16911);

    switch (lpVehicle->GetCurrentManoeuvrePhase())
    {
    case 0:
        // Brake against the motion until the car stands.
        if (rw::math::vpu::Abs(lpVehicle->GetSpeed()) > 1.0f)
        {
            lpDriverControls->mfGas = rw::math::vpu::Min(rw::math::vpu::Max(-lpVehicle->GetSpeed(), rw::math::vpu::GetVecFloat_Zero()), rw::math::vpu::GetVecFloat_One());
            lpDriverControls->mfBrake = rw::math::vpu::Min(rw::math::vpu::Max(lpVehicle->GetSpeed(), rw::math::vpu::GetVecFloat_Zero()), rw::math::vpu::GetVecFloat_One());
            lpDriverControls->mfSteering = 0.5f;   // 0x820BA62C
            break;
        }
        lpVehicle->SetCurrentManoeuvrePhase(1);
        lpVehicle->ResetManoeuvreTime(0.0f);
        // Fall through.

    case 1:
        if (lpVehicle->GetManoeuvreTime() >= KF_UNGIVEUP_TIME)
        {
            TrafficPhysicsInfo* lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
            CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE, 16938);

            bool lbStuckFront = lpPhysInfo->IsStuckFront();
            bool lbStuckBack = lpPhysInfo->IsStuckBack();
            if (lbStuckBack && lbStuckFront)
            {
                lpVehicle->ResetManoeuvreTime(0.0f);
            }
            else
            {
                bool lbStillStuck = CheckIfPhysicalVehicleIsStuck(luVehicle);
                if (!lbStillStuck || lpVehicle->GetCurrentManoeuvre() != Vehicle::E_MANOEUVRE_GIVE_UP)
                {
                    lpVehicle->SetIndicatingLeft(false);
                    lpVehicle->SetIndicatingRight(false);
                    lpPhysInfo->mfTimeNotDriving = 0.0f;
                    lpVehicle->SetPhysicalReason(E_PHYSICALREASON_NORMAL);
                }
            }
        }
        else
        {
            lpDriverControls->mfGas = 0.0f;
            lpDriverControls->mfBrake = 0.0f;
            lpDriverControls->mfSteering = 0.0f;
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Invalid phase for E_MANOEUVRE_GIVE_UP: " << static_cast<s32>(lpVehicle->GetCurrentManoeuvrePhase()), CGS_ARTIST_FILE, 16973);
        break;
    }
}

void TrafficEntityModule::Construct()
{
    // Statement order from the PS3 line table (BrnTrafficEntityModule.cpp:585..945), values from ARTIST 0x82740220.
    s32 liIndex;

    CgsModule::ModuleSingleBuffered::Construct();

    // The vectorised tuning members, DWARF :799..:821 (this + 0x725F0 on). mfVehicleRollFilterTime is UpdateTimers' and
    // mTweakValues FuzzyBehaviourLogic::Construct's.
    KF_TWO_PI                            = 6.2831855f;
    KF_MAX_FLOAT                         = rw::math::fpu::MAX_FLOAT;
    KF_APPROX_LANE_WIDTH                 = KF_APPROX_LANE_WIDTH_lhs;
    KF_MAX_DIST_ACROSS_LANE              = KF_MAX_DIST_ACROSS_LANE_lhs;
    KF_VEHICLE_STOPLINE_SIDE_SPACE       = KF_VEHICLE_STOPLINE_SIDE_SPACE_lhs;
    KF_VEHICLE_STOPLINE_SIDE_VARIATION   = KF_VEHICLE_STOPLINE_SIDE_VARIATION_lhs;
    KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE = KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE_lhs;
    kfVehicle_OptimalDistFromTarget_SpeedBalanceFactor_DirectionDampingFactor_MinDistToMove.Set(
        KF_VEHICLE_OPTIMAL_DISTANCE_FROM_TARGET_lhs, KF_VEHICLE_SPEED_BALANCE_FACTOR_lhs,
        KF_VEHICLE_DIRECTION_DAMPING_FACTOR_lhs, KF_VEHICLE_MIN_DISTANCE_TO_MOVE_lhs);
    KF_VEHICLE_MAX_STEERING_DELTA        = KF_VEHICLE_MAX_STEERING_DELTA_lhs;
    KF_VEHICLE_SIN_MAX_STEERING_ANGLE    = rw::math::vpu::Sin(rw::math::vpu::DegToRad(KF_VEHICLE_MAX_STEERING_ANGLE_lhs));
    KF_VEHICLE_RECIP_ROLL_SPEED_MIN      = KF_VEHICLE_RECIP_ROLL_SPEED_MIN_lhs;
    KF_VEHICLE_ROLL_FACTOR               = KF_VEHICLE_ROLL_FACTOR_lhs;
    KF_VEHICLE_PITCH_RECIP_MAX_DECEL     = KF_VEHICLE_PITCH_RECIP_MAX_DECEL_lhs;
    KF_VEHICLE_PITCH_DAMPING_FACTOR      = KF_VEHICLE_PITCH_DAMPING_FACTOR_lhs;
    KF_VEHICLE_PITCH_SCALE               = KF_VEHICLE_PITCH_SCALE_lhs;

    // The cones: lane W is never written.
    kfParamSympatheticCone_CosAngle_Length_RecipYScale_W.SetX(rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_SPONTANEOUS_CONE_HALF_ANGLE_lhs)));
    kfParamSympatheticCone_CosAngle_Length_RecipYScale_W.SetY(KF_SPONTANEOUS_CONE_DEPTH_lhs);
    kfParamSympatheticCone_CosAngle_Length_RecipYScale_W.SetZ(1.0f / KF_SPONTANEOUS_CONE_SQUISHING_SCALE_lhs);
    kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W.SetX(rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_SPONTANEOUS_CONE_SHOWTIME_HALF_ANGLE_lhs)));
    kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W.SetY(KF_SPONTANEOUS_CONE_SHOWTIME_DEPTH_lhs);
    kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W.SetZ(1.0f / KF_SPONTANEOUS_CONE_SHOWTIME_SQUISHING_SCALE_lhs);
    kfVehicle_AvoidancePassingFactor_Constants.Set(
        KF_TRAFFIC_AVOIDANCE_IMPACT_TIME_MAX, KF_TRAFFIC_AVOIDANCE_IMPACT_TIME_SCORE_FACTOR,
        KF_TRAFFIC_AVOIDANCE_PASSING_MAX_DISTANCE, KF_TRAFFIC_AVOIDANCE_HEIGHT_SKIP);
    kfVehicle_Avoidance_Constants.Set(KF_AVOID_OFFCOURSE_SCORE_FACTOR, KF_AVOID_MAX_OVERALL_RISK, 0.0f, 0.0f);
    kfVehicle_AvoidanceCone_CosAngle_Length_RecipYScale_W.SetX(rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_AVOID_CONE_HALF_ANGLE_lhs)));
    kfVehicle_AvoidanceCone_CosAngle_Length_RecipYScale_W.SetY(KF_AVOID_CONE_DEPTH_lhs);
    kfVehicle_AvoidanceCone_CosAngle_Length_RecipYScale_W.SetZ(1.0f / KF_AVOID_CONE_SQUISHING_SCALE_lhs);
    kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.SetX(rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_AVOID_CRASH_CONE_HALF_ANGLE_lhs)));
    kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.SetY(KF_AVOID_CRASH_CONE_DEPTH_lhs);
    kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.SetZ(1.0f / KF_AVOID_CRASH_CONE_SQUISHING_SCALE_lhs);

    // { 195, 395, 62500, 160000 } at 0x8300CF10.
    mfTrafficSimRadius     = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.GetX();
    mfRenderCullDistanceSq = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.GetZ();
    muMaxVehiclesToRender  = KU_MAX_VEHICLES_TO_RENDER_NORMAL_PLAY;
    mbInOfflineCarSelect   = false;

    for (u32 luJob = 0; luJob < KU_MAX_JOBS; ++luJob)
    {
        maJobs[luJob].Construct();
    }
    muNumUpdateVehiclesJobs = KU_MAX_JOBS;

    mePrepareStage                  = E_PREPARESTAGE_START;
    meReleaseStage                  = E_RELEASESTAGE_DONE;
    meResourceStage                 = E_RESOURCE_LOAD_BASEDATA_NOT_STARTED;
    meRunningStateToUseAfterStartup = E_RUNNINGSTATE_NORMAL;

    mReceiverQueue.Construct();
    mStreamer.Construct();
    mTrafficEntitySerialiser.Construct();
    mpData = CgsResource::NULLResourcePtr;
    mFuzzyBehaviours.Construct(&mTweakValues);

    mbNeedToKillAllZombies = false;
    mbWaitingForStreaming  = false;
    miResourceRequestCount = 0;

    mbActivateOnlineHullsAfterReset = false;
    for (liIndex = 0; liIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liIndex)
    {
        mau16HullsToActivateAfterReset[liIndex] = KU_INVALID_HULL;
    }

    std::memset(maTrafficPhysicsInfoList, 0, sizeof(maTrafficPhysicsInfoList));
    for (u32 luIndex = 0; luIndex < KU_MAX_PHYSICAL_TRAFFIC_VEHICLES; ++luIndex)
    {
        maTrafficPhysicsInfoList[luIndex].Construct(-1);
    }

    for (u32 luIndex = 0; luIndex < KU_MAX_SHOWTIME_TRAFFIC_VEHICLES; ++luIndex)
    {
        maShowtimeVehicleInfoList[luIndex].Construct(KU_INVALID_VEHICLE);
    }
    muShowtimeVehicleInfoCount  = 0;
    mShowtimePlayerLandingPos2D = rw::math::vpu::GetVector3_Zero();
    muLastParamCalculated       = 0;
    mbHullSyncDivergence        = false;

    mbNetworkHasDetectedDivergence = false;

    mbReplayPlayback    = false;
    mbReplayAssetsReady = true;

    mActiveHullsForLocalPlayer.Clear();
    mActiveHulls.Clear();
    mHullsToAddTriggersFor.Clear();
    mHullsToRemoveTriggersFor.Clear();

    mpDebugComponent = 0;
    DebugComponent* lpTempComponent = new (BrnResource::GetDebugAllocator()->AllocateMemoryResource(sizeof(DebugComponent), 16, 0)) DebugComponent;
    mpDebugComponent = lpTempComponent;
    CGS_ASSERT_STREAM_AT(lpTempComponent, "Unable to allocate traffic debug component", CGS_ARTIST_FILE, 645);
    mpDebugComponent->Construct(this);

    mpLogger = static_cast<Logger*>(BrnResource::GetDebugAllocator()->AllocateMemoryResource(sizeof(Logger), 16, 0));
    mpLogger->Construct();

    mbDEBUGStopTrafficMoving          = false;
    miDEBUGOverrideVehicleToSpawn     = -1;
    mbDEBUGDontRenderMeshes           = false;
    mbDEBUGAllowAnarchy               = false;
    mfDEBUGDistanceForAnarchy         = 250.0f;
    mfDEBUGTrafficLightTimeMultiplier = 1.0f;
    mbDEBUGEnableKillzones            = true;
    mDEBUGRecentlyFiredKillZones.Clear();
    miDEBUGFlowtypeOverride           = -1;
    mbDEBUGEnablePressureSystem       = true;
    mbDEBUGEnableAvoidance            = true;
    mbDEBUGTestSympCrash              = false;
    mbDEBUGRenderContacts             = false;
    mpaDEBUGVehicleFuzzyLogic         = 0;
    muDEBUGVehicleFuzzyLogicCount     = 0;
    mbDEBUGShowtimeStuff              = false;
    mbDEBUGOverrideJunctionFUP        = false;
    mbDEBUGFakeShowtime               = false;
    mbDEBUGPickVehicleFromCamera      = false;
    muDEBUGPickedVehicle              = 0xFFFFFFFFu;
    mbDEBUGPick_StopVehicle           = false;
    mbDEBUGPick_DontStopForPickedVehicle = false;
    mbDEBUGTurnTrafficOff             = false;
    mbDEBUGWorstCase                  = false;

    miPerfMon_PreSceneUpdate = -1;
    miPerfMon_PostSceneUpdate = -1;
    miPerfMon_PrePhysicsUpdate = -1;
    miPerfMon_Driving = -1;
    miPerfMon_PostPhysicsUpdate = -1;
    miPerfMon_PostPhysicsUpdate_Pre0 = -1;
    miPerfMon_PostPhysicsUpdate_Pre1 = -1;
    miPerfMon_ProcessDeformation = -1;
    miPerfMon_UpdateParam = -1;
    miPerfMon_UpdateParam_IncParam = -1;
    miPerfMon_UpdateParam_CalcSpeed = -1;
    miPerfMon_UpdateParamNonDecision = -1;
    miPerfMon_UpdateVehicle = -1;
    miPerfMon_PostPhysicsUpdate_Post0 = -1;
    miPerfMon_PostPhysicsUpdate_Post1 = -1;
    miPerfMon_RenderCoronas_ActiveHulls = -1;
    miPerfMon_RenderCoronas_InactiveHulls = -1;
    miPerfMon_RenderCoronas_Vehicles = -1;
    miPerfMon_UpdateCollidableVehicles = -1;
    miPerfMon_UpdateDecision_Part0 = -1;
    miPerfMon_UpdateDecision_Part1 = -1;

    miPerfMon_PreSceneUpdate = CgsDev::PerfMonCpu::AddMonitor("PreSceneUpdate", CgsDev::E_PMP_2, false, 0.8f, true);
    miPerfMon_UpdateCollidableVehicles = CgsDev::PerfMonCpu::AddMonitor("  UpdateCollidableVehicles", CgsDev::E_PMP_2, false, 0.8f, true);
    miPerfMon_PostSceneUpdate = CgsDev::PerfMonCpu::AddMonitor("PostSceneUpdate", CgsDev::E_PMP_2, false, 1.1f, true);
    miPerfMon_PrePhysicsUpdate = CgsDev::PerfMonCpu::AddMonitor("PrePhysicsUpdate", CgsDev::E_PMP_2, false, 0.6f, true);
    miPerfMon_Driving = CgsDev::PerfMonCpu::AddMonitor("  Driving", CgsDev::E_PMP_2, false, 0.5f, true);
    miPerfMon_PostPhysicsUpdate = CgsDev::PerfMonCpu::AddMonitor("PostPhysicsUpdate", CgsDev::E_PMP_2, false, 7.5f, true);
    miPerfMon_PostPhysicsUpdate_Pre0 = CgsDev::PerfMonCpu::AddMonitor("  PostPhysicsUpdate Pre0", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_PostPhysicsUpdate_Pre1 = CgsDev::PerfMonCpu::AddMonitor("  PostPhysicsUpdate Pre1", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_ProcessDeformation = CgsDev::PerfMonCpu::AddMonitor("  ProcessDeformation", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_UpdateParam = CgsDev::PerfMonCpu::AddMonitor("  UpdateParam", CgsDev::E_PMP_2, false, 3.0f, true);
    miPerfMon_UpdateParamNonDecision = CgsDev::PerfMonCpu::AddMonitor("  UpdateParamND", CgsDev::E_PMP_2, false, 3.0f, true);
    miPerfMon_UpdateVehicle = CgsDev::PerfMonCpu::AddMonitor("  UpdateVehicle", CgsDev::E_PMP_2, false, 1.75f, true);
    miPerfMon_PostPhysicsUpdate_Post0 = CgsDev::PerfMonCpu::AddMonitor("  PostPhysicsUpdate Post0", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_PostPhysicsUpdate_Post1 = CgsDev::PerfMonCpu::AddMonitor("  PostPhysicsUpdate Post1", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_UpdateDecision_Part0 = CgsDev::PerfMonCpu::AddMonitor("   UpdateDecisionFrame Part0", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_UpdateDecision_Part1 = CgsDev::PerfMonCpu::AddMonitor("   UpdateDecisionFrame Part1", CgsDev::E_PMP_2, false, 0.2f, true);
    miPerfMon_RenderCoronas_ActiveHulls = CgsDev::PerfMonCpu::AddMonitor("Coronas_AH", CgsDev::E_PMP_2, true, 0.2f, true);
    miPerfMon_RenderCoronas_InactiveHulls = CgsDev::PerfMonCpu::AddMonitor("Coronas_IH", CgsDev::E_PMP_2, true, 0.2f, true);
    miPerfMon_RenderCoronas_Vehicles = CgsDev::PerfMonCpu::AddMonitor("Coronas_Veh", CgsDev::E_PMP_2, true, 0.2f, true);

    CGS_ASSERT_AT(miPerfMon_PreSceneUpdate >= 0, "miPerfMon_PreSceneUpdate >= 0", CGS_ARTIST_FILE, 757);
    CGS_ASSERT_AT(miPerfMon_PostSceneUpdate >= 0, "miPerfMon_PostSceneUpdate >= 0", CGS_ARTIST_FILE, 758);
    CGS_ASSERT_AT(miPerfMon_PrePhysicsUpdate >= 0, "miPerfMon_PrePhysicsUpdate >= 0", CGS_ARTIST_FILE, 759);
    CGS_ASSERT_AT(miPerfMon_PostPhysicsUpdate >= 0, "miPerfMon_PostPhysicsUpdate >= 0", CGS_ARTIST_FILE, 760);
    CGS_ASSERT_AT(miPerfMon_ProcessDeformation >= 0, "miPerfMon_ProcessDeformation >= 0", CGS_ARTIST_FILE, 761);
    CGS_ASSERT_AT(miPerfMon_UpdateParam >= 0, "miPerfMon_UpdateParam >= 0", CGS_ARTIST_FILE, 762);
    CGS_ASSERT_AT(miPerfMon_UpdateParamNonDecision >= 0, "miPerfMon_UpdateParamNonDecision >= 0", CGS_ARTIST_FILE, 763);
    CGS_ASSERT_AT(miPerfMon_UpdateVehicle >= 0, "miPerfMon_UpdateVehicle >= 0", CGS_ARTIST_FILE, 764);
    CGS_ASSERT_AT(miPerfMon_RenderCoronas_ActiveHulls >= 0, "miPerfMon_RenderCoronas_ActiveHulls >= 0", CGS_ARTIST_FILE, 765);
    CGS_ASSERT_AT(miPerfMon_RenderCoronas_InactiveHulls >= 0, "miPerfMon_RenderCoronas_InactiveHulls>= 0", CGS_ARTIST_FILE, 766);
    CGS_ASSERT_AT(miPerfMon_RenderCoronas_Vehicles >= 0, "miPerfMon_RenderCoronas_Vehicles >= 0", CGS_ARTIST_FILE, 767);
    CGS_ASSERT_AT(miPerfMon_UpdateCollidableVehicles >= 0, "miPerfMon_UpdateCollidableVehicles >= 0", CGS_ARTIST_FILE, 768);
    CGS_ASSERT_AT(miPerfMon_UpdateDecision_Part0 >= 0, "miPerfMon_UpdateDecision_Part0 >= 0", CGS_ARTIST_FILE, 769);
    CGS_ASSERT_AT(miPerfMon_UpdateDecision_Part1 >= 0, "miPerfMon_UpdateDecision_Part1 >= 0", CGS_ARTIST_FILE, 770);

    mbDEBUGRenderSpecialPerfmons = false;
    std::memset(&mPostPhysPerfmonData_Decision, 0, sizeof(mPostPhysPerfmonData_Decision));
    std::memset(&mParamPerfmonData_Decision, 0, sizeof(mParamPerfmonData_Decision));
    std::memset(&mVehiclePerfmonData_Decision, 0, sizeof(mVehiclePerfmonData_Decision));
    std::memset(&mPostPhysPerfmonData_NonDecision, 0, sizeof(mPostPhysPerfmonData_NonDecision));
    std::memset(&mParamPerfmonData_NonDecision, 0, sizeof(mParamPerfmonData_NonDecision));
    std::memset(&mVehiclePerfmonData_NonDecision, 0, sizeof(mVehiclePerfmonData_NonDecision));

    mfBaseDensityScale = KF_DENSITY_BASE_SCALE;

    ResetEventData();
    Reset();

    mbPlayerIsPowerParking        = false;
    mbShowtimePlayerOnGround      = false;
    mfShowtimeTrafficDensityScale = 1.0f;
    mbAtStartLineSoProtectRaceCarsFromTraffic = false;

    for (u32 luVehicleType = 0; luVehicleType < KU_MAX_VEHICLE_TYPES; ++luVehicleType)
    {
        maVehicleTypeRuntime[luVehicleType].Construct();
    }

    mLocalPlayerPosition = rw::math::vpu::GetVector3_Zero();
    meLocalPlayerIndex   = E_ACTIVE_RACE_CAR_INDEX_INVALID;

    meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_IDLE;

    // X360 only (0x82741488): UpdateVehicles streams the jobs' debug drawing through it.
    gUpdateVehiclesDebugStream.Construct(BrnResource::GetDebugAllocator(), 500, 0x8000);

    mNearMissTrafficCollection.Clear();
    mNearMissRaceCarCollection.Clear();

    mfCrashSliderCrashScore       = 0.0f;
    mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_DEFAULT;    // 0x820BA62C
    mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_DEFAULT;   // 0x820BA5B4
    mfCrashSliderFinalValue       = 0.0f;
    mfShowtimeTimer               = 0.0f;
    mfShowtimeTimeNextCrashSpike  = 0.0f;
    mfShowtimeMisBounceTimer      = 0.0f;
    mShowtimePlayerGroundPos      = rw::math::vpu::GetVector3_Zero();

    mfPlayerIdleTime = 0.0f;

    // The first 300 bits only (0x827416C4 `cmplwi 0x12C`), not all 600.
    mVehiclesToUpdateCollidables.UnSetAll();
    for (u32 luBitArrayIndex = 0; luBitArrayIndex < 300; ++luBitArrayIndex)
    {
        mVehiclesToUpdateCollidables.SetBit(luBitArrayIndex);
    }
    mVehiclesAvoidableLastFrame.UnSetAll();

    mAveragePhysicalCentre                 = rw::math::vpu::GetVector3_Zero();
    mfJunctionFUP                          = 0.0f;
    mfJunctionFUP_TimeTillNextPhysicalKill = 1.0f;

    mbTrafficIsHidden                        = false;
    mbDontCreateVehiclesNearAnyPlayers       = false;
    mbDontCreateStaticVehiclesNearAnyPlayers = false;
    mbInPictureParadise                      = false;

    // The base Construct cleared it: ModuleSingleBuffered::Prepare 0x8286E7A0 skips the old data-structure stages when set.
    mbIsNewModule = true;
}

// ============================================================================
// BrnTraffic::TrafficEntityModule::Prepare  @ 0x8274A578  (252 insns)  PARTIAL
// DWARF :1079 `virtual bool Prepare(OutputBuffer_Prepare*)`.
//
// A resumable six-stage ladder on mePrepareStage (EPrepareStage, header :486), driven once per
// frame by WorldModule::Prepare stage eWorldPrepareTrafficEntityModule
// (BrnWorldModule.cpp:966-999), which drains this module's request pipe on every FALSE. Stages
// 0, 1, 2, 3 and 5 are real, along with the fall-through chaining and the default assert; only
// stage 4's debug-UI half is gated.
//
// DECLARED NON-VIRTUAL, deliberately. The base `CgsModule::ModuleSingleBuffered::Prepare()`
// takes no argument (CgsModuleSingleBuffered.h:42), so this one-argument overload hides rather
// than overrides it, and marking it virtual would add a vtable slot the console does not have.
// FLAG for the wave that reconstructs the module vtable. The base sub-object is at offset 0:
// 0x8274A600 `mr r3,r26` passes `this` UNADJUSTED into the base Prepare at 0x8274A604.
//
// Stage 3 RETURNS FALSE after doing its work, so the console itself always spends one extra
// frame there.
// ============================================================================
bool TrafficEntityModule::Prepare( BrnTrafficIO::OutputBuffer_Prepare* lpOutput )
{
    switch ( mePrepareStage )
    {
    case E_PREPARESTAGE_START:
        mReceiverQueue.Clear();
        maTrafficPhysicsInfoListBits.UnSetAll();
        mbAllowTrafficDeformationSkinning = false;
        mePrepareStage = E_PREPARESTAGE_MANAGER;
        // fall through

    case E_PREPARESTAGE_MANAGER:
        if ( !CgsModule::ModuleSingleBuffered::Prepare() )
        {
            break;
        }
        mePrepareStage = E_PREPARESTAGE_LOADINGWORLD;
        // fall through

    case E_PREPARESTAGE_LOADINGWORLD:
        if ( !LoadData( lpOutput ) )
        {
            break;
        }
        mePrepareStage = E_PREPARESTAGE_VOLUMES;
        // fall through

    case E_PREPARESTAGE_VOLUMES:
    {
        // One box volume per vehicle type, the same shape for every car of the type.
        lpOutput->LockForWrite();

        Vector3 laResourceBuffer[256];   // DWARF .cpp:1004
        for ( u32 luVehicleType = 0; luVehicleType < mpData->muNumVehicleTypes; ++luVehicleType )
        {
            const u32 luVolumeId = KU_HACK_BASE_VOLUME_ID + luVehicleType;
            Vector3 lBBoxHalfSize = maVehicleTypeRuntime[luVehicleType].GetBBoxHalfSize();
            const u8 lxVolumeTypeFlags = KU8_TRAFFIC_VEHICLE_VOLUME_TYPE_FLAG;

            // The rounded edge takes at most half the thinnest axis; the box shrinks by what it adds.
            const VecFloat lfX = lBBoxHalfSize.X();
            const VecFloat lfY = lBBoxHalfSize.Y();
            const VecFloat lfZ = lBBoxHalfSize.Z();
            const VecFloat lfMinXY   = rw::math::vpu::Min( lfX, lfY );
            const VecFloat lfMinAxis = rw::math::vpu::Min( lfMinXY, lfZ );
            const VecFloat lfFatness = rw::math::vpu::Min( VecFloat( KF_VEHICLE_BBOX_FATNESS ),
                                                           lfMinAxis * VecFloat( 0.49f /* 0x8200D540 */ ) );
            lBBoxHalfSize -= lfFatness;
            CGS_ASSERT_AT( lBBoxHalfSize.X() >= 0.0f, "lBBoxHalfSize.X() >= 0.0f", CGS_ARTIST_FILE, 946 );
            CGS_ASSERT_AT( lBBoxHalfSize.Y() >= 0.0f, "lBBoxHalfSize.Y() >= 0.0f", CGS_ARTIST_FILE, 947 );
            CGS_ASSERT_AT( lBBoxHalfSize.Z() >= 0.0f, "lBBoxHalfSize.Z() >= 0.0f", CGS_ARTIST_FILE, 948 );

            rw::Resource lRes;
            lRes.m_baseResources[0] = laResourceBuffer;
            rw::collision::BoxVolume* lpBoxVolume = rw::collision::BoxVolume::Initialize( lRes, lBBoxHalfSize );
            lpBoxVolume->mfRadius = lfFatness;

            lpOutput->GetSceneInputInterface()->AddDynamicVolume(
                luVolumeId, lpBoxVolume, lxVolumeTypeFlags );
        }

        lpOutput->UnlockForWrite();

        mePrepareStage = E_PREPARESTAGE_DEBUG;
        return false;
    }

    case E_PREPARESTAGE_DEBUG:
    {
        mpDebugComponent->Register();
        mpaDEBUGVehicleFuzzyLogic = static_cast<DEBUG_VehicleFuzzyLogic*>(
            BrnResource::GetDebugAllocator()->AllocateMemoryResource( 40 * sizeof( DEBUG_VehicleFuzzyLogic ), 16, 0 ) );
        muDEBUGVehicleFuzzyLogicCount = 0;

        for ( EActiveRaceCarIndex leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
              leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
              leRaceCarIndex++ )
        {
            maStoredAITrafficData[leRaceCarIndex].meRaceCarIndex  = leRaceCarIndex;
            maStoredAITrafficData[leRaceCarIndex].miNumTrafficIDs = 0;
        }

        mePrepareStage = E_PREPARESTAGE_DONE;
    }
        // fall through

    case E_PREPARESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_START;
        return true;

    default:
        CGS_FAIL_AT( "0", CGS_ARTIST_FILE, 1003 );
        break;
    }

    return false;
}

// ============================================================================
// BrnTraffic::TrafficEntityModule::LoadData  @ 0x82746A88  (465 insns)
// DWARF :1266  bool LoadData(OutputBuffer_Prepare*)
//
// The module's resource-acquire ladder, a resumable switch on meResourceStage
// (EResourceAcquireStage, header :503).
//
// THE CONSOLE'S REAL STAGE ORDER, which is NOT the numeric order of the enum. Every arm falls
// THROUGH to the next on the same tick; the numbered `case` labels exist only so a later frame
// can re-enter mid-ladder:
//     0  BASEDATA_NOT_STARTED   LoadTrafficLanes(&mReceiverQueue, 1, 5)
//     1  BASEDATA_REQUESTED     await reply kind 55 -> mpData; mStreamer.SetAssetList(...)
//     2  VEHICLELISTAQUIRE      GetVehicleList(&mReceiverQueue, 0)
//     3  WFVEHICLELISTAQUIRE    await 1 reply -> mpVehicleList
//     8  LOAD_ATTRIBS           N x LoadVehicle(..., E_ASSETSET_ATTRIBS)   [N = types]
//     9  WFLOAD_ATTRIBS         await N replies, drain, BIND NOTHING
//     6  LOAD_PHYSICS           N x LoadVehicle(..., E_ASSETSET_PHYSICS)
//     7  WFLOAD_PHYSICS         await N replies -> maTrafficVehiclePhysicsSpecs[type]
//                                                + VehicleTypeRuntime::Prepare
//    12  ACQUIRE_COUNT          `return true`
// Stages 4/5 (LOAD_VEHICLES / WFLOAD_VEHICLES) and 10/11 (LOAD_WHEELS / WFLOAD_WHEELS) have
// NO case label in the shipped jump table at all -- they are enum slots the ship does not
// walk (the graphics + wheel bundles are the STREAMER's job, TrafficCarStreamer, not this
// ladder's). Reaching one lands in the default arm's "weird state" assert, faithfully.
//
// STAGE 9 BINDS NOTHING, and that is the console. The ATTRIBS drain (LABEL_27) walks every
// reply, asserts its kind is 50, and discards it. Only the PHYSICS drain (LABEL_41) binds. Do
// not "fix" this into a symmetric pair.
//
// ARRAY-BOUND MISMATCH, reproduced not fixed: stage 7 indexes maTrafficVehiclePhysicsSpecs,
// sized [KU_MAX_VEHICLE_ASSETS == 64] (BrnTrafficEntityModule.h:939), by the vehicle TYPE
// index, whose assert bound is mpData->muNumVehicleTypes (up to KU_MAX_VEHICLE_TYPES == 96).
// The console has the same mismatch, its array spanning 2,088 bytes == 65 console ResourcePtrs,
// so a data set with more than 64 vehicle types would overrun there too. Shipped
// B5TRAFFIC.BNDL is well under.
//
// The traffic-light data is entirely inside the stage-1 payload: the reply binds the whole
// TrafficData resource, and TrafficData::mTrafficLights is a by-value member of it
// (BrnTrafficDataResourceType.h:75), already relocated by TrafficData::FixUp.
// ============================================================================
bool TrafficEntityModule::LoadData( BrnTrafficIO::OutputBuffer_Prepare* lpOutput )
{
    switch ( meResourceStage )
    {
    case E_RESOURCE_LOAD_BASEDATA_NOT_STARTED:
        lpOutput->LockForWrite();
        lpOutput->GetResourceRequestInterface()->LoadTrafficLanes( &mReceiverQueue, KI_DATA_ACQUIRE_REQUEST, KI_LANE_DATA_POOL_ID );
        lpOutput->UnlockForWrite();
        // fall through

    case E_RESOURCE_LOAD_BASEDATA_REQUESTED:
        meResourceStage = E_RESOURCE_LOAD_BASEDATA_REQUESTED;
        if ( mReceiverQueue.GetLength() == 1 )
        {
            const CgsModule::Event* lpEvent;
            s32 liEventSize;
            const s32 liEventType = mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
            CGS_ASSERT_AT( liEventType == KI_RESPONSE_GET_TRAFFIC_LANES,
                           "TrafficEntityModule::LoadData has received a resource with an ID that wasn't requested", CGS_ARTIST_FILE, 1051 );

            const BrnResource::GameDataIO::GetTrafficLaneDataResponse* lpAcquire =
                static_cast<const BrnResource::GameDataIO::GetTrafficLaneDataResponse*>( lpEvent );
            CGS_ASSERT_AT( lpAcquire->miEventId == KI_DATA_ACQUIRE_REQUEST,
                           "lpAcquire->GetEventId() == KI_DATA_ACQUIRE_REQUEST", CGS_ARTIST_FILE, 1055 );
            mpData = lpAcquire->GetTrafficLaneHandle();

            mStreamer.SetAssetList( mpData->muNumVehicleAssets, mpData->mpaVehicleAssets );
            mReceiverQueue.Clear();
        }
        else
        {
            CGS_ASSERT_AT( mReceiverQueue.GetLength() < 1, "mReceiverQueue.GetLength() < 1", CGS_ARTIST_FILE, 1064 );
            return false;
        }
        // fall through

    case E_RESOURCE_LOAD_VEHICLELISTAQUIRE:
        meResourceStage = E_RESOURCE_LOAD_VEHICLELISTAQUIRE;
        lpOutput->LockForWrite();
        lpOutput->GetResourceRequestInterface()->GetVehicleList( &mReceiverQueue, KI_VEHICLE_LIST_REQUEST );
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_RESOURCE_LOAD_WFVEHICLELISTAQUIRE:
    {
        meResourceStage = E_RESOURCE_LOAD_WFVEHICLELISTAQUIRE;
        if ( mReceiverQueue.GetLength() < 1 )
        {
            break;
        }

        s32 liEventSize;
        const CgsModule::Event* lpEvent;
        mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
        const BrnResource::GameDataIO::GetVehicleListResponse* lpResponse =
            static_cast<const BrnResource::GameDataIO::GetVehicleListResponse*>( lpEvent );
        CGS_ASSERT_STREAM_AT( lpResponse->miEventId == KI_VEHICLE_LIST_REQUEST, "Invalid event id received\n", CGS_ARTIST_FILE, 1108 );
        mpVehicleList = lpResponse->GetVehicleListPtr();
    }
        // fall through

    case E_RESOURCE_LOAD_ATTRIBS:
        meResourceStage = E_RESOURCE_LOAD_ATTRIBS;
        miResourceRequestCount = 0;
        lpOutput->LockForWrite();
        for ( u32 luVehicleType = 0; luVehicleType < mpData->muNumVehicleTypes; ++luVehicleType )
        {
            // The bundle name is the unpacked asset id up to its first space.
            char lacIDBuffer[13];
            const u32 luAssetId = mpData->mpaVehicleTypes[luVehicleType].muAssetId;
            const CgsID lVehicleId = mpData->mpaVehicleAssets[luAssetId].GetVehicleId();
            CgsIDUnCompress( lVehicleId, lacIDBuffer );
            char* lpcLastChar = strstr( lacIDBuffer, " " );
            if ( lpcLastChar != NULL )
            {
                *lpcLastChar = 0;
            }

            lpOutput->GetResourceRequestInterface()->LoadVehicle(
                &mReceiverQueue, miResourceRequestCount++, KI_VEHICLE_ASSET_POOL_ID, lacIDBuffer,
                BrnResource::E_ASSETSET_ATTRIBS );
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_RESOURCE_WFLOAD_ATTRIBS:
    {
        meResourceStage = E_RESOURCE_WFLOAD_ATTRIBS;
        if ( mReceiverQueue.GetLength() < miResourceRequestCount )
        {
            break;
        }

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
        while ( lpEvent != NULL )
        {
            CGS_ASSERT_STREAM_AT( liEventType == KI_RESPONSE_LOAD_GAMEDATA_ASSET, "Invalid event id received\n", CGS_ARTIST_FILE, 1214 );
            liEventType = mReceiverQueue.GetNextEvent( lpEvent, &lpEvent, &liEventSize );
        }
    }
        // fall through

    case E_RESOURCE_LOAD_PHYSICS:
        meResourceStage = E_RESOURCE_LOAD_PHYSICS;
        miResourceRequestCount = 0;
        lpOutput->LockForWrite();
        for ( u32 luVehicleType = 0; luVehicleType < mpData->muNumVehicleTypes; ++luVehicleType )
        {
            // The bundle name is the unpacked asset id up to its first space.
            char lacIDBuffer[13];
            const u32 luAssetId = mpData->mpaVehicleTypes[luVehicleType].muAssetId;
            const CgsID lVehicleId = mpData->mpaVehicleAssets[luAssetId].GetVehicleId();
            CgsIDUnCompress( lVehicleId, lacIDBuffer );
            char* lpcLastChar = strstr( lacIDBuffer, " " );
            if ( lpcLastChar != NULL )
            {
                *lpcLastChar = 0;
            }

            lpOutput->GetResourceRequestInterface()->LoadVehicle(
                &mReceiverQueue, miResourceRequestCount++, KI_VEHICLE_ASSET_POOL_ID, lacIDBuffer,
                BrnResource::E_ASSETSET_PHYSICS );
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_RESOURCE_WFLOAD_PHYSICS:
    {
        meResourceStage = E_RESOURCE_WFLOAD_PHYSICS;
        if ( mReceiverQueue.GetLength() < miResourceRequestCount )
        {
            break;
        }

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
        while ( lpEvent != NULL )
        {
            CGS_ASSERT_STREAM_AT( liEventType == KI_RESPONSE_LOAD_GAMEDATA_ASSET, "Invalid event id received\n", CGS_ARTIST_FILE, 1291 );

            // The request id is the vehicle type.
            const BrnResource::GameDataIO::GetVehiclePhysicsResponse* lpResponse =
                static_cast<const BrnResource::GameDataIO::GetVehiclePhysicsResponse*>( lpEvent );
            const s32 liEventId = lpResponse->miEventId;
            CGS_ASSERT_AT( liEventId < mpData->muNumVehicleTypes, "liEventId < mpData->muNumVehicleTypes", CGS_ARTIST_FILE, 1298 );

            maTrafficVehiclePhysicsSpecs[liEventId] = lpResponse->GetVehiclePhysicsObjectHandle();
            const BrnPhysics::Deformation::StreamedDeformationSpec* lpModel =
                maTrafficVehiclePhysicsSpecs[liEventId].operator->();
            VehicleTypeRuntime* lpRuntimeData = &maVehicleTypeRuntime[liEventId];
            lpRuntimeData->Prepare( lpModel, FindVehicleTypeAttribKey_EXPENSIVE( liEventId ) );

            liEventType = mReceiverQueue.GetNextEvent( lpEvent, &lpEvent, &liEventSize );
        }
    }
        // fall through

    case E_RESOURCE_ACQUIRE_COUNT:
        meResourceStage = E_RESOURCE_ACQUIRE_COUNT;
        return true;

    default:
        CGS_FAIL_AT( "TrafficEntityModule::LoadData in a weird state", CGS_ARTIST_FILE, 1320 );
        break;
    }

    return false;
}

    bool TrafficEntityModule::Release()
    {
        switch ( meReleaseStage )
        {
            case E_RELEASESTAGE_START:
            {
                meReleaseStage = E_RELEASESTAGE_MANAGER;
            }
            // fall through

            case E_RELEASESTAGE_MANAGER:
            {
                if ( !CgsModule::ModuleSingleBuffered::Release() )
                {
                    break;   // to the shared `return false` (its own li r3,0 at 0x827149B0)
                }

                mReceiverQueue.Clear();
                maTrafficPhysicsInfoListBits.UnSetAll();

                meReleaseStage = E_RELEASESTAGE_DONE;
            }
            // fall through

            case E_RELEASESTAGE_DONE:
            {
                mePrepareStage = E_PREPARESTAGE_START;
                return true;
            }

            default:
            {
                CGS_ASSERT_AT( false, "0", CGS_ARTIST_TRAFFIC_ENTITY_FILE, 1373 );
            }
        }
        return false;
    }

    // ========================================================================
    // TrafficEntityModule::Destruct (vtable slot 3, 26 insns).
    //
    //   mReceiverQueue.Clear()                               (+0x314)
    //   if (mpDebugComponent) mpDebugComponent->Destruct()   (pointer at +0x727B0)
    //   mStreamer.Destruct()                                 (+0x72B58)
    //   <module debug render stream reader>.Destruct()       (see the FLAG below)
    //   ModuleSingleBuffered::Destruct()
    // ========================================================================
    void TrafficEntityModule::Destruct()
    {
        mReceiverQueue.Clear();

        if ( mpDebugComponent != 0 )
        {
            mpDebugComponent->Destruct();
        }

        mStreamer.Destruct();
        gUpdateVehiclesDebugStream.Destruct();   // 0x82714A38..0x82714A40, X360 only

        ModuleSingleBuffered::Destruct();
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::Reset  @ 0x8272CDA0   PARTIAL
//
// The pool constructor: what makes 199 static params and 600 vehicles exist in a usable state.
// The order below is the console's; gated legs carry their reason at the site.
//
// The offset-to-member resolution this body rests on closes with no slack at three independent
// anchors: maVehicles @+10880 and maVehicleAxles @+87680 (the Construct loop's two bases, with
// their 128/64 strides); the six 160-array live-count words at
// +357100/+359664/+359988/+360312/+360636/+360960 (deltas 2564, then 324 four times, which is
// TrafficCrashInfo(16)*160+4 then u16(2)*160+4); and maHullRuntimeData @+257216 + 72*1176 ==
// mUsedHullRuntimeData @+341888.
// ----------------------------------------------------------------------------
void TrafficEntityModule::Reset()
{
    // Both generators get the inlined Random::Construct (the default seed), so the lockstep online simulation
    // runs on the same stream on every machine.
    mRand.Construct();
    mEffectRand.Construct();

    mbDecisionFrame            = false;
    muFramesSinceDecision      = 100;
    mfSimTimeSinceLastDecision = 0.0f;
    muUpdateCount              = 0;

    meState            = E_STATE_INVALID;
    meStartingUpState  = E_STARTINGUPSTATE_INVALID;
    meRunningState     = E_RUNNINGSTATE_INVALID;
    meTearingDownState = E_TEARINGDOWNSTATE_INVALID;

    EnterStartingUpState();

    mbAllVehiclesDead            = true;
    muNumFramesBeforeStateChange = 0xFFu;

    mfTrafficAmountScale = mfGameModeDensityScale;

    mfTimeSincePlayerHullChange        = 0.0f;
    mfTimeSincePlayerWasDrivingQuickly = 0.0f;
    muPreviousPlayerHull               = KU_INVALID_HULL;

    mbNeedToKillAllZombies = false;

    miDEBUGOverBudgetness = 0;

    mpLogger->Reset();

    // ---- container resets, in ARTIST's store order (0x8272CF70..0x8272D034) ----------------
    mFreeParams.Clear();
    maPurgatoryList.Clear();

    mFreeStaticParamStack.Clear();
    mStaticParamPurgatoryList.Clear();

    mFreeTrailerStack.Clear();
    mTrailerPurgatoryList.Clear();

    maNewCrashedVehicles.Clear();
    maNewCrashedNetworkVehicles.Clear();
    maRecentlyRemovedVehicles.Clear();
    maNewRemovedVehicles.Clear();
    mVehiclesAddedToCrashModule.Construct();
    maRecentlyRecoveredSlammedTraffic.Construct();
    maEmergencyCrashingVehicles.Construct();
    mParamsToReinsert.Clear();

    // The 25 physical-traffic scratch records, each with the "no owner" sentinel (0xFFFF, 0x8272D038).
    for ( u32 luSlot = 0; luSlot < KU_MAX_PHYSICAL_TRAFFIC_VEHICLES; luSlot++ )
    {
        maTrafficPhysicsInfoList[luSlot].Construct(
            static_cast< s32 >( TrafficPhysicsInfo::KU16_NO_OWNING_VEHICLE ) );
    }
    maTrafficPhysicsInfoListBits.UnSetAll();

    mParamSoaData.Construct();
    mVehicleSoaData.Construct();

    // ---- the param pools -------------------------------------------------------------------
    u32 luParam;
    for (luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        maParams[luParam].Construct();
        maParamTransforms[luParam].Construct();
        maParamNeedToSlowData[luParam].Construct();
        mFreeParams.Push(static_cast<u16>(luParam));
    }

    for (luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        maParamListNodes[luParam].Construct();
    }

    for (u32 luStaticIdx = 0; luStaticIdx < KU_MAX_STATIC_TRAFFIC; ++luStaticIdx)
    {
        maStaticTrafficParams[luStaticIdx].Construct();
        mFreeStaticParamStack.Push(static_cast<u8>(luStaticIdx));
    }

    // The single trailer slot, pushed by FULL vehicle index (599 == KU_TRAILER_TRAFFIC_OFFSET).
    for (u32 luTrailer = 0; luTrailer < KU_MAX_TRAILER_TRAFFIC; ++luTrailer)
    {
        mFreeTrailerStack.Push(static_cast<u16>(KU_TRAILER_TRAFFIC_OFFSET + luTrailer));
    }

    CgsAlgorithms::Shuffle<u16>( mFreeParams, 0, mFreeParams.GetLength(), mRand );
    CgsAlgorithms::Shuffle<u8>( mFreeStaticParamStack, 0, mFreeStaticParamStack.GetLength(), mRand );
    CgsAlgorithms::Shuffle<u16>( mFreeTrailerStack, 0, mFreeTrailerStack.GetLength(), mRand );

    // ---- the vehicle pool ------------------------------------------------------------------
    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        Matrix44Affine lVehicleTransform;
        maVehicles[luVehicle].Construct(GetVehicleAxles(luVehicle), lVehicleTransform);
        SetVehicleTransform(luVehicle, lVehicleTransform);
    }

    // ---- hulls. A reset removes the old local hulls' triggers on the next pump. ------------
    mHullsToAddTriggersFor.Clear();
    mHullsToRemoveTriggersFor.Clear();
    mHullsToRemoveTriggersFor.AppendSet(mActiveHullsForLocalPlayer);
    mActiveHulls.Clear();
    mActiveHullsForLocalPlayer.Clear();

    u32 luHull;
    for (luHull = 0; luHull < KU_MAX_HULLS; ++luHull)
    {
        mauHullRuntimeDataIndices[luHull] = KU_INVALID_HULL_RUNTIME;
    }
    for (luHull = 0; luHull < KU_MAX_ACTIVE_HULLS; ++luHull)
    {
        maHullRuntimeData[luHull].Construct();
    }
    mUsedHullRuntimeData.UnSetAll();

    mTrafficLightManager.Construct();

    for (EActiveRaceCarIndex leActiveRaceCar = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCar++)
    {
        maStoredAITrafficData[leActiveRaceCar].meRaceCarIndex  = leActiveRaceCar;
        maStoredAITrafficData[leActiveRaceCar].miNumTrafficIDs = 0;
    }

    maPredictedHullChanges.Clear();
    mbNeedToBroadcastHullChange = false;
    muCurrentlyPredictedHull    = KU_INVALID_HULL;
    for (s32 liRaceCar = 0; liRaceCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liRaceCar)
    {
        maaRaceCarHulls[liRaceCar].Construct();
    }

    mbHullSyncDivergence           = false;
    mbNetworkHasDetectedDivergence = false;

    muNumGenerators = 0;

    // The online hull set's replay: HandlePrepareForModeAction's online reset and the RESTART_TRAFFIC request park one
    // hull per race-car slot; every client restarts with the same hull set.
    if (mbActivateOnlineHullsAfterReset)
    {
        EActiveRaceCarIndex leActiveRaceCarIndex;
        s32 liIndex;

        for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            u32 luPVHull;
            u16 luRaceCarHull = mau16HullsToActivateAfterReset[leActiveRaceCarIndex];

            maaRaceCarHulls[leActiveRaceCarIndex].Clear();
            if (luRaceCarHull != KU_INVALID_HULL)
            {
                maaRaceCarHulls[leActiveRaceCarIndex].Append(luRaceCarHull);
                if (leActiveRaceCarIndex == meLocalPlayerIndex)
                {
                    muCurrentlyPredictedHull = luRaceCarHull;
                }

                const CgsContainers::Set<u16, 8>& lPvs = mpData->mpPvs->GetHullPvs(luRaceCarHull);
                for (luPVHull = 0; luPVHull < lPvs.GetLength(); ++luPVHull)
                {
                    maaRaceCarHulls[leActiveRaceCarIndex].Append(lPvs[luPVHull]);
                }
            }
        }

        mbActivateOnlineHullsAfterReset = false;
        for (liIndex = 0; liIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liIndex)
        {
            mau16HullsToActivateAfterReset[liIndex] = KU_INVALID_HULL;
        }
    }

    // ---- the avoidance cache: one lane of each packet. A packet has four lanes and the index runs to 15, so from the
    // fifth packet on ARTIST reads past its lane table (0x8327F140 + 64 * n); UpdateCollidableVehicles refills the list
    // before anything reads it. --------------------------------------------------------------
    mCachedCollidableList.Construct(16);
    for (u32 luCachedColIndex = 0; luCachedColIndex < 16; ++luCachedColIndex)
    {
        CollidableVehicleInfo4* lpInfo = &mCachedCollidableList.GetItem(luCachedColIndex);
        lpInfo->mPosition_X.SetComponent(luCachedColIndex, KF_MAX_FLOAT);
        lpInfo->mPosition_Y.SetComponent(luCachedColIndex, KF_MAX_FLOAT);
        lpInfo->mPosition_Z.SetComponent(luCachedColIndex, KF_MAX_FLOAT);
        lpInfo->mLinearVelocity_X.SetComponent(luCachedColIndex, rw::math::vpu::GetVecFloat_Zero());
        lpInfo->mLinearVelocity_Y.SetComponent(luCachedColIndex, rw::math::vpu::GetVecFloat_Zero());
        lpInfo->mLinearVelocity_Z.SetComponent(luCachedColIndex, rw::math::vpu::GetVecFloat_Zero());
        lpInfo->mHalfLengths.SetComponent(luCachedColIndex, rw::math::vpu::GetVecFloat_Zero());
        lpInfo->mHalfWidths.SetComponent(luCachedColIndex, rw::math::vpu::GetVecFloat_Zero());
    }

    PrecalculateAvoidanceFeelerData();

    mfCrashSliderCrashScore       = 0.0f;
    mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_DEFAULT;    // 0x820BA62C
    mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_DEFAULT;   // 0x820BA5B4
    mfCrashSliderFinalValue       = 0.0f;
    mfShowtimeTimer               = 0.0f;
    mfShowtimeTimeNextCrashSpike  = 0.0f;
    mfShowtimeMisBounceTimer      = 0.0f;
    mShowtimePlayerGroundPos      = rw::math::vpu::GetVector3_Zero();

    mfPlayerIdleTime = 0.0f;

    // The first 300 bits only (0x8272D9F8 `cmplwi 0x12C`), not all 600.
    mVehiclesToUpdateCollidables.UnSetAll();
    for (u32 luBitArrayIndex = 0; luBitArrayIndex < 300; ++luBitArrayIndex)
    {
        mVehiclesToUpdateCollidables.SetBit(luBitArrayIndex);
    }

    mVehiclesAvoidableLastFrame.UnSetAll();

    mAveragePhysicalCentre                 = rw::math::vpu::GetVector3_Zero();
    mfJunctionFUP                          = 0.0f;
    mfJunctionFUP_TimeTillNextPhysicalKill = 1.0f;
    mbInPictureParadise                    = false;
}

// ============================================================================
// SECTION 1 -- the state machine's leaf transitions.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::EnterStartingUpState  @ 0x82708038
//
// Store for store (0x8270804C..0x827080CC):
//   assert(meState == E_STATE_INVALID)                       ; baked line 1697
//   meState           = E_STATE_STARTING_UP                  ; stw 0, 0x300
//   meStartingUpState = E_STARTINGUPSTATE_FIRST (== 0)       ; stw 0, 0x304
//   mbAllowDivergentBehaviour = !mbIsOnlineGameMode || mbPlayingShowtimeMode
//                                                            ; lbzx 0x717DC / 0x717DD, stbx 0x717E7
//   mpLogger-><byte 0>        = mbAllowDivergentBehaviour    ; lwzx 0x727B4 ; stb r11, 0(r10)
//
// The reference computes AllowDivergentBehaviour() as an inline predicate; the ship caches it in
// the member at +0x717E7 here and ORs in the showtime case. It is the biggest behavioural
// switch on this chain: offline it is TRUE, which is what lets PostPhysicsUpdate's POPULATING
// arm create vehicles locally at all.
// ----------------------------------------------------------------------------
void TrafficEntityModule::EnterStartingUpState()
{
    CGS_ASSERT_AT(meState == E_STATE_INVALID,
        "meState == E_STATE_INVALID", KAC_ARTIST_ASSERT_SOURCE, 1697 /* ARTIST 0x82708060 */);


    meState           = E_STATE_STARTING_UP;
    meStartingUpState = E_STARTINGUPSTATE_FIRST;

    mbAllowDivergentBehaviour = (!mbIsOnlineGameMode) || mbPlayingShowtimeMode;

    // The Logger mirrors the lockstep switch (one byte store through mpLogger).
    mpLogger->SetAllowDivergentBehaviour(mbAllowDivergentBehaviour);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::EnterRunningState  @ 0x827080E8
//
// 0x827080FC..0x82708150, store for store:
//   assert((meState == E_STATE_STARTING_UP) && (meStartingUpState == E_STARTINGUPSTATE_LAST))
//   r11 = meRunningStateToUseAfterStartup   (lwz 0x30C -- READ BEFORE the stores)
//   meState = E_STATE_RUNNING (1)           (stw 0x300)
//   meRunningState = r11                    (stw 0x308)
//   meRunningStateToUseAfterStartup = 0     (stw 0x30C)
//   meStartingUpState = -1                  (stw 0x304)
// ----------------------------------------------------------------------------
void TrafficEntityModule::EnterRunningState()
{
    CGS_ASSERT_AT(meState == E_STATE_STARTING_UP && meStartingUpState == E_STARTINGUPSTATE_LAST,
        "( meState == E_STATE_STARTING_UP ) && ( meStartingUpState == E_STARTINGUPSTATE_LAST )",
            KAC_ARTIST_ASSERT_SOURCE, 1721 /* ARTIST 0x8270811C */);


    const ERunningState leRunningStateToUse = meRunningStateToUseAfterStartup;

    meState                         = E_STATE_RUNNING;
    meRunningState                  = leRunningStateToUse;
    meRunningStateToUseAfterStartup = E_RUNNINGSTATE_NORMAL;
    meStartingUpState               = E_STARTINGUPSTATE_INVALID;
}


// ----------------------------------------------------------------------------
// TrafficEntityModule::EnterTearingDownState  @ 0x82708168
//
//   assert(meState == E_STATE_RUNNING)                       ; baked line 1746
//   meState           = E_STATE_TEARING_DOWN (2)  ; v1[192]
//   meTearingDownState= E_TEARINGDOWNSTATE_WIPING ; v1[196] == +0x310
//   meRunningState    = E_RUNNINGSTATE_INVALID    ; v1[194] == +0x308
// ----------------------------------------------------------------------------
void TrafficEntityModule::EnterTearingDownState()
{
    CGS_ASSERT_AT(meState == E_STATE_RUNNING,
        "meState == E_STATE_RUNNING", KAC_ARTIST_ASSERT_SOURCE, 1746 /* ARTIST 0x82708190 */);


    meState            = E_STATE_TEARING_DOWN;
    meTearingDownState = E_TEARINGDOWNSTATE_WIPING;
    meRunningState     = E_RUNNINGSTATE_INVALID;

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witness for the tear-down / reset chain
    // (BurnoutDecomp/b5-decomp#22). One line per state entry, so a run's log shows whether the
    // wipe reached Reset() and RUNNING again. Siblings in Reset() and EnterRunningState().
}

    // 0x827081D8: optional debug message, then clear the replay asset-ready byte.
    void TrafficEntityModule::EnterReplay()
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            (*CgsDev::Log::gpDebugPrint) << "TRAF: Enter Replay\n";
        mbReplayAssetsReady = false;
    }

    // 0x82708248: symmetric to EnterReplay.
    void TrafficEntityModule::LeaveReplay()
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            (*CgsDev::Log::gpDebugPrint) << "TRAF: Leave Replay\n";
        mbReplayAssetsReady = false;
    }

// ============================================================================
// SECTION 8 -- the per-frame driver.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::PostPhysicsUpdate  @ 0x8274E6D0   PARTIAL
//
// Real here: the buffer lock bracket, the streaming-complete latch, UpdateDensity, the
// mbDEBUGTurnTrafficOff tear-down trigger, the whole E_STATE_STARTING_UP arm (POPULATING is
// where parked cars are created), and the tail's local-player refresh (meLocalPlayerIndex,
// mLocalPlayerPosition, mLocalPlayerDirection).
//
// Gated: the pre-state HandleExternalRequests body is still partial, as are portions of the
// E_STATE_RUNNING and E_STATE_TEARING_DOWN arms and the replay registration/write legs in the
// tail. The original perfmon scopes and snapshot writer are restored; UpdateEventStarts, network,
// and traffic-type consumers retain their separately evidenced bodies below.
//
// DEPENDS ON PreSceneUpdate BEING MOUNTED. The console advances
// E_STARTINGUPSTATE_WAITING_FOR_PLAYER -> _POPULATING in PreSceneUpdate @0x8274A968, not here,
// and its body lives in BrnTrafficEntityModule_wT1_02.cpp. That transition cannot be moved
// here: it reads `lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive()` on the
// PRE-SCENE input buffer, which this function does not have, and emitting it without that test
// would advance to POPULATING before the player car exists, reaching RUNNING with an empty
// world. So the POPULATING arm below runs only once _wT1_02.cpp is in
// tools/build/build_game_exe.bat. Until then the exe fails to link with LNK2019 on
// PreSceneUpdate; the per-TU `cl /c` gate cannot see the mount either way.
// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateDEBUG @0x8271DC78. Age the recent-kill-zone records before the
// rest of PostPhysicsUpdate, then run the original SoA consistency validator.
void TrafficEntityModule::UpdateDEBUG()
{
    for (u32 luFiredKillZone = 0;
         luFiredKillZone < mDEBUGRecentlyFiredKillZones.GetLength(); ++luFiredKillZone)
    {
        --mDEBUGRecentlyFiredKillZones[luFiredKillZone].miFramesLeftToRemember;
        if (mDEBUGRecentlyFiredKillZones[luFiredKillZone].miFramesLeftToRemember <= 0)
        {
            mDEBUGRecentlyFiredKillZones.Erase(luFiredKillZone);
            --luFiredKillZone;
        }
    }

    DEBUGValidateSoaData();
}

    // Every param's alive / dying flags must match the alive / dying sets, and a live param's
    // zombie flag the zombie set. Every vehicle slot's alive flag must match the alive set, and a
    // live vehicle's collidable / physical / has-entity flags their sets. Both walks cover the
    // first KU_MAX_PARAMS slots; GetParam / GetVehicle and IsBitSet carry their own range asserts.
    void TrafficEntityModule::DEBUGValidateSoaData()
    {
        for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
        {
            // The asserts carry the .cpp's own original lines (ARTIST's li r5 values 1796..1814).
            CGS_ASSERT_AT(GetParam(luParam)->IsAlive() == mParamSoaData.mAliveParams.IsBitSet(luParam),
                          "GetParam( luParam )->IsAlive() == mParamSoaData.mAliveParams.IsBitSet( luParam )",
                          KAC_ARTIST_ASSERT_SOURCE, 1796);
            CGS_ASSERT_AT(GetParam(luParam)->IsDying() == mParamSoaData.mDyingParams.IsBitSet(luParam),
                          "GetParam( luParam )->IsDying() == mParamSoaData.mDyingParams.IsBitSet( luParam )",
                          KAC_ARTIST_ASSERT_SOURCE, 1797);

            if (GetParam(luParam)->IsAlive())
            {
                CGS_ASSERT_AT(GetParam(luParam)->IsZombie() == mParamSoaData.mZombieParams.IsBitSet(luParam),
                              "GetParam( luParam )->IsZombie() == mParamSoaData.mZombieParams.IsBitSet( luParam )",
                              KAC_ARTIST_ASSERT_SOURCE, 1801);
            }
        }

        for (u32 luVehicle = 0; luVehicle < KU_MAX_PARAMS; ++luVehicle)
        {
            CGS_ASSERT_AT(GetVehicle(luVehicle)->IsAlive() == mVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle),
                          "GetVehicle( luVehicle )->IsAlive() == mVehicleSoaData.mAliveVehicles.IsBitSet( luVehicle )",
                          KAC_ARTIST_ASSERT_SOURCE, 1808);

            if (GetVehicle(luVehicle)->IsAlive())
            {
                CGS_ASSERT_AT(GetVehicle(luVehicle)->IsCollidable() == mVehicleSoaData.mCollidableVehicles.IsBitSet(luVehicle),
                              "GetVehicle( luVehicle )->IsCollidable() == mVehicleSoaData.mCollidableVehicles.IsBitSet( luVehicle )",
                              KAC_ARTIST_ASSERT_SOURCE, 1812);
                CGS_ASSERT_AT(GetVehicle(luVehicle)->IsPhysical() == mVehicleSoaData.mPhysicalVehicles.IsBitSet(luVehicle),
                              "GetVehicle( luVehicle )->IsPhysical() == mVehicleSoaData.mPhysicalVehicles.IsBitSet( luVehicle )",
                              KAC_ARTIST_ASSERT_SOURCE, 1813);
                CGS_ASSERT_AT(GetVehicle(luVehicle)->HasEntity() == mVehicleSoaData.mVehiclesWithEntities.IsBitSet(luVehicle),
                              "GetVehicle( luVehicle )->HasEntity() == mVehicleSoaData.mVehiclesWithEntities.IsBitSet( luVehicle )",
                              KAC_ARTIST_ASSERT_SOURCE, 1814);
            }
        }
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateTimers  @ 0x82715858   (.cpp 1922)
//
// The frame clock for the whole traffic sim. Offsets, since the C++ reaches these by name:
//   +0x713F4  muFramesSinceDecision   +0x713F5  mbDecisionFrame
//   +0x713F8  mfSimTimeSinceLastDecision
//   +0x713FC  mfSimTimeStep           +0x71400  mfSimTimeStepMultiplier
//   +0x71410  mfSimTimeStepVec        +0x717E7  mbAllowDivergentBehaviour
//
// ORDER IS LOAD-BEARING. mbDecisionFrame is cleared BEFORE the counter test and set again only
// when the counter reaches its limit, so a frame is a decision frame for exactly one visit.
// Clearing it after the test makes every frame a decision frame; clearing it in the else arm
// leaves it latched high.
//
// The first frame is a decision frame: Reset() seeds muFramesSinceDecision = 100, so the first
// increment gives 101, over both the 5- and 6-frame limits. The module does not wait 0.1 s for
// its first RUNNING recalculation, so a POPULATING-time hull miss self-heals.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateTimers(const BrnTrafficIO::InputBuffer_PreScene* lpInput)
{
    if (IsDecisionFrame())
    {
        mfSimTimeSinceLastDecision = 0.0f;
    }

    mfSimTimeStep           = lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
    mfSimTimeStepMultiplier = lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetTimeStepMultiplier();
    mfSimTimeStepVec        = mfSimTimeStep;
    mfVehicleRollFilterTime = mfSimTimeStep * mfSimTimeStep * KF_VEHICLE_ROLL_FILTER_lhs;   // 0x820BA570

    ++muFramesSinceDecision;
    mbDecisionFrame = false;

    if (lpInput->GetTimerStatusInterface()->IsSimTimerFrequency50Hz())
    {
        if (muFramesSinceDecision >= 5)
        {
            muFramesSinceDecision = 0;
            mbDecisionFrame       = true;
        }
    }
    else
    {
        if (muFramesSinceDecision >= 6)
        {
            muFramesSinceDecision = 0;
            mbDecisionFrame       = true;
        }
    }

    mfSimTimeSinceLastDecision += lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();

    if (!mbAllowDivergentBehaviour && IsDecisionFrame())
    {
        mfSimTimeSinceLastDecision = 0.1f;   // 0x82004014
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateCrashSlider  @0x82715A18  (DWARF BrnTrafficEntityModule.h:1290)
//
// THE PRODUCER OF mfCrashSliderFinalValue -- the one input ShouldBeHollywoodAction() reads,
// and therefore the gate on UpdateParams_TryStartSympatheticCrashing (_wT2_02.cpp).
//
// Called from PreSceneUpdate's E_STATE_RUNNING arm, immediately after UpdateTimers and inside
// the `!IsPaused() && !lbSimPaused` guard. PreSceneUpdate is an ARTIST export hole, so the
// position is read straight out of the image:
//     0x8274ABC4  bl  IsPaused                 ; guard
//     0x8274ABD0  bne -> 0x8274AC28            ; skip if paused
//     0x8274ABDC  bne -> 0x8274AC28            ; skip if lUpdateSet & SIM_PAUSED
//     0x8274ABE8  bl  UpdateTimers             (0x82715858)
//     0x8274ABF0  bl  UpdateCrashSlider        (0x82715A18)   <-- here
//     0x8274ABF8  bl  KillDyingVehicleEntities (0x82741E40)
//     0x8274AC04  bl  CreateNewVehicleEntities (0x8272FA30)
//     0x8274AC14  bl  UpdateCollidableVehicles (0x827302C8)
//     0x8274AC20  bl  GenerateCrashedVehicleEvents (0x82720030)
//
// ⚠️ READ THE WHOLE CHAIN BEFORE CONCLUDING THIS IS SHOWTIME-ONLY -- it is not, and the first
// draft of this banner said it was. The showtime block below only SCHEDULES spikes; the score
// itself is raised in ORDINARY driving by HandleExternalResponses @0x82732C68 (BODIED, in
// _wT3_04.cpp), which does `mfCrashSliderCrashScore += mfCrashSliderCrashScoreFactor * 50.0`
// per crashed traffic car -- and Construct / Reset (_wT1_01.cpp) seed that factor to 0.8 and
// the decay to 0.5. So a crashed traffic car is worth 40 points, two are 80, and the
// normalisation at the bottom of this function turns 80 into ~0.78 against
// ShouldBeHollywoodAction()'s 0.01 threshold.
// ⇒ The score was already accumulating before this wave. What was missing was the ONLY writer
// of mfCrashSliderFinalValue, which is the last line of this function -- so the arm was dead
// for want of a normalisation, not for want of a score.
// ⚠️ The window is short by design: proportional decay at 0.5 takes 80 points back under the
// 10-point floor in about four seconds. Hollywood action is a few-second reaction to a fresh
// crash, not a mode.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateCrashSlider()
{
    // 0x82715A28..0x82715A40. The debug switch forces showtime scheduling on.
    if (mbDEBUGFakeShowtime)                       // +0x72876 (:868)
    {
        mbPlayingShowtimeMode = true;              // +0x717DD (:716)
    }

    if (mbPlayingShowtimeMode)
    {
        // 0x82715A8C..0x82715AB8.
        mfShowtimeTimer += mfSimTimeStep;

        // 0x82715AC4..0x82715AD8. Either the scheduled gap elapsed, or the player has been
        // mis-bouncing for 3 s -- both mint a fresh crash spike.
        if (mfShowtimeTimer >= mfShowtimeTimeNextCrashSpike ||
            mfShowtimeMisBounceTimer >= KF_CRASHSLIDER_SHOWTIME_SPIKE_AFTER_MISBOUNCE_TIME)
        {
            // 0x82715AE0..0x82715AF0 -- score pinned at 100 with the decay switched OFF, so
            // it HOLDS until the block below turns the decay back on.
            mfCrashSliderCrashScore       = KF_CRASHSLIDER_CRASH_SCORE_FOR_PLAYER;
            mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_SHOWTIME_SPIKE;
            mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_SHOWTIME_SPIKE;

            // 0x82715B08..0x82715B68 (PS3 :1998..:2000): the next spike comes 30..45 s from now.
            mfShowtimeTimeNextCrashSpike  = mfShowtimeTimer + mEffectRand.RandomFloat(KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MIN,
                                                                                      KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MAX);
            mfShowtimeTimeLastCrashSpike  = mfShowtimeTimer;
            mfShowtimeMisBounceTimer      = 0.0f;
        }

        // 0x82715B6C..0x82715BA0. Five seconds after a spike, let it start decaying. The console parks
        // mfShowtimeTimeLastCrashSpike at the NEXT spike time, so this block fires once per spike.
        if (mfShowtimeTimer - mfShowtimeTimeLastCrashSpike >= KF_CRASHSLIDER_SHOWTIME_TIME_AFTER_SPIKE_RELEVEL)
        {
            mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_SHOWTIME;
            mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_SHOWTIME;
            mfShowtimeTimeLastCrashSpike  = mfShowtimeTimeNextCrashSpike;
        }
    }

    // 0x82715BA4..0x82715BDC. Below "1 point" the score is not interesting; otherwise it
    // decays proportionally and is clamped to [0, 100] (PS3 scalar.h Clamp).
    if (mfCrashSliderCrashScore > KF_CRASHSLIDER_CRASH_SCORE_DECAY_THRESHOLD)
    {
        mfCrashSliderCrashScore = rw::math::fpu::Clamp(
            mfCrashSliderCrashScore - mfCrashSliderCrashScore * mfCrashSliderCrashScoreDecay * mfSimTimeStep,
            0.0f, KF_CRASHSLIDER_CRASH_SCORE_RANGE_MAX);
    }
    else
    {
        mfCrashSliderCrashScore = 0.0f;
    }

    // 0x82715BE0..0x82715BF4. A showtime player who has come to rest on the ground kills the
    // slider outright.
    if (mbShowtimePlayerOnGround)                  // +0x717E6 (:725)
    {
        mfCrashSliderCrashScore = 0.0f;
    }

    // 0x82715BF8..0x82715C24. The 0..1 normalisation ShouldBeHollywoodAction() tests against
    // 0.01: everything below 10 points reads as zero, 100 points reads as one.
    mfCrashSliderFinalValue = rw::math::fpu::Clamp(
        (mfCrashSliderCrashScore - KF_CRASHSLIDER_CRASH_SCORE_RANGE_MIN) / (KF_CRASHSLIDER_CRASH_SCORE_RANGE_MAX - KF_CRASHSLIDER_CRASH_SCORE_RANGE_MIN),
        0.0f, 1.0f);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::PreSceneUpdate  @ 0x8274A968   PARTIAL, EXPORT HOLE
//
// Earlier-revision shape; the WAITING_FOR_PLAYER arm is its second half.
// The signature is the header's, not the earlier revision's: that revision passes
// `const InputBuffer_PreScene*` where BrnTrafficEntityModule.h takes a non-const pointer.
// ----------------------------------------------------------------------------
void TrafficEntityModule::PreSceneUpdate(CgsModule::IOBufferStack* lpInputBufferStack,
                                         CgsModule::IOBufferStack* lpOutputBufferStack,
                                         BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                         BrnTrafficIO::OutputBuffer_PreScene* lpOutput,
                                         BrnUpdateSet lUpdateSet)
{
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PreSceneUpdate);

    const bool lbSimPaused = (lUpdateSet & 1u) != 0;   // DWARF .cpp:2063

    // X360 only (0x8274A9A4..0x8274AA4C): follow the replay flag, then play the recorded frame back.
    const bool lbReplayPlayback = ((lUpdateSet >> 8) & 1u) != 0;   // FLAG: name inferred
    if (lbReplayPlayback != mbReplayPlayback)
    {
        if (lbReplayPlayback)
        {
            EnterReplay();
        }
        else
        {
            LeaveReplay();
        }
    }
    mbReplayPlayback = lbReplayPlayback;
    mTrafficEntitySerialiser.CheckStaticLayoutCleared();
    if (mTrafficEntitySerialiser.IsPlaying() && !mTrafficEntitySerialiser.SkipModuleSerialise())
    {
        mTrafficEntitySerialiser.Read(0);
    }
    UpdateSerialiser();

    lpOutput->LockForWrite();
    lpInput->LockForRead();

    muNumTrafficInsertionsThisFrame = 0;

    if (mbHullSyncDivergence)
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.Get2dRender().Draw2DText(KAC_HULL_SYNC_ERROR_TEXT, K_HULL_SYNC_ERROR_TEXT_POS,
                                                 KF_HULL_SYNC_ERROR_TEXT_SIZE, KU_HULL_SYNC_ERROR_TEXT_COLOUR);
    }

    GenerateSympatheticCrasherOutput(lpInput, lpOutput);
    GenerateNearMissOutput(lpInput, lpOutput);
    GeneratePotentialLeapedAndStompedCarsOutput(lpInput, lpOutput);
    GenerateNearbyParkedTrafficOutput(lpInput, lpOutput);
    ManageTriggers(lpOutput);

    switch (meState)
    {
    case E_STATE_RUNNING:
        HandleIncomingNetworkData(lpInput);

        if (!IsPaused() && !lbSimPaused)
        {
            UpdateTimers(lpInput);
            UpdateCrashSlider();
            KillDyingVehicleEntities(lpOutput);
            CreateNewVehicleEntities(lpOutput);
            UpdateCollidableVehicles(lpInput, lpOutput);
            GenerateCrashedVehicleEvents(lpOutput);
        }
        else
        {
            // A paused frame steps nothing (0x8274AC28..0x8274AC70).
            mfSimTimeStep           = 0.0f;
            mfSimTimeStepMultiplier = 0.0f;
            mfSimTimeStepVec        = 0.0f;
            GenerateCrashedVehicleEvents(lpOutput);
        }
        break;

    case E_STATE_STARTING_UP:
        if (!mbDEBUGTurnTrafficOff)
        {
            switch (meStartingUpState)
            {
            case E_STARTINGUPSTATE_WAITING_FOR_PLAYER:
                // With no traffic asked for there is no player to wait for.
                if (!(mfTrafficAmountScale > 0.0f)
                    || lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
                {
                    meStartingUpState = E_STARTINGUPSTATE_POPULATING;
                }
                break;

            case E_STARTINGUPSTATE_POPULATING:
                break;

            case E_STARTINGUPSTATE_WAITING_FOR_STREAMING:
                break;

            default:
                CGS_FAIL_AT("Invalid starting up state", CGS_ARTIST_FILE, 2118);
                break;
            }
        }
        break;

    case E_STATE_TEARING_DOWN:
        switch (meTearingDownState)
        {
        case E_TEARINGDOWNSTATE_WIPING:
            break;

        case E_TEARINGDOWNSTATE_FLUSHING:
            KillDyingVehicleEntities(lpOutput);
            break;

        case E_TEARINGDOWNSTATE_WAITING_TO_RESET:
            break;

        default:
            CGS_FAIL_AT("Invalid tearing down state", CGS_ARTIST_FILE, 2146);
            break;
        }
        break;

    default:
        CGS_FAIL_AT("Invalid state in traffic system", CGS_ARTIST_FILE, 2153);
        break;
    }

    // Hand the event start's traffic lights back once the delay has run (0x8274AD04..0x8274AD40).
    if (mbEnsureTrafficLightDelay)
    {
        mfTrafficLightChangeBackDelay += mfSimTimeStep;
        if (mfTrafficLightChangeBackDelay > KF_TRAFFIC_LIGHT_DELAY)
        {
            mbEnsureTrafficLightDelay = false;
        }
    }

    // Traffic deformation is only skinned while the player's own car crashes (0x8274AD44..0x8274ADCC).
    if (lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive() == true
        && lpInput->GetActiveRaceCarOutputInterface()->GetPlayerRaceCarState()->mbCrashing)
    {
        mbAllowTrafficDeformationSkinning = true;
    }
    else
    {
        mbAllowTrafficDeformationSkinning = false;
    }

    lpOutput->UnlockForWrite();
    lpInput->UnlockForRead();

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PreSceneUpdate);
}

// The update-set bit that says the simulation is paused this frame. Was mirrored here as a
// file-scope `static const`; issue #20 folded this TU into BrnTrafficEntityModule.cpp, where
// that mirror became AMBIGUOUS against the same constant in the module's anonymous namespace
// (wQ7_01's copy, which carries the console attestation: `clrlwi r29,r29,31` on the r8
// parameter at 0x8274C6C0). Same value, same type -- the attested one is used from here on.

void TrafficEntityModule::PostSceneUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                           CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                           BrnTrafficIO::InputBuffer_PostScene*  lpInput,
                                           BrnTrafficIO::OutputBuffer_PostScene* lpOutput,
                                           BrnUpdateSet lUpdateSet )
{
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_PostSceneUpdate );

    // ARTIST narrows the update set's pause bit right after StartMonitor (0x8274AE30), ahead of both locks.
    const bool lbSimPaused = ( ( lUpdateSet & KU_UPDATESET_SIM_PAUSED ) != 0 );

    // Write-lock the OUTPUT first, then read-lock the INPUT (same order as PrePhysicsUpdate).
    lpOutput->LockForWrite();
    lpInput->LockForRead();

    // Three republishes out of the race-car -> traffic interface, unconditional and BEFORE the
    // state ladder. The first two are single-BYTE stores of bit 0 and bit 1 of the interface's
    // one flags word; the third is a single-precision float copy.
    {
        // DWARF's call list for PostSceneUpdate names GetRaceCarToTrafficInterface three times and no
        // local holds its result: each read calls the accessor (ARTIST 0x8274AE38, 0x8274AE64, 0x8274AE84).
        typedef BrnWorld::RaceCarEntityModuleIO::RaceCarToTrafficInterface RaceCarToTrafficInterface;

        mbPlayerIsPowerParking =
            lpInput->GetRaceCarToTrafficInterface()->IsFlagSet( RaceCarToTrafficInterface::E_FLAG_PLAYER_IS_POWER_PARKING );
        mbShowtimePlayerOnGround =
            lpInput->GetRaceCarToTrafficInterface()->IsFlagSet( RaceCarToTrafficInterface::E_FLAG_PLAYER_IS_IN_SHOWTIME_ON_GROUND );
        mfShowtimeTrafficDensityScale = lpInput->GetRaceCarToTrafficInterface()->GetShowtimeTrafficDensityScale();
    }

    switch ( meState )
    {
    case E_STATE_STARTING_UP:
        // Nothing runs while starting up; the arm exists only to validate meStartingUpState.
        switch ( meStartingUpState )
        {
        case E_STARTINGUPSTATE_WAITING_FOR_PLAYER:
            break;
        case E_STARTINGUPSTATE_POPULATING:
            break;
        case E_STARTINGUPSTATE_WAITING_FOR_STREAMING:
            break;
        default:
            CGS_FAIL_AT( "Invalid starting up state" , KAC_ARTIST_ASSERT_SOURCE, 2274);
            break;
        }
        break;

    case E_STATE_RUNNING:
        if ( lbSimPaused )
        {
            // A paused frame runs the crashed-vehicle clean-up and nothing else -- the SAME
            // call the tearing-down arm makes (the console folds the two into one tail).
            CleanUpCrashedVehicles( lpInput );
        }
        else
        {
            PostNearbyTrafficSceneQueryRequest( lpInput, lpOutput );
            CleanUpCrashedVehicles( lpInput );
            if ( mbIsOnlineGameMode )
            {
                HandleCrashingNetworkTraffic( lpInput );
            }
            ConvertSceneResultsToTrafficDataForAI( lpOutput );
            AIPostSceneQueryRequests( lpInput, lpOutput );
        }
        break;

    case E_STATE_TEARING_DOWN:
        switch ( meTearingDownState )
        {
        case E_TEARINGDOWNSTATE_WIPING:
            break;
        case E_TEARINGDOWNSTATE_WAITING_TO_RESET:
            break;
        case E_TEARINGDOWNSTATE_FLUSHING:
            CleanUpCrashedVehicles( lpInput );
            break;
        default:
            CGS_FAIL_AT( "Invalid tearing down state", KAC_ARTIST_ASSERT_SOURCE, 2303 );   // ARTIST 0x8274AEEC li r5,0x8FF
            break;
        }
        break;

    default:
        CGS_FAIL_AT( "Invalid state in traffic system", KAC_ARTIST_ASSERT_SOURCE, 2312 );   // ARTIST 0x8274AEB8 li r5,0x908
        break;
    }

    // Unlock order here is WRITE then READ -- the reverse of the lock order, and the reverse
    // of what the trigger module's post-scene stage does. Store-for-store from the image.
    lpOutput->UnlockForWrite();
    lpInput->UnlockForRead();

    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_PostSceneUpdate );
}

    // @0x8271DD30 (96). DWARF :1578. The LegacySrc reference spells this body verbatim
    // (BrnTrafficEntityModule.cpp:1410) and the asm agrees statement for statement.
    void TrafficEntityModule::CalculateInitialPhysicalState(
        const Vehicle* lpInVehicle,
        Matrix44Affine lVehicleTransform,
        Vector3& lOutInitialVelocity,
        Vector3& lOutAngularVelocity,
        u8* lpuOutAttribsId,
        Matrix44Affine& lOutTransform) const
    {
        lOutInitialVelocity = lpInVehicle->GetSpeed() * lVehicleTransform.At();
        lOutAngularVelocity = Vector3(0.0f, 0.0f, 0.0f);
        *lpuOutAttribsId = 0;

        const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpInVehicle->GetVehicleType());

        // SIGN: the read-back (HandleExternalResponses) applies Negate(mBBoxOffset); adding here and subtracting there is
        // the round trip.
        Matrix44Affine lBBoxTranslate = rw::math::vpu::Matrix44AffineFromTranslation(lpVehicleTypeRuntime->GetBBoxOffset());
        lOutTransform = lBBoxTranslate * lVehicleTransform;
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::SendPhysicalRequests  @ 0x8274C510 (96)   DWARF :1569
//
// PrePhysicsUpdate's RUNNING arm. Drains each UpdateVehicles job's PhysicalRequestInfoList
// into SafeRequestMakeVehiclePhysical, then clears the list.
//
// Register split from the prologue (0x8274C51C..0x8274C524): r3 this, r4 lpOutput,
// r5 lpCreatedBodies. Hex-Rays LOSES r5 and renders the seventh argument of the inner call as
// `*v7`; the asm is unambiguous -- 0x8274C618 `mr r10, r24` with r24 == r5.
//
// The inner call's argument build is 0x8274C608..0x8274C644:
//   r4 lhz   var_70+0 == PhysicalRequestInfo::muVehicle (u16, zero-extended)
//   r5 extsb var_70+2 == PhysicalRequestInfo::miReason  (s8,  SIGN-extended)
//   r6 lwz   var_70+4 == PhysicalRequestInfo::mTargetEntityId
//   r7 = 2 (E_TRAFFIC_TYPE_PHYSICAL)   r8 = 2 (eCrashTrafficType_Spontaneous)
//   r9 = lpOutput                      r10 = lpCreatedBodies
// ----------------------------------------------------------------------------
void TrafficEntityModule::SendPhysicalRequests(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                              TotalTrafficBitArray* lpCreatedBodies)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 2369);   // 0x8274C530, BrnTrafficEntityModule.cpp:2369

    // 0x8274C550 `lwz 0x2A00` == muNumUpdateVehiclesJobs; the entry guard is signed (`ble`),
    // the loop-back unsigned (`cmplw`). No clamp against the host array extent, matching the
    // producer side in _wT2_04.cpp (muNumUpdateVehiclesJobs is only ever set to KU_MAX_JOBS).
    for (u32 luJob = 0; luJob < muNumUpdateVehiclesJobs; ++luJob)
    {
        // GetLength() re-evaluated per iteration, exactly as the console re-loads the count
        // word (0x8274C5B4 / 0x8274C5D8) and re-fires the CgsArray.h:336 assert.
        for (u32 luCommand = 0;
             luCommand < maJobs[luJob].GetNewPhysicalRequests()->GetLength(); ++luCommand)
        {
            PhysicalRequestInfo lInfo = maJobs[luJob].GetNewPhysicalRequests()->GetItem(luCommand);

            SafeRequestMakeVehiclePhysical(lInfo.muVehicle,
                                           static_cast<PhysicalReason>(lInfo.miReason),
                                           lInfo.mTargetEntityId,
                                           BrnPhysics::Vehicle::E_TRAFFIC_TYPE_PHYSICAL,
                                           BrnPhysics::Vehicle::eCrashTrafficType_Spontaneous,
                                           lpOutput,
                                           lpCreatedBodies);
        }

        maJobs[luJob].GetNewPhysicalRequests()->Clear();   // ARTIST8274C670
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SafeRequestMakeVehiclePhysical  @ 0x8274AFD0 (234)  DWARF :1572
//
// Every reason a promotion request is refused, in console order. Hex-Rays prints "local
// variable allocation has failed" on this one, so the whole body is read off the asm.
// Prologue 0x8274AFDC..0x8274AFFC: r3 this, r4 luVehicle, r5 leReason, r6 lTargetEntityId,
// r7 leTrafficType, r8 leCrashType, r9 lpOutput, r10 lpCreatedBodies.
// ----------------------------------------------------------------------------
void TrafficEntityModule::SafeRequestMakeVehiclePhysical(
        u32 luVehicle,
        PhysicalReason leReason,
        CgsSceneManager::EntityId lTargetEntityId,
        BrnPhysics::Vehicle::ETrafficType leTrafficType,
        BrnPhysics::Vehicle::eCrashTrafficType leCrashType,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
        TotalTrafficBitArray* lpMadePhysical)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", KAC_ARTIST_ASSERT_SOURCE, 2434);                 // 0x8274B00C, .cpp:2434
    CGS_ASSERT_AT(lpMadePhysical != 0, "lpCreatedBodies", KAC_ARTIST_ASSERT_SOURCE, 2435);    // 0x8274B030, .cpp:2435

    // 0x8274B04C `lbzx r11, r27, 0x725E8` -- mbTrafficIsHidden (DWARF :789; its neighbour
    // mfJunctionFUP :785 is the header's attested +0x725E0). Hidden traffic never promotes.
    if (mbTrafficIsHidden)
    {
        return;
    }

    // 0x8274B060..0x8274B144 -- the inlined BitArray<601>::IsBitSet with its streamed bounds
    // message ("invalid index : " << luVehicle << " < " << 600).
    if (lpMadePhysical->IsBitSet(luVehicle))
    {
        return;
    }

    Vehicle* lpVehicle = GetVehicle(luVehicle);

    // 0x8274B158..0x8274B17C: one `lbz 5(vehicle)` (mxFlags) tested three ways -- bit0 ALIVE
    // and bit1 HASENTITY must be set, bit3 PHYSICAL must be clear.
    if (!lpVehicle->IsAlive() || !lpVehicle->HasEntity() || lpVehicle->IsPhysical())
    {
        return;
    }

    // 0x8274B184 `cmpwi r3, -1`. GetPhysicalReason is SIGN-extended at its source
    // (0x82705540 lbz + extsb), so == -1 IS correct here. Never copy this idiom to
    // GetPhysicalPartsIndex / GetCurrentManoeuvrePhase, which are zero-extended.
    if (lpVehicle->GetPhysicalReason() != E_PHYSICALREASON_INVALID)
    {
        return;
    }

    // ARTIST 0x8274B18C..B2B0: a pair needs two slots; a single needs one. The single-vehicle arm
    // (GetFirstZeroBit, 0x8274B198..0x8274B204) is laid out first and `bne 0x8274B208` (0x8274B194)
    // skips to the pair arm (CountSetBits).
    if (lpVehicle->GetOtherHalfIndex() == KU_INVALID_VEHICLE)
    {
        if (maTrafficPhysicsInfoListBits.GetFirstZeroBit() < 0)
            return;
    }
    else
    {
        u32 luVehiclesUsed = maTrafficPhysicsInfoListBits.CountSetBits();
        if (luVehiclesUsed + 2 > KU_MAX_PHYSICAL_TRAFFIC_VEHICLES)
            return;
    }

    MakeVehiclePhysical(luVehicle, lpOutput, lpMadePhysical, lTargetEntityId,
                        leTrafficType, leCrashType);

    lpVehicle->SetPhysicalReason(leReason);   // 0x8274B2DC

    if (leReason == E_PHYSICALREASON_SYMPATHETIC_CRASHING)     // 0x8274B2E0 cmpwi r25, 3
    {
        lpVehicle->SetSympatheticCrashTarget(lTargetEntityId); // 0x8274B2F0

        // GATE DELETED 2026-08-29 (traffic-crash wave). Its blocker -- "Vehicle exposes no
        // setter for either member" -- was STALE: BrnTrafficVehicle.h has carried
        // SetSympCrashTime / SetSympCrashState since the Vehicle wave, and the sibling seed in
        // UpdateExtremeSwerving (_wT3_02.cpp, @0x8273EA84) has been calling both all along.
        // ⛔ CORRECTED 2026-08-29 (traffic-crash wave 2). This note used to say "meSympCrashState
        // is the ONLY field Vehicle::IsSympatheticallyCrashing() reads". IT IS NOT: that
        // predicate @0x82704B18 reads miPhysicalReason (+0x39) == 3, exactly like its twins
        // IsExtremeSwerving (== 4) and IsNormalPhysical (== 5) -- read out of the image, see the
        // banner on Vehicle::IsSympatheticallyCrashing in BrnTrafficVehicle.cpp.
        // ⭐ WHAT THE GATE ACTUALLY COST: the seed below is the ONLY thing that gives a car
        // promoted for reason 3 a VALID meSympCrashState. With it skipped the car still entered
        // UpdateSympatheticCrashing (reason 3 alone is the ticket), switched on
        // E_SYMPATHETIC_NONE(0), and fell into the console's `default:` arm -- "Invalid
        // sympathetic crashing state." every frame, with no steering and no commit. The arm was
        // reachable and useless, not unreachable.
        //
        // 0x8274B2F4..0x8274B36C, instruction for instruction: ONE mEffectRand LCG step
        // (`ld/std 0x1380(this)` -- +0x1380 is mEffectRand's seed, NOT mRand's +0x1350; the old
        // note named the wrong generator), the draw reduced mod 101 by the 0x446F8657
        // magic-multiply reciprocal, `stfs flt_82001CC0(0.0f), 0x4C(veh)` unconditionally, then
        // `< 50` picks ACCELERATE(2) and `>= 50` stores r30, which `li r30, 1` at 0x8274B114
        // pins as HEADON(1).
        s32 liRand = static_cast<s32>(mEffectRand.RandomUInt() % KU_SYMP_CRASH_PERCENT_MODULUS);
        if (liRand < KI_SYMP_CRASH_ACCELERATE_PERCENT)
        {
            lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_ACCELERATE);
        }
        else
        {
            lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_HEADON);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::MakeVehiclePhysical  @ 0x82747200 (162)   DWARF :1575
//
// Six baked asserts, then the two halves of "this car is now a physics body": post the spawn
// event, and record the world-side physics slot.
// Prologue 0x82747210..0x8274722C: r3 this, r4 luVehicle, r5 lpOutput, r6 lpCreatedBodies,
// r7 lTargetEntityId, r8 leTrafficType, r9 leCrashType.
// ----------------------------------------------------------------------------
void TrafficEntityModule::MakeVehiclePhysical(
        u32 luVehicle,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
        TotalTrafficBitArray* lpMadePhysical,
        CgsSceneManager::EntityId lTargetEntityId,
        BrnPhysics::Vehicle::ETrafficType leTrafficType,
        BrnPhysics::Vehicle::eCrashTrafficType leCrashType)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 2522);                 // 0x8274723C, .cpp:2522
    CGS_ASSERT_AT(lpMadePhysical != 0, "lpCreatedBodies", CGS_ARTIST_FILE, 2523);    // 0x82747260, .cpp:2523

    // 0x827472AC: MakeTrafficEntityId inlined (its CgsEntityId.h:116 bound assert is baked).
    CGS_ASSERT_AT(static_cast<u32>(MakeTrafficEntityId(luVehicle)) != static_cast<u32>(lTargetEntityId),
               "MakeTrafficEntityId( luVehicle ) != lCauserEntityId", CGS_ARTIST_FILE, 2524);   // .cpp:2524

    // 0x82747308 / 0x8274735C: the SAME mxFlags byte read twice, once per assert, each with
    // its own inlined GetVehicle bound assert (BrnTrafficEntityModule.h:2459).
    CGS_ASSERT_AT(GetVehicle(luVehicle)->IsAlive(),
               "GetVehicle( luVehicle )->IsAlive()", CGS_ARTIST_FILE, 2525);                    // .cpp:2525
    CGS_ASSERT_AT(!GetVehicle(luVehicle)->IsPhysical(),
               "!GetVehicle( luVehicle )->IsPhysical()", CGS_ARTIST_FILE, 2526);                // .cpp:2526

    // 0x8274738C: the export symbol `OutputBuffer_PrePhysics::G...` is truncated; it is
    // GetVehicleInputInterface (BrnTrafficEntityModuleIO.h:795).
    AddVehicleToPhysics(luVehicle, lTargetEntityId, lpOutput->GetVehicleInputInterface(),
                        leTrafficType, lpMadePhysical);

    // 0x827473AC re-fires the MakeTrafficEntityId bound assert: the id is built a second time.
    // f1/f2 are both flt_82001CC0 == 0.0f.
    RecordTrafficVehicleIsPhysical(luVehicle, MakeTrafficEntityId(luVehicle), lTargetEntityId,
                                   leCrashType, 0.0f, 0.0f);

    // ARTIST 0x82747414..78 records the other half after the requested vehicle.
    Vehicle* lpVehicle = GetVehicle(luVehicle);
    if (lpVehicle->GetOtherHalfIndex() != KU_INVALID_VEHICLE)
    {
        const u32 luOther = lpVehicle->IsOfTrailerSpecies()
            ? lpVehicle->GetCabIndex() : lpVehicle->GetTrailerIndex();
        RecordTrafficVehicleIsPhysical(luOther, MakeTrafficEntityId(luOther), lTargetEntityId,
                                       leCrashType, 0.0f, 0.0f);
    }
}

// ============================================================================
// BrnTraffic::TrafficEntityModule::PrePhysicsUpdate  @ 0x8274C690  (120 insns)  PARTIAL
//
// Every console leg is real except eight, which have no body and no declaration in the tree.
// Each is a named one-shot gate at its console position inside this body, never a call to a
// declared-but-bodyless member: `cl /c` cannot see an unresolved external, so the declaration
// alone would turn a green gate into a broken link.
//
// Parameters, from the prologue 0x8274C69C..0x8274C6B0: r3 this, r4/r5 the two IOBufferStacks
// (never touched), r6 lpInput, r7 lpOutput, r8 lUpdateSet with `clrlwi r29,r29,31` applied
// immediately.
//
// SIGNATURE DIVERGENCE: the console's declaration (:1094) spells the third parameter const. The
// committed declaration is non-const and must stay so, since const changes the mangled name and
// orphans the caller (BrnWorldModule.cpp). Const is honoured
// internally: HandlePropModuleRequests takes the const pointer, which is also what picks the
// const/read-lock GetPropToTrafficInterface @0x827113B8 the console calls.
//
// UNLOCK ORDER: the console releases WRITE first, then READ (0x8274C854 / 0x8274C85C), the
// opposite of PropEntityModule::PrePhysicsUpdate. Do not "fix" it.
//
// The perfmon handle is unseated on this build and that is safe: PerfMonCpu::StartMonitor is
// `if (!IsValidHandle(h)) return;` with no assert (CgsPerfMonCpu.cpp:119).
// ============================================================================
void TrafficEntityModule::PrePhysicsUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                            CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                            BrnTrafficIO::InputBuffer_PrePhysics*  lpInput,
                                            BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                            BrnUpdateSet lUpdateSet )
{
    // 0x8274C6B4 `lwz r3,0(r27)` with r27 == this + 0x729FC.
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_PrePhysicsUpdate );

    // 0x8274C6C0 `clrlwi r29,r29,31`, before the locks -- the local the DWARF names lbSimPaused (:2641).
    const bool lbSimPaused = ( ( lUpdateSet & KU_UPDATESET_SIM_PAUSED ) != 0 );

    // 0x8274C6C4 / 0x8274C6CC -- write lock the OUTPUT, then read lock the INPUT.
    lpOutput->LockForWrite();
    lpInput->LockForRead();

    // 0x8274C6E0 republishes mbPlayingShowtimeMode (DWARF :716) into the output buffer's
    // mbPlayingShowtime (console +0x24720, BrnTrafficEntityModuleIO.h:795). Both ends by name.
    lpOutput->SetPlayingShowtime( mbPlayingShowtimeMode );

    // 0x8274C6E8. The console emits an unsigned three-way ladder, i.e. cases 0/1/2 with an
    // asserting default. E_STATE_INVALID (-1) lands in the default arm, comparing >= 3
    // unsigned.
    switch ( meState )
    {
    case E_STATE_STARTING_UP:
        // 0x8274C818: nothing runs while starting up; the arm exists only to validate
        // meStartingUpState (DWARF :608). Cases 0/1/2 are empty; the default asserts.
        switch ( meStartingUpState )
        {
        // Three separate empty arms: ARTIST tests 0, 1 and < 3 one by one (0x8274C81C..0x8274C82C)
        // where one shared label compiles to a single range test.
        case E_STARTINGUPSTATE_WAITING_FOR_PLAYER:
            break;
        case E_STARTINGUPSTATE_POPULATING:
            break;
        case E_STARTINGUPSTATE_WAITING_FOR_STREAMING:
            break;
        default:
            CGS_FAIL_AT( "Invalid starting up state" , KAC_ARTIST_ASSERT_SOURCE, 2669);   // baked line 0xA6D == 2669
            break;
        }
        break;

    case E_STATE_RUNNING:
        // 0x8274C760: the running arm first, the paused clean-up placed after it (0x8274C80C).
        if ( !lbSimPaused )
        {
            HandlePropModuleRequests( lpInput, lpOutput );   // 0x8274C778

            // 0x8274C77C..0x8274C794: ten 64-bit zero stores over the 80-byte stack local
            // (601 bits -> 10 bit fields -> 80 bytes, CgsBitArray.h:23). DWARF names it
            // lCreatedBodies (:2661).
            // RETYPED: spelled through TrafficEntityModule::TotalTrafficBitArray
            // (BitArray<KU_MAX_TOTAL_TRAFFIC>, the ship's 600) so it matches the parameter type
            // of SendPhysicalRequests below. Same 10 bit fields, same 80 bytes; the DWARF's 601
            // is the off-by-one it also carries on the index map.
            TotalTrafficBitArray lCreatedBodies;
            lCreatedBodies.UnSetAll();

            // UN-GATED: BuildPotentialCollisionList @0x8274B378 is BODIED
            // (_wT4_02.cpp). 0x8274C7A4, the FIRST leg of this arm -- it walks the scene's raw
            // overlap-pair list and promotes every non-physical traffic half to a physics body
            // BEFORE the driver inputs are generated, so a car the player is about to hit
            // already owns a slot when contact generation runs. Mount _wT4_02.cpp in
            // tools/build/build_game_exe.bat or this call is an LNK2019 at exe link.
            BuildPotentialCollisionList( lpInput, lpOutput, &lCreatedBodies );

            // 0x8274C7B0 -- UN-GATED. The note that stood here said "no export dumped"; that
            // was FALSE, the per-function export exists with 1365 asm lines
            // (.ida-exports/BURNOUT_X360_ARTIST.XEX/0x82745218.json) and the body is now in
            // _wT5_01.cpp. It is the ONLY writer of mfJunctionFUP, so with it gated
            // NeedToTakeActionAgainstJunctionFUP() was constant false and BOTH the traffic
            // avoid arm (UpdateParams_TryAvoidCrashing) and SpawnNewTraffic's jam brake were
            // unreachable. Mount _wT5_01.cpp in tools/build/build_game_exe.bat or this call is
            // an LNK2019 at exe link.
            UpdateJunctionFUP();

            // 0x8274C7BC -- LIVE (cluster C3 owns the body).
            GenerateDriverInputs( lpOutput );

            // 0x8274C7CC -- LIVE (cluster C1, _wT3_01.cpp). lCreatedBodies stops
            // being write-only here: it is this leg's OUT parameter.
            SendPhysicalRequests( lpOutput, &lCreatedBodies );

            // 0x8274C7D0..0x8274C7DC -- LIVE (G59-D2, 2026-09-24). Drains the cab/trailer
            // other-half queue; its one producer (HandleExternalResponses' articulated arm) is
            // still parked, so the queue is empty on this build and this is a faithful no-op.
            SendEmergencyCrashEvents( lpOutput, &lCreatedBodies );

            // 0x8274C7E0..0x8274C7EC -- LIVE (G59-D3, 2026-09-24). Promotes the traffic a remote
            // player crashed. Its producer (HandleCrashingNetworkTraffic) only runs online and is
            // fed by the crash module's network arm, which is parked on PC, so offline the list is
            // empty and this is a faithful no-op.
            CreateBodiesForCrashingNetworkTraffic( lpOutput, &lCreatedBodies );
            // LANDED (was a gate) -- body in _wT3_02.cpp. THIS is the leg
            // that turns the module's maNewRemovedVehicles into physics RemoveTrafficEvents,
            // i.e. the only thing that ever frees a slot in the 20-car physical pool.
            CleanUpCrashedVehiclePhysics( lpOutput );

            // 0x8274C7FC..0x8274C804 `mr r4,r28 (lpInput) ; mr r3,r31 ; bl` -- LANDED (L6 AIDRIVE,
            // 2026-09-27; was a LogMissingLeg park whose "no export dumped" note was stale: the
            // export is 0x82728400.json). The last leg of the running arm: last post-scene's AI
            // frustum-query answers become maStoredAITrafficData, the ONLY source of the traffic
            // entities ConvertSceneResultsToTrafficDataForAI publishes to the AI. With it parked every
            // rival's avoidance list held race cars only, and the steering fan's AvoidTraffic /
            // AvoidOncomingTraffic rows (kfBias -100 / -400) never saw a traffic car.
            StoreAISceneResultsForNextFrame( lpInput );
        }
        else
        {
            // 0x8274C80C: a paused frame runs the crashed-vehicle clean-up and nothing else.
            CleanUpCrashedVehiclePhysics( lpOutput );
        }
        break;

    case E_STATE_TEARING_DOWN:
        // 0x8274C71C: validate meTearingDownState (DWARF :611) and, in the FLUSHING phase
        // only, run the crashed-vehicle clean-up.
        switch ( meTearingDownState )
        {
        case E_TEARINGDOWNSTATE_WIPING:
            break;
        case E_TEARINGDOWNSTATE_FLUSHING:
        {
            // 0x8274C750. LANDED (was a gate) -- body in _wT3_02.cpp.
            CleanUpCrashedVehiclePhysics( lpOutput );
            break;
        }
        case E_TEARINGDOWNSTATE_WAITING_TO_RESET:
            break;
        default:
            CGS_FAIL_AT( "Invalid tearing down state", KAC_ARTIST_ASSERT_SOURCE, 2698 );
            break;
        }
        break;

    default:
        // 0x8274C700.
        CGS_FAIL_AT( "Invalid state in traffic system", KAC_ARTIST_ASSERT_SOURCE, 2707 );
        break;
    }

    // 0x8274C854 then 0x8274C85C -- WRITE released first (see the banner).
    lpOutput->UnlockForWrite();
    lpInput->UnlockForRead();

    // 0x8274C860 `lwz r3,0(r27)`.
    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_PrePhysicsUpdate );
}

void TrafficEntityModule::PostPhysicsUpdate(CgsModule::IOBufferStack* lpInputBufferStack,
                                            CgsModule::IOBufferStack* lpOutputBufferStack,
                                            BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                            BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput,
                                            BrnUpdateSet lUpdateSet)
{
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate);
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate_Pre0);

    const bool lbSimPaused = (lUpdateSet & 1u) != 0;   // DWARF .cpp:2791; 0x8274E710 `clrlwi r27, r30, 31`

    lpOutput->LockForWrite();
    lpInput->LockForRead();

    UpdateDEBUG();
    HandleExternalRequests(lpInput, lpOutput);
    UpdateStreaming(lpOutput);

    // Answer a WaitForStreamingAction once the streamer is idle (0x8274E758..0x8274E794).
    if (mbWaitingForStreaming && mStreamer.AreAllAssetsLoaded())
    {
        mbWaitingForStreaming = false;
        BrnGameState::GameStateModuleIO::StreamingCompleteEvent lEvent;
        lEvent.meModule = BrnGameState::GameStateModuleIO::StreamingCompleteEvent::E_MODULE_TRAFFIC_ENTITY;
        lpOutput->GetGameEventQueue()->AddGameEvent(lEvent);
    }

    UpdateDensity(lpInput);

    if (mbDEBUGTurnTrafficOff && meState == E_STATE_RUNNING && !IsPaused())
    {
        EnterTearingDownState();
    }

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PostPhysicsUpdate_Pre0);

    switch (meState)
    {
    case E_STATE_RUNNING:
        CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate_Pre1);

        HandleRecycledTraffic(lpInput->GetVehicleManagerOutputInterface()->GetRemovedTrafficEventQueue());
        HandleExternalResponses(lpInput);
        HandleResetRaceCarEvents(lpInput);
        HandleContactPoints(lpInput);
        ProcessDeformationData(lpInput->GetDeformationOutputInterfaceForEntityModules());

        CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PostPhysicsUpdate_Pre1);

        if (!IsPaused() && !lbSimPaused)
        {
            if (IsDecisionFrame())
            {
                UpdateDecisionFrame(lpInput, lpOutput);
            }
            else
            {
                UpdateNonDecisionFrame(lpInput, lpOutput);
            }

            CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate_Post0);

            GenerateSceneUpdateEvents(lpOutput);

            // One simulation frame of the coronas and bulb warmth.
            mTrafficLightManager.Update(mfSimTimeStep);
        }
        else
        {
            CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate_Post0);
        }

        ProcessNearbyTrafficSceneQueryResults(lpInput, lpOutput);

        GenerateRemovedVehicleEvents(lpOutput->GetCrashTrafficInputInterface());
        GenerateSlamRecoveryEvents(lpOutput->GetCrashTrafficInputInterface());
        GenerateVehicleCrashedEvents(lpOutput);

        // The vehicle bit sets the crash module reads back (0x8274EB64..0x8274EBE8).
        lpOutput->GetCrashTrafficInputInterface()->SetRenderingBits(&mVehicleSoaData.mVehiclesRenderedLastFrame);
        lpOutput->GetCrashTrafficInputInterface()->SetFarFromCameraBits(&mVehicleSoaData.mPhysicalVehiclesFarFromPlayer);
        lpOutput->GetCrashTrafficInputInterface()->SetPhysicalBits(&mVehicleSoaData.mPhysicalVehicles);

        CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PostPhysicsUpdate_Post0);
        break;

    case E_STATE_STARTING_UP:
        switch (meStartingUpState)
        {
        case E_STARTINGUPSTATE_WAITING_FOR_PLAYER:
            // PreSceneUpdate moves this one on.
            break;

        case E_STARTINGUPSTATE_POPULATING:
        {
            ActiveHullSet lNewActiveHulls;
            ActiveHullSet lOldActiveHulls;
            RecalculateActiveHulls(lpInput, lpOutput, &lNewActiveHulls, &lOldActiveHulls);
            CGS_ASSERT_AT(lOldActiveHulls.GetLength() == 0, "lOldActiveHulls.GetLength() == 0", CGS_ARTIST_FILE, 2876);

            if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID || mbAllowDivergentBehaviour)
            {
                SpawnNewTraffic(&lNewActiveHulls);

                if (mbAllowDivergentBehaviour)
                {
                    UpdateVehicles_CreateNewVehicles(lpInput);
                    StaticVehicles_CreateNewVehicles(lpInput);
                }

                UpdateStreaming(lpOutput);
                UpdateParams_DoTimeSlicedLogic(0, KU_MAX_PARAMS, lpInput->GetActiveRaceCarOutputInterface());

                meStartingUpState = E_STARTINGUPSTATE_WAITING_FOR_STREAMING;
            }
            break;
        }

        case E_STARTINGUPSTATE_WAITING_FOR_STREAMING:
            if (!mbAllowDivergentBehaviour || mbDEBUGTurnTrafficOff || mStreamer.AreAllAssetsLoaded())
            {
                EnterRunningState();

                if (mbWaitingForStreaming && mStreamer.AreAllAssetsLoaded())
                {
                    mbWaitingForStreaming = false;
                    BrnGameState::GameStateModuleIO::StreamingCompleteEvent lEvent;
                    lEvent.meModule = BrnGameState::GameStateModuleIO::StreamingCompleteEvent::E_MODULE_TRAFFIC_ENTITY;
                    lpOutput->GetGameEventQueue()->AddGameEvent(lEvent);
                }
            }
            break;

        default:
            CGS_FAIL_AT("Invalid starting up state", CGS_ARTIST_FILE, 2934);
            break;
        }
        break;

    case E_STATE_TEARING_DOWN:
        switch (meTearingDownState)
        {
        case E_TEARINGDOWNSTATE_WIPING:
            HandleRecycledTraffic(lpInput->GetVehicleManagerOutputInterface()->GetRemovedTrafficEventQueue());
            HandleExternalResponses(lpInput);
            ProcessDeformationData(lpInput->GetDeformationOutputInterfaceForEntityModules());

            for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
            {
                if (GetParam(luParam)->IsAlive())
                {
                    KillParam(luParam);
                }
            }
            for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
            {
                if (GetVehicle(luVehicle)->IsOrphan())
                {
                    RemoveVehicle(luVehicle);
                }
            }
            for (u32 luStaticVehicle = 0; luStaticVehicle < KU_MAX_STATIC_TRAFFIC; ++luStaticVehicle)
            {
                if (GetStaticVehicle(luStaticVehicle)->IsAlive())
                {
                    StaticVehicles_KillParam(luStaticVehicle);
                }
            }

            meTearingDownState = E_TEARINGDOWNSTATE_FLUSHING;
            // fall through (0x8274E9A8 runs on into 0x8274E9AC)

        case E_TEARINGDOWNSTATE_FLUSHING:
            GenerateRemovedVehicleEvents(lpOutput->GetCrashTrafficInputInterface());
            GenerateSlamRecoveryEvents(lpOutput->GetCrashTrafficInputInterface());

            if (!mbAllVehiclesDead)
            {
                break;
            }
            muNumFramesBeforeStateChange = 3;
            meTearingDownState = E_TEARINGDOWNSTATE_WAITING_TO_RESET;
            // fall through (0x8274E9F4 runs on into 0x8274E9F8)

        case E_TEARINGDOWNSTATE_WAITING_TO_RESET:
            if (muNumFramesBeforeStateChange != 0)
            {
                --muNumFramesBeforeStateChange;
            }
            else
            {
                Reset();
            }
            break;

        default:
            CGS_FAIL_AT("Invalid tearing down state", CGS_ARTIST_FILE, 3032);
            break;
        }
        break;

    default:
        CGS_FAIL_AT("Invalid state in traffic system", CGS_ARTIST_FILE, 3041);
        break;
    }

    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_PostPhysicsUpdate_Post1);

    // ARTIST asks the input buffer for the interface at every use (0x8274EDC0, 0x8274EDF0, 0x8274EE30, 0x8274EE5C).
    if (lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
    {
        meLocalPlayerIndex = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerActiveRaceCarIndex();
        mLocalPlayerPosition =
            lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(meLocalPlayerIndex)->mTransform.Pos();
        mLocalPlayerDirection =
            lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(meLocalPlayerIndex)->mTransform.At();
    }
    else
    {
        meLocalPlayerIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    }

    UpdateEventStarts();
    GenerateNetworkUpdateEvents(lpInput, lpOutput);
    ProcessTrafficTypeRequests(lpInput->GetVehicleManagerOutputInterface()->GetTrafficTypeRequestQueue(),
                               lpOutput->GetTrafficTypeResponseQueue());

    // X360 only: the replay serialiser (0x8274EEC8..0x8274EF3C).
    lpOutput->GetReplayRequestInterface()->RegisterSerialiser(&mTrafficEntitySerialiser);

    lpInput->UnlockForRead();
    lpOutput->UnlockForWrite();

    if (mTrafficEntitySerialiser.IsRecording() && !mTrafficEntitySerialiser.SkipModuleSerialise())
    {
        mTrafficEntitySerialiser.Write(0);
    }

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PostPhysicsUpdate_Post1);
    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_PostPhysicsUpdate);

    // UpdateParams only runs on decision frames, so its monitor says which kind of frame this was.
    CgsDev::PerfMonCpuMonitorData lTempUpdateParams;
    CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_UpdateParam, &lTempUpdateParams);
    if (lTempUpdateParams.mfCurrentValue > 0.0f)
    {
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_PostPhysicsUpdate, &mPostPhysPerfmonData_Decision);
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_UpdateParam, &mParamPerfmonData_Decision);
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_UpdateVehicle, &mVehiclePerfmonData_Decision);
    }
    else
    {
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_PostPhysicsUpdate, &mPostPhysPerfmonData_NonDecision);
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_UpdateParamNonDecision, &mParamPerfmonData_NonDecision);
        CgsDev::PerfMonCpu::GetMonitorData(miPerfMon_UpdateVehicle, &mVehiclePerfmonData_NonDecision);
    }
}

// ----------------------------------------------------------------------------------------
// TrafficEntityModule::ProcessDeformationData  @0x8271DEB0 (883 instructions)  -- COMPLETE
// ----------------------------------------------------------------------------------------
void TrafficEntityModule::ProcessDeformationData(
    const BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules* lpDefInterface )
{
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_ProcessDeformation );

    // One index walks the interface's three parallel tables: skin records, wheel states and locator records.
    s32 liNumModels = lpDefInterface->GetNumSkinnedModels();
    for ( s32 liIndex = 0; liIndex < liNumModels; ++liIndex )
    {
        const BrnPhysics::Deformation::SkinData* lpSkinData = &lpDefInterface->GetSkinData( liIndex );

        if ( lpSkinData->mEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luTrafficIndex = lpSkinData->mEntityId.GetEntityIndex();
            Vehicle* lpVehicle      = GetVehicle( luTrafficIndex );
            CGS_ASSERT_AT( lpVehicle != 0, "lpVehicle", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3145 );

            if ( lpVehicle->IsPhysical() )
            {
                s8 liPhysicalIndex = lpVehicle->GetPhysicalPartsIndex();
                CGS_ASSERT_STREAM_AT( liPhysicalIndex >= 0,
                                      "Traffic vehicle " << luTrafficIndex << " is physical but has no parts data", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3149 );
                CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                               "maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex )", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3150 );

                TrafficPhysicsInfo* lpPhysInfo = &maTrafficPhysicsInfoList[ liPhysicalIndex ];
                CGS_ASSERT_AT( lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3153 );

                Vector3 lMaxOffset = rw::math::vpu::GetVector3_Zero();
                for ( s32 liVecLoop = 0; liVecLoop < 128; ++liVecLoop )
                {
                    lpPhysInfo->maSkinningOffsets_Scratch[ liVecLoop ] =
                        static_cast<const Vector3Plus*>( lpSkinData->mpSkinOffsets_Scratch )[ liVecLoop ];
                    lMaxOffset = rw::math::vpu::Max( lMaxOffset, lpPhysInfo->maSkinningOffsets_Scratch[ liVecLoop ].GetVector3() );
                }

                if ( lpVehicle->IsAlive() )
                {
                    const VehicleTypeRuntime* lpVehicleRuntime = GetVehicleTypeRuntime( lpVehicle->GetVehicleType() );
                    CGS_ASSERT_AT( lpVehicleRuntime != 0, "lpVehicleRuntime", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3169 );

                    Vector3  lVehicleBBox            = lpVehicleRuntime->GetBBoxHalfSize() * rw::math::vpu::GetVecFloat_Two();
                    VecFloat lVehicleMaxWidthOffset  = lVehicleBBox.GetX() * KF_MAX_DEFORMATION_FOR_FATAL_WIDTH_PERC;
                    VecFloat lVehicleMaxLengthOffset = lVehicleBBox.GetZ() * KF_MAX_DEFORMATION_FOR_FATAL_LENGTH_PERC;

                    if ( lMaxOffset.GetX() >= lVehicleMaxWidthOffset || lMaxOffset.GetZ() >= lVehicleMaxLengthOffset )
                    {
                        lpPhysInfo->mbIsFatallyCrashing = true;
                    }
                }
            }
        }

        // The owner test is on the wheel states' base id, the index on the skin record's id (0x8271E344..0x8271E35C).
        if ( ( static_cast<u32>( lpDefInterface->GetBaseId( liIndex ) >> 32 ) >> 24 ) == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32 luTrafficIndex = lpSkinData->mEntityId.GetEntityIndex();
            if ( GetVehicle( luTrafficIndex )->IsPhysical() )
            {
                s8 liPhysicalIndex = GetVehicle( luTrafficIndex )->GetPhysicalPartsIndex();
                if ( liPhysicalIndex >= 0 )
                {
                    TrafficPhysicsInfo* lpPhysInfo = &maTrafficPhysicsInfoList[ liPhysicalIndex ];
                    CGS_ASSERT_AT( lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3195 );

                    const BrnPhysics::Deformation::WheelPhysicalStates* lpWheelStates =
                        static_cast<const BrnPhysics::Deformation::WheelPhysicalStates*>( lpDefInterface->GetWheelStateSlot( liIndex ) );

                    for ( s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex )
                    {
                        CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                                       "maTrafficPhysicsInfoListBits.IsBitSet(liPhysicalIndex)", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3199 );

                        lpPhysInfo->maWheelTransforms[ liWheelIndex ] = lpWheelStates->maStates[ liWheelIndex ].mWorldSpaceTransform;
                        lpPhysInfo->mabWheelExists[ liWheelIndex ]    = lpWheelStates->mabWheelExists[ liWheelIndex ];

                        if ( lpWheelStates->mabWheelExists[ liWheelIndex ] && !lpWheelStates->mabWheelAttached[ liWheelIndex ] )
                        {
                            lpPhysInfo->mbIsFatallyCrashing = true;
                        }
                    }
                }
            }
        }

        const BrnPhysics::Deformation::VehicleLocatorOutput* lpLocatorOutput = &lpDefInterface->GetLocatorOutput( liIndex );
        const BrnPhysics::Deformation::VehicleLocatorData*   lpLocatorData   = lpLocatorOutput->mpLocatorData;

        if ( lpLocatorOutput->mEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32 luTrafficIndex = lpLocatorOutput->mEntityId.GetEntityIndex();
            if ( GetVehicle( luTrafficIndex )->IsPhysical() )
            {
                s8 liPhysicalIndex = GetVehicle( luTrafficIndex )->GetPhysicalPartsIndex();
                CGS_ASSERT_STREAM_AT( liPhysicalIndex >= 0,
                                      "Traffic vehicle " << luTrafficIndex << " is physical but has no parts data", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3224 );
                CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                               "maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex )", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3225 );

                maTrafficPhysicsInfoList[ liPhysicalIndex ].miNumLightLocators = static_cast<s8>( lpLocatorData->miNumLightLocators );
                for ( s32 liLightLoop = 0; liLightLoop < lpLocatorData->miNumLightLocators; ++liLightLoop )
                {
                    maTrafficPhysicsInfoList[ liPhysicalIndex ].maLightLocatorPositions[ liLightLoop ] =
                        lpLocatorData->maLightLocators[ liLightLoop ].Pos();
                    maTrafficPhysicsInfoList[ liPhysicalIndex ].maLightTagPointTypes[ liLightLoop ] =
                        static_cast<u8>( lpLocatorData->maLightLocatorTypes[ liLightLoop ] );   // stbx at 0x8271E948
                }
            }
        }
    }

    for ( u32 luPhysLoop = 0; luPhysLoop < 25; ++luPhysLoop )
    {
        maTrafficPhysicsInfoList[ luPhysLoop ].mDetachedPartQueue.muNumParts = 0;
    }

    s32 liNumParts = lpDefInterface->GetDetachedPartRenderQueue().GetLength();
    BrnPhysics::Deformation::DetachedPartRenderEvent lEvent;
    for ( s32 liPartLoop = 0; liPartLoop < liNumParts; ++liPartLoop )
    {
        lEvent = lpDefInterface->GetDetachedPartRenderQueue().GetEvent( liPartLoop );

        if ( lEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luIndex   = lEvent.mVehicleEntityId.GetEntityIndex();
            Vehicle* lpVehicle = GetVehicle( luIndex );
            if ( lpVehicle->IsPhysical() )
            {
                s32 liPhysicalIndex = lpVehicle->GetPhysicalPartsIndex();
                u32 luSlot          = maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.muNumParts;
                CGS_ASSERT_AT( luSlot < BrnPhysics::Deformation::KU_MAX_DETACHED_PARTS_PER_VEHICLE,
                               "luSlot < BrnPhysics::Deformation::KU_MAX_DETACHED_PARTS_PER_VEHICLE", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3258 );
                CGS_ASSERT_AT( lEvent.miPartIndex <= 0xff, "lEvent.miPartIndex <= 0xff", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3259 );

                maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.mau8PartIndex[ luSlot ] = static_cast<u8>( lEvent.miPartIndex );
                maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.maTransforms[ luSlot ]  = lEvent.mTransform;
                ++maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.muNumParts;
            }
        }
    }

    s32 liNumGlassEvents = lpDefInterface->GetGlassSmashOrCrackQueue().GetLength();
    BrnPhysics::Deformation::GlassSmashOrCrackEvent lGlassEvent;
    for ( s32 liGlassLoop = 0; liGlassLoop < liNumGlassEvents; ++liGlassLoop )
    {
        lGlassEvent = lpDefInterface->GetGlassSmashOrCrackQueue().GetEvent( liGlassLoop );

        if ( lGlassEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luIndex   = lGlassEvent.mVehicleEntityId.GetEntityIndex();
            Vehicle* lpVehicle = GetVehicle( luIndex );
            if ( lpVehicle->IsPhysical() )
            {
                // The glass panes are the body parts 16..23.
                u32 luOffset = lGlassEvent.meGlassPart - 16;
                CGS_ASSERT_AT( luOffset < 8, "luOffset < 8", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3293 );

                TrafficPhysicsInfo* lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl( luIndex );
                if ( lGlassEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_CRACKED )
                {
                    f32 lfPreviousCrackAmount = lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ];
                    f32 lfNewCrackAmount      = lGlassEvent.mfCrackAmount;
                    lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ] =
                        rw::math::fpu::Min( rw::math::fpu::Max( lfNewCrackAmount, lfPreviousCrackAmount ), 1.0f );

                    u8 lu8GlassPaneOffset = static_cast<u8>( 1 << luOffset );
                    lpPhysicsInfo->mu8RenderDamageFlags |= lu8GlassPaneOffset;
                }
                else if ( lGlassEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_SMASHED )
                {
                    u8 lu8GlassPaneOffset = static_cast<u8>( 1 << luOffset );
                    lpPhysicsInfo->mu8RenderDamageFlags |= lu8GlassPaneOffset;
                    lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ] = 2.0f;   // 0x820BA86C
                }
            }
        }
    }

    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_ProcessDeformation );
}

// ============================================================================
// RenderTrafficLightCoronas  @ 0x8271EC80   (L3 RACEINTRO, 2026-09-27)
//
// The owner's report: "The races intro doesn't show the traffic light going green". A traffic light's lit lamps
// are its coronas, and this is the pass that submits them. It had no body and no call, so no traffic light ever
// lit up on the PC -- not the start light through the countdown, not a free-roam light cycling.
//
// DWARF BrnTrafficEntityModule.h :1845 (locals .cpp 3378..3425 on the PS3; the X360 tripwire cites .cpp:3359).
// A hole in the export set: read off the words 0x8271EC80..0x8271F290 with tools/re/ppcdis.py.
//   r3 this (r27) ; r4 lpCoronaSubmissionInterface (r15, spilled at 0x3EC) ; v1 lCameraPosition (v125) ;
//   v2 lCameraDirection (v124)
//   1. The light manager and the active-hull set: `lbzx +0x72520` -- live (0): &mTrafficLightManager (+0x53790)
//      and &mActiveHullsForLocalPlayer (+0x3EA9C); replay uses the corresponding frame members. The .cpp:3359 (0xD1F)
//      tripwire "lpTrafficLightManager".
//   2. PerfMonCpu::StartMonitor / StopMonitor (+0x72A30, then +0x72A34 around step 4): debug-only, left out.
//   3. Every ACTIVE hull (the Set's GetLength / operator[] tripwires, CgsSet.h:227 / :257 / :258):
//      lpHull = GetHull(id) (the BrnTrafficEntityModule.h:2229 tripwire), then RenderLightsForHull(lpHull,
//      &mpData->mTrafficLights, lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection,
//      VecFloat(KF_RENDER_CULL_CORONA_DISTANCE_SQ)) (bl 0x8275DBF0 at 0x8271EE88): the lights in their own
//      states -- or, through an event countdown, in the countdown's.
//   4. The camera frustum's other hulls:
//      lCamera: mCameraLastFrame.CopyToCgsCamera (bl 0x8220AC48 at 0x8271EEC0), then
//        SetFarClipPlane(KF_RENDER_CULL_CORONA_DISTANCE), inlined as `stfs f0, 0x2E0(r1)` (camera +0x160) and
//        bl UpdatePerspectiveProjectionMatrix (0x8271EED4);
//      laFrustrumPoints: lCamera.GetFrustumPerspectiveVertices (bl 0x827E70E0 at 0x8271EEE0);
//      lFrustrumMin / lFrustrumMax start at {FLT_MAX x3, 0} / {-FLT_MAX x3, 0} (flt_820BA23C / flt_82035570, w
//        stored 0), then vminfp / vmaxfp with each of the eight points (0x8271EF34..0x8271EF4C);
//      mpData->mpPvs->GetHullIndexForPoint(lFrustrumMin, MinX, MinZ) and (lFrustrumMax, MaxX, MaxZ)
//        (bl 0x827106B8 at 0x8271EF74 / 0x8271EF98; both clamp into the grid);
//      for liHullZ = MinZ..MaxZ, liHullX = MinX..MaxX (cmpw, both inclusive):
//        the hull at GetHullIndexForIndices(liHullX, liHullZ) (inlined, the BrnTrafficPvs.h:188 tripwire);
//        lpHull = GetHull(it) (h:2229, BEFORE the set test);
//        when the hull is NOT active (CgsSet.h:332 Contains; Find bl 0x8270C598 at 0x8271F1C0 == -1):
//          RenderAllLightsToBeInStateForHull(lpHull, &mpData->mTrafficLights, 1 << E_TRAFFICLIGHTSTATE_GREEN
//          (li r6, 4 at 0x8271F244), lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection,
//          VecFloat(KF_RENDER_CULL_CORONA_DISTANCE_SQ)) (bl 0x8275DE50 at 0x8271F25C).
//      So every light that no active hull simulates shows GREEN.
// ============================================================================
void
TrafficEntityModule::RenderTrafficLightCoronas( BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                                Vector3 lCameraPosition,
                                                Vector3 lCameraDirection )
{
    // X360 only (0x8271ECAC..0x8271ED08): replay playback reads both from the recorded frame.
    const TrafficLightManager* lpTrafficLightManager;
    const ActiveHullSet*       lpActiveHulls;
    if ( !mbReplayPlayback )
    {
        lpTrafficLightManager = &mTrafficLightManager;
        lpActiveHulls         = &mActiveHullsForLocalPlayer;
    }
    else
    {
        lpTrafficLightManager = &mTrafficEntitySerialiser.GetStaticLayout()->mTrafficLightManager;
        lpActiveHulls         = &mTrafficEntitySerialiser.GetStaticLayout()->mActiveHullsForLocalPlayer;
    }
    CGS_ASSERT_AT( lpTrafficLightManager != 0, "lpTrafficLightManager", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 3359 );

    // The active hulls: the lights in their own states.
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_ActiveHulls );
    for ( u32 luActiveHull = 0; luActiveHull < lpActiveHulls->GetLength(); ++luActiveHull )
    {
        const Hull* lpHull = GetHull( ( *lpActiveHulls )[ luActiveHull ] );
        lpTrafficLightManager->RenderLightsForHull( lpHull, &mpData->mTrafficLights, lpCoronaSubmissionInterface,
                                                    lCameraPosition, lCameraDirection, KF_RENDER_CULL_CORONA_DISTANCE_SQ );
    }
    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_ActiveHulls );

    // Every other hull in the camera frustum: all its lights GREEN.
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_InactiveHulls );

    Vector3             laFrustrumPoints[ 8 ];
    Vector3             lFrustrumMin;
    Vector3             lFrustrumMax;
    CgsGraphics::Camera lCamera;
    u32                 luIndex;

    mCameraLastFrame.CopyToCgsCamera( &lCamera );
    lCamera.SetFarClipPlane( KF_RENDER_CULL_CORONA_DISTANCE );
    lCamera.GetFrustumPerspectiveVertices( laFrustrumPoints );

    lFrustrumMin.Set( FLT_MAX, FLT_MAX, FLT_MAX );
    lFrustrumMax.Set( -FLT_MAX, -FLT_MAX, -FLT_MAX );
    for ( luIndex = 0; luIndex < 8; ++luIndex )
    {
        lFrustrumMin = rw::math::vpu::Min( lFrustrumMin, laFrustrumPoints[ luIndex ] );
        lFrustrumMax = rw::math::vpu::Max( lFrustrumMax, laFrustrumPoints[ luIndex ] );
    }

    s32 liHullIndexMinX;
    s32 liHullIndexMinZ;
    s32 liHullIndexMaxX;
    s32 liHullIndexMaxZ;
    mpData->mpPvs->GetHullIndexForPoint( lFrustrumMin, liHullIndexMinX, liHullIndexMinZ );
    mpData->mpPvs->GetHullIndexForPoint( lFrustrumMax, liHullIndexMaxX, liHullIndexMaxZ );

    for ( s32 liHullZ = liHullIndexMinZ; liHullZ <= liHullIndexMaxZ; ++liHullZ )
    {
        for ( s32 liHullX = liHullIndexMinX; liHullX <= liHullIndexMaxX; ++liHullX )
        {
            u32         luHullIndex = mpData->mpPvs->GetHullIndexForIndices( liHullX, liHullZ );
            const Hull* lpHull      = GetHull( luHullIndex );
            if ( !lpActiveHulls->Contains( static_cast<u16>( luHullIndex ) ) )
            {
                lpTrafficLightManager->RenderAllLightsToBeInStateForHull(
                    lpHull, &mpData->mTrafficLights, 1u << E_TRAFFICLIGHTSTATE_GREEN, lpCoronaSubmissionInterface,
                    lCameraPosition, lCameraDirection, KF_RENDER_CULL_CORONA_DISTANCE_SQ );
            }
        }
    }
    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_InactiveHulls );
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::HandleRecycledTraffic  @0x82741780  (218 insns)
//   DWARF BrnTrafficUnity.cpp:14952, whose locals are transcribed verbatim (lTrafficRemovedEvent
//   / liEvent / luVehicle / lpVehicle / luI).
//
// THE SECOND DEMOTION ROUTE, and the one physics drives. PostPhysicsUpdate's FIRST RUNNING head
// leg (0x8274E884) hands it the vehicle manager's mRemovedTrafficEventQueue (+0x7A0), which
// PhysicalTrafficManager::RecycleTrafficVehicle and ::CheckForTrafficHittingWater fill when the
// SIMULATION drops a traffic body. The world side then gives up its own half.
//
// TWO THINGS THE ASM SETTLES THAT THE PSEUDOCODE HIDES:
//   * the suppression flag is `li r5, 1` (0x827418B0), i.e. StopVehicleBeingPhysical does NOT
//     append to maNewRemovedVehicles. It must not: physics is the one telling us, so posting a
//     RemoveTrafficEvent back at it would remove a slot that is already gone.
//   * the switch is on the event's SECOND word. TrafficRemovedEvent is
//     { EntityId, ETrafficType } (BrnVehicleEvents.h:356); the console loads the 8 bytes with a
//     single `ld`, spills them, and reads the two halves back separately -- the high word for
//     the entity index (`extrwi r30, r11, 14,8`) and the low word for the jump table
//     (0x827418C4 `cmplwi r11, 3` + jpt_827418E0). Only E_TRAFFIC_TYPE_SLAMMED (3) is
//     distinguished; 0/1/2 share one arm.
// The default arm's baked message is "A traffic vehicle was recycled with an invalid physical
// state" (.cpp 3575) -- the console's own words for a fourth ETrafficType value.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::HandleRecycledTraffic(
        const CgsModule::EventQueue<BrnPhysics::Vehicle::TrafficRemovedEvent, 25>*
            lpRemovedTrafficQueue)
{
    BrnPhysics::Vehicle::TrafficRemovedEvent lTrafficRemovedEvent;

    CGS_ASSERT_AT(lpRemovedTrafficQueue != 0, "lpRemovedTrafficQueue != NULL", CGS_ARTIST_FILE, 3497);

    for (s32 liEvent = 0; liEvent < lpRemovedTrafficQueue->GetLength(); ++liEvent)
    {
        lTrafficRemovedEvent = lpRemovedTrafficQueue->GetEvent(liEvent);
        u16 luVehicle = lTrafficRemovedEvent.mRemovedVehicleEntityId.GetEntityIndex();
        const Vehicle* lpVehicle = GetVehicle(luVehicle);

        if (lpVehicle->IsAlive())
        {
            // Physics dropped the body itself, so its removal is not posted back (0x827418B0 `li r5,1`).
            if (lpVehicle->IsPhysical())
            {
                StopVehicleBeingPhysical(luVehicle, true);
            }

            switch (lTrafficRemovedEvent.meTrafficType)
            {
            case BrnPhysics::Vehicle::E_TRAFFIC_TYPE_POTENTIAL:
                RemoveVehicle(luVehicle);
                break;

            case BrnPhysics::Vehicle::E_TRAFFIC_TYPE_CRASHING:
                RemoveVehicle(luVehicle);
                break;

            case BrnPhysics::Vehicle::E_TRAFFIC_TYPE_PHYSICAL:
                RemoveVehicle(luVehicle);
                break;

            case BrnPhysics::Vehicle::E_TRAFFIC_TYPE_SLAMMED:
                for (u32 luI = 0; luI < maNewCrashedVehicles.GetLength(); ++luI)
                {
                    if (maNewCrashedVehicles[luI].mVictimId.GetEntityIndex() == luVehicle)
                    {
                        maNewCrashedVehicles.Erase(luI);
                        break;
                    }
                }

                CGS_ASSERT_AT(!mVehiclesAddedToCrashModule.IsBitSet(luVehicle) ||
                                  (GetVehicle(luVehicle)->GetCrashTrafficTypeRaw() != BrnPhysics::Vehicle::eCrashTrafficType_Slammed),
                              "!mVehiclesAddedToCrashModule.IsBitSet( luVehicle ) || "
                              "( GetVehicle( luVehicle )->GetCrashTrafficType() != "
                              "BrnPhysics::Vehicle::eCrashTrafficType_Slammed )", CGS_ARTIST_FILE, 3568);
                RemoveVehicle(luVehicle);
                break;

            default:
                CGS_FAIL_AT("A traffic vehicle was recycled with an invalid physical state", CGS_ARTIST_FILE, 3575);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// TrafficEntityModule::GenerateSympatheticCrasherOutput  @0x82715C30  (36 insns)
//   DWARF :1293; BrnTrafficUnity.cpp hints `luVehicle` (:3612), `lpVehicle` (:3615), calls
//   Vehicle::IsCrashing and TrafficToRaceCarInterface_PreScene::SetSympatheticCrasher. PS3 twin
//   0x92E378 (IsCrashing inlined there: +1 crash-traffic byte == 0, "IsPhysical()" .h:1186).
//
//   0x82715C3C..0x82715C50  lis/ori 0x717DD ; lbzx ; beq -> return   mbPlayingShowtimeMode (:716)
//   0x82715C54/0x82715C58   r31 = 0 ; r30 = this + 0x2AC0           &maVehicles[0] + 0x40 (mSympCrashTarget)
//   0x82715C5C..0x82715C68  lbz r11,-0x3B(r30) ; clrlwi 31 ; beq     IsAlive() (mxFlags +5, bit 0) -> 0
//   0x82715C6C..0x82715C7C  addi r3,r30,-0x40 ; bl 0x82704A70 ; beq  IsCrashing() -> 0
//   0x82715C80..0x82715C8C  lwz r11,0(r30) ; li r29,1 ; cmpwi -1 ; bne   IsSympatheticCrasher() -> 1
//   0x82715C90              li r29, 0
//   0x82715C94..0x82715CA4  bl 0x82710DD0 (GetTrafficToRaceCarInterface_PreScene) ;
//                           SetSympatheticCrasher(r31, r29) (bl 0x82710848)
//   0x82715CA8..0x82715CB4  ++r31 ; r30 += 0x80 (sizeof Vehicle) ; cmplwi r31,0x190 ; blt
// 0x190 == KU_MAX_STANDARD_TRAFFIC (400): the standard slots only. Every slot's bit is written
// each Showtime frame, set or cleared; outside Showtime nothing is written. lpInput (r4) is dead.
// ---------------------------------------------------------------------------------------------
void TrafficEntityModule::GenerateSympatheticCrasherOutput(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                                           BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    (void)lpInput;

    if (!mbPlayingShowtimeMode)   // +0x717DD
    {
        return;
    }

    for (u32 luVehicle = 0; luVehicle < KU_MAX_STANDARD_TRAFFIC; ++luVehicle)
    {
        // DWARF's hints (BrnTrafficUnity.cpp:12851..) list only luVehicle and lpVehicle: the bool is the
        // argument expression itself (ARTIST 0x82715C90 `li r29,0` is the shared false arm of the && chain).
        Vehicle* lpVehicle = &maVehicles[luVehicle];
        lpOutput->GetTrafficToRaceCarInterface_PreScene()->SetSympatheticCrasher(
            static_cast<s32>(luVehicle),
            lpVehicle->IsAlive() && lpVehicle->IsCrashing() && lpVehicle->IsSympatheticCrasher());
    }

    // [DIAG] BRN_TRAFFIC_DIAG -- NOT IN THE X360 BINARY. Dispatch witness: the first Showtime
    // frames, then every frame that flagged a sympathetic crasher, capped.
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateNearMissOutput
//
// Two whole-collection copies, each preceded by a non-NULL assert on the source. The console
// folds both collection addresses to their member offsets and copies 132 bytes (the
// Array<NearMissData,16>, +0x228 in this module) and then 68 bytes (the Array<NearMissData,8>,
// +0x2AC) -- the whole Array including its trailing live-element count, which is what makes
// the consumer's GetLength() see this frame's candidates.
//
// The write getter is called once per collection, exactly as the console does: each call runs
// the output buffer's write-lock assert.
//
// ORDER NOTE: the collections this publishes were filled by the PREVIOUS frame's post-physics
// drain -- pre-scene runs ahead of post-physics. That one-frame lag is the console's own and
// is not corrected here.
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateNearMissOutput( BrnTrafficIO::InputBuffer_PreScene*  lpInput,
                                                  BrnTrafficIO::OutputBuffer_PreScene* lpOutput )
{
    // The input buffer is the producer family's shared third argument; this member never reads
    // it (the console does not even save the register). Kept so the argument list matches its
    // siblings' and its caller's.
    (void)lpInput;

    typedef BrnTrafficIO::OutputBuffer_PreScene::TrafficToRaceCarInterface_PreScene
            TrafficInterface;

    // The copy sizes are the whole Array objects; pinned so a layout drift fails the compile
    // instead of publishing a short collection.
    CGS_STATIC_ASSERT(( sizeof( TrafficInterface::NearMissTrafficCollection ) == 132),
                   "NearMissTrafficCollection must stay 16 * 8 + 4 bytes" );
    CGS_STATIC_ASSERT(( sizeof( TrafficInterface::NearMissRaceCarCollection ) == 68),
                   "NearMissRaceCarCollection must stay 8 * 8 + 4 bytes" );

    {
        TrafficInterface::NearMissTrafficCollection* lpNearMissTrafficCollection =
                &mNearMissTrafficCollection;

        TrafficInterface* lpInterface = lpOutput->GetTrafficToRaceCarInterface_PreScene();

        CGS_ASSERT_AT( lpNearMissTrafficCollection != 0,
            "lpNearMissTrafficCollection != NULL", CGS_ARTIST_ASSERT_HEADER_TRAFFIC, 291 /* ARTIST 0x82715CFC */);


        std::memcpy( lpInterface->GetNearMissTrafficCollection(),
                     lpNearMissTrafficCollection,
                     sizeof( TrafficInterface::NearMissTrafficCollection ) );
    }

    {
        TrafficInterface::NearMissRaceCarCollection* lpNearMissRaceCarCollection =
                &mNearMissRaceCarCollection;

        TrafficInterface* lpInterface = lpOutput->GetTrafficToRaceCarInterface_PreScene();

        CGS_ASSERT_AT( lpNearMissRaceCarCollection != 0,
            "lpNearMissRaceCarCollection != NULL", CGS_ARTIST_ASSERT_HEADER_TRAFFIC, 305 /* ARTIST 0x82715D40 */);


        std::memcpy( lpInterface->GetNearMissRaceCarCollection(),
                     lpNearMissRaceCarCollection,
                     sizeof( TrafficInterface::NearMissRaceCarCollection ) );
    }
}

// ----------------------------------------------------------------------------
// The body, in console order.
//   0x8271F2CC..0x8271F2F8  ClearStompees() on the write-locked traffic->race-car interface,
//                           muShowtimeVehicleInfoCount = 0, then `beq` out unless Showtime.
//   0x8271F2FC..0x8271F3D4  the player's ground: default height 10.0 (flt_820BA5E4); a valid
//                           above-ground test replaces it, drops the ground point by it, and
//                           runs the mis-bounce timer while the car is within 4 m of the ground.
//   0x8271F3D8..0x8271F594  time until landing: CgsNumeric::SolveQuadratic(-4.905 (flt_820BD6C0),
//                           velocity.y, height) (inlined); the smaller root, else the larger; a
//                           negative time lands "here". Otherwise the XZ travel d = Magnitude2D(v)
//                           * t gives the landing point pos + vXZ * t and the stomp ring
//                           [Max(d - 20, 0)^2, (d + 20)^2] (0x8271F54C..0x8271F578).
//   0x8271F598..0x8271F604  the debug view: two spheres on the player.
//   0x8271F608..0x8271F9F0  every live vehicle (0..599): claim a Showtime slot; its position at
//                           landing time; XZ distances now and at landing; the on-screen bit;
//                           the score leg (on screen and within 45 m); the stomp leg (landing
//                           distance inside the ring); the crash-magnet leg (a crash spike and
//                           within 50 m); the slot is kept only if a flag was set.
// ----------------------------------------------------------------------------
void TrafficEntityModule::GeneratePotentialLeapedAndStompedCarsOutput(
        const BrnTrafficIO::InputBuffer_PreScene* lpInput,
        BrnTrafficIO::OutputBuffer_PreScene*      lpOutput)
{
    // 0x8271F2CC `bl GetTrafficToRaceCarInterface_PreScene` (0x82710DD0) ; 0x8271F2E4 `stw 0, 0x208`.
    lpOutput->GetTrafficToRaceCarInterface_PreScene()->ClearStompees();
    // 0x8271F2F4 `stw r31(0), 0(r26)` -- r26 == &muShowtimeVehicleInfoCount.
    muShowtimeVehicleInfoCount = 0;

    // 0x8271F2E8 `lbzx +0x717DD` ; 0x8271F2F8 `beq` -> the epilogue.
    if (mbPlayingShowtimeMode)
    {
        // 0x8271F300 `bl sub_82710BD8` (GetActiveRaceCarOutputInterface) ; 0x8271F304 `bl
        // sub_82310240` (GetPlayerRaceCarState -- its IsPlayerCarActive asserts, no early-out).
        const BrnPhysics::Vehicle::RaceCarState* lpPlayerRaceCarState =
            lpInput->GetActiveRaceCarOutputInterface()->GetPlayerRaceCarState();

        f32 lfGroundHeight     = 10.0f;   // flt_820BA5E4 (0x8271F31C ; stfs var_1A0)
        f32 lfMinDistSq        = -1.0f;   // flt_820037C8 (0x8271F324, f28)
        f32 lfMaxDistSq        = -1.0f;   //              (0x8271F330, f26)
        f32 lfTimeUntilLanding = 0.0f;    // flt_82001CC0 (0x8271F334 / 0x8271F33C, f30)

        // 0x8271F338 `lbz r11, 0x1E8(r3)` ; `beq` -> 0x8271F3CC.
        if (lpPlayerRaceCarState->mAboveGroundTestResult.mbValid)
        {
            // 0x8271F34C `lfs f0, 0x1E0(r3)` ; 0x8271F360 `stfs f0, var_1A0`.
            lfGroundHeight = lpPlayerRaceCarState->mAboveGroundTestResult.mfVerticalDistance;

            // 0x8271F378 `stvx128 v0 (+0x220), +0x724A0` then 0x8271F38C..0x8271F394 subtract the
            // splatted height and keep only the result's Y lane (`vrlimi128 v12, v0, 4, 0`).
            mShowtimePlayerGroundPos    = lpPlayerRaceCarState->mTransform.Pos();
            mShowtimePlayerGroundPos.Y() -= lfGroundHeight;

            if (lfGroundHeight < KF_SHOWTIME_MISBOUNCE_MIN_HEIGHT)
            {
                // 0x8271F3AC `lfsx f0, +0x713FC` ; `fadds f0, f0, f13` ; `stfs +0x724BC`.
                mfShowtimeMisBounceTimer += mfSimTimeStep;
            }
            else
            {
                mfShowtimeMisBounceTimer = 0.0f;   // 0x8271F3C4 `stfsx f31(0.0), +0x724BC`
            }
        }
        else
        {
            mShowtimePlayerGroundPos = lpPlayerRaceCarState->mTransform.Pos();   // 0x8271F3D4
        }

        // 0x8271F3DC..0x8271F4C8 -- CgsNumeric::SolveQuadratic inlined (see CgsPolynomial.h for the
        // instruction map): a = -4.905 (flt_820BD6C0, `lvlx var_19C`), b = the player's
        // mLinearVelocity.y (`vspltw v10, [+0x330], 1`), c = lfGroundHeight (`lvlx var_1A0`).
        // 0x8271F4BC..0x8271F4C8 `mfocrf ; extrwi 1,24 ; bne` is the mask's GetBool.
        VecFloat lfT0;
        VecFloat lfT1;
        if (CgsNumeric::SolveQuadratic(-4.905f,
                                       lpPlayerRaceCarState->mLinearVelocity.GetY(),
                                       lfGroundHeight,
                                       lfT0, lfT1).GetBool())
        {
            // 0x8271F4CC `vminfp` ; 0x8271F4E0 `fcmpu f0, f31(0.0) ; bge` ; 0x8271F4E8 `vmaxfp`.
            lfTimeUntilLanding = rw::math::vpu::Min(lfT0, lfT1);
            if (lfTimeUntilLanding < 0.0f)
            {
                lfTimeUntilLanding = rw::math::vpu::Max(lfT0, lfT1);
            }

            // 0x8271F4F8 `fcmpu f30, f31 ; blt` -> 0x8271F584.
            if (lfTimeUntilLanding >= 0.0f)
            {
                f32 lfDistanceTravelledXZ = BrnMath::Magnitude2D(lpPlayerRaceCarState->mLinearVelocity) * lfTimeUntilLanding;

                lfMinDistSq = rw::math::fpu::Max(lfDistanceTravelledXZ - KF_TRAFFIC_STOMP_DISTANCE, 0.0f);
                lfMinDistSq *= lfMinDistSq;
                lfMaxDistSq = lfDistanceTravelledXZ + KF_TRAFFIC_STOMP_DISTANCE;
                lfMaxDistSq *= lfMaxDistSq;

                Vector3 lLinearVelocityXZ = lpPlayerRaceCarState->mLinearVelocity;
                lLinearVelocityXZ.Y() = 0.0f;
                mShowtimePlayerLandingPos2D = lpPlayerRaceCarState->mTransform.Pos() + lLinearVelocityXZ * lfTimeUntilLanding;
            }
            else
            {
                lfTimeUntilLanding          = 0.0f;
                mShowtimePlayerLandingPos2D = lpPlayerRaceCarState->mTransform.Pos();
            }
        }

        if (mbDEBUGShowtimeStuff)
        {
            CgsDev::DebugInterface lDebugInterface;
            CgsDev::DebugRender&   lDebugRender = lDebugInterface.GetRender();
            lDebugRender.DrawSphere(lpPlayerRaceCarState->mTransform.Pos(),
                                    KF_TRAFFIC_STOMP_DISTANCE, rw::RGBA(0, 100, 0, 70));
            lDebugRender.DrawSphere(lpPlayerRaceCarState->mTransform.Pos(),
                                    std::sqrt(KF_SHOWTIME_CRASHMAGNET_DISTANCESQ), rw::RGBA(100, 100, 0, 70));
        }

        // 0x8271F608..0x8271F618 `bl sub_82710BD8` ; `bl sub_823102F0` (GetPlayerPosition) -> v126.
        Vector3 lPlayerPosition(lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition().GetVector());

        // Vehicles 0..599: 0x8271F9E8 `cmplwi r28, 0x258 ; blt`.
        for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
        {
            Vehicle* lpVehicle = &maVehicles[luVehicle];

            // 0x8271F68C `lbz r11, 0(r29)` (mxFlags) ; `clrlwi 31` ; `beq` -> the loop step.
            if (!lpVehicle->IsAlive())
            {
                continue;
            }

            // 0x8271F69C..0x8271F6C4 (GetFirstUnusedShowtimeVehicleInfo + Construct, inlined).
            u32 luShowtimeInfoIndex;
            ShowtimeVehicleInfo* lpShowtimeInfo = GetFirstUnusedShowtimeVehicleInfo(luShowtimeInfoIndex);
            if (lpShowtimeInfo)
            {
                lpShowtimeInfo->Construct(luVehicle);
            }

            // 0x8271F6D4 `lvx128 v127, r24` (the transform's Pos row) ; 0x8271F6EC
            // `bl Vehicle::GetLinearVelocity` ; 0x8271F718 `vmaddfp128 v127, v13, v12, v127`
            // (vmx128.py: v127 = v13 * v12 + v127 -- velocity * t + position).
            Vector3 lTrafficStompPos = maVehicleTransforms[luVehicle].Pos();
            lTrafficStompPos += lpVehicle->GetLinearVelocity() * lfTimeUntilLanding;

            Vector3 lPlayerToVehicle = maVehicleTransforms[luVehicle].Pos() - lPlayerPosition;
            Vector3 lPlayerToStompPos = lTrafficStompPos - lPlayerPosition;

            f32 lfDistanceSq = lPlayerToVehicle.X() * lPlayerToVehicle.X() + lPlayerToVehicle.Z() * lPlayerToVehicle.Z();
            f32 lfDistanceStompSq = lPlayerToStompPos.X() * lPlayerToStompPos.X() + lPlayerToStompPos.Z() * lPlayerToStompPos.Z();

            const bool lbOnScreenVehicle = mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(luVehicle);

            // 0x8271F83C `beq` / 0x8271F844 `fcmpu f29, f27(2025.0) ; bge` -> skip.
            if (lbOnScreenVehicle
                && lfDistanceSq < KF_SHOWTIME_SHOW_SCORE_RADIUS * KF_SHOWTIME_SHOW_SCORE_RADIUS)
            {
                // THE SCORE LEG (2026-09-24, was a logged stub until GetVehicleScoreData became the
                // static it is on the console), 0x8271F84C..0x8271F8FC:
                //   0x8271F854 / 0x8271F87C `bl TrafficData>::operator->` (mpData, +0x71840)
                //   0x8271F860 `bl Vehicle::GetVehicleType` ; `lwz 0x2C` (mpaVehicleTypes) ; stride 8
                //   0x8271F878 `lbz r29, 3` (muVehicleClass) ; 0x8271F880 `lbz r11, 5` (muAssetId)
                //   0x8271F890 `lwz 0x34` (mpaVehicleAssets) ; 0x8271F89C `ldx r4` (the 8-byte CgsID)
                //   0x8271F8A0 `bl GetVehicleScoreData(r3 = class, r4 = id, r5 score, r6 mult, r7 cat)`
                //   0x8271F8B0 `lvx128 v0, r24` (the vehicle's Pos) ; 0x8271F8D0 `lfsx` the class's
                //     height tweak ; `vaddfp` ; 0x8271F8F4 `vrlimi128 v13, v0, 4, 0` (lane y only)
                //   0x8271F8FC `bl AddPotentialScoree(v1 = pos', f1 = d^2, r5 = score, r6 = mult,
                //     r7 = (u16)vehicle)` -- the category (var_A8) is never read back.
                s32 liScore;
                s32 liMultiplier;
                BrnTraffic::VehicleScoreCategory leCategory;
                const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()];
                const VehicleClass leClass = static_cast<VehicleClass>(lpVehicleType->muVehicleClass);
                const CgsID lTypeID = mpData->mpaVehicleAssets[lpVehicleType->muAssetId].GetVehicleId();
                BrnGameState::CrashModeScoring::GetVehicleScoreData(leClass, lTypeID,
                                                                    &liScore, &liMultiplier, &leCategory);
                Vector3 lVehiclePos = maVehicleTransforms[luVehicle].Pos();
                lVehiclePos.Y() += KF_SCORE_HEIGHT_TWEAK_BY_VEHICLE_CLASS[leClass];
                lpOutput->AddPotentialScoree(lVehiclePos, lfDistanceSq, liScore, liMultiplier,
                                             static_cast<u16>(luVehicle));
            }

            // 0x8271F914 `lfs f31, var_140` ; 0x8271F918 `fcmpu f31, f28 ; blt skip` ; 0x8271F920
            // `fcmpu f31, f26 ; bgt skip` -- inside the landing ring. Spelled as the two negated
            // skips: blt / bgt are NOT taken on an unordered compare, so a NaN distance (or a NaN
            // bound) counts as inside, exactly as on the console.
            if (!(lfDistanceStompSq < lfMinDistSq) && !(lfDistanceStompSq > lfMaxDistSq))
            {
                // 0x8271F928 `cmplwi r26 (on screen), 0 ; beq` ; 0x8271F930..0x8271F944
                // GetTrafficToRaceCarInterface_PreScene() ; AddPotentialStompee(r4 = luVehicle,
                // v1 = v127 (the landing-time position), f1 = f31).
                if (lbOnScreenVehicle)
                {
                    lpOutput->GetTrafficToRaceCarInterface_PreScene()->AddPotentialStompee(
                        luVehicle, lTrafficStompPos, lfDistanceStompSq);
                }

                // 0x8271F948..0x8271F974: a claimed slot, and mxFlags has E_FLAG_PHYSICAL
                // (`rlwinm 0,28,28`) and E_FLAG_ALIVE (`clrlwi 31`) -> muFlags |= 1. Bit 0 is the
                // console's literal; nothing in the image names it (DrawShowtime @0x8275CA58 and
                // the crash-thing gather read bit 1 only).
                if (lpShowtimeInfo && lpVehicle->IsPhysical() && lpVehicle->IsAlive())
                {
                    lpShowtimeInfo->muFlags |= 0x01u;
                }
            }

            // 0x8271F97C `lfs f0, -8(r30)` (flt_820BA5DC == 1.5, the same word UpdateCrashSlider
            // stores as the after-spike factor) ; 0x8271F984 `lfsx f13, +0x72378` ; `fcmpu f13, f0 ;
            // ble` ; 0x8271F990 `lfs f0, 0x274(r30)` ; `fcmpu f29, f0 ; bgt` -- a crash spike is
            // running and the car is within 50 m NOW.
            // NaN polarity: the factor's `ble` skip is taken on NaN (so `> 1.5f`), the distance's
            // `bgt` skip is not (so `!(d > 2500)`: a NaN distance passes).
            if (mfCrashSliderCrashScoreFactor > KF_CRASHSLIDER_CRASH_SCORE_FACTOR_EVENTS && !(lfDistanceSq > KF_SHOWTIME_CRASHMAGNET_DISTANCESQ))
            {
                // 0x8271F99C `cmplwi r21, 0 ; beq` (the console threads this straight to the loop
                // step: with no slot the count test below cannot pass either) ; 0x8271F9A4
                // `cmplwi r26, 0 ; beq` ; `ori 2`.
                if (lpShowtimeInfo && lbOnScreenVehicle)
                {
                    lpShowtimeInfo->muFlags |= KU_SHOWTIME_INFO_FLAG_CRASH_MAGNET;
                }
            }

            // 0x8271F9B8..0x8271F9D8: the slot is kept only if something flagged it.
            if (lpShowtimeInfo && lpShowtimeInfo->muFlags != 0)
            {
                ++muShowtimeVehicleInfoCount;
            }
        }

        // [DIAG] BRN_TRAFFIC_DIAG -- NOT IN THE X360 BINARY. Dispatch witness for the live case
        // (tests/FxTraffic2StompeesLive.ps1): the first Showtime frames, then every frame that
        // published a stompee or a Showtime slot, capped.
    }
}

// -------------------------------------------------------------------------------------------------
// @0x8271FA18  TrafficEntityModule::GenerateNearbyParkedTrafficOutput
//   r3 this, r4 lpInput (InputBuffer_PreScene), r5 lpOutput (OutputBuffer_PreScene).
//
//   0x8271FA38  `lbzx r11, this, 0x717E5` ; 0x8271FA40 `beq out` -- mbPlayerIsPowerParking; nothing
//               is written (not even the count) while the player is not power parking
//   0x8271FA58  four FLT_MAX seeds (flt_820BA23C == 0x7F7FFFFF): closest / second / angle / perp
//   0x8271FA64  for luIndex < KU_MAX_STATIC_TRAFFIC (0xC7); the inlined GetStaticVehicle's
//               "luIndex < KU_MAX_STATIC_TRAFFIC" (.h 2426) assert is hoisted to the first pass
//   0x8271FAAC  maVehicles[400 + luIndex]: `lbz +5 & 1` alive, else skip ; `lbz +7 & 0x10`
//               (mxEffectState bit 4 == IsAlarmOn) set -> skip ; Vehicle::IsCrashing -> skip
//   0x8271FAE8  GetStaticTrafficParam(luIndex) ; GetIndexInHull ; GetHull ; TrafficEntityModule::
//               GetHull((u16)) ; Hull::GetStaticVehicle((u8)) ; `lbz +0x43 & 1` (muFlags bit 0) -> skip
//   0x8271FB30  GetVehicleIndexFromStaticIndex ; per candidate GetActiveRaceCarOutputInterface()
//               ->GetPlayerPosition() (sub_823102F0) and ->GetPlayerDirection() (sub_82310398)
//   0x8271FB84  maVehicleTransforms[luVehicle] rows 3 (+0x1ECB0, position) and 2 (+0x1ECA0, At)
//   0x8271FB90  CheckVehicleForPowerPark(v1 playerPos, v2 playerDir, v3 vehPos, v4 vehDir,
//               r3..r6 = &closest, &second, &angle, &perp) ; true -> ++count
//   0x8271FBB8  GetTrafficToRaceCarInterface_PreScene (0x82710DD0) ; stw count +0x20C ;
//               stfs +0x210/+0x214/+0x218/+0x21C == SetNearbyParkedTrafficData
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::GenerateNearbyParkedTrafficOutput(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                                            BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    if (!mbPlayerIsPowerParking)
        return;

    // Locals and lexical blocks are the DWARF's (BrnTrafficUnity, BrnTrafficEntityModule.cpp:3848..3879).
    u32 luNearbyStaticVehicleCount = 0;                     // :3848
    f32 lfClosestDistanceSq        = rw::math::fpu::MAX_FLOAT;               // :3850  flt_820BA23C
    f32 lfSecondClosestDistanceSq  = rw::math::fpu::MAX_FLOAT;               // :3851
    f32 lfClosestAngleDiff         = rw::math::fpu::MAX_FLOAT;               // :3852
    f32 lfClosestPerpendicularDist = rw::math::fpu::MAX_FLOAT;               // :3853

    for (u32 luStaticVehicleIdx = 0; luStaticVehicleIdx < KU_MAX_STATIC_TRAFFIC; ++luStaticVehicleIdx)   // :3849
    {
        const Vehicle* const lpStaticVehicle = GetStaticVehicle(luStaticVehicleIdx);                   // :3857
        if (lpStaticVehicle->IsAlive() && !lpStaticVehicle->IsAlarmOn() && !lpStaticVehicle->IsCrashing())
        {
            const StaticTrafficParam* const lpStaticParam = GetStaticTrafficParam(luStaticVehicleIdx);  // :3862
            // The console fetches GetIndexInHull (0x8271FAF0) before GetHull (0x8271FAFC); both are
            // pure getters, so the order is not observable.
            const u8 luFlags = GetHull(lpStaticParam->GetHull())
                                   ->GetStaticVehicle(lpStaticParam->GetIndexInHull())->muFlags;         // :3864
            if ((luFlags & KU8_STATIC_VEHICLE_FLAG_DIVERGENT_ONLY) == 0)
            {
                const u32 luVehicleIdx = GetVehicleIndexFromStaticIndex(luStaticVehicleIdx);             // :3871
                const Vector3& lPlayerPos  = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition();   // :3873
                const Vector3& lPlayerDir  = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerDirection();  // :3875
                const Vector3& lVehiclePos = maVehicleTransforms[luVehicleIdx].Pos();                    // :3877 row 3
                const Vector3& lVehicleDir = maVehicleTransforms[luVehicleIdx].At();                     // :3879 row 2

                if (BrnWorld::CheckVehicleForPowerPark(lPlayerPos, lPlayerDir, lVehiclePos, lVehicleDir,
                                                       lfClosestDistanceSq, lfSecondClosestDistanceSq,
                                                       lfClosestAngleDiff, lfClosestPerpendicularDist))
                {
                    ++luNearbyStaticVehicleCount;
                }
            }
        }
    }

    lpOutput->GetTrafficToRaceCarInterface_PreScene()->SetNearbyParkedTrafficData(
        luNearbyStaticVehicleCount, lfClosestDistanceSq, lfSecondClosestDistanceSq,
        lfClosestAngleDiff, lfClosestPerpendicularDist);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HandleIncomingNetworkData  @ 0x82741AF8   (.cpp 3905; crash parity
// FX-NETCRASH, online hull set piece 3, 2026-09-25)
//
// Caller: PreSceneUpdate's E_STATE_RUNNING arm (0x8274ABBC), before its IsPaused() test.
//   assert(lpInput != NULL)                                     (.cpp 4011)
//   if (!mbAllowDivergentBehaviour)                              (lbzx +0x717E7)
//     mbNetworkHasDetectedDivergence = network input ->mbDiverged   (lbz 0x6C -> stbx +0x72B54)
//     for each ActivateHullEvent e of its queue (0x82709B50 GetEvent, `lwz 8` the length):
//       assert(e.arc >= 0) (.cpp 4031) ; assert(e.arc < 8) (.cpp 4032) ;
//       assert(e.arc != meLocalPlayerIndex) (.cpp 4033)
//       AddPredictedHullChange({ e.arc, (u16)e.hull, (u16)e.frame })
// The queue is what TrafficManager::_HullSyncMessageArrivedCallback fills (ActivateHull) with a
// peer's broadcasts, carried over by BridgeInputToEntityModules / SetTrafficNetworkInputInterface.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandleIncomingNetworkData(const BrnTrafficIO::InputBuffer_PreScene* lpInput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", KAC_ARTIST_ASSERT_SOURCE, 4011);   // baked .cpp 4011

    if (mbAllowDivergentBehaviour)
    {
        return;
    }

    mbNetworkHasDetectedDivergence = lpInput->GetTrafficNetworkInputInterface()->HasDiverged();

    // DWARF BrnTrafficUnity.cpp:13420..: lpActivateHullEvents (:3917, a pointer), liEvent (:3918), and in the
    // loop block lEvent (:3921, `const ActivateHullEvent` BY VALUE) and lInfo (:3925); the interface getter
    // is called twice (the divergence flag, then the queue).
    const BrnTrafficIO::TrafficNetworkInputInterface::ActivateHullQueue* lpActivateHullEvents =
        &lpInput->GetTrafficNetworkInputInterface()->GetActivateHullQueue();
    for (s32 liEvent = 0; liEvent < lpActivateHullEvents->GetLength(); ++liEvent)
    {
        const BrnTrafficIO::ActivateHullEvent lEvent = lpActivateHullEvents->GetEvent(liEvent);

        CGS_ASSERT_AT(lEvent.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "lEvent.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_ARTIST_ASSERT_SOURCE, 4031);       // .cpp 4031
        CGS_ASSERT_AT(lEvent.meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "lEvent.meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_ARTIST_ASSERT_SOURCE, 4032);    // .cpp 4032
        CGS_ASSERT_AT(lEvent.meActiveRaceCarIndex != meLocalPlayerIndex,
                   "lEvent.meActiveRaceCarIndex != meLocalPlayerIndex", KAC_ARTIST_ASSERT_SOURCE, 4033);             // .cpp 4033

        HullChangeInfo lInfo;
        lInfo.meActiveRaceCarIndex = lEvent.meActiveRaceCarIndex;
        lInfo.muNewActiveHull      = lEvent.muNewActiveHull;
        lInfo.muUpdateFrame        = static_cast<u16>(lEvent.muUpdateFrame);

        AddPredictedHullChange(lInfo);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillTrafficOnStartGridWholeSale   (35 insns)
//
// Three byte/word tests, then the cylinder kill with lbIncludeStatic = true (`li r6, 1`), so
// parked cars go too. The two float arguments ride f1/f2 and take the r4/r5 slots; the Vector3
// rides v1 and is preserved across the IsDecisionFrame call.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillTrafficOnStartGridWholeSale(Vector3 lPlayerPosition)
{
    if (mbAtStartLineSoProtectRaceCarsFromTraffic
        && meState == E_STATE_RUNNING
        && IsDecisionFrame())
    {

        {
            KillAllTrafficInCylinder(lPlayerPosition, KF_START_GAME_MODE_KILL_RADIUS_WHOLESALE,
                                     KF_RESET_ON_TRACK_KILL_HALFHEIGHT, true);
        }

    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::KillAllTrafficInCylinder  @0x82741C58  (121 insns)
//   DWARF BrnTrafficEntityModule.h:1788 -- `void KillAllTrafficInCylinder(Vector3, float32_t,
//   float32_t, bool)`, parameters unnamed. ABI from the prologue: r3 this, v1 the centre
//   (spilled at 0x82741C8C), f1 the radius (squared at 0x82741C7C), f2 the height (f29), r6 the
//   bool (r24) -- f1/f2 consume the r4/r5 slots.
//
// Six console callers (xrefs_to): HandleExternalRequests, HandlePrepareForModeAction,
// HandleResetRaceCarEvents, UpdateEventStarts, KillTrafficOnStartGridWholeSale, UnhideAllTraffic.
//
//   0x82741CD4  `lbz 1(r30)` == vehicle byte +5 (mxFlags) & E_FLAG_ALIVE -- a dead car is skipped
//   0x82741CE8  unless the bool is set, `lbz 0(r30)` == byte +4 (muSpecies) & 0xF == 1
//               (E_SPECIES_STATIC) skips a parked car -- the vehicle's own species byte, i.e.
//               IsOfStaticSpecies(), not the index-range GetVehicleSpecies()
//   0x82741D4C  maVehicleTransforms[i].wAxis (this+0x1ECB0+64*i), behind the inlined
//               GetVehicleTransform's second .h 2459 bound assert (0x82741D20)
//   0x82741D70  offset = pos - centre ; `vrlimi128 v0, splat(flt_82001CC0 == 0.0f), 4` zeroes Y ;
//               vmsum3fp128 ; `vcmpgtfp.` against splat(r*r): OUTSIDE when d^2 > r^2
//   0x82741DBC  |pos.y - centre.y| (vslw sign mask + vandc) `vcmpgefp.` splat(height):
//               OUTSIDE when |dy| >= height
//   0x82741E10  RemoveVehicle(i)
// Both compares read CR6's all-lanes bit over splatted operands, i.e. scalar predicates.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::KillAllTrafficInCylinder(Vector3 lCentre, f32 lfRadius, f32 lfHalfHeight, bool lbKillStatic)
{
    f32 lfRadiusSquared = lfRadius * lfRadius;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        Vehicle* lpVehicle = GetVehicle(luVehicle);

        bool lbKillVehicle = false;
        if (lpVehicle->IsAlive())
        {
            if (!lbKillStatic)
            {
                lbKillVehicle = !lpVehicle->IsOfStaticSpecies();
            }
            else
            {
                lbKillVehicle = true;
            }
        }

        if (lbKillVehicle)
        {
            Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();
            Vector3 lDiffXZ = lVehiclePos - lCentre;
            lDiffXZ.Y() = 0.0f;
            if (rw::math::vpu::MagnitudeSquared(lDiffXZ) > lfRadiusSquared)
            {
                continue;
            }
            if (rw::math::vpu::Abs(lVehiclePos.Y() - lCentre.Y()) >= lfHalfHeight)
            {
                continue;
            }
            RemoveVehicle(luVehicle);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillAllTrafficInCylinderWhenCameraIsNotLooking  (DWARF .cpp:4062, locals :4064 .. :4066)
// The cylinder kill, unless the last camera is nearer than the distance and has the centre behind it.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillAllTrafficInCylinderWhenCameraIsNotLooking(const Vector3 lCentre, f32 lfRadius, f32 lfHalfHeight,
                                                                         bool lbKillStatic, const VecFloat lfMinDistFromCameraSq)
{
    const Matrix44Affine lCameraMatrix = mCameraLastFrame.GetTransform();
    const Vector3  lDiff    = lCentre - lCameraMatrix.Pos();
    const VecFloat lfDistSq = rw::math::vpu::Dot(lDiff, lDiff);
    if (lfDistSq >= lfMinDistFromCameraSq || rw::math::vpu::Dot(lDiff, lCameraMatrix.At()) > rw::math::vpu::GetVecFloat_Zero())
    {
        KillAllTrafficInCylinder(lCentre, lfRadius, lfHalfHeight, lbKillStatic);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HandleExternalRequests  @ 0x8274B660   PARTIAL
//
// Caller: PostPhysicsUpdate @0x8274E6D0, before the state machine runs.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandleExternalRequests(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
    BrnTrafficIO::OutputBuffer_PostPhysics*      lpOutput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 5833);
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5834);

    const BrnTrafficIO::InputBuffer_PostPhysics::GameActionQueueStorage* lpGameActionQueue = lpInput->GetGameActionQueue();

    const CgsModule::Event* lpAction;
    s32 liActionSize;
    s32 liActionType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);
    while (lpAction != NULL)
    {
        switch (liActionType)
        {
        case BrnGameState::GameStateModuleIO::E_ACTION_PREPARE_FOR_MODE:
        {
            const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPFMAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::PrepareForModeAction*>(lpAction);
            CGS_ASSERT_AT(lpPFMAction != 0, "lpPFMAction != NULL", CGS_ARTIST_FILE, 5852);
            if (lpPFMAction->IsFirstPrepareForMode())
            {
                HandlePrepareForModeAction(lpInput, lpPFMAction);
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_SET_TRAFFIC_SCALE_BASED_ON_RANK:
        {
            const BrnGameState::GameStateModuleIO::SetTrafficScaleBasedOnRankAction* lpSetTrafficScaleBasedOnRankAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::SetTrafficScaleBasedOnRankAction*>(lpAction);
            CGS_ASSERT_AT(lpSetTrafficScaleBasedOnRankAction != NULL, "lpSetTrafficScaleBasedOnRankAction != NULL", CGS_ARTIST_FILE, 5866);
            mfBaseDensityScale = lpSetTrafficScaleBasedOnRankAction->mfTrafficScale;
            if (mbAllowDivergentBehaviour)
            {
                mfGameModeDensityScale = mfBaseDensityScale;
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_WAIT_FOR_STREAMING:
            // Starting up or tearing down answers later, from PostPhysicsUpdate; anything else is ready now.
            if ((meState == E_STATE_TEARING_DOWN || meState == E_STATE_STARTING_UP) && !mbDEBUGTurnTrafficOff)
            {
                mbWaitingForStreaming = true;
            }
            else
            {
                BrnGameState::GameStateModuleIO::StreamingCompleteEvent lEvent;
                lEvent.meModule = BrnGameState::GameStateModuleIO::StreamingCompleteEvent::E_MODULE_TRAFFIC_ENTITY;
                lpOutput->GetGameEventQueue()->AddGameEvent(lEvent);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_STOP_MODE_INTRO:
            if (mbGameModeClearsTraffic && mbAllowDivergentBehaviour)
            {
                const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface =
                    lpInput->GetActiveRaceCarOutputInterface();
                for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                     leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                     leActiveRaceCarIndex++)
                {
                    if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
                    {
                        KillAllTrafficInCylinder(
                            lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mTransform.Pos(),
                            KF_START_GAME_MODE_KILL_RADIUS, KF_RESET_ON_TRACK_KILL_HALFHEIGHT, true);
                    }
                }
            }
            if (!mbIsOnlineGameMode)
            {
                mbAtStartLineSoProtectRaceCarsFromTraffic = false;
            }
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_EMPTY_TRAFFIC_POOL:
        {
            const BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool* lEmptyTrafficPoolEvent =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool*>(lpAction);
            if (lEmptyTrafficPoolEvent->mbEmptyPool)
            {
                CGS_ASSERT_AT(meEmptyTrafficPoolState == E_EMPTYTRAFFICPOOLSTATE_IDLE,
                              "meEmptyTrafficPoolState == E_EMPTYTRAFFICPOOLSTATE_IDLE", CGS_ARTIST_FILE, 5937);
                meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_EMPTYING;
            }
            else
            {
                CGS_ASSERT_AT(meEmptyTrafficPoolState == E_EMPTYTRAFFICPOOLSTATE_EMPTY,
                              "meEmptyTrafficPoolState == E_EMPTYTRAFFICPOOLSTATE_EMPTY", CGS_ARTIST_FILE, 5943);
                meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_FILLING;
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_SET_COUNTDOWN:
        {
            const BrnGameState::GameStateModuleIO::SetCountdownAction* lpSetCountdownAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::SetCountdownAction*>(lpAction);
            const s32 liCountdownDisplay = lpSetCountdownAction->miCountdownDisplay;
            mTrafficLightManager.SetCountdownValue(liCountdownDisplay);

            // An online event comes out of its traffic reset paused; its countdown resumes it.
            if (mbIsOnlineGameMode)
            {
                if (meState == E_STATE_RUNNING && IsPaused())
                {
                    meRunningState = E_RUNNINGSTATE_NORMAL;
                }
                else if (meState == E_STATE_STARTING_UP)
                {
                    meRunningStateToUseAfterStartup = E_RUNNINGSTATE_NORMAL;
                }
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_START_PLAYING_MODE:
            mTrafficLightManager.SetCountdownValue(0);
            CGS_ASSERT_AT(!mbNeedToSetUpLightsForEventStart || mbDEBUGTurnTrafficOff,
                          "!mbNeedToSetUpLightsForEventStart || mbDEBUGTurnTrafficOff", CGS_ARTIST_FILE, 5995);
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_STOP_MODE:
        {
            const BrnGameState::GameStateModuleIO::StopModeAction* lpStopModeAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::StopModeAction*>(lpAction);
            HandleStopModeAction(lpInput, lpStopModeAction);
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_LOCAL_PLAYER_DISCONNECTED:
        case BrnGameState::GameStateModuleIO::E_ACTION_LOCAL_PLAYER_LEFT_GAME:
            if (mbIsOnlineGameMode)
            {
                RestartTraffic();
            }
            break;

        case 110:   // DWARF E_ACTION_KILLZONE (105 there); jump table slot 97 of 0x8274B7F0
        {
            const BrnGameState::GameStateModuleIO::KillzoneAction* lpKZAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::KillzoneAction*>(lpAction);
            if (mbAllowDivergentBehaviour && mbGameModeAllowsKillzones && mbDEBUGEnableKillzones)
            {
                for (u32 luKillzone = 0; luKillzone < lpKZAction->maRegionIds.GetLength(); ++luKillzone)
                {
                    FireKillZone(lpKZAction->maRegionIds[luKillzone]);
                }
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_RESTART_TRAFFIC:
            if (mbIsOnlineGameMode)
            {
                const BrnGameState::GameStateModuleIO::RestartTrafficAction* lpRestartTrafficAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::RestartTrafficAction*>(lpAction);
                CGS_ASSERT_AT(lpRestartTrafficAction, "lpRestartTrafficAction", CGS_ARTIST_FILE, 6055);

                RestartTraffic();

                if (mbActivateOnlineHullsAfterReset && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "TRAF WARNING: Given a new set of hulls to reset after resetting\n";
                }
                mbActivateOnlineHullsAfterReset = true;
                std::memcpy(mau16HullsToActivateAfterReset, lpRestartTrafficAction->mau16ActveHulls,
                            sizeof(mau16HullsToActivateAfterReset));
            }
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_HUD_MESSAGE_DIST_TO_FINISH:
        {
            const BrnGameState::GameStateModuleIO::HUDMessageDistanceToFinishAction* lpDistToFinishAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::HUDMessageDistanceToFinishAction*>(lpAction);
            if (mbAllowDivergentBehaviour && lpDistToFinishAction->mfDistanceToFinish < KF_RACE_END_RAMP_DOWN_DIST)
            {
                mfGameModeDensityScale *= KF_RACE_END_RAMP_DOWN_SCALE;
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_BODY_SHOP_DRIVE_THRU:
        case BrnGameState::GameStateModuleIO::E_ACTION_PAINT_SHOP_DRIVE_THRU:
        case BrnGameState::GameStateModuleIO::E_ACTION_DRIVE_THRU_JUNK_YARD:
        case BrnGameState::GameStateModuleIO::E_ACTION_GAS_STATION_DRIVE_THRU:
            if (!mbIsOnlineGameMode)
            {
                ClearupCrashedTraffic();
                KillAllTrafficInCylinder(mLocalPlayerPosition, KF_VEHICLE_KILL_NEAR_PLAYER_RADIUS_IN_DRIVE_THRU,
                                         KF_VEHICLE_KILL_NEAR_PLAYER_HEIGHT, false);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_SHOWTIME_MODE_SWITCH:
        {
            const BrnGameState::GameStateModuleIO::ShowtimeModeSwitchAction* lpShowtimeAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::ShowtimeModeSwitchAction*>(lpAction);
            if (!lpShowtimeAction->mbEnteringShowtime)
            {
                muCurrentlyPredictedHull = KU_INVALID_HULL;
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECT_READY:
        {
            const BrnGameState::GameStateModuleIO::CarSelectReadyAction* lpCarSelectAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::CarSelectReadyAction*>(lpAction);
            if (lpCarSelectAction->miCarSelectFlow == BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_ONLINE_EVENT_START)
            {
                HideAllTraffic();
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECT_TRANSITION_IN:
        {
            const BrnGameState::GameStateModuleIO::CarSelectTransitionInAction* lpCarSelectTransitionAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::CarSelectTransitionInAction*>(lpAction);
            if (lpCarSelectTransitionAction->mbStart && mbAllowDivergentBehaviour)
            {
                mfTrafficSimRadius     = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.Y();
                mfRenderCullDistanceSq = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.W();
                muMaxVehiclesToRender  = KU_MAX_VEHICLES_TO_RENDER;
                mbInOfflineCarSelect   = true;
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECT_FINISHED:
        {
            const BrnGameState::GameStateModuleIO::CarSelectExitAction* lpCarSelectAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::CarSelectExitAction*>(lpAction);
            if (lpCarSelectAction->mbOnlineCarSelect)
            {
                UnhideAllTraffic();
            }
            else
            {
                KillAllTrafficInCylinder(lpCarSelectAction->mExitSpawnLocation, KF_VEHICLE_KILL_NEAR_PLAYER_RADIUS,
                                         KF_VEHICLE_KILL_NEAR_PLAYER_HEIGHT, false);
                if (mbInOfflineCarSelect)
                {
                    mfTrafficSimRadius     = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.X();
                    mfRenderCullDistanceSq = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.Z();
                    muMaxVehiclesToRender  = KU_MAX_VEHICLES_TO_RENDER_NORMAL_PLAY;
                    mbInOfflineCarSelect   = false;
                }
            }
            break;
        }

        default:
            break;
        }

        liActionType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
    }

    // Leaving picture paradise: clear the traffic round the player unless the camera is close and looking away from him.
    const bool lbLastPictureParadise = mbInPictureParadise;
    mbInPictureParadise = mCameraLastFrame.GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE);
    if (lbLastPictureParadise && !mbInPictureParadise)
    {
        KillAllTrafficInCylinderWhenCameraIsNotLooking(mLocalPlayerPosition, KF_VEHICLE_KILL_NEAR_PLAYER_EXIT_PP,
                                                       KF_VEHICLE_KILL_NEAR_PLAYER_HEIGHT, false,
                                                       KF_VEHICLE_KILL_NEAR_PLAYER_EXIT_PP_MIN_DISTSQ);
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::RemoveVehicle  @0x8272E370  (499 insns)
//   DWARF BrnTrafficEntityModule.h:1797 -- `void RemoveVehicle(uint32_t)`
//
// THE MODULE'S SINGLE KILL ENTRY POINT, and the JUNCTION-FUP RELIEF VALVE this file's
// UpdateJunctionFUP and JunctionFUP_TryClearupNonMovingPhysical have been logging a gate for.
// Eleven callers (xrefs_to on 0x8272E370): UpdateJunctionFUP, JunctionFUP_TryClearupNonMoving-
// Physical, ReturnPhysicalVehicleToTraffic, TryClearupOffscreenTraffic, ClearupCrashedTraffic,
// CleanUpCrashedVehicles, HandleRecycledTraffic, KillAllTrafficInCylinder, FireKillZone,
// HideAllTraffic, PostPhysicsUpdate.
//
// ⚠️ THE PARK NOTES THAT GUARDED THIS WERE WRONG, AND WRONG IN BOTH DIRECTIONS.
// Four sites (_wT1_01.cpp, _wT2_01.cpp, _wT3_02.cpp, _wT5_01.cpp) all named the same three
// blockers -- "GetVehicleSpecies / Vehicle::DetachArticulation /
// StaticTrafficParam::SetShouldBeRemoved are not bodied". Checked against the tree, one by one:
//   * GetVehicleSpecies                      -- bodied, and has been for a while, as a header
//                                               inline in BrnTrafficVehicle.h:419.
//   * Vehicle::DetachArticulation            -- bodied, BrnTrafficVehicle.cpp:1379.
//   * StaticTrafficParam::SetShouldBeRemoved -- bodied, BrnTrafficStaticParam.cpp.
// All three were STALE. Meanwhile the list omitted the two things that actually had to exist:
//   * TrafficEntityModule::EnsureVehicleRemovedFromCrashModule -- called on FOUR of the six
//     exit paths below; landed in this file by the previous wave, which is what made this
//     function reachable at all.
//   * Vehicle::IsOrphan() -- the predicate that selects the WHOLE first arm (0x8272E3DC
//     `lbz r11,5(r30) ; rlwinm r11,r11,0,26,26`). E_FLAG_ORPHAN existed and SetOrphan existed,
//     but nothing could READ the bit. Added to BrnTrafficVehicle.h beside IsAlive/IsPhysical;
//     the console names it itself in the baked assert string "!lpVehicle->IsOrphan()".
// ⇒ The park note was a list of names nobody re-checked. Every one of its three entries had
//   been landed by an earlier wave that never went back to retire the notes.
//
// WHAT IT DOES NOT DO -- worth stating, because two other park notes assume otherwise.
// RemoveVehicle does NOT free a pool slot, does NOT touch the scene/collision registration,
// and does NOT delete a param. It retires LIVENESS (Vehicle::SetDead), retires the crash-module
// bookkeeping, breaks articulation, and MARKS the param -- zombie on the normal path,
// should-be-removed when divergent behaviour is allowed. The recycle and the
// AddForCollision/AddVolumeInstance teardown remain KillDyingVehicleEntities' job, so
// _wT4_01.cpp's stale-collidable PC-safety sweep is NOT retired by this landing.
//
// STRUCTURE, straight off the asm. Three top-level arms, selected before any species test:
//   0x8272E3DC  IsOrphan()                -> loc_8272E9D4, the orphaned-half arm
//   0x8272E3EC  mbAllowDivergentBehaviour -> the "offline, may diverge" species ladder
//   otherwise                             -> loc_8272E728, the ordinary species ladder
// The two ladders differ in three ways and the difference is the whole point of the function:
//   STANDARD: divergent marks the param SetShouldBeRemoved(); ordinary marks it SetZombie().
//   STATIC:   divergent SetShouldBeRemoved();                  ordinary SetZombie().
//   TRAILER:  divergent detaches then kills the trailer immediately and RETURNS; ordinary
//             detaches, calls SetOrphan @0x8272E900, and then FALLS THROUGH to the shared tail
//             which kills it anyway.
// ⛔ THE TRAILER ROW ABOVE SAID THE OPPOSITE FOR ONE COMMIT, AND A REVIEWER CAUGHT IT. It read
// "ordinary detaches and ORPHANS it so a later RemoveVehicle takes the first arm". There is no
// later call: 0x8272E900 `bl SetOrphan` is immediately followed by 0x8272E904 `b loc_8272E9B0`,
// and the tail at 0x8272E9BC is `SetDead(r3 == r30 == the SUBJECT, r4 == r31 == luVehicle)`.
// ⭐ AND THE ORPHAN BIT DOES NOT EVEN SURVIVE THE CALL. Vehicle::SetDead @0x8270E870 is
// `andi. r11, r11, 0xDE` (0x8270EA04) -- 0xDE clears 0x01 (E_FLAG_ALIVE) AND 0x20
// (E_FLAG_ORPHAN). So the ordinary TRAILER arm sets a flag that the next call in the same arm
// erases, and SetOrphan's only lasting effect here is its own internal IsAlive() assert. That
// is a console quirk worth knowing; the comment that hid it was written by the very wave that
// spent its first hour on four OTHER notes saying things their own code contradicted.
// The default (species >= 3) arms differ too: the divergent one RETURNS after the assert
// (0x8272E48C `b __restgprlr_20`), the ordinary one FALLS THROUGH to the shared
// SetDead + EnsureVehicleRemovedFromCrashModule tail at loc_8272E9B0 (0x8272E80C `b`).
//
// The two SoA references are the console's `this + 0x282D0` (mVehicleSoaData, built as
// `lis 2 ; ori 0x82D0` at 0x8272E49C/0x8272E784 and as `addis 3 ; addi -0x7D30` at
// 0x8272E6DC/0x8272E9FC -- the same address twice) and `this + 0x3D700` (mParamSoaData,
// `addis 4 ; addi -0x2900` at 0x8272E91C). Both are reached by name here.
//
// The console composes four of the asserts through CgsDev::StrStream. Per this tree's
// convention (see GetTrailerVehicle's "Out of range trailer vehicle") the baked literal
// prefix is kept as the CGS_ASSERT message and the streamed tail is documented inline; the
// CONDITION is transcribed exactly.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::RemoveVehicle(u32 luVehicle)
{
    // 0x8272E388..0x8272E3CC. TWO asserts fire here on the console, back to back: this one and
    // the `luIndex < KU_MAX_TOTAL_TRAFFIC` baked at BrnTrafficEntityModule.h:2459, which is
    // GetVehicle's own bound -- the compiler inlined that one accessor at this site
    // (`addi r11,r31,0x55 ; slwi r11,r11,7 ; add r30,r11,r23`) while calling it out of line
    // everywhere else in the same function. Our GetVehicle carries the second assert.
    CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 4190);  // .cpp 4190

    Vehicle* lpVehicle = GetVehicle(luVehicle);

    if (!lpVehicle->IsOrphan())
    {
        // ========================================================================================
        // ARM 2 -- 0x8272E3EC..0x8272E724. mbAllowDivergentBehaviour (+0x717E7) is the offline /
        // single-player switch: the module is free to make the world diverge from what a remote
        // peer would see, so a removal is IMMEDIATE and the param is flagged should-be-removed.
        // ========================================================================================
        if (mbAllowDivergentBehaviour)
        {
            switch (GetVehicleSpecies(luVehicle))                               // 0x8272E404
            {
            case Vehicle::E_SPECIES_STANDARD:                                   // loc_8272E5CC
                GetParam(luVehicle)->SetShouldBeRemoved();                      // 0x8272E5D8

                if (lpVehicle->GetTrailerIndex() != static_cast<u16>(KU_INVALID_VEHICLE))
                {
                    u32 luTrailer = lpVehicle->GetTrailerIndex();
                    Vehicle* lpTrailer = GetVehicle(luTrailer);

                    CGS_ASSERT_STREAM_AT(lpTrailer->GetCabIndex() == luVehicle,
                        "Mismatched artic parts: cab id=" << luVehicle << ", thinks trailer is " << lpVehicle->GetTrailerIndex()
                            << ", trailer thinks cab is " << lpTrailer->GetCabIndex(),
                        CGS_ARTIST_FILE, 4216);
                    CGS_ASSERT_AT(lpTrailer->IsAlive(), "lpTrailer->IsAlive()", CGS_ARTIST_FILE, 4218);   // .cpp 4218

                    lpTrailer->DetachArticulation(luTrailer, mVehicleSoaData);  // 0x8272E6F0
                    lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);  // 0x8272E700
                    lpTrailer->SetDead(luTrailer, mVehicleSoaData);             // 0x8272E710
                    EnsureVehicleRemovedFromCrashModule(luTrailer);             // 0x8272E71C
                }
                // ⚠️ NOTE: this arm returns WITHOUT killing lpVehicle itself. The param is flagged
                // and the pool sweep does the rest; only the TRAILER half is killed outright.
                return;

            case Vehicle::E_SPECIES_STATIC:                                     // loc_8272E5B4
                GetStaticTrafficParamFromFullV(luVehicle)->SetShouldBeRemoved(); // 0x8272E5C0
                return;

            case Vehicle::E_SPECIES_TRAILER:                                    // loc_8272E490
                if (lpVehicle->GetCabIndex() != static_cast<u16>(KU_INVALID_VEHICLE))
                {
                    u32 luCab = lpVehicle->GetCabIndex();
                    Vehicle* lpCab = GetVehicle(luCab);

                    CGS_ASSERT_STREAM_AT(lpCab->GetTrailerIndex() == luVehicle,
                        "Mismatched artic parts: trailer id=" << luVehicle << ", thinks cab is " << lpVehicle->GetCabIndex()
                            << ", cab thinks trailer is " << lpCab->GetTrailerIndex(),
                        CGS_ARTIST_FILE, 4246);

                    lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);  // 0x8272E57C
                    lpCab->DetachArticulation(luCab, mVehicleSoaData);          // 0x8272E58C
                }
                // loc_8272E590 -- and here the trailer IS killed.
                lpVehicle->SetDead(luVehicle, mVehicleSoaData);                 // 0x8272E59C
                EnsureVehicleRemovedFromCrashModule(luVehicle);                 // 0x8272E5A8
                return;

            default:
                CGS_FAIL_STREAM_AT("Traffic vehicle " << luVehicle << " has unknown species " << GetVehicleSpecies(luVehicle),
                    CGS_ARTIST_FILE, 4261);
                return;
            }
        }

        // ========================================================================================
        // ARM 3 -- loc_8272E728. The ordinary (network-safe) path: mark the param a ZOMBIE and let
        // the shared tail retire the vehicle. Every species arm here falls through to that tail, so
        // the subject is always killed -- including the TRAILER arm, which calls SetOrphan first
        // and then has the orphan bit cleared again by SetDead's 0xDE mask. See the banner.
        // ========================================================================================
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 4269);
        CGS_ASSERT_AT(!lpVehicle->IsOrphan(), "!lpVehicle->IsOrphan()", CGS_ARTIST_FILE, 4270);

        switch (GetVehicleSpecies(luVehicle))                                   // 0x8272E780
        {
        case Vehicle::E_SPECIES_STANDARD:                                       // loc_8272E91C
            GetParam(luVehicle)->SetZombie(luVehicle, mParamSoaData);           // 0x8272E938

            // ⚠️ NO mismatch assert in this arm -- the console does not check the back-reference
            // here, only in the three arms above. Transcribed as written.
            if (lpVehicle->GetTrailerIndex() != static_cast<u16>(KU_INVALID_VEHICLE))
            {
                u32 luTrailer = lpVehicle->GetTrailerIndex();
                Vehicle* lpTrailer = GetVehicle(luTrailer);

                lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);      // 0x8272E980
                lpTrailer->DetachArticulation(luTrailer, mVehicleSoaData);      // 0x8272E990
                lpTrailer->SetDead(luTrailer, mVehicleSoaData);                 // 0x8272E9A0
                EnsureVehicleRemovedFromCrashModule(luTrailer);                 // 0x8272E9AC
            }
            break;

        case Vehicle::E_SPECIES_STATIC:                                        // loc_8272E908
            GetStaticTrafficParamFromFullV(luVehicle)->SetZombie();            // 0x8272E914
            break;

        case Vehicle::E_SPECIES_TRAILER:                                       // loc_8272E810
            if (lpVehicle->GetCabIndex() != static_cast<u16>(KU_INVALID_VEHICLE))
            {
                u32 luCab = lpVehicle->GetCabIndex();
                Vehicle* lpCab = GetVehicle(luCab);

                CGS_ASSERT_STREAM_AT(lpCab->GetTrailerIndex() == luVehicle,
                    "Mismatched artic parts: trailer id=" << luVehicle << ", thinks cab is " << luCab
                        << ", cab thinks trailer is " << lpCab->GetTrailerIndex(),
                    CGS_ARTIST_FILE, 4311);

                lpCab->DetachArticulation(luCab, mVehicleSoaData);              // 0x8272E8E8
                lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);      // 0x8272E8F8
                lpVehicle->SetOrphan();                                         // 0x8272E900
            }
            break;

        default:
            CGS_FAIL_STREAM_AT("Traffic vehicle " << luVehicle << " has unknown species " << GetVehicleSpecies(luVehicle),
                CGS_ARTIST_FILE, 4322);
            break;
        }

        // loc_8272E9B0 -- the shared tail of arm 3.
        lpVehicle->SetDead(luVehicle, mVehicleSoaData);                         // 0x8272E9BC
        EnsureVehicleRemovedFromCrashModule(luVehicle);                         // 0x8272E9C8
    }
    else
    {
        // ========================================================================================
        // ARM 1 -- loc_8272E9D4. An ORPHAN: a trailer whose cab has already gone. There is nothing
        // left to co-ordinate, so it dies immediately, regardless of mbAllowDivergentBehaviour.
        // ========================================================================================
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 4335);

        lpVehicle->SetDead(luVehicle, mVehicleSoaData);                     // 0x8272EA10
        EnsureVehicleRemovedFromCrashModule(luVehicle);                     // 0x8272EA1C

        // 0x8272EA24..0x8272EA2C `cmpwi cr6, r3, 0 ; bne` -- ONLY a standard vehicle goes on to
        // look for a trailer. (A trailer that is itself an orphan has no cab by definition, and
        // GetTrailerIndex asserts IsOfStandardSpecies(), so the species test is load-bearing.)
        if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STANDARD)
        {
            if (lpVehicle->GetTrailerIndex() != static_cast<u16>(KU_INVALID_VEHICLE))
            {
                u32 luTrailer = lpVehicle->GetTrailerIndex();
                Vehicle* lpTrailer = GetVehicle(luTrailer);

                CGS_ASSERT_STREAM_AT(lpTrailer->GetCabIndex() == luVehicle,
                    "Mismatched artic parts: cab id=" << luVehicle << ", thinks trailer is " << luTrailer
                        << ", trailer thinks cab is " << lpTrailer->GetCabIndex(),
                    CGS_ARTIST_FILE, 4350);

                lpTrailer->DetachArticulation(luTrailer, mVehicleSoaData);  // 0x8272EB04
                lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);  // 0x8272EB14
                lpTrailer->SetDead(luTrailer, mVehicleSoaData);             // 0x8272EB24
                EnsureVehicleRemovedFromCrashModule(luTrailer);             // 0x8272EB30
            }
        }
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::EnsureVehicleRemovedFromCrashModule  @0x8271FBE8  (185 insns)
//
// The console's four callers (xrefs_to 0x8271FBE8) all reach it: RemoveVehicle, and -- since
// G58-X2/X3/X4 (2026-09-23) retired their stale "no body" gates -- StopVehicleBeingPhysical
// (0x8271FFA4), KillParam (0x82722324 / 0x827223A0) and StaticVehicles_KillParam (0x82721E18).
// Offline, KillParam and StaticVehicles_KillParam are the main release: RemoveVehicle's
// divergent STANDARD and STATIC arms only flag the param should-be-removed.
//
// Every offset in it resolves by name:
//   +164480 == mVehiclesAddedToCrashModule       (:634, the FastBitArray<601> immediately
//              before mVehicleSoaData -- 164560 minus one 80-byte set)
//   +359992 == maRecentlyRemovedVehicles         (:681; maNewRemovedVehicles is at +0x57F7C
//              and an Array<u16,160> is 324 bytes, so 0x57F7C - 0x144 == 0x57E38 == 359992)
//   +360640 == maRecentlyRecoveredSlammedTraffic (:683 == 0x580C0, and the console's own
//              assert string at .cpp 4389 names it)
//   Vehicle +0x01 == muCrashTrafficType, tested against 3 == eCrashTrafficType_Slammed and
//              reset to -1 == eCrashTrafficType_Invalid.
// ⚠️ The console reads that byte BARE (`lbz r11,1(r35) ; cmplwi cr6, r11, 3`). Vehicle's
// IsRecoveringFromSlam() tests the same byte but also asserts IsPhysical(), and this function
// runs while a vehicle is being taken OUT of physics -- so it uses the unasserted accessor,
// the same distinction GetOtherHalfIndex draws against GetCabIndex.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::EnsureVehicleRemovedFromCrashModule(u32 luVehicle)
{
    CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                  "luVehicle < KU_MAX_TOTAL_TRAFFIC", KAC_ARTIST_ASSERT_SOURCE, 4371);

    // 0x8271FC3C..0x8271FD5C. The IsBitSet / UnSetBit pair carries the console's two
    // CgsFastBitArray.h range asserts (h:396 and h:452), streamed with the index.
    if (mVehiclesAddedToCrashModule.IsBitSet(luVehicle))
    {
        mVehiclesAddedToCrashModule.UnSetBit(luVehicle);
        maRecentlyRemovedVehicles.Append(static_cast<u16>(luVehicle));
    }

    // 0x8271FD84 -- the inlined GetVehicle, assert baked at BrnTrafficEntityModule.h:2459.
    Vehicle* const lpVehicle = GetVehicle(luVehicle);

    // 0x8271FD98..0x8271FE0C. A car that was mid-slam-recovery has to be told the recovery is
    // over, or the slam bookkeeping keeps a dead index.
    if (lpVehicle->GetCrashTrafficTypeRaw() ==
        static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Slammed))
    {
        CGS_ASSERT_AT(!maRecentlyRecoveredSlammedTraffic.Contains(static_cast<u16>(luVehicle)),
                      "!maRecentlyRecoveredSlammedTraffic.Contains( luVehicle )", KAC_ARTIST_ASSERT_SOURCE, 4389);
        maRecentlyRecoveredSlammedTraffic.Append(static_cast<u16>(luVehicle));
        lpVehicle->SetCrashTrafficType(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillDyingVehicleEntities  @ 0x82741E40   (.cpp 4410..4438)
//
// Candidate set: NOT alive AND still holding any registration
// (articulated | collidable | physical | has-entity), walked with the FastBitArray
// iterator; each hit is handed to KillDyingVehicleEntity with the live iterator, exactly
// as UpdateParams_UpdateDead hands its own. The head also computes "no vehicle is alive
// at all" from mAliveVehicles' backing words and publishes it into mbAllVehiclesDead
// (+464908) at the tail -- the TEARING_DOWN state machine's exit condition.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillDyingVehicleEntities(BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 4410);

    bool lbAllVehiclesDead = mVehicleSoaData.mAliveVehicles.IsZero();

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_NotAlive;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
    lVehicles_NotAlive.SetInverse(mVehicleSoaData.mAliveVehicles);

    // Dead vehicles that still hold a registration somewhere.
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Interesting;
    lVehicles_Interesting.SetOr(mVehicleSoaData.mArticulatedVehicles, mVehicleSoaData.mCollidableVehicles);
    lVehicles_Interesting.SetOr(lVehicles_Interesting, mVehicleSoaData.mPhysicalVehicles);
    lVehicles_Interesting.SetOr(lVehicles_Interesting, mVehicleSoaData.mVehiclesWithEntities);
    lVehicles_Interesting.SetAnd(lVehicles_Interesting, lVehicles_NotAlive);

    for (lItVehicle = lVehicles_Interesting.Begin();
         lItVehicle != lVehicles_Interesting.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        CGS_ASSERT_AT(!GetVehicle(luVehicle)->IsAlive(), "!GetVehicle( luVehicle )->IsAlive()", CGS_ARTIST_FILE, 4434);
        KillDyingVehicleEntity(luVehicle, lItVehicle, lpOutput);
    }

    mbAllVehiclesDead = lbAllVehiclesDead;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillDyingVehicleEntity  @ 0x8272EB40   (.cpp 4457..4546)
//
// Tears down every registration one dead vehicle still holds, one arm per SoA bit:
// articulation detach, physics demotion, collision volumes, scene entity; then, when
// anything was torn down and the vehicle is the trailer, parks the trailer id in its own
// purgatory (the same {index, 5 decision frames} record the param pool uses).
//
// The FastBitArray accessor asserts that pepper the console body (CgsFastBitArray.h:235/
// :250/:251/:282/:284/:314/:316/:374/:415) live inside the committed IsBitSet/Iterator
// bodies and are not repeated here.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillDyingVehicleEntity(
    u32 luVehicle,
    const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lItVehicle,
    BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(luVehicle == static_cast<u32>(lItVehicle.GetIndex()),
               "luVehicle == (uint32_t)lItVehicle.GetIndex()", CGS_ARTIST_FILE, 4457);                  // .cpp 4457

    bool lbRemovedThings = false;

    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 4463);                                            // .cpp 4463

    // 0x8272EC30 `lbz +10885 & 0x20` on the 128-byte vehicle record -- E_FLAG_ORPHAN.
    CGS_ASSERT_AT(!GetVehicle(luVehicle)->IsOrphan(),
               "A vehicle died while still being an orphan", CGS_ARTIST_FILE, 4464);                    // .cpp 4464

    // ---- arm 1: articulation (mArticulatedVehicles, +164880) ---------------------------
    if (mVehicleSoaData.mArticulatedVehicles.IsBitSet(lItVehicle))
    {
        // ARTIST 8272EF54..8272F09C. A surviving trailer becomes an orphan;
        // a dying trailer instead requires its cab to be alive. Assertions do not
        // gate the original detach calls.
        Vehicle* lpVehicle = GetVehicle(luVehicle);
        if (lpVehicle->IsOfStandardSpecies())
        {
            CGS_ASSERT_AT(lpVehicle->GetTrailerIndex() != KU_INVALID_VEHICLE,
                       "lpVehicle->GetTrailerIndex() != KU_INVALID_VEHICLE", CGS_ARTIST_FILE, 4478);
            u32 luTrailer = lpVehicle->GetTrailerIndex();
            Vehicle* lpTrailer = GetVehicle(luTrailer);
            if (lpTrailer->IsAlive())
            {
                lpTrailer->SetOrphan();
                lpTrailer->DetachArticulation(luTrailer, mVehicleSoaData);
            }
        }
        else
        {
            CGS_ASSERT_AT(lpVehicle->IsOfTrailerSpecies(), "lpVehicle->IsOfTrailerSpecies()", CGS_ARTIST_FILE, 4490);
            CGS_ASSERT_AT(lpVehicle->GetCabIndex() != KU_INVALID_VEHICLE,
                       "lpVehicle->GetCabIndex() != KU_INVALID_VEHICLE", CGS_ARTIST_FILE, 4491);
            u32 luCab = lpVehicle->GetCabIndex();
            Vehicle* lpCab = GetStandardVehicle(luCab);
            CGS_ASSERT_AT(lpCab->IsAlive(), "lpCab->IsAlive()", CGS_ARTIST_FILE, 4495);
            lpCab->DetachArticulation(luCab, mVehicleSoaData);
        }
        lpVehicle->DetachArticulation(luVehicle, mVehicleSoaData);
    }

    // ---- arm 2: physics demotion (mPhysicalVehicles, +164800) --------------------------
    if (mVehicleSoaData.mPhysicalVehicles.IsBitSet(lItVehicle))
    {
        // 0x8272F1D4: Array<u16,160>::EraseInstancesOf on this+0x580C0 ==
        // maRecentlyRecoveredSlammedTraffic (:683; the array after maNewRemovedVehicles'
        // attested +0x57F7C).
        maRecentlyRecoveredSlammedTraffic.EraseInstancesOf(static_cast<u16>(luVehicle));

        CGS_ASSERT_AT(GetVehicle(luVehicle)->IsPhysical(),
                   "GetVehicle( luVehicle )->IsPhysical()", CGS_ARTIST_FILE, 4513);                     // .cpp 4513

        // `li r5, 0` -- the physics-removal half runs (maNewRemovedVehicles Append).
        StopVehicleBeingPhysical(luVehicle, false);
        lbRemovedThings = true;
    }

    // ---- arm 3: collision volumes (mCollidableVehicles, +164720) -----------------------
    if (mVehicleSoaData.mCollidableVehicles.IsBitSet(lItVehicle))
    {
        CGS_ASSERT_AT(GetVehicle(luVehicle)->IsCollidable(),
                   "GetVehicle( luVehicle )->IsCollidable()", CGS_ARTIST_FILE, 4526);                   // .cpp 4526
        CGS_ASSERT_AT(GetVehicle(luVehicle)->HasEntity(),
                   "GetVehicle( luVehicle )->HasEntity()", CGS_ARTIST_FILE, 4527);                      // .cpp 4527

        // The console rebuilds the id for each call (two SetEntityIDEntityIndex runs).
        lpOutput->GetSceneInputInterface()->RemoveForCollision(
            MakeTrafficVolumeInstanceId(luVehicle));
        lpOutput->GetSceneInputInterface()->RemoveVolumeInstance(
            MakeTrafficVolumeInstanceId(luVehicle));

        // SetCollidable takes the ITERATOR (its body ANDCs the iterator's cached mask into
        // the SoA word), matching the console's r5.
        Vehicle* lpVehicle = GetVehicle(luVehicle);
        lpVehicle->SetCollidable(false, lItVehicle, mVehicleSoaData);
        lbRemovedThings = true;
    }

    // ---- arm 4: the scene entity (mVehiclesWithEntities, +164640) ----------------------
    if (mVehicleSoaData.mVehiclesWithEntities.IsBitSet(lItVehicle))
    {
        CGS_ASSERT_AT(GetVehicle(luVehicle)->HasEntity(),
                   "GetVehicle( luVehicle )->HasEntity()", CGS_ARTIST_FILE, 4546);                      // .cpp 4546

        lpOutput->GetSceneInputInterface()->RemoveEntity(MakeTrafficEntityId(luVehicle), 0);

        Vehicle* lpVehicle = GetVehicle(luVehicle);
        lpVehicle->SetHasEntity(false, luVehicle, mVehicleSoaData);
        lbRemovedThings = true;
    }

    // ---- tail: the trailer's own purgatory ---------------------------------------------
    // 0x8272F7A8..0x8272F7E4: species 2 == E_SPECIES_TRAILER; the record is the param pool's
    // {index, 5 decision frames} PurgatoryInfo, appended to the 1-slot trailer purgatory
    // (+256504). The 5 is one emission for both KU_PURGATORY_TIME_* constants (both 5).
    if (lbRemovedThings)
    {
        if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_TRAILER)
        {
            PurgatoryInfo lInfo;
            lInfo.muIndex              = static_cast<u16>(luVehicle);
            lInfo.muDecisionFramesLeft = 5;
            mTrailerPurgatoryList.Append(lInfo);
        }
    }
}

// =================================================================================================
// THE DEMOTION CHAIN. Three functions, in call order. The console path is
//   DriveTowardsTarget @0x8273DFC0 (car on its target, pointing the right way, physical > 5 s)
//     -> ReturnPhysicalVehicleToTraffic @0x8273DCD0
//       -> StopVehicleBeingPhysical @0x8271FED0  (frees the MODULE's TrafficPhysicsInfo slot and
//                                                 queues the index in maNewRemovedVehicles)
//   PrePhysicsUpdate @0x8274C690
//     -> CleanUpCrashedVehiclePhysics @0x82720960 (drains that array into the physics
//                                                  RemoveTrafficEvent queue, then clears it)
//   -> PhysicalTrafficManager::ProcessRemoveEvents frees the PHYSICS slot.
//
// WHICH array is maNewRemovedVehicles (:682), not maRecentlyRecoveredSlammedTraffic (:683):
// StopVehicleBeingPhysical's base is this+0x57F7C and CleanUpCrashedVehiclePhysics reads its
// count at +0x140 (160 u16 elements). 0x57F7C + 324 + 324 + 12 bytes of padding == 0x58210 ==
// maTrafficPhysicsInfoList, so exactly one Array<u16,160> sits between them.
// =================================================================================================

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::StopVehicleBeingPhysical  @0x8271FED0  (88 insns)
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::StopVehicleBeingPhysical(u32 luVehicle, bool lbSuppressPhysicsRemoval)
{

    Vehicle* const lpVehicle = GetVehicle(luVehicle);

    CGS_ASSERT_AT(lpVehicle->IsPhysical(), "lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 4594);   // .cpp baked 0x11F2
    CGS_ASSERT_AT(lpVehicle->HasEntity(),  "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 4595);    // .cpp baked 0x11F3

    // 0x8271FF7C..0x8271FF98 -- ONLY when the flag byte is zero. This is the half that reaches
    // physics; everything below is module-local bookkeeping.
    if (!lbSuppressPhysicsRemoval)
    {
        maNewRemovedVehicles.Append(static_cast<u16>(luVehicle));
    }

    // 0x8271FF9C..0x8271FFA4 `mr r4,r27 ; mr r3,r30 ; bl EnsureVehicleRemovedFromCrashModule` --
    // UNCONDITIONAL, and BEFORE SetNotPhysical below: that call stores 0xFF over
    // muCrashTrafficType (0x8270F614), and Ensure reads the byte first to queue a slammed car
    // (type 3) on maRecentlyRecoveredSlammedTraffic. It also drops the vehicle's
    // mVehiclesAddedToCrashModule bit, so a car returned to traffic is announced again the next
    // time it crashes (GenerateVehicleCrashedEvents skips a set bit).
    EnsureVehicleRemovedFromCrashModule(luVehicle);

    // 0x8271FFAC..0x82720010 -- free the module-side physics record. The parts index is read
    // BEFORE SetNotPhysical (which stores -1 over it); the console's `extsb` only serves the
    // 25-bound compare.
    s8 liPartIndex = lpVehicle->GetPhysicalPartsIndex();

    maTrafficPhysicsInfoListBits.UnSetBit(liPartIndex);
    maTrafficPhysicsInfoList[liPartIndex].Destruct();

    // 0x82720024 -- clears E_FLAG_PHYSICAL, the mPhysicalVehicles bit, the parts index, the
    // physical reason and the crash-traffic type.
    lpVehicle->SetNotPhysical(luVehicle, mVehicleSoaData);

    // [T3-demote] -- NOT IN THE X360 BINARY. See the census banner at the top of this file.

}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CreateNewVehicleEntities  @ 0x8272FA30   (.cpp 4525)
//
// The two bounds asserts are not duplicates: header 2459 is GetVehicle's own bound and header
// 2483 belongs to the vehicle-TRANSFORM accessor. GetVehicle carries its copy, so only the
// transform one is written out here; maVehicleTransforms is read directly because the console
// inlines GetVehicleTransform and this tree has no declaration for it.
//
// SetHasEntity must stay inside the loop, after AddEntity. It is what drops the vehicle out of
// the candidate set next frame; hoist or drop it and every traffic car re-registers every
// frame, tripping its own `HasEntity() != lbHasEntity` assert on the second visit.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CreateNewVehicleEntities(BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 4631);   // .cpp 4631

    // Candidate set: alive AND without an entity.
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_NoEntity;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_NoEntity;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;

    lVehicles_NoEntity.SetInverse(mVehicleSoaData.mVehiclesWithEntities);
    lVehicles_Alive_And_NoEntity.SetAnd(mVehicleSoaData.mAliveVehicles, lVehicles_NoEntity);

    for (lItVehicle = lVehicles_Alive_And_NoEntity.Begin();
         lItVehicle != lVehicles_Alive_And_NoEntity.End();
         ++lItVehicle)
    {
        u32      luVehicle = lItVehicle.GetIndex();
        Vehicle* lpVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 4647);        // .cpp 4647
        CGS_ASSERT_AT(!lpVehicle->HasEntity(), "!lpVehicle->HasEntity()", CGS_ARTIST_FILE, 4648);  // .cpp 4648

        // Skipping zombies is load-bearing: give one an entity and KillDyingVehicleEntity has to remove it again.
        if (!IsVehiclesParamAZombie(luVehicle))
        {
            const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());

            f32 lfRadius = rw::math::vpu::Magnitude(lpVehicleTypeRuntime->GetBBoxHalfSize());

            Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
            Matrix44Affine lTranslate;
            lTranslate.SetIdentity();
            lTranslate.SetW(lpVehicleTypeRuntime->GetBBoxOffset());

            lpOutput->GetSceneInputInterface()->AddEntity(MakeTrafficEntityId(luVehicle),
                                                          KU_TRAFFIC_SCENE_ENTITY_TYPE_FLAG,
                                                          (lTranslate * lTransform).Pos(),
                                                          lfRadius);

            lpVehicle->SetHasEntity(true, luVehicle, mVehicleSoaData);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// TrafficEntityModule::ManageTriggers  @0x82747518  (235 insns)
//   DWARF :1320 / BrnTrafficEntityModule.cpp:4590; locals per the BrnTrafficUnity.cpp hints:
//   luIndex, luHull, lpHull, luTrigger, lTriggerId (a LightTriggerId), lpLightTrigger. The hints'
//   inlined calls: Array<u16,72>::GetLength/operator[], GetHull, LightTriggerId::Set,
//   GetTriggerManagementInputInterface, TriggerManagementInputInterface::RemoveTrigger /
//   AddBoxTrigger (DWARF h:146 `AddBoxTrigger(TriggerId, Vector3, Matrix44Affine)`, not homed on
//   this tree -- its inlined body is spelled below), LightTrigger::GetTransform.
//
//   0x82747534..0x82747554  assert "lpOutput" (.cpp 0x125F = 4703)
//   REMOVE, 0x827475C8..0x827476E4, over mHullsToRemoveTriggersFor (this + 0x54AF4, count +0x90):
//     lhz the hull ; GetHull (inlined: "luIndex < (mpData->muNumHulls)", h:2229 ; mpapHulls +0xC)
//     for luTrigger < lpHull->muNumLightTriggers (lbz 0xE):
//       LightTriggerId::Set's two asserts: hull < 0x190 (BrnTrafficLightTrigger.h:211 "luHull <
//       KU_MAX_HULLS"), trigger < 0x100 (:212 "luLightTriggerIndex < 256")
//       0x827476A0 `lbz +0x729F0 ; bne skip`, else id = (hull << 8) | 0x39000000 | trigger and
//       GetTriggerManagementInputInterface (0x82710E78) +0x20010 -> the remove queue's AddEvent
//       (0x823250E8)
//   ADD, 0x827476FC..0x82747894, over mHullsToAddTriggersFor (this + 0x54A60, count +0x90):
//     the same hull walk and asserts; lpLightTrigger = lpHull->mpaLightTriggers (+0x34) + 32 * i ;
//     0x827477DC `lbz +0x729F0 ; bne skip`, else: id as above ; GetTransform ==
//     ExpandPosPlusYRotToTransform(+0x10) (0x82747800) ; |mDimensions| (`vandc128` with the
//     0x80000000 splat) ; an InAddBoxTriggerEvent {transform, id at +0x40, 0xFF at +0x44 and
//     +0x45 (`stb r24(-1)`), dims at +0x50} ; VariableEventQueue<131072,16>::AddEvent<
//     InAddBoxTriggerEvent>(the add queue at interface +0, &event, 2) (0x8238E8A8)
//   0x82747898..0x827478B0  both counts stored 0 (Clear)
// ---------------------------------------------------------------------------------------------
void TrafficEntityModule::ManageTriggers(BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    u32 luIndex;
    u32 luHull;
    const Hull* lpHull;
    u32 luTrigger;
    LightTriggerId lTriggerId;
    const LightTrigger* lpLightTrigger;

    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 4703);

    for (luIndex = 0; luIndex < mHullsToRemoveTriggersFor.GetLength(); ++luIndex)
    {
        luHull = mHullsToRemoveTriggersFor[luIndex];
        lpHull = GetHull(luHull);
        for (luTrigger = 0; luTrigger < lpHull->muNumLightTriggers; ++luTrigger)
        {
            lTriggerId.Set(luHull, luTrigger);
            if (!mbDEBUGWorstCase)
            {
                lpOutput->GetTriggerManagementInputInterface()->RemoveTrigger(lTriggerId);
            }
        }
    }

    for (luIndex = 0; luIndex < mHullsToAddTriggersFor.GetLength(); ++luIndex)
    {
        luHull = mHullsToAddTriggersFor[luIndex];
        lpHull = GetHull(luHull);
        for (luTrigger = 0; luTrigger < lpHull->muNumLightTriggers; ++luTrigger)
        {
            lTriggerId.Set(luHull, luTrigger);
            lpLightTrigger = &lpHull->mpaLightTriggers[luTrigger];
            if (!mbDEBUGWorstCase)
            {
                lpOutput->GetTriggerManagementInputInterface()->AddBoxTrigger(
                    lTriggerId, lpLightTrigger->GetDimensions(), lpLightTrigger->GetTransform());
            }
        }
    }

    mHullsToAddTriggersFor.Clear();
    mHullsToRemoveTriggersFor.Clear();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::IsVehiclesParamAZombie  @ 0x82715D70   (.cpp 4656)
//
// Is the param that owns this vehicle a zombie? A zombie param is one whose slot went to a
// new spawn while the old vehicle is still finishing. Which pool the param lives in follows
// from the vehicle index range, i.e. from GetVehicleSpecies:
//
//   E_SPECIES_STANDARD -> GetParam(luVehicle)->IsZombie()
//                         (`(*(param + 0x40) >> 5) & 1`; 0x40 == Param::mxFlags, bit 5 ==
//                          Param::E_FLAG_ZOMBIE. Standard vehicle index == param index.)
//   E_SPECIES_STATIC   -> GetStaticTrafficParamFro(luVehicle)->IsZombie()
//                         (`(*(param + 3) >> 5) & 1`; 0x03 == StaticTrafficParam::mxFlags.
//                          The full-index accessor subtracts KU_STATIC_TRAFFIC_OFFSET itself,
//                          so the raw luVehicle is what it wants.)
//   E_SPECIES_TRAILER  -> a trailer has no param, so ask its cab's param instead.
//
// The default arm asserts and returns false. GetVehicleSpecies is total over [0, 600), so it
// is unreachable from here; the console still tests because the species also arrives from
// serialised data. The console streams the species and index into the message buffer, which
// CGS_ASSERT does not do; only the condition matters.
// ----------------------------------------------------------------------------
bool TrafficEntityModule::IsVehiclesParamAZombie(u32 luVehicle) const
{
    switch (GetVehicleSpecies(luVehicle))
    {
    case Vehicle::E_SPECIES_STANDARD:
        return GetParam(luVehicle)->IsZombie();
    case Vehicle::E_SPECIES_STATIC:
        return GetStaticTrafficParamFro(luVehicle)->IsZombie();
    case Vehicle::E_SPECIES_TRAILER:
    {
        const u32 luCab = GetVehicle(luVehicle)->GetCabIndex();
        CGS_ASSERT_AT(luCab != KU_INVALID_VEHICLE, "luCab != KU_INVALID_VEHICLE", CGS_ARTIST_FILE, 4780);
        return GetParam(luCab)->IsZombie();
    }
    default:
        CGS_FAIL_STREAM_AT("Encountered traffic vehicle with unknown species: "
                           << GetVehicleSpecies(luVehicle) << ", vehicle " << luVehicle,
                           CGS_ARTIST_FILE, 4786);
        return false;
    }
}

void TrafficEntityModule::UpdateCollidableVehicles(
        const BrnTrafficIO::InputBuffer_PreScene* lpInput,
        BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateCollidableVehicles);

    EActiveRaceCarIndex leActiveRaceCarIndex;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;

    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 4807);
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 4808);

    u32 luCachedVehicleCount = 0;
    CollidableVehicleInfo4 lCachedVehicle;

    mCachedCollidableList.Clear();

    // The sum of the centres until the division below.
    VecFloat lfPhysicalCentreCount = rw::math::vpu::GetVecFloat_Zero();
    mAveragePhysicalCentre = rw::math::vpu::GetVector3_Zero();

    // Owner 2 in the entity word's high byte (0x8273036C / 0x82730374 `li 1 ; rldicr 57`).
    CgsSceneManager::VolumeInstanceId lVolumeInstanceID =
        static_cast<u64>(BrnPhysics::Vehicle::KU_ENTITYTYPE_TRAFFIC_VEHICLE) << 56;

    CgsContainers::Array<Vector3, KU_MAX_PHYSICAL_TRAFFIC_VEHICLES + E_ACTIVE_RACE_CAR_INDEX_COUNT> lPhysicalCentres;
    lPhysicalCentres.Construct();

    const BrnTrafficIO::InputBuffer_PreScene::ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface =
        lpInput->GetActiveRaceCarOutputInterface();
    CGS_ASSERT_AT(lpActiveRaceCarOutputInterface, "lpActiveRaceCarOutputInterface", CGS_ARTIST_FILE, 4833);

    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        if (lpActiveRaceCarOutputInterface->IsRaceCarActive(leActiveRaceCarIndex))
        {
            const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                lpActiveRaceCarOutputInterface->GetRaceCarState(leActiveRaceCarIndex);
            Vector3 lRaceCarPos = lpRaceCarState->mTransform.Pos();

            lPhysicalCentres.Append(lRaceCarPos);
            mAveragePhysicalCentre += lRaceCarPos;
            lfPhysicalCentreCount += rw::math::vpu::GetVecFloat_One();

            u32 luCachedIndex = luCachedVehicleCount & 3;
            lCachedVehicle.mPosition_X[luCachedIndex] = lRaceCarPos.GetX();
            lCachedVehicle.mPosition_Y[luCachedIndex] = lRaceCarPos.GetY();
            lCachedVehicle.mPosition_Z[luCachedIndex] = lRaceCarPos.GetZ();

            // A car standing still is cached with the direction it faces.
            if (rw::math::vpu::IsSimilar(lpRaceCarState->mLinearVelocity, rw::math::vpu::GetVector3_Zero(), KF_IS_SIMILAR_TOLLERANCE))
            {
                Vector3 lRaceCarDirection = lpRaceCarState->mTransform.At();
                lCachedVehicle.mLinearVelocity_X[luCachedIndex] = lRaceCarDirection.GetX();
                lCachedVehicle.mLinearVelocity_Y[luCachedIndex] = lRaceCarDirection.GetY();
                lCachedVehicle.mLinearVelocity_Z[luCachedIndex] = lRaceCarDirection.GetZ();
            }
            else
            {
                lCachedVehicle.mLinearVelocity_X[luCachedIndex] = lpRaceCarState->mLinearVelocity.GetX();
                lCachedVehicle.mLinearVelocity_Y[luCachedIndex] = lpRaceCarState->mLinearVelocity.GetY();
                lCachedVehicle.mLinearVelocity_Z[luCachedIndex] = lpRaceCarState->mLinearVelocity.GetZ();
            }

            lCachedVehicle.mHalfLengths[luCachedIndex] = lpRaceCarState->mHalfExtent.GetZ();
            lCachedVehicle.mHalfWidths[luCachedIndex]  = lpRaceCarState->mHalfExtent.GetX();

            if (luCachedIndex == 3 && !mCachedCollidableList.IsFull())
            {
                mCachedCollidableList.Append(lCachedVehicle);
            }
            luCachedVehicleCount++;
        }
    }

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_Physical;
    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mAliveVehicles, mVehicleSoaData.mPhysicalVehicles);

    for (lItVehicle = lVehicles_Alive_And_Physical.Begin(); lItVehicle != lVehicles_Alive_And_Physical.End(); ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();

        lPhysicalCentres.Append(lVehiclePos);
        mAveragePhysicalCentre += lVehiclePos;
        lfPhysicalCentreCount += rw::math::vpu::GetVecFloat_One();
    }

    // No zero test on the console: with no centre at all the average is NaN (0 * inf).
    mAveragePhysicalCentre = mAveragePhysicalCentre * rw::math::vpu::ReciprocalFast(lfPhysicalCentreCount);

    // The road-following camera makes the traffic around it solid, and does not count in the average.
    if (mCameraLastFrame.GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_ROAD_FOLLOWING_CAM))
    {
        lPhysicalCentres.Append(mCameraLastFrame.GetTransform().Pos());
    }

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_HasEntities;
    lVehicles_Alive_And_HasEntities.SetAnd(mVehicleSoaData.mAliveVehicles, mVehicleSoaData.mVehiclesWithEntities);

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicle_HalfUpdate_Or_Physical;
    lVehicle_HalfUpdate_Or_Physical.SetAnd(lVehicles_Alive_And_HasEntities, mVehiclesToUpdateCollidables);
    lVehicle_HalfUpdate_Or_Physical.SetOr(lVehicle_HalfUpdate_Or_Physical, lVehicles_Alive_And_Physical);

    for (lItVehicle = lVehicles_Alive_And_HasEntities.Begin(); lItVehicle != lVehicles_Alive_And_HasEntities.End(); ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();

        bool lbShouldBeCollidable = false;
        bool lbShouldBeAvoidable = false;
        bool lbFullUpdate = false;

        if (lVehicle_HalfUpdate_Or_Physical.IsBitSet(lItVehicle))
        {
            lbFullUpdate = true;

            if (!mVehicleSoaData.mPhysicalVehicles.IsBitSet(lItVehicle))
            {
                Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();

                VecFloat lfMinDistSq = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[2];
                const Vector3* lpPhysicalCentre = &lPhysicalCentres[0];
                for (u32 luPhysicalCentre = 0; luPhysicalCentre < lPhysicalCentres.GetLength(); ++luPhysicalCentre, ++lpPhysicalCentre)
                {
                    Vector3 lObjectPos = *lpPhysicalCentre;
                    VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lVehiclePos - lObjectPos);
                    lfMinDistSq = rw::math::vpu::Min(lfMinDistSq, lfDistSq);
                }

                if (lfMinDistSq < kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[0])
                {
                    lbShouldBeAvoidable = true;
                    mVehiclesAvoidableLastFrame.SetBit(luVehicle);

                    CGS_ASSERT_AT(kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[1] < kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[0],
                                  "kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[1] < kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[0]",
                                  CGS_ARTIST_FILE, 4953);

                    if (lfMinDistSq < kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[1])
                    {
                        lbShouldBeCollidable = true;
                    }
                }
            }
            else
            {
                lbShouldBeCollidable = true;
                lbShouldBeAvoidable = true;
                mVehiclesAvoidableLastFrame.SetBit(luVehicle);
            }
        }
        else if (mVehiclesAvoidableLastFrame.IsBitSet(luVehicle))
        {
            // Not this frame's half: it stays cached if its last evaluation found it avoidable.
            lbShouldBeAvoidable = true;
            mVehiclesAvoidableLastFrame.UnSetBit(luVehicle);
        }

        if (mbTrafficIsHidden)
        {
            lbShouldBeAvoidable = false;
            lbShouldBeCollidable = false;
        }

        Vehicle* lpVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 4987);
        CGS_ASSERT_AT(lpVehicle->HasEntity(), "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 4988);

        if (lbShouldBeAvoidable)
        {
            Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
            Vector3 lVehiclePosition = lTransform.Pos();
            Vector3 lVehicleVelocity = lTransform.At() * lpVehicle->GetSpeed();

            u32 luCachedIndex = luCachedVehicleCount & 3;
            lCachedVehicle.mPosition_X[luCachedIndex] = lVehiclePosition.GetX();
            lCachedVehicle.mPosition_Y[luCachedIndex] = lVehiclePosition.GetY();
            lCachedVehicle.mPosition_Z[luCachedIndex] = lVehiclePosition.GetZ();

            if (rw::math::vpu::IsSimilar(lVehicleVelocity, rw::math::vpu::GetVector3_Zero(), KF_IS_SIMILAR_TOLLERANCE))
            {
                Vector3 lVehicleDirection = lTransform.At();
                lCachedVehicle.mLinearVelocity_X[luCachedIndex] = lVehicleDirection.GetX();
                lCachedVehicle.mLinearVelocity_Y[luCachedIndex] = lVehicleDirection.GetY();
                lCachedVehicle.mLinearVelocity_Z[luCachedIndex] = lVehicleDirection.GetZ();
            }
            else
            {
                lCachedVehicle.mLinearVelocity_X[luCachedIndex] = lVehicleVelocity.GetX();
                lCachedVehicle.mLinearVelocity_Y[luCachedIndex] = lVehicleVelocity.GetY();
                lCachedVehicle.mLinearVelocity_Z[luCachedIndex] = lVehicleVelocity.GetZ();
            }

            const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
            CGS_ASSERT_AT(lpVehicleTypeRuntime, "lpVehicleTypeRuntime", CGS_ARTIST_FILE, 5020);

            Vector3 lBBoxHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();
            lCachedVehicle.mHalfLengths[luCachedIndex] = lBBoxHalfSize.GetZ();
            lCachedVehicle.mHalfWidths[luCachedIndex]  = lBBoxHalfSize.GetX();

            if (luCachedIndex == 3 && !mCachedCollidableList.IsFull())
            {
                mCachedCollidableList.Append(lCachedVehicle);
            }
            luCachedVehicleCount++;
        }

        if (lbFullUpdate || mbTrafficIsHidden)
        {
            if (lbShouldBeCollidable == mVehicleSoaData.mCollidableVehicles.IsBitSet(lItVehicle))
            {
                CGS_ASSERT_STREAM_AT(GetVehicle(luVehicle)->IsCollidable() == lbShouldBeCollidable,
                                     "Collidable flag out of sync for vehicle " << luVehicle, CGS_ARTIST_FILE, 5041);
            }
            else
            {
                lVolumeInstanceID.SetEntityIDEntityIndex(luVehicle);

                if (lbShouldBeCollidable)
                {
                    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
                    Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
                    Matrix44Affine lTranslate = rw::math::vpu::Matrix44AffineFromTranslation(lpVehicleTypeRuntime->GetBBoxOffset());
                    lTransform = lTranslate * lTransform;

                    // The shared box volume of the vehicle type (0x82732454 `addi r11, r11, 0x24`).
                    u32 luVolumeId = KU_HACK_BASE_VOLUME_ID + lpVehicle->GetVehicleType();
                    lpOutput->GetSceneInputInterface()->AddVolumeInstance(lVolumeInstanceID, luVolumeId, lTransform);

                    // Padded along the distance the car covers this frame.
                    lpOutput->GetSceneInputInterface()->AddForCollision(
                        lVolumeInstanceID,
                        CgsSceneManager::SceneManagerIO::InEventAddForCollision::CullingGroup(2),
                        rw::physics::ACTIVE_BODY,
                        lTransform.At() * (lpVehicle->GetSpeed() * mfSimTimeStepVec),
                        CgsSceneManager::SceneManagerIO::E_DO_NOT_ADD_TO_CACHE_MANAGER);

                    lpVehicle->SetCollidable(true, lItVehicle, mVehicleSoaData);
                }
                else
                {
                    lpOutput->GetSceneInputInterface()->RemoveForCollision(lVolumeInstanceID);
                    lpOutput->GetSceneInputInterface()->RemoveVolumeInstance(lVolumeInstanceID);
                    lpVehicle->SetCollidable(false, lItVehicle, mVehicleSoaData);
                }
            }
        }
    }

    // The unused lanes of the last packet are parked out of reach.
    u32 luCachedMod = luCachedVehicleCount & 3;
    if (luCachedMod != 0 && !mCachedCollidableList.IsFull())
    {
        for (u32 luCachedIndex = luCachedMod; luCachedIndex < 4; ++luCachedIndex)
        {
            lCachedVehicle.mPosition_X[luCachedIndex] = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[2];
            lCachedVehicle.mPosition_Y[luCachedIndex] = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[2];
            lCachedVehicle.mPosition_Z[luCachedIndex] = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[2];
            lCachedVehicle.mLinearVelocity_X[luCachedIndex] = 0.0f;
            lCachedVehicle.mLinearVelocity_Y[luCachedIndex] = 0.0f;
            lCachedVehicle.mLinearVelocity_Z[luCachedIndex] = 0.0f;
        }
        mCachedCollidableList.Append(lCachedVehicle);
    }

    // The other half of the pool next frame.
    mVehiclesToUpdateCollidables.SetInverse(mVehiclesToUpdateCollidables);

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateCollidableVehicles);
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::GenerateCrashedVehicleEvents  @0x82720030  (428 insns)
//   DWARF `void GenerateCrashedVehicleEvents(OutputBuffer_PreScene*)` (BrnTrafficUnity.cpp:6847).
//
// The LAST leg of PreSceneUpdate's `!IsPaused() && !lbSimPaused` block -- 0x8274AC20, straight
// after UpdateCollidableVehicles @0x827302C8. For each freshly crashed car whose PARAM is still
// a live one it either (a) moves the existing collision volume into the crashed-traffic culling
// group, or (b) registers one from scratch; then it CLEARS the array.
//
// THE LIVENESS TEST IS THE PARAM'S, NOT THE VEHICLE'S, and it is species-dispatched exactly the
// way PreDispatchUpdate's is (BrnTrafficEntityModule_Render.cpp) -- alive AND not dying AND not
// should-be-removed AND not zombie. The three arms come off the index/species ladder at
// 0x827202E8 (`cmplwi r31, 0x190` -- the standard pool is [0, 400)) and 0x827203B8 /
// 0x82720410 (GetVehicleSpecies == 1 STATIC / == 2 TRAILER).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::GenerateCrashedVehicleEvents(
        BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5125);

    for (u32 luCrashedVehicle = 0; luCrashedVehicle < maNewCrashedVehicles.GetLength(); ++luCrashedVehicle)
    {
        const TrafficCrashInfo*   lpCrashInfo = &maNewCrashedVehicles[luCrashedVehicle];
        CgsSceneManager::EntityId lVictimId   = lpCrashInfo->mVictimId;

        // PostPhysics' GenerateVehicleCrashedEvents has told the crash module by the time PreScene runs.
        CGS_ASSERT_STREAM_AT(!lpCrashInfo->mbNeedsToBeSentToCrashModule,
                             "We forgot to tell the crash module about vehicle " << lVictimId.GetEntityIndex(), CGS_ARTIST_FILE, 5133);

        u32 luVehicle = lVictimId.GetEntityIndex();
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 5136);

        if (GetVehicle(luVehicle)->IsAlive())
        {
            CgsSceneManager::VolumeInstanceId lVictimVolume = 0;
            lVictimVolume.SetEntityId(lVictimId);

            bool lbShouldSetCullingGroup = false;

            // Only a vehicle whose param is still live is registered for collision.
            if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STANDARD)
            {
                const Param* lpParam = GetParam(luVehicle);
                if (lpParam->IsAlive() && !lpParam->IsDying() && !lpParam->ShouldBeRemoved() && !lpParam->IsZombie())
                {
                    CGS_ASSERT_STREAM_AT(GetVehicle(luVehicle)->IsAlive(),
                                         "Param/vehicle got into a bizarre state: param flags = " << lpParam->DEBUG_GetFlags()
                                             << ", vehicle flags = " << GetVehicle(luVehicle)->DEBUG_GetFlags(),
                                         CGS_ARTIST_FILE, 5155);
                    lbShouldSetCullingGroup = true;
                }
            }
            else if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STATIC)
            {
                const StaticTrafficParam* lpStaticParam = GetStaticTrafficParamFromFullV(luVehicle);
                if (lpStaticParam->IsAlive() && !lpStaticParam->IsDying() && !lpStaticParam->IsZombie() && !lpStaticParam->ShouldBeRemoved())
                {
                    lbShouldSetCullingGroup = true;
                }
            }
            else if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_TRAILER)
            {
                const Vehicle* lpTrailer = GetVehicle(luVehicle);
                if (lpTrailer->IsAlive())
                {
                    lbShouldSetCullingGroup = true;
                }
            }
            else
            {
                CGS_FAIL_STREAM_AT("Vehicle has unsupported species", CGS_ARTIST_FILE, 5178);
            }

            if (lbShouldSetCullingGroup)
            {
                Vehicle* lpVehicle = GetVehicle(luVehicle);

                if (lpVehicle->IsCollidable())
                {
                    lpOutput->GetSceneInputInterface()->SetVolumeInstanceCullingGroup(lVictimVolume, KI_CULLING_GROUP_CRASHED_TRAFFIC);
                    lpOutput->GetSceneInputInterface()->AddVolumeInstanceForCaching(
                        lVictimVolume, CgsSceneManager::SceneManagerIO::E_ADD_TO_CACHE_MANAGER_AS_NON_CACHED);
                }
                else
                {
                    u32 luVolumeId = KU_HACK_BASE_VOLUME_ID + lpVehicle->GetVehicleType();

                    // The raw vehicle transform, without the bbox offset UpdateCollidableVehicles applies (0x82720558).
                    lpOutput->GetSceneInputInterface()->AddVolumeInstance(
                        lVictimVolume, luVolumeId, GetVehicleTransform(luVehicle));

                    // Padded by the distance the car covers this frame along its own At axis.
                    lpOutput->GetSceneInputInterface()->AddForCollision(
                        lVictimVolume,
                        static_cast<CgsSceneManager::SceneManagerIO::InEventAddForCollision::CullingGroup>(KI_CULLING_GROUP_CRASHED_TRAFFIC),
                        rw::physics::ACTIVE_BODY,
                        GetVehicleTransform(luVehicle).At() * (lpVehicle->GetSpeed() * mfSimTimeStepVec),
                        CgsSceneManager::SceneManagerIO::E_ADD_TO_CACHE_MANAGER_AS_NON_CACHED);

                    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
                    lItVehicle.ConstructOrphan(static_cast<s32>(luVehicle));
                    lpVehicle->SetCollidable(true, lItVehicle, mVehicleSoaData);
                }
            }
        }
    }

    maNewCrashedVehicles.Clear();   // 0x827206B8..0x827206C0
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::Construct  @ 0x82740220   PARTIAL
//
// Real here: the base construct, the receiver queue, the streamer, the two density seeds, the
// debug-flag defaults (including mbDEBUGTurnTrafficOff = false), the render caps, the 25
// TrafficPhysicsInfo constructs, ResetEventData + Reset, and the 96 VehicleTypeRuntime
// constructs.
//
// Gated: the replay serialiser, the 102,800-byte maTrafficPhysicsInfoList memset, and the
// debug-render stream reader. The DebugComponent allocation is restored below.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateRemovedVehicleEvents  @ 0x827206E8
//
//   0x82720708  ["lpCrashInputInterface" :5240]
//   loop i < maRecentlyRemovedVehicles.GetLength()   (module +0x57E38 count, records +0x57CF8):
//     v = GetItem(i) ; ["luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC" interfaces.h:314]
//     RemoveCrashedTrafficEvent{v} -> AddEvent(lpCrashInputInterface + 0xB5C)
//   maRecentlyRemovedVehicles.Clear()
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateRemovedVehicleEvents(
    BrnWorld::CrashIO::TrafficInputInterface* lpCrashInputInterface)
{
    CGS_ASSERT_AT(lpCrashInputInterface != 0, "lpCrashInputInterface", CGS_ARTIST_FILE, 5240);

    for (u32 luIndex = 0; luIndex < maRecentlyRemovedVehicles.GetLength(); ++luIndex)
    {
        lpCrashInputInterface->RemoveCrashedTraffic(maRecentlyRemovedVehicles.GetItem(luIndex));
    }
    maRecentlyRemovedVehicles.Clear();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateSlamRecoveryEvents  @ 0x827207E0
//
//   0x82720800  ["lpCrashInputInterface" :5268]
//   loop i < maRecentlyRecoveredSlammedTraffic.GetLength()   (module +0x580C0 count, +0x57F80):
//     v = GetItem(i) ; ["luIndex < KU_MAX_TOTAL_TRAFFIC" BrnTrafficEntityModule.h:2459 -- the
//                       GetVehicle bound]
//     if (meState == RUNNING && vehicle.IsAlive() &&
//         (vehicle.IsCrashing() || vehicle.IsSympatheticallyCrashing()))  continue;
//     ["luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC" interfaces.h:294]
//     RemoveSlammedTrafficEvent{v} -> AddEvent(lpCrashInputInterface + 0xA10)
//   maRecentlyRecoveredSlammedTraffic.Clear()
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateSlamRecoveryEvents(
    BrnWorld::CrashIO::TrafficInputInterface* lpCrashInputInterface)
{
    CGS_ASSERT_AT(lpCrashInputInterface != 0, "lpCrashInputInterface", CGS_ARTIST_FILE, 5268);

    for (u32 luIndex = 0; luIndex < maRecentlyRecoveredSlammedTraffic.GetLength(); ++luIndex)
    {
        const u32      luVehicle = maRecentlyRecoveredSlammedTraffic.GetItem(luIndex);
        const Vehicle* lpVehicle = GetVehicle(luVehicle);                  // carries the :2459 bound

        if (meState == E_STATE_RUNNING && lpVehicle->IsAlive()
            && (lpVehicle->IsCrashing() || lpVehicle->IsSympatheticallyCrashing()))
        {
            continue;
        }

        lpCrashInputInterface->RemoveSlammedTraffic(luVehicle);
    }
    maRecentlyRecoveredSlammedTraffic.Clear();
}

// ----------------------------------------------------------------------------
// HandleCrashingNetworkTraffic
//
// Online only. The crash module names the network-replicated traffic vehicles that must
// start crashing here; they are checked for duplicates, then queued for this frame's
// crash pass.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandleCrashingNetworkTraffic( const BrnTrafficIO::InputBuffer_PostScene* lpInput )
{
    // DWARF locals (_compile/BrnTrafficUnity.cpp): lpCrashingNetworkTraffic (:5206) and one
    // liEvent (:5207) for both loops; {luVehicle, liTestIndex} (:5214/:5215), {luVehicle} (:5230).
    // ARTIST lines 0x82715EEC.. (5307, 5308, 5326, 5337).
    CGS_ASSERT_AT( lpInput != NULL, "lpInput != NULL", KAC_ARTIST_ASSERT_SOURCE, 5307 );
    CGS_ASSERT_AT( IsPlayingOnlineGameMode(), "IsPlayingOnlineGameMode()", KAC_ARTIST_ASSERT_SOURCE, 5308 );

    const BrnWorld::CrashIO::TrafficOutputInterface::CrashNetworkTrafficQueue* lpCrashingNetworkTraffic =
        &lpInput->GetCrashTrafficOutputInterface()->GetStartCrashingNetworkTrafficQueue();
    s32 liEvent;

    for ( liEvent = 0; liEvent < lpCrashingNetworkTraffic->GetLength(); ++liEvent )
    {
        u32 luVehicle = lpCrashingNetworkTraffic->GetEvent( liEvent ).muVehicleId;

        for ( s32 liTestIndex = liEvent + 1; liTestIndex < lpCrashingNetworkTraffic->GetLength(); ++liTestIndex )
        {
            CGS_ASSERT_AT( luVehicle != lpCrashingNetworkTraffic->GetEvent( liTestIndex ).muVehicleId,
                           "Duplicate crash body message in input buffer", KAC_ARTIST_ASSERT_SOURCE, 5326 );
        }
    }

    for ( liEvent = 0; liEvent < lpCrashingNetworkTraffic->GetLength(); ++liEvent )
    {
        u32 luVehicle = lpCrashingNetworkTraffic->GetEvent( liEvent ).muVehicleId;
        CGS_ASSERT_AT( luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", KAC_ARTIST_ASSERT_SOURCE, 5337 );

        maNewCrashedNetworkVehicles.Append( static_cast<u16>( luVehicle ) );
    }
}

// ----------------------------------------------------------------------------
// CleanUpCrashedVehicles
//
// The crash module hands back the traffic volumes it has finished with. Each one that is
// still alive here is removed from the world and loses its "added to the crash module" bit.
//
// NOT CleanUpCrashedVehiclePhysics: that one takes the pre-physics OUTPUT buffer.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CleanUpCrashedVehicles( const BrnTrafficIO::InputBuffer_PostScene* lpInput )
{
    CGS_ASSERT_AT( lpInput != NULL, "lpInput != NULL" , CGS_ARTIST_FILE, 5355);

    // DWARF BrnTrafficUnity.cpp (CleanUpCrashedVehicles): lpCleanupTrafficEvents (:5254, a pointer), liEvent
    // (:5257) and, inside the loop, lEntityId (:5260) then luVehicle (:5261).
    const BrnWorld::CrashIO::TrafficOutputInterface::CleanupTrafficEventQueue* lpCleanupTrafficEvents =
        &lpInput->GetCrashTrafficOutputInterface()->GetCleanupTrafficEventQueue();

    for ( s32 liEvent = 0; liEvent < lpCleanupTrafficEvents->GetLength(); ++liEvent )
    {
        const CgsSceneManager::EntityId lEntityId =
            lpCleanupTrafficEvents->GetEvent( liEvent ).mVolumeInstanceId.GetEntityId();
        const u32 luVehicle = lEntityId.GetEntityIndex();
        // ARTIST's only bound check is this statement's (.cpp 5367, 0x82732ABC li r5,0x14F7): DWARF's call
        // list for the function holds no GetVehicle, so the vehicle is read from the array directly.
        CGS_ASSERT_AT( luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC" , CGS_ARTIST_FILE, 5367);

        if ( maVehicles[luVehicle].IsAlive() )
        {
            RemoveVehicle( luVehicle );
            mVehiclesAddedToCrashModule.UnSetBit( luVehicle );
        }
    }
}

// ----------------------------------------------------------------------------
// PostNearbyTrafficSceneQueryRequest
//
// While the player car is active, post one coarse sphere test centred on last frame's
// camera position. Its results come back through ProcessNearbyTrafficSceneQueryResults.
// ----------------------------------------------------------------------------
void TrafficEntityModule::PostNearbyTrafficSceneQueryRequest(
    const BrnTrafficIO::InputBuffer_PostScene* lpInput,
    BrnTrafficIO::OutputBuffer_PostScene*      lpOutput )
{
    if ( !lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive() )
    {
        return;
    }

    // DWARF's call list (BrnTrafficUnity.cpp:12224): GetSceneCoarseQueryQueue, then the header-inline
    // InCoarseQueryQueue::SphereTest (CgsSceneManagerIO_CoarseQuery.h:182), which builds the event.
    lpOutput->GetSceneCoarseQueryQueue()->SphereTest(
        K_TRAFFIC_VOLUME_QUERY_ID, KU_NEARBY_TRAFFIC_ENTITY_TYPES,
        mCameraLastFrame.GetTransform().Pos(), KF_NEARBY_TRAFFIC_SPHERE_VOLUME_RADIUS );
}

// ----------------------------------------------------------------------------
// AIPostSceneQueryRequests
//
// One coarse frustum query per active race car, from a camera pulled back along the car's
// At axis and looking down it. The results become next frame's maStoredAITrafficData.
// ----------------------------------------------------------------------------
void TrafficEntityModule::AIPostSceneQueryRequests(
    const BrnTrafficIO::InputBuffer_PostScene* lpInput,
    BrnTrafficIO::OutputBuffer_PostScene*      lpOutput )
{
    const VecFloat KF_VEC_PULL_FRUSTUM_BACK_FROM_CAR( KF_PULL_FRUSTUM_BACK_FROM_CAR );

    for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
          leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
          leActiveRaceCarIndex++ )
    {
        if ( lpInput->GetActiveRaceCarOutputInterface()->IsRaceCarActive( leActiveRaceCarIndex ) )
        {
            const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState( leActiveRaceCarIndex );
            const s32 liQueryID = K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID + leActiveRaceCarIndex;

            CgsGraphics::Camera lCamera;
            lCamera.Construct( KF_NEARBY_TRAFFIC_FOV,
                               KF_TRAFFIC_DETECTINON_ASPECT_RATIO,
                               KF_PULL_FRUSTUM_BACK_FROM_CAR + KF_TRAFFIC_DETECTION_NEAR_CLIP,
                               KF_PULL_FRUSTUM_BACK_FROM_CAR + KF_NEARY_TRAFFIC_MAX_DISTANCE );
            lCamera.Release();

            // The camera sits behind the car and looks along its nose.
            const Vector3 lOrigin = lpRaceCarState->mTransform.Pos()
                                    - lpRaceCarState->mTransform.At() * KF_VEC_PULL_FRUSTUM_BACK_FROM_CAR;
            const Vector3 lAhead = lpRaceCarState->mTransform.Pos() + lpRaceCarState->mTransform.At();
            lCamera.LookAt( lOrigin, lpRaceCarState->mTransform.Up(), lAhead );

            CgsGeometric::Frustum lFrustum;
            lCamera.GetCgsFrustum( lFrustum );
            const Matrix44 lViewProjection = lCamera.GetViewProjectionMatrix();

            lpOutput->GetSceneCoarseQueryQueue()->FrustumTestVp(
                liQueryID, KU_AI_QUERY_ENTITY_TYPES, lFrustum, lViewProjection, 0 );
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SendEmergencyCrashEvents  @ 0x82747BB8 (231)   DWARF :1350
//
// PrePhysicsUpdate's RUNNING arm, right after SendPhysicalRequests (0x8274C7DC). Drains
// maEmergencyCrashingVehicles -- the queue HandleExternalResponses @0x82733450 fills with the
// OTHER half of a crashed cab/trailer pair -- into crashes, then clears it. Locals per the
// BrnTrafficUnity.cpp hints: luIndex (:5375), lpInfo (:5378), luVehicle (:5379), lpVehicle (:5389).
//
//   0x82747BEC / 0x82747C10  asserts "lpOutput" (.cpp 0x1564 = 5476), "lpCreatedBodies" (5477)
//   0x82747C34..0x82747C3C   r29 = this + 0x572F0 == &maEmergencyCrashingVehicles; the count
//                            (+0xA00) is re-read every iteration (CgsArray.h:336 assert)
//   0x82747CE4               GetItem(luIndex) (0x8270CF08) -> lpInfo
//   0x82747CF4               luVehicle = extrwi(victim, 14, 8) == the victim's entity index
//   0x82747CF8..0x82747D14   assert "lpInfo->mVictimId != lpInfo->mCauserId" (5485)
//   0x82747D18..0x82747E54   lpCreatedBodies->IsBitSet(luVehicle) (streamed "invalid index : "
//                            < 600, CgsBitArray.h:203) -> already promoted this frame: next
//   0x82747E58..0x82747E80   GetVehicle(luVehicle) ("luIndex < KU_MAX_TOTAL_TRAFFIC", .h:2459)
//   0x82747E84..0x82747E90   !IsAlive() (mxFlags bit 0) -> next
//   0x82747E98..0x82747EA4   IsCrashing() (0x82704A70) -> next
//   0x82747EA8..0x82747EB4   IsPhysical() (mxFlags bit 3):
//     0x82747EBC..0x82747EE8   IsRecoveringFromSlam() (0x82704C90) -> RecordTrafficVehicleIsPhysical(
//                              luVehicle, victim, causer, r7 = 0 eCrashTrafficType_Standard,
//                              f1 = f2 = flt_82001CC0 = 0.0f)
//     0x82747EEC..0x82747EFC   then, recovering or not, GetVehicleInputInterface() (0x82711460,
//                              the write-locked accessor) ->SetTrafficCrashing(victim) (0x8271D138)
//   0x82747F04..0x82747F20   else MakeVehiclePhysical(luVehicle, lpOutput, lpCreatedBodies, causer,
//                            r8 = 1 E_TRAFFIC_TYPE_CRASHING, r9 = 0 eCrashTrafficType_Standard)
//   0x82747F3C..0x82747F48   `stwx 0` over this + 0x57CF0 (the count word) == Clear()
// ----------------------------------------------------------------------------
void TrafficEntityModule::SendEmergencyCrashEvents(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                                   TotalTrafficBitArray* lpCreatedBodies)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 5476);                 // .cpp:5476
    CGS_ASSERT_AT(lpCreatedBodies != 0, "lpCreatedBodies", CGS_ARTIST_FILE, 5477);   // .cpp:5477

    for (u32 luIndex = 0; luIndex < maEmergencyCrashingVehicles.GetLength(); ++luIndex)
    {
        const TrafficCrashInfo* lpInfo = &maEmergencyCrashingVehicles.GetItem(luIndex);
        const u32 luVehicle = EntityIndexOf(lpInfo->mVictimId);
        CGS_ASSERT_AT(static_cast<u32>(lpInfo->mVictimId) != static_cast<u32>(lpInfo->mCauserId),
                   "lpInfo->mVictimId != lpInfo->mCauserId", CGS_ARTIST_FILE, 5485);   // .cpp:5485

        if (lpCreatedBodies->IsBitSet(luVehicle))
        {
            continue;
        }

        Vehicle* lpVehicle = GetVehicle(luVehicle);
        if (!lpVehicle->IsAlive() || lpVehicle->IsCrashing())
        {
            continue;
        }

        if (lpVehicle->IsPhysical())
        {
            if (lpVehicle->IsRecoveringFromSlam())
            {
                RecordTrafficVehicleIsPhysical(luVehicle, lpInfo->mVictimId, lpInfo->mCauserId,
                                               BrnPhysics::Vehicle::eCrashTrafficType_Standard,
                                               0.0f, 0.0f);   // flt_82001CC0 twice
            }
            lpOutput->GetVehicleInputInterface()->SetTrafficCrashing(lpInfo->mVictimId);
        }
        else
        {
            MakeVehiclePhysical(luVehicle, lpOutput, lpCreatedBodies, lpInfo->mCauserId,
                                BrnPhysics::Vehicle::E_TRAFFIC_TYPE_CRASHING,
                                BrnPhysics::Vehicle::eCrashTrafficType_Standard);
        }
    }

    maEmergencyCrashingVehicles.Clear();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::BuildPotentialCollisionList  @ 0x8274B378   (.cpp 5550)
//
// Complete, 0x8274B408..0x8274B4AC. Each 24-byte OutOverlapPair carries two 64-bit
// VolumeInstanceIds; the scene EntityId lives in each one's HIGH dword (`ld` then `srdi 32`),
// and the owner byte is that word's top byte. Both halves are tested, so a traffic-vs-traffic
// pair promotes BOTH cars.
//
// The console re-fetches the queue inside the loop (0x8274B420 calls the getter every
// iteration); that is the compiler rematerialising an inlined accessor whose only side effect
// is an idempotent read-lock assert, so it is hoisted to one local here.
// ----------------------------------------------------------------------------
void TrafficEntityModule::BuildPotentialCollisionList(
        const BrnTrafficIO::InputBuffer_PrePhysics* lpInput,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
        TotalTrafficBitArray* lpCreatedBodies)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 5550);
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5551);
    CGS_ASSERT_AT(lpCreatedBodies != 0, "lpCreatedBodies != NULL", CGS_ARTIST_FILE, 5552);

    // Either half of an overlap pair, or both, can be a traffic car the scene says something is about to touch.
    const s32 liOverlapQueueLen = lpInput->GetOverlapPairsQueue()->GetLength();
    for (s32 liOverlap = 0; liOverlap < liOverlapQueueLen; ++liOverlap)
    {
        const CgsSceneManager::SceneManagerIO::OutOverlapPair* lpPair = &lpInput->GetOverlapPairsQueue()->GetEvent(liOverlap);

        const CgsSceneManager::EntityId lEntityIdA = lpPair->muVolumeInstanceIdA.GetEntityId();
        const CgsSceneManager::EntityId lEntityIdB = lpPair->muVolumeInstanceIdB.GetEntityId();

        if (lEntityIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
        {
            HandleHalfPotentialContact(lEntityIdA, lpPair->muVolumeInstanceIdA, lEntityIdB, lpOutput, lpCreatedBodies);
        }
        if (lEntityIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
        {
            HandleHalfPotentialContact(lEntityIdB, lpPair->muVolumeInstanceIdB, lEntityIdA, lpOutput, lpCreatedBodies);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HandleHalfPotentialContact  @ 0x82747F58
//
// Complete, 0x82747F64..0x827480CC. The two flag tests are the console's byte read of mxFlags
// (`lbz r11,5(vehicle)` at this + (idx+0x55)*128 + 5, i.e. maVehicles base +10880 stride 128)
// masked with 1 and 8 -- IsAlive() and !IsPhysical(), reached BY NAME here.
//
// The FOURTH argument the console passes -- the OTHER half's entity word -- becomes
// AddVehicleToPhysics's lTargetEntityId, which is what the physics side records as the
// vehicle that provoked the promotion.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandleHalfPotentialContact(
        CgsSceneManager::EntityId lVehicleEntity,
        CgsSceneManager::VolumeInstanceId lVehicleVolumeId,
        CgsSceneManager::EntityId lOtherEntity,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
        TotalTrafficBitArray* lpCreatedBodies)
{
    const u32 luVehicle = lVehicleEntity.GetEntityIndex();
    const Vehicle* lpVehicle = GetVehicle(luVehicle);
    if (lpVehicle->IsAlive() && !lpVehicle->IsPhysical() && !lpCreatedBodies->IsBitSet(luVehicle))
    {
        AddVehicleToPhysics(luVehicle, lOtherEntity, lpOutput->GetVehicleInputInterface(),
                            BrnPhysics::Vehicle::E_TRAFFIC_TYPE_POTENTIAL, lpCreatedBodies);
    }
}

    // _AssertLayout pins relative member order and asm-attested array counts, never absolute
    // byte offsets: the console displacements quoted above are 32-bit-pointer values and mean
    // nothing on this target. It is a static member so offsetof reaches the private members.
    void TrafficEntityModule::_AssertLayout()
    {
        // ⭐⭐⭐ TrafficPhysicsInfo IS AN ABSOLUTE-OFFSET EXCEPTION, and it has to be, because the
        // console reaches this record by a HARD-CODED STRIDE, not by a member name:
        //     RecordTrafficVehicleIsPhysical @0x82721130  `mulli r10, r29, 0x1010`   (4112)
        //     ProcessDeformationData         @0x8271E8E8  `mulli r11, r28, 0x1010`
        //     the array base is `this + 0x58210` == 360976, and 463776 - 360976 == 25 * 4112.
        // Every member offset below is therefore a CONSOLE FACT read off a store, and the record
        // has no pointers in it, so the host layout can and must reproduce them exactly. The
        // record was 4192 bytes here until 2026-09-06 (an s32 light-tag array the console stores
        // as bytes), which put every member from mabWheelExists onward 72 bytes out; nothing in
        // the tree could see it, because the array is a typed C array and the stride was
        // self-consistently wrong. See BrnTrafficEntityModule.h's banner on maLightTagPointTypes.
        CGS_STATIC_ASSERT((sizeof(TrafficPhysicsInfo) == 4112),
                      "TrafficPhysicsInfo must be the console's 0x1010 stride");
        CGS_STATIC_ASSERT((sizeof(TrafficPhysicsInfo::DetachedPartRenderQueue) == 1312),
                      "mDetachedPartQueue == 32 + 20*64 (ARTIST, not the DWARF EventQueue)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, maLightTagPointTypes) == 4016),
                      "maLightTagPointTypes @ +0xFB0 (ProcessDeformationData stbx base 0x591C0)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, mabWheelExists) == 4040),
                      "mabWheelExists @ +0xFC8 (BrnTrafficEntityModule_Render.cpp 'info+4040+i')");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, mfStuckTimeFront) == 4044),
                      "mfStuckTimeFront @ +0xFCC (UpdateVehicleStuckTimers @0x82708D90)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, mfStuckTimeBack) == 4048),
                      "mfStuckTimeBack @ +0xFD0 (UpdateVehicleStuckTimers @0x82708DA8)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, mfSteeringDirection) == 4060),
                      "mfSteeringDirection @ +0xFDC (RecordTrafficVehicleIsPhysical stfsx 0x591EC)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, mfDrivingDirection) == 4064),
                      "mfDrivingDirection @ +0xFE0 (RecordTrafficVehicleIsPhysical stfsx 0x591F0)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, miNumLightLocators) == 4068),
                      "miNumLightLocators @ +0xFE4 (ProcessDeformationData stbx 0x591F4)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, muContactSideFlags) == 4104),
                      "muContactSideFlags @ +0x1008 (UpdateVehicleStuckTimers)");
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, miVehicleIndex) == 4106),
                      "miVehicleIndex @ +0x100A (TrafficPhysicsInfo::Construct sth)");

        // The state block, ten consecutive DWARF members (:602-:613) on ten consecutive X360
        // offsets 0x2F0..0x314. The Prepare/LoadData ladders and the state machine need it.
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, mePrepareStage)
                      <  offsetof(TrafficEntityModule, meReleaseStage)), "mePrepareStage before meReleaseStage");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meReleaseStage)
                      <  offsetof(TrafficEntityModule, meResourceStage)), "meReleaseStage before meResourceStage");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meResourceStage)
                      <  offsetof(TrafficEntityModule, meEmptyTrafficPoolState)), "meResourceStage before meEmptyTrafficPoolState");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meEmptyTrafficPoolState)
                      <  offsetof(TrafficEntityModule, meState)), "meEmptyTrafficPoolState before meState");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meState)
                      <  offsetof(TrafficEntityModule, meStartingUpState)), "meState before meStartingUpState");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meStartingUpState)
                      <  offsetof(TrafficEntityModule, meRunningState)), "meStartingUpState before meRunningState");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meRunningState)
                      <  offsetof(TrafficEntityModule, meRunningStateToUseAfterStartup)), "meRunningState before meRunningStateToUseAfterStartup");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meRunningStateToUseAfterStartup)
                      <  offsetof(TrafficEntityModule, meTearingDownState)), "meRunningStateToUseAfterStartup before meTearingDownState");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, meTearingDownState)
                      <  offsetof(TrafficEntityModule, mReceiverQueue)), "meTearingDownState before mReceiverQueue");

#if defined(_XBOX)
        // ARTIST Reset, ManageTriggers and Construct pin this boundary and the pool that follows.
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, mTrafficLightManager) == 0x53790), "ARTIST light manager");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, mHullsToAddTriggersFor) == 0x54A60), "ARTIST hull trigger array");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maTrafficPhysicsInfoList) == 0x58210), "ARTIST traffic physics pool");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maTrafficPhysicsInfoListBits) == 0x713A0), "ARTIST traffic physics bits");
#endif

        // The three vehicle pools are one array, in the order the console's base element
        // indices (85 / 485 / 684) spell, with the axle array after it.
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maVehicles)
                      <  offsetof(TrafficEntityModule, maVehicleAxles)), "maVehicles before maVehicleAxles");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maVehicleAxles)
                      <  offsetof(TrafficEntityModule, maVehicleTransforms)), "maVehicleAxles before maVehicleTransforms");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maVehicleTransforms)
                      <  offsetof(TrafficEntityModule, maParams)), "maVehicleTransforms before maParams");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maParams)
                      <  offsetof(TrafficEntityModule, maParamTransforms)), "maParams before maParamTransforms");

        // The tail run the Prepare stages walk, in DWARF order (:938 -> :944).
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, mStreamer)
                      <  offsetof(TrafficEntityModule, maVehicleTypeRuntime)), "mStreamer before maVehicleTypeRuntime");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, maVehicleTypeRuntime)
                      <  offsetof(TrafficEntityModule, miResourceRequestCount)), "maVehicleTypeRuntime before miResourceRequestCount");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, miResourceRequestCount)
                      <  offsetof(TrafficEntityModule, mpVehicleList)), "miResourceRequestCount before mpVehicleList");
        CGS_STATIC_ASSERT((offsetof(TrafficEntityModule, mpVehicleList)
                      <  offsetof(TrafficEntityModule, maStoredAITrafficData)), "mpVehicleList before maStoredAITrafficData");

        // Asm-attested array counts (pool capacities; see BrnTrafficConstants.h).
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maVehicles) / sizeof(Vehicle) == 600),
                      "maVehicles holds KU_MAX_TOTAL_TRAFFIC == 600 (asm 0x258)");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maVehicleAxles) / sizeof(VehicleAxles) == 600),
                      "maVehicleAxles is one per vehicle slot");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maStaticTrafficParams) / sizeof(StaticTrafficParam) == 199),
                      "maStaticTrafficParams holds KU_MAX_STATIC_TRAFFIC == 199 (asm 0xC7)");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maParams) / sizeof(Param) == 400),
                      "maParams holds KU_MAX_PARAMS == 400");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maVehicleTypeRuntime) / sizeof(VehicleTypeRuntime) == 96),
                      "maVehicleTypeRuntime holds KU_MAX_VEHICLE_TYPES == 96");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maStoredAITrafficData) / sizeof(StoredAITrafficData) == 8),
                      "maStoredAITrafficData is one per active race car (Prepare stage 4 walks 8)");
        CGS_STATIC_ASSERT((sizeof(((TrafficEntityModule*)0)->maGenerators) / sizeof(GeneratorAddress) == 512),
                      "maGenerators holds KU_MAX_GENERATORS == 512");

        // Pointer-free record sizes, pinned by the console's container strides. These are the
        // only absolute sizes pinned here: no record holds a pointer, so the console and host
        // byte sizes are the same number for the same reason.
        CGS_STATIC_ASSERT((sizeof(PurgatoryInfo) == 4),
                      "PurgatoryInfo == 4 (Array<PurgatoryInfo,N> count word at N*4)");
        CGS_STATIC_ASSERT((sizeof(VehicleRenderInfo) == 12),
                      "VehicleRenderInfo == 12 (Array<VehicleRenderInfo,64> count word at 0x300)");
        CGS_STATIC_ASSERT((sizeof(HullChangeInfo) == 8),
                      "HullChangeInfo == 8 (Array<HullChangeInfo,400> count word at 0xC80)");
        CGS_STATIC_ASSERT((sizeof(TrafficCrashInfo) == 16),
                      "TrafficCrashInfo == 16 (Array<TrafficCrashInfo,160> count word at 0xA00)");
        CGS_STATIC_ASSERT((sizeof(FiredKillZoneInfo) == 16),
                      "FiredKillZoneInfo == 16 (Array<FiredKillZoneInfo,8> count word at 0x80)");
        CGS_STATIC_ASSERT((sizeof(CollidableVehicleInfo4) == 128),
                      "CollidableVehicleInfo4 == 128 (eight Vector4 lanes; operator[] shifts by 7)");
        CGS_STATIC_ASSERT((sizeof(CrashingThingData) == 32),
                      "CrashingThingData == 32 (Array<CrashingThingData,168> operator[] shifts by 5)");
        CGS_STATIC_ASSERT((sizeof(StoredAITrafficData) == 136),
                      "StoredAITrafficData == 136 (Prepare stage 4 stride)");
        CGS_STATIC_ASSERT((sizeof(DEBUG_VehicleFuzzyLogic) == 64),
                      "DEBUG_VehicleFuzzyLogic == 64 (Prepare stage 4 allocates 40 * 64 == 2560)");
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::AddVehicleToPhysics  @ 0x827425B0 (462)   DWARF :1405
//
// THE world -> physics hop. Builds the spawn event's payload and posts it on the
// VehicleInputInterface, then marks the vehicle in lpCreatedBodies.
// Prologue 0x827425BC..0x827425D4: r3 this, r4 luVehicle, r5 lTargetEntityId,
// r6 lpVehicleInputInterface, r7 leTrafficType, r8 lpCreatedBodies.
//
// The console displacements, all reached BY NAME below:
//   &v8[32*idx + 2720]               == &maVehicles[luVehicle]  (stride 128, base +10880)
//   v8 + 116240                      == mpData                  (X360 +0x71840)
//   TrafficData +0x2C / +0x34        == mpaVehicleTypes / mpaVehicleAssets
//   v8 + ((32*type)&0x1FE0) + 482156 == maTrafficVehiclePhysicsSpecs[type] + 0x14, the
//        {mpThis, muThreadId} pair BaseResourcePtr::CreateFromHandle seats the SOURCE handle
//        in -- i.e. GetResourceHandle(). Same seat _Render.cpp:681 already documents.
// ----------------------------------------------------------------------------
void TrafficEntityModule::AddVehicleToPhysics(
        u32 luVehicle,
        CgsSceneManager::EntityId lCrasherID,
        BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInputInterface,
        BrnPhysics::Vehicle::ETrafficType leTrafficType,
        TotalTrafficBitArray* lpCreatedBodies)
{
    CGS_ASSERT_AT(lpVehicleInputInterface != 0, "lpVehicleInputInterface", CGS_ARTIST_FILE, 5632);
    CGS_ASSERT_AT(lpCreatedBodies != 0, "lpCreatedBodies", CGS_ARTIST_FILE, 5633);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    if (lpVehicle->GetOtherHalfIndex() == KU_INVALID_VEHICLE)
    {
        if (lpVehicleInputInterface->IsRoomForPhysicalTraffic())
        {
            Vector3 lInitialVelocity;
            Vector3 lAngularVelocity;
            u8 luAttribsId;
            Matrix44Affine lTransform;
            CalculateInitialPhysicalState(lpVehicle, GetVehicleTransform(luVehicle),
                                          lInitialVelocity, lAngularVelocity, &luAttribsId, lTransform);

            u32 luAssetId = mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()].muAssetId;
            CgsID lVehicleCgsID = mpData->mpaVehicleAssets[luAssetId].GetVehicleId();

            lpVehicleInputInterface->CreatePhysicalTraffic(
                MakeTrafficVolumeInstanceId(luVehicle), lCrasherID, lTransform, lInitialVelocity, lAngularVelocity,
                GetCarAssetAttribKey(luVehicle),
                maTrafficVehiclePhysicsSpecs[lpVehicle->GetVehicleType()].GetResourceHandle(),
                leTrafficType, lpVehicle->IsCab(), lVehicleCgsID);
            lpCreatedBodies->SetBit(luVehicle);
        }
        else
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "CreateTrafficEventQueue is full\n";
            }
        }
    }
    else
    {
        // The cab and its trailer go over together, whichever half was asked for.
        if (lpVehicleInputInterface->IsRoomForArticulatedTraffic())
        {
            u32 luCab;
            u32 luTrailer;
            if (lpVehicle->IsOfTrailerSpecies())
            {
                luCab = lpVehicle->GetCabIndex();
                luTrailer = luVehicle;
            }
            else
            {
                luTrailer = lpVehicle->GetTrailerIndex();
                luCab = luVehicle;
            }

            Vehicle* lpCab = GetVehicle(luCab);
            Vehicle* lpTrailer = GetVehicle(luTrailer);

            Matrix44Affine lTransform_Cab;
            Vector3 lInitialVelocity_Cab;
            Vector3 lAngularVelocity_Cab;
            u8 luAttribsId_Cab;
            CgsID lVehicleCgsID_Cab;
            u32 luAssetId_Cab;
            Matrix44Affine lTransform_Trailer;
            Vector3 lInitialVelocity_Trailer;
            Vector3 lAngularVelocity_Trailer;
            u8 luAttribsId_Trailer;
            CgsID lVehicleCgsID_Trailer;
            u32 luAssetId_Trailer;

            CalculateInitialPhysicalState(lpCab, GetVehicleTransform(luCab),
                                          lInitialVelocity_Cab, lAngularVelocity_Cab, &luAttribsId_Cab, lTransform_Cab);
            CalculateInitialPhysicalState(lpTrailer, GetVehicleTransform(luTrailer),
                                          lInitialVelocity_Trailer, lAngularVelocity_Trailer, &luAttribsId_Trailer, lTransform_Trailer);

            luAssetId_Cab = mpData->mpaVehicleTypes[lpCab->GetVehicleType()].muAssetId;
            lVehicleCgsID_Cab = mpData->mpaVehicleAssets[luAssetId_Cab].GetVehicleId();
            luAssetId_Trailer = mpData->mpaVehicleTypes[lpTrailer->GetVehicleType()].muAssetId;
            lVehicleCgsID_Trailer = mpData->mpaVehicleAssets[luAssetId_Trailer].GetVehicleId();

            lpVehicleInputInterface->CreateArticulatedTraffic(
                MakeTrafficVolumeInstanceId(luCab), lTransform_Cab, lInitialVelocity_Cab, lAngularVelocity_Cab,
                GetCarAssetAttribKey(luCab),
                maTrafficVehiclePhysicsSpecs[lpCab->GetVehicleType()].GetResourceHandle(), lVehicleCgsID_Cab,
                MakeTrafficVolumeInstanceId(luTrailer), lTransform_Trailer, lInitialVelocity_Trailer, lAngularVelocity_Trailer,
                GetCarAssetAttribKey(luTrailer),
                maTrafficVehiclePhysicsSpecs[lpTrailer->GetVehicleType()].GetResourceHandle(), lVehicleCgsID_Trailer,
                leTrafficType);
            lpCreatedBodies->SetBit(luCab);
            lpCreatedBodies->SetBit(luTrailer);
        }
        else
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "CreateArticulatedTrafficEventQueue is full\n";
            }
        }
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::CleanUpCrashedVehiclePhysics  @0x82720960  (76 insns)
//
// Drain maNewRemovedVehicles into the physics RemoveTrafficEvent queue, then clear it. The
// console re-reads the array length every iteration (`lwz 0x140(r26)` inside the loop).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::CleanUpCrashedVehiclePhysics(
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5758);   // .cpp baked 0x167E

    // Owner 2 in the entity word's high byte (0x827209A0 / 0x827209B8 `li 1 ; rldicr 57`); each pass replaces the index only.
    CgsSceneManager::VolumeInstanceId lVolumeInstanceID =
        static_cast<u64>(BrnPhysics::Vehicle::KU_ENTITYTYPE_TRAFFIC_VEHICLE) << 56;

    for (u32 luRemovedVehicle = 0; luRemovedVehicle < maNewRemovedVehicles.GetLength(); ++luRemovedVehicle)
    {
        const u32 luVehicle = maNewRemovedVehicles.GetItem(luRemovedVehicle);

        lVolumeInstanceID.SetEntityIDEntityIndex(luVehicle);
        lpOutput->GetVehicleInputInterface()->RemovePhysicalTraffic(lVolumeInstanceID);
    }

    maNewRemovedVehicles.Clear();   // 0x82720A78..0x82720A84 (`stwx 0` into the count word)
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CreateBodiesForCrashingNetworkTraffic  @ 0x8274B4B0 (108)   DWARF :1419
//
// PrePhysicsUpdate's RUNNING arm, after SendEmergencyCrashEvents (0x8274C7EC). Every traffic car
// a remote player crashed (HandleCrashingNetworkTraffic appends its index online) becomes a
// CRASHING physics body whose causer is the LOCAL player's race car. Locals per the
// BrnTrafficUnity.cpp hints: lPlayerId (:5695, built by an inlined EntityId::Set),
// luCrashedVehicle (:5698), luVehicle (:5701).
//
//   0x8274B4CC / 0x8274B4F4  asserts "lpOutput != NULL" (.cpp 0x16A2 = 5794), "lpCreatedBodies" (5795)
//   0x8274B518..0x8274B590   lbzx +0x717DC (IsPlayingOnlineGameMode) ; bne -> skip, else the
//                            count at this + 0x57CF4 + 0x140 must be 0: assert
//                            "IsPlayingOnlineGameMode() || maNewCrashedNetworkVehicles.GetLength()
//                            == 0" (5796). Assert only -- no early return.
//   0x8274B594..0x8274B5C4   lwzx +0x713F0 (meLocalPlayerIndex) ; cmplwi 0x4000 -> assert
//                            "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)" (CgsEntityId.h:116)
//   0x8274B5C8..0x8274B5D0   lPlayerId = (index << 10) | 0x01000000 (owner 1, the race car)
//   0x8274B5DC..0x8274B644   for each u16 entry (count re-read per iteration, GetItem 0x8270D158):
//                            SafeRequestMakeVehiclePhysical(entry, r5 0 E_PHYSICALREASON_CRASHED,
//                            lPlayerId, r7 1 E_TRAFFIC_TYPE_CRASHING, r8 0 eCrashTrafficType_Standard,
//                            lpOutput, lpCreatedBodies)
//   0x8274B648..0x8274B654   `stwx 0` over this + 0x57E34 (the count word) == Clear()
// ----------------------------------------------------------------------------
void TrafficEntityModule::CreateBodiesForCrashingNetworkTraffic(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                                                TotalTrafficBitArray* lpCreatedBodies)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5794);
    CGS_ASSERT_AT(lpCreatedBodies != 0, "lpCreatedBodies", CGS_ARTIST_FILE, 5795);
    CGS_ASSERT_AT(IsPlayingOnlineGameMode() || maNewCrashedNetworkVehicles.GetLength() == 0,
               "IsPlayingOnlineGameMode() || maNewCrashedNetworkVehicles.GetLength() == 0",
                                         CGS_ARTIST_FILE, 5796);

    // The inlined EntityId::Set(race car, meLocalPlayerIndex, part 0): only the index bound
    // survives as an assert (CgsEntityId.h:116, li r5,0x74 at 0x8274B5B0); owner and part are
    // constants.
    const u32 luPlayerIndex = static_cast<u32>(meLocalPlayerIndex);
    CGS_ASSERT_AT(luPlayerIndex < (1u << KU_NUM_BITS_FOR_ENTITY_NUM),
               "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)",
                                         "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h", 116);
    CgsSceneManager::EntityId lPlayerId;
    lPlayerId = (luPlayerIndex << KU_RACE_CAR_PART_INDEX_SHIFT) | KU_RACE_CAR_OWNER_PACKED;

    for (u32 luCrashedVehicle = 0; luCrashedVehicle < maNewCrashedNetworkVehicles.GetLength(); ++luCrashedVehicle)
    {
        const u32 luVehicle = maNewCrashedNetworkVehicles.GetItem(luCrashedVehicle);
        SafeRequestMakeVehiclePhysical(luVehicle,
                                       E_PHYSICALREASON_CRASHED,
                                       lPlayerId,
                                       BrnPhysics::Vehicle::E_TRAFFIC_TYPE_CRASHING,
                                       BrnPhysics::Vehicle::eCrashTrafficType_Standard,
                                       lpOutput,
                                       lpCreatedBodies);
    }

    maNewCrashedNetworkVehicles.Clear();
}

// -------------------------------------------------------------------------------------------------
// @0x82732C68  TrafficEntityModule::HandleExternalResponses
//   DWARF spelling at the boundary: void HandleExternalResponses(const InputBuffer_PostPhysics*)
//   The three `luVehicle >= KU_MAX_TOTAL_TRAFFIC` continues are HOST OOB NETS, not console
//   branches (0x8273392C `blt` skips only the assert; the console indexes anyway). Unreachable
//   today -- every entity id the physics side publishes is in range.
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::HandleExternalResponses(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 6215);

    s32 liEvent;

    // Traffic the physics crashed.
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficCrashedEventQueue* lpCrashedTrafficEvents =
        lpInput->GetVehicleManagerOutputInterface()->GetCrashedTrafficEventQueue();
    for (liEvent = 0; liEvent < lpCrashedTrafficEvents->GetLength(); ++liEvent)
    {
        const BrnPhysics::Vehicle::TrafficCrashedEvent* lpEvent           = &lpCrashedTrafficEvents->GetEvent(liEvent);
        CgsSceneManager::VolumeInstanceId               lVolumeInstanceId = lpEvent->mTrafficVolumeInstanceID;
        CgsSceneManager::EntityId                       lCrasherEntityId  = lpEvent->mCrasherEntityID;

        CGS_ASSERT_STREAM_AT(lVolumeInstanceId.GetEntityId() != lCrasherEntityId,
                             "Vehicle " << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lCrasherEntityId) << " crashed into itself",
                             CGS_ARTIST_FILE, 6227);
        CGS_ASSERT_STREAM_AT(lVolumeInstanceId.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                             "Crashed traffic event not referring to traffic - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lVolumeInstanceId.GetEntityId()),
                             CGS_ARTIST_FILE, 6230);

        u32 luVehicle = lVolumeInstanceId.GetEntityId().GetEntityIndex();
        CGS_ASSERT_STREAM_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                             "Crashed traffic event referring to invalid traffic vehicle - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lVolumeInstanceId.GetEntityId()),
                             CGS_ARTIST_FILE, 6233);

        Vehicle* lpVehicle = GetVehicle(luVehicle);
        if (!lpVehicle->IsAlive())
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "TRAF WARNING: Physics told us that vehicle " << luVehicle << " crashed, but it isn't even alive!\n";
        }
        else
        {
            RecordTrafficVehicleIsPhysical(luVehicle, lVolumeInstanceId.GetEntityId(), lCrasherEntityId,
                                           BrnPhysics::Vehicle::eCrashTrafficType_Standard, 0.0f, 0.0f);

            mfCrashSliderCrashScore += mfCrashSliderCrashScoreFactor * KF_CRASHSLIDER_CRASH_SCORE_FOR_TRAFFIC;

            // Every other pair of parked cars has an alarm.
            if (lpVehicle->IsOfStaticSpecies() && (luVehicle & 2) == 2)
            {
                lpVehicle->SetAlarmOn(true);
            }

            // The other half of an articulated vehicle crashes with it.
            if (lpVehicle->IsOfStandardSpecies())
            {
                if (lpVehicle->GetTrailerIndex() != KU_INVALID_VEHICLE)
                {
                    Vehicle* lpCab     = lpVehicle;
                    u32      luTrailer = lpCab->GetTrailerIndex();
                    Vehicle* lpTrailer = GetVehicle(luTrailer);
                    CGS_ASSERT_STREAM_AT(lpTrailer->GetCabIndex() == luVehicle,
                                         "Mismatched artic parts: cab id=" << luVehicle << ", thinks trailer is " << luTrailer
                                             << ", trailer thinks cab is " << lpTrailer->GetCabIndex(),
                                         CGS_ARTIST_FILE, 6275);

                    if (!lpTrailer->IsCrashing() && lpEvent->mCrasherEntityID.GetEntityIndex() != luTrailer)
                    {
                        TrafficCrashInfo lCrashInfo;
                        lCrashInfo.mVictimId = MakeTrafficEntityId(luTrailer);
                        lCrashInfo.mCauserId = lpEvent->mCrasherEntityID;
                        if (!lCrashInfo.mCauserId.IsValid())
                        {
                            lCrashInfo.mCauserId = MakeTrafficEntityId(luVehicle);
                        }
                        lCrashInfo.muCrashTrafficType = BrnPhysics::Vehicle::eCrashTrafficType_Standard;
                        CGS_ASSERT_STREAM_AT(lCrashInfo.mVictimId != lCrashInfo.mCauserId,
                                             "Trailer's been told to crash into itself: "
                                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lCrashInfo.mVictimId),
                                             CGS_ARTIST_FILE, 6292);
                        maEmergencyCrashingVehicles.Append(lCrashInfo);
                    }
                }
            }
            else if (lpVehicle->IsOfTrailerSpecies())
            {
                if (lpVehicle->GetOtherHalfIndex() != KU_INVALID_VEHICLE)
                {
                    Vehicle* lpTrailer = lpVehicle;
                    u32      luCab     = lpTrailer->GetCabIndex();
                    Vehicle* lpCab     = GetVehicle(luCab);

                    if (!lpCab->IsCrashing() && lpEvent->mCrasherEntityID.GetEntityIndex() != luCab)
                    {
                        CGS_ASSERT_STREAM_AT(lpCab->GetTrailerIndex() == luVehicle,
                                             "Mismatched artic parts: trailer id=" << luVehicle << ", thinks cab is " << luCab
                                                 << ", cab thinks trailer is " << lpCab->GetTrailerIndex(),
                                             CGS_ARTIST_FILE, 6310);

                        TrafficCrashInfo lCrashInfo;
                        lCrashInfo.mVictimId = MakeTrafficEntityId(luCab);
                        lCrashInfo.mCauserId = lpEvent->mCrasherEntityID;
                        if (!lCrashInfo.mCauserId.IsValid())
                        {
                            lCrashInfo.mCauserId = MakeTrafficEntityId(luVehicle);
                        }
                        lCrashInfo.muCrashTrafficType = BrnPhysics::Vehicle::eCrashTrafficType_Standard;
                        CGS_ASSERT_STREAM_AT(lCrashInfo.mVictimId != lCrashInfo.mCauserId,
                                             "Cab's been told to crash into itself: "
                                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lCrashInfo.mVictimId),
                                             CGS_ARTIST_FILE, 6324);
                        maEmergencyCrashingVehicles.Append(lCrashInfo);
                    }
                }
            }
        }
    }

    // Traffic a race car slammed.
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficSlammedEventQueue* lpSlammedTrafficEvents =
        lpInput->GetVehicleManagerOutputInterface()->GetSlammedTrafficEventQueue();
    for (liEvent = 0; liEvent < lpSlammedTrafficEvents->GetLength(); ++liEvent)
    {
        const BrnPhysics::Vehicle::TrafficSlammedEvent* lpEvent              = &lpSlammedTrafficEvents->GetEvent(liEvent);
        CgsSceneManager::EntityId                       lTrafficId           = lpEvent->mTrafficId;
        CgsSceneManager::EntityId                       lEntityThatSlammedIt = lpEvent->mEntityThatSlammedIt;
        BrnPhysics::Vehicle::eCrashTrafficType          leCrashTrafficType   = lpEvent->meCrashTrafficType;

        CGS_ASSERT_AT(leCrashTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed,
                      "leCrashTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed", CGS_ARTIST_FILE, 6341);
        CGS_ASSERT_STREAM_AT(lTrafficId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                             "Slammed traffic event not referring to traffic - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTrafficId),
                             CGS_ARTIST_FILE, 6344);

        u32 luVehicle = lTrafficId.GetEntityIndex();
        CGS_ASSERT_STREAM_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                             "Slammed traffic event referring to invalid traffic vehicle - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTrafficId),
                             CGS_ARTIST_FILE, 6347);

        Vehicle* lpVehicle = GetVehicle(luVehicle);
        if (!lpVehicle->IsAlive())
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "TRAF WARNING: Physics told us that vehicle " << luVehicle << " slammed, but it isn't even alive!\n";
        }
        else
        {
            if (lpVehicle->IsOfStaticSpecies() && (luVehicle & 2) == 2)
            {
                lpVehicle->SetAlarmOn(true);
            }

            if (!lpVehicle->IsPhysical())
            {
                RecordTrafficVehicleIsPhysical(luVehicle, lTrafficId, lEntityThatSlammedIt, leCrashTrafficType,
                                               lpEvent->mfSteeringDirection, lpEvent->mfDriveDirection);
            }
        }
    }

    // Where the physics put the physical traffic this frame.
    const BrnPhysics::Vehicle::VehicleOutputInterface::PhysicalTrafficStateQueue* lpPhysicalTrafficStateQueue =
        lpInput->GetVehicleOutputInterface()->GetTrafficStateQueue();
    for (liEvent = 0; liEvent < lpPhysicalTrafficStateQueue->GetLength(); ++liEvent)
    {
        const BrnPhysics::Vehicle::PhysicalTrafficState* lpEvent   = &lpPhysicalTrafficStateQueue->GetEvent(liEvent);
        CgsSceneManager::EntityId                        lEntityId = lpEvent->mEntityID;

        CGS_ASSERT_STREAM_AT(lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                             "Crashed traffic state not referring to traffic - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lEntityId),
                             CGS_ARTIST_FILE, 6396);

        u32 luVehicle = lEntityId.GetEntityIndex();
        CGS_ASSERT_STREAM_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                             "Crashed traffic update referring to invalid traffic vehicle - entity id was "
                                 << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lEntityId),
                             CGS_ARTIST_FILE, 6399);

        Vehicle* lpVehicle = &maVehicles[luVehicle];
        if (lpVehicle->IsAlive())
        {
            CGS_ASSERT_STREAM_AT(lpVehicle->IsPhysical(),
                                 "Vehicle " << luVehicle << " with ID " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lEntityId)
                                     << " is alive but not physical",
                                 CGS_ARTIST_FILE, 6405);

            TrafficPhysicsInfo*       lpPhysicsInfo        = GetTrafficPhysicsInfoForVehicl(luVehicle);
            const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());

            // The physics body sits at the centre of the bounding box: take the offset back out.
            Matrix44Affine lTransform    = lpEvent->mTransform;
            Matrix44Affine lInvTranslate = rw::math::vpu::Matrix44AffineFromTranslation(-lpVehicleTypeRuntime->GetBBoxOffset());
            lTransform = lInvTranslate * lTransform;
            SetVehicleTransform(luVehicle, lTransform);

            CGS_ASSERT_STREAM_AT(lpPhysicsInfo->miVehicleIndex == static_cast<s32>(luVehicle),
                                 "\nCrashingVehiclesPartsList went out of sync:  luVehicle = " << luVehicle
                                     << ", lpVehicle->miPhysicalPartsIndex = " << lpVehicle->GetPhysicalPartsIndex()
                                     << ", maCrashingVehiclePartsList[].miVehicleIndex = "
                                     << maTrafficPhysicsInfoList[lpVehicle->GetPhysicalPartsIndex()].miVehicleIndex,
                                 CGS_ARTIST_FILE, 6424);

            memcpy(lpPhysicsInfo->maWheelTransforms, lpEvent->maWheelTransforms, sizeof(lpPhysicsInfo->maWheelTransforms));

            // The height above the road is measured from the vehicle's origin, not from the centre of the box.
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad = lpEvent->mvRoadTestNormal_HeightAboveRoad;
            Vector3  lPositionOffset  = lpEvent->mTransform.Pos() - lTransform.Pos();
            VecFloat lHeightAboveRoad = lpEvent->mvRoadTestNormal_HeightAboveRoad.GetPlus() - lPositionOffset.GetY();
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.SetPlus(lHeightAboveRoad);

            lpPhysicsInfo->mbIsDeforming = lpPhysicsInfo->mbIsDeforming || lpEvent->mbIsDeforming;

            lpVehicle->SetFrozen(lpEvent->mbFrozen);
            lpVehicle->SetLinearVelocity(lpEvent->mLinearVelocity);
            lpVehicle->SetSpeed(rw::math::vpu::Dot(lpEvent->mLinearVelocity, lTransform.At()));
            lpVehicle->SetSteering(lpEvent->mfSteering);
        }
    }

    // Race car crashes feed the crash slider.
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpCrashedRaceCarEvents =
        lpInput->GetVehicleManagerOutputInterface()->GetRaceCarCrashEventQueue();
    for (liEvent = 0; liEvent < lpCrashedRaceCarEvents->GetLength(); ++liEvent)
    {
        const BrnPhysics::Vehicle::RaceCarCrashEvent* lpEvent = &lpCrashedRaceCarEvents->GetEvent(liEvent);
        if (lpEvent->mbIsPrimaryCrash)
        {
            if (lpEvent->mbCarIsAI)
            {
                mfCrashSliderCrashScore += mfCrashSliderCrashScoreFactor * KF_CRASHSLIDER_CRASH_SCORE_FOR_RACECAR;
            }
            else
            {
                mfCrashSliderCrashScore += mfCrashSliderCrashScoreFactor * KF_CRASHSLIDER_CRASH_SCORE_FOR_PLAYER;
            }
        }
    }
}

// ============================================================================
// BrnTraffic::TrafficEntityModule::HandlePropModuleRequests  @ 0x82720A90  (118 insns)  REAL
// DWARF :1443  void HandlePropModuleRequests(const InputBuffer_PrePhysics*,
//                                            OutputBuffer_PrePhysics*)
//
// lpOutput is asserted and then never read: r31 holds it across the assert block
// (0x82720AD4..0x82720AF4) and is reused as the loop counter from `li r31,0` @0x82720B30 on.
// The parameter is in the DWARF signature and the assert is a real side effect, so both stay
// and no use is invented.
//
// The two "lpEvent" asserts check the addresses returned by the out-of-line GetEvent(int)
// calls at 0x82720B60 and 0x82720C08.
//
// The restore ring is reached by name, not by the console's +0x8C == 12 + 32*4 ==
// sizeof(EventQueue<TrafficLightKnockDownEvent,32>). The host queue's mpEvents is 8 bytes, so
// that literal is wrong here; GetTrafficLightRestoreQueue() is the same expression correctly.
//
// operator-> runs once per event inside each loop (0x82720B90 / 0x82720C38) and the loop bound
// is re-read from the queue every pass (0x82720BA8 / 0x82720C50). Neither is hoisted.
//
// The DWARF names the accessor TrafficLightRestoreEvent::GetInstanceID(); the tree spells the
// member muPayload (BrnPropToTrafficInterface.h:47/:67), which is what is used.
// ============================================================================
void TrafficEntityModule::HandlePropModuleRequests(
        const BrnTrafficIO::InputBuffer_PrePhysics* lpInput,
        BrnTrafficIO::OutputBuffer_PrePhysics*      lpOutput )
{
    using BrnWorld::PropEntityIO::TrafficLightKnockDownEvent;
    using BrnWorld::PropEntityIO::TrafficLightRestoreEvent;

    CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 6485);
    CGS_ASSERT_AT(lpOutput != NULL, "lpOutput != NULL", CGS_ARTIST_FILE, 6486);

    const CgsModule::EventQueue<TrafficLightKnockDownEvent, 32>* lpTrafficLightKnockDownQueue =
        lpInput->GetPropToTrafficInterface()->GetTrafficLightKnockDownQueue();
    CGS_ASSERT_AT(lpTrafficLightKnockDownQueue != NULL, "lpTrafficLightKnockDownQueue", CGS_ARTIST_FILE, 6491);
    for (s32 liEvent = 0; liEvent < lpTrafficLightKnockDownQueue->GetLength(); ++liEvent)
    {
        const TrafficLightKnockDownEvent* lpEvent = &lpTrafficLightKnockDownQueue->GetEvent(liEvent);
        CGS_ASSERT_AT(lpEvent != NULL, "lpEvent", CGS_ARTIST_FILE, 6497);
        mTrafficLightManager.TrafficLightGotSmashed(&mpData->mTrafficLights, lpEvent->muPayload);
    }

    const CgsModule::EventQueue<TrafficLightRestoreEvent, 80>* lpTrafficLightRestoreQueue =
        lpInput->GetPropToTrafficInterface()->GetTrafficLightRestoreQueue();
    CGS_ASSERT_AT(lpTrafficLightRestoreQueue != NULL, "lpTrafficLightRestoreQueue", CGS_ARTIST_FILE, 6505);
    for (s32 liEvent = 0; liEvent < lpTrafficLightRestoreQueue->GetLength(); ++liEvent)
    {
        const TrafficLightRestoreEvent* lpEvent = &lpTrafficLightRestoreQueue->GetEvent(liEvent);
        CGS_ASSERT_AT(lpEvent != NULL, "lpEvent", CGS_ARTIST_FILE, 6510);
        mTrafficLightManager.TrafficLightGotRestored(&mpData->mTrafficLights, lpEvent->muPayload);
    }

}

    // Vehicle / param pool accessors. The three vehicle pools are one array (maVehicles)
    // addressed with three base element indices at a 128-byte stride: 85 / 485 / 684, which
    // differ by exactly 400 and 199. See BrnTrafficConstants.h for the derivation.

    // (GetVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStandardVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStaticVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)


    // (GetVehicleAxles(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStaticTrafficParam(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStaticTrafficParamFro(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStaticTrafficParamFromFullV(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetVehicleIndexFromStaticIndex(u32 luStaticVehicle) is header-inline: BrnTrafficEntityModule.h.)

    // (GetParam(u32 luParam) is header-inline: BrnTrafficEntityModule.h.)

    // (GetParamPlan(u32 luParam, u32 luPlan) is header-inline: BrnTrafficEntityModule.h.)

    // (GetParamPlan(u32 luParam, u32 luPlan) const is header-inline: BrnTrafficEntityModule.h.)

    // (GetParamNeedToSlowData(u32 luParam) is header-inline: BrnTrafficEntityModule.h.)

    // (GetParamTransform(u32 luParam) is header-inline: BrnTrafficEntityModule.h.)

    // (GetParamTransform(u32 luParam) const is header-inline: BrnTrafficEntityModule.h.)


// -------------------------------------------------------------------------------------------------
// @0x827340C0  TrafficEntityModule::HandleContactPoints
//   DWARF h:1462 `void HandleContactPoints(const InputBuffer_PostPhysics*)`; locals luPhysInfoBit,
//   lpPhysInfo, lpContactSpyInterface, lpTrafficContacts, liIndex, lpContact.
//
//   0x827340E0  "lpInput != NULL" (.cpp 6527) -- a tripwire, no early-out
//   0x8273416C  for r28 in [0, 25): the used-slot bit (`ldx` of this+0x713A0, i.e.
//               maTrafficPhysicsInfoListBits, + `sld`/`and`); the "invalid index" assert is
//               the inlined BitArray::IsBitSet's (CgsBitArray.h:203), hoisted to the first pass
//   0x827342AC  mfStuckTimerDebounce (+0xFD4) -= mfSimTimeStep (+0x713FC) and STORED, then
//   0x827342BC  `fcmpu f0, 0.0 ; bgt skip ; stb 0 -> +0x1008` -- the flags clear unless the
//               stored timer is still > 0, so a NaN timer clears them as well
//   0x827342DC  GetContactSpyInterface (0x827119A0) + "lpContactSpyInterface" (.cpp 6552)
//   0x82734308  `lwz mpData ; beq out` == ContactSpyInterface::IsValid()
//   0x82734314  mpData + 0x70A0 == GetTrafficContacts() + "lpTrafficContacts" (.cpp 6557)
//   0x8273433C  for liIndex < GetLength() (re-read every pass): GetEvent (0x82368330), then
//   0x82734370  ProcessContactPoint(lpContact, &lpContact->mEntityIdA)   (r5 = contact + 0)
//   0x82734380  ProcessContactPoint(lpContact, &lpContact->mEntityIdB)   (r5 = contact + 4)
//   0x82734384  `lbz +0x7286B` (mbDEBUGRenderContacts) -> DEBUG_RenderContactPoint(lpContact)
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::HandleContactPoints(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", KAC_ARTIST_ASSERT_SOURCE, 6527);

    for (u32 luPhysInfoBit = 0; luPhysInfoBit < KU_MAX_PHYSICAL_TRAFFIC_VEHICLES; ++luPhysInfoBit)
    {
        if (maTrafficPhysicsInfoListBits.IsBitSet(luPhysInfoBit))
        {
            TrafficPhysicsInfo* const lpPhysInfo = &maTrafficPhysicsInfoList[luPhysInfoBit];

            lpPhysInfo->mfStuckTimerDebounce -= mfSimTimeStep;
            if (!(lpPhysInfo->mfStuckTimerDebounce > 0.0f))
            {
                lpPhysInfo->muContactSideFlags =
                    static_cast<u8>(TrafficPhysicsInfo::E_CONTACT_SIDE_NONE);
            }
        }
    }

    const BrnTrafficIO::InputBuffer_PostPhysics::ContactSpyInterface* const lpContactSpyInterface =
        lpInput->GetContactSpyInterface();
    CGS_ASSERT_AT(lpContactSpyInterface != 0, "lpContactSpyInterface", KAC_ARTIST_ASSERT_SOURCE, 6552);

    if (lpContactSpyInterface->IsValid())
    {
        const BrnPhysics::ContactSpy::ContactSpyData::TrafficContactQueue* const lpTrafficContacts =
            lpContactSpyInterface->GetTrafficContacts();
        CGS_ASSERT_AT(lpTrafficContacts != 0, "lpTrafficContacts", KAC_ARTIST_ASSERT_SOURCE, 6557);

        // [DIAG] NOT IN THE X360 BINARY -- see KI_CONTACT_SIDE_DIAG_CAP.


        for (s32 liIndex = 0; liIndex < lpTrafficContacts->GetLength(); ++liIndex)
        {
            const BrnPhysics::ContactSpy::TrafficContact* const lpContact =
                &lpTrafficContacts->GetEvent(liIndex);

            ProcessContactPoint(lpContact, lpContact->mEntityIdA);
            ProcessContactPoint(lpContact, lpContact->mEntityIdB);

            if (mbDEBUGRenderContacts)
            {
                DEBUG_RenderContactPoint(lpContact);
            }
        }
    }
}

// -------------------------------------------------------------------------------------------------
// @0x82720C68  TrafficEntityModule::ProcessContactPoint
//   DWARF h:1470 `void ProcessContactPoint(const TrafficContact*, const EntityId&)`; locals
//   luVehicle, lpVehicle, lpPhysInfo, lpVehicleTypeRuntime, lVehicleTransform, lVehicleHalfSize,
//   lVehiclePosition, lVehicleDir, lVehicleRight, lPointInLocalSpace, lfDirDot, lfRightDot.
//
//   0x82720C8C  "lpContact" (.cpp 6591), a tripwire
//   0x82720CB4  `srwi r10, id, 24 ; cmplwi 2 ; bne out` -- only a TRAFFIC end is looked at
//   0x82720CC4  `cmplw id, lpContact->mEntityIdA` (a VALUE compare) -> mPointOnA (+0x40), else
//               mPointOnB (+0x50)
//   0x82720CD8  `extrwi r30, id, 14, 8` == the 14-bit entity index; GetVehicle + "lpVehicle"
//               (.cpp 6620)
//   0x82720D14  `lbz 5(vehicle)` & E_FLAG_PHYSICAL, then & E_FLAG_ALIVE -- else out
//   0x82720D38  GetTrafficPhysicsInfoForVehicl + "lpPhysInfo" (.cpp 6631)
//   0x82720D64  GetVehicleType (0x8270E528: its own IsAlive assert, already true here) ->
//               GetVehicleTypeRuntime + "lpVehicleTypeRuntime" (.cpp 6635)
//   0x82720DB0  GetVehicleTransform (sret): row 0 = right (var_80), row 2 = dir (var_60),
//               row 3 = position (var_50)
//   0x82720DCC  lVehicleHalfSize = mBBoxHalfSize (+0x10) + K_SIDE_STUCK_BOUNDING_BOX_ADD
//   0x82720DD0  lPointInLocalSpace = point - position ; vmsum3fp128 x2 -> lfRightDot, lfDirDot
//   0x82720E18  `vandc` (|lfRightDot|) ; `vcmpgefp. (half.x * KF_CONTACT_DISCARD_SIDE >= |right|)`
//               all-lanes ; beq out. A point outside the widened sides is discarded -- and so is
//               a NaN, which fails the compare.
//   0x82720E4C  `vcmpgefp. (dir >= half.z * KF_CONTACT_FRONT_BACK)` -> FRONT
//   0x82720E7C  else `vxor` the constant's sign bit, `vmulfp128` by half.z,
//               `vcmpgefp. (half.z * -KF_CONTACT_FRONT_BACK >= dir)` -> BACK, else out
//   0x82720EA8  mfStuckTimerDebounce (+0xFD4) = 1.0 ; muContactSideFlags (+0x1008) |= side
// vmx128.py confirms every VMX128 register operand above (vD/vA/vB as IDA prints them).
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::ProcessContactPoint(const BrnPhysics::ContactSpy::TrafficContact* lpContact,
                                              const CgsSceneManager::EntityId& lEntityId)
{
    CGS_ASSERT_AT(lpContact != 0, "lpContact", KAC_ARTIST_ASSERT_SOURCE, 6591);                                        // .cpp 6591

    if (EntityOwnerOf(lEntityId) != KU_TRAFFIC_ENTITY_OWNER)
    {
        return;
    }

    // DWARF :6497 lPointOnA is the one contact point ARTIST reads: 0x82720CCC..0x82720CDC pick offset 0x40
    // (mPointOnA, own id == mEntityIdA) or 0x50 (mPointOnB) and load it once (lvx128 v127,r31,r10). The
    // other two DWARF locals, lPointOnB (:6498) and lNormal (:6499), are declared but have no instruction in
    // ARTIST (nothing reads them), so they stay unassigned here.
    Vector3 lPointOnA;
    Vector3 lPointOnB;
    Vector3 lNormal;
    if (static_cast<u32>(lEntityId) == static_cast<u32>(lpContact->mEntityIdA))
    {
        lPointOnA = lpContact->mPointOnA;
    }
    else
    {
        lPointOnA = lpContact->mPointOnB;
    }

    const u32 luVehicle = EntityIndexOf(lEntityId);
    const Vehicle* const lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", KAC_ARTIST_ASSERT_SOURCE, 6620);                                        // .cpp 6620

    if (!lpVehicle->IsPhysical() || !lpVehicle->IsAlive())
    {
        return;
    }

    TrafficPhysicsInfo* const lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
    CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", KAC_ARTIST_ASSERT_SOURCE, 6631);                                      // .cpp 6631

    const VehicleTypeRuntime* const lpVehicleTypeRuntime =
        GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", KAC_ARTIST_ASSERT_SOURCE, 6635);                  // .cpp 6635

    const Matrix44Affine lVehicleTransform = GetVehicleTransform(luVehicle);
    const Vector3 lVehicleHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize() + K_SIDE_STUCK_BOUNDING_BOX_ADD;
    const Vector3 lVehiclePosition = lVehicleTransform.Pos();
    const Vector3 lVehicleDir      = lVehicleTransform.At();
    const Vector3 lVehicleRight    = lVehicleTransform.Right();

    const Vector3 lPointInLocalSpace = lPointOnA - lVehiclePosition;
    const VecFloat lfDirDot   = rw::math::vpu::Dot(lPointInLocalSpace, lVehicleDir);
    const VecFloat lfRightDot = rw::math::vpu::Dot(lPointInLocalSpace, lVehicleRight);

    if (!(rw::math::vpu::Abs(lfRightDot) <= lVehicleHalfSize.GetX() * KF_CONTACT_DISCARD_SIDE))
    {
        return;
    }

    if (lfDirDot >= lVehicleHalfSize.GetZ() * KF_CONTACT_FRONT_BACK)
    {
        lpPhysInfo->mfStuckTimerDebounce = KF_CONTACT_SIDE_DEBOUNCE_TIMER;
        lpPhysInfo->muContactSideFlags |= TrafficPhysicsInfo::E_CONTACT_SIDE_FRONT;
    }
    else if (lfDirDot <= lVehicleHalfSize.GetZ() * -KF_CONTACT_FRONT_BACK)
    {
        lpPhysInfo->mfStuckTimerDebounce = KF_CONTACT_SIDE_DEBOUNCE_TIMER;
        lpPhysInfo->muContactSideFlags |= TrafficPhysicsInfo::E_CONTACT_SIDE_BACK;
    }
}

// -------------------------------------------------------------------------------------------------
// @0x827082B8  TrafficEntityModule::DEBUG_RenderContactPoint
//   DWARF h:1920 `void DEBUG_RenderContactPoint(const TrafficContact*)`; locals lDebugInterface,
//   lDebugRender, lArrowColour. Reached only while mbDEBUGRenderContacts (+0x7286B) is set.
//
//   0x827082CC  "lpContact" (.cpp 6678)
//   0x827082F8  the automatic DebugInterface (ctor 0x821F1F20) and GetRender
//   0x82708304  `lbz r11, 4(lpContact)` -- the owner byte of mEntityIdB, == 0 (E_ENTITYTYPE_WORLD):
//               BaseContact::IsContactWithWorld() (DWARF BrnContactSpyEvents.h:71, inlined; that
//               header is not this lane's, so the test is spelled here)
//   0x8270835C  `vmaddfp v2, v0, v1, v13` (raw field order D,A,B,C == A*C + B):
//               to = mNormal (+0x30) * 5.0 + mPointOnA (+0x40) ; DrawArrow(mPointOnA, to, colour)
//   0x82708364  the automatic release (`lbz var_2C ; ThreadSafeRelease`) == ~DebugInterface
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::DEBUG_RenderContactPoint(const BrnPhysics::ContactSpy::TrafficContact* lpContact)
{
    CGS_ASSERT_AT(lpContact != 0, "lpContact", KAC_ARTIST_ASSERT_SOURCE, 6678);                                        // .cpp 6678

    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender&   lDebugRender = lDebugInterface.GetRender();

    const bool lbContactWithWorld =
        lpContact->mEntityIdB.GetOwner() == static_cast<u32>(BrnWorld::E_ENTITYTYPE_WORLD);
    CgsDev::RGBA lArrowColour;   // DWARF cpp:6581, default-constructed (the CU lists rw::RGBA::RGBA())
    if (lbContactWithWorld) { lArrowColour = rw::RGBA(0, 255, 0, 255); } else { lArrowColour = rw::RGBA(255, 255, 0, 255); }

    lDebugRender.DrawArrow(lpContact->mPointOnA,
                           lpContact->mNormal * 5.0f + lpContact->mPointOnA,
                           lArrowColour);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_PrecalcBehaviourParams  @0x82717C48 (.cpp 11415..11667)
//
// Runs the fuzzy rule base for one param and turns the winning score into the
// ParamNeedToSlowData that UpdateParams_UpdateBehaviour copies into the Param. The three
// Vector4s are ProcessParamRules' inputs lane for lane (DWARF locals at .cpp 11476/11489/
// 11507/11523 name every lane this switch reads):
//   lConeA = RCDistance, RCHeight, RCClosingSpeed, RCLanePos
//   lConeB = TLDistance, NPDistance, NPClosingSpeed, RCSpeedInOurLane
//   lConeC = TimeQueueing, Obstructedness, DriveAroundStickiness, W
// mTweakValues is at X360 +0x72710, so the three mega-tweek floats this function loads
// (+0x72710 / +0x72714 / +0x72718) are indices 0/1/2: stopline variation, race-car stop
// distance, gap-closing factor.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_PrecalcBehaviourParams(u32 luParam,
                                                              const Section* lpSection,
                                                              const Hull* lpHull,
                                                              const Vector4 lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos,
                                                              const Vector4 lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane,
                                                              const Vector4 lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W)
{
    const Param*         lpParam          = GetParam(luParam);
    ParamNeedToSlowData* lpNeedToSlowData = &maParamNeedToSlowData[luParam];

    // A param slowing for a crash keeps that behaviour while its target still resolves to a live position
    // (0x82717CD8..0x82717D50); the position itself is not read.
    if (lpParam->miBehaviour == Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH)
    {
        Vector3 lUnusedPos;
        if (GetSympCrashingTargetPos(lpParam->mSympCrashTarget, &lUnusedPos))
        {
            CGS_ASSERT_AT(AllowDivergentBehaviour(), "AllowDivergentBehaviour()", CGS_ARTIST_FILE, 11415);

            lpNeedToSlowData->miBehaviour   = Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH;
            lpNeedToSlowData->mfStopDist    = lpParam->mfStopDist;
            lpNeedToSlowData->mfTargetSpeed = lpParam->mfTargetSpeed;
            return;
        }

        lpNeedToSlowData->miBehaviour = Param::KI_BEHAVIOUR_NORMAL;
    }

    if (AllowDivergentBehaviour())
    {
        const Vehicle* lpVehicle = GetVehicle(luParam);
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical())
        {
            switch (lpVehicle->GetCurrentManoeuvre())
            {
            case Vehicle::E_MANOEUVRE_GIVE_UP:
            {
                // A given-up car close enough to its param just stops (0x82717DE0..0x82717EB8).
                const Vector3 lDiff = GetParamTransform(luParam)->GetLerpedPos() - GetVehicleTransform(luParam).Pos();

                if (rw::math::vpu::Magnitude(lDiff) <= KF_PRECALC_MIN_DIST_FOR_STOP)
                {
                    lpNeedToSlowData->miBehaviour   = Param::KI_BEHAVIOUR_NORMAL;
                    lpNeedToSlowData->mfStopDist    = 0.0f;
                    lpNeedToSlowData->mfTargetSpeed = 0.0f;
                    return;
                }
                break;
            }

            case Vehicle::E_MANOEUVRE_STUCK_REVERSE:
                lpNeedToSlowData->miBehaviour   = 2;
                lpNeedToSlowData->mfTargetSpeed =
                    KF_PRECALC_MIN_DRIVE_AROUND_SPEED
                    + lpParam->mfRandomVal * (KF_PRECALC_MAX_DRIVE_AROUND_SPEED - KF_PRECALC_MIN_DRIVE_AROUND_SPEED);
                lpNeedToSlowData->mfStopDist    = KF_PRECALC_DIST_TO_CHANGE_SPEED;
                return;

            default:
                break;
            }
        }
    }

    // The scoring's debug render draws at the param's position (0x82717EDC..0x82717F24).
    mFuzzyBehaviours.DEBUGSetCurrentParamPos(GetParamTransform(luParam)->GetDeterministicPos());

    VecFloat lafFuzzyOutputs[KU_PARAM_NUM_BEHAVIOUR_SCORES];
    mFuzzyBehaviours.ProcessParamRules(lafFuzzyOutputs,
                                       lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos,
                                       lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane,
                                       lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W);
    DEBUG_AddFuzzyLogicData(luParam, lafFuzzyOutputs);

    if (mbAtStartLineSoProtectRaceCarsFromTraffic)
    {
        lafFuzzyOutputs[0] = rw::math::vpu::GetVecFloat_Zero();   // 0x82717F4C
    }

    // The crash slider caps the scores; without it a busy physics world rules out driving around (0x82717F58..0x827180F8).
    if (ShouldBeHollywoodAction())
    {
        const VecFloat lfFuzzyValue = 1.0f - mfCrashSliderFinalValue;

        lafFuzzyOutputs[1] = rw::math::vpu::Min(lfFuzzyValue, lafFuzzyOutputs[1]);
        lafFuzzyOutputs[0] = rw::math::vpu::Min(lfFuzzyValue, lafFuzzyOutputs[0]);
        lafFuzzyOutputs[2] = rw::math::vpu::Min(lfFuzzyValue, lafFuzzyOutputs[2]);

        if (meGameMode != -1)
        {
            lafFuzzyOutputs[3] = rw::math::vpu::GetVecFloat_Zero();
        }
    }
    else if (!NeedToTakeActionAgainstJunctionFUP() &&
             maTrafficPhysicsInfoListBits.CountSetBits() >= KU_PARAM_BUSY_PHYSICAL_TRAFFIC_COUNT)
    {
        lafFuzzyOutputs[0] = rw::math::vpu::GetVecFloat_Zero();
    }

    // The highest score wins; each new best is raised by the bias as it is taken (0x827180FC..0x8271816C).
    s32 liNewAction;
    {
        VecFloat       lfMaxOutput   = rw::math::vpu::GetVecFloat_Zero();
        const VecFloat KF_FUZZY_BIAS = 0.05f;   // 0x820047C8
        rw::math::vpu::VectorIntrinsic       liBestAction = rw::math::vpl::VecGetZero();
        rw::math::vpu::VectorIntrinsic       liAction     = rw::math::vpl::VecGetZero();
        const rw::math::vpu::VectorIntrinsic KI_ONE       = rw::math::vpl::VecLoad5BitImm_Int<1>();

        for (s32 liOutput = 0; liOutput < static_cast<s32>(KU_PARAM_NUM_BEHAVIOUR_SCORES); ++liOutput)
        {
            const rw::math::vpu::MaskScalar lMaskCurrentIsMax = CompGreaterThan(lafFuzzyOutputs[liOutput], lfMaxOutput);
            lfMaxOutput  = Select(lMaskCurrentIsMax, lafFuzzyOutputs[liOutput] + KF_FUZZY_BIAS, lfMaxOutput);
            liBestAction = rw::math::vpl::VecSelect(liBestAction, liAction, lMaskCurrentIsMax.mV);
            liAction     = rw::math::vpl::VecAdd_Int(liAction, KI_ONE);
        }

        union
        {
            rw::math::vpu::VectorIntrinsic mVector;
            s32                            maiInts[4];
        } lPpuVpuUnion;
        lPpuVpuUnion.mVector = liBestAction;
        liNewAction          = lPpuVpuUnion.maiInts[0];
    }

    CGS_ASSERT_AT(liNewAction >= 0, "liNewAction >= 0", CGS_ARTIST_FILE, 11580);

    const f32 lfSectionSpeed = mfSpeedMultiplier * lpSection->mfSpeed;

    switch (liNewAction)
    {
    case 0:   // drive around the obstruction (0x827181E8)
        CGS_ASSERT_STREAM_AT(AllowDivergentBehaviour(), "Decided to DRIVE_AROUND_OBSTRUCTION online", CGS_ARTIST_FILE, 11589);

        lpNeedToSlowData->miBehaviour   = 2;
        lpNeedToSlowData->mfTargetSpeed =
            KF_PRECALC_MIN_DRIVE_AROUND_SPEED
            + lpParam->mfRandomVal * (KF_PRECALC_MAX_DRIVE_AROUND_SPEED - KF_PRECALC_MIN_DRIVE_AROUND_SPEED);
        lpNeedToSlowData->mfStopDist    = KF_PRECALC_DIST_TO_CHANGE_SPEED;
        break;

    case 1:   // stop for the player (0x8271825C)
    {
        CGS_ASSERT_STREAM_AT(AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic,
                             "Decided to STOP_FOR_PLAYER online", CGS_ARTIST_FILE, 11599);

        const f32 lfRCDistance        = lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos[0];
        const f32 lfStopForPlayerDist = rw::math::fpu::Max(0.0f, lfRCDistance - mTweakValues.GetRaceCarStopDist());

        lpNeedToSlowData->miBehaviour   = 1;
        lpNeedToSlowData->mfTargetSpeed = 0.0f;
        lpNeedToSlowData->mfStopDist    = lfStopForPlayerDist;
        break;
    }

    case 2:   // follow the player (0x827182FC)
    {
        CGS_ASSERT_STREAM_AT(AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic,
                             "Decided to FOLLOW_PLAYER online", CGS_ARTIST_FILE, 11613);

        const VecFloat lfRCDistance       = lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos[0];
        const VecFloat lfNPDistance       = lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane[1];
        const VecFloat lfRCSpeedInOurLane = lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane[3];

        const VecFloat lfFollowPlayerDist = rw::math::vpu::Max(rw::math::vpu::GetVecFloat_Zero(),
                                                               lfRCDistance - VecFloat(mTweakValues.GetRaceCarStopDist()));
        const VecFloat lfTargetSpeed1     = lfNPDistance * mTweakValues.GetGapClosingFactor();
        const VecFloat lfTargetSpeed2     = rw::math::vpu::Min(VecFloat(lpParam->mfSpeed), lfRCSpeedInOurLane);
        const VecFloat lfTargetSpeed      = rw::math::vpu::Max(lfTargetSpeed2, lfTargetSpeed1);

        lpNeedToSlowData->miBehaviour   = 3;
        lpNeedToSlowData->mfTargetSpeed = rw::math::fpu::Min(static_cast<f32>(lfTargetSpeed), lfSectionSpeed);
        lpNeedToSlowData->mfStopDist    = lfFollowPlayerDist;
        break;
    }

    case 4:   // queue behind the param in front (0x82718430)
    {
        const Param* lpNextParam    = GetParam(lpNeedToSlowData->muParamInFront);
        const f32    lfTargetSpeed1 = rw::math::fpu::Min(lpParam->mfSpeed, lpNextParam->mfSpeed);
        const f32    lfNPDistance   = lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane[1];
        const f32    lfTargetSpeed2 = lfNPDistance * mTweakValues.GetGapClosingFactor();
        const f32    lfTargetSpeed  = rw::math::fpu::Max(lfTargetSpeed1, lfTargetSpeed2);

        lpNeedToSlowData->miBehaviour   = 5;
        lpNeedToSlowData->mfTargetSpeed = rw::math::fpu::Min(lfTargetSpeed, lfSectionSpeed);
        lpNeedToSlowData->mfStopDist    = lfNPDistance;
        break;
    }

    case 3:   // stop at the stop line (0x827183F0)
    {
        const f32 lfTLDistance = lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane[0];

        lpNeedToSlowData->miBehaviour   = 4;
        lpNeedToSlowData->mfTargetSpeed = 0.0f;
        lpNeedToSlowData->mfStopDist    = lfTLDistance - mTweakValues.GetStoplineVariation() * lpParam->mfRandomVal;
        break;
    }

    case 5:   // carry on (0x827184D8)
        lpNeedToSlowData->miBehaviour   = Param::KI_BEHAVIOUR_NORMAL;
        lpNeedToSlowData->mfTargetSpeed = lfSectionSpeed;
        lpNeedToSlowData->mfStopDist    = rw::math::fpu::MAX_FLOAT;
        break;

    default:
        CGS_FAIL_STREAM_AT("Unknown param action " << liNewAction, CGS_ARTIST_FILE, 11667);
        break;
    }
}

// ----------------------------------------------------------------------------
// The behaviour pre-pass and its helpers. PrecalcBehaviourParams, FindNearestParamInFront,
// UpdateParam_CheckIfNeedToSlow and DoesParamNeedToStopForStopline are all landed below, so
// maParamNeedToSlowData carries a real behaviour and UpdateParams_UpdateBehaviour copies it.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// ARTIST 0x82716040. UpdateParams_PrecalcBehaviourParams calls this after scoring every param;
// the original body gates ring writes by the menu toggle and distance from the saved camera.
void TrafficEntityModule::DEBUG_AddFuzzyLogicData(u32 luVehicle, VecFloat* lpafFuzzyOutputs)
{
    const f32 KF_RADIUS = 30.0f;   // squared, 0x8200D5F8

    CGS_ASSERT_AT(lpafFuzzyOutputs != 0, "lpafFuzzyOutputs", KAC_ARTIST_ASSERT_SOURCE, 6711);
    CGS_ASSERT_AT(mpaDEBUGVehicleFuzzyLogic != 0, "mpaDEBUGVehicleFuzzyLogic", KAC_ARTIST_ASSERT_SOURCE, 6712);

    if (mFuzzyBehaviours.mbDEBUGRenderParamScores
        && rw::math::vpu::MagnitudeSquared(GetParamTransform(luVehicle)->GetDeterministicPos()
                                           - mFuzzyBehaviours.mDEBUGLastCameraPos) < KF_RADIUS * KF_RADIUS)
    {
        DEBUG_VehicleFuzzyLogic* lpDebugData = &mpaDEBUGVehicleFuzzyLogic[muDEBUGVehicleFuzzyLogicCount];
        for (u32 luCurrentIndex = 0; luCurrentIndex < 40; ++luCurrentIndex)
        {
            if (mpaDEBUGVehicleFuzzyLogic[luCurrentIndex].muVehicle == luVehicle)
            {
                lpDebugData = &mpaDEBUGVehicleFuzzyLogic[luCurrentIndex];
                break;
            }
        }

        ++muDEBUGVehicleFuzzyLogicCount;
        if (muDEBUGVehicleFuzzyLogicCount >= 40)
        {
            muDEBUGVehicleFuzzyLogicCount = 0;
        }

        CGS_ASSERT_AT(lpDebugData != 0, "lpDebugData", KAC_ARTIST_ASSERT_SOURCE, 6739);
        lpDebugData->muVehicle = luVehicle;

        Matrix44Affine lVehicleTransform = GetVehicleTransform(luVehicle);
        lpDebugData->mRenderPosition = lVehicleTransform.Pos() + Vector3(0.0f, 2.5f, 0.0f);   // 2.5f: 0x82005548

        for (u32 luScore = 0; luScore < 6; ++luScore)
        {
            lpDebugData->mafParamOutputScores[luScore] = lpafFuzzyOutputs[luScore].GetFloat();
        }
    }
}

// -------------------------------------------------------------------------------------------------
// @0x82742CE8  TrafficEntityModule::HandleResetRaceCarEvents
//   DWARF h:1446 `void HandleResetRaceCarEvents(const InputBuffer_PostPhysics*)`.
//
//   0x82742CFC  "lpInput" (.cpp 6767) -- a tripwire, no early-out
//   0x82742D28  GetVehicleManagerOutputInterface (0x82711700) ; `addi r27, r3, 0x5B0` ==
//               GetRaceCarResetEventQueue() (EventQueue<RaceCarResetEvent,8>)
//   0x82742D3C  `lbzx r25, this, 0x717DC` -- mbIsOnlineGameMode, read once before the walk
//   0x82742D40  for i < GetLength() (re-read every pass): GetEvent (0x82709958), then
//   0x82742D70  `lwz meLocalPlayerIndex (+0x713F0) ; cmpw` against meActiveRaceCarIndex (+0)
//   0x82742D80  `lbz +4` mbResettingAfterWreck != 0
//   0x82742D94  KillAllTrafficInCylinder(v1 = mResetPosition (+0x10),
//               f1 = online ? 12.0 : 75.0, f2 = 10.0, r6 = 1 -- parked cars included)
// -------------------------------------------------------------------------------------------------
void TrafficEntityModule::HandleResetRaceCarEvents(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput", KAC_ARTIST_ASSERT_SOURCE, 6767);

    const BrnPhysics::Vehicle::VehicleManagerOutputInterface* lpVehicleManagerInterface = lpInput->GetVehicleManagerOutputInterface();
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarResetEventQueue* lpResetEventQueue =
        lpVehicleManagerInterface->GetRaceCarResetEventQueue();
    bool lbOnline = IsPlayingOnlineGameMode();

    for (s32 liEvent = 0; liEvent < lpResetEventQueue->GetLength(); ++liEvent)
    {
        const BrnPhysics::Vehicle::RaceCarResetEvent* lpEvent = &lpResetEventQueue->GetEvent(liEvent);

        if (lpEvent->meActiveRaceCarIndex == meLocalPlayerIndex && lpEvent->mbResettingAfterWreck)
        {
            if (lbOnline)
            {
                KillAllTrafficInCylinder(lpEvent->mResetPosition, KF_RESET_ON_TRACK_KILL_RADIUS_ONLINE,
                                         KF_RESET_ON_TRACK_KILL_HALFHEIGHT, true);
            }
            else
            {
                KillAllTrafficInCylinder(lpEvent->mResetPosition, KF_RESET_ON_TRACK_KILL_RADIUS,
                                         KF_RESET_ON_TRACK_KILL_HALFHEIGHT, true);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HandlePrepareForModeAction  @ 0x827480D8
//
// Caller: HandleExternalRequests @0x8274B660, the game-action dispatch.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandlePrepareForModeAction(
    const BrnTrafficIO::InputBuffer_PostPhysics*   lpInput,
    const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPFMAction)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 6808);
    CGS_ASSERT_AT(lpPFMAction != 0, "lpPFMAction", CGS_ARTIST_FILE, 6809);

    const BrnGameState::GameModeParams* lpGameModeParams = lpPFMAction->GetGameModeParams();
    CGS_ASSERT_AT(lpGameModeParams != 0, "lpGameModeParams != NULL", CGS_ARTIST_FILE, 6812);

    meGameMode             = static_cast<s32>(lpGameModeParams->GetGameModeType());
    mbIsOnlineGameMode     = lpGameModeParams->mbIsOnline;
    mfGameModeDensityScale = lpGameModeParams->mfTrafficDensityScale;

    // GameModeParams carries the large-vehicle share as a 0..1 probability; the module keeps a 0..100 integer.
    miBigVehicleAmount = static_cast<s32>(lpGameModeParams->mfLargeVehicleProbability * 100.0f);   // 0x820BA5C8
    miBigVehicleAmount = BrnMath::IntMax(miBigVehicleAmount, 0);
    miBigVehicleAmount = BrnMath::IntMin(miBigVehicleAmount, 100);

    mbGameModeAllowsSwerving = !lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_DISABLE_TRAFFIC_SWERVING);
    mbHardcoreSwerveForMode  = lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_HARDCORE_TRAFFIC_SWERVING);
    mbGameModeClearsTraffic  = lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_CLEAR_NEARBY_TRAFFIC);
    mfSpeedMultiplier        = lpGameModeParams->mfTrafficSpeedScale;
    mbPlayingShowtimeMode    = BrnGameState::GameStateModuleIO::IsShowtimeGameMode(lpGameModeParams->GetGameModeType());

    // Showtime owns the crashes, so the trigger regions' kill zones are off for it.
    mbGameModeAllowsKillzones = !mbPlayingShowtimeMode;

    // The player is one more than the params' count of opponents.
    if (mbIsOnlineGameMode)
    {
        muNumberOfParticipantsInCurrentEvent = lpGameModeParams->miNumNetworkPlayers + 1;
    }
    else
    {
        muNumberOfParticipantsInCurrentEvent = lpGameModeParams->miNumRivals + 1;
    }
    CGS_ASSERT_AT(muNumberOfParticipantsInCurrentEvent > 0,
                  "muNumberOfParticipantsInCurrentEvent > 0", CGS_ARTIST_FILE, 6842);
    CGS_ASSERT_AT(!mbWaitingForStreaming,
                  "Shouldn't be waiting for traffic streaming at mode start.", CGS_ARTIST_FILE, 6844);

    const bool lbResettingTraffic = !lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_DISABLE_TRAFFIC_RESET);
    if (lbResettingTraffic)
    {
        if (meState == E_STATE_RUNNING)
        {
            mbActivateOnlineHullsAfterReset = true;

            if (lpGameModeParams->GetStartLocationCount() > 0)
            {
                // The mode published a start grid: activate the hull each slot sits in.
                for (u32 luStartPosition = 0; luStartPosition < muNumberOfParticipantsInCurrentEvent; ++luStartPosition)
                {
                    mau16HullsToActivateAfterReset[luStartPosition] = static_cast<u16>(
                        mpData->mpPvs->GetHullIndexForPoint(lpGameModeParams->GetStartPosition(luStartPosition)));
                }
            }
            else if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                mau16HullsToActivateAfterReset[meLocalPlayerIndex] =
                    static_cast<u16>(mpData->mpPvs->GetHullIndexForPoint(mLocalPlayerPosition));
            }

            // Hold spawning back until the players are placed, then start the wipe.
            mbDontCreateVehiclesNearAnyPlayers       = true;
            mbDontCreateStaticVehiclesNearAnyPlayers = true;
            EnterTearingDownState();
        }
        else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "TRAF WARNING: We want to reset the traffic as we're starting an online event, "
                   "but we're already resetting!! Our current state is "
                << static_cast<s32>(meState) << "\n";
        }

        if (mbIsOnlineGameMode)
        {
            // An online event resumes paused after its reset, so every peer starts from the same instant.
            meRunningStateToUseAfterStartup = E_RUNNINGSTATE_PAUSED;
        }
    }
    else
    {
        // The mode keeps the live traffic: only showtime may let it diverge online.
        mbAllowDivergentBehaviour = !mbIsOnlineGameMode || mbPlayingShowtimeMode;
    }

    mbAtStartLineSoProtectRaceCarsFromTraffic = mbGameModeClearsTraffic;
    mbNeedToSetUpLightsForEventStart          = mbGameModeClearsTraffic;
    mTrafficLightTriggerId                    = lpGameModeParams->mTrafficLightTriggerId;
    CGS_ASSERT_STREAM_AT(mTrafficLightTriggerId.IsValid() || !mbGameModeClearsTraffic,
                         "The Traffic Light Trigger Id is still invalid", CGS_ARTIST_FILE, 6899);

    if (mbGameModeClearsTraffic)
    {
        for (s32 liCurrentRaceCarInGameMode = 0;
             liCurrentRaceCarInGameMode < muNumberOfParticipantsInCurrentEvent;
             ++liCurrentRaceCarInGameMode)
        {
            maEventGridStartPositions[liCurrentRaceCarInGameMode] =
                lpGameModeParams->GetStartPosition(liCurrentRaceCarInGameMode);
        }

        mbEnsureTrafficLightDelay     = true;
        mfTrafficLightChangeBackDelay = 0.0f;

        KillTrafficOnStartGridWholeSale(lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition());
    }

    if (mbPlayingShowtimeMode)
    {
        // Showtime opens with a spiked crash slider and schedules the next spike.
        mfCrashSliderCrashScore       = KF_CRASHSLIDER_CRASH_SCORE_FOR_PLAYER;
        mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_SHOWTIME_SPIKE;
        mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_SHOWTIME_SPIKE;
        mfCrashSliderFinalValue       = 1.0f;
        mfShowtimeTimer               = 0.0f;
        mfShowtimeTimeNextCrashSpike  = mEffectRand.RandomFloat(KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MIN,
                                                                KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MAX);
        mfShowtimeTimeLastCrashSpike  = 0.0f;
        mfShowtimeMisBounceTimer      = 0.0f;
    }
    else
    {
        mfCrashSliderCrashScore       = 0.0f;
        mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_EVENTS;
        mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_EVENTS;
        mfCrashSliderFinalValue       = 0.0f;
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HandleStopModeAction  @ 0x82716280  (export hole; image-read)
//
//   0x82716298  cmplwi r4, 0 ; bne  -> FireAssert("lpInput", BrnTrafficEntityModule.cpp, 6955)
//   0x827162C0  cmplwi r5, 0 ; bne  -> FireAssert("lpStopModeAction", ..., 6956)
//   0x827162EC  lbzx r11, this, 0x717E7   ; mbAllowDivergentBehaviour
//   0x827162F4  bne -> skip ; else stbx 1, this, 0x7180F   ; mbNeedToKillAllZombies = true
//   0x8271630C  bl ResetEventData
// Only the two asserts read the arguments; the record's contents are not consumed here.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HandleStopModeAction(
    const BrnTrafficIO::InputBuffer_PostPhysics*           lpInput,
    const BrnGameState::GameStateModuleIO::StopModeAction* lpStopModeAction)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput", KAC_ARTIST_ASSERT_SOURCE, 6955);
    CGS_ASSERT_AT(lpStopModeAction != 0, "lpStopModeAction", KAC_ARTIST_ASSERT_SOURCE, 6956);

    if (!mbAllowDivergentBehaviour)
    {
        mbNeedToKillAllZombies = true;
    }

    ResetEventData();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::RecordTrafficVehicleIsPhysical  @ 0x82720EC0 (188)  DWARF :1170
//
// The world-side half: claim a maTrafficPhysicsInfoList slot, Construct the record, and flip
// the vehicle's physical flags.
// Prologue 0x82720ED4..0x82720EEC: r3 this, r4 luVehicle, r5 lVictimId, r6 lCauserId,
// r7 leCrashType, f1/f2 the two direction seeds (both 0.0f from MakeVehiclePhysical).
//
// ⚠️ THE TWO FLOAT SEATS ARE NOT THE STUCK TIMERS. The stores land at record +4060 / +4064
// (`stfsx f31, r31, 0x591EC` / `stfsx f30, r31, 0x591F0`, array base +360976), and the
// console layout puts mfStuckTimeFront/Back at +4044/+4048 -- pinned independently by
// UpdateVehicleStuckTimers @0x82708D90/@0x82708DA8 (`addi r8, r31, 0xFCC` / `0xFD0`, with
// muContactSideFlags read at `0x1008`). Walking the DWARF tail down from
// miVehicleIndex @+0x100A gives +4060 = mfSteeringDirection (:190) and
// +4064 = mfDrivingDirection (:191), which is what a freshly promoted car zeroes.
// ----------------------------------------------------------------------------
void TrafficEntityModule::RecordTrafficVehicleIsPhysical(
        u32 luVehicle,
        CgsSceneManager::EntityId lEntityId,
        CgsSceneManager::EntityId lTargetEntityId,
        BrnPhysics::Vehicle::eCrashTrafficType leCrashType,
        f32 lfSteeringDirection,
        f32 lfDrivingDirection)
{
    Vehicle* lpVehicle = GetVehicle(luVehicle);   // 0x82720EF8 bound assert .h:2459

    CGS_ASSERT_AT(static_cast<u32>(lEntityId) != static_cast<u32>(lTargetEntityId),
               "lVictimId != lCauserId", CGS_ARTIST_FILE, 6988);                                // .cpp:6988

    // 0x82720F50..0x82720F6C: four explicit equality tests, not a range check.
    CGS_ASSERT_AT(leCrashType == BrnPhysics::Vehicle::eCrashTrafficType_Checked ||
               leCrashType == BrnPhysics::Vehicle::eCrashTrafficType_Standard ||
               leCrashType == BrnPhysics::Vehicle::eCrashTrafficType_Spontaneous ||
               leCrashType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed,
               "leCrashingTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Checked || "
               "leCrashingTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Standard || "
               "leCrashingTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Spontaneous || "
               "leCrashingTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed", KAC_ARTIST_ASSERT_SOURCE, 6992);
                                                                         // .cpp:6992

    // 0x82720F8C..0x82720FDC. mbNeedsToBeSentToCrashModule is
    // `cntlzw(leCrashType - 3) bit 5, inverted` == (leCrashType != Slammed).
    if (!lpVehicle->IsPhysical() || lpVehicle->IsRecoveringFromSlam())
    {
        TrafficCrashInfo lCrashInfo;
        lCrashInfo.mVictimId            = lEntityId;
        lCrashInfo.mCauserId            = lTargetEntityId;
        lCrashInfo.muCrashTrafficType   = static_cast<u32>(leCrashType);
        lCrashInfo.mbNeedsToBeSentToCrashModule =
            (leCrashType != BrnPhysics::Vehicle::eCrashTrafficType_Slammed);
        // TRIPWIRE, not a gate: both console drains of this 160-slot array
        // (GenerateCrashedVehicleEvents @0x82720030, GenerateVehicleCrashedEvents @0x82727768)
        // are still gated, so only Reset clears it. Bounded below 160 -- the
        // free-slot guard caps live promotions at 25 and demotion/recycling has not landed.
        maNewCrashedVehicles.Append(lCrashInfo);
    }

    // 0x82720FE0: the SAME flag re-read. An already-physical vehicle claims no second slot.
    if (!lpVehicle->IsPhysical())
    {
        // 0x82720FF0..0x82721050 -- BitArray<25>::GetFirstZeroBit inlined, then `extsb` into the s8 local.
        s8 liPartsIndex = maTrafficPhysicsInfoListBits.GetFirstZeroBit();
        CGS_ASSERT_AT(liPartsIndex >= 0, "liPartsIndex >= 0", CGS_ARTIST_FILE, 7025);                    // .cpp:7025

        maTrafficPhysicsInfoListBits.SetBit(liPartsIndex);   // 0x8272115C

        maTrafficPhysicsInfoList[liPartsIndex].Construct(luVehicle);           // 0x82721160

        // 0x82721184 / 0x8272118C -- record +4060 / +4064 (DWARF :190 / :191); see the banner.
        maTrafficPhysicsInfoList[liPartsIndex].mfSteeringDirection = lfSteeringDirection;
        maTrafficPhysicsInfoList[liPartsIndex].mfDrivingDirection  = lfDrivingDirection;

        // 0x82721190 -- r6 is this + 164560 == &mVehicleSoaData.
        lpVehicle->SetPhysical(liPartsIndex, luVehicle, mVehicleSoaData);
    }

    lpVehicle->OnPhysical(leCrashType);   // 0x8272119C -- runs on BOTH paths
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FireKillZone  @ 0x827343B8  (DWARF h:1473; crash parity FX-TRAFFICLIGHTS, 2026-09-25)
//
// Caller: HandleExternalRequests' KILLZONE arm (110), once per id the player's trigger region names (and the
// debug component's "fire kill zone" entry, 0x8275BB40). A kill zone is a list of lane spans -- a hull, a
// section and a rung range -- and firing it removes every alive, NON-physical car on those spans in the active
// hulls: the road beyond a trigger (a jump's landing, a billboard) is emptied of the cars that would sit on it.
//   0x827343CC..0x82734408  the .cpp 7062 (0x1B96) tripwire "AllowDivergentBehaviour()" (offline only)
//   0x8273440C..0x82734448  lpKillZone = mpData->FindKillZone(id) (0x827570A0) ; the .cpp 7065 (0x1B99)
//                           tripwire "lpKillZone" -- non-gating, as on the console
//   0x8273444C..0x8273445C  lpRegion = mpData->GetKillZoneRegions(lpKillZone->muOffset) (0x82705D08)
//   every region (lbz +2 muCount, stride 6):
//     0x8273449C..0x827344D8  mActiveHulls.Contains(muHull) (the CgsSet.h:332 tripwire + Find 0x8270C598)
//     0x827344DC..0x827344FC  luParam = GetHullRuntime(muHull) (0x8271D9D0)->GetFirstParamInSection(muSection)
//                             (0x82706768) ; 0xFFFF -> the next region
//     0x82734500..0x8273452C  lfStart / lfEnd = (f32) muStartRung / muEndRung (fcfid ; frsp: exact)
//     0x82734530              GetHull(muHull), result unused (a debug local on the console); kept for its tripwires
//     0x82734534..0x8273456C  skip the section's params before the start rung: while
//                             maParamListNodes[p].mfParamAlong < lfStart (bge / blt: a NaN stops the skip)
//     0x82734570..0x827345F0  then while !(mfParamAlong > lfEnd) (bgt / ble: a NaN counts as inside):
//                               GetVehicle(p) (its .h 2459 bound tripwire, inlined) ; lbz +5 (mxFlags):
//                               ALIVE (bit 0) && !PHYSICAL (0x08) -> RemoveVehicle(p) (0x8272E370)
//                               p = maParamListNodes[p].muNextParam, read after the removal ; 0xFFFF -> next region
//   0x82734608..0x82734668  mDEBUGRecentlyFiredKillZones (Array<FiredKillZoneInfo,8>, +0x727E0): full (8) ->
//                           Erase(0) (0x8270B670) ; Append({ id, 300 }) (0x8270B548)
// ----------------------------------------------------------------------------
void TrafficEntityModule::FireKillZone(u64 luId)
{
    CGS_ASSERT_AT(mbAllowDivergentBehaviour, "AllowDivergentBehaviour()", KAC_ARTIST_ASSERT_SOURCE, 7062);   // baked .cpp 7062

    const KillZone* lpKillZone;
    u32 luRegion;
    const KillZoneRegion* lpRegion;
    const Hull* lpHull;
    u32 luParam;
    const ParamListNode* lpParamNode;
    f32 lfStartParam;
    f32 lfEndParam;

    lpKillZone = mpData->FindKillZone(luId);
    CGS_ASSERT_AT(lpKillZone, "lpKillZone", KAC_ARTIST_ASSERT_SOURCE, 7065);                          // baked .cpp 7065

    lpRegion = mpData->GetKillZoneRegions(lpKillZone->muOffset);
    for (luRegion = 0; luRegion < lpKillZone->muCount; ++luRegion, ++lpRegion)
    {
        if (IsHullActive(lpRegion->muHull))
        {
            luParam = FindFirstParamOnSection(lpRegion->muHull, lpRegion->muSection);
            if (luParam == KU_INVALID_PARAM)
            {
                continue;
            }

            lfStartParam = static_cast<f32>(lpRegion->muStartRung);
            lfEndParam   = static_cast<f32>(lpRegion->muEndRung);

            lpHull = GetHull(lpRegion->muHull);   // DWARF :6954; ARTIST 0x82734530 drops the result
            (void)lpHull;
            lpParamNode = &maParamListNodes[luParam];

            while (lpParamNode->mfParamAlong < lfStartParam)
            {
                luParam = lpParamNode->muNextParam;
                if (luParam == KU_INVALID_PARAM)
                {
                    break;
                }
                lpParamNode = &maParamListNodes[luParam];
            }

            // ARTIST 0x82734554 skips the rest of the region on the invalid index.
            if (luParam == KU_INVALID_PARAM)
            {
                continue;
            }

            while (lpParamNode->mfParamAlong <= lfEndParam)
            {
                const Vehicle* lpVehicle = GetVehicle(luParam);
                if (lpVehicle->IsAlive() && !lpVehicle->IsPhysical())
                {
                    RemoveVehicle(luParam);
                }

                luParam = lpParamNode->muNextParam;
                if (luParam == KU_INVALID_PARAM)
                {
                    break;
                }
                lpParamNode = &maParamListNodes[luParam];
            }
        }
    }

    if (mDEBUGRecentlyFiredKillZones.IsFull())
    {
        mDEBUGRecentlyFiredKillZones.Erase(0);
    }
    FiredKillZoneInfo lInfo;
    lInfo.mKillZoneId = luId;
    lInfo.miFramesLeftToRemember = 300; // ARTIST immediate at 0x82734654.
    mDEBUGRecentlyFiredKillZones.Append(lInfo);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateDecisionFrame  @ 0x8274E508   PARTIAL   (.cpp 7046)
//
// The steady-state spawn loop: everything the POPULATING arm does once, repeated every
// decision frame (5 or 6 render frames, 10 Hz) while the module is RUNNING.
//
// ARGUMENT ORDER. RecalculateActiveHulls fills lNewActiveHulls (r6, 4th arg) and
// lOldActiveHulls (r7, 5th). KillOutOfAreaTraffic takes the OLD set (0x8274E590 `addi r4, r1,
// var_170`) and SpawnNewTraffic the NEW one (0x8274E5C0 `addi r4, r1, var_D0`). Crossing them
// kills the hulls that just arrived and fills the ones that just left.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateDecisionFrame(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 7150);   // baked .cpp 7150

    // 0x8274E564: `lhz / addi 1 / sth` on the u16 at +0x71B30, read back by the start-protect
    // arm below.
    ++muUpdateCount;

    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateDecision_Part0);

    ActiveHullSet lNewActiveHulls;
    ActiveHullSet lOldActiveHulls;

    RecalculateActiveHulls(lpInput, lpOutput, &lNewActiveHulls, &lOldActiveHulls);
    KillOutOfAreaTraffic(&lOldActiveHulls);

    // Called unconditionally, so the player-position getter's own asserts run every decision frame;
    // the start-line / RUNNING / decision-frame tests are inside the callee (_wW_01.cpp).
    KillTrafficOnStartGridWholeSale(lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition());

    SpawnNewTraffic(&lNewActiveHulls);

    if (mbPlayingShowtimeMode)
    {
        // The showtime top-up (DWARF :1566, @0x82743038) -- LANDED, body in _wT1_07.cpp.
        // It is a SECOND spawn source layered on SpawnNewTraffic above, refilling every
        // active section at a fixed 20 vpm scaled by mfShowtimeTrafficDensityScale instead
        // of the section's authored rate. Still inert on a normal boot: mbPlayingShowtimeMode
        // is seeded false by ResetEventData and the console's only writers of it are
        // HandlePrepareForModeAction @0x827480D8 (unreconstructed) and UpdateCrashSlider
        // @0x82715A18's mbDEBUGFakeShowtime arm (_wT5_01.cpp, LIVE).
        SpawnShowtimeTraffic();
    }

    // 0x8274E5E8..0x8274E5EC `mr r3, r31 ; bl 0x82723EA0` -- LIVE (crash parity FX-TRAFFICLIGHTS, 2026-09-25):
    // the traffic lights, on every decision frame, after the spawn legs and before UpdateParams. Body at
    // UpdateJunctions. (The gate that stood here called it the junction "give-way/priority logic"; it is the
    // light cycle -- phase timers, stop lines, lights.)
    UpdateJunctions();
    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateDecision_Part0);

    // The whole lane-param simulation for DRIVING traffic (DWARF :1626, @0x82744A80). It
    // forwards lpInput to UpdateParams_BuildListOfCrashingThings, which asserts on it.
    UpdateParams(lpInput);

    // The parked param lifecycle: purgatory tick plus the kill/remove sweep.
    StaticVehicles_UpdateStaticParams();

    // The DRIVING vehicles' update (DWARF :1713, @0x82744F58). Its first statement is
    // UpdateVehicles_CreateNewVehicles, which turns an alive lane PARAM into an alive standard
    // VEHICLE via Vehicle::InitialiseAsStandard. Its PARKED counterpart
    // StaticVehicles_UpdateVehicles is called below.
    UpdateVehicles(lpInput, lpOutput);

    // This is what makes parked cars exist in steady state: its first statement is
    // StaticVehicles_CreateNewVehicles(lpInput), which turns an alive static PARAM into an
    // alive static VEHICLE via Vehicle::InitialiseAsStatic.
    StaticVehicles_UpdateVehicles(lpInput);
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateDecision_Part1);
    UpdateTrailers(lpInput, lpOutput);

    // 0x8274E648..0x8274E674, in the console's order: clear the time-slice cursor, then raise
    // the jam-nuker request that UpdateNonDecisionFrame consumes on a later frame.
    muLastParamCalculated       = 0;      // stwx 0 -> +0x71830
    mbNeedToRunTrafficJamNuker  = true;   // stbx 1 -> +0x71404

    if (mbAtStartLineSoProtectRaceCarsFromTraffic && mbIsOnlineGameMode)
    {
        // 0x8274E67C..0x8274E6BC. Online-only start-line protection: it is dropped after
        // KU_START_PROTECT_UPDATE_FRAME_ONLINE decision frames, and the console asserts the
        // count lands on that frame exactly, since `>` would mean a frame was missed.
        if (muUpdateCount >= KU_START_PROTECT_UPDATE_FRAME_ONLINE)
        {
            CGS_ASSERT_AT(muUpdateCount == KU_START_PROTECT_UPDATE_FRAME_ONLINE,
                       "KU_START_PROTECT_UPDATE_FRAME_ONLINE == muUpdateCount", CGS_ARTIST_FILE, 7209);   // .cpp 7209
            mbAtStartLineSoProtectRaceCarsFromTraffic = false;
        }
    }

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateDecision_Part1);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateNonDecisionFrame  @ 0x8274C1A8   PARTIAL   (.cpp 7124)
//
// The other four frames in five: no hull recalculation and no spawning, just per-frame
// movement of what exists plus a slice of the param logic.
//
// The parked leg runs on every frame, not only decision frames. StaticVehicles_UpdateVehicles
// appears in both functions, so StaticVehicles_CreateNewVehicles is attempted every frame and
// a param generated on a decision frame becomes a live vehicle on the next frame rather than
// 100 ms later.
//
// The time-slice cursor is not advanced here. The console reads muLastParamCalculated and
// passes [cursor, cursor+100) to UpdateParams_DoTimeSlicedLogic, which is what advances it.
// With that callee gated the cursor stays 0; advancing it locally would fake progress through
// a pass that never ran.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateNonDecisionFrame(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    CGS_ASSERT_AT(!IsDecisionFrame(), "!IsDecisionFrame()", CGS_ARTIST_FILE, 7228);   // baked .cpp 7228
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 7229);                    // baked .cpp 7229

    // Interpolates DRIVING params between decision frames (DWARF :1710, @0x82739CD8).
    UpdateLerpedParamTransforms();

    UpdateVehicles(lpInput, lpOutput);

    StaticVehicles_UpdateVehicles(lpInput);
    UpdateTrailers(lpInput, lpOutput);

    {


    }

    // ARTIST 0x8274C250 reads this before the profiler and 0x8274C27C forwards it to the update.
    const BrnTrafficIO::InputBuffer_PostPhysics::ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface =
        lpInput->GetActiveRaceCarOutputInterface();
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateParamNonDecision);

    // 0x8274C2A4: [cursor, cursor + KU_MAX_PARAMS_UPDATE_ON_NON_DECISION_FRAME); the callee
    // advances the cursor. Body in _wT2_05.cpp.
    if (muLastParamCalculated < KU_MAX_PARAMS)
    {
        UpdateParams_DoTimeSlicedLogic(
            muLastParamCalculated,
            muLastParamCalculated + KU_MAX_PARAMS_UPDATE_ON_NON_DECISION_FRAME,
            lpActiveRaceCarOutputInterface);
    }

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateParamNonDecision);

    // ⭐ GATE REMOVED 2026-08-29 (jam-valve wave). NukeTrafficJams (DWARF :1551, @0x827353E8)
    // is BODIED in _wT6_01.cpp, so the leg and its flag clear both run for real now. The
    // consumer half was already live: UpdateParams (_wT2_02.cpp:223) tests
    // E_FLAG_SHOULD_BE_REMOVED and calls the bodied KillParam, so the valve is closed
    // end to end.
    //
    // ⚠️ THE OLD GATE'S BANNER SAID "ONLINE IT SKIPS THAT DISTANCE TEST ENTIRELY". That is
    // not what the asm gates on. The camera test is behind mbAllowDivergentBehaviour
    // (+0x717E7, `lbzx r11, r16, 0x717E7` @0x82735F60), and that flag is
    // `!mbIsOnlineGameMode || mbPlayingShowtimeMode` (_wT1_01.cpp:207) -- so ONLINE SHOWTIME
    // still runs it. The banner also missed the two facts that decide how the valve FEELS:
    // a run must be longer than FOUR params to count as a jam (`cmplwi r11, 4 ; ble`
    // @0x82735F0C), and the drain then marks only EVERY THIRD one (`addi r25, r25, 3`
    // @0x827361FC). See _wT6_01.cpp for the full derivation.
    if (mbNeedToRunTrafficJamNuker && !mbNeedToKillAllZombies)
    {
        NukeTrafficJams();
        mbNeedToRunTrafficJamNuker = false;
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::RecalculateActiveHulls  @ 0x8274C870   PARTIAL   (.cpp 7275..7367)
//
// Real here: the five entry asserts, the previous-set snapshot, the rebuild of mActiveHulls
// from maaRaceCarHulls, the two SetDifferences that produce the caller's new/old sets, the
// miDEBUGOverBudgetness reset, the same rebuild for mActiveHullsForLocalPlayer, and the calls
// to PredictHullChanges @0x827348E8 (online, RUNNING) and UpdateRaceCarHulls @0x82721460 (both
// arms; outlined above, crash parity FX-NETCRASH 2026-09-25).
//
// The original Running Worst Case branch installs the baked 15-hull set; the
// ordinary branch rebuilds it from the eight per-race-car hull arrays. Both use
// the same following sort and SetDifference/resource lifecycle.
// The local-player hull differences also feed the trigger add/remove arrays.
//
// The per-old-hull HullRuntime::Release + free, the per-new-hull allocate + HullRuntime::Prepare,
// the stop-line release walk after them (0x8274D4B0..0x8274D88C, crash parity FX-TRAFFICLIGHTS
// 2026-09-25) and the tail call to RebuildGeneratorList @0x8274D8F4 are LIVE. (A retired gate here also
// named "light-manager events either side of the HullRuntime loops": there are none. The release loop
// 0x8274CDC0..0x8274D044 and the allocate loop 0x8274D0AC..0x8274D4AC touch only mUsedHullRuntimeData
// (+0x53780), mauHullRuntimeDataIndices and HullRuntime::Release / Prepare.)
// ----------------------------------------------------------------------------
void TrafficEntityModule::RecalculateActiveHulls(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput,
    ActiveHullSet* lpOutNewHulls,
    ActiveHullSet* lpOutOldHulls)
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 7275);
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 7276);
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 7277);
    CGS_ASSERT_AT(lpOutNewHulls != 0, "lpOutNewHulls != NULL", CGS_ARTIST_FILE, 7278);
    CGS_ASSERT_AT(lpOutOldHulls != 0, "lpOutOldHulls != NULL", CGS_ARTIST_FILE, 7279);

    // Online, publish the hulls the race cars are about to need so every peer agrees on them.
    if (!mbAllowDivergentBehaviour && meState == E_STATE_RUNNING)
    {
        PredictHullChanges(lpInput, lpOutput);
    }

    UpdateRaceCarHulls(lpInput);

    // The new active set is the union of every race car's hulls.
    ActiveHullSet lPrevActiveHulls = mActiveHulls;
    mActiveHulls.Clear();
    if (!mbDEBUGWorstCase)
    {
        for (s32 liRaceCar = 0; liRaceCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liRaceCar)
        {
            for (u32 luHullIndex = 0; luHullIndex < maaRaceCarHulls[liRaceCar].GetLength(); ++luHullIndex)
            {
                const u32 luRaceCarHull = maaRaceCarHulls[liRaceCar].GetItem(luHullIndex);
                CGS_ASSERT_AT(luRaceCarHull < KU_MAX_HULLS, "luRaceCarHull < KU_MAX_HULLS", CGS_ARTIST_FILE, 7303);
                mActiveHulls.Insert(static_cast<u16>(luRaceCarHull));
            }
        }
    }
    else
    {
        const s32 liNumWorstCaseHulls = sizeof(KAU16_WORST_CASE_HULLS) / sizeof(KAU16_WORST_CASE_HULLS[0]);
        for (s32 liWorstCaseHullIndex = 0; liWorstCaseHullIndex < liNumWorstCaseHulls; ++liWorstCaseHullIndex)
        {
            mActiveHulls.Insert(KAU16_WORST_CASE_HULLS[liWorstCaseHullIndex]);
        }
    }

    if (mActiveHulls.GetLength() > 0)
    {
        u16* lpBegin = &mActiveHulls[0];
        u16* lpEnd   = lpBegin + mActiveHulls.GetLength();
        std::sort(lpBegin, lpEnd);
    }

    lpOutNewHulls->SetDifference(mActiveHulls, lPrevActiveHulls);
    lpOutOldHulls->SetDifference(lPrevActiveHulls, mActiveHulls);

    if (lpOutNewHulls->GetLength() > 0 || lpOutOldHulls->GetLength() > 0)
    {
        miDEBUGOverBudgetness = 0;
    }

    // The same again for the local player's own hulls, which drive the kill-zone / light triggers.
    ActiveHullSet lPrevActiveHullsForLocalPlayer = mActiveHullsForLocalPlayer;
    mActiveHullsForLocalPlayer.Clear();
    if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        for (u32 luHullIndex = 0; luHullIndex < maaRaceCarHulls[meLocalPlayerIndex].GetLength(); ++luHullIndex)
        {
            const u32 luRaceCarHull = maaRaceCarHulls[meLocalPlayerIndex].GetItem(luHullIndex);
            CGS_ASSERT_AT(luRaceCarHull < KU_MAX_HULLS, "luRaceCarHull < KU_MAX_HULLS", CGS_ARTIST_FILE, 7350);
            mActiveHullsForLocalPlayer.Insert(static_cast<u16>(luRaceCarHull));
        }
    }

    ActiveHullSet lNewHullsForLocalPlayer;
    ActiveHullSet lOldHullsForLocalPlayer;
    lNewHullsForLocalPlayer.SetDifference(mActiveHullsForLocalPlayer, lPrevActiveHullsForLocalPlayer);
    lOldHullsForLocalPlayer.SetDifference(lPrevActiveHullsForLocalPlayer, mActiveHullsForLocalPlayer);
    mHullsToAddTriggersFor.AppendSet(lNewHullsForLocalPlayer);
    mHullsToRemoveTriggersFor.AppendSet(lOldHullsForLocalPlayer);

    // Free the runtime record of every hull that went out of range.
    for (u32 luChangedHull = 0; luChangedHull < lpOutOldHulls->GetLength(); ++luChangedHull)
    {
        const u32 luHull        = lpOutOldHulls->GetItem(luChangedHull);
        const u32 luHullRuntime = mauHullRuntimeDataIndices[luHull];
        CGS_ASSERT_AT(luHullRuntime != KU_INVALID_HULL_RUNTIME, "luHullRuntime != KU_INVALID_HULL_RUNTIME", CGS_ARTIST_FILE, 7366);
        CGS_ASSERT_AT(mUsedHullRuntimeData.IsBitSet(luHullRuntime),
                      "mUsedHullRuntimeData.IsBitSet( luHullRuntime )", CGS_ARTIST_FILE, 7367);

        maHullRuntimeData[luHullRuntime].Release();
        mUsedHullRuntimeData.UnSetBit(luHullRuntime);
        mauHullRuntimeDataIndices[luHull] = KU_INVALID_HULL_RUNTIME;
    }

    // Give every hull that came into range a free one.
    for (u32 luChangedHull = 0; luChangedHull < lpOutNewHulls->GetLength(); ++luChangedHull)
    {
        const u32 luHull = lpOutNewHulls->GetItem(luChangedHull);
        CGS_ASSERT_AT(mauHullRuntimeDataIndices[luHull] == KU_INVALID_HULL_RUNTIME,
                      "mauHullRuntimeDataIndices[luHull] == KU_INVALID_HULL_RUNTIME", CGS_ARTIST_FILE, 7378);

        const s32 liHullRuntime = mUsedHullRuntimeData.GetFirstZeroBit();
        CGS_ASSERT_AT(liHullRuntime >= 0, "liHullRuntime >= 0", CGS_ARTIST_FILE, 7381);
        CGS_ASSERT_AT(liHullRuntime < static_cast<s32>(KU_MAX_ACTIVE_HULLS),
                      "liHullRuntime < (int32_t)KU_MAX_ACTIVE_HULLS", CGS_ARTIST_FILE, 7382);

        maHullRuntimeData[liHullRuntime].Prepare(GetHull(luHull), static_cast<u16>(luHull));
        mUsedHullRuntimeData.SetBit(liHullRuntime);
        mauHullRuntimeDataIndices[luHull] = static_cast<u8>(liHullRuntime);
    }

    // The lights of an old hull no longer run, so its stop lines in the hulls that stay active go green.
    for (u32 luChangedHull = 0; luChangedHull < lpOutOldHulls->GetLength(); ++luChangedHull)
    {
        const u32   luHull = lpOutOldHulls->GetItem(luChangedHull);
        const Hull* lpHull = GetHull(luHull);
        for (u32 luJunction = 0; luJunction < lpHull->muNumJunctions; ++luJunction)
        {
            const JunctionLogicBox* lpJunction = &lpHull->mpaJunctions[luJunction];
            for (u32 luLight = 0; luLight < lpJunction->GetNumLights(); ++luLight)
            {
                const TrafficLightController* lpLight = lpJunction->GetLight(luLight);
                for (u32 luStopline = 0; luStopline < lpLight->muNumStopLines; ++luStopline)
                {
                    const u32 luStoplineHull = lpLight->mauStopLineHulls[luStopline];
                    if (IsHullActive(luStoplineHull))
                    {
                        HullRuntime* lpStoplineHullRuntime = GetHullRuntime(luStoplineHull);
                        lpStoplineHullRuntime->SetStoplineRed(lpLight->mauStopLineIds[luStopline], false);
                    }
                }
            }
        }
    }

    if (lpOutNewHulls->GetLength() > 0 || lpOutOldHulls->GetLength() > 0)
    {
        RebuildGeneratorList();
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::AddPredictedHullChange  @ 0x82734680   (.cpp 7337)
//
// Callers: PredictHullChanges (the local player's prediction) and HandleIncomingNetworkData (a
// peer's). The body, 0x827346A4..0x827348DC:
//   (u16)(lrInfo.muUpdateFrame - muUpdateCount) >= 0x7FFF        a HISTORICAL change:
//       print "HULL SYNC DIVERGENCE: received historical prediction, our update is " << count << "\n"
//       print "info: arc=" << arc << ", fr=" << frame << ", hull=" << hull << "\n"
//       (each filtered on gxMessageFilterFlags & 1) and mbHullSyncDivergence = true (stbx +0x725EC)
//   maPredictedHullChanges full (count == 400, `cmplwi 0x190`):
//       if (!mbHullSyncDivergence) print "HULL SYNC DIVERGENCE: Ran out of room in the predicted
//           hull change buffer\n", DEBUGDumpHullPredictions(), mbHullSyncDivergence = true
//       luOldestIndex = the first entry already in the past (frame < muUpdateCount, a plain
//           `cmplw`), else the smallest frame, first one winning ties (`bge` keeps the earlier)
//       assert(luOldestIndex != ~0u) (.cpp 7477) ; EraseFast(luOldestIndex)
//   Append(lrInfo)
// ----------------------------------------------------------------------------
void TrafficEntityModule::AddPredictedHullChange(const HullChangeInfo& lInfo)
{
    if (!UInt16IsLargerOrEqualWrapped(lInfo.muUpdateFrame, muUpdateCount))
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "HULL SYNC DIVERGENCE: received historical prediction, our update is "
                                       << muUpdateCount << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "info: arc=" << lInfo.meActiveRaceCarIndex
                                       << ", fr=" << lInfo.muUpdateFrame
                                       << ", hull=" << lInfo.muNewActiveHull << "\n";
        }
        mbHullSyncDivergence = true;
    }

    if (maPredictedHullChanges.IsFull())
    {
        if (!mbHullSyncDivergence)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "HULL SYNC DIVERGENCE: Ran out of room in the predicted hull change buffer\n";
            }
            DEBUGDumpHullPredictions();
            mbHullSyncDivergence = true;
        }

        u32 luOldestIndex = ~0u;
        for (u32 luIndex = 0; luIndex < maPredictedHullChanges.GetLength(); ++luIndex)
        {
            if (maPredictedHullChanges[luIndex].muUpdateFrame < muUpdateCount)
            {
                luOldestIndex = luIndex;
                break;
            }
            if (luOldestIndex == ~0u
                || maPredictedHullChanges[luIndex].muUpdateFrame
                       < maPredictedHullChanges[luOldestIndex].muUpdateFrame)
            {
                luOldestIndex = luIndex;
            }
        }
        CGS_ASSERT_AT(luOldestIndex != ~0u, "luOldestIndex != ~0u", KAC_ARTIST_ASSERT_SOURCE, 7477);   // .cpp 7477
        maPredictedHullChanges.EraseFast(luOldestIndex);
    }

    maPredictedHullChanges.Append(lInfo);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::DEBUGDumpHullPredictions  @ 0x827211B0   (.cpp 7392; ARTIST export hole,
// read with tools/re/ppcdis.py)
//
// The console's divergence dump. Every line is filtered on gxMessageFilterFlags & 1, re-read per
// line (0x827211C8, 0x827211F4, 0x827212D0, 0x82721428). The strings are .rdata:
//   0x820BD9A0 "\n\nDUMPING HULL PREDICTIONS....\n"   0x820BD988 "Current update frame = "
//   0x82009804 "\n\n"   0x820BD97C "info: arc="   0x82081718 ", fr="   0x82081730 ", hull="
//   0x82001CC4 "\n"   0x820BD970 "\n\nDUMPED!\n\n"
// Each number goes through the stream's integer insert (sub_821F0E50 / the inlined AppendFormat).
// ----------------------------------------------------------------------------
void TrafficEntityModule::DEBUGDumpHullPredictions()
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\n\nDUMPING HULL PREDICTIONS....\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "Current update frame = " << static_cast<u32>(muUpdateCount) << "\n\n";
    }

    for (u32 luInfoIndex = 0; luInfoIndex < maPredictedHullChanges.GetLength(); ++luInfoIndex)
    {
        const HullChangeInfo& lrInfo = maPredictedHullChanges[luInfoIndex];
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "info: arc=" << static_cast<s32>(lrInfo.meActiveRaceCarIndex)
                                       << ", fr=" << lrInfo.muUpdateFrame
                                       << ", hull=" << lrInfo.muNewActiveHull << "\n";
        }
    }

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\n\nDUMPED!\n\n";
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::PredictHullChanges  @ 0x827348E8   (.cpp 7421; ARTIST export hole, read
// with tools/re/ppcdis.py)
//
// Caller: RecalculateActiveHulls at 0x8274C990, online and RUNNING only, just before
// UpdateRaceCarHulls. It predicts which hull the local player will be in five seconds from now
// and, when that changes, schedules the change 50 decision frames ahead for everyone:
//   assert(IsPlayingOnlineGameMode())      (lbzx +0x717DC, .cpp 7525, string 0x820BC62C)
//   assert(!mbNeedToBroadcastHullChange)   (lbz +0x558DE, .cpp 7526, string 0x820BF018)
//   if (lpActive->IsPlayerCarActive())      (inlined: RC output h:967, `lwz 0x2858`, `lbz 0x2860`)
//     arc = GetPlayerActiveRaceCarIndex()   (inlined, h:980 "Player car index hasn't been set")
//     p   = GetRaceCarState(arc)            (0x8227D690)
//     predicted = p->mLinearVelocity * 5 + p->mTransform.wAxis
//                   `lvx128 v0, +0x330 ; lvx128 v127, +0x220 ; vspltw splat(flt_82F2FDF8 == 0x40A00000)
//                    ; vmaddfp128 v127, v0, v13` -- ONE rounding per lane (vD = vA*vB + vD): std::fma
//     hull = mpData->mpPvs->GetHullIndexForPoint(predicted); assert(hull < 400) (.cpp 7541)
//     if (hull != muCurrentlyPredictedHull)
//       AddPredictedHullChange({ arc, hull, muUpdateCount + 50 })   (sth 0x56 = lhzx +0x71B30 + 0x32)
//       muCurrentlyPredictedHull = hull ; mbNeedToBroadcastHullChange = true ;
//       mHullChangeToBroadcast = that same record   (stdx +0x558E0)
// GenerateNetworkUpdateEvents sends the broadcast later in the same PostPhysicsUpdate.
// ----------------------------------------------------------------------------
void TrafficEntityModule::PredictHullChanges(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                             BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    (void)lpOutput;   // the console never reads r5

    CGS_ASSERT_AT(IsPlayingOnlineGameMode(), "IsPlayingOnlineGameMode()", CGS_ARTIST_FILE, 7525);         // .cpp 7525
    CGS_ASSERT_AT(!mbNeedToBroadcastHullChange, "!mbNeedToBroadcastHullChange", CGS_ARTIST_FILE, 7526);   // .cpp 7526

    if (lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
    {
        EActiveRaceCarIndex lePlayerActiveRaceCarIndex = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerActiveRaceCarIndex();
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface::RaceCarState* lpPlayerState =
            lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(lePlayerActiveRaceCarIndex);
        Vector3 lCurrentPos     = lpPlayerState->mTransform.Pos();
        Vector3 lLinearVelocity = lpPlayerState->mLinearVelocity;
        Vector3 lPredictedPos   = lCurrentPos + lLinearVelocity * KF_HULL_CHANGE_PREDICTION_TIME;   // 0x82F2FDF8

        u32 luPredictedHull = mpData->mpPvs->GetHullIndexForPoint(lPredictedPos);
        CGS_ASSERT_AT(luPredictedHull < KU_MAX_HULLS, "luPredictedHull < KU_MAX_HULLS", CGS_ARTIST_FILE, 7541);   // .cpp 7541

        if (luPredictedHull != muCurrentlyPredictedHull)
        {
            u32 luUpdateFrame = muUpdateCount + KU_UPDATE_FRAMES_PER_HULL_CHANGE;   // `addi r11, r11, 0x32` @0x82734AC8

            HullChangeInfo lInfo;
            lInfo.meActiveRaceCarIndex = lePlayerActiveRaceCarIndex;
            lInfo.muNewActiveHull      = static_cast<u16>(luPredictedHull);
            lInfo.muUpdateFrame        = static_cast<u16>(luUpdateFrame);
            AddPredictedHullChange(lInfo);

            mHullChangeToBroadcast      = lInfo;
            mbNeedToBroadcastHullChange = true;

            muCurrentlyPredictedHull = static_cast<u16>(luPredictedHull);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateRaceCarHulls  @ 0x82721460   (.cpp 7471)
//
// OUTLINED 2026-09-25 (crash parity FX-NETCRASH, online hull set piece 3). This was expanded inside
// its single caller RecalculateActiveHulls, which calls it at 0x8274C99C, right after
// PredictHullChanges. The offline arm below moved over verbatim, and the online arm is new. It is
// the only producer of maaRaceCarHulls outside Reset, and mActiveHulls is rebuilt from that array,
// so without it the new-hull set is always empty and FillNewHull never runs.
//
// WHAT THE CONSOLE DOES (offline arm) (0x82721484..0x827217FC):
//   assert(IsDecisionFrame());                                     ; baked .cpp 7575
//   lpActive = lpInput->GetActiveRaceCarOutputInterface();         ; sub_82711850
//   if (mbAllowDivergentBehaviour)              ; lbzx +0x717E7
//   {
//       if (lpActive->IsPlayerCarActive() == 1)
//       {
//           lePlay = lpActive->GetPlayerActiveRaceCarIndex();      ; 0x82277BF8
//           for (i = 0; i < 8; ++i) maaRaceCarHulls[i].Clear();    ; stw 0, +0x55820 stride 0x18
//           lCentre = <player car position | two DEBUG overrides>
//           lHalf   = Vector3(mfTrafficSimRadius)                  ; lvx +0x713B0, vperm/vrlimi
//           minCell = Pvs::GetHullIndexForPoint(lCentre - lHalf, &minX, &minZ);
//           maxCell = Pvs::GetHullIndexForPoint(lCentre + lHalf, &maxX, &maxZ);
//           for (x = minX; x <= maxX; ++x)
//               for (z = minZ; z <= maxZ; ++z)
//                   maaRaceCarHulls[lePlay].Append(Pvs::GetHullIndexForIndices(x, z));
//           if (!mbInOfflineCarSelect)                             ; lbzx +0x713C8
//               assert(maaRaceCarHulls[lePlay].GetLength() <= 4);  ; "We ended up with too many hulls turned on: "
//       }
//   }
//   else { ...the ONLINE predicted-hull-change replay, GATED below... }
//
// The return value of the two corner calls is discarded: the console keeps only the four
// grid coordinates and overwrites the linear cell index. The calls still happen, because
// their bounds assert is a real side effect.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateRaceCarHulls(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 7575);   // baked .cpp 7575

    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface =
        lpInput->GetActiveRaceCarOutputInterface();
    EActiveRaceCarIndex leActiveRaceCarIndex;
    EActiveRaceCarIndex leLocalPlayerIndex;

    if (mbAllowDivergentBehaviour)
    {
        if (lpActiveRaceCarOutputInterface->IsPlayerCarActive() == true)
        {
            leLocalPlayerIndex = lpActiveRaceCarOutputInterface->GetPlayerActiveRaceCarIndex();

            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
            {
                maaRaceCarHulls[leActiveRaceCarIndex].Clear();
            }

            // The sim box sits on the player's car, or on the camera in picture paradise and under the debug row "Use camera position".
            Vector3 lRaceCarPos;
            if (mCameraLastFrame.GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE))
            {
                lRaceCarPos = mCameraLastFrame.GetTransform().Pos();
            }
            else
            {
                lRaceCarPos = lpActiveRaceCarOutputInterface->GetRaceCarState(leLocalPlayerIndex)->mTransform.Pos();
            }

            if (mpDebugComponent != 0 && mpDebugComponent->UseCameraPosition())
            {
                lRaceCarPos = mCameraLastFrame.GetTransform().Pos();
            }

            s32     liMinXHull;
            s32     liMaxXHull;
            s32     liMinZHull;
            s32     liMaxZHull;
            Vector3 lDiag(mfTrafficSimRadius, rw::math::vpu::GetVecFloat_Zero(), mfTrafficSimRadius);

            // The corners' own cell indices are not used, only their grid coordinates.
            mpData->mpPvs->GetHullIndexForPoint(lRaceCarPos - lDiag, liMinXHull, liMinZHull);
            mpData->mpPvs->GetHullIndexForPoint(lRaceCarPos + lDiag, liMaxXHull, liMaxZHull);

            for (s32 liHullX = liMinXHull; liHullX <= liMaxXHull; ++liHullX)
            {
                for (s32 liHullZ = liMinZHull; liHullZ <= liMaxZHull; ++liHullZ)
                {
                    u32 luRaceCarHull = mpData->mpPvs->GetHullIndexForIndices(liHullX, liHullZ);
                    maaRaceCarHulls[leLocalPlayerIndex].Append(static_cast<u16>(luRaceCarHull));
                }
            }

            if (!mbInOfflineCarSelect)
            {
                CGS_ASSERT_STREAM_AT(maaRaceCarHulls[leLocalPlayerIndex].GetLength() <= 4u,
                                     "We ended up with too many hulls turned on: " << maaRaceCarHulls[leLocalPlayerIndex].GetLength(),
                                     CGS_ARTIST_FILE, 7636);
            }
        }
    }
    else
    {
        // Online the box is not computed locally: every client replays the same predicted hull changes on the same decision
        // frame, so all of them turn the same hulls on at once.
        for (u32 luInfoIndex = 0; luInfoIndex < maPredictedHullChanges.GetLength(); ++luInfoIndex)
        {
            if (!UInt16IsLargerOrEqualWrapped(maPredictedHullChanges[luInfoIndex].muUpdateFrame, muUpdateCount))
            {
                CGS_ASSERT_AT(maPredictedHullChanges[luInfoIndex].muUpdateFrame != muUpdateCount,
                              "maPredictedHullChanges[luInfoIndex].muUpdateFrame != muUpdateCount", CGS_ARTIST_FILE, 7650);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "HULL SYNC DIVERGENCE: hit historical prediction\n";
                }
                DEBUGDumpHullPredictions();
                mbHullSyncDivergence = true;
                maPredictedHullChanges.EraseFast(luInfoIndex);
                --luInfoIndex;
            }
            else if (maPredictedHullChanges[luInfoIndex].muUpdateFrame == muUpdateCount)
            {
                leActiveRaceCarIndex = maPredictedHullChanges[luInfoIndex].meActiveRaceCarIndex;
                u32 luRaceCarHull    = maPredictedHullChanges[luInfoIndex].muNewActiveHull;

                maaRaceCarHulls[leActiveRaceCarIndex].Clear();
                maaRaceCarHulls[leActiveRaceCarIndex].Append(static_cast<u16>(luRaceCarHull));

                const CgsContainers::Set<u16, 8>& lPvs = mpData->mpPvs->GetHullPvs(luRaceCarHull);
                for (u32 luPVHull = 0; luPVHull < lPvs.GetLength(); ++luPVHull)
                {
                    maaRaceCarHulls[leActiveRaceCarIndex].Append(lPvs[luPVHull]);
                }

                maPredictedHullChanges.EraseFast(luInfoIndex);
                --luInfoIndex;
            }
        }
    }
}

// ============================================================================
// SECTION 1 -- the generator list.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::RebuildGeneratorList  @ 0x82742DD0
//
// One generator per lane section that traffic can enter the active-hull set through: either the
// section behind it is outside the set, or there is no section behind it at all.
// ----------------------------------------------------------------------------
void TrafficEntityModule::RebuildGeneratorList()
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 7702);

    muNumGenerators = 0;                // 0x82742E2C
    u32 luActiveHull = 0;
    f32 lfPhase = 0.0f;                 // 0x82742E30 flt_82001CC0 == 0.0f

    for (; luActiveHull < mActiveHulls.GetLength(); ++luActiveHull)
    {
        u32 luHull = mActiveHulls[luActiveHull];
        const Hull* lpHull = GetHull(luHull);

        for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
        {
            const SectionFlow* lpFlow = lpHull->GetFlowData(luSection);
            if (lpFlow->muVehiclesPerMinute != 0)
            {
                const Section* lpSection = lpHull->GetSection(luSection);

                // 0x82742FDC / 0x82742FE8: a section entered from outside the active set, or one with no section behind it.
                if (!mActiveHulls.Contains(lpSection->mauBackwardHulls[E_DIR_STRAIGHT_ON]))
                {
                    AddGenerator(luHull, luSection, &lfPhase);
                }
                else if (lpSection->mauBackwardSections[E_DIR_STRAIGHT_ON] == KU_INVALID_SECTION)
                {
                    AddGenerator(luHull, luSection, &lfPhase);
                }
            }
        }
    }
}

    // ARTIST 0x8272DA80. Collect a record frame or publish playback readiness.
    void TrafficEntityModule::UpdateSerialiser()
    {
        mTrafficEntitySerialiser.Lock();

        if (mTrafficEntitySerialiser.IsRecording())
        {
            mTrafficEntitySerialiser.GetStaticLayout()->Clear();

            if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID && maaRaceCarHulls[meLocalPlayerIndex].GetLength() != 0)
            {
                // 0x8272DB4C loads the hull before the GetStaticLayout call at 0x8272DB50.
                const u16 lu16LocalPlayerHull = maaRaceCarHulls[meLocalPlayerIndex].GetItem(0);
                mTrafficEntitySerialiser.GetStaticLayout()->muLocalPlayerHull = lu16LocalPlayerHull;
                mTrafficEntitySerialiser.SetActiveHullsForLocalPlayer(&mActiveHullsForLocalPlayer);
            }

            CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC> lVehicleBits;
            lVehicleBits.SetAnd(mVehicleSoaData.mAliveVehicles, mVehicleSoaData.mVehiclesWithEntities);
            mTrafficEntitySerialiser.GetStaticLayout()->mVehicleUpdateBits = lVehicleBits;

            CGS_STATIC_ASSERT((sizeof(maVehicleTransforms) == 3 * 0x3200),
                              "ARTIST traffic replay transform extent");
            mTrafficEntitySerialiser.SetVehicleTransforms(maVehicleTransforms);

            CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC>::Iterator lItVehicle;
            for (lItVehicle = lVehicleBits.Begin(); lItVehicle != lVehicleBits.End(); ++lItVehicle)
            {
                u32      luVehicle = lItVehicle.GetIndex();
                Vehicle* lpVehicle = GetVehicle(luVehicle);
                if (lpVehicle->IsPhysical())
                {
                    GetTrafficPhysicsInfoForVehicl(luVehicle);   // 0x8272DE04, the result is not used
                }
                mTrafficEntitySerialiser.SetVehicleData(luVehicle, lpVehicle);
            }

            CGS_STATIC_ASSERT((sizeof(maTrafficPhysicsInfoList) == BrnReplays::KU_PHYSICS_INFO_TOTAL),
                              "ARTIST traffic replay physics records extent");
            mTrafficEntitySerialiser.SetPhysicsData(&maTrafficPhysicsInfoListBits, maTrafficPhysicsInfoList);

            u8  lauBonusAssets[BrnReplays::KU_MAX_BONUS_STREAMED_ASSETS];
            u32 luNumBonusAssets = 0;
            mStreamer.GetBonusAssets(lauBonusAssets, &luNumBonusAssets);
            mTrafficEntitySerialiser.SetBonusAssets(lauBonusAssets, luNumBonusAssets);

            mTrafficEntitySerialiser.SetTrafficLightManager(&mTrafficLightManager);
        }
        else if (mTrafficEntitySerialiser.IsPreparing())
        {
            mTrafficEntitySerialiser.SetDataReady(mbReplayAssetsReady);
        }
        else if (mTrafficEntitySerialiser.IsRestoring())
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "TRAF: Restoring replay; dataready=" << mbReplayAssetsReady << "\n";
            }
            mTrafficEntitySerialiser.SetDataRestored(mbReplayAssetsReady);
        }
        else if (mTrafficEntitySerialiser.IsPlaying())
        {
            mTrafficEntitySerialiser.SetDataReady(true);
        }

        mTrafficEntitySerialiser.Unlock();
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::AddGenerator  @ 0x82734B00
//
// Appends one generator and advances the shared emission phase by KF_GENERATOR_PHASE_SHIFT,
// wrapped into [0, 1) with the console's inlined double-precision Floor.
// ----------------------------------------------------------------------------
void TrafficEntityModule::AddGenerator(u32 luHull, u32 luSection, f32* lpfTimeTillNextGeneration)
{
    CGS_ASSERT_AT(muNumGenerators < KU_MAX_GENERATORS - 1, "muNumGenerators < KU_MAX_GENERATORS - 1", KAC_ARTIST_ASSERT_SOURCE, 7756);
    CGS_ASSERT_AT(*lpfTimeTillNextGeneration >= -0.001f, "*lpUpdatedPhase >= -0.001f", KAC_ARTIST_ASSERT_SOURCE, 7757);
    CGS_ASSERT_AT(*lpfTimeTillNextGeneration <= 1.001f, "*lpUpdatedPhase <= 1.001f", KAC_ARTIST_ASSERT_SOURCE, 7758);

    maGenerators[muNumGenerators].muHull    = static_cast<u16>(luHull);
    maGenerators[muNumGenerators].muSection = static_cast<u8>(luSection);

    mafTimesTillNextGeneration[muNumGenerators] =
        CalcTimeToNextGeneration(luHull, luSection) + *lpfTimeTillNextGeneration;

    ++muNumGenerators;

    const f32 lfNewPhase = *lpfTimeTillNextGeneration + KF_GENERATOR_PHASE_SHIFT;
    *lpfTimeTillNextGeneration = lfNewPhase - rw::math::fpu::Floor(lfNewPhase);
}

f32 TrafficEntityModule::CalcTimeToNextGeneration(u32 luHull, u32 luSection)
{
    const Hull*        lpHull     = GetHull(luHull);
    const SectionFlow* lpFlowData = lpHull->GetFlowData(luSection);

    f32 lfVehiclesPerMinute = CalcModifiedDensity(lpFlowData->muVehiclesPerMinute);
    lfVehiclesPerMinute = rw::math::fpu::Max(lfVehiclesPerMinute, KF_MIN_VEHICLES_PER_MINUTE);

    f32 lfBaseTime   = KF_SECONDS_PER_MINUTE / lfVehiclesPerMinute;
    f32 lfModulation = mRand.RandomFloat(KF_MIN_GENERATION_FACTOR, KF_MAX_GENERATION_FACTOR);
    return lfModulation * lfBaseTime;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillOutOfAreaTraffic  @ 0x82734C78
//
// Ledger files this under CgsSet.h; it is a real TrafficEntityModule member. The argument is
// the OLD hull set RecalculateActiveHulls just produced.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillOutOfAreaTraffic(ActiveHullSet* lpOldHulls)
{
    CGS_ASSERT_AT(lpOldHulls != 0, "lpOldHulls != NULL", CGS_ARTIST_FILE, 7807);

    if (lpOldHulls->GetLength() == 0)
    {
        return;
    }

    for (u32 luParam = 0; luParam < KU_MAX_STANDARD_TRAFFIC; ++luParam)
    {
        const Param* lpParam = GetParam(luParam);

        if (lpParam->IsAlive() && lpOldHulls->Contains(lpParam->muHullIndex))
        {
            KillParam(luParam);
        }
    }

    for (u32 luStaticParam = 0; luStaticParam < KU_MAX_STATIC_TRAFFIC; ++luStaticParam)
    {
        const StaticTrafficParam* lpStaticParam = &maStaticTrafficParams[luStaticParam];

        if (lpStaticParam->IsAlive()
            && lpOldHulls->Contains(lpStaticParam->GetHull()))
        {
            StaticVehicles_KillParam(luStaticParam);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_KillParam  @ 0x82721C50   (.cpp 7856..7887)
//
// Asserts (in the console's order), then kills the param and, when the param was neither a
// zombie nor divorced, kills the vehicle with it.
//
// FAITHFUL READ-AFTER-WRITE. The console loads mxFlags, applies the kill mask, stores it, and
// only then tests bit 0x40 for "divorced" (0x82721DB8..0x82721DD0), i.e. on the POST-KILL
// value. The kill mask clears 0x40, so that test can never be true and both divorced arms are
// unreachable in the shipped binary. Kept as-is: the zombie flag is captured before the kill
// (`extrwi r26,r11,1,26` @0x82721D5C), so only the divorced arms are dead, and making them
// live would add behaviour the binary does not have.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_KillParam(u32 luParam)
{
    CGS_ASSERT_AT(luParam < KU_MAX_STATIC_TRAFFIC, "luParam < KU_MAX_STATIC_TRAFFIC", CGS_ARTIST_FILE, 7856);
    CGS_ASSERT_AT(GetVehicleSpecies(luParam) == Vehicle::E_SPECIES_STANDARD,
               "GetVehicleSpecies( luParam ) == Vehicle::E_SPECIES_STANDARD", CGS_ARTIST_FILE, 7857);
    CGS_ASSERT_AT(GetStaticVehicle(luParam)->IsAlive() || GetStaticTrafficParam(luParam)->IsZombie(),
               "GetStaticVehicle( luParam )->IsAlive() || GetStaticTrafficParam( luParam )->IsZombie()", CGS_ARTIST_FILE, 7858);

    StaticTrafficParam* lpStaticParam = GetStaticTrafficParam(luParam);
    bool                lbWasZombie   = lpStaticParam->IsZombie();
    Vehicle*            lpVehicle     = GetStaticVehicle(luParam);

    lpStaticParam->SetDyingState();

    if (!lbWasZombie)
    {
        if (!lpStaticParam->IsDivorced())
        {
            lpVehicle->SetDead(GetVehicleIndexFromStaticIndex(luParam), mVehicleSoaData);
            EnsureVehicleRemovedFromCrashModule(GetVehicleIndexFromStaticIndex(luParam));
        }
        else
        {
            CGS_ASSERT_STREAM_AT(!lpVehicle->IsAlive() || lpVehicle->IsOrphan(),
                "Static param " << luParam << " was divorced but its vehicle " << GetVehicleIndexFromStaticIndex(luParam) << " wasn't orphaned\n",
                CGS_ARTIST_FILE, 7876);
        }
    }
    else
    {
        if (!lpStaticParam->IsDivorced())
        {
            CGS_ASSERT_STREAM_AT(!lpVehicle->IsAlive(),
                "Static vehicle " << GetVehicleIndexFromStaticIndex(luParam) << " was alive when its param was a zombie",
                CGS_ARTIST_FILE, 7883);
        }
        else
        {
            CGS_ASSERT_STREAM_AT(!lpVehicle->IsAlive() || lpVehicle->IsOrphan(),
                "Static vehicle " << GetVehicleIndexFromStaticIndex(luParam) << " wasn't an orphan when the param was divorced",
                CGS_ARTIST_FILE, 7887);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillParam  @ 0x82721FB8
//
// Marks the param dying, then either orphans or kills its vehicle, then purgatories the id.
// The kill arm releases the vehicle from the crash module and, for a cab, takes a non-physical
// trailer down with it (G58-X3, 2026-09-23: that arm was a logged gate whose three blockers --
// GetTrailerIndex, DetachArticulation, EnsureVehicleRemovedFromCrashModule -- had all landed).
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillParam(u32 luParam)
{
    CGS_ASSERT_AT(( meState == E_STATE_TEARING_DOWN ) || IsDecisionFrame(),
               "( meState == E_STATE_TEARING_DOWN ) || IsDecisionFrame()", CGS_ARTIST_FILE, 7903);
    CGS_ASSERT_AT(luParam < KU_MAX_STANDARD_TRAFFIC, "luParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 7904);

    CGS_ASSERT_STREAM_AT(GetVehicle(luParam)->IsAlive() || GetParam(luParam)->IsZombie() || mbWaitingForStreaming ||
                             meState != E_STATE_RUNNING || meRunningState != E_RUNNINGSTATE_NORMAL,
        "Tried to kill a param that isn't a zombie but has a dead vehicle. Id=" << luParam
            << ", pflags=" << GetParam(luParam)->DEBUG_GetFlags()
            << ", phist=" << GetParam(luParam)->DEBUG_GetEffectHistory()
            << ", vflags=" << GetVehicle(luParam)->DEBUG_GetFlags()
            << ", wfs=" << mbWaitingForStreaming,
        CGS_ARTIST_FILE, 7917);

    Param*   lpParam   = GetParam(luParam);
    Vehicle* lpVehicle = GetVehicle(luParam);

    bool lbOrphanVehicle = false;
    if (!lpParam->ShouldBeRemoved() || (lpParam->IsDivorced() && (!lpVehicle->IsAlive() || !lpVehicle->IsOrphan())))
    {
        lbOrphanVehicle = true;
    }
    bool lbParamWasDivorced = lpParam->IsDivorced();

    lpParam->SetDyingState(luParam, mParamSoaData);

    if (lpVehicle->IsAlive() && !lpVehicle->IsOrphan())
    {
        if (lbOrphanVehicle && lpVehicle->IsPhysical())
        {
            if (!lbParamWasDivorced)
            {
                lpVehicle->SetOrphan();
            }
            else
            {
                CGS_FAIL_STREAM_AT("Param " << luParam << " is divorced, but it's vehicle isn't an orphan\n", CGS_ARTIST_FILE, 7983);
            }
        }
        else
        {
            lpVehicle->SetDead(luParam, mVehicleSoaData);
            EnsureVehicleRemovedFromCrashModule(luParam);

            if (GetVehicleSpecies(luParam) == Vehicle::E_SPECIES_STANDARD && lpVehicle->GetTrailerIndex() != KU_INVALID_VEHICLE)
            {
                u32      luTrailer = lpVehicle->GetTrailerIndex();
                Vehicle* lpTrailer = GetVehicle(luTrailer);
                if (!lpTrailer->IsPhysical())
                {
                    lpTrailer->DetachArticulation(luTrailer, mVehicleSoaData);
                    lpTrailer->SetDead(luTrailer, mVehicleSoaData);
                    EnsureVehicleRemovedFromCrashModule(luTrailer);
                    lpVehicle->DetachArticulation(luParam, mVehicleSoaData);
                }
            }
        }
    }

    if (!mbAllowDivergentBehaviour)
    {
        CGS_ASSERT_STREAM_AT(lpParam->IsDying(), "Param " << luParam << " wasn't dying when we expected it to be", CGS_ARTIST_FILE, 7996);
        lpParam->ClearDying(luParam, mParamSoaData);
        PutParamInPurgatory(luParam);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::KillAllZombies  @ 0x82734DF8
//
// Walks mParamSoaData.mZombieParams with the FastBitArray iterator and kills every set bit.
// ----------------------------------------------------------------------------
void TrafficEntityModule::KillAllZombies()
{
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>::Iterator lItZombie;
    for (lItZombie = mParamSoaData.mZombieParams.Begin();
         lItZombie != mParamSoaData.mZombieParams.End();
         ++lItZombie)
    {
        const u32 luParam = lItZombie.GetIndex();
        CGS_ASSERT_AT(GetParam( luParam )->IsZombie(), "GetParam( luParam )->IsZombie()", CGS_ARTIST_FILE, 8020);
        KillParam(luParam);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::NukeTrafficJams  @ 0x827353E8
//
// Caller: UpdateNonDecisionFrame @0x8274C1A8, behind
// `mbNeedToRunTrafficJamNuker && !mbNeedToKillAllZombies`.
// ----------------------------------------------------------------------------
void TrafficEntityModule::NukeTrafficJams()
{
    // The params an earlier run already swallowed, so a jam is drained once and not once per member.
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> lTouchedParams;
    lTouchedParams.UnSetAll();

    CgsContainers::Array<u16, 64> lQueueingParams;
    lQueueingParams.Construct();

    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>::Iterator lItParam;
    for (lItParam = mParamSoaData.mAliveParams.Begin();
         lItParam != mParamSoaData.mAliveParams.End();
         ++lItParam)
    {
        if (!lTouchedParams.IsBitSet(lItParam))
        {
            u32 luCurrParam = lItParam.GetIndex();
            CGS_ASSERT_AT(luCurrParam < KU_MAX_PARAMS, "luCurrParam < KU_MAX_PARAMS", CGS_ARTIST_FILE, 8056);

            // The queue behind this param, itself included. miBehaviour 5 (no assert string names it) is a car that queues.
            u32                  luParam = luCurrParam;
            const Param*         lpParam = GetParam(luParam);
            const ParamListNode* lpNode;
            while (lpParam->miBehaviour == 5 && lpParam->mfSpeed < KF_NUKER_MIN_SPEED_FOR_QUEUEING)
            {
                if (lQueueingParams.IsFull())
                {
                    break;
                }

                lQueueingParams.Append(static_cast<u16>(luParam));
                lTouchedParams.SetBit(luParam);

                lpNode = GetParamListNode(luParam);
                if (lpNode->muPrevParam == KU_INVALID_PARAM)
                {
                    break;
                }

                luParam = lpNode->muPrevParam;
                lpParam = GetParam(luParam);
            }

            // The queue ahead of it.
            lpNode  = GetParamListNode(luCurrParam);
            luParam = lpNode->muNextParam;
            if (luParam != KU_INVALID_PARAM)
            {
                lpParam = GetParam(luParam);
                while (lpParam->miBehaviour == 5 && lpParam->mfSpeed < KF_NUKER_MIN_SPEED_FOR_QUEUEING)
                {
                    if (lQueueingParams.IsFull())
                    {
                        break;
                    }

                    lQueueingParams.Append(static_cast<u16>(luParam));
                    lTouchedParams.SetBit(luParam);

                    lpNode = GetParamListNode(luParam);
                    if (lpNode->muNextParam == KU_INVALID_PARAM)
                    {
                        break;
                    }

                    luParam = lpNode->muNextParam;
                    lpParam = GetParam(luParam);
                }
            }

            // Five cars or more make a jam, and every third one goes (0x82735F0C, 0x827361FC).
            if (lQueueingParams.GetLength() > 4)
            {
                for (u32 luQueueingParam = 0; luQueueingParam < lQueueingParams.GetLength(); luQueueingParam += 3)
                {
                    luParam = lQueueingParams[luQueueingParam];

                    // Where the player's view may decide, a car that was drawn last frame or stands near the camera stays.
                    if (mbAllowDivergentBehaviour)
                    {
                        if (mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(luParam))
                        {
                            continue;
                        }

                        Vector3 lDiff = GetParamTransform(luParam)->GetLerpedPos() - mCameraLastFrame.GetTransform().Pos();
                        if (rw::math::vpu::Magnitude(lDiff) < KF_NUKER_MIN_DIST_FOR_KILLING)
                        {
                            continue;
                        }
                    }

                    Param* lpParamToKill = GetParam(luParam);
                    lpParamToKill->SetShouldBeRemoved();
                }
            }

            lQueueingParams.Clear();
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateStreaming  @ 0x82748848
// DWARF :1554 `void UpdateStreaming(OutputBuffer_PostPhysics *)`.
//
// Per-frame streamer pump, in the console's order: clear last frame's wanted bits, run the
// pool-empty handshake with the GUI, pump the base streamer, latch "all loaded" for the replay
// serialiser, then append the streamer's own GameData request queue into this frame's output
// buffer.
//
// That last step is what reaches the resource system: the base streamer does not post its own
// requests, Update() only fills mGDRequestInterface's queue. The console's source operand is
// `this + 469872` == &mStreamer + 24, which lands on mGDRequestInterface because the base's
// preceding fields are the vtable pointer plus mpTargetEntryList / mpPotentialList /
// mpCurrentEntryList / miStreamListLength / miPotentialListLength, 6 x 4 on a 32-bit target
// (BrnBaseStreamer.h:233-:238). Reached by name below, so no console offset survives.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateStreaming( BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput )
{
    // 0x82748864: the console inlines this loop (`lbz / clrrwi r9,r9,2 / stb`, bounded by
    // muNumAssets); the DWARF names it ClearAssetList. De-inlined.
    mStreamer.ClearAssetList();

    // The pool-empty handshake (0x82748898..0x827489AC). meEmptyTrafficPoolState is the
    // module's half of a GUI conversation: tell the HUD when the pool empties (1 -> 2, payload
    // true) and when it fills again (3 -> 0, payload false). States 0 and 3 also re-state the
    // target list, which keeps assets resident while the pool drains and refills.
    switch ( meEmptyTrafficPoolState )
    {
    case E_EMPTYTRAFFICPOOLSTATE_EMPTYING:
        // jumptable case 1 @0x827488D0. The inlined scan is "every mauLoadStates[i] == 0",
        // i.e. AreAllAssetsUnloaded, not AreAllAssetsLoaded; the DWARF lists both names for
        // this function, one per arm. An empty catalogue counts as all-unloaded (the console
        // branches past the loop straight to `v9 = 1`).
        if ( mStreamer.AreAllAssetsUnloaded() )
        {
            BrnGui::GuiEventTrafficPoolEmptied lTrafficPoolEmptiedEvent;   // DWARF local, .cpp:8081
            lTrafficPoolEmptiedEvent.mbTrafficPoolEmpty = true;    // `li r11,1 ; stb`

            lpOutput->GetGuiEventQueue()->AddGuiEvent( lTrafficPoolEmptiedEvent );

            meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_EMPTY;
        }
        break;

    case E_EMPTYTRAFFICPOOLSTATE_EMPTY:
        // jumptable case 2 @0x827489AC -- empty on the console. The pool stays empty until
        // something else moves the state on.
        break;

    case E_EMPTYTRAFFICPOOLSTATE_FILLING:
        // jumptable case 3 @0x82748940. Re-state the target list every frame while refilling,
        // and tell the HUD the moment the assets are back.
        AddVehiclesToTargetList();

        if ( mStreamer.AreAllAssetsLoaded() )
        {
            BrnGui::GuiEventTrafficPoolEmptied lTrafficPoolEmptiedEvent;   // DWARF local, .cpp:8101
            lTrafficPoolEmptiedEvent.mbTrafficPoolEmpty = false;   // `stb r31` with r31 == 0

            lpOutput->GetGuiEventQueue()->AddGuiEvent( lTrafficPoolEmptiedEvent );

            meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_IDLE;
        }
        break;

    case E_EMPTYTRAFFICPOOLSTATE_IDLE:
        // jumptable case 0 @0x82748980, the last arm (PS3 line 8113).
        AddVehiclesToTargetList();
        break;

    default:
        CGS_FAIL_AT( "Unhandled case in switch" , KAC_ARTIST_ASSERT_SOURCE, 8221);   // baked .cpp line 8221
        break;
    }

    // ARTIST 0x827489AC–0x827489F0 uses the recorded bonus list during replay.
    // ARTIST calls the layout getter (0x82707090) twice, `lbz 0x96` for the count and then `addi 0x97` for the
    // array, with no local holding the layout; the two Update arguments are seeded with 0 (0x8274889C li r31,0).
    const u8* lpauBonusAssets = 0;
    u32 luNumBonusAssets = 0;
    if ( mbReplayPlayback )
    {
        luNumBonusAssets = mTrafficEntitySerialiser.GetStaticLayout()->muNumBonusAssets;
        lpauBonusAssets = mTrafficEntitySerialiser.GetStaticLayout()->maBonusAssets;
    }
    mStreamer.Update( lpauBonusAssets, luNumBonusAssets );

    // ARTIST 0x827489F4–0x82748A1C latches readiness after pumping the streamer.
    if ( mbReplayPlayback && !mbReplayAssetsReady )
    {
        mbReplayAssetsReady = mStreamer.AreAllAssetsLoaded();
    }

    // 0x82748A20..0x82748A30: carry the streamer's requests into this frame's output buffer.
    // This is the only statement that uses lpOutput, which is why the parameter stays.
    //
    // The return value is discarded on purpose: Append returns bool and the console leaves it
    // in r3 at the tail, but the DWARF types this function `void` (:1554), and a tail-position
    // value is not a return type. The overflow case it would report is Append's own assert.
    lpOutput->GetResourceRequestInterface()->Append( *mStreamer.GetGameDataRequestInterface() );
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::AddVehiclesToTargetList  @ 0x82722470
//
// Decide which traffic vehicle assets should be resident, and flag them in the streamer
// (TrafficCarStreamer::AddVehiclesToTargetList @0x8274F6A0 ORs E_LOADFLAG_REQUESTED into
// maxLoadFlags per id). UpdateStreaming has just cleared those flags, so this re-states the
// whole desired set every frame; an unpumped streamer therefore unloads rather than keeps.
//
// miDEBUGFlowtypeOverride is module +0x727D8 == 468952 (`addis r31, r26, 7 ; addi r31, r31,
// 0x27D8` @0x82722494). DebugComponent::OnActivate @0x82762530 binds that address as the
// "Flowtype override" slider with range -1 .. muNumFlowTypes-1, so the branch below is "is the
// override engaged?" and -1 is off. Construct @0x82740220 writes -1 (0x82740C48 `stwx r29`);
// the only other reader is PickVehicleToSpawn @0x827235F8.
// ----------------------------------------------------------------------------
void TrafficEntityModule::AddVehiclesToTargetList()
{
    // 0x8272247C `lwz r11, 0x713F0(this) ; cmpwi r11, -1 ; beq` -- no local player, no camera
    // to stream around.
    if ( meLocalPlayerIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID )
    {
        return;
    }

    // The console's two-part test (0x8272249C, 0x827224B8) short-circuits exactly like this:
    // mpData is dereferenced only when the override is >= 0. TrafficData +0x14 ==
    // muNumFlowTypes.
    if ( miDEBUGFlowtypeOverride >= 0
         && static_cast<u32>( miDEBUGFlowtypeOverride ) < mpData->muNumFlowTypes )
    {
        // DWARF BrnTrafficEntityModule.cpp:8172: Array<uint8_t,16u> lAssetIds (ARTIST compares
        // the bytes unsigned: FindFirstInstanceOf 0x8270D680 lbzx + cmplw, no extsb).
        // DWARF locals lpFlowType (:8170), lAssetIds (:8172), luVehicleTypeIndex (:8175),
        // luVehicleType (:8178), lpVehicleType (:8180); the streamer gets &lAssetIds[0]
        // (operator[], :8172 block).
        const FlowType* lpFlowType = mpData->mpapFlowTypes[miDEBUGFlowtypeOverride];
        CgsContainers::Array<u8, 16> lAssetIds;
        lAssetIds.Construct();

        for (u32 luVehicleTypeIndex = 0; luVehicleTypeIndex < lpFlowType->muNumVehicleTypes; ++luVehicleTypeIndex)
        {
            const u32 luVehicleType = lpFlowType->mpauVehicleTypeIds[luVehicleTypeIndex];
            const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[luVehicleType];
            if (!lAssetIds.Contains(lpVehicleType->muAssetId))
            {
                lAssetIds.Append(lpVehicleType->muAssetId);
            }
        }

        mStreamer.AddVehiclesToTargetList(lAssetIds.GetLength(), &lAssetIds[0]);
        return;
    }

    // DWARF local luRaceCarHull is a uint32_t (:8143; ARTIST lhz straight into r4, no clrlwi).
    // ARTIST lays the live-hull arm out first and the replay arm last (bne 0x82722614).
    u32 luRaceCarHull;
    if ( !mbReplayPlayback )
    {
        if ( maaRaceCarHulls[meLocalPlayerIndex].GetLength() == 0 )
        {
            return;
        }
        luRaceCarHull = maaRaceCarHulls[meLocalPlayerIndex][0];
    }
    else
    {
        // ARTIST 0x82722614–0x82722624 selects the recorded player hull.
        luRaceCarHull = mTrafficEntitySerialiser.GetStaticLayout()->muLocalPlayerHull;
    }

    if ( luRaceCarHull != KU_INVALID_HULL )
    {
        const Hull* lpHull = GetHull( luRaceCarHull );
        CGS_ASSERT_AT( lpHull != 0, "lpHull" , KAC_ARTIST_ASSERT_SOURCE, 8287);            // baked .cpp line 8287

        mStreamer.AddVehiclesToTargetList( lpHull->muNumVehicleAssets,
                                           lpHull->mauVehicleAssets );
    }
}

// ============================================================================
// SECTION 2 -- the console-inlined lookups the spawn ladder uses.
// ============================================================================





void TrafficEntityModule::UpdateDensity(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    mfTrafficAmountScale = mfGameModeDensityScale;

    if (!mbAllowDivergentBehaviour && mfGameModeDensityScale > 0.0f)
    {
        // DWARF :8209 / :8210 locals. ARTIST 0x82716370..0x827163B0: (MIN - MAX) first, then the
        // proportion, then one fmadds onto MAX: rwmath fpu::Lerp(MAX, MIN, t).
        const f32 lfNumActiveHulls = static_cast<f32>(mActiveHulls.GetLength());
        const f32 lfActiveHullProportion = (lfNumActiveHulls - KF_DENSITY_MIN_ACTIVE_HULLS)
                                         / (KF_DENSITY_MAX_ACTIVE_HULLS - KF_DENSITY_MIN_ACTIVE_HULLS);
        mfTrafficAmountScale = rw::math::fpu::Lerp(KF_DENSITY_MAX_TRAFFIC_DENSITY, KF_DENSITY_MIN_TRAFFIC_DENSITY,
                                                   lfActiveHullProportion);
    }
}

// ============================================================================
// SECTION 6 -- filling a hull.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::FillNewHull  @ 0x82743600
//
//   lpHull = GetHull(luHull);
//   if (mfTrafficAmountScale == 0.0f) return;        ; 0x82743634 vs flt_82001CC0 == 0.0f
//   ---- DRIVING HALF (REAL, 0x82743640..0x827439F8) : per section, lay cars at even
//        distance spacing and carry the leftover fractional car to the next section ----
//   ---- PARKED HALF (REAL, 0x82743A74..0x82743B60) ----
//   for (i = 0; i < lpHull->muNumStaticTraffic; ++i)
//   {
//       lpRec = &lpHull->mpaStaticTrafficVehicles[i];          ; base + 80*i
//       if ((mRand.RandomUInt() % 100 + 1) > lpRec->mExistsAtAllChance)   continue;  ; +0x42
//       if ((lpRec->muFlags & 2) != 0 && !mbPlayingShowtimeMode)          continue;  ; +0x43
//       if (!mbAllowDivergentBehaviour) { if (lpRec->muFlags & 1) continue; }
//       else { ...proximity cull vs *(this + 0x728C0)... }
//       StaticVehicles_Generate(PickVehicleToSpawn(lpRec->mFlowTypeID), luHull, i);  ; +0x40
//   }
//
// The `muFlags` byte at +0x43 is ship-only (it postdates the earlier record) and the retail binary tests
// only these two bits, so no enumerator is invented for them.
// ----------------------------------------------------------------------------
void TrafficEntityModule::FillNewHull(u32 luHullIndex)
{
    const Hull* lpHull = GetHull(luHullIndex);

    if (mfTrafficAmountScale == 0.0f)
    {
        return;
    }

    // A random fraction of a car to start with, so a hull does not emit its whole row in lockstep.
    f32 lfVehiclesToSpawn = mRand.RandomFloat() * 0.99f;   // 0x820224B0
    for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
    {
        const Section*     lpSection  = lpHull->GetSection(luSection);
        const SectionFlow* lpFlowData = lpHull->GetFlowData(luSection);
        if (lpFlowData->muVehiclesPerMinute == 0)
        {
            continue;
        }

        const f32 lfNumSegments = static_cast<f32>(lpSection->GetNumSegments());
        const f32 lfTimeToDrive = lpSection->mfLength / lpSection->mfSpeed;
        const f32 lfVehiclesPerMinute = CalcModifiedDensity(lpFlowData->muVehiclesPerMinute);
        CGS_ASSERT_AT(lfVehiclesPerMinute > 0.0f, "lfVehiclesPerMinute > 0.0f", CGS_ARTIST_FILE, 8644);
        const f32 lfSecondsPerVehicle = KF_SECONDS_PER_MINUTE / lfVehiclesPerMinute;

        // The fraction left over from one section goes into the next.
        lfVehiclesToSpawn += lfTimeToDrive / lfSecondsPerVehicle;
        const f32 lfVehiclesLeftToSpawn = lfVehiclesToSpawn - rw::math::fpu::Floor(lfVehiclesToSpawn);
        lfVehiclesToSpawn = rw::math::fpu::Floor(lfVehiclesToSpawn);

        const f32 lfDistancePerParam = lpSection->mfLength / lfVehiclesToSpawn;
        const f32 lfMaxParamJitter   = lfDistancePerParam * KF_FILL_RANDOM_JITTER_AMOUNT;
        f32 lfParamAlong = lpSection->CalcParamFromStartParamAndDistanceAlongSection(
                               0.0f, lfDistancePerParam * lfVehiclesLeftToSpawn, lpHull->GetRungLengthsForSection(luSection));

        u32 luVehiclesToSpawn = static_cast<u32>(lfVehiclesToSpawn);
        while (luVehiclesToSpawn > 0)
        {
            const f32 lfParamJitter   = mRand.RandomFloat() * lfMaxParamJitter;
            const f32 lfJitteredParam = lpSection->CalcParamFromStartParamAndDistanceAlongSection(
                                            lfParamAlong, lfParamJitter, lpHull->GetRungLengthsForSection(luSection));

            const u16 luVehicleType = PickVehicleToSpawn(lpFlowData->muFlowTypeId);
            GenerateNewVehicle(luVehicleType, luHullIndex, luSection, lfJitteredParam);
            --luVehiclesToSpawn;

            lfParamAlong = lpSection->CalcParamFromStartParamAndDistanceAlongSection(
                               lfParamAlong, lfDistancePerParam, lpHull->GetRungLengthsForSection(luSection));
        }

        lfVehiclesToSpawn = lfVehiclesLeftToSpawn;
    }

    for (u8 luStaticVehicle = 0; luStaticVehicle < lpHull->muNumStaticTraffic; ++luStaticVehicle)
    {
        const StaticTrafficVehicle* lpNewStaticVehicle = lpHull->GetStaticVehicle(luStaticVehicle);

        if (mRand.RandomInt(1, 100) > lpNewStaticVehicle->mExistsAtAllChance)
        {
            continue;
        }
        if ((lpNewStaticVehicle->muFlags & 2) != 0 && !mbPlayingShowtimeMode)
        {
            continue;
        }
        if (!mbAllowDivergentBehaviour && (lpNewStaticVehicle->muFlags & 1) != 0)
        {
            continue;
        }
        if (mbAllowDivergentBehaviour
            && rw::math::vpu::MagnitudeSquared(lpNewStaticVehicle->mTransform.Pos() - GetBehaviourCentre())
                   < KF_MIN_STATIC_SPAWNING_DISTANCE_SQ)
        {
            continue;
        }

        const u8 luVehicleType = PickVehicleToSpawn(lpNewStaticVehicle->mFlowTypeID);
        StaticVehicles_Generate(luVehicleType, static_cast<u16>(luHullIndex), luStaticVehicle);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CalcTimeToNextGeneration  @ 0x82721B08
//
// Seconds until this section emits its next car. The reference multiplies the section rate by a
// time-of-day GlobalTrafficDensity variable; the ship does not -- 0x82721B80 reads
// mfTrafficAmountScale and nothing else.
// ----------------------------------------------------------------------------
f32 TrafficEntityModule::CalcModifiedDensity(u32 luVehiclesPerMinute) const
{
    if (luVehiclesPerMinute == 0 || mfTrafficAmountScale <= 0.0f)
    {
        return 0.0f;
    }

    f32 lfVehiclesPerMinute = static_cast<f32>(luVehiclesPerMinute);
    f32 lfMinDensity        = rw::math::fpu::Min(lfVehiclesPerMinute, KF_MIN_SCALED_DENSITY);
    f32 lfDensity           = rw::math::fpu::Max(mfTrafficAmountScale * lfVehiclesPerMinute, lfMinDensity);
    return lfDensity;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SpawnNewTraffic  @ 0x82748A40   (.cpp 8378)
//
//   assert(IsDecisionFrame());
//   if (NeedToTakeActionAgainstJunctionFUP()) return;   ; the predicate is INLINED at
//                                                       ; 0x82748A90..0x82748AF8, byte for
//                                                       ; byte the committed
//                                                       ; NeedToTakeActionAgainstJunctionFUP
//   for (i = 0; i < lrNewActiveHulls.GetLength(); ++i)  FillNewHull(lrNewActiveHulls[i]);
//   ---- GENERATOR HALF (REAL, 0x82748BB0..) : tick mafTimesTillNextGeneration, emit ----
// ----------------------------------------------------------------------------
void TrafficEntityModule::SpawnNewTraffic(ActiveHullSet* lpNewHulls)
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 8378);

    if (NeedToTakeActionAgainstJunctionFUP())
    {
        return;
    }

    for (u32 luNewHull = 0; luNewHull < lpNewHulls->GetLength(); ++luNewHull)
    {
        FillNewHull(lpNewHulls->GetItem(luNewHull));
    }

    // Each generator counts down by the decision-frame interval. On expiry the overshoot is turned back into a
    // distance along the lane (speed * overshoot), the car is placed there, and the emission is skipped when the
    // first param already on that section is closer than two seconds of lane speed.
    for (u32 luGenerator = 0; luGenerator < muNumGenerators; ++luGenerator)
    {
        mafTimesTillNextGeneration[luGenerator] -= mfSimTimeSinceLastDecision;
        if (mafTimesTillNextGeneration[luGenerator] <= 0.0f)
        {
            const u32 luHull    = maGenerators[luGenerator].muHull;
            const u32 luSection = maGenerators[luGenerator].muSection;

            const Hull*        lpHull     = GetHull(luHull);
            const SectionFlow* lpFlowData = lpHull->GetFlowData(luSection);
            const Section*     lpSection  = lpHull->GetSection(luSection);

            const u16 luVehicleType = PickVehicleToSpawn(lpFlowData->muFlowTypeId);

            const f32 lfDistAlong  = -(mafTimesTillNextGeneration[luGenerator] * lpSection->mfSpeed);
            const f32 lfParamAlong = lpSection->CalcParamFromStartParamAndDistanceAlongSection(
                                         0.0f, lfDistAlong, lpHull->GetRungLengthsForSection(luSection));

            const u32 luNextParam = FindFirstParamOnSection(luHull, luSection);
            bool lbSpawn = true;
            if (luNextParam != KU_INVALID_PARAM)
            {
                const Param* lpNextParam = GetParam(luNextParam);
                f32 lfNextParamDistAlong = lpSection->CalcDistanceAlongSection(
                                               lpNextParam->GetParamAlong(), lpNextParam->muCurrentSegment,
                                               lpHull->GetRungLengthsForSection(luSection));
                lfNextParamDistAlong -= lpNextParam->mfBackDist;
                const f32 lfMinSpawnDistance = lpSection->mfSpeed * KF_PARAM_MIN_SPAWN_TIME;
                if ((lfNextParamDistAlong - lfDistAlong) < lfMinSpawnDistance)
                {
                    lbSpawn = false;
                }
            }

            if (lbSpawn)
            {
                GenerateNewVehicle(luVehicleType, luHull, luSection, lfParamAlong);
            }

            mafTimesTillNextGeneration[luGenerator] += CalcTimeToNextGeneration(luHull, luSection);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SpawnShowtimeTraffic  @ 0x82743038   (.cpp 8468 / 8469 / 8508)
//
// The showtime top-up. Structure, per the asm:
//
//   assert(IsDecisionFrame());                              ; .cpp 8468
//   assert(IsPlayingShowtimeGameMode());                    ; .cpp 8469
//   if (!mbAllowDivergentBehaviour) return;                 ; 0x827430B8, +0x717E7
//   mfTimeSinceLastShowtimeSpawn += mfSimTimeSinceLastDecision;  ; +0x71838 += +0x713F8
//   if (mfTimeSinceLastShowtimeSpawn <= 2.0f) return;
//
// ⚠️ The accumulator advances by mfSimTimeSinceLastDecision (+0x713F8), the 0.1 s decision
// period -- NOT by mfSimTimeStep, which is the next slot along at +0x713FC. This function
// only ever runs on a decision frame, so a frame-step accumulator would under-count by 5x.
//   mfTimeSinceLastShowtimeSpawn = 0.0f;
//   for each hull in mActiveHulls: for each of its sections: top up to the showtime rate
//
// ⚠️ THE THIRD GATE IS mbAllowDivergentBehaviour (+0x717E7), NOT a second showtime flag.
// EnterStartingUpState @0x827080C8 is its only writer and ResetEventData seeds it true, so
// offline (mbAllowDivergentBehaviour = !mbIsOnlineGameMode || mbPlayingShowtimeMode) it is
// always true and the gate is transparent; online it is what stops an unsynchronised
// client minting cars of its own.
//
// ⚠️ THE CARRY IS ASYMMETRIC AND THAT IS THE CONSOLE'S OWN SHAPE. lfCarry lives in f31.
// The compiler puts floorf(lfVehiclesToSpawn) in that same register for the division, and
// `fmr f31, f30` -- the assignment that makes the carry the FRACTION -- sits at 0x827435B0,
// i.e. INSIDE the arm the `ble` at 0x827433B0 skips. So a section that is already full
// enough carries floorf(total) into the next section, not the fraction. FillNewHull
// @0x82743600 does the same computation with the assignment unconditional. Reproduced as
// found; do not "tidy" it.
// ----------------------------------------------------------------------------
void TrafficEntityModule::SpawnShowtimeTraffic()
{
    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 8468);
    CGS_ASSERT_AT(IsPlayingShowtimeGameMode(), "IsPlayingShowtimeGameMode()", CGS_ARTIST_FILE, 8469);

    if (!mbAllowDivergentBehaviour)
    {
        return;
    }

    mfTimeSinceLastShowtimeSpawn += mfSimTimeSinceLastDecision;
    if (!(mfTimeSinceLastShowtimeSpawn > KF_SHOWTIME_SPAWN_CHECK_FREQUENCY))
    {
        return;
    }
    mfTimeSinceLastShowtimeSpawn = 0.0f;

    for (u32 luActiveHull = 0; luActiveHull < mActiveHulls.GetLength(); ++luActiveHull)
    {
        const u32   luHullIndex = mActiveHulls[luActiveHull];
        const Hull* lpHull      = GetHull(luHullIndex);

        f32 lfVehiclesToSpawn = 0.0f;
        for (u32 luSectionIndex = 0; luSectionIndex < lpHull->muNumSections; ++luSectionIndex)
        {
            const SectionFlow* lpFlowData = lpHull->GetFlowData(luSectionIndex);
            const Section*     lpSection  = lpHull->GetSection(luSectionIndex);
            if (lpFlowData->muVehiclesPerMinute == 0)
            {
                continue;
            }

            // Every section takes showtime's own rate, whatever its flow says.
            const f32 lfNumSegments       = static_cast<f32>(lpSection->GetNumSegments());
            const f32 lfTimeToDrive       = lpSection->mfLength / lpSection->mfSpeed;
            const f32 lfVehiclesPerMinute = mfShowtimeTrafficDensityScale * KF_SHOWTIME_TRAFFIC_DENSITY;
            CGS_ASSERT_AT(lfVehiclesPerMinute > 0.0f, "lfVehiclesPerMinute > 0.0f", CGS_ARTIST_FILE, 8508);
            const f32 lfSecondsPerVehicle = KF_SECONDS_PER_MINUTE / lfVehiclesPerMinute;

            // The fraction left over from one section goes into the next.
            lfVehiclesToSpawn += lfTimeToDrive / lfSecondsPerVehicle;
            const f32 lfVehiclesLeftToSpawn = lfVehiclesToSpawn - rw::math::fpu::Floor(lfVehiclesToSpawn);
            lfVehiclesToSpawn = rw::math::fpu::Floor(lfVehiclesToSpawn);
            u32 luVehiclesToSpawn = static_cast<u32>(lfVehiclesToSpawn);

            const u32 luExistingVehicles = CountParamsOnSection(luHullIndex, luSectionIndex);
            if (luVehiclesToSpawn > luExistingVehicles)
            {
                const f32 lfParamPerVehicle = lfNumSegments / lfVehiclesToSpawn;
                const f32 lfMaxParamJitter  = lfParamPerVehicle * KF_SHOWTIME_RANDOM_JITTER_AMOUNT;
                f32 lfParamAlong = lfParamPerVehicle * lfVehiclesLeftToSpawn;

                for (; luVehiclesToSpawn > 0; --luVehiclesToSpawn)
                {
                    // The console draws the jitter and then does not use it (0x827433CC..0x82743414): the car is put at lfParamAlong.
                    // The locals are DWARF's (:8335, :8336, :8409); the word 0x820BA8B8 has no other reader.
                    const f32 lfParamJitter   = mRand.RandomFloat() * lfMaxParamJitter;
                    const f32 lfJitteredParam = lfParamAlong + lfParamJitter;

                    const bool lbTooClose = IsParamTooClose(luHullIndex, luSectionIndex, lfParamAlong);
                    if (!lbTooClose)
                    {
                        Vector3  lStartPos;
                        Vector3  lSpawnDirUnitVector;
                        lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lfParamAlong,
                                                           static_cast<u32>(lfParamAlong), lStartPos);
                        const Vector3  lSpawnDir = lStartPos - mCameraLastFrame.GetTransform().Pos();
                        const VecFloat lfCameraDistance =
                            rw::math::vpu::NormalizeReturnMagnitude(lSpawnDir, lSpawnDirUnitVector);

                        // Not next to the camera and not out of reach; ahead of it only from further away.
                        bool lbShouldSpawn = true;
                        if (lfCameraDistance < KF_SHOWTIME_SPAWN_MIN_CAMERA_DISTANCE
                            || lfCameraDistance > KF_SHOWTIME_SPAWN_MAX_CAMERA_DISTANCE)
                        {
                            lbShouldSpawn = false;
                        }
                        if (lbShouldSpawn)
                        {
                            const VecFloat lfCosAngle =
                                rw::math::vpu::Dot(mCameraLastFrame.GetTransform().At(), lSpawnDirUnitVector);
                            if ((lfCosAngle >= KF_SHOWTIME_SPAWN_MAX_COS_ANGLE
                                 && lfCameraDistance < KF_SHOWTIME_SPAWN_MIN_CAMERA_DIST_AHEAD)
                                || lfCosAngle <= KF_SHOWTIME_SPAWN_MIN_COS_ANGLE)
                            {
                                lbShouldSpawn = false;
                            }
                        }
                        if (lbShouldSpawn)
                        {
                            const u16 luVehicleType = PickVehicleToSpawn(lpFlowData->muFlowTypeId);
                            GenerateNewVehicle(luVehicleType, luHullIndex, luSectionIndex, lfParamAlong);
                        }
                    }

                    lfParamAlong += lfParamPerVehicle;
                }

                lfVehiclesToSpawn = lfVehiclesLeftToSpawn;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_Generate  @ 0x82722680   (.cpp 8748 / 8764)
//
//   if (mFreeStaticParamStack.IsEmpty())  return;         ; the `if (v5[50])` length test
//   luSlot = mFreeStaticParamStack.Peek(); Pop();
//   assert(!maStaticTrafficParams[luSlot].IsAlive())      ; "Static param N was still alive..."
//   maStaticTrafficParams[luSlot].Initialise(luVehicleType, luHull, luIndexOnHull);
//   if (!mbAllowDivergentBehaviour && GetStaticVehicle(luSlot)->IsAlive())
//   {   // ONLINE: the vehicle outlived its param -- divorce the pair instead of asserting
//       param.SetZombie(); param.SetDivorced();
//   }
//   else assert(!GetStaticVehicle(luSlot)->IsAlive())     ; "Static vehicle N was still alive..."
//
// (The console's `if (X || !alive) {assert-arm} else {divorce-arm}` is the same predicate
// written the other way round; de-Morganed here into the source form it came from.)
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_Generate(u8 luVehicleType, u16 luHull, u8 luIndexOnHull)
{
    if (!mFreeStaticParamStack.IsEmpty())
    {
        u16 luStaticParam = mFreeStaticParamStack.Peek();
        mFreeStaticParamStack.Pop();

        StaticTrafficParam* lpNewParam = &maStaticTrafficParams[luStaticParam];
        CGS_ASSERT_STREAM_AT(!lpNewParam->IsAlive(),
                             "Static param " << luStaticParam << " was still alive when we tried to regenerate it", CGS_ARTIST_FILE, 8748);
        lpNewParam->Initialise(luVehicleType, luHull, luIndexOnHull);

        if (!mbAllowDivergentBehaviour && GetStaticVehicle(luStaticParam)->IsAlive())
        {
            if (GetStaticVehicle(luStaticParam)->IsAlive())
            {
                lpNewParam->SetZombie();
                lpNewParam->SetDivorced();
            }
        }
        else
        {
            CGS_ASSERT_STREAM_AT(!GetStaticVehicle(luStaticParam)->IsAlive(),
                                 "Static vehicle " << GetVehicleIndexFromStaticIndex(luStaticParam) << " was still alive when its param was reallocated",
                                 CGS_ARTIST_FILE, 8764);
        }
    }
}

// ============================================================================
// SECTION 4 -- the static (parked) vehicle sub-system.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_UpdatePurgatory  @ 0x827228A8
//
// Walks mStaticParamPurgatoryList (Array<PurgatoryInfo,199> @ +255500, live count @ +256296)
// and ticks each record's countdown down; a record that reaches zero hands its slot back to
// mFreeStaticParamStack (Stack<u8,199> @ +256300) and is erased.
//   assert(!maStaticTrafficParams[lInfo.muIndex].IsAlive())   ; .cpp 8790
//   assert(lInfo.muIndex <= 0xff)                             ; .cpp 8791
// The console decrements IN PLACE (`*(result+1) = v5`), so the stored countdown really is
// mutated, not just tested -- reproduced by taking the element by reference.
// The `--v2` before `++v2` around Erase is Hex-Rays' spelling of "re-test this index after
// an unordered erase", de-optimised back into the loop's own index handling.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_UpdatePurgatory()
{
    // ARTIST's for-loop: the decrement-and-test, then on expiry the two asserts (.cpp:8790/8791,
    // li r5 at 0x82722984/0x827229A8), the push, Erase and the cursor step back
    // (`addi -1` then the loop's `addi +1` at 0x827229DC/0x827229E0).
    for (u32 luIndex = 0; luIndex < mStaticParamPurgatoryList.GetLength(); ++luIndex)
    {
        PurgatoryInfo& lrInfo = mStaticParamPurgatoryList.GetItem(luIndex);

        --lrInfo.muDecisionFramesLeft;
        if (lrInfo.muDecisionFramesLeft == 0)
        {
            CGS_ASSERT_AT(!maStaticTrafficParams[lrInfo.muIndex].IsAlive(),
                       "!maStaticTrafficParams[lInfo.muIndex].IsAlive()", CGS_ARTIST_FILE, 8790);
            CGS_ASSERT_AT(lrInfo.muIndex <= 0xFFu, "lInfo.muIndex <= 0xff", CGS_ARTIST_FILE, 8791);

            const u8 luFreedSlot = static_cast<u8>(lrInfo.muIndex);
            mFreeStaticParamStack.Push(luFreedSlot);

            mStaticParamPurgatoryList.Erase(luIndex);
            --luIndex;
        }
    }
}

// ----------------------------------------------------------------------------
// BrnTrafficEntityModule.cpp:390 (DWARF dump of this file, file scope, internal linkage):
// `const rw::math::vpu::Vector4 kfRestartTrafficMisc_SkipIfMinDistSq_SkipStaticIfMinDistSq_ZW`.
// The .bss vector at 0x8300CF70, filled by the CRT initializer 0x82C66E98 from the pooled
// floats 6400.0 (0x8209D730), 900.0 (0x8200D5F8) and 0.0 twice (0x82001CC0): lane X (the moving
// traffic's minimum squared distance to a race car, UpdateVehicles_CreateNewVehicles), lane Y
// (the parked traffic's, here).
// ----------------------------------------------------------------------------
// (the vector now sits with the file's other namespace-scope constants at the top of this file, DWARF order.)

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_CreateNewVehicles  @ 0x827229F0
// The parked-car maker. An earlier revision calls it StaticVehicles_MakeAliveTheDeadOnesWithAliveParams
// and has no race-car proximity rejection; the ship renamed it and added that rejection, and
// the shape below is the ship's.
//
// The locals are DWARF's (_compile/BrnTrafficUnity.cpp, BrnTrafficEntityModule.cpp:8692..8762):
// lRaceCarPositions, lpActiveRaceCarOutputInterface, leActiveRaceCarIndex, lpRaceCarState,
// lRaceCarPos, luStaticDataIdx, lpStaticParam, lpStaticVehicle, lpVehicleTypeUpdate,
// lpVehicleTypeRuntime, lTransform, lbSkipVehicle, luRaceCar, lfDiff, luVehicle, lpAxles,
// lVehicleTransform. ARTIST 0x827229F0: the first block (only when mbDontCreateStaticVehicles
// NearAnyPlayers && !mbAllowDivergentBehaviour) collects the position of every active race car,
// the per-vehicle block rejects a parked car whose spawn point (the record's position lowered
// by its own up axis) lies within sqrt(900) m of one: SetZombie + SetDivorced.
//
// ARGUMENT MAP FROM THE PROLOGUE, NOT HEX-RAYS (0x82722E50..0x82722ED8). Hex-Rays renders the
// 7th argument as literal 0; the asm builds `&mpaVehicleTypesUpdate[type]` (TrafficData +0x30,
// element stride 20), a real pointer to the VehicleTypeUpdateData whose mfWheelRadius
// VehicleAxles::SetFromVehicleTransform reads. Passing the zero null-dereferences on the first
// parked car. The register that looks like the 4th argument (r6) is the PPC float-arg GPR skip
// slot for f1.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_CreateNewVehicles(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    if (mbWaitingForStreaming)
    {
        return;
    }

    CgsContainers::Array<Vector3, 8> lRaceCarPositions;
    lRaceCarPositions.Construct();

    if (mbDontCreateStaticVehiclesNearAnyPlayers && !mbAllowDivergentBehaviour)
    {
        const BrnTrafficIO::InputBuffer_PreScene::ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface =
            lpInput->GetActiveRaceCarOutputInterface();
        CGS_ASSERT_AT(lpActiveRaceCarOutputInterface != 0, "lpActiveRaceCarOutputInterface", CGS_ARTIST_FILE, 8825);   // ARTIST 0x82722A78

        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             ++leActiveRaceCarIndex)
        {
            if (lpActiveRaceCarOutputInterface->IsRaceCarActive(leActiveRaceCarIndex))
            {
                const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                    lpActiveRaceCarOutputInterface->GetRaceCarState(leActiveRaceCarIndex);
                Vector3 lRaceCarPos = lpRaceCarState->mTransform.wAxis;   // lvx128 +0x220 (0x82722AC8)
                lRaceCarPositions.Append(lRaceCarPos);
            }
        }
    }

    for (u32 luStaticDataIdx = 0; luStaticDataIdx < KU_MAX_STATIC_TRAFFIC; ++luStaticDataIdx)
    {
        StaticTrafficParam* lpStaticParam = &maStaticTrafficParams[luStaticDataIdx];

        if (lpStaticParam->IsAlive() && !lpStaticParam->IsZombie())
        {
            Vehicle* lpStaticVehicle = GetStaticVehicle(luStaticDataIdx);

            if (!lpStaticVehicle->IsAlive())
            {
                const VehicleTypeUpdateData* lpVehicleTypeUpdate =
                    &mpData->mpaVehicleTypesUpdate[lpStaticParam->GetVehicleType()];
                const VehicleTypeRuntime* lpVehicleTypeRuntime =
                    GetVehicleTypeRuntime(lpStaticParam->GetVehicleType());

                // THE ONE-METRE DROP. The authored StaticTrafficVehicle records sit deliberately one
                // metre high: across the 583 shipped records with a WORLDCOL surface beneath them,
                // recordY - groundY is +1.026 m median (p25 +1.014, p75 +1.049). The car model's origin
                // is its wheel-contact plane, so the record must come down by one unit of its OWN up
                // axis before it becomes a render transform, and this line is what does it. Drop it and
                // every parked car hangs in the air.
                //
                // The console does it at 0x82722CD4..0x82722D20: `vsubfp v0, v13, v0` with v13 the
                // wAxis row and v0 still holding the yAxis row, storing the difference over the raw
                // wAxis (DWARF: Matrix44Affine copy, operator-, Matrix44Affine::SetW). The yAxis is a
                // unit up vector, which is why the correction is one metre and why it follows the car's
                // tilt on a banked road rather than being a world-Y constant.
                Matrix44Affine lTransform =
                    GetHull(lpStaticParam->GetHull())->GetStaticVehicle(lpStaticParam->GetIndexInHull())->mTransform;
                lTransform.wAxis = lTransform.wAxis - lTransform.yAxis;

                if (mbDontCreateStaticVehiclesNearAnyPlayers && !mbAllowDivergentBehaviour)
                {
                    bool lbSkipVehicle = false;
                    for (u32 luRaceCar = 0; luRaceCar < lRaceCarPositions.GetLength(); ++luRaceCar)
                    {
                        const Vector3 lfDiff = lTransform.wAxis - lRaceCarPositions[luRaceCar];
                        if (rw::math::vpu::MagnitudeSquared(lfDiff)
                            < kfRestartTrafficMisc_SkipIfMinDistSq_SkipStaticIfMinDistSq_ZW.GetY())
                        {
                            lbSkipVehicle = true;
                            break;
                        }
                    }

                    if (lbSkipVehicle)
                    {
                        lpStaticParam->SetZombie();
                        lpStaticParam->SetDivorced();
                        continue;
                    }
                }

                const u32 luVehicle = GetVehicleIndexFromStaticIndex(luStaticDataIdx);
                VehicleAxles* lpAxles = GetVehicleAxles(luVehicle);

                // DO NOT ADD A `- 1.0f` HERE. The console's expansion at 0x82722E7C..0x82722ED4 (read
                // the [1,2) ring slot, refill it, step the LCG, then `fsubs f1, f0, f31` with f31 ==
                // 1.0f) IS CgsNumeric::Random::RandomFloat(), whose committed body already ends on that
                // subtraction and returns [0,1). Subtracting again hands InitialiseAsStatic a negative
                // mfRandomVal, which nothing asserts on: consumers treat it as a 0..1 phase, so a
                // [-1,0) value silently inverts wheel rotation and headlight phase on every parked car.
                Matrix44Affine lVehicleTransform;
                lpStaticVehicle->InitialiseAsStatic(lpAxles,
                                                    lVehicleTransform,
                                                    mEffectRand.RandomFloat(),
                                                    lpStaticParam->GetVehicleType(),
                                                    lpVehicleTypeRuntime,
                                                    lpVehicleTypeUpdate,
                                                    lTransform,
                                                    luVehicle,
                                                    mVehicleSoaData);

                // New parked vehicle in a reused slot.
                SetVehicleTransform(luVehicle, lVehicleTransform);
            }
        }
    }

    mbDontCreateStaticVehiclesNearAnyPlayers = false;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_UpdateStaticParams  @ 0x82722F28
//
//   StaticVehicles_UpdatePurgatory();
//   for (luParam = 0; luParam < KU_MAX_STATIC_TRAFFIC; ++luParam)
//       if (param.IsAlive() && param.ShouldBeRemoved())  StaticVehicles_KillParam(luParam);
//       else                                             StaticVehicles_RemoveDeadParam(luParam);
//
// The console walks `this + 254307` (== &maStaticTrafficParams[0].mxFlags) at a 6-byte
// stride and tests bits 0x01 / 0x10, which are E_FLAG_ALIVE / E_FLAG_SHOULD_BE_REMOVED.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_UpdateStaticParams()
{
    StaticVehicles_UpdatePurgatory();

    for (u32 luParam = 0; luParam < KU_MAX_STATIC_TRAFFIC; ++luParam)
    {
        const StaticTrafficParam& lrParam = maStaticTrafficParams[luParam];
        if (lrParam.IsAlive() && lrParam.ShouldBeRemoved())
        {
            StaticVehicles_KillParam(luParam);
        }
        else
        {
            StaticVehicles_RemoveDeadParam(luParam);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_UpdateVehicles  @ 0x82722F98
//
//   StaticVehicles_CreateNewVehicles(lpInput);
//   for (luVehicle = KU_STATIC_TRAFFIC_OFFSET; luVehicle < KU_TRAILER_TRAFFIC_OFFSET; ++luVehicle)
//       if (mVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle)
//           && mVehicleSoaData.<4th set>.IsBitSet(luVehicle))
//           vehicle->UpdateEffects(..., (s32)(mfSimTimeStep * 5000.0f), &mEffectRand, mfSimTimeStep);
//
// The loop bounds are the console's literals: it starts at 400 and runs while `< 0x257`
// (== 599 == KU_TRAILER_TRAFFIC_OFFSET), i.e. the 199 static slots exactly.
//
// SIGNATURE: it takes lpInput and forwards it, despite IDA typing @0x82722F98 as
// one-argument. That is a Hex-Rays artefact of a pass-through: the prologue saves only r3 and
// never writes r4, so whatever r4 held on entry flows into StaticVehicles_CreateNewVehicles'
// second parameter. UpdateDecisionFrame @0x8274E508 does `mr r4, r30` (r30 == lpInput) right
// before the `bl`, and the DWARF spells it out at BrnTrafficEntityModule.h:1839. Passing a
// literal 0 here is inert only while the race-car proximity arm stays gated.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_UpdateVehicles(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    StaticVehicles_CreateNewVehicles(lpInput);

    // The bulb-warmth delta is hoisted out of the loop by the console (0x82722FE8).
    const s32 liBulbWarmthDelta = static_cast<s32>(mfSimTimeStep * KF_BULB_WARMTH_DELTA_PER_SECOND);

    // The second set is mVehicleSoaData + 240 == mPhysicalVehicles (mVehicleSoaData is at
    // module +164560 and each FastBitArray<601> is 80 bytes).
    for (u32 luVehicle = KU_STATIC_TRAFFIC_OFFSET;
         luVehicle < KU_TRAILER_TRAFFIC_OFFSET;
         ++luVehicle)
    {
        if (!mVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle)
            || !mVehicleSoaData.mPhysicalVehicles.IsBitSet(luVehicle))
        {
            continue;
        }

        GetVehicle(luVehicle)->UpdateEffects(mfSimTimeStep, liBulbWarmthDelta, &mEffectRand);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateNewVehicle  @ 0x82736528
//
// PARAMETER ORDER is the console's prologue, which is the reference's and NOT the keystone header's
// parameter NAMES: 0x82736548 r4 = luVehicleTypeId, 0x82736550 r5 = luHullIndex, 0x82736558
// r6 = luSectionIndex, f1 = lfParamAlong. All four declared types are identical, so the
// declaration binds; only the names in BrnTrafficEntityModule.h (not this cluster's file) read
// in the wrong order.
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateNewVehicle(u32 luVehicleTypeId,
                                             u32 luHullIndex,
                                             u32 luSectionIndex,
                                             f32 lfParamAlong)
{
    CGS_ASSERT_AT(luVehicleTypeId < mpData->muNumVehicleTypes,
               "luVehicleTypeId < mpData->muNumVehicleTypes", CGS_ARTIST_FILE, 8979);
    CGS_ASSERT_AT(lfParamAlong >= 0.0f, "lfParamAlong >= 0.0f", CGS_ARTIST_FILE, 8980);
    CGS_ASSERT_AT(lfParamAlong < static_cast<f32>(GetHull(luHullIndex)->GetSection(luSectionIndex)->muNumRungs),
               "lfParamAlong < (float32_t)GetHull( luHullIndex )->GetSection( luSectionIndex )->muNumRungs", CGS_ARTIST_FILE, 8981);

    const Hull* lpHull = GetHull(luHullIndex);
    const Section* lpSection = lpHull->GetSection(luSectionIndex);

    if (miDEBUGOverrideVehicleToSpawn >= 0)
    {
        luVehicleTypeId = static_cast<u32>(miDEBUGOverrideVehicleToSpawn);
    }

    if (mbAtStartLineSoProtectRaceCarsFromTraffic && mbAllowDivergentBehaviour)
    {
        Vector3 lStartPos;
        lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lfParamAlong, static_cast<u32>(lfParamAlong), lStartPos);

        // 0x8273669C reads the divergent-behaviour flag again; the camera position is the module's +0x728C0.
        if (mbAllowDivergentBehaviour &&
            rw::math::vpu::MagnitudeSquared(lStartPos - mCameraLastFrame.GetTransform().Pos()) < KF_MIN_SPAWNING_DISTANCE_SQ)
        {
            return;
        }
    }

    u32 luParam = TryAllocateParamId();
    if (luParam != KU_INVALID_PARAM)
    {
        CGS_ASSERT_STREAM_AT(!maParams[luParam].IsAlive(), "Recycled param " << luParam << " which was still alive", CGS_ARTIST_FILE, 9025);

        Param* lpNewParam = GetParam(luParam);
        f32 lfRandomVal = mRand.RandomFloat();
        const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[luVehicleTypeId];
        const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(luVehicleTypeId);
        const VehicleTraits* lpVehicleTraits = mpData->GetVehicleTraitsForVehicleType(luVehicleTypeId);

        lpNewParam->Initialise(luHullIndex,
                               luSectionIndex,
                               lfParamAlong,
                               lfRandomVal,
                               luVehicleTypeId,
                               lpHull,
                               lpVehicleType,
                               lpVehicleTypeRuntime,
                               lpVehicleTraits,
                               luParam,
                               mParamSoaData);

        {
            Vector3 lParamPos;
            Vector3 lParamDir;
            Vector3 lParamRight;
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfParamAlong, lpNewParam->muCurrentSegment,
                                                lParamPos, lParamDir, lParamRight);

            ParamTransform* lpTransform = GetParamTransform(luParam);
            lpTransform->Initialise(lParamPos, lParamDir, lParamRight, lpNewParam->mfSpeed);
        }

        if (!mbAllowDivergentBehaviour)
        {
            if (GetVehicle(luParam)->IsAlive())
            {
                lpNewParam->SetZombie(luParam, mParamSoaData);
                lpNewParam->SetDivorced();
            }
        }
        else
        {
            CGS_ASSERT_STREAM_AT(!GetVehicle(luParam)->IsAlive(),
                                 "Vehicle " << luParam << " was still alive when its param was reallocated", CGS_ARTIST_FILE, 9072);
        }
    }
}

// ============================================================================
// SECTION 2 -- birth of one driving vehicle.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::TryAllocateParamId  @ 0x82723370
//
// Ledger files this under CgsStack.h; it is a real TrafficEntityModule member.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::TryAllocateParamId()
{
    if (!mFreeParams.IsEmpty())
    {
        const u32 luFreeParam = mFreeParams.Peek();

        // ARTIST 0x82723430..0x82723474: the streamed message is "Param " << luFreeParam << " was alive
        // when it was allocated" (literals 0x8202C448 / 0x820BDD74, operator<<(u32) 0x821F0EC8), line 0x2387.
        CGS_ASSERT_STREAM_AT(!GetParam(luFreeParam)->IsAlive(),
                             "Param " << luFreeParam << " was alive when it was allocated",
                             KAC_ARTIST_ASSERT_SOURCE, 9095);

        mFreeParams.Pop();
        return luFreeParam;
    }

    ++miDEBUGOverBudgetness;            // 0x827234A4, this + 0x727C4
    return KU_INVALID_PARAM;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateVehicles_CreateNewVehicles  @ 0x8273A308  PARTIAL  (.cpp 13477)
//
// Every param that is alive, not a zombie, and has no live vehicle
// becomes a standard Vehicle. If its type enables a trailer and the module's one full-index
// trailer slot is available, the same pass also creates the trailer. The candidate set is three
// FastBitArray terms, not a linear scan (0x8273A468..0x8273A52C):
// mAliveParams & ~mZombieParams & ~mAliveVehicles.
//
// Cab RNG draws remain ordered: draw 1 is the across-lane offset, draw 2 is the cab's
// mfRandomVal. If a trailer is created, the third draw follows trailer-flow type selection and
// supplies the trailer's mfRandomVal. Keep all three in their console order.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::TryAllocateTrailerId()
{
    // DWARF (_compile/BrnTrafficUnity.cpp): Stack<uint16_t,1>::IsEmpty guards a block holding
    // `uint32_t luFreeTrailer` (:9000) and the streamed assert (:9001); ARTIST 0x827234FC inlines
    // IsEmpty (CgsStack.h:177) and branches to the invalid return at the end.
    if (!mFreeTrailerStack.IsEmpty())
    {
        // Reset seeds this one-entry stack with the full vehicle index KU_TRAILER_TRAFFIC_OFFSET
        // (599 on the X360), not the trailer's relative index 0.
        u32 luFreeTrailer = mFreeTrailerStack.Peek();

        CGS_ASSERT_STREAM_AT(GetVehicleSpecies(luFreeTrailer) == Vehicle::E_SPECIES_TRAILER,
                             "Invalid vehicle id in free trailer list: " << luFreeTrailer,
                             KAC_ARTIST_ASSERT_SOURCE, 9127);
        CGS_ASSERT_AT(!GetVehicle(luFreeTrailer)->IsAlive(),
                      "!GetVehicle( luFreeTrailer )->IsAlive()", KAC_ARTIST_ASSERT_SOURCE, 9131);

        mFreeTrailerStack.Pop();
        return luFreeTrailer;
    }

    return KU_INVALID_VEHICLE;
}

// ============================================================================
// SECTION 5 -- picking what to spawn.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::PickVehicleToSpawn  @ 0x827235F8   (.cpp 9152 / 9163)
//
//   assert(luFlowTypeId < mpData->muNumFlowTypes);
//   if (miDEBUGFlowtypeOverride >= 0 && (u32)miDEBUGFlowtypeOverride < mpData->muNumFlowTypes)
//       luFlowTypeId = miDEBUGFlowtypeOverride;
//   lpFlowType = mpData->mpapFlowTypes[luFlowTypeId];
//   assert(lpFlowType->muNumVehicleTypes > 0);
//   luRoll = (u8)(mRand.RandomUInt());            ; srdi r11,seed,32 ; clrlwi r29, r11, 24
//   for (i = 0; i < lpFlowType->muNumVehicleTypes; ++i)
//       if (luRoll <= lpFlowType->mpauCumulativeProb[i]) -> PICK i
//   if (nothing picked) { assert("Invalid flow type <id>"); return 0; }   ; li r3,0 -- a
//                                                                        ; LITERAL 0, not
//                                                                        ; mpauVehicleTypeIds[0]
//   luType = (u8)lpFlowType->mpauVehicleTypeIds[i];
//   lpType = &mpData->mpaVehicleTypes[luType];
//   ok = true;
//   if (lpType->muVehicleClass == E_VEHICLECLASS_BUS || == E_VEHICLECLASS_BIGRIG)
//       if ((mRand.RandomUInt() % 100 + 1) > miBigVehicleAmount)  ok = false;
//   if (mbPlayingShowtimeMode)
//       ok = (mpData->mpaVehicleAssets[lpType->muAssetId].GetVehicleId()
//             != KU_SHOWTIME_EXCLUDED_VEHICLE_ASSET_ID);
//   return ok ? luType : (u8)lpFlowType->mpauVehicleTypeIds[0];
//
// The showtime comparand is a full 64-bit load (`ldx r11, mpaVehicleAssets, assetId*8` then
// `cmpld`), not "the dword at +4"; that reading is a big-endian artefact, since on this host
// the low half of a u64 lives at +0. Done by value through VehicleAsset::GetVehicleId(), which
// is width- and endian-correct on both.
//
// The 8-bit roll is attested: `clrlwi r29, r11, 24` truncates the LCG's high word to a byte,
// which is what makes it comparable against the 0..255 cumulative-probability table.
// ----------------------------------------------------------------------------
u8 TrafficEntityModule::PickVehicleToSpawn(u32 luFlowTypeId)
{
    CGS_ASSERT_AT(luFlowTypeId < mpData->muNumFlowTypes, "luFlowTypeId < mpData->muNumFlowTypes", CGS_ARTIST_FILE, 9152);

    if (miDEBUGFlowtypeOverride >= 0
        && static_cast<u32>(miDEBUGFlowtypeOverride) < mpData->muNumFlowTypes)
    {
        luFlowTypeId = static_cast<u32>(miDEBUGFlowtypeOverride);
    }

    const FlowType* lpFlowType = mpData->mpapFlowTypes[luFlowTypeId];
    CGS_ASSERT_AT(lpFlowType->muNumVehicleTypes > 0, "lpFlowType->muNumVehicleTypes > 0", CGS_ARTIST_FILE, 9163);

    u32 luRand = static_cast<u8>(mRand.RandomUInt());

    for (u8 luVehicleType = 0; luVehicleType < lpFlowType->muNumVehicleTypes; ++luVehicleType)
    {
        if (luRand <= lpFlowType->mpauCumulativeProb[luVehicleType])
        {
            bool lbAcceptVehicle = true;
            u8   luVehicleTypeId = static_cast<u8>(lpFlowType->mpauVehicleTypeIds[luVehicleType]);

            const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[luVehicleTypeId];

            if (lpVehicleType->muVehicleClass == E_VEHICLECLASS_BUS
                || lpVehicleType->muVehicleClass == E_VEHICLECLASS_BIGRIG)
            {
                s32 liBigVehicleRand = mRand.RandomInt(1, KU_PERCENTAGE_ROLL_MODULUS);
                if (liBigVehicleRand > miBigVehicleAmount)
                {
                    lbAcceptVehicle = false;
                }
            }

            if (mbPlayingShowtimeMode)
            {
                // 0x827238A0..0x827238B0 accepts every id but TUSRV01's, and overrides the big-vehicle roll.
                CgsID lTypeId   = mpData->mpaVehicleAssets[lpVehicleType->muAssetId].GetVehicleId();
                lbAcceptVehicle = lTypeId != KU_SHOWTIME_EXCLUDED_VEHICLE_ASSET_ID;
            }

            if (lbAcceptVehicle)
            {
                return luVehicleTypeId;
            }
            return static_cast<u8>(lpFlowType->mpauVehicleTypeIds[0]);
        }
    }

    CGS_FAIL_STREAM_AT("Invalid flow type " << luFlowTypeId << " (rand was " << luRand
                       << ", num vtypes is " << lpFlowType->muNumVehicleTypes
                       << ", last cumul. prob was " << lpFlowType->mpauCumulativeProb[lpFlowType->muNumVehicleTypes - 1],
                       CGS_ARTIST_FILE, 9209);
    return 0;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FindFirstParamOnSection  (DWARF .cpp:9097, local lpHullRuntime :9099). ARTIST keeps no copy:
// SpawnNewTraffic inlines it (0x82748D48..0x82748D60).
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindFirstParamOnSection(u32 luHull, u32 luSection) const
{
    const HullRuntime* lpHullRuntime = GetHullRuntime(luHull);
    return lpHullRuntime->GetFirstParamInSection(luSection);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FindNextParam  @0x82723A48  (.cpp 9247 / 9253)
//
// The first argument is the HULL index (it goes straight into GetHullRuntime); the header
// spells it luParam, which is a stale name.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindNextParam(u32 luHull, u32 luSection, f32 lfParamAlong) const
{
    const u32 luStartingParam = GetHullRuntime(luHull)->GetFirstParamInSection(luSection);
    if (luStartingParam != KU_INVALID_PARAM)
    {
        CGS_ASSERT_STREAM_AT(luStartingParam < KU_MAX_PARAMS, "Out of range param in list: " << luStartingParam, KAC_ARTIST_ASSERT_SOURCE, 9247);

        const u32 luNextParamId = FindNextParamRelative(luStartingParam, lfParamAlong);
        if (luNextParamId != KU_INVALID_PARAM)
        {
            CGS_ASSERT_STREAM_AT(luNextParamId < KU_MAX_PARAMS, "Out of range param in list: " << luNextParamId, KAC_ARTIST_ASSERT_SOURCE, 9253);
            return luNextParamId;
        }
    }
    return luStartingParam;
}

    // DWARF :1602 (BrnTrafficUnity.cpp:18527, .cpp 9146). Every X360 caller inlines it to the
    // list node's muPrevParam.
    u32 TrafficEntityModule::GetParamBehind(u32 luParam) const
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        return maParamListNodes[luParam].muPrevParam;
    }

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_HandleLaneChanges  @0x82725880  (.cpp 12321..12323)
//
// Carries out a queued E_TYPE_CHANGE_LANE plan once the param reaches the rung it was booked
// for. The carry-out is a re-parameterisation, not a manoeuvre: Neighbour::ConvertOurParameterToTheirs
// maps the param onto the adjacent lane's parameter space and the param is SNAPPED there in one frame,
// with its stop line and both neighbour links invalidated. The console therefore only does it at 50 m
// or more from the local player, and only inside the player's forward 45-degree cone
// (kfParam_MinLaneChangeDist_MinCosOncomingAngle_Z_W, DWARF BrnTrafficTweakConstants.h:245).
//
// DWARF's _compile entry (BrnTrafficEntityModule.cpp:12199..:12293) names the locals used below: lpParam and lpPlan,
// lDiff / lDir / lfDist / lfDot for the guard, and the new-section block; ARTIST reads the one plan slot into r23
// and re-reads it through that register (0x82725998 `lbz r11,0(r23)`, 0x82725AC8 `lbz r30,4(r23)`).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_HandleLaneChanges(u32 luParam,
                                                         const Hull* lpHull,
                                                         const Section** lppSection)
{
    CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_FILE, 12321);
    CGS_ASSERT_AT(lppSection != 0, "lppSection", CGS_ARTIST_FILE, 12322);
    CGS_ASSERT_AT(*lppSection != 0, "*lppSection", CGS_ARTIST_FILE, 12323);

    // GetParam's range assert is the header's (h:2350, 0x8272592C); GetParamPlan is the out-of-line call 0x82707D70.
    Param* lpParam = GetParam(luParam);
    ParamPlan* lpPlan = GetParamPlan(luParam, 0);

    if (lpPlan->muType == ParamPlan::E_TYPE_CHANGE_LANE)
    {
        const u32 luRungToCarryOut = lpPlan->mChangeLaneData.muRungToCarryOut;
        if (luRungToCarryOut > lpParam->muCurrentSegment)
        {
            return;   // not there yet
        }
        if (luRungToCarryOut < lpParam->muCurrentSegment)
        {
            EatParamsNextPlan(luParam);   // missed it -- drop the plan
        }
    }

    if (lpPlan->muType != ParamPlan::E_TYPE_CHANGE_LANE ||
        lpParam->miBehaviour != Param::KI_BEHAVIOUR_NORMAL)   // 0x827259A4 `lbz 0x1B ; cmplwi 6`
    {
        return;
    }

    // ---- THE LOCAL-PLAYER PLACEMENT GUARD, 0x827259B0..0x82725AB4 -------------------------
    if (mbAllowDivergentBehaviour &&                                    // 0x827259B8 +0x717E7
        meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)          // 0x827259CC +0x713F0
    {
        // 0x827259EC / 0x827259F0: GetDeterministicParamPos (DWARF h:2449, ARTIST's one out-of-line copy 0x82714258).
        const Vector3 lDiff = GetDeterministicParamPos(luParam) - mLocalPlayerPosition;   // +0x713D0
        Vector3 lDir;

        // 0x82725A34..0x82725A68: vmsum3fp + vrsqrtefp with two Newton-Raphson steps (NormalizeReturnMagnitude).
        const VecFloat lfDist = rw::math::vpu::NormalizeReturnMagnitude(lDiff, lDir);

        if (lfDist < kfParam_MinLaneChangeDist_MinCosOncomingAngle_Z_W[0])   // 0x82725A28..0x82725A68 lane 0
        {
            return;   // 0x82725A78 -- too close; the snap would be visible
        }

        // 0x82725A7C..0x82725AB4. The unit direction player -> param against the player's facing.
        const VecFloat lfDot = rw::math::vpu::Dot(mLocalPlayerDirection,   // +0x713E0
                                                  lDir);
        if (lfDot < kfParam_MinLaneChangeDist_MinCosOncomingAngle_Z_W[1])   // 0x82725A90..0x82725AA4 lane 1
        {
            return;   // 0x82725AB4 -- behind or beside the player
        }
    }

    // ---- THE CARRY-OUT, 0x82725AB8..0x82725C9C (DWARF :12246..:12293) ----------------------
    u32 luNewSection = lpPlan->mChangeLaneData.muNewSection;                // plan +4, 0x82725AB8
    const Section* lpNewSection = lpHull->GetSection(luNewSection);         // 0x82725AC4

    // 0x82725AD0 / 0x82725ADC: the neighbour record maps our parameter onto the adjacent lane's own parameter space.
    const Neighbour* lpNeighbour = lpHull->GetNeighbour(lpPlan->mChangeLaneData.muNeighbourData);
    f32 lfParamAlongNewSection = lpNeighbour->ConvertOurParameterToTheirs(lpParam->GetParamAlong());

    // 0x82725AFC `fctidz ; stfiwx`: the SEGMENT argument is the truncated parameter.
    u32 luSegmentAlongNewSection = static_cast<u32>(lfParamAlongNewSection);
    f32 lfDistAlongNewSection = lpNewSection->CalcDistanceAlongSection(
        lfParamAlongNewSection, luSegmentAlongNewSection, lpHull->GetRungLengthsForSection(luNewSection));

    // 0x82725B34: the nearest param already in the target lane at that distance.
    u32 luNextParamOnNewLane = FindNextParam(lpParam->muHullIndex, luNewSection, lfParamAlongNewSection);
    if (luNextParamOnNewLane != KU_INVALID_PARAM)
    {
        const Param* lpNextParamOnNewLane = GetParam(luNextParamOnNewLane);

        // 0x82725B54..0x82725BAC: a param that is not in this hull and section any more does not bound us;
        // the section's own length does (0x82725BA8 `lfs 0x28`).
        f32 lfDistToNextParam;
        if (lpNextParamOnNewLane->muHullIndex == lpParam->muHullIndex &&
            lpNextParamOnNewLane->muSectionIndex == luNewSection)
        {
            f32 lfNextParamDistAlong = lpNewSection->CalcDistanceAlongSection(
                lpNextParamOnNewLane->GetParamAlong(), lpNextParamOnNewLane->muCurrentSegment,
                lpHull->GetRungLengthsForSection(luNewSection));
            lfDistToNextParam = lfNextParamDistAlong - lfDistAlongNewSection;
        }
        else
        {
            lfDistToNextParam = lpNewSection->mfLength - lfDistAlongNewSection;
        }

        if (lfDistToNextParam < KF_PARAM_MIN_DIST_AHEAD_FOR_LANE_CHANGE)   // 0x82725BB8 15.0f (0x820BA2A8)
        {
            return;   // 0x82725BC0
        }

        // 0x82725BC4..0x82725C40: and the car behind the gap has to be far enough back.
        u32 luPrevParamOnNewLane = GetParamBehind(luNextParamOnNewLane);
        if (luPrevParamOnNewLane != KU_INVALID_PARAM)
        {
            const Param* lpPrevParamOnNewLane = GetParam(luPrevParamOnNewLane);
            f32 lfDistToPrevParam;
            if (lpPrevParamOnNewLane->muHullIndex == lpParam->muHullIndex &&
                lpPrevParamOnNewLane->muSectionIndex == luNewSection)
            {
                f32 lfPrevParamDistAlong = lpNewSection->CalcDistanceAlongSection(
                    lpPrevParamOnNewLane->GetParamAlong(), lpPrevParamOnNewLane->muCurrentSegment,
                    lpHull->GetRungLengthsForSection(luNewSection));
                lfDistToPrevParam = lfPrevParamDistAlong - lfDistAlongNewSection;
                if (lfDistToPrevParam < KF_PARAM_MIN_DIST_BEHIND_FOR_LANE_CHANGE)   // 0x82725C38 20.0f (0x820BA7E4)
                {
                    return;
                }
            }
        }
    }

    // 0x82725C44..0x82725C9C: the swap itself.
    *lppSection = lpNewSection;                                             // `stw r29, 0(r21)`
    lpParam->SetParamAlong(lfParamAlongNewSection);
    lpParam->muSectionIndex = lpPlan->mChangeLaneData.muNewSection;         // 0x82725C54 `lbz r11,4(r23) ; stb 2(r31)`
    lpParam->SetChangedSection();
    lpParam->PushHistory(lpParam->muCurrentSegment + lpNewSection->muRungOffset, lpParam->muHullIndex);

    // 0x82725C80..0x82725C98: the stop line and both neighbour links belong to the OLD lane.
    lpParam->muNextStopLineIndex = KU_INVALID_STOPLINE;                     // `li r10,0xff ; stb 0x18(r31)`
    lpParam->mauNeighbourData[E_LEFT] = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);    // `sth 0x44(r31)`
    lpParam->mauNeighbourData[E_RIGHT] = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);   // `sth 0x46(r31)`

    EatParamsNextPlan(luParam);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FindNextParamRelative  @0x82708400  (.cpp 9290..9313)
//
// Walks the section's ordered param list from luCurrParam to the neighbour that straddles
// lfParamAlong. Ties break on the param index, which is what keeps the walk deterministic.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindNextParamRelative(u32 luStartParamIndex, f32 lfParamAlong) const
{
    CGS_ASSERT_STREAM_AT(luStartParamIndex < KU_MAX_PARAMS, "Out of range param in list: " << luStartParamIndex, CGS_ARTIST_FILE, 9290);

    u32 luCurrParam = luStartParamIndex;
    if (luCurrParam != KU_INVALID_PARAM)
    {
    const ParamListNode* lpNode = &maParamListNodes[luCurrParam];
    f32 lfNodeParamAlong = lpNode->mfParamAlong;

    if (lfNodeParamAlong > lfParamAlong)
    {
        u32 luPrevParam = lpNode->muPrevParam;
        while (luPrevParam != KU_INVALID_PARAM)
        {
            CGS_ASSERT_STREAM_AT(luPrevParam < KU_MAX_PARAMS, "Out of range param in list: " << luPrevParam, CGS_ARTIST_FILE, 9311);

            const ParamListNode* lpPrevNode = &maParamListNodes[luPrevParam];
            f32 lfPrevNodeParamAlong = lpPrevNode->mfParamAlong;

            CGS_ASSERT_AT(lpPrevNode->muNextParam == luCurrParam, "lpPrevNode->muNextParam == luCurrParam", CGS_ARTIST_FILE, 9316);
            CGS_ASSERT_AT(lfPrevNodeParamAlong <= lfNodeParamAlong, "lfPrevNodeParamAlong <= lfNodeParamAlong", CGS_ARTIST_FILE, 9317);

            if (lfParamAlong > lfPrevNodeParamAlong ||
                (lfParamAlong == lfPrevNodeParamAlong && luCurrParam > luPrevParam))
            {
                break;
            }

            luCurrParam      = luPrevParam;
            lpNode           = lpPrevNode;
            lfNodeParamAlong = lfPrevNodeParamAlong;
            luPrevParam      = lpNode->muPrevParam;
        }
        return luCurrParam;
    }
    else
    {
        u32 luNextParam = lpNode->muNextParam;
        while (luNextParam != KU_INVALID_PARAM)
        {
            CGS_ASSERT_STREAM_AT(luNextParam < KU_MAX_PARAMS, "Out of range param in list: " << luNextParam, CGS_ARTIST_FILE, 9345);

            const ParamListNode* lpNextNode = &maParamListNodes[luNextParam];
            f32 lfNextNodeParamAlong = lpNextNode->mfParamAlong;

            CGS_ASSERT_AT(lpNextNode->muPrevParam == luCurrParam, "lpNextNode->muPrevParam == luCurrParam", CGS_ARTIST_FILE, 9350);
            CGS_ASSERT_AT(lfNextNodeParamAlong >= lfNodeParamAlong, "lfNextNodeParamAlong >= lfNodeParamAlong", CGS_ARTIST_FILE, 9351);

            if (lfNextNodeParamAlong > lfParamAlong ||
                (lfParamAlong == lfNextNodeParamAlong && luNextParam > luCurrParam))
            {
                luCurrParam = luNextParam;
                break;
            }

            luCurrParam      = luNextParam;
            lpNode           = lpNextNode;
            lfNodeParamAlong = lfNextNodeParamAlong;
            luNextParam      = lpNode->muNextParam;
        }
    }
    return luCurrParam;
    }
    return KU_INVALID_PARAM;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FindFirstParamAfterPos  @0x82723B80  (.cpp 9262..9273)
//
// First param on the section whose remaining distance to the end of the lane is below
// lfDistanceFromEndOfLane, with that remaining distance written back. DWARF's locals: lpHullRuntime, luParam, lpHull,
// lpSection, and per param lpNode and lfParamDistFromEnd; its calls name Section::CalcDistanceFromEndOfSection and
// Hull::GetRungLengthsForSection.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindFirstParamAfterPos(u32 luHull, u32 luSection,
                                                f32 lfDistanceFromEndOfLane,
                                                f32* lpfOutParamDistFromEndOfLane) const
{
    CGS_ASSERT_AT(lfDistanceFromEndOfLane >= 0.0f, "lfDistanceFromEndOfLane >= 0.0f", CGS_ARTIST_FILE, 9385);

    const HullRuntime* lpHullRuntime = GetHullRuntimeSafe(luHull);
    if (lpHullRuntime == 0)
    {
        return KU_INVALID_PARAM;
    }

    u32 luParam = lpHullRuntime->GetFirstParamInSection(luSection);

    const Hull*    lpHull    = GetHull(luHull);
    const Section* lpSection = lpHull->GetSection(luSection);

    while (luParam != KU_INVALID_PARAM)
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H, 2619);

        const ParamListNode* lpNode = &maParamListNodes[luParam];

        const f32 lfParamDistFromEnd =
            lpSection->CalcDistanceFromEndOfSection(lpNode->mfParamAlong,
                                                    static_cast<u32>(lpNode->mfParamAlong),
                                                    lpHull->GetRungLengthsForSection(luSection));

        if (lfParamDistFromEnd < lfDistanceFromEndOfLane)
        {
            *lpfOutParamDistFromEndOfLane = lfParamDistFromEnd;
            return luParam;
        }

        luParam = lpNode->muNextParam;
    }

    return KU_INVALID_PARAM;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CountParamsOnSection  @ 0x82723D10   (.cpp 9435 / 9436)
//
// Walk the section's ordered param list and count it. The two asserts are the list's
// standing integrity pair: an out-of-range link, and a cycle (the counter can never
// legitimately reach the pool size).
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::CountParamsOnSection(u32 luHull, u32 luSection) const
{
    u32 luParamCount = 0;

    // 0x82723D2C/0x82723D34: GetHullRuntime(luHull)->GetFirstParamInSection(luSection).
    u32 luParamIndex = GetHullRuntime(luHull)->GetFirstParamInSection(luSection);

    while (luParamIndex != KU_INVALID_PARAM)
    {
        CGS_ASSERT_STREAM_AT(luParamIndex < KU_MAX_PARAMS, "Out of range param in list: " << luParamIndex, KAC_ARTIST_ASSERT_SOURCE, 9435);
        CGS_ASSERT_STREAM_AT(luParamCount < KU_MAX_PARAMS, "Param Loop!", KAC_ARTIST_ASSERT_SOURCE, 9436);

        ++luParamCount;

        // 0x82723E7C: `(luParam + 0x6CD0) * 8` indexed off `this` is maParamListNodes
        // (stride 8) and its leading u16 is muNextParam.
        const ParamListNode* lpNode = &maParamListNodes[luParamIndex];
        luParamIndex = lpNode->muNextParam;
    }

    return luParamCount;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::EatParamsNextPlan  @0x827087D0  (BrnTrafficParam.h 1092)
//
// Pops plan slot 0, shuffles slot 1 down, empties the tail slot and asks for a fresh plan.
// ----------------------------------------------------------------------------
void TrafficEntityModule::EatParamsNextPlan(u32 luParam)
{
    // DWARF .cpp:9333 / :9334 locals; GetParam and Param::SetNeedsNewPlan inlined.
    u32 luPlan;
    Param* lpParam = GetParam(luParam);

    // The slot copy runs `luPlan + 1 < KU_PARAM_NUM_PLANS` (ARTIST keeps the counted loop: its index
    // register starts at luPlan + 1 == 1, 0x82708818, and tests `cmplwi 2` at 0x8270883C).
    for (luPlan = 0; luPlan + 1 < KU_PARAM_NUM_PLANS; luPlan++)
    {
        lpParam->maPlans[luPlan] = lpParam->maPlans[luPlan + 1];
    }
    lpParam->maPlans[KU_PARAM_NUM_PLANS - 1].muType = ParamPlan::E_TYPE_NONE;
    lpParam->SetNeedsNewPlan();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateJunctions  @ 0x82723EA0  (DWARF h:1617; locals .cpp 9358..9376 / 9399..9400;
// crash parity FX-TRAFFICLIGHTS, 2026-09-25)
//
// THE TRAFFIC-LIGHT CYCLE. UpdateDecisionFrame calls it on every decision frame (0x8274E5EC: every 5 or 6 sim
// frames, 0.1 s), after the spawn legs and before UpdateParams. Every junction of every active hull runs its
// phase timer down; when it runs out the junction moves to its next phase, which sets each of its lights' stop
// lines red or not (the traffic reads them in DoesParamNeedToStopForStopline @0x827249F8) and changes the lights
// themselves (AMBER on the way to red, GREEN at once). Then the hull's lights run their AMBER down
// (TrafficLightManager::UpdateHull). Before this body the PC called nothing here: no phase ever changed, so no
// stop line was ever red outside an event start, and free-roam traffic never stopped at a junction.
//
//   0x82723ED4..0x82723F10  lfTimeSinceLastDecision = mfDEBUGTrafficLightTimeMultiplier (+0x727D0, Construct's
//                           1.0f) * mfSimTimeSinceLastDecision (+0x713F8)            fmuls f30, f0, f13 (rule 4)
//   0x82723FD4..0x82724060  every active hull (mActiveHulls +0x3EA08: GetLength's :227, operator[]'s :274 / :275)
//   0x8272406C..0x827240B0  lpHull = GetHull(luHull), inlined (the .h 2229 bound, mpData->mpapHulls[luHull])
//   0x827240B8              lpHullRuntime = GetHullRuntime(luHull)                   bl 0x8271D930
//   0x827240C0..0x82724104  GetJunctionStateChangeTimes (h:170) / GetJunctionCurrentStates (h:178), inlined
//   0x82724108..0x8272412C  the .cpp 9519 tripwire "lpauJunctionStates". The PS3 build also asserts
//                           "lpafChangeTimes" the line before; the X360 compiler dropped that test, the pointer
//                           having been dereferenced by the mbPrepared read at +0x492. Kept: it cannot fire.
//   every junction (lbz +2 muNumJunctions; its change time is lpHullRuntime + 4 * luJunction):
//     0x82724154..0x82724194  the event-start hold: while mbEnsureTrafficLightDelay (+0x717E2, set by
//                             HandlePrepareForModeAction for an event that clears the traffic) the event's
//                             trigger junction -- hull == (mTrafficLightTriggerId >> 8) & 0xFFFF (extrwi 16,8),
//                             junction == lpHull->mpaLightTriggerJunctionLookup[mTrafficLightTriggerId & 0xFF]
//                             -- is skipped: its timer does not run, the lights UpdateEventStarts set stay put.
//                             (The flag test is `cmplwi 1 ; bne`: the same as the bool for the 0 / 1 it holds.)
//     0x8272419C..0x827241B0  lpafChangeTimes[j] -= lfTimeSinceLastDecision (fsubs, rule 4) ; fcmpu vs 0.0f ;
//                             bgt -> the next junction. A NaN falls through and changes the phase; the
//                             `> 0.0f -> continue` below keeps that polarity.
//     0x827241B4..0x827241F4  luNewState = (lpauJunctionStates[j] + 1) % GetNumStates() (divw / mullw / subf,
//                             clrlwi 24) ; stbx
//     0x827241F8..0x82724248  GetTimeInState(luNewState), inlined (the h:165 tripwire), FUSED into the
//                             accumulate: fmadds f0, f13 (tenths), f29 (0.1f flt_82004014), f0 (time) (rule 3)
//     0x8272424C..0x82724444  every light (GetLight's h:181, IsLightRed's h:193 / h:194 == lbLightIsRed):
//                               every stop line: GetHullRuntimeSafe(mauStopLineHulls[s]), inlined (the .h 2288
//                               bound) ; not NULL -> SetStoplineRed(mauStopLineIds[s], lbLightIsRed)
//                               (bl 0x82706630)
//                               every light instance: mTrafficLightManager.ChangeLightState(
//                               mauTrafficLightIds[l], lbLightIsRed) (bl 0x827518E0)
//   0x827244A0..0x827244B0  mTrafficLightManager.UpdateHull(lpHull, mfSimTimeSinceLastDecision) (bl 0x827517F8):
//                           the light instances run on the UNSCALED decision time (lfs f1, 0(r16))
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateJunctions()
{
    const f32 lfTimeSinceLastDecision = mfDEBUGTrafficLightTimeMultiplier * mfSimTimeSinceLastDecision;

    for (u32 luActiveHullIndex = 0; luActiveHullIndex < mActiveHulls.GetLength(); ++luActiveHullIndex)
    {
        const u32 luHull = mActiveHulls[luActiveHullIndex];
        const Hull* const lpHull = GetHull(luHull);
        HullRuntime* const lpHullRuntime = GetHullRuntime(luHull);

        f32* const lpafChangeTimes    = lpHullRuntime->GetJunctionStateChangeTimes();
        u8* const  lpauJunctionStates = lpHullRuntime->GetJunctionCurrentStates();
        CGS_ASSERT(lpafChangeTimes != NULL, "lpafChangeTimes");                   // PS3 .cpp 9392 (see above)
        CGS_ASSERT_AT(lpauJunctionStates != NULL, "lpauJunctionStates", CGS_ARTIST_FILE, 9519);             // .cpp 9519

        for (u32 luJunction = 0; luJunction < lpHull->muNumJunctions; ++luJunction)
        {
            if (luHull == mTrafficLightTriggerId.GetHull())
            {
                u32 luLightTrigger   = mTrafficLightTriggerId.GetLightTriggerIndex();
                u8  lu8JunctionIndex = lpHull->mpaLightTriggerJunctionLookup[luLightTrigger];
                if (mbEnsureTrafficLightDelay == true && luJunction == lu8JunctionIndex)
                {
                    continue;
                }
            }

            lpafChangeTimes[luJunction] -= lfTimeSinceLastDecision;
            if (lpafChangeTimes[luJunction] > 0.0f)
            {
                continue;
            }

            const JunctionLogicBox* const lpJunction = &lpHull->mpaJunctions[luJunction];
            const u8 luNewState =
                static_cast<u8>((lpauJunctionStates[luJunction] + 1) % lpJunction->GetNumStates());
            lpauJunctionStates[luJunction] = luNewState;
            // ARTIST 82724244 fuses the inlined duration with this accumulation.
            lpafChangeTimes[luJunction] += lpJunction->GetTimeInState(luNewState);

            for (u32 luLight = 0; luLight < lpJunction->GetNumLights(); ++luLight)
            {
                const TrafficLightController* const lpLight = lpJunction->GetLight(luLight);
                const bool lbLightIsRed = lpJunction->IsLightRed(luNewState, luLight);

                for (u32 luStopLine = 0; luStopLine < lpLight->muNumStopLines; ++luStopLine)
                {
                    const u32 luStopLineHull  = lpLight->mauStopLineHulls[luStopLine];
                    const u32 luStopLineIndex = lpLight->mauStopLineIds[luStopLine];
                    HullRuntime* const lpStopLineHullRuntime = GetHullRuntimeSafe(luStopLineHull);
                    if (lpStopLineHullRuntime != NULL)
                    {
                        lpStopLineHullRuntime->SetStoplineRed(luStopLineIndex, lbLightIsRed);
                    }
                }

                for (u32 luTrafficLight = 0; luTrafficLight < lpLight->muNumTrafficLights; ++luTrafficLight)
                {
                    const u32 luTrafficLightInstance = lpLight->mauTrafficLightIds[luTrafficLight];
                    mTrafficLightManager.ChangeLightState(luTrafficLightInstance, lbLightIsRed);
                }
            }
        }

        mTrafficLightManager.UpdateHull(lpHull, mfSimTimeSinceLastDecision);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateEventStarts  @ 0x82743B80  (DWARF h:1620, .cpp 9477..9534; crash parity
// FX-NETCRASH, 2026-09-25)
//
// Called by PostPhysicsUpdate every frame (0x8274EE8C..0x8274EE90), right before
// GenerateNetworkUpdateEvents. An event whose game mode clears the traffic
// (HandlePrepareForModeAction stores mbNeedToSetUpLightsForEventStart = mbGameModeClearsTraffic and the
// mode's mTrafficLightTriggerId) sets up the lights at its start line ONCE, as soon as the trigger's hull is
// active: every stop line of the junction's lights goes red and every light of it is changed to red. Online,
// the traffic on each participant's grid slot is cleared first.
//
//   0x82743B90..0x82743BA0  lbz +0x717E4 (mbNeedToSetUpLightsForEventStart) ; beq -> return
//   0x82743BA4..0x82743BDC  lbzx +0x717E3 (mbGameModeClearsTraffic) ; bne -> else the .cpp 9600 (0x2580)
//                           tripwire "mbGameModeClearsTraffic"
//   0x82743BE0..0x82743C3C  LightTriggerId::IsValid, inlined: (id & 0x00FFFF00) != 0x00FFFF00 &&
//                           (id & 0xFF) != 0xFF (+0x717D4) ; else the .cpp 9601 tripwire
//                           "mTrafficLightTriggerId.IsValid()"
//   0x82743C40..0x82743C64  luHull = LightTriggerId::GetHull == (id >> 8) & 0xFFFF (rlwinm 24,16,31) ;
//                           IsHullActive == mActiveHulls.Contains (bl 0x8271A888 on +0x3EA08) ;
//                           not active -> return (and keep trying next frame)
//   0x82743C68..0x82743C6C  stb 0 -> +0x717E4: the set-up happens once
//   0x82743C70..0x82743D5C  !mbAllowDivergentBehaviour (lbzx +0x717E7 ; bne skips it) -- online only:
//                           per participant (+0x717D0 muNumberOfParticipantsInCurrentEvent) the .cpp 9617
//                           tripwire "IsValid( maEventGridStartPositions[luParticipant] )" (vcmpeqfp.
//                           self-compare of x, y, z) and KillAllTrafficInCylinder(
//                           maEventGridStartPositions[luParticipant] (+0x71750, stride 0x10),
//                           flt_820BA5E8 = 30.0f, flt_820BA5E4 = 10.0f, true)
//   0x82743D60..0x82743FD8  lpHull = GetHull(luHull) ; for every junction (lbz +2 muNumJunctions, lwz +0x2C
//                           mpaJunctions, stride 0x120) and every light of it (lbz +0x35 muNumLights ;
//                           GetLight's BrnJunctionLogicBox.h:181 bound assert, +0x44 + 0x18 * luLight ;
//                           the .cpp 9641 (0x25A9) tripwire "lpLight != NULL"):
//                             every stop line (+0x16 muNumStopLines): GetHullRuntimeSafe(
//                             mauStopLineHulls[luStopLine]) inlined (the mpData instance assert and the
//                             .h 2288 "luHull < (mpData->muNumHulls)" bound, mauHullRuntimeDataIndices
//                             +0x3EB30, 0xFF == none) -> SetStoplineRed(mauStopLineIds[luStopLine], true)
//                             (bl 0x82706630) when the hull has a runtime;
//                             every light (+0x17 muNumTrafficLights): mTrafficLightManager.ChangeLightState(
//                             mauTrafficLightIds[luTrafficLight], true) (bl 0x827518E0, r5 = 1)
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateEventStarts()
{
    if (!mbNeedToSetUpLightsForEventStart)
    {
        return;
    }

    CGS_ASSERT_AT(mbGameModeClearsTraffic, "mbGameModeClearsTraffic", KAC_ARTIST_ASSERT_SOURCE, 9600);                         // .cpp 9600

    // LightTriggerId::IsValid / ::GetHull, inlined: the hull is the id's middle 16 bits and the id is
    // invalid when those are all ones or its low byte is (HandlePrepareForModeAction's test, 0x82748550).
    CGS_ASSERT_AT(mTrafficLightTriggerId.IsValid(), "mTrafficLightTriggerId.IsValid()", CGS_ARTIST_FILE, 9601);   // .cpp 9601
    const u32 luHull = mTrafficLightTriggerId.GetHull();

    if (!IsHullActive(luHull))
    {
        return;
    }

    mbNeedToSetUpLightsForEventStart = false;

    if (!mbAllowDivergentBehaviour)
    {
        for (u32 luParticipant = 0; luParticipant < muNumberOfParticipantsInCurrentEvent; ++luParticipant)
        {
            CGS_ASSERT_AT(rw::math::vpu::IsValid(maEventGridStartPositions[luParticipant]),
                       "IsValid( maEventGridStartPositions[luParticipant] )", CGS_ARTIST_FILE, 9617);               // .cpp 9617
            KillAllTrafficInCylinder(maEventGridStartPositions[luParticipant], KF_START_GAME_MODE_KILL_RADIUS,
                                     KF_RESET_ON_TRACK_KILL_HALFHEIGHT, true);
        }
    }

    const Hull* const lpHull = GetHull(luHull);
    for (u32 luJunction = 0; luJunction < lpHull->muNumJunctions; ++luJunction)
    {
        const JunctionLogicBox* const lpJunction = &lpHull->mpaJunctions[luJunction];
        const bool lbChangeToRed = true;
        for (u32 luLight = 0; luLight < lpJunction->GetNumLights(); ++luLight)
        {
            const TrafficLightController* const lpLight = lpJunction->GetLight(luLight);
            CGS_ASSERT_AT(lpLight != NULL, "lpLight != NULL", CGS_ARTIST_FILE, 9641);                                   // .cpp 9641

            for (u32 luStopLine = 0; luStopLine < lpLight->muNumStopLines; ++luStopLine)
            {
                const u32 luStopLineHull = lpLight->mauStopLineHulls[luStopLine];
                HullRuntime* const lpStopLineHullRuntime = GetHullRuntimeSafe(luStopLineHull);
                if (lpStopLineHullRuntime != NULL)
                {
                    const u32 luStopLineIndex = lpLight->mauStopLineIds[luStopLine];
                    lpStopLineHullRuntime->SetStoplineRed(luStopLineIndex, true);
                }
            }

            for (u32 luTrafficLight = 0; luTrafficLight < lpLight->muNumTrafficLights; ++luTrafficLight)
            {
                const u32 luTrafficLightInstance = lpLight->mauTrafficLightIds[luTrafficLight];
                mTrafficLightManager.ChangeLightState(luTrafficLightInstance, lbChangeToRed);
            }
        }
    }
}

// ============================================================================
// SECTION 9 -- construction / reset.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::ResetEventData  @ 0x827088B8
//
// The per-event default block, and the only thing that seeds the density the parked chain
// gates on. LAYOUT ATTESTATION, every console offset resolved to its member:
//   mTrafficLightTriggerId = -1              (+464852)   meGameMode = -1            (+464856)
//   mbIsOnlineGameMode = false               (+464860)   mbPlayingShowtimeMode = false (+464861)
//   mbGameModeAllowsSwerving = true          (+464862)   mbHardcoreSwerveForMode = false (+464863)
//   mbGameModeAllowsKillzones = true         (+464864)   mbAtStartLineSoProtect... = false (+464865)
//   mbEnsureTrafficLightDelay = false        (+464866)   mbGameModeClearsTraffic = false (+464867)
//   mbNeedToSetUpLightsForEventStart = false (+464868)   mbAllowDivergentBehaviour = true (+464871)
//   mfGameModeDensityScale = mfBaseDensityScale (+464916 <- +464912)
//   mfTrafficAmountScale   = mfBaseDensityScale (+464924)
//   miBigVehicleAmount = 100                 (+464928)   mfTimeSinceLastShowtimeSpawn = 0 (+464952)
//   mfSpeedMultiplier = 1.0f                 (+469120)   mbNeedToBroadcastHullChange = false (+350430)
//   mfTrafficLightChangeBackDelay = 0.0f     (+463880)
//   maEventGridStartPositions[0..7] = 0      (+464720 .. +464832, eight stvx128 of a zero splat)
//   muNumberOfParticipantsInCurrentEvent = 0 (+464848)
//   mfCrashSliderCrashScore = 0 / Decay = 0.5f / Factor = 0.8f / FinalValue = 0
//                                            (+467824 / +467828 / +467832 / +467836)
//   mfShowtimeTimer = 0 / TimeNextCrashSpike = 0 / MisBounceTimer = 0
//                                            (+468144 / +468148 / +468156)
//   mfPlayerIdleTime = 0.0f                  (+468260)
//
// mfPlayerIdleTime at +468260 is forced, not guessed: 468144..468156 is :772..:775, the replay
// serialiser occupies the un-emitted :776/:777 window from +468160 (the console registers it as
// `RegisterSerialiser(..., this + 468160)`), and the next member is the 8-aligned
// mVehiclesToUpdateCollidables at +468264, leaving exactly one 4-byte slot for :778.
// ----------------------------------------------------------------------------
void TrafficEntityModule::ResetEventData()
{
    meGameMode                = -1;
    mbIsOnlineGameMode        = false;
    mbAllowDivergentBehaviour = true;
    mbNeedToBroadcastHullChange = false;
    mpLogger->SetAllowDivergentBehaviour(true);

    mbPlayingShowtimeMode        = false;
    mfTimeSinceLastShowtimeSpawn = 0.0f;
    mfGameModeDensityScale       = mfBaseDensityScale;
    mfTrafficAmountScale         = mfBaseDensityScale;
    miBigVehicleAmount           = KI_BIG_VEHICLE_BASE_AMOUNT;
    mfSpeedMultiplier            = 1.0f;

    mbGameModeAllowsSwerving  = true;
    mbHardcoreSwerveForMode   = false;
    mbGameModeAllowsKillzones = true;
    mbGameModeClearsTraffic   = false;
    mTrafficLightTriggerId.SetInvalid();
    mbAtStartLineSoProtectRaceCarsFromTraffic = false;
    mbNeedToSetUpLightsForEventStart          = false;
    mfTrafficLightChangeBackDelay             = 0.0f;
    mbEnsureTrafficLightDelay                 = false;

    muNumberOfParticipantsInCurrentEvent = 0;
    for (s32 liIndex = 0; liIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liIndex)
    {
        maEventGridStartPositions[liIndex] = rw::math::vpu::GetVector3_Zero();
    }

    mfCrashSliderCrashScore       = 0.0f;
    mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_DEFAULT;
    mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_DEFAULT;
    mfCrashSliderFinalValue       = 0.0f;
    mfShowtimeTimer               = 0.0f;
    mfShowtimeTimeNextCrashSpike  = 0.0f;
    mfShowtimeMisBounceTimer      = 0.0f;

    mfPlayerIdleTime = 0.0f;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::StaticVehicles_RemoveDeadParam  @ 0x827163D0   (.cpp 9739)
//
//   assert((meState == E_STATE_TEARING_DOWN) || IsDecisionFrame());
//   lpParam = GetStaticTrafficParam(luParam);
//   if (lpParam->IsAlive())  return;                       ; (*(p+3) & 1) == 0 gate
//   if (!lpParam->IsDying()) return;                       ; (*(p+3) & 2) != 0 gate
//   if (mbAllowDivergentBehaviour
//       && (vehicle->IsAlive() || vehicle->HasEntity() || vehicle->IsCollidable()))
//       return;                                             ; the three &1 / &2 / &4 reads
//   lpParam->ClearDying();
//   mStaticParamPurgatoryList.Append({ luParam, KU_PURGATORY_TIME });
//
// The three vehicle flag bits are read at Vehicle +5 (mxFlags) as E_FLAG_ALIVE / _HASENTITY
// / _COLLIDABLE -- i.e. "the param may only leave the world once its vehicle has fully let
// go of its scene entity and its collidable registration".
// ----------------------------------------------------------------------------
void TrafficEntityModule::StaticVehicles_RemoveDeadParam(u32 luParam)
{
    CGS_ASSERT_AT(meState == E_STATE_TEARING_DOWN || IsDecisionFrame(),
               "( meState == E_STATE_TEARING_DOWN ) || IsDecisionFrame()", CGS_ARTIST_FILE, 9739);

    // DWARF's call list (_compile/BrnTrafficUnity.cpp, StaticVehicles_RemoveDeadParam) names two
    // GetStaticTrafficParam calls, three GetStaticVehicle calls and, in the last block, a third
    // GetStaticTrafficParam with lPurgatoryInfo as the only local: every use calls the accessor
    // (ARTIST 0x82716430 / 0x8271644C and 0x82716448..0x827164B4 are separate `bl`s).
    if (GetStaticTrafficParam(luParam)->IsAlive())
    {
        return;
    }
    if (!GetStaticTrafficParam(luParam)->IsDying())
    {
        return;
    }

    if (mbAllowDivergentBehaviour
        && (GetStaticVehicle(luParam)->IsAlive()
            || GetStaticVehicle(luParam)->HasEntity()
            || GetStaticVehicle(luParam)->IsCollidable()))
    {
        return;
    }

    {
        PurgatoryInfo lPurgatoryInfo;
        GetStaticTrafficParam(luParam)->ClearDying();
        lPurgatoryInfo.muIndex              = static_cast<u16>(luParam);
        lPurgatoryInfo.muDecisionFramesLeft = KU_STATIC_PURGATORY_DECISION_FRAMES;
        mStaticParamPurgatoryList.Append(lPurgatoryInfo);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdateDead  @0x827369A8  (.cpp 9772)  PARTIAL
//
// Retires params whose vehicle has already been torn down: dying AND not alive AND without an
// entity AND not collidable. The console builds the set as three inverse-and steps over
// mVehicleSoaData; the ledger files this function under CgsFastBitArray.h (catch-all).
//
// The tail call PutParamInPurgatory @0x82716510 (0x827369A8's `if (*divergent)` arm, pseudocode
// "ClearDying then if (v48) PutParamInPurgatory") was GATED here by a banner claiming the body
// did not exist -- STALE: the body landed with the same wave in _wT2_01.cpp. The gate made every
// offline param retirement leak its id (KillParam only purgatories in its ONLINE arm), so after
// 400 kills mFreeParams hit 0 and traffic generation stopped for the rest of the session --
// the user-visible "traffic is anchored to the junkyard" bug (2026-08-24).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdateDead()
{
    CGS_ASSERT_AT((meState == E_STATE_TEARING_DOWN) || IsDecisionFrame(),
               "( meState == E_STATE_TEARING_DOWN ) || IsDecisionFrame()", CGS_ARTIST_FILE, 9772);

    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> lParams_Dying_And_CleanedUpVehicles;
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> lVehicles_Temp;

    lVehicles_Temp.SetInverse(mVehicleSoaData.mAliveVehicles);
    lParams_Dying_And_CleanedUpVehicles.SetAnd(mParamSoaData.mDyingParams, lVehicles_Temp);
    lVehicles_Temp.SetInverse(mVehicleSoaData.mVehiclesWithEntities);
    lParams_Dying_And_CleanedUpVehicles.SetAnd(lParams_Dying_And_CleanedUpVehicles, lVehicles_Temp);
    lVehicles_Temp.SetInverse(mVehicleSoaData.mCollidableVehicles);
    lParams_Dying_And_CleanedUpVehicles.SetAnd(lParams_Dying_And_CleanedUpVehicles, lVehicles_Temp);

    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>::Iterator lItParam;
    for (lItParam = lParams_Dying_And_CleanedUpVehicles.Begin();
         lItParam != lParams_Dying_And_CleanedUpVehicles.End();
         ++lItParam)
    {
        u32 luParam = lItParam.GetIndex();
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", CGS_ARTIST_FILE, 9791);

        Param* lpParam = GetParam(luParam);
        CGS_ASSERT_AT(lpParam->IsDying(), "lpParam->IsDying()", CGS_ARTIST_FILE, 9794);
        CGS_ASSERT_AT(!GetVehicle(luParam)->IsAlive(), "!GetVehicle( luParam )->IsAlive()", CGS_ARTIST_FILE, 9795);
        CGS_ASSERT_AT(!GetVehicle(luParam)->HasEntity(), "!GetVehicle( luParam )->HasEntity()", CGS_ARTIST_FILE, 9796);
        CGS_ASSERT_AT(!GetVehicle(luParam)->IsCollidable(), "!GetVehicle( luParam )->IsCollidable()", CGS_ARTIST_FILE, 9797);

        lpParam->ClearDying(luParam, mParamSoaData);

        if (mbAllowDivergentBehaviour)   // +0x717E7
        {
            PutParamInPurgatory(luParam);
        }
    }
}

// ============================================================================
// SECTION 4 -- death.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::PutParamInPurgatory  @ 0x82716510   (.cpp 9821, .h 2350)
//
// Parks a dead param id for five decision frames before UpdateParams_UpdatePurgatoryList
// @0x827244E0 returns it to mFreeParams. Two xrefs: KillParam and UpdateParams_UpdateDead.
// Without it no param id is ever recycled and generation stops after 400 kills.
// ----------------------------------------------------------------------------
void TrafficEntityModule::PutParamInPurgatory(u32 luParam)
{
    CGS_ASSERT_AT(meState == E_STATE_TEARING_DOWN || IsDecisionFrame(),
               "( meState == E_STATE_TEARING_DOWN ) || IsDecisionFrame()", CGS_ARTIST_FILE, 9821);

    Param* lpParam = GetParam(luParam);

    // 0x82716594 lbz 0x40 / clrrwi 7: mxFlags bit 0x80 == E_FLAG_IN_PURGATORY.
    if (lpParam->IsInPurgatory())
    {
        return;
    }

    // 0x827165A4 `li 5`, one emission for both callers: KU_PURGATORY_TIME_ONLINE and
    // KU_PURGATORY_TIME_OFFLINE are both 5 in BrnTrafficConstants.h, so the pair folded and
    // the asm cannot say which name the source used.
    PurgatoryInfo lInfo;
    lInfo.muIndex              = static_cast<u16>(luParam);
    lInfo.muDecisionFramesLeft = 5;

    maPurgatoryList.Append(lInfo);
    lpParam->SetInPurgatory(true);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_DoTimeSlicedLogic  @ 0x82743FE8..0x82744A7C
//
// EXPORT HOLE CLOSED: dumped straight from the ARTIST .i64 with headless
// idat -- see wave3r2/A/fix/dump1.txt. Every line below is now asm-attested; the previous
// DWARF-shaped reconstruction had the importance weight INVERTED, was missing the rival gate
// and the mbAllowDivergentBehaviour gate, and called an unbodied predicate.
//
// It caches every "physical vehicle" the params should react to (the active race cars, then
// the physical traffic) into one Array<PhysicalVehicleInfo,33>, then runs
// UpdateParam_CheckIfNeedToSlow @0x82738468 over its slice of the param pool.
//
// The slot is cleared through maParamNeedToSlowData directly, not through
// GetParamNeedToSlowData: that accessor asserts muLastParamCalculated >= KU_MAX_PARAMS, which
// is false by construction inside the slicer, and CheckIfNeedToSlow likewise indexes inline
// (asm `16*(luParam+13528)`).
//
// muLastParamCalculated advance: 0x82744A4C..0x82744A70 stores luEndParam back to +0x71830.
//
// PhysicalVehicleInfo field assignments, now asm-attested (race-car block 0x82744190..
// 0x827441F8, traffic block 0x827444F0..0x82744544): lane 0..2 of the first quadword is the
// position (RaceCarState +0x220 / transform +0x30), lane 3 the importance; the second quadword
// is the linear velocity (RaceCarState +0x330 / Vehicle::GetLinearVelocity) and the third the
// body's right axis (RaceCarState +0x1F0 / transform +0x00).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_DoTimeSlicedLogic(
    u32 luBeginParam,
    u32 luEndParam,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
        lpActiveRaceCarInterface)
{
    CGS_ASSERT_AT(luBeginParam < KU_MAX_PARAMS, "luBeginParam < KU_MAX_PARAMS", CGS_ARTIST_FILE, 9899);
    CGS_ASSERT_AT(luEndParam <= KU_MAX_PARAMS, "luEndParam <= KU_MAX_PARAMS", CGS_ARTIST_FILE, 9900);
    CGS_ASSERT_AT(lpActiveRaceCarInterface, "lpActiveRaceCarInterface", CGS_ARTIST_FILE, 9901);

    CgsContainers::Array<PhysicalVehicleInfo, KU_MAX_PHYSICAL_VEHICLES_TO_CACHE> lPhysicalVehicleInfo;
    lPhysicalVehicleInfo.Construct();

    // Online the params may not react to anything a peer could see differently.
    if (mbAllowDivergentBehaviour)
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             leActiveRaceCarIndex++)
        {
            // Rivals only count while they crash.
            if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex)
                && (!lpActiveRaceCarInterface->IsRaceCarRival(leActiveRaceCarIndex)
                    || lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mbCrashing))
            {
                const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                    lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex);

                PhysicalVehicleInfo lInfo;
                lInfo.mPositionAndImportance.SetVector3(lpRaceCarState->mTransform.Pos());
                if (!lpActiveRaceCarInterface->IsRaceCarPlayer(leActiveRaceCarIndex))
                {
                    lInfo.mPositionAndImportance.SetPlus(rw::math::vpu::GetVecFloat_One());
                }
                else
                {
                    lInfo.mPositionAndImportance.SetPlus(rw::math::vpu::GetVecFloat_Half());
                }
                lInfo.mLinearVelocity = lpRaceCarState->mLinearVelocity;
                lInfo.mRight          = lpRaceCarState->mTransform.Right();
                lPhysicalVehicleInfo.Append(lInfo);
            }
        }

        CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehiclesAlive_And_Physical;
        lVehiclesAlive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);
        CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
        for (lItVehicle = lVehiclesAlive_And_Physical.Begin(); lItVehicle != lVehiclesAlive_And_Physical.End(); ++lItVehicle)
        {
            const u32 luVehicle = lItVehicle.GetIndex();
            const Vehicle* lpVehicle = GetVehicle(luVehicle);
            CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 9959);
            CGS_ASSERT_AT(lpVehicle->IsPhysical(), "lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 9960);
            const Matrix44Affine lVehicleTransform = GetVehicleTransform(luVehicle);

            PhysicalVehicleInfo lInfo;
            lInfo.mPositionAndImportance.SetVector3(lVehicleTransform.Pos());
            lInfo.mPositionAndImportance.SetPlus(rw::math::vpu::GetVecFloat_One());
            lInfo.mLinearVelocity = lpVehicle->GetLinearVelocity();
            lInfo.mRight          = lVehicleTransform.Right();
            lPhysicalVehicleInfo.Append(lInfo);
        }
    }

    for (u32 luParam = luBeginParam; luParam < luEndParam; ++luParam)
    {
        Param* lpParam = GetParam(luParam);
        ParamNeedToSlowData* lpNeedToSlowData = &maParamNeedToSlowData[luParam];
        lpNeedToSlowData->Clear();

        if (lpParam->IsAlive() && (lpParam->mxEffectAndHistoryState & Param::E_HISTORY_BORN) == 0)
        {
            const Hull*    lpHull    = GetHull(lpParam->muHullIndex);
            const Section* lpSection = lpHull->GetSection(lpParam->muSectionIndex);
            UpdateParam_CheckIfNeedToSlow(luParam, lpHull, lpParam->muSectionIndex, lpSection, &lPhysicalVehicleInfo);
            UpdateParam_CheckIfInsideParamInFront(luParam);
        }
    }

    muLastParamCalculated = luEndParam;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams  @0x82744A80  (DWARF :1626, .cpp 10021)
//
// The per-decision-frame driver. TWO stack blocks in the console:
//   * the Array<CrashingThingData,168> at var_15B0 feeds the two crash arms; its count word
//     is Clear()ed at 0x82744C50 and the producer fills it immediately after.
//   * the ten-quadword bit set at var_1600 is a FastBitArray<601> intersection built inline
//     from mVehicleSoaData.mAliveVehicles (module +164560) AND .mPhysicalVehicles (+164800),
//     named by DEBUGValidateSoaData @0x82714A60's assert strings. It is passed to
//     UpdateParams_CalcDesiredSpeed and to the crash-list producer.
//
// [crash-surface wave 2026-08-28] THE THREE CRASH LEGS ARE LIVE. They were gated here as
// "crash surface, wave 3 (needs the gated CrashingThingData list)"; that note was circular and
// stale -- CrashingThingData is homed in the header, both Array<CrashingThingData,168>
// accessors have been committed since 2026-07-04, and the list itself is just this function's
// own stack local. Bodies: BrnTrafficEntityModule_wT2_06.cpp.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    // ---- [DIAG] NOT IN THE X360 BINARY, OFF BY DEFAULT -------------------------------------
    // ✅ 2026-08-28: BOTH PRODUCERS NOW EXIST (_wT5_01.cpp) and both calls are live, so the
    // paragraph that stood here -- "both predicates are constant false and both arms are
    // unreachable" -- is CLOSED for the avoid arm. UpdateJunctionFUP @0x82745218 writes
    // mfJunctionFUP from PrePhysicsUpdate every frame, so
    // NeedToTakeActionAgainstJunctionFUP() is now a live measurement of the jam.
    //
    // ✅ AND IT IS CLOSED FOR THE HOLLYWOOD ARM TOO, which is NOT obvious from UpdateCrashSlider
    // alone -- that function only decays/normalises the score and schedules showtime spikes, so
    // it looks like a showtime-only feature. It is not. The chain in ordinary driving is:
    //   Construct / Reset (_wT1_01.cpp)   seed mfCrashSliderCrashScoreFactor = 0.8, Decay = 0.5
    //   HandleExternalResponses (_wT3_04.cpp, BODIED)  per crashed traffic car does
    //       mfCrashSliderCrashScore += 0.8 * 50.0  == 40 points a car
    //   UpdateCrashSlider (_wT5_01.cpp, THE MISSING LINK)  normalises that into
    //       mfCrashSliderFinalValue = clamp((score - 10) / 90, 0, 1)
    // Two crashed traffic cars is 80 points, i.e. a final value of ~0.78, and
    // ShouldBeHollywoodAction() tests > 0.01. The score was ALREADY accumulating before this
    // wave; nothing consumed it, because mfCrashSliderFinalValue had no writer at all.
    // ⚠️ The window is short by design: decay 0.5 per second of proportional decay takes 80
    // points back under the 10-point floor in about four seconds, so the hollywood arm is a
    // few-second reaction to a fresh crash, not a mode.
    // BRN_TRAFFIC_FORCE_SYMPCRASH stays only as a way to exercise the arm without crashing.
    //
    // These env switches set the CONSOLE'S OWN debug members -- mbDEBUGOverrideJunctionFUP (:866)
    // and mbDEBUGTestSympCrash (:858), the exact overrides the two predicates already honour --
    // so the arms can be exercised and measured meanwhile. Nothing here invents a value or a
    // branch; with the vars unset the binary behaves identically to one without this block.
    //
    // ⚠️ THE VALUE IS A DELAY IN DECISION FRAMES (0.1 s each), and it is not decoration.
    // NeedToTakeActionAgainstJunctionFUP() also gates SpawnNewTraffic @0x82748A40, which returns
    // immediately when it is true -- so arming the junction-FUP override at frame 0 stops traffic
    // generation and the pool drains to nothing, leaving nothing to swerve. Measured: a run armed
    // from frame 0 went from 79 alive params at d=10 to 0 by d=1310. Arm it AFTER traffic has
    // built up ("400" == 40 s) and there is a population to observe.
    // DELETE-WHEN UpdateJunctionFUP and UpdateCrashSlider have bodies.


    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateParam);

    CGS_ASSERT_AT(muLastParamCalculated >= KU_MAX_PARAMS, "muLastParamCalculated >= KU_MAX_PARAMS", CGS_ARTIST_FILE, 10021);

    if (mbNeedToKillAllZombies)              // +0x7180F
    {
        KillAllZombies();
        mbNeedToKillAllZombies = false;
    }

    UpdateParams_UpdateDead();

    // The avoid set the speed calculation reads: alive AND physical.
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> lVehicles_Alive_And_Physical;
    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mAliveVehicles,
                                       mVehicleSoaData.mPhysicalVehicles);

    // The per-frame list of things traffic reacts to. The console's own stack local: the
    // Array at var_15B0, whose count word is cleared at 0x82744C50 (`stw r17(0), var_B0`,
    // and var_15B0 - var_B0 == 0x1500 == 168 * sizeof(CrashingThingData)) -- i.e. Clear()
    // immediately before the producer runs. Body in _wT2_06.cpp.
    CgsContainers::Array<CrashingThingData, 168u> lCurrentCrashingThings;
    lCurrentCrashingThings.Construct();
    UpdateParams_BuildListOfCrashingThings(&lCurrentCrashingThings, lpInput,
                                           lVehicles_Alive_And_Physical);

    const u32 luMaxLaneChangeDiceRoll =
        static_cast<u32>(255.0f * KF_LANE_CHANGE_DICE_ROLL_SCALE / mfSimTimeSinceLastDecision);

    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 10048);

    // ARTIST 0x82744CCC touches the parameter pool at this + 0x28580.
    __dcbt(0, maParams);
    UpdateParams_UpdatePurgatoryList();

    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        // ARTIST 0x82744D20-0x82744D34 expands GetParam's line 2350 assertion.
        Param* lpParam = GetParam(luParam);

        // Where this param started the frame (the scene mover diffs against it).
        lpParam->UpdatePreUpdateLocation();

        if (!lpParam->IsAlive())
        {
            continue;
        }
        if ((lpParam->mxEffectAndHistoryState & Param::E_HISTORY_BORN) != 0)
        {
            continue;   // born this frame -- it gets its first update next decision frame
        }
        if ((lpParam->mxFlags & Param::E_FLAG_SHOULD_BE_REMOVED) == 0)
        {
            const Hull*    lpHull    = GetHull(lpParam->muHullIndex);
            const Section* lpSection = lpHull->GetSection(lpParam->muSectionIndex);

            const u32 luOriginalSection = lpParam->muSectionIndex;

            if (lpParam->NeedsNewPlan())
            {
                UpdateParams_UpdatePlan(luParam, luMaxLaneChangeDiceRoll);
            }

            UpdateParams_UpdateBehaviour(luParam);
            UpdateParams_CalcDesiredSpeed(luParam, lpSection, lpHull, lVehicles_Alive_And_Physical);
            UpdateParams_IncrementParam(luParam, &lpHull, &lpSection);

            // The two reactions. Bodies in _wT2_06.cpp; both were parked here as "crash surface,
            // wave 3 (needs the gated CrashingThingData list)" -- a note whose blockers had all
            // been false since wave T3 (see that file's banner).
            if (NeedToTakeActionAgainstJunctionFUP())
            {
                UpdateParams_TryAvoidCrashing(luParam, &lCurrentCrashingThings);
            }
            else if (ShouldBeHollywoodAction())
            {
                UpdateParams_TryStartSympatheticCrashing(luParam, &lCurrentCrashingThings);
            }

            // IncrementParam can kill the param (it runs off the end of a dead-end section).
            if (!lpParam->IsAlive())
            {
                continue;
            }

            // ARTIST 0x82744E78-0x82744E7C touches the cache line 128 bytes ahead.
            __dcbt(128, lpParam);
            UpdateParams_HandleLaneChanges(luParam, lpHull, &lpSection);

            if (mParamsToReinsert.Contains(luParam))
            {
                UpdateParams_TryToReinsertParam(luParam);
            }

            lpParam->PushHistory(lpParam->muCurrentSegment + lpSection->muRungOffset,
                                 lpParam->muHullIndex);

            CGS_ASSERT_AT((luOriginalSection == lpParam->muSectionIndex) ||
                           ((lpParam->mxEffectAndHistoryState & Param::E_HISTORY_CHANGED_SECTION) != 0),
                       "( luOriginalSection == lpParam->muSectionIndex ) || "
                       "( lpParam->HasChangedSection() )", CGS_ARTIST_FILE, 10140);
        }
        else
        {
            KillParam(luParam);
        }
    }

    UpdatePressure_Reset();
    UpdateParams_UpdateLinkedList();

    mParamsToReinsert.Clear();   // +0x3D7F4 `stwx r17(0)`

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateParam);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_BuildListOfCrashingThings  @0x82737270
//   (DWARF :1631; .cpp 10179..10270)
//
// The shared producer. Three appends, in the console's order.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_BuildListOfCrashingThings(
        CgsContainers::Array<CrashingThingData, 168u>* lpOutCurrentCrashingThings,
        const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
        const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lVehicles_Alive_And_Physical)
{
    CrashingThingData lCrashingThingData;
    EActiveRaceCarIndex leActiveRaceCarIndex;

    CGS_ASSERT_AT(lpOutCurrentCrashingThings != 0, "lpOutCurrentCrashingThings", CGS_ARTIST_FILE, 10179);
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 10180);

    if (!mbAllowDivergentBehaviour)   // +0x717E7
    {
        return;
    }

    if (!lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
    {
        return;
    }

    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>::Iterator lItVehicle;
    for (lItVehicle = lVehicles_Alive_And_Physical.Begin();
         lItVehicle != lVehicles_Alive_And_Physical.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        const Vehicle* lpTargetVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpTargetVehicle->IsAlive(), "lpTargetVehicle->IsAlive()", CGS_ARTIST_FILE, 10203);
        CGS_ASSERT_AT(lpTargetVehicle->IsPhysical(), "lpTargetVehicle->IsPhysical()", CGS_ARTIST_FILE, 10204);

        bool lbAddToList = false;
        if (lpTargetVehicle->IsCrashing())
        {
            lbAddToList = true;
        }
        else if (NeedToTakeActionAgainstJunctionFUP())
        {
            // 0x82737664..0x827376F8: near the physical centre, and fatally deformed or not driving.
            Vector3 lVehicleToCentre = mAveragePhysicalCentre - GetVehicleTransform(luVehicle).Pos();
            VecFloat lfDistanceFromCentreSq = rw::math::vpu::MagnitudeSquared(lVehicleToCentre);
            if (lfDistanceFromCentreSq <= KF_JUNCTION_FUP_MAX_RADIUS_SQ)
            {
                const TrafficPhysicsInfo* lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
                CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE, 10222);
                if (lpPhysInfo->mbIsFatallyCrashing || lpPhysInfo->mfTimeNotDriving >= KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME)
                {
                    lbAddToList = true;
                }
            }
        }

        if (lbAddToList)
        {
            lCrashingThingData.mEntityId = MakeTrafficEntityId(luVehicle);
            lCrashingThingData.mPosition = GetVehicleTransform(luVehicle).Pos();
            lCrashingThingData.mbShowtimeCrashMagnet = false;
            lpOutCurrentCrashingThings->Append(lCrashingThingData);
        }
    }

    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        if (lpInput->GetActiveRaceCarOutputInterface()->IsRaceCarActive(leActiveRaceCarIndex))
        {
            const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(leActiveRaceCarIndex);
            CGS_ASSERT_AT(lpRaceCarState != 0, "lpRaceCarState", CGS_ARTIST_FILE, 10247);

            if (mbDEBUGTestSympCrash || lpRaceCarState->mbCrashing || mbDEBUGFakeShowtime)
            {
                lCrashingThingData.mEntityId.Set(BrnWorld::E_ENTITYTYPE_RACECAR, leActiveRaceCarIndex, 0);
                lCrashingThingData.mPosition = lpRaceCarState->mTransform.Pos();
                lCrashingThingData.mbShowtimeCrashMagnet = false;
                lpOutCurrentCrashingThings->Append(lCrashingThingData);
            }
        }
    }

    if (mbPlayingShowtimeMode)   // +0x717DD
    {
        for (u32 luIndex = 0; luIndex < muShowtimeVehicleInfoCount; ++luIndex)
        {
            const ShowtimeVehicleInfo* lpShowtimeInfo = &maShowtimeVehicleInfoList[luIndex];
            CGS_ASSERT_AT(lpShowtimeInfo != 0, "lpShowtimeInfo", CGS_ARTIST_FILE, 10270);
            if ((lpShowtimeInfo->muFlags & KU_SHOWTIME_INFO_FLAG_CRASH_MAGNET) != 0)
            {
                lCrashingThingData.mEntityId = MakeTrafficEntityId(lpShowtimeInfo->muVehicleIndex);
                lCrashingThingData.mPosition = GetVehicleTransform(lpShowtimeInfo->muVehicleIndex).Pos();
                lCrashingThingData.mbShowtimeCrashMagnet = true;
                lpOutCurrentCrashingThings->Append(lCrashingThingData);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdatePurgatoryList  @0x827244E0  (.cpp 10308)
//
// Ticks each purgatoried param down a decision frame and, at zero, returns its id to the free
// stack. Erase-in-place: the index steps back so the compacted slot is revisited.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdatePurgatoryList()
{
    for (u32 luPurgatoryParam = 0; luPurgatoryParam < maPurgatoryList.GetLength(); ++luPurgatoryParam)
    {
        PurgatoryInfo& lInfo = maPurgatoryList[luPurgatoryParam];
        --lInfo.muDecisionFramesLeft;
        if (lInfo.muDecisionFramesLeft == 0)
        {
            u32    luParam = lInfo.muIndex;
            Param* lpParam = GetParam(luParam);

            CGS_ASSERT_STREAM_AT(!lpParam->IsAlive(), "Param " << luParam << " was alive when it came out of purgatory", KAC_ARTIST_ASSERT_SOURCE, 10308);
            CGS_ASSERT_STREAM_AT(!mFreeParams.Contains(static_cast<u16>(luParam)), "Trying to put param " << luParam << " onto the free list twice", KAC_ARTIST_ASSERT_SOURCE, 10309);

            mFreeParams.Push(static_cast<u16>(luParam));
            lpParam->SetInPurgatory(false);

            maPurgatoryList.Erase(luPurgatoryParam);
            --luPurgatoryParam;
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdateNeighbours  @0x82708AC8  (.cpp 10336)
//
// Refreshes the two cached side-neighbour handles when the cache is unknown (KU_UNKNOWN_NEIGHBOUR
// == 0xFFFE) or the param has driven past the cached shared stretch.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdateNeighbours(Param* lpParam,
                                                        const Section* lpSection,
                                                        const Hull* lpHull)
{
    CGS_ASSERT_AT(lpParam != 0,
        "lpParam", KAC_ARTIST_ASSERT_SOURCE, 10336 /* ARTIST 0x82708AF0 */);

    const u32 luRung = lpParam->muCurrentSegment;

    for (u32 luSide = E_LEFT; luSide < E_SIDE_COUNT; ++luSide)
    {
        if (lpParam->mauNeighbourData[luSide] != KU_UNKNOWN_NEIGHBOUR &&
            lpParam->mauNeighbourEndRung[luSide] >= (luRung + 1))
        {
            continue;
        }

        const u16 luNeighbour =
            lpSection->FindNeighbourForRung(luRung, static_cast<Side>(luSide), lpHull);
        lpParam->mauNeighbourData[luSide] = luNeighbour;

        if (luNeighbour != KU_INVALID_PARAM)   // 0xFFFF == "no neighbour"
        {
            const Neighbour* lpNeighbour = lpHull->GetNeighbour(luNeighbour);
            lpParam->mauNeighbourEndRung[luSide] =
                static_cast<u8>(lpNeighbour->muOurStartRung + lpNeighbour->muSharedLength);
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_TryStartSympatheticCrashing  @0x827165D8  (.cpp 10375)
//
// The chain-reaction half. A moving param close enough to the camera, with a crashing thing in
// its cone, drops into E_BEHAVIOUR_SLOWING_FOR_CRASH and latches the thing's id as its
// sympathetic-crash target (UpdateSympatheticCrashing @0x8273D378 is what consumes that).
//
// The camera proximity test is done on the VEHICLE transform (not the param's deterministic
// pos), and it is two-part: within the squared radius AND in front of the camera. The showtime
// case takes the wider radius (100 m vs 40 m) and the wider cone (cos 20 deg / 50 m).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_TryStartSympatheticCrashing(
        u32 luParam,
        const CgsContainers::Array<CrashingThingData, 168u>* lpCurrentCrashingThings)
{
    CGS_ASSERT_AT(lpCurrentCrashingThings != 0, "lpCurrentCrashingThings", KAC_ARTIST_ASSERT_SOURCE, 10375);

    if (!mbAllowDivergentBehaviour)
    {
        return;
    }

    u32 luFreePhysics = KU_MAX_PHYSICAL_TRAFFIC_VEHICLES - maTrafficPhysicsInfoListBits.CountSetBits();
    if (luFreePhysics < KU_MIN_FREE_PHYSICS_FOR_SYMP_CRASH)
    {
        return;
    }

    Param* lpParam = GetParam(luParam);
    if (lpParam->miBehaviour == Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH)
    {
        return;
    }
    if (lpParam->mfSpeed < KF_VEHICLE_MIN_SPONTANEOUS_CRASH_SPEED)
    {
        return;
    }

    Vector4  lConeParams;
    Vector3  lVehiclePos           = GetVehicleTransform(luParam).Pos();
    Vector3  lCameraToVehicle      = lVehiclePos - mCameraLastFrame.GetTransform().Pos();
    VecFloat lfDistanceFromCamera  = rw::math::vpu::MagnitudeSquared(lCameraToVehicle);
    bool     lbVehicleBehindCamera = rw::math::vpu::CompLessThan(
        rw::math::vpu::Dot(mCameraLastFrame.GetTransform().At(), lCameraToVehicle), rw::math::vpu::GetVecFloat_Zero()).GetBool();

    if (mbPlayingShowtimeMode)
    {
        if (lfDistanceFromCamera >= kfSympCrash_MaxDistFromCameraSq_MaxDistFromCameraShowTimeSq_ZW.Y() || lbVehicleBehindCamera)
        {
            return;
        }
        lConeParams = kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W;
    }
    else
    {
        if (lfDistanceFromCamera >= kfSympCrash_MaxDistFromCameraSq_MaxDistFromCameraShowTimeSq_ZW.X() || lbVehicleBehindCamera)
        {
            return;
        }
        lConeParams = kfParamSympatheticCone_CosAngle_Length_RecipYScale_W;
    }

    const ParamTransform* lpParamTransform = GetParamTransform(luParam);

    u32 luCrashingThing;
    CgsSceneManager::EntityId lParamEntityId = MakeTrafficEntityId(luParam);
    for (luCrashingThing = 0; luCrashingThing < lpCurrentCrashingThings->GetLength(); ++luCrashingThing)
    {
        const CrashingThingData& lCrashingThing = lpCurrentCrashingThings->GetItem(luCrashingThing);
        Vector3 lCrasherPos = lCrashingThing.mPosition;

        if (lCrashingThing.mEntityId != lParamEntityId &&
            IsPointWithinSquishedCone(lpParamTransform->GetDeterministicPos(), lpParamTransform->GetDirection(),
                                      lConeParams.X(), lConeParams.Y(), lConeParams.Z(), lCrasherPos))
        {
            // Outside showtime, and for anything but a crash magnet, the cone hit is enough; a magnet must also travel our way.
            if (mbPlayingShowtimeMode && lCrashingThing.mbShowtimeCrashMagnet)
            {
                Matrix44Affine lCrashThingMatrix = GetVehicleTransform(lCrashingThing.mEntityId.GetEntityIndex());
                if (rw::math::vpu::Dot(lCrashThingMatrix.At(), lpParamTransform->GetDirection()) < rw::math::vpu::GetVecFloat_Zero())
                {
                    continue;
                }
            }

            lpParam->miBehaviour      = Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH;
            lpParam->mSympCrashTarget = lCrashingThing.mEntityId;
            break;
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_TryAvoidCrashing  @0x82716948  (.cpp 10489)
//
// This is the function that makes traffic swerve. A param whose forward cone holds a crashing
// thing other than itself drives AROUND it instead of through it. The cone is the member
// kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W @+0x727A0, seeded by Construct as
// { cos(10 deg), 30.0f, 0.25f, 0.0f } -- a 10-degree half-angle, 30 m long, with the vertical
// axis squashed to a quarter before the test.
//
// ⭐ WHERE THE DECISION REACHES THE WHEELS (traced 2026-08-28; the note this replaces said the
// steering half was "downstream and still gated", and that is NOT what the tree says).
// Exactly fifteen X360 functions read Param+0x1B, and the one that steers is
// BrnTraffic::UpdateVehiclesJob::CalcSwerveAmount @0x8291CF18 -- BODIED, in
// GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.cpp. Its tail (@0x8291D794) is
//     if (GetCurrentParam()->miBehaviour == 2) { isExtreme = false;
//                                                isNormalPhysical = true;
//                                                swerveAmount = 1.0f; }
// i.e. a drive-around param swerves at FULL amplitude, bypassing the usual proximity scaling.
// UpdateVehicle then feeds that into CalcTargetPos, whose lateral term is
// `lfSwerve.x * KF_APPROX_LANE_WIDTH` -- one whole lane width -- and MoveToTarget drives the
// non-physical car there. So the chain from this decision to a moved car is COMPLETE, with
// three live preconditions the console also has: within 150 m of mBehaviourCentre
// (lbPartialUpdate), mbGameModeAllowsSwerving (Construct sets it true), and
// FindInterestingRaceCar succeeding.
// ⚠️ What IS still gated inside CalcSwerveAmount is only its predicted-intersection
// refinement @0x8291D644 (GetLineLineIntersectionParamXZ), which polishes WHERE the swerve
// aims -- not whether it happens.
//
// The three early-outs are the console's, in order: divergent behaviour off; the param has
// already been promoted to a physics body (a body is steered by physics, not by this); and the
// physical-traffic pool has fewer than four free slots.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_TryAvoidCrashing(
        u32 luParam,
        const CgsContainers::Array<CrashingThingData, 168u>* lpCurrentCrashingThings)
{
    CGS_ASSERT_AT(lpCurrentCrashingThings != 0, "lpCurrentCrashingThings", CGS_ARTIST_FILE, 10489);

    if (!mbAllowDivergentBehaviour)
    {
        return;
    }

    if (mVehicleSoaData.mPhysicalVehicles.IsBitSet(luParam))
    {
        return;
    }

    u32 luFreePhysics = KU_MAX_PHYSICAL_TRAFFIC_VEHICLES - maTrafficPhysicsInfoListBits.CountSetBits();
    if (luFreePhysics < KU_MIN_FREE_PHYSICS_FOR_AVOID_CRASH)
    {
        return;
    }

    Param*                lpParam          = GetParam(luParam);
    const ParamTransform* lpParamTransform = GetParamTransform(luParam);

    u32 luCrashingThing;
    CgsSceneManager::EntityId lParamEntityId = MakeTrafficEntityId(luParam);
    for (luCrashingThing = 0; luCrashingThing < lpCurrentCrashingThings->GetLength(); ++luCrashingThing)
    {
        Vector3 lCrasherPos = lpCurrentCrashingThings->GetItem(luCrashingThing).mPosition;
        if (lpCurrentCrashingThings->GetItem(luCrashingThing).mEntityId != lParamEntityId)
        {
            if (IsPointWithinSquishedCone(lpParamTransform->GetDeterministicPos(),
                                          lpParamTransform->GetDirection(),
                                          kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.X(),
                                          kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.Y(),
                                          kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W.Z(),
                                          lCrasherPos))
            {
                lpParam->miBehaviour = Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION;
                break;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_TryToReinsertParam @0x827247F0 (ARTIST .cpp 10552).
//
// Online divergence repair: re-seats a param onto the nearest lane under the vehicle's actual
// transform. Reached only through mParamsToReinsert, which nothing in the offline driving path
// fills, and asserts AllowDivergentBehaviour() on entry.
//
// Every lane search consumes one of the two per-frame attempts (0x82724848, 0x82724904).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_TryToReinsertParam(u32 luParam)
{
    CGS_ASSERT_AT(mbAllowDivergentBehaviour, "AllowDivergentBehaviour()", KAC_ARTIST_ASSERT_SOURCE, 10552);
    if (muNumTrafficInsertionsThisFrame > 1)
        return;

    u32 luHull;
    const Hull* lpHull;
    u32 luSection;
    const Section* lpSection;
    f32 lfParamAlong;
    u32 luSegmentAlong;
    bool lbFound;
    Param* lpParam = GetParam(luParam);
    const Vector3 lVehiclePos = GetVehicleTransform(luParam).Pos();
    const Vector3 lVehicleDir = GetVehicleTransform(luParam).At();
    // ARTIST VecFloat inputs: max distance at 0x820BA7E4 and minimum cos at 0x820BA588.
    lbFound = mpData->FindNearestLaneForPoint(lVehiclePos, 20.0f, // 0x820BA7E4
                                             lVehicleDir, KF_RIVAL_MIN_COS_ANGLE_TO_LANE_DIR, // 0x820BA588
                                             &luHull, &luSection, &lfParamAlong, &luSegmentAlong);
    ++muNumTrafficInsertionsThisFrame;
    if (!lbFound || !mActiveHulls.Contains(static_cast<u16>(luHull)))
        return;

    lpHull = GetHull(luHull);
    lpSection = lpHull->GetSection(luSection);
    lpParam->ReinsertInLanes(luHull, luSection, lfParamAlong, lpHull);

    Vector3 lParamPos;
    Vector3 lParamDir;
    Vector3 lParamRight;
    lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfParamAlong, lpParam->muCurrentSegment,
                                       lParamPos, lParamDir, lParamRight);
    ParamTransform* lpTransform = GetParamTransform(luParam);
    lpTransform->Initialise(lParamPos, lParamDir, lParamRight, lpParam->mfSpeed);
    Vehicle* lpVehicle = GetVehicle(luParam);
    lpVehicle->ResetPhysicalTime(5.0f); // 0x8200426C
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdatePlan  @0x82737CE8  (.cpp 10662..10787)  PARTIAL
//
// Fills the param's two-slot plan queue until it has looked KF_PARAM_PLAN_LOOKAHEAD_DIST
// metres down the road. The second argument is the console's luMaxLaneChangeDiceRoll
// (UpdateParams computes 255 * KF_LANE_CHANGE_DICE_ROLL_SCALE / mfSimTimeSinceLastDecision);
// BrnTrafficEntityModule.h spells it luSectionIndex, which is a stale name.
//
// The lane-change arm (@0x82738144..0x8273837C) is LANDED: Section::FindNeighbourForRung
// @0x82752B70 now has a real body in SharedClasses/Traffic/BrnTrafficSection.cpp.
// FLAG (spelling only): the console inlines CgsNumeric::Random::RandomUInt(u32 luRange) --
// draw the OLD seed's high word, step the LCG, reduce unsigned by luRange (0x82738170..A8),
// asserting "luMod > 0" at CgsRandom.h:303. CgsRandom.h declares no single-argument overload
// and is not owned here, so the identical draw is spelled RandomInt(0, luRange - 1), whose
// body is that same expansion (CgsRandom.cpp). DELETE-WHEN CgsRandom.h gains RandomUInt(u32).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdatePlan(u32 luParam, u32 luMaxLaneChangeDiceRoll)
{
    u32 luPlan;
    Param* lpParam = GetParam(luParam);
    u32 luHull = lpParam->muHullIndex;
    u32 luSection = lpParam->muSectionIndex;
    f32 lfParamAlong = lpParam->GetParamAlong();
    u32 luSegmentAlong = lpParam->muCurrentSegment;
    f32 lfAccumulatedDistFromChange = 0.0f;

    for (luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
    {
        ParamPlan* lpPlan = GetParamPlan(luParam, luPlan);
        const Hull* lpHull = GetHull(luHull);
        const Section* lpSection = lpHull->GetSection(luSection);

        switch (lpPlan->muType)
        {
        case ParamPlan::E_TYPE_NONE:
        {
            f32 lfDistFromEndOfSection;
            f32 lfDistAlongCurrentSection;
            lfDistAlongCurrentSection = lpSection->CalcDistanceAlongSection(lfParamAlong, luSegmentAlong,
                                                                            lpHull->GetRungLengthsForSection(luSection));
            lfDistFromEndOfSection = lpSection->mfLength - lfDistAlongCurrentSection;
            lfAccumulatedDistFromChange += lfDistFromEndOfSection;

            if (lfAccumulatedDistFromChange < KF_PARAM_END_OF_SECTION_APPROACH_DIST)
            {
                lpPlan->muType = ParamPlan::E_TYPE_CHANGE_SECTION;
                Pressure_PickSplitToTake(lpSection,
                                         &lpPlan->mChangeSectionData.muNewSection,
                                         &lpPlan->mChangeSectionData.muNewHull,
                                         &lpPlan->muDirection);
                CGS_ASSERT_STREAM_AT((lpParam->muHullIndex != lpPlan->mChangeSectionData.muNewHull) ||
                                         (lpPlan->mChangeSectionData.muNewSection != lpParam->muSectionIndex),
                                     "Param came up with a stupid plan", CGS_ARTIST_FILE, 10662);
                luHull = lpPlan->mChangeSectionData.muNewHull;
                luSection = lpPlan->mChangeSectionData.muNewSection;
                luSegmentAlong = 0;
                lfParamAlong = 0.0f;
            }
            else
            {
                Side leSide;
                Directions leDirection;
                u32 luDiceRoll = mRand.RandomUInt(0, luMaxLaneChangeDiceRoll);
                if (luDiceRoll < lpSection->muChangeLeftProb)
                {
                    leSide = E_LEFT;
                    leDirection = E_DIR_LEFT;
                }
                else if (luDiceRoll < lpSection->muChangeRightProb)
                {
                    leSide = E_RIGHT;
                    leDirection = E_DIR_RIGHT;
                }
                else
                {
                    break;
                }

                // The change is carried out two rungs further on (0x827381D8 / 0x827381DC).
                f32 lfParamToChangeLane = lfParamAlong + 2.0f;
                u32 luSegmentToChangeLane = luSegmentAlong + 2;
                if (luSegmentToChangeLane < lpSection->GetNumSegments())
                {
                    u32 luNeighbour = lpSection->FindNeighbourForRung(luSegmentToChangeLane, leSide, lpHull);
                    if (luNeighbour < KU_UNKNOWN_NEIGHBOUR)
                    {
                        const Neighbour* lpNeighbour = lpHull->GetNeighbour(luNeighbour);
                        CGS_ASSERT_STREAM_AT(lpNeighbour->muSection != luSection,
                                             "Section thinks it's its own neighbour. Hull " << luHull << ", section " << luSection
                                                 << ", global neighbour " << luNeighbour << ", side " << static_cast<s32>(leSide)
                                                 << ", segment " << luSegmentToChangeLane,
                                             CGS_ARTIST_FILE, 10707);

                        f32 lfEndOfSharedSection =
                            lpHull->GetRungLengthsForSection(luSection)[lpNeighbour->muOurStartRung + lpNeighbour->muSharedLength];
                        if (lfDistAlongCurrentSection + 30.0f /* 0x820BA5E8 */ < lfEndOfSharedSection)
                        {
                            f32 lfParamAlongNewSection = lpNeighbour->ConvertOurParameterToTheirs(lfParamToChangeLane);

                            lpPlan->muType = ParamPlan::E_TYPE_CHANGE_LANE;
                            lpPlan->muDirection = static_cast<u8>(leDirection);
                            lpPlan->mChangeLaneData.muNeighbourData = static_cast<u16>(luNeighbour);
                            lpPlan->mChangeLaneData.muNewSection = lpNeighbour->muSection;
                            lpPlan->mChangeLaneData.muRungToCarryOut = static_cast<u8>(luSegmentToChangeLane);
                            CGS_ASSERT_STREAM_AT(lpPlan->mChangeLaneData.muNewSection != luSection,
                                                 "Param came up with a stupid plan", CGS_ARTIST_FILE, 10722);
                            lfParamAlong = lfParamAlongNewSection;
                            luSegmentAlong = static_cast<u32>(lfParamAlongNewSection);
                        }
                    }
                }
            }
            break;
        }

        case ParamPlan::E_TYPE_CHANGE_LANE:
            break;

        case ParamPlan::E_TYPE_CHANGE_SECTION:
            lfAccumulatedDistFromChange += lpSection->CalcDistanceFromEndOfSection(lfParamAlong, luSegmentAlong,
                                                                                   lpHull->GetRungLengthsForSection(luSection));
            luHull = lpPlan->mChangeSectionData.muNewHull;
            luSection = lpPlan->mChangeSectionData.muNewSection;
            luSegmentAlong = 0;
            lfParamAlong = 0.0f;
            break;

        default:
            CGS_FAIL_STREAM_AT("Unknown param plan type: " << static_cast<u32>(lpPlan->muType), CGS_ARTIST_FILE, 10761);
            break;
        }

        if (lpPlan->muType == ParamPlan::E_TYPE_NONE || lpPlan->muType == ParamPlan::E_TYPE_CHANGE_LANE)
        {
            return;
        }

        if (lfAccumulatedDistFromChange >= KF_PARAM_END_OF_SECTION_APPROACH_DIST)
        {
            lpParam->ClearNeedsNewPlan();
        }

        if (luHull == KU_INVALID_HULL)
        {
            lpParam->ClearNeedsNewPlan();
            return;
        }

        CGS_ASSERT_AT(luSection != KU_INVALID_SECTION, "luSection != KU_INVALID_SECTION", CGS_ARTIST_FILE, 10787);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdateBehaviour  @0x82716C90  (.cpp 10808..10818)
//
// Copies the behaviour the fuzzy pre-pass chose (and its target speed / stop distance) out of
// maParamNeedToSlowData into the Param, then ticks the queueing timer.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdateBehaviour(u32 luParam)
{
    Param*                     lpParam               = GetParam(luParam);
    const ParamNeedToSlowData* lpParamNeedToSlowData = GetParamNeedToSlowData(luParam);

    CGS_ASSERT_AT(lpParamNeedToSlowData->miBehaviour >= 0, "lpParamNeedToSlowData->miBehaviour >= 0", CGS_ARTIST_FILE, 10808);
    CGS_ASSERT_AT(lpParamNeedToSlowData->miBehaviour < Param::KI_BEHAVIOURS_COUNT,
                  "lpParamNeedToSlowData->miBehaviour < Param::E_BEHAVIOURS_COUNT", CGS_ARTIST_FILE, 10809);
    CGS_ASSERT_STREAM_AT(mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic ||
                             (lpParamNeedToSlowData->miBehaviour != 0 && lpParamNeedToSlowData->miBehaviour != 3 && lpParamNeedToSlowData->miBehaviour != 1),
                         "Param " << luParam << " decided on divergent behaviour " << static_cast<s32>(lpParamNeedToSlowData->miBehaviour),
                         CGS_ARTIST_FILE, 10815);
    CGS_ASSERT_STREAM_AT(mbAllowDivergentBehaviour || lpParamNeedToSlowData->miBehaviour != 2,
                         "Param " << luParam << " decided on divergent behaviour " << static_cast<s32>(lpParamNeedToSlowData->miBehaviour),
                         CGS_ARTIST_FILE, 10818);

    lpParam->miBehaviour   = lpParamNeedToSlowData->miBehaviour;
    lpParam->mfStopDist    = lpParamNeedToSlowData->mfStopDist;
    lpParam->mfTargetSpeed = lpParamNeedToSlowData->mfTargetSpeed;

    if (lpParam->IsQueueing() && mbAllowDivergentBehaviour)
    {
        lpParam->mfTimeQueueing += mfSimTimeSinceLastDecision;
    }
    else
    {
        lpParam->mfTimeQueueing = 0.0f;
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CalcRaceCarOnStartGridFuzzyScores   (233 insns)
//
// ABI: r3 this, r4 luParam, r5..r9 the five outputs in declaration order. The one caller,
// UpdateParam_CheckIfNeedToSlow, seeds all five with KF_MAX_FLOAT before the call and reads them
// back after it, so an output this function does not write keeps that seed.
//
//   * mbGameModeClearsTraffic clear: nothing is written.
//   * The grid search: among the slots inside the param's cone (origin its LERPED position, its
//     direction, cos 0.984, 100 m, no vertical squish) take the nearest. Strictly nearer only, so
//     the first of two equal slots wins, and a NaN distance never wins.
//   * No slot found (the nearest is still the zero vector): nothing is written.
//   * Otherwise the slot is a stationary race car: distance and height along the param's own
//     direction and up, closing speed = the param's velocity along the unit separation, lane
//     position and speed-in-our-lane zero. Each result is a dot product broadcast to all four
//     lanes.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CalcRaceCarOnStartGridFuzzyScores(u32 luParam,
                                                           VecFloat& lfRCDistance,
                                                           VecFloat& lfRCHeight,
                                                           VecFloat& lfRCClosingSpeed,
                                                           VecFloat& lfRCLanePos,
                                                           VecFloat& lfRCSpeedInOurLane) const
{
    CGS_ASSERT_AT(mbAtStartLineSoProtectRaceCarsFromTraffic, "mbAtStartLineSoProtectRaceCarsFromTraffic", KAC_ARTIST_ASSERT_SOURCE, 10851);

    if (mbGameModeClearsTraffic)
    {
        CGS_ASSERT_STREAM_AT(muNumberOfParticipantsInCurrentEvent != 0,
                             "There should have been at least one car starting this event!", KAC_ARTIST_ASSERT_SOURCE, 10855);

        const ParamTransform* lpParamTransform = GetParamTransform(luParam);

        f32     lfNearestDistance        = rw::math::fpu::MAX_FLOAT;
        Vector3 lNearestStartingPosition = rw::math::vpu::GetVector3_Zero();

        for (u8 luiIndex = 0; luiIndex < muNumberOfParticipantsInCurrentEvent; ++luiIndex)
        {
            CGS_ASSERT_AT(maEventGridStartPositions[luiIndex] != rw::math::vpu::GetVector3_Zero(),
                          "maEventGridStartPositions[luiIndex] != RwMath::GetVector3_Zero()", KAC_ARTIST_ASSERT_SOURCE, 10865);

            // 0x984 / 100 m / no vertical squish: 0x820BC7AC, 0x820BA5C8, 0x82001C98.
            bool lbIsCurrentRaceCarPositionWithinTrafficCone =
                IsPointWithinSquishedCone(lpParamTransform->GetLerpedPos(),
                                          lpParamTransform->GetDirection(),
                                          0.984f, 100.0f, 1.0f,
                                          maEventGridStartPositions[luiIndex]);

            if (lbIsCurrentRaceCarPositionWithinTrafficCone == true)
            {
                Vector3 lDiff = maEventGridStartPositions[luiIndex] - lpParamTransform->GetLerpedPos();
                f32     lfDistance = rw::math::vpu::Magnitude(lDiff);

                if (lfDistance < lfNearestDistance)
                {
                    lfNearestDistance        = lfDistance;
                    lNearestStartingPosition = maEventGridStartPositions[luiIndex];
                }
            }
        }

        if (lNearestStartingPosition != rw::math::vpu::GetVector3_Zero())
        {
            Vector3 lDiff = lNearestStartingPosition - lpParamTransform->GetLerpedPos();

            lfRCDistance = rw::math::vpu::Dot(lDiff, lpParamTransform->GetDirection());
            lfRCHeight   = rw::math::vpu::Dot(lDiff, lpParamTransform->CalcUp());
            lfRCLanePos  = rw::math::vpu::GetVecFloat_Zero();

            // The grid slot does not move, so the closing velocity is the param's own.
            Vector3 lParamLinearVel = lpParamTransform->GetDirection() * lpParamTransform->GetSpeed();
            Vector3 lClosingVel     = lParamLinearVel;
            Vector3 lRCDirection    = rw::math::vpu::Normalize(lDiff);

            lfRCClosingSpeed   = rw::math::vpu::Dot(lRCDirection, lClosingVel);
            lfRCSpeedInOurLane = rw::math::vpu::GetVecFloat_Zero();
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_CalcAcceleration  @0x827172B8  (.cpp 10998..11030)
//
// The behaviour switch: NORMAL closes on the lane speed limit, the five slowing behaviours
// solve v^2 = u^2 + 2as for the target speed at the stop distance, and behaviour 0
// (SLOWING_FOR_CRASH) is a fixed-rate ramp.
//
// Divergent behaviour first adjusts the speed cap/scale. Showtime proximity and
// slam/extreme-swerve recovery are exclusive arms (0x8271749C skips the latter).
// Their dynamic constants are recovered from the initializers at 0x82C66B30..0x82C66BE8.
//   * ✅ switch case 0 @0x82717844 -- NO LONGER A BLOCKER, AND THE ANSWER IS THE OPPOSITE OF
//     WHAT THE NOTE THAT STOOD HERE PREDICTED (2026-08-28). It said, of flt_8300C958 /
//     flt_8300C95C: "reads 0.0 in the image and is therefore NOT its runtime value... ⛔ Do
//     not take the image's 0.0". Walked to the end, the chain says the console's OWN runtime
//     value is 0.0, for a reason the image alone cannot show -- a static-initialisation-ORDER
//     bug in the shipped game.
//
//     The arm is  accel = clamp(flt_8300C958 - mfSpeed, -flt_8300C95C, +flt_8300C95C)
//     (fsubs/fsel/fsel @0x82717888..0x82717898), and the two constants are dyn-init:
//         @0x82C66BF0  flt_8300C958 = flt_830180B0 * flt_820BA4E0(80.0f)
//         @0x82C66C10  flt_8300C95C = flt_830180B0 * flt_820BA86C( 2.0f)
//         @0x82C6D0C0  flt_830180B0 = flt_82001C98(1.0f) / flt_82F31928(0.44703999f)
//                                   = 2.2369363f, i.e. m/s -> mph.
//     ⭐ BUT THE INITIALISER TABLE ORDERS THEM THE WRONG WAY ROUND. The CRT walks its
//     function-pointer array ASCENDING, and in it
//         0x82CD2400 -> 0x82C66BF0   (writes flt_8300C958)
//         0x82CD2404 -> 0x82C66C10   (writes flt_8300C95C)
//         0x82CD2C3C -> 0x82C6D0C0   (writes flt_830180B0)   <-- 527 entries LATER
//     so both products are computed while flt_830180B0 is still its image 0.0. The console
//     therefore runs this arm with 0.0f and 0.0f, and
//         clamp(0 - mfSpeed, -0, +0) == 0
//     for any speed >= 0. The reconstruction below writes the console's expression with the
//     console's constants rather than a bare `0.0f`, so the zero is a RESULT and not a
//     placeholder.
//     ⛔ DO NOT "FIX" THE CONSTANTS TO 178.955f / 4.4739f. That is what the values would be
//     if the initialisers ran in source order, and it is not what the shipped game does: it
//     would give a stopped chain-crashing car +4.47 m/s^2 of acceleration -- the arm would
//     ACCELERATE the car it is supposed to be slowing.
//   * The lane block for the OTHER gate in this file is no longer unknown:
//         unk_8300CBB0 == { 50.0f, 0.707099974f, 0.0f, 0.0f }  (thunk @0x82C66360)
//     built from flt_820BA5C0(50.0) and flt_8200D514(0.70710) with two zero lanes.
// ----------------------------------------------------------------------------
f32 TrafficEntityModule::UpdateParams_CalcAcceleration(
        u32 luParam,
        const Param* lpParam,
        const Section* lpSection,
        const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lVehicles_Alive_And_Physical) const
{
    f32 lfAcceleration;
    f32 lfSectionSpeed     = mfSpeedMultiplier * lpSection->mfSpeed;   // +0x72880 * section+0x24
    f32 lfTargetSpeedScale = 1.0f;
    f32 lfMaxSpeed         = 500.0f;   // 0x8200A034

    if (AllowDivergentBehaviour())
    {
        if (mbPlayingShowtimeMode && meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            const ParamTransform* lpParamTransform = GetParamTransform(luParam);
            const Vector3 lDiff = mRaceCarState.maActiveRaceCarPositions[meLocalPlayerIndex] - lpParamTransform->GetLerpedPos();
            Vector3 lDir;
            const VecFloat lfDist = rw::math::vpu::NormalizeReturnMagnitude(lDiff, lDir);
            const VecFloat lfDot  = rw::math::vpu::Dot(lDir, lpParamTransform->GetDirection());

            // The traffic towards the player is the faster, and the traffic near the player the slower.
            const VecFloat lfDirSpeed = KF_CALCACCEL_SHOWTIME_MIN_SPEED_SCALE
                + (KF_CALCACCEL_SHOWTIME_MAX_SPEED_SCALE - KF_CALCACCEL_SHOWTIME_MIN_SPEED_SCALE)
                  * ((lfDot + rw::math::vpu::GetVecFloat_One()) * rw::math::vpu::GetVecFloat_Half());

            const VecFloat lfDistScale = rw::math::vpu::Clamp(lfDist * KF_CALCACCEL_SHOWTIME_DIST_TO_SLOW_RECIP,
                                                              rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
            const VecFloat lfDistSpeed = KF_CALCACCEL_SHOWTIME_MIN_NEAR_SPEED_SCALE
                + (rw::math::vpu::GetVecFloat_One() - KF_CALCACCEL_SHOWTIME_MIN_NEAR_SPEED_SCALE) * lfDistScale;

            lfMaxSpeed = rw::math::vpu::Min(lfDirSpeed, lfDistSpeed) * lfSectionSpeed;
        }
        else if (lVehicles_Alive_And_Physical.IsBitSet(luParam))
        {
            const Vehicle* lpVehicle = GetVehicle(luParam);
            if (lpVehicle->IsRecoveringFromSlam() || lpVehicle->IsExtremeSwerving())
            {
                const ParamTransform* lpParamTransform = GetParamTransform(luParam);
                const Vector3 lDiff = GetVehicleTransform(luParam).Pos() - lpParamTransform->GetLerpedPos();
                // PS3 has no such ramp, so no build names these two. ARTIST divides before it tests the distance (0x82717634..0x82717650).
                const f32 lfDist  = rw::math::vpu::Dot(lDiff, lpParamTransform->GetDirection());
                const f32 lfScale = (lfDist - KF_CALCACCEL_MIN_MULT_SPEED_DIST)
                                  / (KF_CALCACCEL_MAX_MULT_SPEED_DIST - KF_CALCACCEL_MIN_MULT_SPEED_DIST);

                if (lfDist <= KF_CALCACCEL_MIN_DIST_FOR_NO_SCALE || lfDist >= 0.0f)
                {
                    lfTargetSpeedScale = rw::math::fpu::Clamp(lfScale, KF_CALCACCEL_MIN_MULT, KF_CALCACCEL_MAX_MULT);
                }

                lfMaxSpeed = KF_CALCACCEL_MAX_SCALED_SPEED;
            }
        }
    }

    switch (lpParam->miBehaviour)
    {
        case Param::KI_BEHAVIOUR_NORMAL:
        {
            lfSectionSpeed *= lfTargetSpeedScale;
            lfSectionSpeed = rw::math::fpu::Clamp(lfSectionSpeed, 0.0f, lfMaxSpeed);
            lfAcceleration = rw::math::fpu::Clamp(lfSectionSpeed - lpParam->mfSpeed,
                                                  mTweakValues.GetMinNormalAcceleration(), mTweakValues.GetMaxNormalAcceleration());
            break;
        }

        case Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION:
        case Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION:
        case Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR:
        case 4:
        case 5:
        {
            CGS_ASSERT_AT(AllowDivergentBehaviour() || lpParam->miBehaviour != Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION,
                          "AllowDivergentBehaviour() || lpParam->miBehaviour != Param::E_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION",
                          CGS_ARTIST_FILE, 10998);
            CGS_ASSERT_AT(AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic ||
                              lpParam->miBehaviour != Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION,
                          "AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic || "
                          "lpParam->miBehaviour != Param::E_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION", CGS_ARTIST_FILE, 10999);
            CGS_ASSERT_AT(AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic ||
                              lpParam->miBehaviour != Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR,
                          "AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic || "
                          "lpParam->miBehaviour != Param::E_BEHAVIOUR_FOLLOWING_RACE_CAR", CGS_ARTIST_FILE, 11000);

            if (lpParam->mfStopDist >= mTweakValues.GetMinStopDist())
            {
                lfSectionSpeed = rw::math::fpu::Clamp(lpParam->mfTargetSpeed * lfTargetSpeedScale, 0.0f, lfMaxSpeed);
                lfAcceleration = rw::math::fpu::Clamp((lfSectionSpeed * lfSectionSpeed - lpParam->mfSpeed * lpParam->mfSpeed)
                                                          / (2.0f * lpParam->mfStopDist),
                                                      mTweakValues.GetMinAcceleration(), mTweakValues.GetMaxAcceleration());
            }
            else
            {
                lfAcceleration = mTweakValues.GetMinAcceleration();
            }
            break;
        }

        case Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH:
        {
            CGS_ASSERT_AT(AllowDivergentBehaviour(), "AllowDivergentBehaviour()", CGS_ARTIST_FILE, 11021);
            lfAcceleration = rw::math::fpu::Clamp(KF_CALCACCEL_MAX_SYMP_CRASH_SPEED - lpParam->mfSpeed,
                                                  -KF_CALCACCEL_MAX_SYMP_CRASH_ACCEL, KF_CALCACCEL_MAX_SYMP_CRASH_ACCEL);
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Bad state in param behaviour " << static_cast<s32>(lpParam->miBehaviour), CGS_ARTIST_FILE, 11030);
            lfAcceleration = 0.0f;
            break;
    }

    return lfAcceleration;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_CalcDesiredSpeed  @0x82717928  (.cpp 11059)
//
// Integrates one decision frame of the acceleration the arm below picks. lpHull is on the
// console signature but the body never reads it.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_CalcDesiredSpeed(
        u32 luParam,
        const Section* lpSection,
        const Hull* lpHull,
        const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lrAvoidSet)
{
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2350);
    (void)lpHull;

    Param* lpParam = &maParams[luParam];

    CGS_ASSERT_AT(mbAllowDivergentBehaviour || lpParam->miBehaviour != 0,
               "AllowDivergentBehaviour() || "
               "( lpParam->miBehaviour != Param::E_BEHAVIOUR_SLOWING_FOR_CRASH )",
               KAC_ARTIST_ASSERT_SOURCE, 11059);

    const f32 lfAcceleration =
        UpdateParams_CalcAcceleration(luParam, lpParam, lpSection, lrAvoidSet);

    lpParam->mfLastSpeed    = lpParam->mfSpeed;
    lpParam->mfAcceleration = lfAcceleration;

    // rwmath fpu Max<float> (fsel, ARTIST 0x827179F8): a NaN speed comes back as 0.
    f32 lfSpeed = rw::math::fpu::Max(mfSimTimeSinceLastDecision * lfAcceleration + lpParam->mfSpeed, 0.0f);
    if (lfAcceleration <= 0.0f && lfSpeed < mTweakValues.GetMinSpeedForCutoff())
    {
        lfSpeed = 0.0f;
    }
    lpParam->mfSpeed = lfSpeed;

    if (lfAcceleration < -0.6f /* 0x820BC9D4 */ ||
        (lfSpeed < 2.5f /* 0x82005548 */ && lfAcceleration <= 0.0f))
    {
        lpParam->mxEffectAndHistoryState |= KX_EFFECT_BRAKING;
    }
    else
    {
        lpParam->mxEffectAndHistoryState &= static_cast<u8>(~KX_EFFECT_BRAKING);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParam_CheckIfNeedToSlow  @0x82738468  (.cpp 10979..11175)
//
// Builds the three fuzzy input vectors for one param and hands them to
// UpdateParams_PrecalcBehaviourParams. Lane names are the DWARF locals at .cpp 11028..11030.
//
// The three vperm control vectors the console uses are recovered, not guessed:
//   unk_82CDA3C0 = 00 01 02 03 | 00 01 02 03 | 00 01 02 03 | 14 15 16 17
//   unk_82CDA400 = 08 09 0A 0B | 1C 1D 1E 1F | 00 01 02 03 | 00 01 02 03
// with `vsldoi128 v126, v11, v13, 8` those two assemble
// {RCDistance, RCHeight, RCClosingSpeed, RCLanePos} -- i.e. cone A lane for lane.
// unk_8327F140 is the ENGINE-WIDE SetLane permute table. INFERRED, not read: the table is
// all zeros in the image (dyn-init, written at 0x82C741C8), so the lane mapping comes from
// FuzzyEnvelopeSet4::SetEnvelope @0x827526C0's `slwi r9, r28, 6` stride, not from the data.
// On that inference the +0x00 / +0x40 / +0x80 loads are SetLane<0/1/2> on cone C.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParam_CheckIfNeedToSlow(
        u32 luParam,
        const Hull* lpHull,
        u32 luSection,
        const Section* lpSection,
        const CgsContainers::Array<PhysicalVehicleInfo, KU_MAX_PHYSICAL_VEHICLES_TO_CACHE>* lpPhysicalVehicleArray)
{
    CGS_ASSERT_AT(lpPhysicalVehicleArray != 0, "lpPhysicalVehicleArray", CGS_ARTIST_FILE, 11110);

    Param* lpParam = GetParam(luParam);
    Vector3 lParamPos = GetDeterministicParamPos(luParam);
    f32 lfStoplineStopDist = rw::math::fpu::MAX_FLOAT;
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", CGS_ARTIST_FILE, 11115);
    ParamNeedToSlowData* lpNeedToSlowData = &maParamNeedToSlowData[luParam];

    DoesParamNeedToStopForStopline(luParam, luSection, lpSection, lpHull, &lfStoplineStopDist);

    f32 lfNextParamDist;
    f32 lfParamLookaheadDist = rw::math::fpu::Max(lpParam->mfSpeed * KF_PARAM_NEXT_PARAM_TIME_THRESHOLD,
                                                  KF_PARAM_MIN_NEXT_PARAM_DIST_THRESHOLD) * 1.5f;   // 0x820BA5DC
    u32 luNextParam = FindNearestParamInFront(luParam, lfParamLookaheadDist, &lfNextParamDist);

    if (mbAllowDivergentBehaviour)
    {
        if (luNextParam != KU_INVALID_PARAM &&
            mVehicleSoaData.mPhysicalVehiclesTryingToRecover.IsBitSet(luNextParam))
        {
            luNextParam = KU_INVALID_PARAM;
        }

        if (mbDEBUGPick_DontStopForPickedVehicle && luNextParam == muDEBUGPickedVehicle)
        {
            luNextParam = KU_INVALID_PARAM;
        }
    }

    lpNeedToSlowData->muParamInFront = static_cast<u16>(luNextParam);
    lpNeedToSlowData->mfNextParamDist = lfNextParamDist;

    Vector4 lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos;
    Vector4 lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane(KF_MAX_FLOAT);
    Vector4 lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W(KF_MAX_FLOAT);

    {
        f32 lfTLDistanceFPU = lfStoplineStopDist;
        f32 lfNPDistanceFPU = rw::math::fpu::MAX_FLOAT;
        f32 lfNPClosingSpeedFPU = rw::math::fpu::MAX_FLOAT;
        if (luNextParam != KU_INVALID_PARAM)
        {
            lfNPDistanceFPU = rw::math::fpu::Max(lfNextParamDist - lpParam->mfFrontDist - KF_PARAM_AVOIDANCE_BIAS -
                                                     lpParam->mfRandomVal * KF_PARAM_SPACE_FACTOR, 0.0f);
            const Param* lpNextParam = GetParam(luNextParam);
            lfNPClosingSpeedFPU = lpParam->mfSpeed - lpNextParam->mfSpeed;
        }
        lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane.SetX(lfTLDistanceFPU);
        lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane.SetY(lfNPDistanceFPU);
        lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane.SetZ(lfNPClosingSpeedFPU);
    }

    const VecFloat KF_PHYSICAL_INTEREST_CONE_ANGLE(0.7071f);   // 0x8200D514
    const VecFloat KF_PHYSICAL_INTEREST_CONE_LENGTH(30.0f);    // 0x820BA5E8
    const VecFloat KF_PHYSICAL_INTEREST_CONE_RECIP_Y(2.5f);    // 0x82005548

    {
        VecFloat lfRCDistance = KF_MAX_FLOAT;
        VecFloat lfRCHeight = KF_MAX_FLOAT;
        VecFloat lfRCClosingSpeed = KF_MAX_FLOAT;
        VecFloat lfRCLanePos = KF_MAX_FLOAT;
        VecFloat lfRCSpeedInOurLane = KF_MAX_FLOAT;

        if (mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic)
        {
            if (!mbAtStartLineSoProtectRaceCarsFromTraffic)
            {
                const Vehicle* lpVehicle = GetVehicle(luParam);
                if (!lpVehicle->IsAlive() || !lpVehicle->IsExtremeSwerving())
                {
                    const ParamTransform* lpParamTransform = GetParamTransform(luParam);
                    u32 luBestVehicle = 0xFFFFFFFFu;
                    VecFloat lfBestScore = KF_MAX_FLOAT;

                    for (u32 luPhysicalVehicle = 0; luPhysicalVehicle < lpPhysicalVehicleArray->GetLength(); ++luPhysicalVehicle)
                    {
                        Vector3 lTargetPos = lpPhysicalVehicleArray->GetItem(luPhysicalVehicle).mPositionAndImportance.GetVector3();
                        if (IsPointWithinSquishedCone(lpParamTransform->GetDeterministicPos(),
                                                      lpParamTransform->GetDirection(),
                                                      KF_PHYSICAL_INTEREST_CONE_ANGLE,
                                                      KF_PHYSICAL_INTEREST_CONE_LENGTH,
                                                      KF_PHYSICAL_INTEREST_CONE_RECIP_Y,
                                                      lTargetPos))
                        {
                            Vector3 lDiff = lTargetPos - lpParamTransform->GetDeterministicPos();
                            VecFloat lfImportance = lpPhysicalVehicleArray->GetItem(luPhysicalVehicle).mPositionAndImportance.GetPlus();
                            VecFloat lfScore = rw::math::vpu::MagnitudeSquared(lDiff) * lfImportance;
                            if (lfScore < lfBestScore)
                            {
                                lfBestScore = lfScore;
                                luBestVehicle = luPhysicalVehicle;
                            }
                        }
                    }

                    if (luBestVehicle != 0xFFFFFFFFu)
                    {
                        const PhysicalVehicleInfo& lInfo = lpPhysicalVehicleArray->GetItem(luBestVehicle);
                        Vector3 lDiff = lInfo.mPositionAndImportance.GetVector3() - lpParamTransform->GetDeterministicPos();

                        lfRCDistance = rw::math::vpu::Dot(lDiff, lpParamTransform->GetDirection());
                        lfRCLanePos = rw::math::vpu::Dot(lDiff, lpParamTransform->GetRight());
                        lfRCHeight = rw::math::vpu::Dot(lDiff, lpParamTransform->CalcUp());

                        VecFloat lfAlignment = rw::math::vpu::Abs(rw::math::vpu::Dot(lpParamTransform->GetRight(), lInfo.mRight));
                        lfRCLanePos *= rw::math::vpu::Lerp(rw::math::vpu::GetVecFloat_Half(), rw::math::vpu::GetVecFloat_One(), lfAlignment);

                        Vector3 lParamLinearVel = lpParamTransform->GetDirection() * lpParamTransform->GetSpeed();
                        Vector3 lClosingVel = lParamLinearVel - lInfo.mLinearVelocity;
                        Vector3 lRCDirection = rw::math::vpu::Normalize(lDiff);
                        lfRCClosingSpeed = rw::math::vpu::Dot(lRCDirection, lClosingVel);
                        lfRCSpeedInOurLane = rw::math::vpu::Dot(lpParamTransform->GetDirection(), lInfo.mLinearVelocity);
                    }
                }
            }
            else
            {
                CalcRaceCarOnStartGridFuzzyScores(luParam, lfRCDistance, lfRCHeight, lfRCClosingSpeed, lfRCLanePos, lfRCSpeedInOurLane);
            }
        }

        lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos.Set(lfRCDistance, lfRCHeight, lfRCClosingSpeed, lfRCLanePos);
        lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane.SetW(lfRCSpeedInOurLane);
    }

    lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[0] =
        lpParam->mfTimeQueueing + lpParam->mfRandomVal * KF_NEED_TO_SLOW_IMPATIENCE_MODIFIER;

    // One statement on PS3 (:11152); zero is the fall-through arm (0x82738BC4).
    lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[2] =
        (lpParam->miBehaviour != Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION) ? rw::math::vpu::GetVecFloat_Zero()
                                                                                 : VecFloat(KF_NEED_TO_SLOW_DRIVE_AROUND_STICKINESS);

    if (lpParam->miBehaviour == Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION ||
        lpParam->miBehaviour == Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR)
    {
        lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[1] = rw::math::vpu::GetVecFloat_One();
    }
    else if (lpParam->miBehaviour == 5 && luNextParam != KU_INVALID_PARAM)
    {
        const Param* lpNextParam = GetParam(luNextParam);
        s32 liNextParamBehaviour = lpNextParam->miBehaviour;
        if (liNextParamBehaviour == Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION ||
            liNextParamBehaviour == Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR)
        {
            lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[1] = rw::math::vpu::GetVecFloat_One();
        }
        else
        {
            lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[1] = rw::math::vpu::GetVecFloat_Zero();
        }
    }
    else
    {
        lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W[1] = rw::math::vpu::GetVecFloat_Zero();
    }

    UpdateParams_PrecalcBehaviourParams(luParam, lpSection, lpHull,
                                        lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos,
                                        lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane,
                                        lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W);
}

// DWARF BrnTrafficEntityModule.cpp:414. ARTIST CRT initialiser 0x82C66FA0 reads
// 36.0 at 0x82093AB4, 4.0 at 0x820BA8DC and zero at 0x82001CC0 into 0x8300CAC0.
// (the vector now sits with the file's other namespace-scope constants at the top of this file, DWARF order.)

// ARTIST 0x82717A70. The offline check uses the vehicle transforms once the lane positions
// are close. Synchronized traffic uses the tighter threshold on the lane positions alone.
void TrafficEntityModule::UpdateParam_CheckIfInsideParamInFront(u32 luParam)
{
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", KAC_ARTIST_ASSERT_SOURCE, 11335);
    Param* lpParam = GetParam(luParam);
    CGS_ASSERT_AT(lpParam != NULL, "lpParam", KAC_ARTIST_ASSERT_SOURCE, 11341);
    const Vector3 lParamPos = GetDeterministicParamPos(luParam);
    const ParamNeedToSlowData* lpNeedToSlowData = &maParamNeedToSlowData[luParam];
    if (lpNeedToSlowData->muParamInFront == KU_INVALID_PARAM)
    {
        return;
    }

    const Vector3 lParamInFrontPos = GetDeterministicParamPos(lpNeedToSlowData->muParamInFront);
    const Vector3 lDiff = lParamInFrontPos - lParamPos;
    const VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lDiff);
    if (lfDistSq < kfParamInsideFront_DistSqParam_DistSqVehicle_OnlineDistSqParam_W.GetX())
    {
        if (mbAllowDivergentBehaviour)
        {
            const Matrix44Affine lVehicleXForm = GetVehicleTransform(luParam);
            const Matrix44Affine lVehicleInFrontXForm = GetVehicleTransform(lpNeedToSlowData->muParamInFront);
            const Vector3 lVehicleDiff = lVehicleInFrontXForm.Pos() - lVehicleXForm.Pos();
            const VecFloat lfVehicleDistSq = rw::math::vpu::MagnitudeSquared(lVehicleDiff);
            if (lfVehicleDistSq < kfParamInsideFront_DistSqParam_DistSqVehicle_OnlineDistSqParam_W.GetY())
            {
                lpParam->SetShouldBeRemoved();
            }
        }
        else if (lfDistSq < kfParamInsideFront_DistSqParam_DistSqVehicle_OnlineDistSqParam_W.GetZ())
        {
            lpParam->SetShouldBeRemoved();
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::DoesParamNeedToStopForStopline  @0x827249F8  (.cpp 11690..11840)
//
// True when a RED stop line lies within KF_STOP_LINE_REACTION_DISTANCE ahead of the param,
// with the distance to it in *lpfOutStopDist. The param caches its next stop line
// (muNextStopLineIndex / mfNextStopLineParam) and only re-scans once it has driven past it.
// Structure matches the LegacySrc reference except for the
// divergent-behaviour head arm, which retail adds.
// ----------------------------------------------------------------------------
bool TrafficEntityModule::DoesParamNeedToStopForStopline(u32 luParam,
                                                         u32 luSectionIndex,
                                                         const Section* lpSection,
                                                         const Hull* lpHull,
                                                         f32* lpfOutStopDist) const
{
    CGS_ASSERT(lpHull->GetSection(luSectionIndex) == lpSection,
               "lpHull->GetSection( luSection ) == lpSection");             // .cpp 11698
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H, 2365);         // .h 2365

    Param* const lpParam = const_cast<Param*>(&maParams[luParam]);

    // 0x82724A90..0x82724AE8 -- a slammed or extreme-swerving car ignores stop lines.
    if (mbAllowDivergentBehaviour)
    {
        const Vehicle* const lpVehicle = GetVehicle(luParam);
        if (lpVehicle->IsAlive() &&
            (lpVehicle->IsRecoveringFromSlam() || lpVehicle->IsExtremeSwerving()))
        {
            return false;
        }
    }

    u32 luStopline      = lpParam->muNextStopLineIndex;
    f32 lfStoplineParam = lpParam->mfNextStopLineParam;
    u32 luStoplineSegment;

    if (luStopline == KU_UNKNOWN_STOPLINE || lfStoplineParam <= lpParam->mfParamAlong)
    {
        luStopline = lpSection->FindNextStopLineIndex(lpParam->mfParamAlong, lpHull);

        if (luStopline == KU_INVALID_STOPLINE)
        {
            lfStoplineParam   = rw::math::fpu::MAX_FLOAT;
            luStoplineSegment = 0xFFFFFFFFu;
        }
        else
        {
            const StopLine* const lpStopline = lpHull->GetStopLine(luStopline);
            lfStoplineParam   = StopLine::ConvertToFloat(lpStopline->GetParameterAlongSection());
            luStoplineSegment = lpStopline->GetSegmentAlongSection();
        }

        lpParam->mfNextStopLineParam = lfStoplineParam;
        lpParam->muNextStopLineIndex = static_cast<u8>(luStopline);
    }
    else
    {
        // 0x82724B70 -- the cached param is the 8.8 value in float form, so its integer part
        // is the segment (the console re-reads the same stack slot's high word).
        luStoplineSegment = static_cast<u32>(lfStoplineParam);
    }

    CGS_ASSERT(lpHull->GetSection(luSectionIndex) == lpSection,
               "lpHull->GetSection( luSection ) == lpSection");             // .cpp 11751

    const f32* const lpafRungLengths = lpHull->GetRungLengthsForSection(luSectionIndex);

    f32 lfStopLineAlongSection = 0.0f;

    if (luStopline != KU_INVALID_STOPLINE)
    {
        CGS_ASSERT_AT(luStopline != KU_UNKNOWN_STOPLINE, "luStopline != KU_UNKNOWN_STOPLINE", CGS_ARTIST_FILE, 11755);

        const HullRuntime* const lpHullRuntime = GetHullRuntime(lpParam->muHullIndex);
        if (!lpHullRuntime->IsStoplineRed(luStopline))
        {
            return false;
        }

        lfStopLineAlongSection =
            lpSection->CalcDistanceAlongSection(lfStoplineParam, luStoplineSegment, lpafRungLengths);
        CGS_ASSERT(lfStopLineAlongSection >= -0.1f,
                   "Stopline is at a negative position along is section");  // .cpp 11764
    }
    else
    {
        // 0x82724D04 -- nothing on this section, so look one section down each queued plan.
        const f32 lfDistFromEndOfSection =
            lpSection->CalcDistanceFromEndOfSection(lpParam->mfParamAlong, lpParam->muCurrentSegment,
                                                    lpafRungLengths);
        CGS_ASSERT(lfDistFromEndOfSection >= -0.1f,
                   "Param is well beyond the end of its section");          // .cpp 11770

        if (lfDistFromEndOfSection >= KF_STOP_LINE_REACTION_DISTANCE)
        {
            return false;
        }

        for (u32 luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
        {
            const ParamPlan* const lpPlan = GetParamPlan(luParam, luPlan);
            CGS_ASSERT_AT(lpPlan != 0, "lpPlan", CGS_ARTIST_FILE, 11781);                              // .cpp 11781

            if (lpPlan->muType != ParamPlan::E_TYPE_CHANGE_SECTION ||
                lpPlan->mChangeSectionData.muNewHull == KU_INVALID_HULL)
            {
                if (lpPlan->muType == ParamPlan::E_TYPE_NONE)
                {
                    return false;
                }
                continue;
            }

            const Hull* const    lpNextHull    = GetHull(lpPlan->mChangeSectionData.muNewHull);
            const Section* const lpNextSection =
                lpNextHull->GetSection(lpPlan->mChangeSectionData.muNewSection);

            luStopline = lpNextSection->FindNextStopLineIndex(0.0f, lpNextHull);
            if (luStopline == KU_INVALID_STOPLINE)
            {
                continue;
            }

            const HullRuntime* const lpNextHullRuntime =
                GetHullRuntimeSafe(lpPlan->mChangeSectionData.muNewHull);
            if (lpNextHullRuntime == 0 || !lpNextHullRuntime->IsStoplineRed(luStopline))
            {
                return false;
            }

            const StopLine* const lpStopline = lpNextHull->GetStopLine(luStopline);
            lfStoplineParam = StopLine::ConvertToFloat(lpStopline->GetParameterAlongSection());

            lfStopLineAlongSection = lpNextSection->CalcDistanceAlongSection(
                lfStoplineParam, lpStopline->GetSegmentAlongSection(),
                lpNextHull->GetRungLengthsForSection(lpPlan->mChangeSectionData.muNewSection));
            CGS_ASSERT(lfStopLineAlongSection >= -0.1f,
                       "Stopline is at a negative position along is section");   // .cpp 11805

            lfStopLineAlongSection += lpSection->mfLength;
            break;
        }

        if (luStopline == KU_INVALID_STOPLINE)
        {
            return false;
        }
    }

    CGS_ASSERT(lpHull->GetSection(luSectionIndex) == lpSection,
               "lpHull->GetSection( luSection ) == lpSection");             // .cpp 11827

    const f32 lfParamAlongSection =
        lpSection->CalcDistanceAlongSection(lpParam->mfParamAlong, lpParam->muCurrentSegment,
                                            lpafRungLengths);
    CGS_ASSERT(lfParamAlongSection >= -0.1f,
               "Param is at a negative position along is section");         // .cpp 11829

    const f32 lfCarFromStopLine = lfStopLineAlongSection - lfParamAlongSection;
    CGS_ASSERT(lfCarFromStopLine >= 0.0f, "Next stopline was behind param"); // .cpp 11832

    if (lfCarFromStopLine >= KF_STOP_LINE_REACTION_DISTANCE)
    {
        return false;
    }

    *lpfOutStopDist = lfCarFromStopLine;
    return true;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::FindNearestParamInFront  @0x82725060  (.cpp 11855..12070)
//
// Nearest param ahead of luParam within lfMaxDist, in four passes: the param's own list
// successor, every forward section, those sections' own forward sections (the "extra" list,
// up to 9) and their merging (backward) sections (up to 3). Each candidate scores as its
// mfBackDist plus the arc distance to it.
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindNearestParamInFront(u32 luParam, f32 lfDistanceLimit,
                                                 f32* lpfOutDistance) const
{
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 11855);
    CGS_ASSERT_AT(lpfOutDistance != 0, "lpfOutDistance", CGS_ARTIST_FILE, 11856);

    f32 lfMinDistance  = lfDistanceLimit;
    u32 luNearestParam = KU_INVALID_PARAM;

    const Param*   lpParam          = GetParam(luParam);
    u32            luCurrentHull    = lpParam->muHullIndex;
    u32            luCurrentSection = lpParam->muSectionIndex;
    const Hull*    lpHull           = GetHull(luCurrentHull);
    const Section* lpSection        = lpHull->GetSection(luCurrentSection);

    // 1) the list successor, if it is still on our own section.
    const ParamListNode* lpParamNode = GetParamListNode(luParam);
    u32                  luNextParam = lpParamNode->muNextParam;
    if (luNextParam != KU_INVALID_PARAM)
    {
        const Param* lpNextParam = GetParam(luNextParam);
        if (lpNextParam->muHullIndex == lpParam->muHullIndex && lpNextParam->muSectionIndex == lpParam->muSectionIndex)
        {
            f32 lfDistance = lpSection->CalcSignedDistanceAlongSection(
                lpParam->GetParamAlong(), lpParam->muCurrentSegment, lpNextParam->GetParamAlong(), lpNextParam->muCurrentSegment,
                lpHull->GetRungLengthsForSection(luCurrentSection));
            CGS_ASSERT_AT(lfDistance >= 0.0f, "lfDistance >= 0.0f", CGS_ARTIST_FILE, 11885);

            if (lpNextParam->mfBackDist + lfDistance < lfDistanceLimit)
            {
                lfMinDistance  = lpNextParam->mfBackDist + lfDistance;
                luNearestParam = luNextParam;
            }
        }
    }

    // Distance from us to the end of our own lane; every later candidate measures from it.
    f32 lfDistanceFromEnd = lpSection->CalcDistanceFromEndOfSection(lpParam->GetParamAlong(), lpParam->muCurrentSegment,
                                                                    lpHull->GetRungLengthsForSection(luCurrentSection));
    if (lfDistanceFromEnd < lfDistanceLimit)
    {
        u32 luDirection;
        u32 lauExtraHullsToCheck[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        u32 lauExtraSectionsToCheck[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        f32 lafExtraSectionStartDistances[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        u32 luNumExtraSectionsToCheck = 0;
        u32 lauMergingHullsToCheck[KU_FIND_NEAREST_MAX_MERGING_SECTIONS];
        u32 lauMergingSectionsToCheck[KU_FIND_NEAREST_MAX_MERGING_SECTIONS];
        u32 luNumMergingSectionsToCheck = 0;

        // 2) every forward section of our own.
        for (luDirection = 0; luDirection < 3; ++luDirection)
        {
            u32 luNextHull = lpSection->mauForwardHulls[luDirection];
            if (luNextHull != KU_INVALID_HULL)
            {
                u32 luNextSection = lpSection->mauForwardSections[luDirection];
                CGS_ASSERT_AT(luNextSection != KU_INVALID_SECTION, "luNextSection != KU_INVALID_SECTION", CGS_ARTIST_FILE, 11925);

                const HullRuntime* lpHullRuntime = GetHullRuntimeSafe(luNextHull);
                if (lpHullRuntime != 0)
                {
                    luNextParam = lpHullRuntime->GetFirstParamInSection(luNextSection);
                    if (luNextParam != KU_INVALID_PARAM)
                    {
                        const Hull*    lpNextHull    = GetHull(luNextHull);
                        const Section* lpNextSection = lpNextHull->GetSection(luNextSection);
                        const Param*   lpNextParam   = GetParam(luNextParam);

                        f32 lfDistance = lpNextSection->CalcDistanceAlongSection(
                                             lpNextParam->GetParamAlong(), lpNextParam->muCurrentSegment,
                                             lpNextHull->GetRungLengthsForSection(luNextSection)) + lfDistanceFromEnd;
                        CGS_ASSERT_AT(lfDistance >= 0.0f, "lfDistance >= 0.0f", CGS_ARTIST_FILE, 11942);

                        if (lpNextParam->mfBackDist + lfDistance < lfMinDistance)
                        {
                            lfMinDistance  = lpNextParam->mfBackDist + lfDistance;
                            luNearestParam = luNextParam;
                        }
                    }
                }

                const Hull*    lpNextHull    = GetHull(luNextHull);
                const Section* lpNextSection = lpNextHull->GetSection(luNextSection);

                // Book that section's own forward sections for the next pass.
                if (lpNextSection->mfLength + lfDistanceFromEnd < lfDistanceLimit)
                {
                    for (u32 luNextDirection = 0; luNextDirection < 3; ++luNextDirection)
                    {
                        if (lpNextSection->mauForwardHulls[luNextDirection] != KU_INVALID_HULL)
                        {
                            CGS_ASSERT_AT(luNumExtraSectionsToCheck < KU_FIND_NEAREST_MAX_EXTRA_SECTIONS,
                                          "luNumExtraSectionsToCheck < KU_FIND_NEAREST_MAX_EXTRA_SECTIONS", CGS_ARTIST_FILE, 11970);
                            lauExtraHullsToCheck[luNumExtraSectionsToCheck]          = lpNextSection->mauForwardHulls[luNextDirection];
                            lauExtraSectionsToCheck[luNumExtraSectionsToCheck]       = lpNextSection->mauForwardSections[luNextDirection];
                            lafExtraSectionStartDistances[luNumExtraSectionsToCheck] = lpNextSection->mfLength + lfDistanceFromEnd;
                            ++luNumExtraSectionsToCheck;
                        }
                    }
                }

                // And the sections merging into it, but only from close in.
                if (lfDistanceFromEnd < KF_PARAM_MIN_MERGE_DISTANCE)
                {
                    for (s32 liBackDirection = 0; liBackDirection < 3; ++liBackDirection)
                    {
                        u32 luMergerHull = lpNextSection->mauBackwardHulls[liBackDirection];
                        if (luMergerHull != KU_INVALID_HULL)
                        {
                            u32 luMergerSection = lpNextSection->mauBackwardSections[liBackDirection];
                            CGS_ASSERT_AT(luMergerSection != KU_INVALID_SECTION, "luMergerSection != KU_INVALID_SECTION", CGS_ARTIST_FILE, 11989);
                            CGS_ASSERT_AT(luNumMergingSectionsToCheck < KU_FIND_NEAREST_MAX_MERGING_SECTIONS,
                                          "luNumMergingSectionsToCheck < KU_FIND_NEAREST_MAX_MERGING_SECTIONS", CGS_ARTIST_FILE, 11990);

                            if (luMergerSection != luCurrentSection || luMergerHull != luCurrentHull)
                            {
                                lauMergingHullsToCheck[luNumMergingSectionsToCheck]    = luMergerHull;
                                lauMergingSectionsToCheck[luNumMergingSectionsToCheck] = luMergerSection;
                                ++luNumMergingSectionsToCheck;
                            }
                        }
                    }
                }
            }
        }

        // 3) the booked extra sections.
        for (u32 luExtraSectionIndex = 0; luExtraSectionIndex < luNumExtraSectionsToCheck; ++luExtraSectionIndex)
        {
            u32 luExtraHull      = lauExtraHullsToCheck[luExtraSectionIndex];
            u32 luExtraSection   = lauExtraSectionsToCheck[luExtraSectionIndex];
            f32 lfExtraStartDist = lafExtraSectionStartDistances[luExtraSectionIndex];

            const HullRuntime* lpHullRuntime = GetHullRuntimeSafe(luExtraHull);
            if (lpHullRuntime != 0)
            {
                luNextParam = lpHullRuntime->GetFirstParamInSection(luExtraSection);
                if (luNextParam != KU_INVALID_PARAM)
                {
                    const Hull*    lpExtraHull    = GetHull(luExtraHull);
                    const Section* lpExtraSection = lpExtraHull->GetSection(luExtraSection);
                    const Param*   lpNextParam    = GetParam(luNextParam);

                    f32 lfDistance = lpExtraSection->CalcDistanceAlongSection(
                                         lpNextParam->GetParamAlong(), lpNextParam->muCurrentSegment,
                                         lpExtraHull->GetRungLengthsForSection(luExtraSection)) + lfExtraStartDist;
                    CGS_ASSERT_AT(lfDistance >= 0.0f, "lfDistance >= 0.0f", CGS_ARTIST_FILE, 12026);

                    if (lpNextParam->mfBackDist + lfDistance < lfMinDistance)
                    {
                        lfMinDistance  = lpNextParam->mfBackDist + lfDistance;
                        luNearestParam = luNextParam;
                    }
                }
            }
        }

        // 4) the merging sections. A param already stopped at a light (behaviour 4) below 5 m/s does not count.
        for (u32 luMergingSection = 0; luMergingSection < luNumMergingSectionsToCheck; ++luMergingSection)
        {
            f32 lfOtherParamDistFromEndOfLane;

            CGS_ASSERT_AT(!( lauMergingHullsToCheck[luMergingSection] == lpParam->muHullIndex
                             && lauMergingSectionsToCheck[luMergingSection] == lpParam->muSectionIndex ),
                          "!( lauMergingHullsToCheck[luMergingSection] == lpParam->muHullIndex && "
                          "lauMergingSectionsToCheck[luMergingSection] == lpParam->muSectionIndex )", CGS_ARTIST_FILE, 12050);

            luNextParam = FindFirstParamAfterPos(lauMergingHullsToCheck[luMergingSection], lauMergingSectionsToCheck[luMergingSection],
                                                 lfDistanceFromEnd, &lfOtherParamDistFromEndOfLane);
            if (luNextParam != KU_INVALID_PARAM)
            {
                f32 lfDistance = lfDistanceFromEnd - lfOtherParamDistFromEndOfLane;
                CGS_ASSERT_AT(lfDistance >= 0.0f, "lfDistance >= 0.0f", CGS_ARTIST_FILE, 12060);

                const Param* lpNextParam = GetParam(luNextParam);
                if (lpNextParam->mfBackDist + lfDistance < lfMinDistance
                    && (lpNextParam->miBehaviour != 4 || lpNextParam->mfSpeed >= KF_PARAM_MIN_SPEED_FOR_STOPPED_AT_LIGHTS))
                {
                    lfMinDistance  = lpNextParam->mfBackDist + lfDistance;
                    luNearestParam = luNextParam;
                }
            }
        }
    }

    *lpfOutDistance = lfMinDistance;
    return luNearestParam;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_IncrementParam  @0x82738C80  (.cpp 12164..12290)
//
// THE ADVANCE. Integrates s = ut + at^2/2 (u == mfLastSpeed, a == mfAcceleration, t ==
// mfSimTimeSinceLastDecision), clamped at the stopping distance while decelerating, then walks
// the param forward one lane segment at a time, taking the next planned section when it runs
// off the end. Finishes by resampling the lane frame and republishing the ParamTransform.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_IncrementParam(u32 luParam,
                                                      const Hull** lppHull,
                                                      const Section** lppSection)
{
    Param* lpParam = GetParam(luParam);
    const Hull* lpHull = *lppHull;
    const Section* lpSection = *lppSection;
    f32 lfParamAlong = lpParam->GetParamAlong();
    u32 luCurrentRung = lpParam->muCurrentSegment;
    const f32* lpaCumulativeLengths = lpHull->GetRungLengthsForSection(lpParam->muSectionIndex);
    f32 lfSegmentLength = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    u32 luNumSegments = lpSection->GetNumSegments();
    bool lbDoNeighbourUpdate;

    // s = ut + at^2/2, never past the point where the speed reaches zero.
    f32 lfOldSpeed = lpParam->mfLastSpeed;
    f32 lfAcceleration = lpParam->mfAcceleration;
    f32 lfDistToMove0 = 0.5f * (mfSimTimeSinceLastDecision * mfSimTimeSinceLastDecision * lfAcceleration) +
                        mfSimTimeSinceLastDecision * lfOldSpeed;
    f32 lfDistToMove1 = -((lfOldSpeed * lfOldSpeed) / (lfAcceleration * 2.0f));
    f32 lfDistToMove;
    if (lfAcceleration < 0.0f && lfDistToMove1 >= 0.0f)
    {
        lfDistToMove = rw::math::fpu::Min(lfDistToMove0, lfDistToMove1);
    }
    else
    {
        lfDistToMove = lfDistToMove0;
    }
    lfDistToMove = rw::math::fpu::Max(lfDistToMove, 0.0f);

    if (mbDEBUGStopTrafficMoving)
    {
        lfDistToMove = 0.0f;
    }
    if (mbDEBUGPick_StopVehicle && muDEBUGPickedVehicle == luParam)
    {
        lfDistToMove = 0.0f;
    }

    lbDoNeighbourUpdate = false;
    while (true)
    {
        CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync: r=" << luCurrentRung << ", p=" << lfParamAlong, CGS_ARTIST_FILE, 12164);

        f32 lfLocalParam = lfParamAlong - rw::math::fpu::Floor(lfParamAlong);
        f32 lfRemainingInCurrentSegment = (0.999f - lfLocalParam) * lfSegmentLength;   // 0x82008984

        if (lfRemainingInCurrentSegment > lfDistToMove)
        {
            f32 lfLocalParamDelta = lfDistToMove / lfSegmentLength;
            f32 lfNewParam = lfParamAlong + lfLocalParamDelta;
            Vector3 lNewPosition;
            Vector3 lNewAt;
            Vector3 lNewRight;
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfNewParam, luCurrentRung, lNewPosition, lNewAt, lNewRight);
            lfParamAlong = lfNewParam;
            CGS_ASSERT_AT(lfParamAlong < static_cast<f32>(lpSection->GetNumSegments()),
                          "lfParamAlong < (float32_t) lpSection->GetNumSegments()", CGS_ARTIST_FILE, 12189);
            maParamTransforms[luParam].Update(lNewPosition, lNewAt, lNewRight, lpParam->mfSpeed, lpParam->mfAcceleration);
            break;
        }

        lfDistToMove -= lfRemainingInCurrentSegment;
        ++luCurrentRung;
        lfParamAlong = rw::math::fpu::Floor(lfParamAlong + 1.0f);
        CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync(2): r=" << luCurrentRung << ", p=" << lfParamAlong, CGS_ARTIST_FILE, 12202);
        lbDoNeighbourUpdate = true;

        if (luCurrentRung >= luNumSegments)
        {
            // A queued lane change never survives a section change.
            while (GetParamPlan(luParam, 0)->muType == ParamPlan::E_TYPE_CHANGE_LANE)
            {
                EatParamsNextPlan(luParam);
            }

            ParamPlan* lpPlan = GetParamPlan(luParam, 0);
            u8 luNewSection;
            u16 luNewHull;
            if (lpPlan->muType == ParamPlan::E_TYPE_CHANGE_SECTION)
            {
                luNewSection = lpPlan->mChangeSectionData.muNewSection;
                luNewHull = lpPlan->mChangeSectionData.muNewHull;
                lpParam->muCurrentSectionDirection = lpPlan->muDirection;
                EatParamsNextPlan(luParam);
            }
            else
            {
                CGS_ASSERT_AT(lpPlan->muType == ParamPlan::E_TYPE_NONE,
                              "lpPlan->muType == ParamPlan::E_TYPE_NONE", CGS_ARTIST_FILE, 12231);
                u8 luNewDirection;
                Pressure_PickSplitToTake(lpSection, &luNewSection, &luNewHull, &luNewDirection);
                lpParam->muCurrentSectionDirection = luNewDirection;
            }

            if (luNewSection == KU_INVALID_SECTION || !IsHullActive(luNewHull))
            {
                KillParam(luParam);
                return;
            }

            lpParam->muSectionIndex = luNewSection;
            lpParam->SetChangedSection();
            lpParam->muNextStopLineIndex = static_cast<u8>(KU_UNKNOWN_STOPLINE);

            lfParamAlong = 0.0f;
            luCurrentRung = 0;

            if (luNewHull != lpParam->muHullIndex)
            {
                lpParam->muHullIndex = luNewHull;
                lpHull = GetHull(luNewHull);
                *lppHull = lpHull;
            }

            lpSection = lpHull->GetSection(luNewSection);
            *lppSection = lpSection;
            lpaCumulativeLengths = lpHull->GetRungLengthsForSection(luNewSection);
            luNumSegments = lpSection->GetNumSegments();

            lpParam->mauNeighbourData[E_LEFT] = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);
            lpParam->mauNeighbourData[E_RIGHT] = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);
        }

        lpParam->PushHistory(lpSection->muRungOffset + luCurrentRung, lpParam->muHullIndex);
        lfSegmentLength = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    }

    CGS_ASSERT_AT(lfParamAlong >= 0.0f, "lfParamAlong >= 0.0f", CGS_ARTIST_FILE, 12290);
    lpParam->SetParamAlong(lfParamAlong);
    lpParam->PushHistory(lpSection->muRungOffset + lpParam->muCurrentSegment, lpParam->muHullIndex);

    if (lbDoNeighbourUpdate)
    {
        UpdateParams_UpdateNeighbours(lpParam, lpSection, lpHull);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateParams_UpdateLinkedList  @0x82739660  (.cpp 12538..12710)
//
// Re-sorts the per-section doubly-linked param lists once per decision frame. One pass
// classifies every param (died / born / alive / changed-section) and republishes its
// mfParamAlong into maParamListNodes; then remove, bubble-sort by mfParamAlong, and re-insert.
//
// The classification pass also clears the three per-frame history bits (mxEffectAndHistoryState
// &= 0xF1) and rebuilds the per-section-span occupancy counters the pressure system reads.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateParams_UpdateLinkedList()
{
    u32 luParam;
    u16 lauParamHulls[KU_MAX_PARAMS];
    u8  lauParamSections[KU_MAX_PARAMS];
    u8  lauValidNodes[KU_MAX_PARAMS];
    u16 lauAliveParams[KU_MAX_PARAMS];
    u16 lauBornParams[KU_MAX_PARAMS];
    u16 lauDiedParams[KU_MAX_PARAMS];
    u16 lauChangedSectionParams[KU_MAX_PARAMS];
    u32 luNumAliveParams = 0;
    u32 luNumBornParams = 0;
    u32 luNumDiedParams = 0;
    u32 luNumChangedSectionParams = 0;

    for (luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        Param* lpParam = GetParam(luParam);
        ParamListNode* lpParamNode = &maParamListNodes[luParam];

        if (lpParam->HasDied())
        {
            lauDiedParams[luNumDiedParams] = static_cast<u16>(luParam);
            ++luNumDiedParams;
            lauValidNodes[luParam] = 0;
        }
        else if (lpParam->IsAlive())
        {
            lpParamNode->mfParamAlong = lpParam->mfParamAlong;

            lauParamHulls[luParam] = lpParam->muHullIndex;
            lauParamSections[luParam] = lpParam->muSectionIndex;
            lauValidNodes[luParam] = 1;

            if (lpParam->WasBornThisFrame())
            {
                lauBornParams[luNumBornParams] = static_cast<u16>(luParam);
                ++luNumBornParams;
                lauValidNodes[luParam] = 0;
            }
            else
            {
                lauAliveParams[luNumAliveParams] = static_cast<u16>(luParam);
                ++luNumAliveParams;

                if (lpParam->HasChangedSection())
                {
                    lauChangedSectionParams[luNumChangedSectionParams] = static_cast<u16>(luParam);
                    ++luNumChangedSectionParams;
                    lauValidNodes[luParam] = 0;
                }
            }

            const Hull* lpHull = GetHull(lpParam->muHullIndex);
            CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_FILE, 12538);
            const Section* lpSection = lpHull->GetSection(lpParam->muSectionIndex);
            CGS_ASSERT_AT(lpSection != 0, "lpSection", CGS_ARTIST_FILE, 12541);
            HullRuntime* lpHullRuntime = GetHullRuntime(lpParam->muHullIndex);
            CGS_ASSERT_AT(lpHullRuntime != 0, "lpHullRuntime", CGS_ARTIST_FILE, 12544);

            lpHullRuntime->IncrementSectionSpanVehicleCount(lpSection->muSpanIndex);
        }

        lpParam->ClearHistoryState();
    }

    for (luParam = 0; luParam < luNumDiedParams; ++luParam)
    {
        u32 luParamIndex = lauDiedParams[luParam];
        CGS_ASSERT_AT(luParamIndex < KU_MAX_STANDARD_TRAFFIC, "luParamIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12557);
        RemoveParamFromList(luParamIndex);
    }

    for (luParam = 0; luParam < luNumChangedSectionParams; ++luParam)
    {
        u32 luParamIndex = lauChangedSectionParams[luParam];
        CGS_ASSERT_AT(luParamIndex < KU_MAX_STANDARD_TRAFFIC, "luParamIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12597);
        RemoveParamFromList(luParamIndex);
    }

    // Any swap restarts the sweep (0x82739AAC sets the index to -1 before the increment).
    for (luParam = 0; luParam < luNumAliveParams; ++luParam)
    {
        u32 luParamIndex = lauAliveParams[luParam];
        CGS_ASSERT_AT(luParamIndex < KU_MAX_STANDARD_TRAFFIC, "luParamIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12639);
        ParamListNode* lpParamNode = &maParamListNodes[luParamIndex];

        bool lbSwapped = false;
        u32 luNextParam = lpParamNode->muNextParam;
        if (luNextParam != KU_INVALID_PARAM)
        {
            ParamListNode* lpNextParamNode = &maParamListNodes[luNextParam];
            if (lpParamNode->mfParamAlong > lpNextParamNode->mfParamAlong)
            {
                SwapParamsInList(luParamIndex, luNextParam);
                lbSwapped = true;
            }
        }

        u32 luPrevParam = lpParamNode->muPrevParam;
        if (luPrevParam != KU_INVALID_PARAM)
        {
            ParamListNode* lpPrevParamNode = &maParamListNodes[luPrevParam];
            if (lpParamNode->mfParamAlong < lpPrevParamNode->mfParamAlong)
            {
                SwapParamsInList(luPrevParam, luParamIndex);
                lbSwapped = true;
            }
        }

        if (lbSwapped)
        {
            luParam = static_cast<u32>(-1);
        }
    }

    for (luParam = 0; luParam < luNumBornParams; ++luParam)
    {
        u32 luParamIndex = lauBornParams[luParam];
        CGS_ASSERT_AT(luParamIndex < KU_MAX_STANDARD_TRAFFIC, "luParamIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12681);
        ParamListNode* lpParamNode = &maParamListNodes[luParamIndex];

        InsertParamIntoList(luParamIndex, lauParamHulls[luParamIndex], lauParamSections[luParamIndex],
                            lpParamNode->mfParamAlong);

        // The PS3 build does not append here; ARTIST does (0x82739B58).
        lauAliveParams[luNumAliveParams] = static_cast<u16>(luParamIndex);
        ++luNumAliveParams;
        lauValidNodes[luParamIndex] = 1;

        CGS_ASSERT_AT((lpParamNode->muNextParam == KU_INVALID_PARAM) || (lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muNextParam]),
                      "( lpParamNode->muNextParam == KU_INVALID_PARAM ) || ( lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muNextParam] )",
                      CGS_ARTIST_FILE, 12693);
        CGS_ASSERT_AT((lpParamNode->muPrevParam == KU_INVALID_PARAM) || (lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muPrevParam]),
                      "( lpParamNode->muPrevParam == KU_INVALID_PARAM ) || ( lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muPrevParam] )",
                      CGS_ARTIST_FILE, 12694);
    }

    for (luParam = 0; luParam < luNumChangedSectionParams; ++luParam)
    {
        u32 luParamIndex = lauChangedSectionParams[luParam];
        CGS_ASSERT_AT(luParamIndex < KU_MAX_STANDARD_TRAFFIC, "luParamIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12701);
        ParamListNode* lpParamNode = &maParamListNodes[luParamIndex];

        InsertParamIntoList(luParamIndex, lauParamHulls[luParamIndex], lauParamSections[luParamIndex],
                            lpParamNode->mfParamAlong);

        lauValidNodes[luParamIndex] = 1;

        CGS_ASSERT_AT((lpParamNode->muNextParam == KU_INVALID_PARAM) || (lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muNextParam]),
                      "( lpParamNode->muNextParam == KU_INVALID_PARAM ) || ( lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muNextParam] )",
                      CGS_ARTIST_FILE, 12709);
        CGS_ASSERT_AT((lpParamNode->muPrevParam == KU_INVALID_PARAM) || (lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muPrevParam]),
                      "( lpParamNode->muPrevParam == KU_INVALID_PARAM ) || ( lauParamSections[luParamIndex] == lauParamSections[lpParamNode->muPrevParam] )",
                      CGS_ARTIST_FILE, 12710);
    }
}

// ============================================================================
// SECTION 3 -- the per-section ordered param list.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::InsertParamIntoList  @ 0x82725CB8
// ----------------------------------------------------------------------------
void TrafficEntityModule::InsertParamIntoList(u32 luParam, u32 luHull, u32 luSection, f32 lfParamAlong)
{
    CGS_ASSERT_AT(luParam < KU_MAX_STANDARD_TRAFFIC, "luParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12856);

    u32 luNextParamId = FindNextParam(luHull, luSection, lfParamAlong);
    CGS_ASSERT_AT(luNextParamId != luParam, "luNextParamId != luParam", CGS_ARTIST_FILE, 12860);

    ParamListNode* lpParamNode = &maParamListNodes[luParam];
    CGS_ASSERT_AT(lpParamNode->mfParamAlong == lfParamAlong, "lpParamNode->mfParamAlong == lfParamAlong", CGS_ARTIST_FILE, 12863);

    if (luNextParamId != KU_INVALID_PARAM)
    {
        CGS_ASSERT_STREAM_AT(luNextParamId < KU_MAX_PARAMS, "Out of range param in list: " << luNextParamId, CGS_ARTIST_FILE, 12868);

        ParamListNode* lpNextParamNode = &maParamListNodes[luNextParamId];
        CGS_ASSERT_STREAM_AT(GetParam(luParam)->muSectionIndex == GetParam(luNextParamId)->muSectionIndex,
            "Param in front is in a different section. p=" << luParam << ", np=" << luNextParamId
                << ", p.sxn=" << static_cast<s32>(GetParam(luParam)->muSectionIndex)
                << ", np.sxn=" << static_cast<s32>(GetParam(luNextParamId)->muSectionIndex),
            CGS_ARTIST_FILE, 12871);

        if (lfParamAlong < lpNextParamNode->mfParamAlong ||
            (lfParamAlong == lpNextParamNode->mfParamAlong && luParam < luNextParamId))
        {
            lpParamNode->muNextParam     = static_cast<u16>(luNextParamId);
            lpParamNode->muPrevParam     = lpNextParamNode->muPrevParam;
            lpNextParamNode->muPrevParam = static_cast<u16>(luParam);

            if (lpParamNode->muPrevParam != KU_INVALID_PARAM)
            {
                ParamListNode* lpPrevParamNode = &maParamListNodes[lpParamNode->muPrevParam];
                CGS_ASSERT_AT(lpPrevParamNode->muNextParam == luNextParamId,
                              "lpPrevParamNode->muNextParam == luNextParamId", CGS_ARTIST_FILE, 12885);
                CGS_ASSERT_AT(lpPrevParamNode->mfParamAlong <= lpNextParamNode->mfParamAlong,
                              "lpPrevParamNode->mfParamAlong <= lpNextParamNode->mfParamAlong", CGS_ARTIST_FILE, 12886);
                CGS_ASSERT_AT(lpPrevParamNode->mfParamAlong <= lfParamAlong,
                              "lpPrevParamNode->mfParamAlong <= lfParamAlong", CGS_ARTIST_FILE, 12887);
                CGS_ASSERT_AT(GetParam(lpParamNode->muPrevParam)->muSectionIndex == GetParam(luParam)->muSectionIndex,
                              "GetParam( lpParamNode->muPrevParam )->muSectionIndex == GetParam( luParam )->muSectionIndex", CGS_ARTIST_FILE, 12888);
                lpPrevParamNode->muNextParam = static_cast<u16>(luParam);
                CGS_ASSERT_AT(lpPrevParamNode->muNextParam == lpNextParamNode->muPrevParam,
                              "lpPrevParamNode->muNextParam == lpNextParamNode->muPrevParam", CGS_ARTIST_FILE, 12892);
            }
            else
            {
                HullRuntime* lpHullRuntime = GetHullRuntime(luHull);
                lpHullRuntime->SetFirstParamInSection(luSection, static_cast<u16>(luParam), lpParamNode->muNextParam);
            }
        }
        else
        {
            ParamListNode* lpPrevParamNode = lpNextParamNode;
            u32            luPrevParamId   = luNextParamId;

            lpParamNode->muNextParam     = lpPrevParamNode->muNextParam;
            lpParamNode->muPrevParam     = static_cast<u16>(luPrevParamId);
            lpPrevParamNode->muNextParam = static_cast<u16>(luParam);

            if (lpParamNode->muNextParam != KU_INVALID_PARAM)
            {
                lpNextParamNode = &maParamListNodes[lpParamNode->muNextParam];
                CGS_ASSERT_AT(lpNextParamNode->muPrevParam == luPrevParamId,
                              "lpNextParamNode->muPrevParam == luPrevParamId", CGS_ARTIST_FILE, 12915);
                CGS_ASSERT_AT(lpPrevParamNode->mfParamAlong <= lpNextParamNode->mfParamAlong,
                              "lpPrevParamNode->mfParamAlong <= lpNextParamNode->mfParamAlong", CGS_ARTIST_FILE, 12916);
                CGS_ASSERT_AT(lpNextParamNode->mfParamAlong >= lfParamAlong,
                              "lpNextParamNode->mfParamAlong >= lfParamAlong", CGS_ARTIST_FILE, 12917);
                CGS_ASSERT_AT(GetParam(luParam)->muSectionIndex == GetParam(luNextParamId)->muSectionIndex,
                              "GetParam( luParam )->muSectionIndex == GetParam( luNextParamId )->muSectionIndex", CGS_ARTIST_FILE, 12918);
                lpNextParamNode->muPrevParam = static_cast<u16>(luParam);
                CGS_ASSERT_AT(lpPrevParamNode->muNextParam == lpNextParamNode->muPrevParam,
                              "lpPrevParamNode->muNextParam == lpNextParamNode->muPrevParam", CGS_ARTIST_FILE, 12922);
            }
        }

        CGS_ASSERT_AT(lpParamNode->muNextParam != lpParamNode->muPrevParam,
                      "lpParamNode->muNextParam != lpParamNode->muPrevParam", CGS_ARTIST_FILE, 12926);
    }
    else
    {
        lpParamNode->muNextParam = static_cast<u16>(KU_INVALID_PARAM);
        lpParamNode->muPrevParam = static_cast<u16>(KU_INVALID_PARAM);

        HullRuntime* lpHullRuntime = GetHullRuntime(luHull);
        lpHullRuntime->SetFirstParamInSection(luSection, static_cast<u16>(luParam), static_cast<u16>(KU_INVALID_PARAM));
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SwapParamsInList  @ 0x827261E8   (EXPORT HOLE)
//
// Signature taken from its two call sites inside UpdateParams_UpdateLinkedList @0x82739660
// (0x82739A5C passes r4 = the current param and r5 = the one in front; 0x82739A98 passes
// r4 = the one behind and r5 = the current param), so the pair is always (earlier, later).
// ----------------------------------------------------------------------------
void TrafficEntityModule::SwapParamsInList(u32 luParam, u32 luNextParam)
{
    CGS_ASSERT_AT(luParam < KU_MAX_STANDARD_TRAFFIC, "luParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12952);
    CGS_ASSERT_AT(luNextParam < KU_MAX_STANDARD_TRAFFIC, "luNextParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 12953);

    ParamListNode* lpNode     = &maParamListNodes[luParam];
    ParamListNode* lpNextNode = &maParamListNodes[luNextParam];

    CGS_ASSERT_AT(lpNode->muNextParam == luNextParam, "lpNode->muNextParam == luNextParam", CGS_ARTIST_FILE, 12958);
    CGS_ASSERT_AT(luParam == lpNextNode->muPrevParam, "luParam == lpNextNode->muPrevParam", CGS_ARTIST_FILE, 12959);

    const u32 luPrevParam = lpNode->muPrevParam;
    lpNextNode->muPrevParam = static_cast<u16>(luPrevParam);

    if (luPrevParam != KU_INVALID_PARAM)
    {
        ParamListNode* lpPrevNode = &maParamListNodes[luPrevParam];     // DWARF :12840
        lpPrevNode->muNextParam = static_cast<u16>(luNextParam);
    }
    else
    {
        const Param* lpParam = GetParam(luParam);                       // DWARF :12846
        HullRuntime* lpHullRuntime = GetHullRuntime(lpParam->muStartHullIndex);   // DWARF :12847
        lpHullRuntime->SetFirstParamInSection(lpParam->muSectionIndex,
                                              static_cast<u16>(luNextParam),
                                              static_cast<u16>(luParam));
    }

    const u32 luNextNextParam = lpNextNode->muNextParam;                // DWARF :12852
    lpNode->muNextParam = static_cast<u16>(luNextNextParam);

    if (luNextNextParam != KU_INVALID_PARAM)
    {
        ParamListNode* lpNextNextNode = &maParamListNodes[luNextNextParam];   // DWARF :12856
        lpNextNextNode->muPrevParam = static_cast<u16>(luParam);
    }

    lpNextNode->muNextParam = static_cast<u16>(luParam);
    lpNode->muPrevParam     = static_cast<u16>(luNextParam);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::RemoveParamFromList  @ 0x82726340
// ----------------------------------------------------------------------------
void TrafficEntityModule::RemoveParamFromList(u32 luParam)
{
    CGS_ASSERT_AT(luParam < KU_MAX_STANDARD_TRAFFIC,
        "luParam < KU_MAX_STANDARD_TRAFFIC", KAC_ARTIST_ASSERT_SOURCE, 13002 /* ARTIST 0x8272636C */);


    ParamListNode* lpNode = &maParamListNodes[luParam];

    if (lpNode->muNextParam != static_cast<u16>(KU_INVALID_PARAM))
    {
        ParamListNode* lpNextNode = &maParamListNodes[lpNode->muNextParam];
        CGS_ASSERT_AT(lpNextNode->muPrevParam == luParam,
            "lpNextNode->muPrevParam == luParam", KAC_ARTIST_ASSERT_SOURCE, 13009 /* ARTIST 0x827263B8 */);


        lpNextNode->muPrevParam = lpNode->muPrevParam;
    }

    if (lpNode->muPrevParam != static_cast<u16>(KU_INVALID_PARAM))
    {
        ParamListNode* lpPrevNode = &maParamListNodes[lpNode->muPrevParam];
        CGS_ASSERT_AT(lpPrevNode->muNextParam == luParam,
            "lpPrevNode->muNextParam == luParam", KAC_ARTIST_ASSERT_SOURCE, 13017 /* ARTIST 0x827263FC */);


        lpPrevNode->muNextParam = lpNode->muNextParam;
    }
    else
    {
        // 0x8272642C / 0x82726450: the console reads muStartHullIndex (+0x66) and
        // muStartSectionIndex (+0x65), i.e. where the param was LINKED IN, not where it is now.
        const Param* lpParam = GetParam(luParam);
        if (lpParam->muStartHullIndex != KU_INVALID_HULL)
        {
            HullRuntime* lpHullRuntime = GetHullRuntimeSafe(lpParam->muStartHullIndex);
            if (lpHullRuntime != 0)
            {
                lpHullRuntime->SetFirstParamInSection(lpParam->muStartSectionIndex,
                                                      lpNode->muNextParam,
                                                      static_cast<u16>(luParam));
            }
        }
    }

    lpNode->muNextParam = static_cast<u16>(KU_INVALID_PARAM);
    lpNode->muPrevParam = static_cast<u16>(KU_INVALID_PARAM);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::IsParamTooClose  @ 0x82726470  (.cpp 12928..12974)
//
// Would a car placed at lfParamAlongNewSection on (luHullIndex, luSectionIndex) land on top of the traffic already
// there? The same two gap tests as UpdateParams_HandleLaneChanges' carry-out (KF_PARAM_MIN_DIST_AHEAD_FOR_LANE_CHANGE,
// KF_PARAM_MIN_DIST_BEHIND_FOR_LANE_CHANGE), measured in metres along the lane.
//
// The second test measures the param IN FRONT again, not the one behind it: 0x827265E0 `lfs f1,4(r29)` and 0x827265E4
// `lbz r5,3(r29)` read r29, still the GetParam(luNextParamOnNewLane) pointer of 0x8272650C, while GetParamBehind's
// own pointer (r3) only feeds the hull and section tests at 0x827265B0 / 0x827265BC. The body keeps that.
// ----------------------------------------------------------------------------
bool TrafficEntityModule::IsParamTooClose(u32 luHullIndex, u32 luSectionIndex, f32 lfParamAlongNewSection)
{
    const Hull* lpHull = GetHull(luHullIndex);
    const Section* lpSection = lpHull->GetSection(luSectionIndex);

    u32 luNextParamOnNewLane = FindNextParam(luHullIndex, luSectionIndex, lfParamAlongNewSection);

    // 0x827264C8..0x827264F4: `fctidz ; stfiwx` truncates the parameter to the segment.
    u32 luSegmentAlongNewSection = static_cast<u32>(lfParamAlongNewSection);
    f32 lfDistAlongNewSection = lpSection->CalcDistanceAlongSection(
        lfParamAlongNewSection, luSegmentAlongNewSection, lpHull->GetRungLengthsForSection(luSectionIndex));

    if (luNextParamOnNewLane != KU_INVALID_PARAM)
    {
        const Param* lpNextParamOnNewLane = GetParam(luNextParamOnNewLane);

        // 0x82726514..0x82726568: a param in front that is on some other hull or section does not bound us; the
        // end of our own section does.
        f32 lfDistToNextParam;
        if (lpNextParamOnNewLane->muHullIndex == luHullIndex &&
            lpNextParamOnNewLane->muSectionIndex == luSectionIndex)
        {
            f32 lfNextParamDistAlong = lpSection->CalcDistanceAlongSection(
                lpNextParamOnNewLane->GetParamAlong(), lpNextParamOnNewLane->muCurrentSegment,
                lpHull->GetRungLengthsForSection(luSectionIndex));
            lfDistToNextParam = lfNextParamDistAlong - lfDistAlongNewSection;
        }
        else
        {
            lfDistToNextParam = lpSection->mfLength - lfDistAlongNewSection;
        }

        if (lfDistToNextParam < KF_PARAM_MIN_DIST_AHEAD_FOR_LANE_CHANGE)   // 0x82726574 15.0f (0x820BA2A8)
        {
            return true;
        }

        // 0x82726590..0x82726608.
        u32 luPrevParamOnNewLane = GetParamBehind(luNextParamOnNewLane);
        if (luPrevParamOnNewLane != KU_INVALID_PARAM)
        {
            const Param* lpPrevParamOnNewLane = GetParam(luPrevParamOnNewLane);
            f32 lfDistToPrevParam;
            if (lpPrevParamOnNewLane->muHullIndex == luHullIndex &&
                lpPrevParamOnNewLane->muSectionIndex == luSectionIndex)
            {
                f32 lfPrevParamDistAlong = lpSection->CalcDistanceAlongSection(
                    lpNextParamOnNewLane->GetParamAlong(), lpNextParamOnNewLane->muCurrentSegment,
                    lpHull->GetRungLengthsForSection(luSectionIndex));
                lfDistToPrevParam = lfPrevParamDistAlong - lfDistAlongNewSection;
                if (lfDistToPrevParam < KF_PARAM_MIN_DIST_BEHIND_FOR_LANE_CHANGE)   // 0x820BA7E4 20.0f
                {
                    return true;
                }
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateLerpedParamTransforms  @ 0x82739CD8   (EXPORT HOLE)
//
// The between-decision-frames interpolator: one ParamTransform::UpdateLerpedPosition
// @0x82712968 per live param, stepped by mfSimTimeStepVec.
//
// FLAG: the loop SHAPE is reasoned, not attested -- the function has no per-function JSON and
// no LegacySrc counterpart, and its only caller (UpdateNonDecisionFrame @0x8274C21C) passes
// nothing but `this`. mAliveParams is the module's own liveness set and the only one a
// per-param sweep could use. DELETE-WHEN the export hole is filled.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateLerpedParamTransforms()
{
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>::Iterator lItParam;
    for (lItParam = mParamSoaData.mAliveParams.Begin();
         lItParam != mParamSoaData.mAliveParams.End();
         ++lItParam)
    {
        u32 luParam = lItParam.GetIndex();
        CGS_ASSERT_AT(GetParam(luParam)->IsAlive(), "GetParam( luParam )->IsAlive()", CGS_ARTIST_FILE, 13136);

        ParamTransform* lpTransform = GetParamTransform(luParam);
        lpTransform->UpdateLerpedPosition(mfSimTimeStepVec);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateVehicles  @ 0x82744F58   PARTIAL   (.cpp 7194)
//
// The job splitter. It creates this decision frame's vehicles, snapshots the race cars, then
// hands [0, KU_MAX_PARAMS) to muNumUpdateVehiclesJobs workers in equal slices (the last slice
// always ends at 400). Each original stub owns its snapshot and request list.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateVehicles(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_UpdateVehicle);

    if (IsDecisionFrame())
    {
        UpdateVehicles_CreateNewVehicles(lpInput);
    }

    CacheRaceCarState(lpInput->GetActiveRaceCarOutputInterface());

    // ARTIST opens the jobs' debug draw stream here and replays it after they finish (0x82744FC8..0x82744FD8, 0x827451E8).
    CgsDev::DebugRenderStreamReader* lpDebugStream = &gUpdateVehiclesDebugStream;
    lpDebugStream->Begin();

    // The job split, 0x82744FE0..0x827451B0. The divide traps on a zero job count (0x82744FF0), as the console's does.
    u32 luStartVehicle = 0;
    const u32 luNumVehiclesPerJob = KU_MAX_PARAMS / muNumUpdateVehiclesJobs;
    for (u32 luJob = 0; luJob < muNumUpdateVehiclesJobs; ++luJob)
    {
        // The last slice always ends at KU_MAX_PARAMS, whatever the division left over.
        u32 luEndVehicle = luStartVehicle + luNumVehiclesPerJob;
        if (luJob == muNumUpdateVehiclesJobs - 1)
        {
            luEndVehicle = KU_MAX_PARAMS;
        }

        JobParams lJobParams;
        lJobParams.mUpdateVehicles.Construct(
            luStartVehicle,
            luEndVehicle,
            mpData->mpapHulls,
            mpData->muNumHulls,
            maParams,
            maParamTransforms,
            maVehicles,
            maVehicleTransforms,
            maVehicleAxles,
            maVehicleTypeRuntime,
            &mRaceCarState,
            mfSimTimeStep,
            mfSimTimeSinceLastDecision,
            &mEffectRand,
            meLocalPlayerIndex,
            mbHardcoreSwerveForMode,
            mbGameModeAllowsSwerving,
            mbDEBUGStopTrafficMoving,
            GetBehaviourCentre(),
            mfCrashSliderFinalValue,
            lpDebugStream);

        maJobs[luJob].Execute(&lJobParams);

        // DWARF Random::RandomUInt, result unused (0x82745178..0x827451A4).
        mEffectRand.RandomUInt();

        luStartVehicle = luEndVehicle;
    }

    // ARTIST 0x827451CC..0x827451E4: every slice completes before subsequent module work.
    for (u32 luJob = 0; luJob < muNumUpdateVehiclesJobs; ++luJob)
    {
        maJobs[luJob].WaitOn();
    }

    lpDebugStream->End();

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_UpdateVehicle);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::CacheRaceCarState  @ 0x827185D0   (EXPORT HOLE)
//
// One snapshot per UpdateVehicles of the race cars the traffic sim reacts to. LegacySrc built
// the four Append lists inline (BrnTrafficEntityModule.cpp:6976..:7025); the ship hoisted
// them into mRaceCarState and added the two per-index tables.
//
// FLAG: the four lists are the reference verbatim. The fill of mabRaceCarActive /
// maActiveRaceCarPositions is REASONED from their DWARF names, since the function has no
// per-function export. DELETE-WHEN the export hole is filled.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CacheRaceCarState(
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    CGS_ASSERT_AT(lpActiveRaceCarInterface != 0, "lpActiveRaceCarInterface", CGS_ARTIST_FILE, 13324);

    mRaceCarState.mRaceCarPositions.Construct();
    mRaceCarState.mRaceCarLinearVelocities.Construct();
    mRaceCarState.mRaceCarSpeeds.Construct();
    mRaceCarState.mRaceCarXZVelocityDirs.Construct();

    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         ++leActiveRaceCarIndex)
    {
        if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
        {
            const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex);

            mRaceCarState.mabRaceCarActive[leActiveRaceCarIndex]         = true;
            mRaceCarState.maActiveRaceCarPositions[leActiveRaceCarIndex] = lpRaceCarState->mTransform.Pos();

            if (!lpActiveRaceCarInterface->IsRaceCarRival(leActiveRaceCarIndex))
            {
                mRaceCarState.mRaceCarPositions.Append(lpRaceCarState->mTransform.Pos());
                mRaceCarState.mRaceCarLinearVelocities.Append(lpRaceCarState->mLinearVelocity);

                Vector3 lXZVelocity = lpRaceCarState->mLinearVelocity;
                lXZVelocity.SetY(0.0f);
                if (!rw::math::vpu::IsZero(lXZVelocity))
                {
                    Vector3  lVelocityDir;
                    VecFloat lfSpeed = rw::math::vpu::NormalizeReturnMagnitude(lXZVelocity, lVelocityDir);
                    mRaceCarState.mRaceCarXZVelocityDirs.Append(lVelocityDir);
                    mRaceCarState.mRaceCarSpeeds.Append(lfSpeed);
                }
                else
                {
                    // Standing still: the car's own flattened facing, or its raw facing when that is flat too (0x82718874..0x82718910).
                    lXZVelocity = lpRaceCarState->mTransform.At();
                    lXZVelocity.SetY(0.0f);
                    if (!rw::math::vpu::IsZero(lXZVelocity))
                    {
                        mRaceCarState.mRaceCarXZVelocityDirs.Append(rw::math::vpu::Normalize(lXZVelocity));
                    }
                    else
                    {
                        mRaceCarState.mRaceCarXZVelocityDirs.Append(lpRaceCarState->mTransform.At());
                    }
                    mRaceCarState.mRaceCarSpeeds.Append(VecFloat(0.0f));
                }
            }
        }
        else
        {
            mRaceCarState.mabRaceCarActive[leActiveRaceCarIndex] = false;
        }
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdatePlayerIdle  (DWARF .cpp 13266..13317; PS3 0x9594E8)
//
// Clears the crashed traffic once the player has stood still for KF_PLAYER_IDLE_CLEAR_TRAFFIC_TIME. FLAG: the body is
// the PS3 build's. ARTIST has no copy and no caller; what it keeps is the constant only this function reads (30.0 at
// 0x820BA5FC, between tweak constants :286 and :295), which its unit's .rdata holds because the function was compiled.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdatePlayerIdle(
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    CGS_ASSERT(lpActiveRaceCarInterface != 0, "lpActiveRaceCarInterface");

    if (lpActiveRaceCarInterface->IsPlayerCarActive())
    {
        EActiveRaceCarIndex lePlayerActiveRaceCarIndex = lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex();
        VecFloat lfPlayerSpeed = mRaceCarState.mRaceCarSpeeds[lePlayerActiveRaceCarIndex];

        if (lfPlayerSpeed < KF_PLAYER_IDLE_MIN_SPEED)
        {
            mfPlayerIdleTime += mfSimTimeStep;
            if (mfPlayerIdleTime >= KF_PLAYER_IDLE_CLEAR_TRAFFIC_TIME)
            {
                ClearupCrashedTraffic();
                mfPlayerIdleTime = 0.0f;
            }
        }
        else
        {
            mfPlayerIdleTime = 0.0f;
        }
    }
}

// The locals are DWARF's (_compile/BrnTrafficUnity.cpp, BrnTrafficEntityModule.cpp:13329..13410):
// lpParam, lpParamTransform, lpVehicle, lpVehicleAxles, lParamPos, lParamDirection, lVehicleTransform,
// lfDistAcrossLane, lpHull, lpSection, lpVehicleType, lpVehicleTypeUpdate, lpVehicleTypeRuntime,
// lpVehicleTraits, luTrailer, lpTrailer, lpTrailerAxles, lTrailerTransform, luTrailerTypeToSpawn,
// lpTrailerTypeUpdate, lpTrailerTypeRuntime, the four FastBitArrays, lItVehicle, lRaceCarPositions,
// lpActiveRaceCarOutputInterface, leActiveRaceCarIndex, lpRaceCarState, lRaceCarPos, luVehicle,
// lbSkipVehicle, luRaceCar and lfDiff. The race-car proximity arm (only when
// mbDontCreateVehiclesNearAnyPlayers && !mbAllowDivergentBehaviour) collects every active race car's
// position, then rejects a param whose lerped position lies within sqrt(6400) = 80 m of one:
// SetZombie + SetDivorced (the vector kfRestartTrafficMisc_..., lane X, ARTIST 0x8300CF70).
void TrafficEntityModule::UpdateVehicles_CreateNewVehicles(
    const BrnTrafficIO::InputBuffer_PostPhysics* lpInput)
{
    // C-style declarations at the top of the function, in DWARF's order (:13329..:13366): the
    // locals are assigned where they are used, which is what keeps lParamPos / lParamDirection in
    // registers across the proximity loop's calls (ARTIST 0x8273A930 / 0x8273A93C load them into
    // v127 / v126 straight after GetLerpedPos / GetDirection).
    Param*                       lpParam;
    const ParamTransform*        lpParamTransform;
    Vehicle*                     lpVehicle;
    VehicleAxles*                lpVehicleAxles;
    Vector3                      lParamPos;
    Vector3                      lParamDirection;
    Matrix44Affine               lVehicleTransform;
    f32                          lfDistAcrossLane;
    const Hull*                  lpHull;
    const Section*               lpSection;
    const VehicleTypeData*       lpVehicleType;
    const VehicleTypeUpdateData* lpVehicleTypeUpdate;
    const VehicleTypeRuntime*    lpVehicleTypeRuntime;
    const VehicleTraits*         lpVehicleTraits;
    u32                          luTrailer;
    Vehicle*                     lpTrailer;
    VehicleAxles*                lpTrailerAxles;
    Matrix44Affine               lTrailerTransform;
    u32                          luTrailerTypeToSpawn;
    const VehicleTypeUpdateData* lpTrailerTypeUpdate;
    const VehicleTypeRuntime*    lpTrailerTypeRuntime;

    CGS_ASSERT_AT(IsDecisionFrame(), "IsDecisionFrame()", CGS_ARTIST_FILE, 13477);   // baked .cpp 13477

    if (mbWaitingForStreaming)
    {
        return;
    }

    // DWARF :13353..:13366: declared after the early return (ARTIST has no -1 store of the array's
    // count on the early path, and its Construct store sits after the return).
    // mAliveParams & ~mZombieParams & ~mAliveVehicles, field for field, in the console's order.
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lParams_Alive_And_NotZombie;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lParams_NotZombie;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_NotAlive;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_NotAlive_And_ShouldBe;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;

    CgsContainers::Array<Vector3, 8> lRaceCarPositions;
    lRaceCarPositions.Construct();

    if (mbDontCreateVehiclesNearAnyPlayers && !mbAllowDivergentBehaviour)
    {
        const BrnTrafficIO::InputBuffer_PreScene::ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface =
            lpInput->GetActiveRaceCarOutputInterface();
        CGS_ASSERT_AT(lpActiveRaceCarOutputInterface != 0, "lpActiveRaceCarOutputInterface", CGS_ARTIST_FILE, 13499);   // ARTIST 0x8273A3DC

        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             ++leActiveRaceCarIndex)
        {
            if (lpActiveRaceCarOutputInterface->IsRaceCarActive(leActiveRaceCarIndex))
            {
                const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
                    lpActiveRaceCarOutputInterface->GetRaceCarState(leActiveRaceCarIndex);
                Vector3 lRaceCarPos = lpRaceCarState->mTransform.wAxis;   // lvx128 +0x220 (0x8273A42C)
                lRaceCarPositions.Append(lRaceCarPos);
            }
        }
    }

    lParams_NotZombie.SetInverse(mParamSoaData.mZombieParams);
    lParams_Alive_And_NotZombie.SetAnd(mParamSoaData.mAliveParams, lParams_NotZombie);
    lVehicles_NotAlive.SetInverse(mVehicleSoaData.mAliveVehicles);
    lVehicles_NotAlive_And_ShouldBe.SetAnd(lParams_Alive_And_NotZombie, lVehicles_NotAlive);

    for (lItVehicle = lVehicles_NotAlive_And_ShouldBe.Begin();
         lItVehicle != lVehicles_NotAlive_And_ShouldBe.End();
         ++lItVehicle)
    {
        const u32 luVehicle = static_cast<u32>(lItVehicle.GetIndex());

        lpParam = GetParam(luVehicle);          // carries header-2350's bound
        CGS_ASSERT_AT(lpParam->IsAlive(), "lpParam->IsAlive()", CGS_ARTIST_FILE, 13526);        // .cpp 13526
        CGS_ASSERT_AT(!lpParam->IsZombie(), "!lpParam->IsZombie()", CGS_ARTIST_FILE, 13527);    // .cpp 13527

        lpParamTransform = GetParamTransform(luVehicle);
        lParamPos       = lpParamTransform->GetLerpedPos();
        lParamDirection = lpParamTransform->GetDirection();

        if (mbDontCreateVehiclesNearAnyPlayers && !mbAllowDivergentBehaviour)
        {
            bool lbSkipVehicle = false;
            for (u32 luRaceCar = 0; luRaceCar < lRaceCarPositions.GetLength(); ++luRaceCar)
            {
                const Vector3 lfDiff = lParamPos - lRaceCarPositions[luRaceCar];
                if (rw::math::vpu::MagnitudeSquared(lfDiff)
                    < kfRestartTrafficMisc_SkipIfMinDistSq_SkipStaticIfMinDistSq_ZW.GetX())
                {
                    lbSkipVehicle = true;
                    break;
                }
            }

            if (lbSkipVehicle)
            {
                lpParam->SetZombie(luVehicle, mParamSoaData);
                lpParam->SetDivorced();
                continue;
            }
        }

        lpVehicle = GetVehicle(luVehicle);          // carries header-2459's bound
        CGS_ASSERT_AT(!lpVehicle->IsAlive(), "!lpVehicle->IsAlive()", CGS_ARTIST_FILE, 13559);   // .cpp 13559

        // The console keeps only the section's bounds assert; nothing reads the Section.
        lpHull = GetHull(lpParam->muHullIndex);
        lpSection = lpHull->GetSection(lpParam->muSectionIndex);
        (void)lpSection;

        lpVehicleType        = &mpData->mpaVehicleTypes[lpParam->muVehicleType];
        lpVehicleTypeUpdate  = &mpData->mpaVehicleTypesUpdate[lpParam->muVehicleType];
        lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpParam->muVehicleType);
        lpVehicleTraits      = mpData->GetVehicleTraitsForVehicleType(lpParam->muVehicleType);

        lpVehicleAxles = GetVehicleAxles(luVehicle);

        lfDistAcrossLane =
            rw::math::fpu::Lerp(-KF_MAX_DIST_ACROSS_LANE_lhs, KF_MAX_DIST_ACROSS_LANE_lhs, mEffectRand.RandomFloat());

        // The cab test is the console's, byte-for-byte: `mxVehicleFlags != 0` (not a mask test
        // -- LegacySrc's `&&` typo survived to ship) AND a valid trailer flow type.
        if (lpVehicleType->mxVehicleFlags != 0
            && lpVehicleType->muTrailerFlowTypeId != 0xFFFFu)
        {
            // ARTIST 0x8273ABD4 allocates the full trailer vehicle id before the cab's second
            // effect-random draw and initialization.
            luTrailer = TryAllocateTrailerId();
        }
        else
        {
            luTrailer = KU_INVALID_VEHICLE;   // lis 0 ; ori 0xFFFF (0x8273ABE0)
        }

        lpVehicle->InitialiseAsStandard(lpVehicleAxles,
                                        lVehicleTransform,
                                        lpParam,
                                        mEffectRand.RandomFloat(),
                                        mpData->mpapHulls,
                                        lpParam->muVehicleType,
                                        lpVehicleTypeRuntime,
                                        lpVehicleTypeUpdate,
                                        lpVehicleTraits,
                                        lfDistAcrossLane,
                                        lpParam->mfSpeed,
                                        lParamPos,
                                        lParamDirection,
                                        luVehicle,
                                        mVehicleSoaData,
                                        static_cast<u16>(luTrailer));

        // New driving vehicle in a reused slot.
        SetVehicleTransform(luVehicle, lVehicleTransform);

        if (luTrailer != KU_INVALID_VEHICLE)
        {
            lpTrailer = GetVehicle(luTrailer);   // its own h:2459 bound
            CGS_ASSERT_AT(!lpTrailer->IsAlive(), "!lpTrailer->IsAlive()", CGS_ARTIST_FILE, 13606);   // baked .cpp 13606

            lpTrailerAxles = GetVehicleAxles(luTrailer);
            luTrailerTypeToSpawn = PickVehicleToSpawn(lpVehicleType->muTrailerFlowTypeId);
            lpTrailerTypeUpdate  = &mpData->mpaVehicleTypesUpdate[luTrailerTypeToSpawn];
            lpTrailerTypeRuntime = GetVehicleTypeRuntime(luTrailerTypeToSpawn);

            lpTrailer->InitialiseAsTrailer(lpTrailerAxles,
                                           lTrailerTransform,
                                           lpParam,
                                           mEffectRand.RandomFloat(),
                                           mpData->mpapHulls,
                                           luTrailerTypeToSpawn,
                                           lpTrailerTypeRuntime,
                                           lpTrailerTypeUpdate,
                                           lpVehicle,
                                           lVehicleTransform,
                                           lpVehicleTypeUpdate,
                                           lpVehicleTypeRuntime,
                                           luTrailer,
                                           mVehicleSoaData,
                                           static_cast<u16>(luVehicle));

            // InitialiseAsTrailer derives the native articulated transform from the cab's
            // tow-bar position and trailer axles; publish that result without a PC pose reset.
            SetVehicleTransform(luTrailer, lTrailerTransform);
        }
    }

    mbDontCreateVehiclesNearAnyPlayers = false;
}

void TrafficEntityModule::UpdateTrailers(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                          BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    (void)lpInput;
    (void)lpOutput;
    UpdateTrailers_UpdatePurgatory();
    for (u32 luTrailer = 0; luTrailer < KU_MAX_TRAILER_TRAFFIC; ++luTrailer)
    {
        Vehicle* lpTrailer = GetTrailerVehicle(luTrailer);
        if (!lpTrailer->IsAlive() || lpTrailer->IsPhysical())
            continue;
        if (lpTrailer->GetCabIndex() != KU_INVALID_VEHICLE)
        {
            const Vehicle* lpCab = GetVehicle(lpTrailer->GetCabIndex());
            lpTrailer->CopyEffectsFromCab(lpCab);
            if (lpCab->IsPhysical())
                continue;
        }
        UpdateTrailers_MoveToCab(luTrailer);
    }
}

// DWARF _compile/BrnTrafficUnity.cpp: loop index luIndex (:13568) and the entry reference
// lInfo (:13572). ARTIST 0x82726740/0x82726744: an erased entry steps the index back
// (addi -1) before the loop's own increment (addi +1).
void TrafficEntityModule::UpdateTrailers_UpdatePurgatory()
{
    for (u32 luIndex = 0; luIndex < mTrailerPurgatoryList.GetLength(); ++luIndex)
    {
        PurgatoryInfo& lInfo = mTrailerPurgatoryList.GetItem(luIndex);
        --lInfo.muDecisionFramesLeft;
        if (lInfo.muDecisionFramesLeft == 0)
        {
            CGS_ASSERT_AT(!GetVehicle(lInfo.muIndex)->IsAlive(), "!GetVehicle( lInfo.muIndex )->IsAlive()", KAC_ARTIST_ASSERT_SOURCE, 13707);
            mFreeTrailerStack.Push(lInfo.muIndex);
            mTrailerPurgatoryList.Erase(luIndex);
            --luIndex;
        }
    }
}

void TrafficEntityModule::UpdateTrailers_MoveToCab(u32 luTrailer)
{
    u32                          luTrailerVehicle;
    Vehicle*                     lpTrailer;
    VehicleAxles*                lpTrailerAxles;
    Matrix44Affine               lTrailerTransform;
    const Vehicle*               lpCab;
    Matrix44Affine               lCabTransform;
    const Param*                 lpCabParam;
    u16                          luCabVehicleType;
    u16                          luTrailerVehicleType;
    const VehicleTypeUpdateData* lpCabVehicleType;
    const VehicleTypeUpdateData* lpTrailerVehicleType;
    const VehicleTypeRuntime*    lpCabVehicleTypeRuntime;
    const VehicleTypeRuntime*    lpTrailerVehicleTypeRuntime;
    Vector3                      lOldBackAxlePos;
    Vector3                      lNewPivotPosition;
    Vector3                      lBackAxleDiff;
    Vector3                      lBackAxleToPivot;
    Vector3                      lNewAt;
    Vector3                      lPivotToOrigin;
    Vector3                      lNewPos;
    Vector3                      lNewUp;
    Vector3                      lNewRight;

    lpTrailer = GetTrailerVehicle(luTrailer);
    if (lpTrailer->GetCabIndex() == KU_INVALID_VEHICLE)
    {
        return;
    }

    luTrailerVehicle = GetVehicleIndexFromTrailerIndex(luTrailer);
    lpTrailerAxles   = GetVehicleAxles(luTrailerVehicle);
    lpCab            = GetStandardVehicle(lpTrailer->GetCabIndex());
    CGS_ASSERT_AT(lpCab->GetTrailerIndex() == luTrailerVehicle, "lpCab->GetTrailerIndex() == luTrailerVehicle", CGS_ARTIST_FILE, 13767);
    lpCabParam       = GetParam(lpTrailer->GetCabIndex());
    lCabTransform    = GetVehicleTransform(lpTrailer->GetCabIndex());

    luCabVehicleType            = lpCab->GetVehicleType();
    luTrailerVehicleType        = lpTrailer->GetVehicleType();
    lpCabVehicleType            = &mpData->mpaVehicleTypesUpdate[luCabVehicleType];
    lpTrailerVehicleType        = &mpData->mpaVehicleTypesUpdate[luTrailerVehicleType];
    lpCabVehicleTypeRuntime     = GetVehicleTypeRuntime(luCabVehicleType);
    lpTrailerVehicleTypeRuntime = GetVehicleTypeRuntime(luTrailerVehicleType);

    // Swing the back axle in behind the tow bar, then drop it on the road.
    lOldBackAxlePos   = lpTrailerAxles->mBackAxle.mPosAndWheelRadius.GetVector3();
    lNewPivotPosition = lpCab->CalcTowBarPos(lCabTransform, lpCabVehicleTypeRuntime);
    lBackAxleDiff     = lNewPivotPosition - lOldBackAxlePos;
    lBackAxleToPivot  = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lBackAxleDiff), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lBackAxleDiff), lCabTransform.At());
    lPivotToOrigin    = lBackAxleToPivot * (lpTrailerVehicleTypeRuntime->GetTrailerPivotDistance() * -1.0f);
    lNewPos           = lNewPivotPosition + lPivotToOrigin;
    lpTrailerAxles->mBackAxle.mPosAndWheelRadius.SetVector3(
        lNewPos + lBackAxleToPivot * lpTrailerVehicleTypeRuntime->GetBackAxleOffset());
    lpTrailerAxles->UpdateRearAxleForRoadCollision(lpCabParam, mpData->mpapHulls);

    // The new frame: at the tow bar from the settled axle, up from the axle and the cab together.
    lBackAxleDiff = lNewPivotPosition - lpTrailerAxles->mBackAxle.mPosAndWheelRadius.GetVector3();
    lNewAt        = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lBackAxleDiff), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lBackAxleDiff), lCabTransform.At());
    lNewPos       = lNewPivotPosition - lNewAt * lpTrailerVehicleTypeRuntime->GetTrailerPivotDistance();
    lNewUp        = lCabTransform.Up() + lpTrailerAxles->mBackAxle.GetUp();
    lNewUp        = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lNewUp), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lNewUp), lCabTransform.Up());
    lNewRight     = rw::math::vpu::Cross(lNewUp, lNewAt);
    lNewRight     = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lNewRight), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lNewRight), lCabTransform.Right());
    lNewUp        = rw::math::vpu::Cross(lNewAt, lNewRight);
    lNewUp        = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lNewUp), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lNewUp), lCabTransform.Up());

    lTrailerTransform.Set(lNewRight, lNewUp, lNewAt, lNewPos);
    SetVehicleTransform(luTrailerVehicle, lTrailerTransform);

    lpTrailerAxles->mFrontAxle.SetUp(lpTrailerAxles->mBackAxle.GetUp());
    lpTrailerAxles->mFrontAxle.mPosAndWheelRadius.SetVector3(
        lNewPos + lNewAt * lpTrailerVehicleTypeRuntime->GetForwardAxleOffset());

    lpTrailer->SetWheelRot(lpCab->GetWheelRot());
}

// ============================================================================
// PreDispatchUpdate  @ 0x8274D900 (DWARF BrnTrafficEntityModule.cpp:13736)
//
// Keep the visible traffic vehicles that are inside the render cull radius and not about to die, nearest first,
// up to muMaxVehiclesToRender. The rendered-last-frame set drops an id seen twice. X360 only: in replay playback
// the vehicles come from the recorded frame. mLOD is written afterwards by WorldModule::CalculateVehicleLODs.
// ============================================================================
void
TrafficEntityModule::PreDispatchUpdate( const BrnTrafficIO::InputBuffer_PreDispatch* lpInput,
                                        BrnTrafficIO::OutputBuffer_PreDispatch* lpOutput )
{
    u32               luCount = lpInput->maTrafficEntityIds.GetLength();
    VehicleRenderInfo laRenderInfos[ 650 ];
    const Vector3&    lCameraPosition = lpInput->mCameraPosition;
    u32               luRenderInfoCount = 0;

    lpOutput->Clear();

    if ( !mbReplayPlayback )
    {
        mVehicleSoaData.mVehiclesRenderedLastFrame.UnSetAll();

        for ( u32 luIndex = 0; luIndex < luCount; ++luIndex )
        {
            u32 luVehicleIndex = lpInput->maTrafficEntityIds[ luIndex ].GetEntityIndex();

            if ( !mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet( luVehicleIndex ) )
            {
                Vector3 lPosition    = GetVehicleTransform( luVehicleIndex ).Pos();
                f32     lfDistanceSq = rw::math::vpu::MagnitudeSquared( lPosition - lCameraPosition );

                if ( lfDistanceSq < mfRenderCullDistanceSq )
                {
                    mVehicleSoaData.mVehiclesRenderedLastFrame.SetBit( luVehicleIndex );

                    bool lbAboutToDie = false;
                    if ( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_STANDARD )
                    {
                        const Param* lpParam = GetParam( luVehicleIndex );
                        if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                        {
                            lbAboutToDie = true;
                        }
                    }
                    else if ( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_STATIC )
                    {
                        const StaticTrafficParam* lpParam = GetStaticTrafficParamFromFullV( luVehicleIndex );
                        if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                        {
                            lbAboutToDie = true;
                        }
                    }
                    else
                    {
                        CGS_ASSERT_STREAM_AT( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_TRAILER,
                                              "Unknown vehicle species for vehicle " << luVehicleIndex, CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13912 );

                        u32 luCab = GetVehicle( luVehicleIndex )->GetCabIndex();
                        if ( luCab != 0xFFFF )
                        {
                            const Param* lpParam = GetParam( luCab );
                            if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                            {
                                lbAboutToDie = true;
                            }
                        }
                    }

                    if ( !lbAboutToDie )
                    {
                        VehicleRenderInfo& lRenderInfo = laRenderInfos[ luRenderInfoCount ];

                        lRenderInfo.muEntityIndex = luVehicleIndex;
                        lRenderInfo.mfDistanceSq  = lfDistanceSq;
                        lRenderInfo.mLOD          = CgsGraphics::Model::E_STATE_LOD_0;

                        ++luRenderInfoCount;
                    }
                }
            }
        }
    }
    else
    {
        typedef CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> TrafficBitArray;
        const TrafficBitArray* lpAliveVehicles = &mTrafficEntitySerialiser.GetStaticLayout()->mVehicleUpdateBits;
        CGS_ASSERT_AT( lpAliveVehicles != 0, "lpAliveVehicles", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13944 );

        for ( TrafficBitArray::Iterator lItVehicle = lpAliveVehicles->Begin(); lItVehicle != 600; ++lItVehicle )
        {
            u32      luVehicleIndex = lItVehicle.GetIndex();
            Vector3  lPosition      = mTrafficEntitySerialiser.GetVehicleTransform( luVehicleIndex )->mTransform.Pos();
            VecFloat lfDistanceSq   = rw::math::vpu::MagnitudeSquared( lPosition - lCameraPosition );

            if ( lfDistanceSq < mfRenderCullDistanceSq )
            {
                CGS_ASSERT_AT( luRenderInfoCount < 650,   // cmplwi 0x28A at 0x8274E070
                               "luRenderInfoCount < (uint32_t)BrnWorld::KI_MAX_VISIBLE_TRAFFIC_ENTITIES", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13959 );

                VehicleRenderInfo& lRenderInfo = laRenderInfos[ luRenderInfoCount ];

                lRenderInfo.muEntityIndex = luVehicleIndex;
                lRenderInfo.mfDistanceSq  = lfDistanceSq;
                lRenderInfo.mLOD          = CgsGraphics::Model::E_STATE_LOD_0;

                ++luRenderInfoCount;
            }
        }
    }

    if ( luRenderInfoCount > 0 )
    {
        u32 luVisibleCount = CgsNumeric::Min( luRenderInfoCount, muMaxVehiclesToRender );

        std::sort( laRenderInfos, laRenderInfos + luRenderInfoCount, _CompareRenderInfos );

        for ( u32 luIndex = 0; luIndex < luVisibleCount; ++luIndex )
        {
            lpOutput->maTrafficRenderInfos.Append( laRenderInfos[ luIndex ] );
        }
    }
}

// ============================================================================
// GenerateDispatchLists  @ 0x8273B280
//
// Body read off the assembly @0x8273B280..0x8273B564 (the pseudocode renders the 52-argument
// RenderTrafficCar call as garbage), in the console's own order:
//   1. mCameraLastFrame = *lpBrnCamera            (Camera::operator= @0x8273B2C8, module +0x72890)
//   2. mFuzzyBehaviours.DEBUGSetLastCameraPos(pos) (the inlined `stvx128 v127, r29, 0x71870`)
//      -- BOTH before any gate.
//   3. return unless meState == E_STATE_RUNNING (lwz 0x300, cmpwi 1)
//                and meEmptyTrafficPoolState == IDLE (lwz 0x2FC, cmpwi 0)
//   4. assert lpInput (:14038), LockForRead
//   5. length = laTrafficRenderInfos.GetLength(); fetch + assert the four render handles
//      (:14049 frame / :14050 shadow map / :14055 blobby / :14060 coronas)
//   6. TWO stack Vector4[length] arrays, ZERO-FILLED (stvx + blkmov)
//   7. if (!lpShadowMap->IsRenderingShadowMap()) { StartMonitor(+0x72A38);
//         per-vehicle SubmitCoronasForVehicle(coronas, idx, &front[i], &rear[i], pos, dir);
//         StopMonitor; RenderTrafficLightCoronas(coronas, pos, dir); }
//   8. s32 liNumDamagedVehiclesRendered = 0  -- ONE counter for the whole loop
//   9. per-vehicle RenderTrafficCar(...)
//  10. UnlockForRead
// ============================================================================
void
TrafficEntityModule::GenerateDispatchLists( const BrnTrafficIO::InputBuffer_Dispatch* lpInput,
                                            const CgsContainers::Array< VehicleRenderInfo, 64u >& laTrafficRenderInfos,
                                            Vector4 lFogScattering,
                                            Vector4 lFogColourPlusWhiteLevel,
                                            Vector3 lCameraPosition,
                                            Vector3 lCameraDirection,
                                            s32 liModelOnlyDisplayList,
                                            s32 liOpaqueList,
                                            s32 liTransparentList,
                                            const BrnDirector::Camera::Camera& lBrnCamera )
{
    // Camera::operator= @0x8273B2C8, before the state gates: the culls and UpdateVehicles read its Pos row.
    mCameraLastFrame = lBrnCamera;
    mFuzzyBehaviours.DEBUGSetLastCameraPos(lCameraPosition);

    if ( meState != E_STATE_RUNNING )
    {
        return;
    }

    if ( meEmptyTrafficPoolState != E_EMPTYTRAFFICPOOLSTATE_IDLE )
    {
        return;
    }

    CGS_ASSERT_AT( lpInput != 0, "lpInput", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14038 );
    lpInput->LockForRead();

    s32 liVisibleEntityCount = laTrafficRenderInfos.GetLength();

    CgsGraphics::DispatchFrame* lpDispatchFrame = lpInput->GetDispatchFrame();
    BrnWorld::ShadowMap*        lpShadowMap     = lpInput->GetShadowMap();
    Vector4                     laFrontLights[ 64 ];
    Vector4                     laRearLights[ 64 ];

    CGS_ASSERT_AT( lpDispatchFrame != 0, "lpDispatchFrame", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14049 );
    CGS_ASSERT_AT( lpShadowMap != 0, "lpShadowMap", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14050 );

    BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowRenderer = lpInput->GetBlobbyShadowBuffer();
    CGS_ASSERT_AT( lpBlobbyShadowRenderer != 0, "lpBlobbyShadowRenderer", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14055 );

    BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface = lpInput->GetCoronaSubmissionInterface();
    CGS_ASSERT_AT( lpCoronaSubmissionInterface != 0, "lpCoronaSubmissionInterface != NULL", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14060 );

    const Vector4 lZero = rw::math::vpu::GetVector4_Zero();
    for ( s32 liEntity = 0; liEntity < liVisibleEntityCount; ++liEntity )
    {
        laFrontLights[ liEntity ] = lZero;
        laRearLights[ liEntity ]  = lZero;
    }

    if ( !lpShadowMap->IsRenderingShadowMap() )
    {
        CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_Vehicles );
        for ( s32 liEntityIdx = 0; liEntityIdx < liVisibleEntityCount; ++liEntityIdx )
        {
            SubmitCoronasForVehicle( lpCoronaSubmissionInterface,
                                     laTrafficRenderInfos[ liEntityIdx ].muEntityIndex,
                                     lCameraPosition, lCameraDirection,
                                     laFrontLights[ liEntityIdx ], laRearLights[ liEntityIdx ] );
        }
        CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_Vehicles );

        RenderTrafficLightCoronas( lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection );
    }

    // One budget for the whole loop: RenderTrafficCar gives five damaged cars a frame the expensive path.
    s32 liNumDamagedVehiclesRendered = 0;
    for ( s32 liEntityIdx = 0; liEntityIdx < liVisibleEntityCount; ++liEntityIdx )
    {
        const VehicleRenderInfo& lRenderInfo = laTrafficRenderInfos[ liEntityIdx ];

        RenderTrafficCar( lpDispatchFrame,
                          lRenderInfo.muEntityIndex,
                          lCameraPosition,
                          lFogScattering,
                          lFogColourPlusWhiteLevel,
                          lpBlobbyShadowRenderer,
                          liModelOnlyDisplayList,
                          liOpaqueList,
                          liTransparentList,
                          lpShadowMap,
                          lRenderInfo.mLOD,
                          laFrontLights[ liEntityIdx ],
                          laRearLights[ liEntityIdx ],
                          &liNumDamagedVehiclesRendered );
    }

    lpInput->UnlockForRead();
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateSceneUpdateEvents  @ 0x8273B568   (.cpp 14131)
//
// THE PER-FRAME SCENE MOVER. Without it a traffic car's scene entity stays wherever
// CreateNewVehicleEntities' AddEntity put it and the frustum filter culls it against the
// wrong bounds.
//
// The console splits LegacySrc's single loop into two bit-set walks over
// (mVehiclesWithEntities & mAliveVehicles), and the split is behavioural, not cosmetic:
// the NON-collidable arm publishes the RAW transform position, while the collidable arm
// publishes the bbox-offset position and, when not frozen, the whole bbox-offset transform.
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateSceneUpdateEvents(BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_AE_NonCollidable;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_AE_Collidable;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_NonCollidable;

    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 14131);
    BrnTrafficIO::OutputBuffer_PostPhysics::SceneInputInterface* lpSceneInputInterface = lpOutput->GetSceneInputInterface();
    CGS_ASSERT_AT(lpSceneInputInterface != 0, "lpSceneInputInterface", CGS_ARTIST_FILE, 14139);

    lVehicles_AE_NonCollidable.SetAnd(mVehicleSoaData.mVehiclesWithEntities, mVehicleSoaData.mAliveVehicles);
    lVehicles_AE_Collidable.SetAnd(mVehicleSoaData.mCollidableVehicles, lVehicles_AE_NonCollidable);
    lVehicles_NonCollidable.SetInverse(mVehicleSoaData.mCollidableVehicles);
    lVehicles_AE_NonCollidable.SetAnd(lVehicles_AE_NonCollidable, lVehicles_NonCollidable);

    // Without collision only the entity moves.
    for (lItVehicle = lVehicles_AE_NonCollidable.Begin();
         lItVehicle != lVehicles_AE_NonCollidable.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
        lpSceneInputInterface->SetEntityPosition(MakeTrafficEntityId(luVehicle), lTransform.Pos());
    }

    // With it the bounding box offset is applied first, and the volume follows unless frozen.
    for (lItVehicle = lVehicles_AE_Collidable.Begin();
         lItVehicle != lVehicles_AE_Collidable.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        const Vehicle* lpVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 14177);
        CGS_ASSERT_AT(lpVehicle->HasEntity(), "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 14178);
        CGS_ASSERT_AT(lpVehicle->IsCollidable(), "lpVehicle->IsCollidable()", CGS_ARTIST_FILE, 14179);
        CGS_ASSERT_AT((lpVehicle->IsFrozen() && lpVehicle->IsPhysical()) || !lpVehicle->IsFrozen(),
                      "(lpVehicle->IsFrozen() && lpVehicle->IsPhysical()) || !lpVehicle->IsFrozen()", CGS_ARTIST_FILE, 14180);

        const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
        Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
        Matrix44Affine lTranslate = rw::math::vpu::Matrix44AffineFromTranslation(lpVehicleTypeRuntime->GetBBoxOffset());
        lTransform = lTranslate * lTransform;

        lpSceneInputInterface->SetEntityPosition(MakeTrafficEntityId(luVehicle), lTransform.Pos());
        if (!lpVehicle->IsFrozen())
        {
            lpSceneInputInterface->SetVolumeInstanceTransform(MakeTrafficVolumeInstanceId(luVehicle), lTransform);
        }
    }
}

// ----------------------------------------------------------------------------
// ProcessNearbyTrafficSceneQueryResults
//
// ⭐ THE ONLY WRITER OF mNearMissTrafficCollection / mNearMissRaceCarCollection. With it
// absent both collections read empty for the whole session, so the race-car module's drain
// (UpdateTrafficAndRaceCarNearMisses) and NearMissManager's tick ran on empty lists and no
// near miss could ever fire.
//
// Asserts that belong to an accessor are left where they belong: the "IsAlive()" tripwires
// the ship inlines ahead of GetVehicleType / GetSpeed / IsHornOn / IsAlarmOn live in those
// accessors, and the "luIndex < KU_MAX_TOTAL_TRAFFIC" bounds live in GetVehicle /
// GetVehicleTransform / GetVehicleSpecies. Only the ones this function owns are written here.
// ----------------------------------------------------------------------------
void TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults(
        const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
        BrnTrafficIO::OutputBuffer_PostPhysics*      lpOutput)
{
    CGS_ASSERT_AT(lpOutput != NULL, "lpOutput != NULL", CGS_ARTIST_FILE, 14212);

    const BrnTrafficIO::InputBuffer_PostPhysics::SceneResultQueue* lpSceneResultQueue = lpInput->GetSceneResultQueue();
    if (lpSceneResultQueue->GetLength() != 0)
    {
        // The horn tally spans the whole drain: it is never reset per result batch.
        u32                     luHornCount = 0;
        const CgsModule::Event* lpEvent     = NULL;
        s32                     liSize      = 0;

        lpSceneResultQueue->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent != NULL)
        {
            const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpCoarseTestResult =
                static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>(lpEvent);

            if (lpCoarseTestResult->mQueryId.mId == K_TRAFFIC_VOLUME_QUERY_ID.mId)
            {
                const Vector3       lPlayerPosition            = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition();
                EActiveRaceCarIndex lPlayerActiveRaceCarIndex  = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerActiveRaceCarIndex();
                f32                 lfPlayerSpeed              =
                    lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(lPlayerActiveRaceCarIndex)->mfSpeedMPH;
                u16                 lPlayerEntityId            = static_cast<u16>(lPlayerActiveRaceCarIndex);

                mNearMissTrafficCollection.Construct();
                mNearMissRaceCarCollection.Construct();

                for (s32 liIndex = 0; liIndex < lpCoarseTestResult->miNumResults; ++liIndex)
                {
                    CgsSceneManager::EntityId lEntityId = lpCoarseTestResult->GetEntityIds()[liIndex];
                    u32                       luVehicle = lEntityId.GetEntityIndex();

                    if (lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
                    {
                        CGS_ASSERT_AT(lEntityId.GetEntityIndex() < KU_MAX_TOTAL_TRAFFIC,
                                      "lEntityId.GetEntityIndex() < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 14255);

                        // The bound is the attempted count, not the written one (0x82726F20).
                        for (s32 liTestIndex = liIndex + 1; liTestIndex < lpCoarseTestResult->miNumResultsAttempted; ++liTestIndex)
                        {
                            CGS_ASSERT_STREAM_AT(lEntityId != lpCoarseTestResult->GetEntityIds()[liTestIndex],
                                                 "Found duplicate traffic entity in scene query result: "
                                                     << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lEntityId),
                                                 CGS_ARTIST_FILE, 14261);
                        }

                        const Vehicle* lpVehicle = GetVehicle(luVehicle);
                        if (lpVehicle->IsAlive())
                        {
                            Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
                            CGS_ASSERT_AT(lpVehicle->HasEntity(), "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 14273);

                            {
                                u32   luAssetId  = mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()].muAssetId;
                                CgsID lVehicleId = mpData->mpaVehicleAssets[luAssetId].GetVehicleId();

                                u16                       luTypeIndex = lpVehicle->GetVehicleType();
                                const VehicleTypeRuntime* lpRuntime   = GetVehicleTypeRuntime(luTypeIndex);

                                // The director is handed the box centre in world space, not the vehicle origin.
                                Matrix44Affine lAdjustedLocalTransform = lTransform;
                                lAdjustedLocalTransform.Pos() += rw::math::vpu::TransformVector(lpRuntime->GetBBoxOffset(), lTransform);

                                BrnTrafficIO::TrafficDirectorEntity lTrafficEntity(lAdjustedLocalTransform, lTransform.At() * lpVehicle->GetSpeed(),
                                                                                   lpRuntime->GetBBoxHalfSize(), lVehicleId, static_cast<u16>(luVehicle));
                                lpOutput->GetTrafficDirectorOutputInterface()->AddTrafficEntity(lTrafficEntity);
                            }

                            // The sound system gets everything except the trailers.
                            if (GetVehicleSpecies(luVehicle) != Vehicle::E_SPECIES_TRAILER)
                            {
                                CGS_ASSERT_AT(lpVehicle->HasEntity(), "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 14298);

                                u8   lu8VehicleClass = mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()].muVehicleClass;
                                bool lbIsEngineOn    = true;
                                bool lbIsHornOn      = lpVehicle->IsHornOn();
                                BrnTrafficIO::TrafficSoundEntity::AlarmType leAlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_NONE;

                                // A parked car has no engine running; its alarm alternates between two kinds by vehicle index.
                                if (lpVehicle->IsOfStaticSpecies())
                                {
                                    lbIsEngineOn = false;
                                    lbIsHornOn   = false;
                                    if (lpVehicle->IsAlarmOn())
                                    {
                                        u32 luAlarmVal = luVehicle & 1;
                                        if (luAlarmVal == 0)
                                        {
                                            leAlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_CLASSIC;
                                        }
                                        else
                                        {
                                            lbIsHornOn  = lpVehicle->IsHornOn();
                                            leAlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_HORN;
                                        }
                                    }
                                }

                                // Showtime: at most ten horns, and only near the player.
                                if (mbPlayingShowtimeMode && lbIsHornOn)
                                {
                                    if (luHornCount < KI_MAX_HOOTING_VEHICLES)
                                    {
                                        Vector3  lVehiclePos        = lTransform.Pos();
                                        Vector3  lDiff              = lVehiclePos - mShowtimePlayerGroundPos;
                                        VecFloat lfDistFromPlayerSq = rw::math::vpu::MagnitudeSquared(lDiff);
                                        if (lfDistFromPlayerSq > kfShowTime_HornMaxDistSq_HornMaxHeight_ZW.GetX()
                                            || rw::math::vpu::Abs(lDiff.GetY()) > kfShowTime_HornMaxDistSq_HornMaxHeight_ZW.GetY())
                                        {
                                            lbIsHornOn = false;
                                        }
                                    }
                                    else
                                    {
                                        lbIsHornOn = false;
                                    }
                                }

                                if (lbIsHornOn)
                                {
                                    ++luHornCount;
                                }

                                BrnTrafficIO::TrafficSoundEntity lTrafficEntity(lTransform, lEntityId, lpVehicle->GetSpeed(), lu8VehicleClass,
                                                                                static_cast<u16>(luVehicle), lbIsEngineOn, lbIsHornOn,
                                                                                lpVehicle->IsCrashing(), lpVehicle->IsPhysical(), leAlarmType);
                                lpOutput->GetTrafficSoundOutputInterface()->AddTrafficEntity(lTrafficEntity);
                            }
                        }

                        // Every traffic id the query returned is a near-miss candidate, alive or not.
                        if (lfPlayerSpeed > KF_MIN_PLAYER_SPEED_FOR_NEAR_MISS)
                        {
                            f32 lfDistanceForNearMiss = rw::math::vpu::Magnitude(GetVehicleTransform(luVehicle).Pos() - lPlayerPosition);
                            if (lfDistanceForNearMiss <= KF_MIN_PLAYER_DISTANCE_FOR_NEAR_MISS)
                            {
                                BrnTrafficIO::NearMissData lNearMissData;
                                lNearMissData.muCarId    = luVehicle;
                                lNearMissData.mfDistance = lfDistanceForNearMiss;
                                if (!mNearMissTrafficCollection.IsFull())
                                {
                                    mNearMissTrafficCollection.Append(lNearMissData);
                                }
                            }
                        }
                    }
                    else if (lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
                    {
                        if (lfPlayerSpeed > KF_MIN_PLAYER_SPEED_FOR_NEAR_MISS)
                        {
                            CGS_ASSERT_AT(!rw::math::vpu::IsZero(lPlayerPosition), "!RwMathVPU::IsZero(lPlayerPosition)", CGS_ARTIST_FILE, 14402);

                            Vector3 lActiveRaceCarPosition = lpInput->GetVehicleOutputInterface()->GetRaceCarState(luVehicle)->mTransform.Pos();
                            CGS_ASSERT_AT(!rw::math::vpu::IsZero(lActiveRaceCarPosition), "!RwMathVPU::IsZero(lActiveRaceCarPosition)", CGS_ARTIST_FILE, 14405);

                            // The player's own car is not a near miss with itself.
                            if (lPlayerEntityId != luVehicle)
                            {
                                f32 lfDistanceForNearMiss = rw::math::vpu::Magnitude(lPlayerPosition - lActiveRaceCarPosition);
                                if (lfDistanceForNearMiss <= KF_MIN_PLAYER_DISTANCE_AGAINST_OTHER_PLAYER_FOR_NEAR_MISS)
                                {
                                    BrnTrafficIO::NearMissData lNearMissData;
                                    lNearMissData.muCarId    = luVehicle;
                                    lNearMissData.mfDistance = lfDistanceForNearMiss;
                                    if (!mNearMissRaceCarCollection.IsFull())
                                    {
                                        mNearMissRaceCarCollection.Append(lNearMissData);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            lpSceneResultQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }
}

// ============================================================================================
// THE TWO DRAINS of maNewCrashedVehicles, landed beside their one producer above.
//
// ⭐⭐ WHY THEY ARE HERE. RecordTrafficVehicleIsPhysical appends one TrafficCrashInfo per
// promotion into a 160-slot ::Array, and until this wave NEITHER console drain had a body, so
// nothing but Reset() ever shortened it. The array's count word sits immediately after its 160
// records (X360 +0x572EC == this + 357100 == base + 0xA00), so append #161 does not fault -- it
// writes an EntityId (>= 33.5 M for a traffic id) OVER THE COUNT, and #162 then indexes at that
// count: a store roughly half a gigabyte past the record. Latent, not fired, and of exactly the
// family the campaign has now hit three times (a write that only becomes reachable once some
// other gate is opened). Landing the demotion valve makes promotions unbounded over a session,
// which is precisely what would have taken this from latent to live.
//
// The two are NOT interchangeable and only one of them shortens anything:
//   * GenerateVehicleCrashedEvents @0x82727768 (PostPhysicsUpdate) tells the CRASH MODULE about
//     each record and clears its mbNeedsToBeSentToCrashModule flag. It never removes a record.
//   * GenerateCrashedVehicleEvents @0x82720030 (PreSceneUpdate) re-registers the collision
//     volume and then CLEARS THE WHOLE ARRAY at its tail. That Clear is the bound.
// Their ORDER matters and the console encodes it as an assert: the PreScene drain fires
// "We forgot to tell the crash module about ..." on any record still flagged, which can only
// happen if the PostPhysics drain did not run first.
// ============================================================================================

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::GenerateVehicleCrashedEvents  @0x82727768  (273 insns)
//   DWARF `void GenerateVehicleCrashedEvents(OutputBuffer_PostPhysics*)` (BrnTrafficUnity.cpp
//   :20156).
//
// One record per newly crashed traffic car handed to the crash module, guarded by
// mVehiclesAddedToCrashModule so a car is announced once. That bit array is the module member
// at X360 +164480 (`addis r22, r22, 3 ; addi r22, r22, -0x7D80`), i.e. the FastBitArray that
// sits immediately BEFORE mVehicleSoaData -- reached by name here. Its other half is
// EnsureVehicleRemovedFromCrashModule (_wT5_01.cpp), which clears the same bit.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::GenerateVehicleCrashedEvents(BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 14447);                              // .cpp 14447

    for (u32 luCrashedVehicle = 0; luCrashedVehicle < maNewCrashedVehicles.GetLength(); ++luCrashedVehicle)
    {
        TrafficCrashInfo* lpCrashInfo = &maNewCrashedVehicles[luCrashedVehicle];

        if (lpCrashInfo->mbNeedsToBeSentToCrashModule)
        {
            CgsSceneManager::EntityId lVictimId = lpCrashInfo->mVictimId;
            CgsSceneManager::EntityId lCauserId = lpCrashInfo->mCauserId;
            BrnPhysics::Vehicle::eCrashTrafficType leCrashTrafficType =
                static_cast<BrnPhysics::Vehicle::eCrashTrafficType>(lpCrashInfo->muCrashTrafficType);

            // 0x827278A4 -- the flag is cleared before the assert, so a record is consumed exactly once.
            lpCrashInfo->mbNeedsToBeSentToCrashModule = false;

            CGS_ASSERT_STREAM_AT(leCrashTrafficType != BrnPhysics::Vehicle::eCrashTrafficType_Slammed,
                "Someone has requested to send slammed traffic vehicle " << lVictimId.GetEntityIndex()
                    << " to the crash module",
                CGS_ARTIST_FILE, 14466);

            u32 luVehicle = lVictimId.GetEntityIndex();
            CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 14471);

            if (GetVehicle(luVehicle)->IsAlive())
            {
                CgsSceneManager::VolumeInstanceId lVictimVolume = 0;
                lVictimVolume.SetEntityId(lVictimId);

                if (!mVehiclesAddedToCrashModule.IsBitSet(luVehicle))
                {
                    lpOutput->GetCrashTrafficInputInterface()->AddCrashingTraffic(lVictimVolume, lCauserId, leCrashTrafficType);
                    mVehiclesAddedToCrashModule.SetBit(luVehicle);
                }
            }
        }
    }
}

// ============================================================================
// SubmitCoronasForVehicle  @ 0x82727BB0 (DWARF BrnTrafficEntityModule.cpp:14366)
//
// X360 only: replay playback reads the pose, the type and the light state from the recorded frame
// (0x82727D54..0x82727E2C).
// ============================================================================
void
TrafficEntityModule::SubmitCoronasForVehicle( BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                              u32 luVehicle,
                                              Vector3 lCameraPosition,
                                              Vector3 /*lCameraDirection*/,
                                              Vector4& lFrontLights,
                                              Vector4& lRearLights )
{
    if ( mbTrafficIsHidden )
    {
        return;
    }

    Vector3 lCoronaDirection;
    CGS_ASSERT_AT( lpCoronaSubmissionInterface != 0, "lpCoronaSubmissionInterface != NULL", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14525 );

    const TrafficPhysicsInfo* lpPhysicsInfo = 0;
    Matrix44Affine            lTransform;
    s32                       liModelId;
    f32                       lfHiBeamLightOpacity;
    f32                       lfIndicatorLightOpacity;
    f32                       lfSpotLightOpacity;
    bool                      lbShouldHaveBrakeLightsOn;
    bool                      lbShouldHaveLeftIndicatorOn;
    bool                      lbShouldHaveRightIndicatorOn;
    bool                      lbAlarmFlash;

    if ( !mbReplayPlayback )
    {
        const Vehicle* lpVehicle = GetVehicle( luVehicle );
        if ( !lpVehicle->HasEntity() )
        {
            return;
        }

        if ( lpVehicle->IsPhysical() )
        {
            lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl( luVehicle );
            if ( lpPhysicsInfo->mbIsFatallyCrashing )
            {
                return;
            }
        }

        lTransform = GetVehicleTransform( luVehicle );
        liModelId  = lpVehicle->GetVehicleType();

        lfHiBeamLightOpacity    = 1.0f - lpVehicle->GetHeadlightWarmth();
        lfIndicatorLightOpacity = lpVehicle->GetIndicatorBulbWarmth();
        lfSpotLightOpacity      = rw::math::fpu::Clamp( 0.8f /* 0x820BA5B4 */ - lpVehicle->GetHeadlightWarmth(), 0.0f, 0.8f );

        lbShouldHaveBrakeLightsOn    = lpVehicle->AreBrakelightsOn();
        lbShouldHaveLeftIndicatorOn  = lpVehicle->IsLeftIndicatorOn();
        lbShouldHaveRightIndicatorOn = lpVehicle->IsRightIndicatorOn();
        lbAlarmFlash                 = lpVehicle->IsAlarmOn();
    }
    else
    {
        const BrnReplays::TrafficVehicleDataRecord* lpVehicleData = mTrafficEntitySerialiser.GetVehicleData( luVehicle );
        if ( lpVehicleData->miPhysicsIndex >= 0 )
        {
            lpPhysicsInfo = mTrafficEntitySerialiser.GetPhysicsInfo( lpVehicleData->miPhysicsIndex );
        }

        lTransform = mTrafficEntitySerialiser.GetVehicleTransform( luVehicle )->mTransform;
        liModelId  = lpVehicleData->muVehicleType;

        lfHiBeamLightOpacity    = 1.0f - ( ( lpVehicleData->muFlags & 1 ) == 1 ? 1.0f : 0.0f );
        lfIndicatorLightOpacity = 1.0f;
        lfSpotLightOpacity      = rw::math::fpu::Clamp( 0.8f /* 0x820BA5B4 */ - ( ( lpVehicleData->muFlags & 1 ) == 1 ? 1.0f : 0.0f ), 0.0f, 0.8f );

        lbShouldHaveBrakeLightsOn    = ( lpVehicleData->muFlags & 2 ) != 0;
        lbShouldHaveLeftIndicatorOn  = ( lpVehicleData->muFlags & 4 ) != 0;
        lbShouldHaveRightIndicatorOn = ( lpVehicleData->muFlags & 8 ) != 0;
        lbAlarmFlash                 = ( lpVehicleData->muFlags & 16 ) != 0;
    }

    // Double the coronas' size by the far end of the scaling range.
    VecFloat lfDistFromCamera = rw::math::vpu::Magnitude( lTransform.Pos() - lCameraPosition );
    VecFloat lfClampedDist    = rw::math::vpu::Max<VecFloat>( lfDistFromCamera - KF_CORONA_SCALE_DIST_AT_ONE, rw::math::vpu::GetVecFloat_Zero() );
    VecFloat lfSizeParam      = lfClampedDist * ( 1.0f / ( KF_CORONA_SCALE_DIST_AT_TWO - KF_CORONA_SCALE_DIST_AT_ONE ) );   // 0x820BE730
    VecFloat lfSizeScale      = rw::math::vpu::Lerp( rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Two(), lfSizeParam );
    f32      lfLightScale     = lfSizeScale;

    f32 lfBrakeLightOpacity        = 1.0f;
    f32 lfFrontRunningLightOpacity = 1.0f;
    f32 lfTailRunningLightOpacity  = 1.0f;

    bool lbShouldHaveRunningLightsOn = true;
    bool lbShouldHaveRearLightsOn    = true;

    if ( GetVehicleSpecies( luVehicle ) == Vehicle::E_SPECIES_STATIC )
    {
        if ( lbAlarmFlash )
        {
            lbShouldHaveRunningLightsOn  = false;
            lbShouldHaveRearLightsOn     = false;
            lbShouldHaveBrakeLightsOn    = false;
            lbShouldHaveLeftIndicatorOn  = false;
            lbShouldHaveRightIndicatorOn = false;
        }
        else
        {
            lbShouldHaveRunningLightsOn  = lbShouldHaveLeftIndicatorOn && ( luVehicle & 4 ) == 4;
            lbShouldHaveRearLightsOn     = lbShouldHaveLeftIndicatorOn;
            lbShouldHaveBrakeLightsOn    = lbShouldHaveLeftIndicatorOn;
            lbShouldHaveRightIndicatorOn = lbShouldHaveLeftIndicatorOn;
        }
    }

    if ( lbShouldHaveRunningLightsOn )
    {
        lRearLights.SetY( rw::math::vpu::GetVecFloat_One() );
    }
    if ( lbShouldHaveBrakeLightsOn )
    {
        lRearLights.SetX( rw::math::vpu::GetVecFloat_One() );
    }

    CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> lpPhysicsSpec(
        maTrafficVehiclePhysicsSpecs[ liModelId ].GetResourceHandle() );

    Matrix44Affine lHandlingToModelTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
        lpPhysicsSpec->mCarModelSpaceToHandlingBodySpaceTransform );
    Matrix44Affine lTagPointToWorldMat = rw::math::vpu::Mult( lHandlingToModelTransform, lTransform );

    const BrnPhysics::Deformation::LocatorPointSpecList& lLightLocators = lpPhysicsSpec->GetLightLocators();
    u32 luTagPoint;
    s32 liNumLocators;

    if ( lpPhysicsInfo == 0 )
    {
        liNumLocators = lLightLocators.GetNumLocatorPoints();
    }
    else
    {
        liNumLocators = lpPhysicsInfo->miNumLightLocators;
    }

    for ( luTagPoint = 0; luTagPoint < static_cast<u32>( liNumLocators ); ++luTagPoint )
    {
        BrnPhysics::Deformation::ETagPointType leLocatorType;
        Vector3                                lLocatorPos;

        if ( lpPhysicsInfo != 0 )
        {
            CGS_ASSERT_AT( static_cast<s8>( lpPhysicsInfo->maLightTagPointTypes[ luTagPoint ] ) <= BrnPhysics::Deformation::E_TAGPOINT_COUNT,
                           "lpPhysicsInfo->maLightTagPointTypes[luTagPoint] <= BrnPhysics::Deformation::E_TAGPOINT_COUNT", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14663 );
            leLocatorType = static_cast<BrnPhysics::Deformation::ETagPointType>( static_cast<s8>( lpPhysicsInfo->maLightTagPointTypes[ luTagPoint ] ) );
            lLocatorPos   = lpPhysicsInfo->maLightLocatorPositions[ luTagPoint ];
        }
        else
        {
            leLocatorType = lLightLocators.GetLocatorTy( luTagPoint );
            lLocatorPos   = lLightLocators.GetLocatorXf( luTagPoint )->Pos();
        }

        switch ( leLocatorType )
        {
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKELEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKERIGHT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKECENTRE:
            if ( lbShouldHaveBrakeLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, -lTransform.At(), lfLightScale,
                                                        lfBrakeLightOpacity, eCoronaTypeTrafficBrakeLight );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORREARLEFT:
            if ( lbShouldHaveLeftIndicatorOn )
            {
                if ( leLocatorType == BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTLEFT )
                {
                    lCoronaDirection = lTransform.At();
                }
                else
                {
                    lCoronaDirection = -lTransform.At();
                }

                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lCoronaDirection, lfLightScale,
                                                        lfIndicatorLightOpacity, eCoronaTypeTrafficIndicator );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTRIGHT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORREARRIGHT:
            if ( lbShouldHaveRightIndicatorOn )
            {
                if ( leLocatorType == BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTRIGHT )
                {
                    lCoronaDirection = lTransform.At();
                }
                else
                {
                    lCoronaDirection = -lTransform.At();
                }

                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lCoronaDirection, lfLightScale,
                                                        lfIndicatorLightOpacity, eCoronaTypeTrafficIndicator );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTRUNNINGLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTRUNNINGRIGHT:
            if ( lbShouldHaveRunningLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfFrontRunningLightOpacity, eCoronaTypeTrafficHeadLight );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfHiBeamLightOpacity, eCoronaTypeTrafficHeadLight );
                lFrontLights.SetY( 1.0f );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_REARRUNNINGLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_REARRUNNINGRIGHT:
            if ( lbShouldHaveRearLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, -lTransform.At(), lfLightScale,
                                                        lfTailRunningLightOpacity, eCoronaTypeTrafficRearLight );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTSPOTLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTSPOTRIGHT:
            if ( lbShouldHaveRunningLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLightLocators.GetLocatorXf( luTagPoint )->Pos(),
                                                                         lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfSpotLightOpacity, eCoronaTypeTrafficSpotlights );
            }
            break;
        }
    }
}

// ----------------------------------------------------------------------------
// StoreAISceneResultsForNextFrame @0x82728400  (DWARF BrnTrafficEntityModule.cpp:14621)
//
// The pre-physics drain of the per-race-car AI frustum queries AIPostSceneQueryRequests posts
// every post-scene. The scene pass answers them into the pre-physics input's scene-result queue
// (WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics); this keeps each car's answer
// as that car's maStoredAITrafficData record, which the NEXT post-scene's
// ConvertSceneResultsToTrafficDataForAI turns into TrafficAIEntity records for the AI module.
// It is the ONLY writer of the records' id lists.
//
//   0x82728414  assert( lpInput != NULL )                              baked line 14808 (0x39D8)
//   0x8272843C  sub_82711310 == InputBuffer_PrePhysics::GetSceneResultQueue() const (the read-lock
//               tripwire, then lpInput + 0x28C30)
//   0x82728448  GetLength() > 0, else nothing (cmpwi / ble)
//   0x8272846C  GetFirstEvent / 0x827284FC GetNextEvent, walking while the event pointer is set
//   0x827284A0  the query id (+0) in [dword_82F2FE8C, dword_8300CB54]   (cmplw blt / cmplw bgt)
//   0x827284B8  n = +8 (miNumResultsAttempted -- the SECOND count; the scene pass writes the
//               attempted count there, 0x828C67F8) ; `cmpwi n, 0x20 ; ble` -> n = min(n, 32)
//   0x827284CC  record = maStoredAITrafficData[id - base] (mulli 0x88)
//   0x827284E0  meRaceCarIndex = id - base (stwx +0x79388)
//   0x827284E4  memcpy( maTrafficEntityIDs (+0x79390), the ids at +0xC, 4 * n )
//   0x827284E8  miNumTrafficIDs = n (stwx +0x7938C)
// Results for any other query id (the nearby-traffic sphere, 99) are passed over.
// ----------------------------------------------------------------------------
void TrafficEntityModule::StoreAISceneResultsForNextFrame( const BrnTrafficIO::InputBuffer_PrePhysics* lpInput )
{
    CGS_ASSERT_AT( lpInput != NULL, "lpInput != NULL" , KAC_ARTIST_ASSERT_SOURCE, 14808);   // baked line 14808

    const BrnTrafficIO::InputBuffer_PrePhysics::SceneResultQueue* lpSceneResultQueue =
        lpInput->GetSceneResultQueue();

    if ( lpSceneResultQueue->GetLength() > 0 )
    {
        // DWARF BrnTrafficEntityModule.cpp:14632 .. :14634 and :14647 / :14648: lpEvent, lpCoarseTestResult, liSize and
        // the two per-result values; no reference to the stored element (ARTIST 0x827284D0..0x827284E8 indexes
        // maStoredAITrafficData at each store: `stwx r11,r31,r26 ; ... ; stwx r30,r31,r28`).
        const CgsModule::Event* lpEvent = NULL;
        const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpCoarseTestResult;
        s32                     liSize  = 0;
        lpSceneResultQueue->GetFirstEvent( &lpEvent, &liSize );

        while ( lpEvent != NULL )
        {
            lpCoarseTestResult =
                static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>( lpEvent );

            if ( lpCoarseTestResult->mQueryId >= K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID &&
                 lpCoarseTestResult->mQueryId <= K_MAX_AI_TRAFFIC_VOLUME_QUERY_ID )
            {
                const s32 liRaceCarIndex =
                    static_cast<s32>( lpCoarseTestResult->mQueryId - K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID );

                s32 liNumResultsToCopy = lpCoarseTestResult->miNumResultsAttempted;
                if ( liNumResultsToCopy > BrnTrafficIO::KI_MAX_TRAFFIC_NEAR_A_RACECAR )
                {
                    liNumResultsToCopy = BrnTrafficIO::KI_MAX_TRAFFIC_NEAR_A_RACECAR;
                }

                maStoredAITrafficData[ liRaceCarIndex ].meRaceCarIndex = static_cast<EActiveRaceCarIndex>( liRaceCarIndex );
                std::memcpy( maStoredAITrafficData[ liRaceCarIndex ].maTrafficEntityIDs, lpCoarseTestResult->GetEntityIds(),
                             sizeof( CgsSceneManager::EntityId ) * static_cast<u32>( liNumResultsToCopy ) );
                maStoredAITrafficData[ liRaceCarIndex ].miNumTrafficIDs = liNumResultsToCopy;
            }

            lpSceneResultQueue->GetNextEvent( lpEvent, &lpEvent, &liSize );
        }
    }
}

// ----------------------------------------------------------------------------
// CreateTrafficAIEntity
//
// Build one AI-visible record for traffic vehicle luIndex: its planar centre and velocity
// (both world XZ) and its eight world-space bounding-box corners.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CreateTrafficAIEntity( u32                             luVehicle,
                                                 const VehicleTypeRuntime*       lpRuntime,
                                                 EActiveRaceCarIndex             leAICarIndex,
                                                 BrnTrafficIO::TrafficAIEntity*  lpResultTrafficEntity )
{
    const Vehicle* lpVehicle = GetVehicle( luVehicle );
    Matrix44Affine lVehicleTransform = GetVehicleTransform( luVehicle );

    lpResultTrafficEntity->meNearbyRaceCarIndex = leAICarIndex;
    lpResultTrafficEntity->mVelocity.SetZero();

    Vector3 lBBOffset = lpRuntime->GetBBoxOffset();
    Vector3 lXAddition;
    Vector3 lYAddition;
    Vector3 lZAddition;

    lXAddition.SetZero();
    lYAddition.SetZero();
    lZAddition.SetZero();
    lXAddition.SetX( lpRuntime->GetBBoxHalfSize().X() );
    lYAddition.SetY( lpRuntime->GetBBoxHalfSize().Y() );
    lZAddition.SetZ( lpRuntime->GetBBoxHalfSize().Z() );

    // The AI works in the world XZ plane: lane 0 is world X, lane 1 is world Z.
    lpResultTrafficEntity->mCentre.SetX( lVehicleTransform.Pos().X() + lBBOffset.X() );
    lpResultTrafficEntity->mCentre.SetY( lVehicleTransform.Pos().Z() + lBBOffset.Z() );

    lpResultTrafficEntity->mVelocity.SetX( lVehicleTransform.At().X() * lpVehicle->GetSpeed() );
    lpResultTrafficEntity->mVelocity.SetY( lVehicleTransform.At().Z() * lpVehicle->GetSpeed() );

    // Corner i takes +X for bit 0, +Y for bit 1 and -Z for bit 2, all about the box offset (0x82718B20..0x82718BA0).
    lpResultTrafficEntity->maBBCorners[0] = lBBOffset - lXAddition - lYAddition + lZAddition;
    lpResultTrafficEntity->maBBCorners[1] = lBBOffset + lXAddition - lYAddition + lZAddition;
    lpResultTrafficEntity->maBBCorners[2] = lBBOffset - lXAddition + lYAddition + lZAddition;
    lpResultTrafficEntity->maBBCorners[3] = lBBOffset + lXAddition + lYAddition + lZAddition;
    lpResultTrafficEntity->maBBCorners[4] = lBBOffset - lXAddition - lYAddition - lZAddition;
    lpResultTrafficEntity->maBBCorners[5] = lBBOffset + lXAddition - lYAddition - lZAddition;
    lpResultTrafficEntity->maBBCorners[6] = lBBOffset - lXAddition + lYAddition - lZAddition;
    lpResultTrafficEntity->maBBCorners[7] = lBBOffset + lXAddition + lYAddition - lZAddition;

    rw::math::vpu::TransformPoints( lpResultTrafficEntity->maBBCorners, BrnTrafficIO::KI_BB_NUM_CORNERS,
                                    lVehicleTransform, lpResultTrafficEntity->maBBCorners );
}

// ----------------------------------------------------------------------------
// ConvertSceneResultsToTrafficDataForAI
//
// Turn last frame's per-race-car nearby-traffic id lists into this frame's AI interface
// contents, then empty each list.
// ----------------------------------------------------------------------------
void TrafficEntityModule::ConvertSceneResultsToTrafficDataForAI( BrnTrafficIO::OutputBuffer_PostScene* lpOutput )
{
    CGS_ASSERT_AT( lpOutput != NULL, "lpOutput != NULL" , CGS_ARTIST_FILE, 14919);

    for ( EActiveRaceCarIndex leAICarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leAICarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leAICarIndex++ )
    {
        StoredAITrafficData* lpCurrentAICar = &maStoredAITrafficData[ leAICarIndex ];

        for ( s32 liNearbyTraffic = 0; liNearbyTraffic < lpCurrentAICar->miNumTrafficIDs; ++liNearbyTraffic )
        {
            CgsSceneManager::EntityId lTrafficID = lpCurrentAICar->maTrafficEntityIDs[ liNearbyTraffic ];

            CGS_ASSERT_AT( lTrafficID.GetOwner() == KU_OWNER_TRAFFIC_VEHICLE,
                        "lTrafficID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE" , CGS_ARTIST_FILE, 14937);
            CGS_ASSERT_AT( lTrafficID.GetEntityIndex() < KU_MAX_TOTAL_TRAFFIC,
                        "lTrafficID.GetEntityIndex() < KU_MAX_TOTAL_TRAFFIC" , CGS_ARTIST_FILE, 14938);

            u32            luVehicle = lTrafficID.GetEntityIndex();
            const Vehicle* lpVehicle = GetVehicle( luVehicle );

            if ( lpVehicle->IsAlive() )
            {
                CGS_ASSERT_AT( lpVehicle->HasEntity(), "lpVehicle->HasEntity()" , CGS_ARTIST_FILE, 14945);

                u16                       luTypeIndex = lpVehicle->GetVehicleType();
                const VehicleTypeRuntime* lpRuntime   = GetVehicleTypeRuntime( luTypeIndex );
                BrnTrafficIO::TrafficAIEntity lTrafficEntity;
                CreateTrafficAIEntity( luVehicle, lpRuntime, leAICarIndex, &lTrafficEntity );
                lpOutput->GetTrafficAIInterface()->AddTrafficEntity( lTrafficEntity );
            }
        }

        lpCurrentAICar->miNumTrafficIDs = 0;
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GenerateNetworkUpdateEvents  @ 0x827287A8   (.cpp 14792; crash parity
// FX-NETCRASH, online hull set piece 1, 2026-09-25)
//
// Caller: PostPhysicsUpdate @0x8274E6D0, EVERY frame (0x8274EEA0, between UpdateEventStarts and
// ProcessTrafficTypeRequests). It fills the traffic network OUTPUT interface, which
// BridgeEntityModulesToOutput_PostPhysics leg 13 (0x827AF0D4) hands to the world output and
// BrnGameModule on to the network module. There, TrafficManager::HandleSendingRestartTrafficMessages
// reads the active-hull table (GetActiveHulls asserts mbActiveHullsValid) and UpdateHullSync
// relays the ActivateHull queue.
//
//   0x827287C8..0x82728818  CGS_ASSERT lpInput (:14979) / lpOutput (:14980), both non-gating
//   0x8272887C..0x82728A14  for every active-race-car slot (BurnoutConstants.h:39 enum walk):
//       hull = 0xFFFF                                             `li r27, -1`
//       if (lpInput->GetActiveRaceCarOutputInterface()->IsRaceCarActive(i))   inlined: RC output
//                                                                 h:854/:855, `lhzx +0x2780+2i & 1`
//           p  = GetRaceCarState(i)->mTransform.wAxis             0x8227D690 ; lvx128 v13, r3, 0x220
//           d  = p with y := 0, minus unk_8300CCB0                vrlimi128 v10, v11(0), 4, 0 ; vsubfp
//           dd = dot3(d, d)                                       vmsum3fp128 (splat)
//           if (dd > unk_8300CCC0)                                vcmpgtfp. ; CR6 all-true
//               if (p.y > unk_8300C990 || dd > unk_8300CA10)      vspltw v11, v13, 1 ; vcmpgtfp. x2
//                   hull = (u16)mpData->mpPvs->GetHullIndexForPoint(p)     0x82208090 ; clrlwi 16
//       lpOutput->GetNetworkInterface()->SetActiveHull(i, hull)  0x82711AF0 ; inlined h:350/:351,
//                                                                 sthx +0x6C+2i ; stb 1, +0x7D
//   0x82728A18..0x82728A34  ...->SetDetectedHullSyncDivergence(mbHullSyncDivergence)  stb +0x7E
//   0x82728A38..0x82728A50  if (!mbAllowDivergentBehaviour && meState == E_STATE_RUNNING):
//   0x82728A54..0x82728AA4      if (mbNeedToBroadcastHullChange)
//                                   ...->ActivateHull(arc, hull, frame) of mHullChangeToBroadcast
//                                   (0x8271D238; lwzx +0x558E0, lhzx +0x558E4, lhzx +0x558E6),
//                                   mbNeedToBroadcastHullChange = false
//   0x82728AA8..0x82728AF4      if (IsDecisionFrame())
//                                   ...->SetDataHash(muUpdateCount, Logger::HashState(mpLogger, this))
//                                   inlined: sth +0x80, stw +0x84, stb 1 +0x7C
//
// The four vector constants are CRT dyn-init splats, read with tools/re/findinit.py + x360rd.py:
//   unk_8300CCB0 = vspltisw 0                              (thunk 0x82C66784) -- the world origin
//   unk_8300CCC0 = splat(flt_820BA5C8 == 0x42C80000, 100.0)   (thunk 0x82C667B0)
//   unk_8300C990 = splat(flt_820BA62C == 0x3F000000, 0.5)     (thunk 0x82C667D8)
//   unk_8300CA10 = splat(flt_8201C220 == 0x471C4000, 40000.0) (thunk 0x82C66800)
// Every compare reads CR6's all-lanes bit over splatted operands, so each is a scalar predicate, and
// NaN fails all three (no hull published). A car still sitting within 10 m of the origin (not yet
// placed) publishes the invalid hull, which is what makes the network side "try again next frame".
// ----------------------------------------------------------------------------
void TrafficEntityModule::GenerateNetworkUpdateEvents(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                                      BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput)
{
    EActiveRaceCarIndex leActiveRaceCarIndex;

    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 14979);     // baked .cpp 14979
    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 14980);   // baked .cpp 14980

    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        u16 lu16ActiveHull = KU_INVALID_HULL;

        if (lpInput->GetActiveRaceCarOutputInterface()->IsRaceCarActive(leActiveRaceCarIndex))
        {
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface::RaceCarState* lpRaceCarState =
                lpInput->GetActiveRaceCarOutputInterface()->GetRaceCarState(leActiveRaceCarIndex);

            // A car still sitting within 10 m of the origin (not placed yet) publishes the invalid hull.
            Vector3 lRaceCarPos = lpRaceCarState->mTransform.Pos();
            Vector3 lXZPos      = lRaceCarPos;
            lXZPos.SetY(rw::math::vpu::GetVecFloat_Zero());
            Vector3  lDiff    = lXZPos - K_HACK_NETWORK_CAR_INVALID_SPAWN_POINT;
            VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lDiff);
            if (lfDistSq > KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_SQ
                && (lRaceCarPos.GetY() > KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_MIN_Y
                    || lfDistSq > KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_Y_DIST_SQ))
            {
                lu16ActiveHull = static_cast<u16>(mpData->mpPvs->GetHullIndexForPoint(lRaceCarPos));
            }
        }

        lpOutput->GetNetworkInterface()->SetActiveHull(leActiveRaceCarIndex, lu16ActiveHull);
    }

    lpOutput->GetNetworkInterface()->SetDetectedHullSyncDivergence(mbHullSyncDivergence);

    if (!mbAllowDivergentBehaviour && meState == E_STATE_RUNNING)
    {
        if (mbNeedToBroadcastHullChange)
        {
            lpOutput->GetNetworkInterface()->ActivateHull(mHullChangeToBroadcast.meActiveRaceCarIndex,
                                                          mHullChangeToBroadcast.muNewActiveHull,
                                                          mHullChangeToBroadcast.muUpdateFrame);
            mbNeedToBroadcastHullChange = false;
        }

        if (IsDecisionFrame())
        {
            // The traffic state hash the peers compare, stamped with the update it was taken on.
            lpOutput->GetNetworkInterface()->SetDataHash(muUpdateCount, mpLogger->HashState(this));
        }
    }
}

    void TrafficEntityModule::ProcessTrafficTypeRequests(
        const CgsModule::EventQueue<u16, 32>* lpRequestQueue,
        CgsModule::EventQueue<BrnTrafficIO::TrafficTypeResponse, 32>* lpResponseQueue)
    {
        // The console re-reads the source length at the bottom of every iteration
        // (0x8272B9F0 `lwz r11, 8(r26)`), so the loop condition is a live read, not a cached count.
        for (s32 liRequestIndex = 0; liRequestIndex < lpRequestQueue->GetLength(); ++liRequestIndex)
        {
            BrnTrafficIO::TrafficTypeResponse lResponse;
            lResponse.muVehicleIndex = lpRequestQueue->GetEvent(liRequestIndex);

            // Inlines TrafficEntityModule::GetVehicle -- the same
            // "luIndex < KU_MAX_TOTAL_TRAFFIC" tripwire at BrnTrafficEntityModule.h:2459.
            Vehicle* lpVehicle = GetVehicle(lResponse.muVehicleIndex);

            if (lpVehicle->IsAlive())
            {
                CGS_ASSERT_AT(lpVehicle->GetVehicleType() < mpData->muNumVehicleTypes,
                           "lpVehicle->GetVehicleType() < mpData->muNumVehicleTypes", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 15763);  // baked .cpp 15763
                // GetVehicleType supplies the sole IsAlive assert at ARTIST 0x8272B980.
                const VehicleTypeData* lpVehicleType =
                    &mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()];

                lResponse.meType  = static_cast<VehicleClass>(lpVehicleType->muVehicleClass);
                lResponse.mTypeId = mpData->mpaVehicleAssets[lpVehicleType->muAssetId].GetVehicleId();
            }
            else
            {
                // The console fills both fields from the same zeroed register (r17, `li r17, 0`
                // at 0x8272B890; the stores are at 0x8272B9DC/0x8272B9E0). Class 0 IS
                // E_VEHICLECLASS_CAR, so it is spelled by name -- but note the meaning is
                // "nothing to report for this slot", not a measured car.
                lResponse.meType  = E_VEHICLECLASS_CAR;
                lResponse.mTypeId = static_cast<CgsID>(0);
            }

            lpResponseQueue->AddEvent(lResponse);

        }
    }

// -------------------------------------------------------------------------------------------
// TrafficEntityModule::GenerateDriverInputs   @0x82748E78   (1,439 insns)   DWARF :1356
//
// The producer of BrnTrafficDriverControls. Structure read off the ASM; the Hex-Rays view is
// the degenerate "local variable allocation has failed" form and was not used.
//
// THE ITERATION SET IS AN INTERSECTION OF TWO SoA BIT SETS, built on the stack at
// 0x82748F0C..0x82748F40 as ten doublewords of `this + 8*(0x5078+i) & this + 8*(0x505A+i)`.
// The four console byte bases resolve against mVehicleSoaData at module +164560 (attested
// independently by _wT1_01.cpp:876 and _wT2_02.cpp:100, both mounted), each FastBitArray<601>
// being 80 bytes:
//   164560 (+0)   mAliveVehicles                    164800 (+240) mPhysicalVehicles
//   165040 (+480) mPhysicalVehiclesFarFromPlayer    165120 (+560) mPhysicalVehiclesTryingToRecover
// The last two are the pair CLEARED in place at 0x82748F48/0x82748F68. Every access below is by
// name; no console displacement reaches the host.
//
// The SEND label at 0x82749814 is taken whenever GetPhysicalReason() == E_PHYSICALREASON_CRASHED
// (0x827493A4 `lbz r11, 0x39 ; cmplwi 0 ; beq`): a traffic car promoted because the player
// crashed into it gets a ZERO-CONTROL record and never reaches a manoeuvre arm at all.
// -------------------------------------------------------------------------------------------
void TrafficEntityModule::GenerateDriverInputs(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutputBuffer)
{
    CGS_ASSERT_AT(lpOutputBuffer != NULL, "lpOutputBuffer != NULL", CGS_ARTIST_FILE, 15794);

    BrnPhysics::Vehicle::BrnTrafficDriverControls lDriverControls;
    BrnPhysics::Vehicle::VehicleDriverInputInterface* lpDriverInputInterface = lpOutputBuffer->GetVehicleDriverInterface();
    CGS_ASSERT_AT(lpDriverInputInterface != NULL, "lpDriverInputInterface != NULL", CGS_ARTIST_FILE, 15801);

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_Physical;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);

    mVehicleSoaData.mPhysicalVehiclesFarFromPlayer.UnSetAll();
    mVehicleSoaData.mPhysicalVehiclesTryingToRecover.UnSetAll();

    for (lItVehicle = lVehicles_Alive_And_Physical.Begin(); lItVehicle != lVehicles_Alive_And_Physical.End(); ++lItVehicle)
    {
        const u32 luVehicle = lItVehicle.GetIndex();
        if (luVehicle >= KU_MAX_STANDARD_TRAFFIC)
        {
            break;
        }

        if (!TryClearupOffscreenTraffic(lItVehicle))
        {
            Vehicle* lpVehicle = GetStandardVehicle(luVehicle);
            CGS_ASSERT_AT(lpVehicle->IsAlive(), "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 15833);
            CGS_ASSERT_AT(lpVehicle->IsPhysical(), "lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 15834);

            lpVehicle->AddPhysicalTime(mfSimTimeStep);
            lpVehicle->AddManoeuvreTime(mfSimTimeStep);

            TrafficPhysicsInfo* lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
            lpPhysicsInfo->mfTimeNotDriving += mfSimTimeStep;
            UpdateVehicleStuckTimers(lpPhysicsInfo);

            lDriverControls.Clear();
            lDriverControls.miVehicleID = luVehicle;

            bool lbGeneratedControls = true;
            const Vehicle::Manoeuvre leVehicleCurrentManoeuvre = lpVehicle->GetCurrentManoeuvre();

            if (lpPhysicsInfo->mbIsFatallyCrashing || lpVehicle->GetPhysicalReason() == E_PHYSICALREASON_CRASHED)
            {
                DEBUG_ValidateEmDriverControls(lDriverControls, "Should have empty contols because of either fatally crashed or normally crashed.");
                lpOutputBuffer->GetVehicleDriverInterface()->UpdateTrafficDriver(&lDriverControls);
            }
            else
            {
                if (leVehicleCurrentManoeuvre == Vehicle::E_MANOEUVRE_STUCK_REVERSE)
                {
                    UpdateStuckReverseManoeuvre(luVehicle, &lDriverControls);
                    DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateStuckReverseManoeuvre");
                }
                else if (lpVehicle->IsExtremeSwerving())
                {
                    UpdateExtremeSwerving(luVehicle, lpOutputBuffer, &lDriverControls);
                    DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateExtremeSwerving");
                }
                else if (leVehicleCurrentManoeuvre != Vehicle::E_MANOEUVRE_NONE)
                {
                    switch (leVehicleCurrentManoeuvre)
                    {
                    case Vehicle::E_MANOEUVRE_3_POINT_TURN:
                        Update3PointTurnManoeuvre(luVehicle, &lDriverControls);
                        DEBUG_ValidateEmDriverControls(lDriverControls, "Update3PointTurnManoeuvre");
                        break;

                    case Vehicle::E_MANOEUVRE_GIVE_UP:
                        UpdateGiveUpManoeuvre(luVehicle, &lDriverControls);
                        DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateGiveUpManoeuvre");
                        break;

                    case Vehicle::E_MANOEUVRE_EXTREME_SWERVE:
                    case Vehicle::E_MANOEUVRE_STUCK_REVERSE:
                        lbGeneratedControls = false;
                        break;

                    default:
                        CGS_ASSERT_STREAM_AT(false, "Unknown vehicle manoeuvre: " << (s32)leVehicleCurrentManoeuvre, CGS_ARTIST_FILE, 15902);
                        break;
                    }
                }
                else if (lpVehicle->IsSympatheticallyCrashing())
                {
                    UpdateSympatheticCrashing(luVehicle, lpVehicle->GetSympatheticCrashTarget(), lpOutputBuffer, &lDriverControls, mfSimTimeStep);
                    DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateSympatheticCrashing");
                }
                else if (lpVehicle->IsRecoveringFromSlam())
                {
                    UpdateRecoveringFromSlam(luVehicle, &lDriverControls);
                    DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateRecoveringFromSlam");
                }
                else if (lpVehicle->IsNormalPhysical())
                {
                    UpdateNormalPhysical(luVehicle, &lDriverControls);
                    DEBUG_ValidateEmDriverControls(lDriverControls, "UpdateNormalPhysical");
                }
                else if (lpVehicle->IsBeingChecked())
                {
                    CGS_ASSERT_STREAM_AT(false, "Vehicle " << luVehicle << " was checked, which is deprecated", CGS_ARTIST_FILE, 15925);
                }
                else
                {
                    lbGeneratedControls = false;
                }

                // Any of the updates can remove the vehicle.
                if (lpVehicle->IsAlive())
                {
                    if (leVehicleCurrentManoeuvre != Vehicle::E_MANOEUVRE_STUCK_REVERSE
                        && (lpPhysicsInfo->mfStuckTimeFront > KF_VEHICLE_MIN_STUCK_TIME || lpPhysicsInfo->mfStuckTimeBack > KF_VEHICLE_MIN_STUCK_TIME))
                    {
                        lDriverControls.mfGas   = 0.0f;
                        lDriverControls.mfBrake = 0.0f;
                        lbGeneratedControls     = true;
                        DEBUG_ValidateEmDriverControls(lDriverControls, "Override because the vehicle is stuck.");
                    }

                    if (lbGeneratedControls)
                    {
                        if (mbPlayingShowtimeMode && mbAllowDivergentBehaviour)
                        {
                            lDriverControls.mfGas   = rw::math::fpu::Min<float>(lDriverControls.mfGas + 0.3f, 1.0f);   // 0x820BA8BC
                            lDriverControls.mfBrake = 0.0f;
                            DEBUG_ValidateEmDriverControls(lDriverControls, "Override because of Showtime MANIA");
                        }

                        lpOutputBuffer->GetVehicleDriverInterface()->UpdateTrafficDriver(&lDriverControls);

                        if (lDriverControls.mfGas > 0.0f || lDriverControls.mfBrake > 0.0f)
                        {
                            lpPhysicsInfo->mfTimeNotDriving = 0.0f;
                        }
                    }

                    if (lpVehicle->GetCurrentManoeuvre() != Vehicle::E_MANOEUVRE_GIVE_UP
                        && lpPhysicsInfo->mfTimeNotDriving >= KF_VEHICLE_NOT_DRIVING_SO_SHOULD_GET_CLEARED_TIME)
                    {
                        lpVehicle->SetCurrentManoeuvre(Vehicle::E_MANOEUVRE_GIVE_UP);
                        lpVehicle->SetCurrentManoeuvrePhase(1);
                        lpPhysicsInfo->mfTimeNotDriving = 0.0f;
                    }
                }
            }
        }
    }

    // The trailers: the vehicle the loop stopped at may have gone with its cab.
    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);
    if (lItVehicle != lVehicles_Alive_And_Physical.End() && !lVehicles_Alive_And_Physical.IsBitSet(lItVehicle))
    {
        ++lItVehicle;
    }
    for (; lItVehicle != lVehicles_Alive_And_Physical.End(); ++lItVehicle)
    {
        TryClearupOffscreenTraffic(lItVehicle);
    }
}

// -------------------------------------------------------------------------------------------
// TrafficEntityModule::TryClearupOffscreenTraffic  @0x8273C4C8  (452 insns)
//   DWARF BrnTrafficUnity.cpp:14258 -- and its local names are transcribed verbatim below
//   (lVehiclePos / lDiff / lfDiffSq / lbKillVehicle / lbFarFromPlayer, and the inner scope's
//   lpVehicleType / lTypeID / lbBus).
//
// ⭐⭐⭐ THE MISSING DEMOTION VALVE. GenerateDriverInputs @0x82749234 calls this for EVERY
// alive physical traffic vehicle, every frame, BEFORE the manoeuvre dispatch, and `continue`s
// when it returns true (0x82749238 `clrlwi r11,r3,24` + `bne loc_82749838`). It was the one
// unbodied leg on that path, and with it gated the module's 25-slot maTrafficPhysicsInfoList
// only ever filled: physSlots across a whole Showtime run measured strictly monotonic
// (0, 0, 4, 6, 6, 7, 8, 10, 16), and the 26th promotion made
// RecordTrafficVehicleIsPhysical's GetFirstZeroBit return -1 and SetBit(-1) fault. The
// console has THREE routes into StopVehicleBeingPhysical -- this one (via RemoveVehicle ->
// the param sweep -> KillDyingVehicleEntity), HandleRecycledTraffic (below), and
// ReturnPhysicalVehicleToTraffic -- and only the third was reachable here. The third is also
// the one a crashed car can never take: GenerateDriverInputs sends a car whose reason is
// E_PHYSICALREASON_CRASHED straight to its early-SEND label, so it never reaches a manoeuvre
// arm at all.
//
// THE DECISION, register for register (0x8273C860..0x8273C9B4):
//   * lfDiffSq is measured from mCameraLastFrame's POSITION lane (+0x728C0), not the player's
//     car; lbFarFromPlayer is the console's own name for `lfDiffSq > 150 m` and it is computed
//     BEFORE the rendered test because the tail uses it whether or not the car is killed.
//   * A car the RENDER pass touched last frame is never cleared up. That predicate reads
//     mVehicleSoaData.mVehiclesRenderedLastFrame, whose only writer is PreDispatchUpdate
//     @0x8274D900 (an export hole; see BrnTrafficEntityModule_Render.cpp).
//   * The extra showtime band is gated on mbPlayingShowtimeMode (+0x717DD): a car BEHIND the
//     camera and more than 15 m away goes, unless it is between 15 m and 40 m AND is one of
//     the two buses. Showtime wants big things to stay hittable and everything else recycled.
// The console reads the bit with the ITERATOR'S CACHED MASK (`ld r10, 8(r29)` + `and`) rather
// than recomputing 1 << (index & 63); the value is identical, so this reads by name.
// -------------------------------------------------------------------------------------------
bool TrafficEntityModule::TryClearupOffscreenTraffic(
        const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lItVehicle)
{
    u32 luVehicle = lItVehicle.GetIndex();
    Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();
    Vector3 lDiff = lVehiclePos - mCameraLastFrame.GetTransform().Pos();
    f32 lfDiffSq = rw::math::vpu::MagnitudeSquared(lDiff);

    bool lbKillVehicle = false;
    bool lbFarFromPlayer = lfDiffSq > KF_VEHICLE_MIN_DIST_FOR_CLEANUP_SQ;

    // A car the render pass drew last frame is never cleared up.
    if (!mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(lItVehicle))
    {
        lbKillVehicle = lbFarFromPlayer;

        // In Showtime everything behind the camera goes sooner, the two buses last.
        if (mbPlayingShowtimeMode &&
            rw::math::vpu::Dot(mCameraLastFrame.GetTransform().At(), lDiff) < 0.0f &&
            lfDiffSq > KF_VEHICLE_MIN_DIST_FOR_SHOWTIME_CLEANUP_SQ)
        {
            if (lfDiffSq > KF_BUS_MIN_DIST_FOR_SHOWTIME_CLEANUP_SQ)
            {
                lbKillVehicle = true;
            }
            else
            {
                const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[GetVehicle(luVehicle)->GetVehicleType()];
                CgsID lTypeID = mpData->mpaVehicleAssets[lpVehicleType->muAssetId].GetVehicleId();
                bool lbBus = (lTypeID == KX_VEHICLE_ID_BUS_01) || (lTypeID == KX_VEHICLE_ID_BUS_02);
                lbKillVehicle = !lbBus;
            }
        }
    }

    if (lbKillVehicle)
    {
        CGS_ASSERT_AT(!mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(luVehicle),
                      "!mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet( luVehicle )", CGS_ARTIST_FILE, 16050);
        RemoveVehicle(luVehicle);
        return true;
    }

    if (lbFarFromPlayer)
    {
        mVehicleSoaData.mPhysicalVehiclesFarFromPlayer.SetBit(luVehicle);
    }

    return false;
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::ClearupCrashedTraffic  @0x8273CBE0
//   DWARF BrnTrafficEntityModule.h:1860 -- `void ClearupCrashedTraffic()`
//
// Sole caller: HandleExternalRequests' drive-thru arm (actions 97..100, offline). Removes every
// alive PHYSICAL car that is fatally crashing or has given up, so a drive-thru does not leave
// wrecks and stranded cars around the shop.
//
//   0x8273CBF8..0x8273CC2C  a STACK snapshot, ten 64-bit words: this+8*(0x5078+i)
//                           (mPhysicalVehicles, soa+240) AND this+8*(0x505A+i) (mAliveVehicles,
//                           soa+0). The walk runs over the copy, so a RemoveVehicle mid-walk
//                           never hides the next car.
//   0x8273CE44..0x8273CE70  the inlined GetVehicle (.h 2459 bound) + assert "lpVehicle"
//                           (.cpp 0x3ED8 == 16088)
//   0x8273CE7C              GetTrafficPhysicsInfoForVehicl + assert "lpPhysInfo" (.cpp 16092)
//   0x8273CEA4              `lbz 0xFE6(info)` == mbIsFatallyCrashing -> remove
//   0x8273CEB4              else GetCurrentManoeuvre() == 3 (E_MANOEUVRE_GIVE_UP) -> remove
//   0x8273CEC8              RemoveVehicle(luVehicle)
// The two asserts do not gate: the console has no null early-out.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::ClearupCrashedTraffic()
{
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_Physical;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;

    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);
    for (lItVehicle = lVehicles_Alive_And_Physical.Begin();
         lItVehicle != lVehicles_Alive_And_Physical.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        Vehicle* lpVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", CGS_ARTIST_FILE, 16088);

        TrafficPhysicsInfo* lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
        CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE, 16092);

        if (lpPhysInfo->mbIsFatallyCrashing || lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_GIVE_UP)
        {
            RemoveVehicle(luVehicle);
        }
    }
}

// ============================================================================================
// The normal-physical driving leg. UpdateNormalPhysical is the manoeuvre arm GenerateDriverInputs
// dispatches to for a car promoted with E_PHYSICALREASON_NORMAL; everything below it is the
// shared "drive at Vehicle::GetTargetPos" machinery.
// ============================================================================================

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::CalculateDriverGasBrake  @0x82718CD8  (.cpp 16109..16130)
//
// One signed pedal value in [-1, 1]: positive is gas, negative is brake. It is a time-to-target
// controller -- (distance / closing speed - the optimal 1.5 s) * 0.5, clamped -- so a car that
// would arrive too soon lifts off and a car that is falling behind accelerates.
// --------------------------------------------------------------------------------------------
VecFloat TrafficEntityModule::CalculateDriverGasBrake(u32 luVehicle, VecFloat lfDistAhead,
                                                      Vector3 lfTargetLinearVel) const
{
    const Vehicle* lpVehicle = GetVehicle(luVehicle);

    VecFloat KF_VEHICLE_TIME_TO_TARGET_THRESH = 1.5f;     // 0x820BA5DC
    VecFloat KF_VEHICLE_GASBRAKE_FACTOR       = 0.5f;     // 0x820BA62C
    VecFloat KF_VEHICLE_MIN_CLOSING_SPEED     = 0.1f;     // 0x82004014
    VecFloat KF_VEHICLE_BIG_TIME              = 100.0f;   // 0x820BA5C8
    // DWARF .cpp 15908 also names KF_VEHICLE_CONTROL_CUTOFF. Nothing here reads it and no build gives its value.

    Vector3  lClosingVelocity = lfTargetLinearVel - lpVehicle->GetLinearVelocity();
    VecFloat lfClosingSpeed   = rw::math::vpu::Magnitude(lClosingVelocity);

    VecFloat lfTimeToTarget0 = lfDistAhead * rw::math::vpu::ReciprocalFast(lfClosingSpeed);
    VecFloat lfTimeToTarget  = rw::math::vpu::Select(
        rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lfClosingSpeed), KF_VEHICLE_MIN_CLOSING_SPEED),
        lfTimeToTarget0, KF_VEHICLE_BIG_TIME);

    VecFloat lfGasBrake = rw::math::vpu::Clamp(
        (lfTimeToTarget - KF_VEHICLE_TIME_TO_TARGET_THRESH) * KF_VEHICLE_GASBRAKE_FACTOR,
        rw::math::vpu::GetVecFloat_NegativeOne(), rw::math::vpu::GetVecFloat_One());
    return lfGasBrake;
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::DriveTowardsTarget  @0x8273DFC0  (.cpp 16594..16700)
//
// The shared driving body: give up if a slammed car is still moving, hand the car back to the
// param sim once it is on top of its target and pointing the right way, then steer (through the
// avoidance, FX-TRAFFIC4 item 3), pedal, (when reversing) flip the steering sign and pull the
// avoidance handbrake. Only the debug-only DEBUG_ValidateEmDriverControls call stays gated.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::DriveTowardsTarget(u32 luVehicle, bool lbAllowRecovery,
                                             BrnPhysics::Vehicle::BrnTrafficDriverControls* lpOutControls)
{
    CgsDev::PerfMonCpu::StartMonitor(miPerfMon_Driving);            // this+0x72A00

    CGS_ASSERT_AT(lpOutControls != 0, "lpOutControls", CGS_ARTIST_FILE, 16594);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle->IsPhysical(), "lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 16597);
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(), "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16598);

    if (lpVehicle->IsRecoveringFromSlam() && lpVehicle->IsOfStandardSpecies() &&
        lpVehicle->GetRandomVal() < KF_D2T_GIVE_UP_ON_SLAM_PROB &&
        lpVehicle->GetSpeed() > KF_D2T_GIVE_UP_MIN_SPEED)
    {
        lpVehicle->StartGiveUpManoeuvre();
        CgsDev::PerfMonCpu::StopMonitor(miPerfMon_Driving);
        return;
    }

    if (CheckIfPhysicalVehicleIsStuck(luVehicle))
    {
        CgsDev::PerfMonCpu::StopMonitor(miPerfMon_Driving);
        return;
    }

    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpVehicle->GetTargetPos()), "IsValid( lpVehicle->GetTargetPos() )", CGS_ARTIST_FILE, 16618);

    Vector3 lTargetPos = lpVehicle->GetTargetPos();
    Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();
    Vector3 lMoveVector = lTargetPos - lVehiclePos;
    Vector3 lMoveDir;
    VecFloat lfDistFromTarget = rw::math::vpu::NormalizeReturnMagnitude(lMoveVector, lMoveDir);

    ParamTransform* lpParamTransform = GetParamTransform(luVehicle);

    const f32 KF_VEHICLE_FLAG_AS_FAR_AWAY_DISTANCE = 20.0f;   // 0x820BA7E4
    if (lfDistFromTarget >= KF_VEHICLE_FLAG_AS_FAR_AWAY_DISTANCE)
    {
        mVehicleSoaData.mPhysicalVehiclesTryingToRecover.SetBit(luVehicle);
    }

    // Close enough to the lane, and pointing along it: hand the car back to the param simulation.
    if (lbAllowRecovery && lpVehicle->GetPhysicalTime() > KF_VEHICLE_MIN_TIME_FOR_RECOVERY &&
        lfDistFromTarget < KF_VEHICLE_MIN_DIST_FOR_SLAM_RECOVERY)
    {
        Vector3 lTargetDir = lpParamTransform->GetDirection();
        if (rw::math::vpu::Dot(lMoveDir, lTargetDir) > KF_VEHICLE_MIN_COS_ANGLE_FOR_SLAM_RECOVERY)
        {
            CGS_ASSERT_AT(!lpVehicle->IsOfTrailerSpecies(), "!lpVehicle->IsOfTrailerSpecies()", CGS_ARTIST_FILE, 16648);
            ReturnPhysicalVehicleToTraffic(luVehicle);
            CgsDev::PerfMonCpu::StopMonitor(miPerfMon_Driving);
            return;
        }
    }

    Vector3 lVehicleDir = GetVehicleTransform(luVehicle).At();
    VecFloat lfDistAhead = rw::math::vpu::Dot(lMoveVector, lVehicleDir);
    Vector3 lNewDirection = rw::math::vpu::Normalize(lMoveVector);
    VecFloat lfAvoidOverallRisk;

    if (lpVehicle->IsExtremeSwerving() && lpVehicle->GetPhysicalTime() < KF_EXTREME_SWERVE_DONT_USE_AVOIDANCE_TIME)
    {
        CalculateAndSetSteering(luVehicle, lNewDirection, lpOutControls, rw::math::vpu::GetVecFloat_Zero());
    }
    else
    {
        CalculateAndSetSteeringUsingAvoidance(luVehicle, lNewDirection, lfDistFromTarget, lpOutControls, lfAvoidOverallRisk);
    }

    VecFloat lfGasBrake = CalculateDriverGasBrake(luVehicle, lfDistAhead,
                                                  lpParamTransform->GetDirection() * lpParamTransform->GetSpeed());
    lpOutControls->mfGas = rw::math::vpu::Min(rw::math::vpu::Max(lfGasBrake, rw::math::vpu::GetVecFloat_Zero()), rw::math::vpu::GetVecFloat_One());
    lpOutControls->mfBrake = rw::math::vpu::Min(rw::math::vpu::Max(-lfGasBrake, rw::math::vpu::GetVecFloat_Zero()), rw::math::vpu::GetVecFloat_One());

    if (lfDistAhead < -KF_D2T_DIST_BEHIND_TO_INITIATE_TURN)
    {
        Vector3 lTargetDir = GetParamTransform(luVehicle)->GetDirection();
        if (lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_NONE &&
            rw::math::vpu::Dot(lTargetDir, lVehicleDir) < 0.0f)
        {
            Vehicle::Manoeuvre leTurn = Vehicle::E_MANOEUVRE_3_POINT_TURN;
            lpVehicle->SetCurrentManoeuvre(leTurn);
        }
    }

    // The steering reverses with the car (0x8273E6B4..0x8273E700).
    lpOutControls->mfSteering = rw::math::fpu::Sgn(lpVehicle->GetSpeed()) * lpOutControls->mfSteering;

    if (!lpVehicle->IsExtremeSwerving() && lfAvoidOverallRisk >= KF_AVOIDANCE_OVERALLRISK_BRAKE)
    {
        lpOutControls->mfHandBrake = 0.5f;   // 0x820BA62C
    }

    DEBUG_ValidateEmDriverControls(*lpOutControls, "DriveTowardsTarget");

    CgsDev::PerfMonCpu::StopMonitor(miPerfMon_Driving);
}

// =================================================================================================
// UpdateSympatheticCrashing @0x8273D378 (DWARF BrnTrafficEntityModule.cpp:16069). The chain crash: a traffic
// car that sees a wreck inside its cone aims at it and then crashes itself.
// =================================================================================================
void TrafficEntityModule::UpdateSympatheticCrashing(
        u32 luVehicle,
        CgsSceneManager::EntityId lTarget,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutputBuffer,
        BrnPhysics::Vehicle::BrnTrafficDriverControls* lpOutControls,
        f32 lfSimTimeStep)
{
    CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_FILE, 16288);
    CGS_ASSERT_AT(lpOutControls != 0, "lpOutControls", CGS_ARTIST_FILE, 16289);
    CGS_ASSERT_AT(lTarget.IsValid(), "lTarget.IsValid()", CGS_ARTIST_FILE, 16290);

    Vehicle* lpVehicle = GetVehicle(luVehicle);

    // A target that has been recycled leaves the car driving at the position it already had.
    Vector3 lTargetPos = lpVehicle->GetTargetPos();
    GetSympCrashingTargetPos(lTarget, &lTargetPos);
    lpVehicle->SetTargetPos(lTargetPos);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpVehicle->GetTargetPos()),
                  "RwMath::IsValid( lpVehicle->GetTargetPos() )", CGS_ARTIST_FILE, 16298);

    Vector3  lVehiclePos = GetVehicleTransform(luVehicle).Pos();
    Vector3  lVehicleDir = GetVehicleTransform(luVehicle).At();
    Vector3  lMoveVector = lpVehicle->GetTargetPos() - lVehiclePos;
    VecFloat lfDistAhead = rw::math::vpu::Dot(lMoveVector, lVehicleDir);
    VecFloat lfGasBrake;

    lpVehicle->AddSympatheticTime(lfSimTimeStep);

    TrafficPhysicsInfo* lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
    CGS_ASSERT_AT(lpPhysicsInfo != 0, "lpPhysicsInfo", CGS_ARTIST_FILE, 16310);

    // The give-up arm: below 2 mph (0x8300CB90) the car goes back to normal driving.
    if (lpVehicle->GetSpeed() < KF_MIN_SPEED_TO_RECOVER && !lpPhysicsInfo->mbIsFatallyCrashing)
    {
        lpVehicle->SetPhysicalReason(E_PHYSICALREASON_NORMAL);
        lpVehicle->SetCrashTrafficType(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
        lpOutputBuffer->GetVehicleInputInterface()->SetTrafficNotCrashing(MakeTrafficEntityId(luVehicle));
        return;
    }

    Param* lpParam = GetParam(luVehicle);
    CGS_ASSERT_AT(lpParam != 0, "lpParam", CGS_ARTIST_FILE, 16324);

    // Bit 0 of the param's extra behaviour flags (lbz +0x6C, 0x8273D68C) turns an accelerating car into a head-on one.
    if ((lpParam->muExtraBehaviourFlags & 1) != 0
        && lpVehicle->GetSympatheticCrashState() == Vehicle::E_SYMPATHETIC_ACCELERATE)
    {
        lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_HEADON);
    }

    switch (lpVehicle->GetSympatheticCrashState())
    {
    case Vehicle::E_SYMPATHETIC_ACCELERATE:
        {
            Vector3 lNewDirection = rw::math::vpu::Normalize(lMoveVector);
            CalculateAndSetSteering(luVehicle, lNewDirection, lpOutControls, rw::math::vpu::GetVecFloat_Zero());

            Vector3 lCameraToVehicle = lVehiclePos - mCameraLastFrame.GetTransform().Pos();
            if (mbPlayingShowtimeMode
                || rw::math::vpu::Dot(mCameraLastFrame.GetTransform().At(), lCameraToVehicle) < 0.0f)
            {
                lfGasBrake = CalculateDriverGasBrake(luVehicle, lfDistAhead, rw::math::vpu::GetVector3_Zero());
            }
            else
            {
                ParamTransform* lpParamTransform = GetParamTransform(luVehicle);
                lfGasBrake = CalculateDriverGasBrake(luVehicle, lfDistAhead,
                                                     lpParamTransform->GetDirection() * lpParamTransform->GetSpeed());
            }
            lpOutControls->mfGas   = rw::math::vpu::Clamp(lfGasBrake, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
            lpOutControls->mfBrake = rw::math::vpu::Clamp(-lfGasBrake, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());

            // Close enough, or out of patience: pick the way this car is going to lose it.
            bool lbDistanceForFlipOut;
            if (mbPlayingShowtimeMode)
            {
                lbDistanceForFlipOut = lfDistAhead <= KF_VEHICLE_SYMP_MIN_DIST_FOR_FLIPOUT_SHOWTIME;   // 0x820BA590
            }
            else
            {
                lbDistanceForFlipOut = lfDistAhead <= KF_VEHICLE_SYMP_MIN_DIST_FOR_FLIPOUT;   // 0x820BA2A8
            }

            if (lbDistanceForFlipOut || lpVehicle->GetSympatheticTime() >= KF_SYMPATHETIC_TIMEOUT)
            {
                if (mEffectRand.RandomInt(0, 100) < 50)
                {
                    lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_HANDBRAKE);
                }
                else
                {
                    lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_LOCKUP);
                }
            }
        }
        break;

    case Vehicle::E_SYMPATHETIC_HANDBRAKE:
        {
            // Full lock against whichever way the car is already steering: the spin.
            f32 lfSteering = lpVehicle->GetSteering() > 0.0f ? -1.0f : 1.0f;

            lpOutControls->mfSteering  = lfSteering;
            lpOutControls->mfGas       = 1.0f;
            lpOutControls->mfBrake     = 0.0f;
            lpOutControls->mfHandBrake = 1.0f;

            if (lpVehicle->GetSympatheticTime() >= KF_VEHICLE_HANDBRAKE_TILL_CRASH_TIME)
            {
                if (lpVehicle->GetPhysicalReason() != E_PHYSICALREASON_CRASHED)
                {
                    CrashVehicleForSympatheticCrashState(luVehicle, lpOutputBuffer);
                }
            }
        }
        break;

    case Vehicle::E_SYMPATHETIC_HEADON:
        {
            Vector3 lNewDirection = rw::math::vpu::Normalize(lMoveVector);
            CalculateAndSetSteering(luVehicle, lNewDirection, lpOutControls, rw::math::vpu::GetVecFloat_Zero());

            // Nose first into something for long enough: the crash has happened.
            if (lpPhysicsInfo->mfStuckTimeFront >= KF_VEHICLE_STUCK_TIME_MIN)
            {
                lpOutControls->mfGas   = 0.0f;
                lpOutControls->mfBrake = 0.0f;

                if (lpVehicle->GetPhysicalReason() != E_PHYSICALREASON_CRASHED)
                {
                    CrashVehicleForSympatheticCrashState(luVehicle, lpOutputBuffer);
                }
            }
            else
            {
                Vector3 lCameraToVehicle = lVehiclePos - mCameraLastFrame.GetTransform().Pos();
                if (mbPlayingShowtimeMode
                    || rw::math::vpu::Dot(mCameraLastFrame.GetTransform().At(), lCameraToVehicle) < 0.0f)
                {
                    lfGasBrake = CalculateDriverGasBrake(luVehicle, lfDistAhead, rw::math::vpu::GetVector3_Zero());
                }
                else
                {
                    ParamTransform* lpParamTransform = GetParamTransform(luVehicle);
                    lfGasBrake = CalculateDriverGasBrake(luVehicle, lfDistAhead,
                                                         lpParamTransform->GetDirection() * lpParamTransform->GetSpeed());
                }
                lpOutControls->mfGas   = rw::math::vpu::Clamp(lfGasBrake, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
                lpOutControls->mfBrake = rw::math::vpu::Clamp(-lfGasBrake, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
            }
        }
        break;

    case Vehicle::E_SYMPATHETIC_LOCKUP:
        lpOutControls->mfGas       = 1.0f;
        lpOutControls->mfBrake     = 0.0f;
        lpOutControls->mfHandBrake = 1.0f;

        if (lpVehicle->GetSympatheticTime() >= KF_VEHICLE_HANDBRAKE_TILL_CRASH_TIME_LOCKUP)
        {
            if (lpVehicle->GetPhysicalReason() != E_PHYSICALREASON_CRASHED)
            {
                CrashVehicleForSympatheticCrashState(luVehicle, lpOutputBuffer);
            }
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Invalid sympathetic crashing state.", CGS_ARTIST_FILE, 16475);
        break;
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::CalculateAndSetSteering  @0x82718E48  (.cpp 16189..16220)
//
// Steer onto lNewDirection. The turn magnitude is |cross(target, forward)| -- the sine of the
// angle between them -- signed by the cross product's Y lane, rate-limited by
// KF_VEHICLE_MAX_STEERING_DELTA and clamped to KF_VEHICLE_SIN_MAX_STEERING_ANGLE. The car keeps
// the clamped ABSOLUTE steer; the driver record gets the raw DELTA, scaled by 1.3 when the
// caller's lfOverallRisk reaches 0.6 (unk_8300CBE0 lane 3, recovered from its dyn-init thunk at
// 0x82C66E50: {0.2, 1.0, 0.94, 0.6}).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::CalculateAndSetSteering(u32 luVehicle, Vector3 lNewDirection,
                                                  BrnPhysics::Vehicle::BrnTrafficDriverControls* lpOutControls,
                                                  VecFloat lfOverallRisk)
{
    CGS_ASSERT_AT(lpOutControls != 0, "lpOutControls", CGS_ARTIST_FILE, 16189);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", CGS_ARTIST_FILE, 16192);

    Vector3  lVehicleDir        = GetVehicleTransform(luVehicle).At();
    Vector3  lCrossProduct      = rw::math::vpu::Cross(lNewDirection, lVehicleDir);
    VecFloat lfSinTheta         = rw::math::vpu::Magnitude(lCrossProduct) * rw::math::vpu::Sgn(lCrossProduct.Y());
    VecFloat lfOldSteering      = lpVehicle->GetSteering();
    VecFloat lfSinSteeringDelta = lfSinTheta - lfOldSteering;
    lfSinTheta = rw::math::vpu::Clamp(
        lfOldSteering + rw::math::vpu::Clamp(lfSinSteeringDelta, -KF_VEHICLE_MAX_STEERING_DELTA, KF_VEHICLE_MAX_STEERING_DELTA),
        -KF_VEHICLE_SIN_MAX_STEERING_ANGLE, KF_VEHICLE_SIN_MAX_STEERING_ANGLE);

    // Lane 3 of 0x8300CBE0 (0.6) against the overall risk: 0x82718FE8.
    f32 lfPhysicalSteeringScale =
        (lfOverallRisk >= kfAvoidanceCalcSteering_MinOverall_MinDist_LerpDirDot_OverallBiggerSteering.W())
            ? KF_VEHICLE_PHYSICAL_STEERING_IF_RISK : KF_VEHICLE_PHYSICAL_STEERING_SCALE;

    lpVehicle->SetSteering(lfSinTheta);

    lpOutControls->mfSteering = lfSinSteeringDelta * lfPhysicalSteeringScale;

    DEBUG_ValidateEmDriverControls(*lpOutControls, "CalculateAndSetSteering");
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::CalculateAndSetSteeringUsingAvoidance  @0x8273D258  (DWARF h:1368, locals
// lAvoidDirection / lfAvoidDotTargetDir at .cpp 16022..16023)
//
//   0x8273D288..0x8273D298  lAvoidDirection = lNewDirection (var_50) ;
//                           Avoidance_GetBestVehicleDirection(luVehicle, lAvoidDirection,
//                           lfOverallRisk)
//   0x8273D2B8              lfOverallRisk >= 0.2   (unk_8300CBE0 lane 0, vcmpgefp.)    else steer
//   0x8273D2D4              lfDistFromTarget >= 1.0 (lane 1, vcmpgefp128.)             on the
//   0x8273D2F0              mbDEBUGEnableAvoidance (lbzx +0x72869; Construct stores    target
//                           li r27,1 @0x82740988 at 0x82740C58, so ON)
//   0x8273D310..0x8273D344  lfAvoidDotTargetDir = Dot(lAvoidDirection, lNewDirection) --
//                           `vmsum3fp128 v11, v12, v0`, ONE rounding of the exact sum ;
//                           0.94 > it (lane 2, vcmpgtfp.) -> lNewDirection += (lAvoidDirection -
//                           lNewDirection) * mfSimTimeStep (+0x713FC, lvlx / vspltw ; `vmaddfp v0,
//                           v12, v0, v13` == v12 * v13 + v0, ONE rounding: std::fma lane by lane,
//                           crash parity FX-NETCRASH, REVIEW_G item 4),
//                           else lNewDirection = lAvoidDirection (0x8273D348)
//   0x8273D34C..0x8273D360  CalculateAndSetSteering(luVehicle, lNewDirection, lpOutControls,
//                           lfOverallRisk) -- the risk is its lvfScale
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::CalculateAndSetSteeringUsingAvoidance(
        u32 luVehicle, Vector3& lNewDirection, VecFloat lfDistFromTarget,
        BrnPhysics::Vehicle::BrnTrafficDriverControls* lpOutControls, VecFloat& lfOverallRisk)
{
    Vector3 lAvoidDirection = lNewDirection;
    Avoidance_GetBestVehicleDirection(luVehicle, lAvoidDirection, lfOverallRisk);

    if (lfOverallRisk >= kfAvoidanceCalcSteering_MinOverall_MinDist_LerpDirDot_OverallBiggerSteering.X() &&
        lfDistFromTarget >= kfAvoidanceCalcSteering_MinOverall_MinDist_LerpDirDot_OverallBiggerSteering.Y() &&
        mbDEBUGEnableAvoidance)
    {
        VecFloat lfAvoidDotTargetDir = rw::math::vpu::Dot(lAvoidDirection, lNewDirection);
        if (lfAvoidDotTargetDir < kfAvoidanceCalcSteering_MinOverall_MinDist_LerpDirDot_OverallBiggerSteering.Z())
        {
            lNewDirection = rw::math::vpu::Lerp(lNewDirection, lAvoidDirection, VecFloat(mfSimTimeStep));
        }
        else
        {
            lNewDirection = lAvoidDirection;
        }
    }

    CalculateAndSetSteering(luVehicle, lNewDirection, lpOutControls, lfOverallRisk);
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GetSympCrashingTargetPos  @0x82708C10  (.cpp 16518)
//
// Resolves the id TryStartSympatheticCrashing latched in Param::mSympCrashTarget back to a
// world position -- the step that turns "I decided to chain off that crash" into somewhere to
// aim. Two owners only, split off the id's high byte:
//   owner 2 (traffic, MakeTrafficEntityId's byte): the target's own vehicle transform, but only
//           while that vehicle is still alive;
//   owner 1 (race car): the per-frame cache CacheRaceCarState fills -- mabRaceCarActive gates
//           maActiveRaceCarPositions, both indexed by EActiveRaceCarIndex.
// Anything else is the console's streamed assert and a zeroed out-slot.
//
// PARKED AS AN "ARTIST EXPORT HOLE WITH NO BODY" in _wT2_03.cpp's sympathetic arm. That was
// STALE: 0x82708C10 has a per-function export, 77 asm lines, and every member it reads was
// already homed. The header's `void f(u32, void*)` declaration was wrong too -- see there.
// ----------------------------------------------------------------------------
bool TrafficEntityModule::GetSympCrashingTargetPos(CgsSceneManager::EntityId lTargetId,
                                                   Vector3* lOutTargetPos) const
{
    if (lTargetId.GetOwner() == KU_ENTITY_OWNER_TRAFFIC)
    {
        const Vehicle* lpTargetVehicle = GetVehicle(lTargetId.GetEntityIndex());
        if (!lpTargetVehicle->IsAlive())
        {
            return false;
        }
        *lOutTargetPos = GetVehicleTransform(lTargetId.GetEntityIndex()).Pos();
        return true;
    }

    if (lTargetId.GetOwner() == KU_ENTITY_OWNER_RACE_CAR)
    {
        const EActiveRaceCarIndex leActiveRaceCarIndex =
            static_cast<EActiveRaceCarIndex>(lTargetId.GetEntityIndex());
        if (!mRaceCarState.mabRaceCarActive[leActiveRaceCarIndex])
        {
            return false;
        }
        *lOutTargetPos = mRaceCarState.maActiveRaceCarPositions[leActiveRaceCarIndex];
        return true;
    }

    CGS_FAIL_STREAM_AT("Unknown type of symp. crash target. Entity id=" << CgsDev::E_PRINTMODE_HEXONCE
                       << static_cast<u32>(lTargetId), CGS_ARTIST_FILE, 16518);
    lOutTargetPos->SetZero();
    return false;
}

    // (GetVehicle(u32 luIndex) const is header-inline: BrnTrafficEntityModule.h.)



// --------------------------------------------------------------------------------------------
// TrafficEntityModule::ReturnPhysicalVehicleToTraffic  @0x8273DCD0  (188 insns)
//
// Re-seat the car's axles on the transform physics left it at, stop it being physical, and put
// its param back on a normal behaviour. Recurses once into the articulated other half.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::ReturnPhysicalVehicleToTraffic(u32 luVehicle)
{
    Vehicle* lpVehicle = GetVehicle(luVehicle);

    // The axles are re-derived from where physics left the car (0x8273DDE4..0x8273DE00).
    const VehicleTypeUpdateData* lpVehicleTypeUpdate = &mpData->mpaVehicleTypesUpdate[lpVehicle->GetVehicleType()];
    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
    VehicleAxles* lpAxles = GetVehicleAxles(luVehicle);
    lpAxles->SetFromVehicleTransform(GetVehicleTransform(luVehicle), lpVehicleTypeRuntime, lpVehicleTypeUpdate);

    StopVehicleBeingPhysical(luVehicle, false);

    Param* lpParam = GetParam(luVehicle);
    CGS_ASSERT_STREAM_AT(lpParam != 0, "Failed to GetParam for vehicle: " << luVehicle, CGS_ARTIST_FILE, 16553);
    if (lpParam->miBehaviour == Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION)
    {
        CGS_ASSERT_AT(mbAllowDivergentBehaviour, "AllowDivergentBehaviour()", CGS_ARTIST_FILE, 16556);
        lpParam->miBehaviour = Param::KI_BEHAVIOUR_NORMAL;
    }

    if (lpVehicle->IsCab())
    {
        ReturnPhysicalVehicleToTraffic(lpVehicle->GetTrailerIndex());
    }

    // A car whose param died while it was physical is deleted, not handed back.
    if (!lpVehicle->IsOfTrailerSpecies())
    {
        if (!GetParam(luVehicle)->IsAlive())
        {
            RemoveVehicle(luVehicle);
        }
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateRecoveringFromSlam  @0x8273E778  (85 insns)
//   DWARF BrnTrafficEntityModule.h -- void UpdateRecoveringFromSlam(uint32_t,
//   BrnTrafficDriverControls*); the header already carried the declaration.
//
// THE ARM A TRAFFIC CAR TAKES AFTER THE PLAYER HAS SHOVED IT. For the first 2.5 s of physical
// life it drives itself along the direction the slam recorded; after that it falls through to
// the ordinary DriveTowardsTarget, which is also the only path that hands it back to the param
// sim (ReturnPhysicalVehicleToTraffic).
//
// WHY IT MATTERS (issue #14, measured on run tvan_r5 with this arm still gated): the arm writes
// the ONLY non-zero pedals a slammed car ever gets. Without them GenerateDriverInputs sends a
// zero-control record, its `mfGas > 0 || mfBrake > 0` reset never fires, and mfTimeNotDriving
// runs monotonically from the shove -- 9 cars in one 260 s run reached the 6 s
// KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME and were deleted by JunctionFUP_TryClearupNonMoving-
// Physical @0x8273F2E8, five of them within 12-50 m of the player.
//
// Body, instruction for instruction (0x8273E778..0x8273E8C8):
//   r3 this, r4 luVehicle, r5 lpDriverControls; three asserts, then
//   0x8273E850  bl IsRecoveringFromSlam            -- re-called, not cached
//   0x8273E864  lfs f13, 0x44(vehicle)             == Vehicle::GetPhysicalTime()
//   0x8273E868  lfs f0,  flt_82005548              == 2.5f (x360rd: 82005548 -> 40200000)
//   0x8273E870  bge -> DriveTowardsTarget(luVehicle, true, lpControls)
//   0x8273E884  lfs f0, 0xFE0(info)                == TrafficPhysicsInfo::mfDrivingDirection
//   0x8273E88C  fsel                               -- raw word FC00682E decodes
//               (op 63, xo 23, frD f0, frA f0, frB f13, frC f0) => gas   = (drv >= 0) ? drv : 0
//   0x8273E898  fsel                               -- raw word FC00036E
//               (frD f0, frA f0, frB f0, frC f13)  => brake = (drv >= 0) ? 0 : drv
//   0x8273E8A0  lfs f0, 0xFDC(info)                == mfSteeringDirection -> mfSteering (+0x10)
// The two fsel operands were decoded from the raw instruction words rather than from IDA's
// printed order (AGENTS.md: "fsel prints D,A,C,B"), so the sign convention is the image's own:
// mfBrake receives the NEGATIVE driving direction, exactly as the console stores it.
// 0x8273E87C..0x8273E884: GetTrafficPhysicsInfoForVehicl's result is read at +0xFE0 straight away
// -- no tripwire and no null test on it. The PC's `lpPhysInfo` assert + early return and the
// BRN_TRAFFIC_NO_SLAM_DRIVE behaviour switch (a pre-2026-09-07 A/B knob) are gone (crash parity
// FX-NETCRASH item 4, FX-TRAFFIC5 follow-up): PC-only behaviour knobs are not 1:1.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateRecoveringFromSlam(
        u32 luVehicle,
        BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls)
{
    CGS_ASSERT_AT(lpControls != 0, "lpDriverControls", CGS_ARTIST_FILE, 16732);                                // .cpp 16732

    const Vehicle* const lpVehicle = GetVehicle(luVehicle);

    CGS_ASSERT_AT(lpVehicle->IsRecoveringFromSlam(),
               "lpVehicle->IsRecoveringFromSlam()", CGS_ARTIST_FILE, 16735);                                // .cpp 16735
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(),
               "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16736);                                 // .cpp 16736

    // ---- [T5-slam] witness. NOT IN THE X360 BINARY, off unless BRN_TRAFFIC_DIAG.
    // The row carries mfTimeNotDriving, which is the number the junction-FUP valve kills on.
    // Budgeted; DELETE-WHEN the issue-#14 evidence is banked.


    // 0x8273E850 -- the console calls the predicate a SECOND time here rather than reusing the
    // assert's result, so the test is reproduced as a call, not as a cached bool.
    if (lpVehicle->IsRecoveringFromSlam() &&
        lpVehicle->GetPhysicalTime() < KF_VEHICLE_TIME_TO_STEER_FROM_SLAM)
    {
        const TrafficPhysicsInfo* const lpInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);   // 0x8273E87C
        // +0xFE0 is read again for the brake (0x8273E894 `lfs f0, 0xfe0(r3)`): the store through lpControls may alias it.
        lpControls->mfGas   = (lpInfo->mfDrivingDirection >= 0.0f) ? lpInfo->mfDrivingDirection : 0.0f;
        lpControls->mfBrake = (lpInfo->mfDrivingDirection >= 0.0f) ? 0.0f : lpInfo->mfDrivingDirection;
        lpControls->mfSteering = lpInfo->mfSteeringDirection;        // +0xFDC
        return;                                                     // 0x8273E8A8
    }

    DriveTowardsTarget(luVehicle, true, lpControls);                // 0x8273E8C0, r5 == 1
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateExtremeSwerving  @0x8273E8D0  (164 insns, .cpp 16770..)
//
// The arm GenerateDriverInputs takes for ANY physical car whose reason is SWERVING (4), which
// on this build is every promotion. Two outcomes:
//   * crash slider < 0.4, or no local player, or the player is >40 m away AND this car's own
//     mfRandomVal is above 0.8
//       -> DriveTowardsTarget, i.e. the car actually gets gas/brake/steer. lbAllowReturnToTraffic
//          is `manoeuvre != EXTREME_SWERVE` (0x8273EB38..0x8273EB50: cntlzw(m-1), extract bit 26,
//          xori 1), so a swerving car whose manoeuvre has already wound back to NONE is the one
//          allowed to hand its physical slot back.
//   * otherwise -> flip the car into a sympathetic crash aimed at the local player's race car.
// The console's r5 (lpOutput) is saved by neither the prologue nor the body: this arm never
// posts an event. Kept in the signature because the declaration and the call site carry it.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateExtremeSwerving(
        u32 luVehicle,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutputBuffer,
        BrnPhysics::Vehicle::BrnTrafficDriverControls* lpDriverControls)
{
    Vehicle* lpVehicle = GetVehicle(luVehicle);

    CGS_ASSERT_AT(lpVehicle->IsExtremeSwerving(), "lpVehicle->IsExtremeSwerving()", CGS_ARTIST_FILE, 16770);
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(), "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16771);

    if (mfCrashSliderFinalValue < KF_CRASHSLIDER_SYMPATHETIC_THRESHOLD ||
        meLocalPlayerIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        DriveTowardsTarget(luVehicle, !lpVehicle->WantsToExtremeSwerve(), lpDriverControls);
    }
    else
    {
        Vector3 lTrafficPos = GetVehicleTransform(luVehicle).Pos();
        Vector3 lVecToPlayer = mRaceCarState.maActiveRaceCarPositions[meLocalPlayerIndex] - lTrafficPos;

        // Far from the player, the car's own random value decides whether it keeps driving.
        if (rw::math::vpu::MagnitudeSquared(lVecToPlayer) > KF_SHOWTIME_MAX_DIST_FOR_SWERVE_SQ &&
            lpVehicle->GetRandomVal() > KF_SHOWTIME_SYMP_CRASH_PROB)
        {
            DriveTowardsTarget(luVehicle, !lpVehicle->WantsToExtremeSwerve(), lpDriverControls);
        }
        else
        {
            CgsSceneManager::EntityId lTarget;
            lTarget.Set(BrnWorld::E_ENTITYTYPE_RACECAR, meLocalPlayerIndex, 0);

            if (!lpVehicle->IsSympatheticallyCrashing())
            {
                lpVehicle->SetPhysicalReason(E_PHYSICALREASON_SYMPATHETIC_CRASHING);
                lpVehicle->SetSympatheticCrashTarget(lTarget);

                s32 liRand = mEffectRand.RandomInt(0, 100);
                s32 liRandForAccel = static_cast<s32>(KF_SYMP_RAND_ACCEL_MIN +
                    mfCrashSliderFinalValue * (KF_SYMP_RAND_ACCEL_MAX - KF_SYMP_RAND_ACCEL_MIN));
                if (liRand < liRandForAccel)
                {
                    lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_ACCELERATE);
                }
                else
                {
                    lpVehicle->SetSympatheticCrashState(Vehicle::E_SYMPATHETIC_HEADON);
                }
            }
        }
    }
}

// --------------------------------------------------------------------------------------------
// @0x827190B0  TrafficEntityModule::Update3PointTurnManoeuvre   (224 insns; PS3 twin 0x91BEE8)
//   DWARF BrnTrafficUnity :16616..: lpVehicle, lTargetPos, lDiff, lDirToTarget; per phase block
//   lVehicleRight, lfSteering; the default block's lStrStream. Prologue: r3 this, r4 luVehicle,
//   r5 lpDriverControls.
//   0x827190D4  "lpDriverControls" (.cpp 0x41C1 == 16833) ; GetVehicle inlined (.h 2459)
//   0x82719138  manoeuvre == E_MANOEUVRE_3_POINT_TURN (2) (.cpp 16836) ; IsOfStandardSpecies (.cpp 16837)
//   0x82719190  GetTargetPos ; GetVehicleTransform ; lDiff = target - row 3 (vsubfp128) ;
//               MagnitudeSquared (vmsum3fp128), Normalize (vrsqrtefp128 + two Newton steps),
//               CompNotEqual 0 (vcmpeqfp128 + vnot128), a SECOND GetVehicleTransform, Select
//               (vsel128): lDirToTarget = |lDiff|^2 != 0 ? normalised lDiff : row 2 (At)
//   0x8271923C  a THIRD GetVehicleTransform ; Dot(At, lDirToTarget) > 0.707 (all lanes) ->
//               SetCurrentManoeuvre(NONE), inlined (IsAlive .h 860 ; the phase zeroed on a change ;
//               +0x3A = 0 ; +0x60 mfManoeuvreTime = 0.0) and return
//   0x827192EC  GetCurrentManoeuvrePhase (extsb ; cmplwi 1): 0 -> 0x8271936C, 1 -> 0x827193DC,
//               anything else -> the streamed "Invalid phase for E_MANOEUVRE_3_POINT_TURN: " << phase
//               (.cpp 0x41F8 == 16888), nothing written
//   phase 0     GetVehicleTransform ; lfSteering = Dot(lDirToTarget, row 0 (Right)) ;
//               |lfSteering| > 0.96 (`bgt`, NaN stays) -> SetCurrentManoeuvrePhase(1) and FALL INTO
//               phase 1; else mfSteering = lfSteering (+0x10), mfGas = 0.0 (+4), mfBrake = 0.8 (+8)
//   phase 1     GetVehicleTransform ; lfSteering = Dot(lDirToTarget, Right) ; mfGas = 0.8,
//               mfBrake = 0.0, mfSteering = -lfSteering (fneg)
//   No phase stores mfManoeuvreTime and nothing reads it: the turn ends on the dot alone.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::Update3PointTurnManoeuvre(u32 luVehicle,
                                                    BrnPhysics::Vehicle::BrnTrafficDriverControls* lpDriverControls)
{
    CGS_ASSERT_AT(lpDriverControls != 0, "lpDriverControls", CGS_ARTIST_FILE, 16833);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_3_POINT_TURN,
                  "lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_3_POINT_TURN", CGS_ARTIST_FILE, 16836);
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(), "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16837);

    Vector3 lTargetPos   = lpVehicle->GetTargetPos();
    Vector3 lDiff        = lTargetPos - GetVehicleTransform(luVehicle).Pos();
    Vector3 lDirToTarget = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lDiff), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lDiff), GetVehicleTransform(luVehicle).At());

    // Facing the target within 45 degrees: the turn is over.
    if (rw::math::vpu::Dot(GetVehicleTransform(luVehicle).At(), lDirToTarget) > 0.707f)   // 0x82011C14
    {
        lpVehicle->SetCurrentManoeuvre(Vehicle::E_MANOEUVRE_NONE);
        return;
    }

    switch (lpVehicle->GetCurrentManoeuvrePhase())
    {
    case 0:
    {
        Vector3 lVehicleRight = GetVehicleTransform(luVehicle).Right();
        f32     lfSteering    = rw::math::vpu::Dot(lDirToTarget, lVehicleRight);
        if (rw::math::fpu::Abs(lfSteering) <= 0.96f)   // 0x82097A30
        {
            lpDriverControls->mfGas      = 0.0f;
            lpDriverControls->mfBrake    = 0.8f;   // 0x820BA5B4
            lpDriverControls->mfSteering = lfSteering;
            break;
        }
        lpVehicle->SetCurrentManoeuvrePhase(1);
    }
    // Phase 1 takes over in the same frame (0x827193D8 runs into 0x827193DC).

    case 1:
    {
        Vector3 lVehicleRight = GetVehicleTransform(luVehicle).Right();
        f32     lfSteering    = rw::math::vpu::Dot(lDirToTarget, lVehicleRight);
        lpDriverControls->mfGas      = 0.8f;   // 0x820BA5B4
        lpDriverControls->mfBrake    = 0.0f;
        lpDriverControls->mfSteering = -lfSteering;
        break;
    }

    default:
        CGS_FAIL_STREAM_AT("Invalid phase for E_MANOEUVRE_3_POINT_TURN: " << static_cast<s32>(lpVehicle->GetCurrentManoeuvrePhase()),
                           CGS_ARTIST_FILE, 16888);
        break;
    }
}

// --------------------------------------------------------------------------------------------
// @0x82719430  TrafficEntityModule::UpdateStuckReverseManoeuvre   (DWARF BrnTrafficUnity :16775..)
//   DWARF locals: lpVehicle, lpPhysInfo, lVehicleTransform, lTargetPos, lDiffPos, lDirToTarget;
//   phase 0 block: lVehicleAt, lfSteering.
//   0x8271945C  "lpDriverControls" (.cpp 16988) ; GetVehicle inlined (.h 2459)
//   0x827194BC  manoeuvre == STUCK_REVERSE (.cpp 16993) ; IsOfStandardSpecies (.cpp 16994)
//   0x82719518  GetTrafficPhysicsInfoForVehicl ; "lpPhysInfo" (.cpp 16997)
//   0x82719550  GetVehicleTransform ; GetTargetPos ; lDiffPos = target - row 3 (vsubfp) ;
//               lDirToTarget = |lDiffPos|^2 != 0 ? lDiffPos * rsqrt : row 2 (vcmpeqfp / vsel128)
//   0x827195D4  GetCurrentManoeuvrePhase (extsb ; cmplwi 1): 0 -> 0x82719768, 1 -> 0x82719678,
//               anything else -> the streamed "Invalid phase for E_MANOEUVRE_STUCK_REVERSE: "
//               << phase (.cpp 17053)
//   phase 0     lfSteering = Dot(lDirToTarget, row 2) (vmsum3fp128). It ends -- SetCurrentManoeuvrePhase(1)
//               and ResetManoeuvreTime(0) at 0x82719838 -- when the BACK is in contact
//               (+0x1008 & 2), or K.y (0.866) > |lfSteering|, or time (+0x60) >= K.x (3.0);
//               otherwise mfSteering = lfSteering, mfGas = 0, mfBrake = 0.75 (flt_82004018)
//   phase 1     while |GetSpeed| > K.z (2.0) and K.x (3.0) > time: mfGas = mfBrake = 0,
//               mfHandBrake = 0.4 (flt_8200473C); then SetCurrentManoeuvre(NONE), inlined at
//               0x82719720 (IsAlive .h 860, the phase zeroed on a change, the time zeroed)
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateStuckReverseManoeuvre(u32 luVehicle,
                                                      BrnPhysics::Vehicle::BrnTrafficDriverControls* lpDriverControls)
{
    CGS_ASSERT_AT(lpDriverControls != 0, "lpDriverControls", CGS_ARTIST_FILE, 16988);

    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_STUCK_REVERSE,
                  "lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_STUCK_REVERSE", CGS_ARTIST_FILE, 16993);
    CGS_ASSERT_AT(lpVehicle->IsOfStandardSpecies(), "lpVehicle->IsOfStandardSpecies()", CGS_ARTIST_FILE, 16994);

    TrafficPhysicsInfo* lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
    CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE, 16997);

    Matrix44Affine lVehicleTransform = GetVehicleTransform(luVehicle);

    Vector3 lTargetPos   = lpVehicle->GetTargetPos();
    Vector3 lDiffPos     = lTargetPos - lVehicleTransform.Pos();
    Vector3 lDirToTarget = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lDiffPos), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lDiffPos), lVehicleTransform.At());

    switch (lpVehicle->GetCurrentManoeuvrePhase())
    {
    case 0:
    {
        Vector3 lVehicleAt = lVehicleTransform.At();
        f32     lfSteering = rw::math::vpu::Dot(lDirToTarget, lVehicleAt);

        if ((lpPhysInfo->muContactSideFlags & TrafficPhysicsInfo::E_CONTACT_SIDE_BACK) ||
            rw::math::fpu::Abs(lfSteering) < kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W.Y() ||
            lpVehicle->GetManoeuvreTime() >= kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W.X())
        {
            lpVehicle->SetCurrentManoeuvrePhase(1);
            lpVehicle->ResetManoeuvreTime(0.0f);
        }
        else
        {
            lpDriverControls->mfGas      = 0.0f;
            lpDriverControls->mfBrake    = 0.75f;   // 0x82004018
            lpDriverControls->mfSteering = lfSteering;
        }
        break;
    }

    case 1:
        if (rw::math::vpu::Abs(lpVehicle->GetSpeed()) > kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W.Z() &&
            lpVehicle->GetManoeuvreTime() < kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W.X())
        {
            lpDriverControls->mfGas       = 0.0f;
            lpDriverControls->mfBrake     = 0.0f;
            lpDriverControls->mfHandBrake = 0.4f;   // 0x8200473C
        }
        else
        {
            lpVehicle->SetCurrentManoeuvre(Vehicle::E_MANOEUVRE_NONE);
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Invalid phase for E_MANOEUVRE_STUCK_REVERSE: " << static_cast<s32>(lpVehicle->GetCurrentManoeuvrePhase()),
                           CGS_ARTIST_FILE, 17053);
        break;
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateNormalPhysical  @0x8273EF08  (.cpp 17068..17073)
//
// The whole arm: three asserts and a DriveTowardsTarget with the return-to-traffic test armed.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateNormalPhysical(u32 luVehicle,
                                               BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls)
{
    CGS_ASSERT_AT(lpControls != 0, "lpDriverControls", CGS_ARTIST_FILE, 17068);                                // .cpp 17068

    const Vehicle* const lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle->IsNormalPhysical(), "lpVehicle->IsNormalPhysical()", CGS_ARTIST_FILE, 17073);     // .cpp 17073

    DriveTowardsTarget(luVehicle, true, lpControls);
}

// =================================================================================================
// CrashVehicleForSympatheticCrashState @0x8272BA08 (95)  -- DWARF :1587
//
// The commit. Every arm of UpdateSympatheticCrashing that decides the car has finished lining
// itself up ends here, and this is the ONLY producer of a SetTrafficCrashingEvent on the
// offline path.
//
// The asm, in order:
//   0x8272BA20  assert luVehicle < KU_MAX_TOTAL_TRAFFIC            (.h:2459)
//   0x8272BA48  lpVehicle = GetVehicle(luVehicle)   ((idx+0x55) << 7) + this
//   0x8272BA54  assert lpVehicle->IsPhysical()                     (.cpp:17094; mxFlags bit 3)
//   0x8272BA84  assert lpVehicle->IsAlive()                        (BrnTrafficVehicle.h:1798)
//   0x8272BAC0  miPhysicalReason (+0x39) = E_PHYSICALREASON_CRASHED(0)  -- an INLINED
//               SetPhysicalReason: the console stores the byte directly here, it does not call
//               the out-of-line setter it used four instructions earlier in its caller.
//   0x8272BAC4  if (IsRecoveringFromSlam())
//                   RecordTrafficVehicleIsPhysical(luVehicle, MakeTrafficEntityId(luVehicle),
//                                                  K_INVALID_ENTITY_ID, Standard(0), 0.0f, 0.0f)
//               -- r6 = -1 (`li r31,-1`), r7 = 0, and BOTH float arguments take flt_82001CC0
//               (`fmr f1, f2` after `lfs f2, flt_82001CC0`), i.e. 0.0f twice.
//   0x8272BB0C  assert luVehicle < (1 << KU_NUM_BITS_FOR_ENTITY_NUM)  (CgsEntityId.h:116)
//   0x8272BB34  id = (luVehicle << 10) | (TRAFFIC_VEHICLE << 24)
//   0x8272BB40  lpOutput->GetVehicleInputInterface()->SetTrafficCrashing(id)
//   0x8272BB4C  assert lpVehicle->IsAlive()                        (BrnTrafficVehicle.h:1831 --
//               the message is SetCrashTrafficType's own, so the store below is that setter
//               inlined)
//   0x8272BB78  muCrashTrafficType (+0x01) = eCrashTrafficType_Standard(0)
//
// ⚠️ THE GLOBAL id IS BUILT FROM luVehicle, NOT FROM THE PHYSICS SLOT. That is deliberate and
// it is what makes the un-gated ProcessSetTrafficCrashingEvents drain work: the drain maps a
// GLOBAL traffic entity index through mu8GlobalToPhysicalEntityIndexMap to reach the 20-slot
// physical pool.
// =================================================================================================
void TrafficEntityModule::CrashVehicleForSympatheticCrashState(
        u32 luVehicle,
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput)
{
    Vehicle* lpVehicle = GetVehicle(luVehicle);

    CGS_ASSERT_AT(lpVehicle->IsPhysical(), "lpVehicle->IsPhysical()", CGS_ARTIST_FILE, 17094);   // .cpp:17094

    lpVehicle->SetPhysicalReason(E_PHYSICALREASON_CRASHED);

    if (lpVehicle->IsRecoveringFromSlam())
    {
        CgsSceneManager::EntityId lInvalidId;
        lInvalidId = 0xFFFFFFFFu;   // `li r31, -1`
        RecordTrafficVehicleIsPhysical(luVehicle,
                                       MakeTrafficEntityId(luVehicle),
                                       lInvalidId,
                                       BrnPhysics::Vehicle::eCrashTrafficType_Standard,
                                       0.0f, 0.0f);
    }

    lpOutput->GetVehicleInputInterface()->SetTrafficCrashing(MakeTrafficEntityId(luVehicle));

    lpVehicle->SetCrashTrafficType(BrnPhysics::Vehicle::eCrashTrafficType_Standard);
}

    // @0x8273EFC8 (59). DWARF :1812 `const Attribute::Key GetCarAssetAttribKey(uint32_t) const`.
    // Asserts (BrnTrafficEntityModule.cpp:17130/:17131, the inlined GetVehicle .h:2467 and
    // Vehicle::IsAlive BrnTrafficVehicle.h:786), then hands back the vehicle TYPE's attrib key.
    VehicleTypeRuntime::AttribKey TrafficEntityModule::GetCarAssetAttribKey(u32 luVehicle) const
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 17130);
        CGS_ASSERT_AT(mpVehicleList != 0, "mpVehicleList != NULL", CGS_ARTIST_FILE, 17131);

        // Vehicle::GetVehicleType (BrnTrafficVehicle.h:786) carries the IsAlive tripwire itself:
        // ARTIST has ONE such assert (0x8273F07C li r5,0x312), not a copy of it before the call.
        const Vehicle* lpVehicle = GetVehicle(luVehicle);

        return GetVehicleTypeRuntime(lpVehicle->GetVehicleType())->GetAttribKey();
    }

// ============================================================================
// BrnTraffic::TrafficEntityModule::FindVehicleTypeAttribKey_EXPENSIVE @ 0x8273F0B8  COMPLETE
//
// Maps a traffic vehicle TYPE to the attribsys collection key of the car record it is skinned
// from:
//     type   -> mpData->mpaVehicleTypes[type].muAssetId          (byte at element +5)
//            -> mpData->mpaVehicleAssets[assetId].GetVehicleId() (a CgsID)
//            -> mpVehicleList->GetVehicleIndex(id)               (linear scan -- _EXPENSIVE)
//            -> mpVehicleList->GetVehicleData(index)             (240-byte entry)
//            -> entry->GetAttribCollectionKeyHash()              (AttribSysCollectionKey +0xA0)
//
// Console offsets, all resolved to named members: mpData +0x2C is mpaVehicleTypes, +0x34 is
// mpaVehicleAssets, element +5 is VehicleTypeData::muAssetId, and 8 * assetId is the attested
// VehicleAsset stride. The pseudocode's `__ROL4__(v7, 3)` is that * 8, and the loads at
// `v8 + v9` / `v8 + v9 + 4` are one CgsID read split by Hex-Rays, not two values.
//
// The fallback arm is not an error path. When the asset id is not in the vehicle list the
// console asserts the list is non-empty and takes ENTRY 0's key. Traffic cars are often not
// selectable player cars, so that is their ordinary path. It also skips the
// "no AttribCollectionKey" check, jumping straight to LABEL_12.
// ============================================================================
VehicleTypeRuntime::AttribKey
TrafficEntityModule::FindVehicleTypeAttribKey_EXPENSIVE( u32 luVehicleType ) const
{
    u8 lu8VehicleAssetIndex = mpData->mpaVehicleTypes[luVehicleType].muAssetId;
    CgsID lModelId = mpData->mpaVehicleAssets[lu8VehicleAssetIndex].GetVehicleId();
    const BrnResource::VehicleListEntry* lpVehicleListEntry;

    if (mpVehicleList->IsVehicleInList(lModelId))
    {
        lpVehicleListEntry = mpVehicleList->GetVehicleData(lModelId);
        CGS_ASSERT_STREAM_AT(lpVehicleListEntry != 0, "Unable to find vehicle " << lModelId, CGS_ARTIST_FILE, 17180);
        CGS_ASSERT_STREAM_AT(lpVehicleListEntry->GetAttribCollectionKey() != 0,
                             "Traffic vehicle " << lModelId << " has no AttribCollectionKey", CGS_ARTIST_FILE, 17181);
    }
    else
    {
        CGS_ASSERT_STREAM_AT(mpVehicleList->GetVehicleCount() > 0, "The vehicle list is empty!!", CGS_ARTIST_FILE, 17185);
        lpVehicleListEntry = mpVehicleList->GetVehicleData(0);
    }

    return lpVehicleListEntry->GetAttribCollectionKey()->GetHashKey();
}

    // (GetVehicleTransform(u32 luIndex) const is header-inline: BrnTrafficEntityModule.h.)

    // =========================================================================================
    // State / flag book-keeping.
    // =========================================================================================







// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdatePressure_Reset  @0x8272BB88
//
// Zeroes every active hull's per-section-span occupancy counters before
// UpdateParams_UpdateLinkedList rebuilds them (the console's memset of 512 bytes at
// HullRuntime+0x290 is exactly ResetSectionSpanVehicleCounts).
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdatePressure_Reset()
{
    for (u32 luIndex = 0; luIndex < mActiveHulls.GetLength(); ++luIndex)
    {
        HullRuntime* lpHullRuntime = GetHullRuntime(mActiveHulls.GetItem(luIndex));
        lpHullRuntime->ResetSectionSpanVehicleCounts();
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::Pressure_PickSplitToTake  @0x8272BC68  (.cpp 17230..17233)
//
// Picks which of a section's three forward splits a param should take: lowest score wins, ties
// keep the earlier direction. The base score is 0 for straight-on and 100 for a left/right
// split whose turn probability is zero; the console then adds the destination span's occupancy
// pressure.
//
// A destination without a hull runtime scores 1.0.
// ----------------------------------------------------------------------------
void TrafficEntityModule::Pressure_PickSplitToTake(const Section* lpCurrentSection,
                                                   u8* lpOutSection,
                                                   u16* lpOutHull,
                                                   u8* lpOutDirection) const
{
    CGS_ASSERT_AT(lpCurrentSection, "lpCurrentSection", CGS_ARTIST_FILE, 17230);
    CGS_ASSERT_AT(lpOutSection, "lpOutSection", CGS_ARTIST_FILE, 17231);
    CGS_ASSERT_AT(lpOutHull, "lpOutHull", CGS_ARTIST_FILE, 17232);
    CGS_ASSERT_AT(lpOutDirection, "lpOutDirection", CGS_ARTIST_FILE, 17233);

    u8  luIndex;
    u8  luBestIndex        = 0;
    f32 lfBest             = rw::math::fpu::MAX_FLOAT;   // 0x820BA23C
    u8  luBestSectionIndex = KU_INVALID_SECTION;
    u16 luBestHullIndex    = KU_INVALID_HULL;
    f32 lafBaseFullness[3];

    for (luIndex = 0; luIndex < 3; ++luIndex)
    {
        lafBaseFullness[luIndex] = 0.0f;
    }

    // A split whose change probability is zero starts 100 points down.
    if (lpCurrentSection->muChangeLeftProb == 0)
    {
        lafBaseFullness[1] = 100.0f;   // 0x820BA5C8
    }
    if (lpCurrentSection->muChangeRightProb == 0)
    {
        lafBaseFullness[2] = 100.0f;
    }

    for (luIndex = 0; luIndex < 3; ++luIndex)
    {
        u8  luSectionIndex = lpCurrentSection->mauForwardSections[luIndex];
        u16 luHullIndex    = lpCurrentSection->mauForwardHulls[luIndex];

        if (luSectionIndex != KU_INVALID_SECTION)
        {
            f32                lfSpanFullness;
            const Hull*        lpHull        = GetHull(luHullIndex);
            const HullRuntime* lpHullRuntime = GetHullRuntimeSafe(luHullIndex);

            if (lpHullRuntime)
            {
                const Section*     lpSection = lpHull->GetSection(luSectionIndex);
                const SectionSpan* lpSpan    = lpHull->GetSectionSpan(lpSection->muSpanIndex);

                lfSpanFullness = lafBaseFullness[luIndex]
                    + static_cast<f32>(lpHullRuntime->GetSectionSpanVehicleCount(lpSection->muSpanIndex)) * lpSpan->GetMaxVehicleCountReciprocal();
            }
            else
            {
                lfSpanFullness = 1.0f;
            }

            if (lfSpanFullness < lfBest)
            {
                lfBest             = lfSpanFullness;
                luBestIndex        = luIndex;
                luBestSectionIndex = luSectionIndex;
                luBestHullIndex    = luHullIndex;
            }
        }
    }

    *lpOutSection   = luBestSectionIndex;
    *lpOutHull      = luBestHullIndex;
    *lpOutDirection = luBestIndex;
}

// --------------------------------------------------------------------------------------------
// @0x8272C010  TrafficEntityModule::CheckIfPhysicalVehicleIsStuck   (141 insns)
//   DWARF locals (BrnTrafficUnity): lpPhysicsInfo :17118, lpVehicle :17130, lbFrontStuck :17133,
//   lbBackStuck :17134, leResponse :17135.
//   0x8272C024  GetTrafficPhysicsInfoForVehicl ; "lpPhysicsInfo" (.cpp 17334)
//   0x8272C058  NeedToTakeActionAgainstJunctionFUP, inlined (+0x72875 ; +0x717E7 && +0x725E0 >= 65)
//               -> 0x8272C0C8 stfs 0.0 to +0xFD0 / +0xFCC / +0xFD4 (back, front, debounce) ; return 0
//   0x8272C0E8  GetVehicle ; "lpVehicle" (.cpp 17346)
//   0x8272C114  lbFrontStuck = +0xFCC > 3.2 ; lbBackStuck = +0xFD0 > 3.2 (fcmpu / bgt: NaN is not stuck)
//   both        -> 0x8272C224 StartGiveUpManoeuvre ; SetCurrentManoeuvrePhase(1) ; return 1
//   front only  -> 0x8272C168 mEffectRand (+0x1360) RandomFloat(0, 100), inlined ; `bgt` 0.4 ->
//                  NONE (0x8272C20C), else STUCK_REVERSE (0x8272C1F0) ; return 1
//   back only   -> 0x8272C20C SetCurrentManoeuvre(NONE) ; return 1
//   neither     -> return 0 (0x8272C0D4)
// --------------------------------------------------------------------------------------------
bool TrafficEntityModule::CheckIfPhysicalVehicleIsStuck(u32 luVehicle)
{
    TrafficPhysicsInfo* const lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
    CGS_ASSERT_AT(lpPhysicsInfo != 0, "lpPhysicsInfo", KAC_ARTIST_ASSERT_SOURCE, 17334);                                  // .cpp 17334
    if (NeedToTakeActionAgainstJunctionFUP())
    {
        lpPhysicsInfo->mfStuckTimeBack      = 0.0f;                                   // 0x8272C0C8
        lpPhysicsInfo->mfStuckTimeFront     = 0.0f;                                   // 0x8272C0CC
        lpPhysicsInfo->mfStuckTimerDebounce = 0.0f;                                   // 0x8272C0D0
        return false;
    }

    Vehicle* const lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle != 0, "lpVehicle", KAC_ARTIST_ASSERT_SOURCE, 17346);                                          // .cpp 17346

    bool lbFrontStuck = lpPhysicsInfo->mfStuckTimeFront > KF_MIN_TIME_FOR_STUCK;
    bool lbBackStuck  = lpPhysicsInfo->mfStuckTimeBack  > KF_MIN_TIME_FOR_STUCK;
    Vehicle::Manoeuvre leResponse;

    if (lbFrontStuck && lbBackStuck)
    {
        leResponse = Vehicle::E_MANOEUVRE_GIVE_UP;
    }
    else if (lbFrontStuck)
    {
        // A percentage: a front-stuck car starts reversing on 0.4 % of its tests (0x8272C1C0, 0x8272C1DC).
        if (mEffectRand.RandomFloat(0.0f, 100.0f /* 0x820BA5C8 */) > KF_VEHICLE_STUCK_REVERSE_CHANCE)
        {
            leResponse = Vehicle::E_MANOEUVRE_NONE;
        }
        else
        {
            leResponse = Vehicle::E_MANOEUVRE_STUCK_REVERSE;
        }
    }
    else if (lbBackStuck)
    {
        leResponse = Vehicle::E_MANOEUVRE_NONE;
    }
    else
    {
        return false;
    }

    if (leResponse != Vehicle::E_MANOEUVRE_GIVE_UP)
    {
        lpVehicle->SetCurrentManoeuvre(leResponse);
    }
    else
    {
        lpVehicle->StartGiveUpManoeuvre();
        lpVehicle->SetCurrentManoeuvrePhase(1);
    }
    return true;
}

// -------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateVehicleStuckTimers   @0x82708D48   (33 insns)
//
// Advance one physical traffic car's two "wedged against something" timers, one per contact
// side. The whole body is two calls to the header-inline UpdateVehicleStuckSideTime, differing
// only in the mask and the timer they point at:
//   0x82708D88  lbz  r4, 0x1008(info)      == muContactSideFlags
//   0x82708D90  addi r8, info, 0xFCC       == &mfStuckTimeFront   , mask 1
//   0x82708DA8  addi r8, info, 0xFD0       == &mfStuckTimeBack    , mask 2
// Both offsets are reached BY NAME here; the console record is 0x100C bytes and the host one is
// not (the embedded DetachedPartRenderQueue widens), so an offset transcription would have
// written past the front timer into the skinning scratch.
//
// muContactSideFlags IS RE-READ between the two calls (`lbz r4, 0x1008(r31)` at 0x82708DAC).
// UpdateVehicleStuckSideTime writes only through lpfTimer, so the two reads cannot differ --
// reproduced as two reads anyway, because that is what the console emits.
// -------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateVehicleStuckTimers(TrafficPhysicsInfo* lpPhysicsInfo)
{
    CGS_ASSERT_AT(lpPhysicsInfo != 0, "lpPhysicsInfo", CGS_ARTIST_FILE, 17412);        // .cpp:17412

    UpdateVehicleStuckSideTime(lpPhysicsInfo->muContactSideFlags, TrafficPhysicsInfo::E_CONTACT_SIDE_FRONT,
                               KF_VEHICLE_STUCK_TIME_RAMP_UP, KF_VEHICLE_STUCK_TIME_RAMP_UP_THRES,
                               &lpPhysicsInfo->mfStuckTimeFront);

    UpdateVehicleStuckSideTime(lpPhysicsInfo->muContactSideFlags, TrafficPhysicsInfo::E_CONTACT_SIDE_BACK,
                               KF_VEHICLE_STUCK_TIME_RAMP_UP, KF_VEHICLE_STUCK_TIME_RAMP_UP_THRES,
                               &lpPhysicsInfo->mfStuckTimeBack);
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::UpdateJunctionFUP  @0x82745218  (DWARF BrnTrafficEntityModule.h:1875)
//
// THE PRODUCER OF mfJunctionFUP -- the one input NeedToTakeActionAgainstJunctionFUP() reads,
// and therefore the gate on UpdateParams_TryAvoidCrashing (_wT2_02.cpp) AND on SpawnNewTraffic
// @0x82748A40.
//
// "FUP" is the module's own congestion score. It is rebuilt from zero every frame: every alive
// PHYSICAL traffic car within 60 m of the average physical centre contributes 5 / 20 / 30
// points depending on whether it is driving, stuck, or fatally crashing. At 65 points the
// module decides the junction is jammed and switches traffic into avoidance; at 200 it also
// starts deleting the furthest offender.
//
// Call site (PrePhysicsUpdate @0x8274C690, r3 == this only, no arguments):
//     0x8274C7A8  bl  BuildPotentialCollisionList (0x8274B378)
//     0x8274C7B0  bl  UpdateJunctionFUP           (0x82745218)   <-- here
//     0x8274C7BC  bl  GenerateDriverInputs        (0x82748E78)
//
// DWARF locals (BrnTrafficUnity.cpp:21390): lfFurthestDistance, luNextKillVehicle, lItVehicle,
// lVehicles_Alive_And_Physical, and per-iteration luVehicle / lpPhysInfo / lVehicleTransform /
// lVehiclePosition / lVehicleToCentre / lfDistanceFromCentreSq / lbRenderedLastFrame.
//
// ⚠️ THE PREDICATE IS INLINED THREE TIMES, not called. The console expands
// NeedToTakeActionAgainstJunctionFUP() at 0x82745AD0, 0x82745B3C and 0x82745BF0; the middle
// one is the 200-point variant. All three honour mbDEBUGOverrideJunctionFUP first, which is
// why the existing BRN_TRAFFIC_FORCE_AVOID switch keeps working unchanged.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::UpdateJunctionFUP()
{
    mfJunctionFUP = 0.0f;

    if (mbPlayingShowtimeMode)
    {
        return;
    }

    VecFloat lfFurthestDistance = rw::math::vpu::GetVecFloat_Zero();
    u32 luNextKillVehicle = 0xFFFFFFFFu;   // 0x82745268 `li r11, -1`

    TrafficBitArray::Iterator lItVehicle;
    TrafficBitArray lVehicles_Alive_And_Physical;
    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);

    // Score the pile-up round the average physical car, and find the physical car furthest from it that nobody would miss.
    for (lItVehicle = lVehicles_Alive_And_Physical.Begin(); lItVehicle != lVehicles_Alive_And_Physical.End(); ++lItVehicle)
    {
        const u32 luVehicle = lItVehicle.GetIndex();
        TrafficPhysicsInfo* lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
        CGS_ASSERT_AT(lpPhysInfo, "lpPhysInfo", CGS_ARTIST_FILE, 17457);

        const Matrix44Affine lVehicleTransform = GetVehicleTransform(luVehicle);
        const Vector3  lVehiclePosition = lVehicleTransform.Pos();
        const Vector3  lVehicleToCentre = mAveragePhysicalCentre - lVehiclePosition;
        const VecFloat lfDistanceFromCentreSq = rw::math::vpu::Dot(lVehicleToCentre, lVehicleToCentre);

        if (lfDistanceFromCentreSq <= KF_JUNCTION_FUP_MAX_RADIUS_SQ)
        {
            if (lpPhysInfo->mbIsFatallyCrashing)
            {
                mfJunctionFUP += KF_JUNCTION_FUP_FATAL_SCORE;
            }
            else if (lpPhysInfo->mfTimeNotDriving >= KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME)
            {
                mfJunctionFUP += KF_JUNCTION_FUP_NOT_DRIVING_SCORE;
            }
            else
            {
                mfJunctionFUP += KF_JUNCTION_FUP_PHYSICAL_SCORE;
            }
        }

        if (lfDistanceFromCentreSq > lfFurthestDistance
            && (!mbAllowDivergentBehaviour || !mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(luVehicle)))
        {
            lfFurthestDistance = lfDistanceFromCentreSq;
            luNextKillVehicle  = luVehicle;
        }
    }

    if (NeedToTakeActionAgainstJunctionFUP() || NeedToTakeActionAgainstOnlineJunctionFUP())
    {
        mfJunctionFUP_TimeTillNextPhysicalKill -= mfSimTimeStep;
        if (mfJunctionFUP_TimeTillNextPhysicalKill <= 0.0f && luNextKillVehicle != 0xFFFFFFFFu)
        {
            RemoveVehicle(luNextKillVehicle);

            if (mbAllowDivergentBehaviour)
            {
                mfJunctionFUP_TimeTillNextPhysicalKill = KF_JUNCTION_FUP_TIME_TILL_NEXT_PHYSICAL_KILL;
            }
            else
            {
                mfJunctionFUP_TimeTillNextPhysicalKill = KF_JUNCTION_FUP_TIME_TILL_NEXT_ONLINE_PHYSICAL_KILL;
            }
        }
    }

    if (NeedToTakeActionAgainstJunctionFUP())
    {
        for (lItVehicle = mVehicleSoaData.mAliveVehicles.Begin(); lItVehicle != mVehicleSoaData.mAliveVehicles.End(); ++lItVehicle)
        {
            const u32 luVehicle = lItVehicle.GetIndex();
            if (luVehicle < KU_MAX_PARAMS)
            {
                const bool lbRenderedLastFrame = mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet(lItVehicle);
                JunctionFUP_StopOffscreenTraffic(lItVehicle, lbRenderedLastFrame);
                if (mVehicleSoaData.mPhysicalVehicles.IsBitSet(lItVehicle))
                {
                    JunctionFUP_TryClearupNonMovingPhysical(lItVehicle, lbRenderedLastFrame);
                }
            }
        }
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::JunctionFUP_StopOffscreenTraffic  @0x82719868
//   DWARF BrnTrafficEntityModule.h:1884 --
//     void JunctionFUP_StopOffscreenTraffic(const FastBitArray<601>::Iterator&, bool)
//
// A car nobody can see, a long way from the behaviour centre, is parked: its param's speed is
// zeroed so it stops feeding the jam. Nothing is removed here.
//
// SIGNATURE, from the asm (the committed declaration was `void f(void*, bool)`):
//   r3 this, r4 the LIVE iterator (`lwz r11, 0(r26)` reads miIndex twice, so it is the
//   iterator object and not a bare index), r5 the bool (`clrlwi r11, r5, 24`).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::JunctionFUP_StopOffscreenTraffic(
        const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrItVehicle,
        bool lbRenderedLastFrame)
{
    // 0x82719874..0x82719884 -- on screen last frame, leave it alone.
    if (lbRenderedLastFrame)
    {
        return;
    }

    // 0x82719888..0x82719914 -- the iterator's own GetIndex() range assert (CgsFastBitArray.h:235,
    // streamed); ARTIST holds that one assert and no second test of the index.
    const u32 luVehicle = static_cast<u32>(lrItVehicle.GetIndex());

    // 0x82719918..0x82719954. GetVehicleTransform returns by value (sret at var_80); the
    // console reads its Pos row at +0x30 and the behaviour centre out of the +0x728C0 lane,
    // which is mCameraLastFrame's Pos row.
    const Vector3 lVehiclePos = GetVehicleTransform(luVehicle).Pos();
    const Vector3 lBCToVehicle = lVehiclePos - mCameraLastFrame.GetTransform().Pos();
    const VecFloat lfDistanceFromBCSq = rw::math::vpu::Dot(lBCToVehicle, lBCToVehicle);

    // 0x82719954..0x82719964 `vcmpgefp. v0, v0, v13` -- distSq >= 14400 (120 m).
    if (lfDistanceFromBCSq >= KF_JUNCTION_FUP_FAR_FROM_BEHAVIOUR_CENTRE_SQ)
    {
        // 0x82719968..0x827199A8.
        Param* const lpParam = GetParam(luVehicle);
        CGS_ASSERT_AT(lpParam != 0, "lpParam", KAC_ARTIST_ASSERT_SOURCE, 17569);     // baked .cpp 17569
        lpParam->mfSpeed = 0.0f;                 // Param +0x14
    }
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::JunctionFUP_TryClearupNonMovingPhysical  @0x8273F2E8
//   DWARF BrnTrafficEntityModule.h:1887 --
//     bool JunctionFUP_TryClearupNonMovingPhysical(const FastBitArray<601>::Iterator&, bool)
//
// The harder half: an offscreen physical car that is either fatally crashing or has not driven
// for six seconds is DELETED, not parked. Returns whether it removed one.
// --------------------------------------------------------------------------------------------
bool TrafficEntityModule::JunctionFUP_TryClearupNonMovingPhysical(
        const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrItVehicle,
        bool lbRenderedLastFrame)
{
    // 0x8273F2F4..0x8273F310.
    if (lbRenderedLastFrame)
    {
        return false;
    }

    // 0x8273F314..0x8273F3A0 -- the same CgsFastBitArray.h:235 assert (the iterator's own).
    const u32 luVehicle = static_cast<u32>(lrItVehicle.GetIndex());

    // 0x8273F3A4..0x8273F3D8.
    const TrafficPhysicsInfo* const lpPhysInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
    CGS_ASSERT_AT(lpPhysInfo != 0, "lpPhysInfo", KAC_ARTIST_ASSERT_SOURCE, 17597);   // baked .cpp 17597

    // 0x8273F3DC..0x8273F3F8 -- still driving and not crashing, so it is not the problem.
    if (!lpPhysInfo->mbIsFatallyCrashing &&                          // +0xFE6
        lpPhysInfo->mfTimeNotDriving < KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME)  // +0xFD8
    {
        return false;
    }

    // 0x8273F3FC..0x8273F408 -- UNGATED: RemoveVehicle is bodied above in this file.
    {
        RemoveVehicle(luVehicle);
    }
    return true;
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::Avoidance_CalculatePassingScore  @0x827199B8  (DWARF h:1893, locals
// .cpp 17414..17473: lRelativePosition, lRelativeVelocity, their squared sizes, lfPassingSpace,
// lfTimeToImpact, lfPassingScore, lfTimeToImpactScore, lfTotalScore; lRelativePosition2D /
// lRelativeVelocity2D at 17456)
//
//   0x827199DC..0x82719A44  |A.y - B.y| > GetAvoidPassHeightSkip() (vandc sign / vcmpgtfp.) -> 0
//   0x82719A48..0x82719A70  lRelativePosition = B - A ; |.|^2 == 0 (vcmpeqfp.) -> 0
//   0x82719A74..0x82719A90  lRelativeVelocity = velB - velA ; |.|^2 == 0 -> 0
//   0x82719A94..0x82719AE0  lfTimeToImpact = relPosSq * recip(relVelSq) (vrefp + one Newton step)
//                           > GetAvoidPassImpactTimeMax() (vcmpgtfp128.) -> 0
//   0x82719AE4..0x82719AFC  both into the XZ plane (Convert3DVectorTo2D, the vperm unk_82CDA450),
//                           lfPassingSpace = Avoidance_CalculateDistancePosVelToOrigin(pos2D, vel2D)
//   0x82719B00..0x82719B5C  lfPassingScore = MaxDistance - vminfp(|lfPassingSpace|, MaxDistance) ;
//                           lfTotalScore = (ImpactTimeMax - lfTimeToImpact) * ScoreFactor
//                           + lfPassingScore -- ONE `vmaddfp v0, v12, v0, v11` (raw fields:
//                           v12 * v11 + v0) at 0x82719B5C, so fused: std::fma (crash parity
//                           FX-NETCRASH, REVIEW_G item 4)
// The two half-extent arguments arrive in v5 / v6 and are never read. lfTimeToImpact is the
// SQUARED time (a ratio of squared lengths) tested against 4.
// --------------------------------------------------------------------------------------------
inline VecFloat TrafficEntityModule::Avoidance_CalculatePassingScore(Vector3 lPositionA, Vector3 lVelocityA,
                                                              Vector3 lPositionB, Vector3 lVelocityB,
                                                              VecFloat lfObjectBHalfLength,
                                                              VecFloat lfObjectBHalfWidth)
{
    Vector3  lRelativePosition;
    Vector3  lRelativeVelocity;
    VecFloat lfRelativeVelocitySizeSq;
    VecFloat lfRelativePositionSizeSq;
    VecFloat lfPassingSpace;
    VecFloat lfTimeToImpact;
    VecFloat lfPassingScore;
    VecFloat lfTimeToImpactScore;

    if (rw::math::vpu::Abs(lPositionA.Y() - lPositionB.Y()) > GetAvoidPassHeightSkip())
    {
        return rw::math::vpu::GetVecFloat_Zero();
    }

    lRelativePosition        = lPositionB - lPositionA;
    lfRelativePositionSizeSq = rw::math::vpu::MagnitudeSquared(lRelativePosition);
    if (lfRelativePositionSizeSq == rw::math::vpu::GetVecFloat_Zero())
    {
        return rw::math::vpu::GetVecFloat_Zero();
    }

    lRelativeVelocity        = lVelocityB - lVelocityA;
    lfRelativeVelocitySizeSq = rw::math::vpu::MagnitudeSquared(lRelativeVelocity);
    if (lfRelativeVelocitySizeSq == rw::math::vpu::GetVecFloat_Zero())
    {
        return rw::math::vpu::GetVecFloat_Zero();
    }

    lfTimeToImpact = lfRelativePositionSizeSq * rw::math::vpu::ReciprocalFast(lfRelativeVelocitySizeSq);
    if (lfTimeToImpact > GetAvoidPassImpactTimeMax())
    {
        return rw::math::vpu::GetVecFloat_Zero();
    }

    {
        Vector2 lRelativePosition2D;
        Vector2 lRelativeVelocity2D;
        Convert3DVectorTo2D(lRelativePosition, lRelativePosition2D);
        Convert3DVectorTo2D(lRelativeVelocity, lRelativeVelocity2D);
        lfPassingSpace = Avoidance_CalculateDistancePosVelToOrigin(lRelativePosition2D, lRelativeVelocity2D);
    }

    lfPassingScore      = GetAvoidPassMaxDistance() - rw::math::vpu::Min(rw::math::vpu::Abs(lfPassingSpace), GetAvoidPassMaxDistance());
    lfTimeToImpactScore = (GetAvoidPassImpactTimeMax() - lfTimeToImpact) * GetAvoidPassImpactTimeScoreFactor();

    VecFloat lfTotalScore = lfPassingScore + lfTimeToImpactScore;
    return lfTotalScore;
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::Avoidance_GetBestVehicleDirection  @0x8272C248  (DWARF h:1899, locals at
// .cpp 17526..17652)
//
//   0x8272C26C..0x8272C2CC  GetVehicle, inlined with its luVehicle < 600 assert (.h 2459) ;
//                           lpVehicle asserted (.cpp 17742)
//   0x8272C2D8..0x8272C2FC  lfVehicleSpeed = |GetSpeed()| (vandc128 of the sign mask) ;
//                           lTargetDir = lNewDirection
//   0x8272C300..0x8272C340  lTransform = GetVehicleTransform ; lDirection = At (var_120), negated
//                           (vxor128) when 0 > GetSpeed() (vcmpgtfp128.) ; lRight = row 0 ;
//                           lPosition = row 3 (var_110)
//   0x8272C344..0x8272C544  the feelers ; laFeelerVelocity = feeler * lfVehicleSpeed ;
//                           lafOffcourseScore = (1 - clamp01(Dot(lTargetDir, feeler))) *
//                           GetAvoidOffcourseScoreFactor() ; lafFeelerScore = 0 ;
//                           lfOverallRisk = 0 (0x8272C3E8)
//   0x8272C56C..0x8272C68C  every packet (luCachedIndex), every lane 0..3 (luCachedStructIndex),
//                           every feeler: lafFeelerScore = vmaxfp(passing score, lafFeelerScore)
//   0x8272C690..0x8272C6E8  score += off-course ; lfBestFeelerScore (seeded KF_MAX_FLOAT,
//                           +0x72600) > score (vcmpgtfp128.) -> best ; lfOverallRisk += score
//   0x8272C6F4..0x8272C750  lfOverallRisk = clamp01(lfOverallRisk * 0.2 *
//                           recip(GetAvoidMaxOverallRisk()))
//   0x8272C754              lNewDirection = laFeelers[liBestFeeler]
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::Avoidance_GetBestVehicleDirection(u32 luVehicle, Vector3& lNewDirection,
                                                            VecFloat& lfOverallRisk)
{
    Vehicle* lpVehicle = GetVehicle(luVehicle);
    CGS_ASSERT_AT(lpVehicle, "lpVehicle", KAC_ARTIST_ASSERT_SOURCE, 17742);            // `li r5, 0x454E` (.cpp 17742)

    VecFloat       lfVehicleSpeed = rw::math::vpu::Abs(lpVehicle->GetSpeed());
    Vector3        lTargetDir     = lNewDirection;
    Matrix44Affine lTransform     = GetVehicleTransform(luVehicle);
    Vector3        lPosition      = lTransform.Pos();
    Vector3        lDirection     = lTransform.At();
    Vector3        lRight         = lTransform.Right();

    if (lpVehicle->GetSpeed() < rw::math::vpu::GetVecFloat_Zero())
    {
        lDirection = -lDirection;
    }

    Vector3  laFeelers[KI_TRAFFIC_AVOIDANCE_FEELERS];
    Vector3  laFeelerVelocity[KI_TRAFFIC_AVOIDANCE_FEELERS];
    VecFloat lafFeelerScore[KI_TRAFFIC_AVOIDANCE_FEELERS];
    VecFloat lafOffcourseScore[KI_TRAFFIC_AVOIDANCE_FEELERS];
    s32      liBestFeeler      = 0;
    VecFloat lfBestFeelerScore = KF_MAX_FLOAT;
    s32      liFeelerIndex;
    u32      luCachedIndex;
    u32      luCachedStructIndex;

    Avoidance_CalculateFeelers(lDirection, lRight, laFeelers);

    lfOverallRisk = rw::math::vpu::GetVecFloat_Zero();
    for (liFeelerIndex = 0; liFeelerIndex < KI_TRAFFIC_AVOIDANCE_FEELERS; ++liFeelerIndex)
    {
        laFeelerVelocity[liFeelerIndex] = laFeelers[liFeelerIndex] * lfVehicleSpeed;
        lafFeelerScore[liFeelerIndex]   = rw::math::vpu::GetVecFloat_Zero();

        VecFloat lfDotFeelerDir         = rw::math::vpu::Dot(lTargetDir, laFeelers[liFeelerIndex]);
        VecFloat lfDotFeelerDirPositive = rw::math::vpu::Clamp(lfDotFeelerDir, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
        lafOffcourseScore[liFeelerIndex] = (rw::math::vpu::GetVecFloat_One() - lfDotFeelerDirPositive) * GetAvoidOffcourseScoreFactor();
    }

    for (luCachedIndex = 0; luCachedIndex < mCachedCollidableList.GetLength(); ++luCachedIndex)
    {
        CollidableVehicleInfo4* lpCachedCollidableInfo = &mCachedCollidableList.GetItem(luCachedIndex);

        for (luCachedStructIndex = 0; luCachedStructIndex < 4; ++luCachedStructIndex)
        {
            Vector3 lCachedPosition(lpCachedCollidableInfo->mPosition_X[luCachedStructIndex],
                                    lpCachedCollidableInfo->mPosition_Y[luCachedStructIndex],
                                    lpCachedCollidableInfo->mPosition_Z[luCachedStructIndex]);
            Vector3 lCachedVelocity(lpCachedCollidableInfo->mLinearVelocity_X[luCachedStructIndex],
                                    lpCachedCollidableInfo->mLinearVelocity_Y[luCachedStructIndex],
                                    lpCachedCollidableInfo->mLinearVelocity_Z[luCachedStructIndex]);

            for (liFeelerIndex = 0; liFeelerIndex < KI_TRAFFIC_AVOIDANCE_FEELERS; ++liFeelerIndex)
            {
                VecFloat lfPassingScore = Avoidance_CalculatePassingScore(lPosition, laFeelerVelocity[liFeelerIndex],
                                                                          lCachedPosition, lCachedVelocity,
                                                                          lpCachedCollidableInfo->mHalfLengths[luCachedStructIndex],
                                                                          lpCachedCollidableInfo->mHalfWidths[luCachedStructIndex]);
                lafFeelerScore[liFeelerIndex] = rw::math::vpu::Max(lfPassingScore, lafFeelerScore[liFeelerIndex]);
            }
        }
    }

    for (liFeelerIndex = 0; liFeelerIndex < KI_TRAFFIC_AVOIDANCE_FEELERS; ++liFeelerIndex)
    {
        VecFloat lfOffcourse = lafOffcourseScore[liFeelerIndex];
        lafFeelerScore[liFeelerIndex] += lfOffcourse;

        if (lfBestFeelerScore > lafFeelerScore[liFeelerIndex])
        {
            lfBestFeelerScore = lafFeelerScore[liFeelerIndex];
            liBestFeeler      = liFeelerIndex;
        }

        lfOverallRisk += lafFeelerScore[liFeelerIndex];
    }

    lfOverallRisk *= KF_TRAFFIC_AVOIDANCE_FEELERS_RECIP;
    lfOverallRisk = rw::math::vpu::Clamp(lfOverallRisk * rw::math::vpu::ReciprocalFast(GetAvoidMaxOverallRisk()),
                                         rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());

    lNewDirection = laFeelers[liBestFeeler];
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::Avoidance_CalculateDistancePosVelToOrigin  @0x82708DD0  (DWARF h:1896,
// locals lfLineLengthSq / lfCrossResultSq / lfResult at .cpp 17498..17500)
//
// How close the line from lStart along lVel passes to the origin:
//   0x82708DD4..0x82708E1C  lfLineLengthSq = |lVel|^2 ; lfCrossResultSq = (Start.x * Vel.y -
//                           Start.y * Vel.x)^2 ; |lStart|^2
//   0x82708E24..0x82708E3C  vrefp + one Newton step ; lfResult = lfLineLengthSq == 0 ? |lStart|^2
//                           : lfCrossResultSq * recip(lfLineLengthSq)   (vcmpeqfp / vsel)
//   0x82708E40..0x82708E6C  vrsqrtefp + two Newton steps ; sqrt as lfResult * rsqrt, and 0 for a
//                           zero lfResult (vcmpeqfp / vsel)
// Unsigned: the squared cross product loses the side.
// --------------------------------------------------------------------------------------------
inline VecFloat TrafficEntityModule::Avoidance_CalculateDistancePosVelToOrigin(Vector2 lStart, Vector2 lVel)
{
    const VecFloat lfLineLengthSq = rw::math::vpu::MagnitudeSquared(lVel);
    VecFloat lfCrossResultSq = rw::math::vpu::Cross(lStart, lVel);
    lfCrossResultSq = lfCrossResultSq * lfCrossResultSq;
    const VecFloat lfResult = rw::math::vpu::Select(rw::math::vpu::CompEqual(lfLineLengthSq, rw::math::vpu::GetVecFloat_Zero()),
                                                    rw::math::vpu::MagnitudeSquared(lStart),
                                                    lfCrossResultSq * rw::math::vpu::ReciprocalFast(lfLineLengthSq));

    return rw::math::vpu::Sqrt(lfResult);
}

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::PrecalculateAvoidanceFeelerData  @0x82708E78  (DWARF h:1890, locals
// liIndex / lfAngle at .cpp 17697..17698)
//
// maFeelerCosSin[i] = (cos, sin) of the angle stepped down from pi / 2 by 15 degrees before each
// pair: 0x82708EC4 `fsubs f30, f0(pi/2), f31(step)` and 0x82708F00 `fsubs f0, f30, f31` --
// 75 then 60 degrees. XMVectorCos / XMVectorSin of the splatted angle, spliced by the vperm128
// control unk_82CDA350 == {00010203, 14151617, 00010203, 00010203} (cos lane 0, sin lane 1, cos
// again in lanes 2 and 3), and stored at +0x72350 / +0x72360 (0x82708F34 / 0x82708F64).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::PrecalculateAvoidanceFeelerData()
{
    f32 lfAngle = rw::math::fpu::HALF_PI - KF_TRAFFIC_AVOIDANCE_FEELERS_ANGLE;
    for (s32 liIndex = 0; liIndex < KI_TRAFFIC_AVOIDANCE_FEELERS_CALC_COUNT; ++liIndex)
    {
        maFeelerCosSin[liIndex].Set(rw::math::vpu::Cos(lfAngle), rw::math::vpu::Sin(lfAngle));
        lfAngle -= KF_TRAFFIC_AVOIDANCE_FEELERS_ANGLE;
    }
}

    // @ 0x82708F98 --
    //   lwz   r9, 0x300(r31)          ; meState, read BEFORE the two byte stores
    //   stbx  r11, r31, 0x725E9       ; *(this + 468457) = 1
    //   stbx  r11, r31, 0x725EA       ; *(this + 468458) = 1
    //   if ( r9 == 1 ) EnterTearingDownState();
    //   stw   0, 0x30C(r31)
    //
    // +0x30C is meRunningStateToUseAfterStartup (:610), not meTearingDownState (:611, +0x310):
    // a restart request says "when start-up finishes, come back up NORMAL".
    //
    // The two byte stores land in a run that closes with zero slack:
    //   468448 mfJunctionFUP (:785)                        -- read @0x82707FD0
    //   468452 mfJunctionFUP_TimeTillNextPhysicalKill (:786) -- decremented @0x82745218
    //   468456 mbTrafficIsHidden (:789)                    -- UnhideAllTraffic @0x8274A500
    //   468457 mbDontCreateVehiclesNearAnyPlayers (:791)
    //   468458 mbDontCreateStaticVehiclesNearAnyPlayers (:792)
    // The consumers name themselves: UpdateVehicles_CreateNewVehicles @0x8273A308 reads 468457
    // before spawning a moving vehicle, StaticVehicles_CreateNewVehicles @0x827229F0 reads
    // 468458 before spawning a parked one. Dropping either store lets the restart path spawn
    // traffic on top of the player.
    void TrafficEntityModule::RestartTraffic()
    {
        const EState leState = meState;
        mbDontCreateVehiclesNearAnyPlayers       = true;
        mbDontCreateStaticVehiclesNearAnyPlayers = true;
        if (leState == E_STATE_RUNNING)
            EnterTearingDownState();
        meRunningStateToUseAfterStartup = E_RUNNINGSTATE_NORMAL;
    }

// --------------------------------------------------------------------------------------------
// TrafficEntityModule::Avoidance_CalculateFeelers  (DWARF h:1902, locals liIndex / liFeelCosSin /
// lfContrib at .cpp 17724..17726). No X360 body: inlined in Avoidance_GetBestVehicleDirection,
// whose stack array laFeelers (var_1E0..var_1A0) it fills --
//   [0] lDirection                                         0x8272C3B0
//   [1] lDirection * sin75 - lRight * cos75  (cosSin[0])   0x8272C418 vsubfp, stored 0x8272C434
//   [2] lDirection * sin60 - lRight * cos60  (cosSin[1])   0x8272C41C vsubfp, stored 0x8272C450
//   [3] lDirection * sin75 + lRight * cos75                0x8272C424 vmaddfp128, stored 0x8272C460
//   [4] lDirection * sin60 + lRight * cos60                0x8272C40C vmaddfp128, stored 0x8272C468
// The + side is ONE fused op: `vmaddfp128 v9, v127, v7, v9` / `vmaddfp128 v4, v127, v3, v4` ==
// lDirection * sin + (lRight * cos), whose addend was rounded by its own vmulfp128 (0x8272C3FC /
// 0x8272C3C8) and whose product is not -- std::fma lane by lane (crash parity FX-NETCRASH,
// REVIEW_G item 4). The - side is two vmulfp128 products and a vsubfp: rounded three times.
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::Avoidance_CalculateFeelers(Vector3 lDirection, Vector3 lRight, Vector3* laFeelers)
{
    s32 liIndex = 0;
    s32 liFeelCosSin;

    laFeelers[liIndex] = lDirection;
    liIndex++;

    for (liFeelCosSin = 0; liFeelCosSin < KI_TRAFFIC_AVOIDANCE_FEELERS_CALC_COUNT; ++liFeelCosSin)
    {
        laFeelers[liIndex] = lDirection * maFeelerCosSin[liFeelCosSin].GetY() - lRight * maFeelerCosSin[liFeelCosSin].GetX();
        liIndex++;
    }

    for (liFeelCosSin = 0; liFeelCosSin < KI_TRAFFIC_AVOIDANCE_FEELERS_CALC_COUNT; ++liFeelCosSin)
    {
        laFeelers[liIndex] = lDirection * maFeelerCosSin[liFeelCosSin].GetY() + lRight * maFeelerCosSin[liFeelCosSin].GetX();
        liIndex++;
    }
}

// --------------------------------------------------------------------------------------------
// The six lane accessors, DWARF h:1113..:1128. The console has no bodies: each reader splats
// its lane with vperm through an lvsl control (e.g. 0x82719A20 lane 3, 0x82719B2C lane 2,
// 0x82719B44 lane 1, 0x82719ABC lane 0, 0x8272C42C lane 0 of +0x72790, 0x8272C72C lane 1).
// Construct seeds the two members at 0x82740690 / 0x82740694:
//   kfVehicle_AvoidancePassingFactor_Constants (+0x72770) = {flt_820BA8DC 4.0, flt_820BA5E4 10.0,
//       flt_820BA5E4 10.0, flt_820BA5F4 3.0} -- the DWARF's KF_TRAFFIC_AVOIDANCE_IMPACT_TIME_MAX,
//       _IMPACT_TIME_SCORE_FACTOR, _PASSING_MAX_DISTANCE and _HEIGHT_SKIP (PS3 4, 10, 10, 3)
//   kfVehicle_Avoidance_Constants (+0x72790) = {flt_820BA5E4 10.0, flt_82F2FE90 50.0, 0, 0} --
//       KF_AVOID_OFFCOURSE_SCORE_FACTOR and KF_AVOID_MAX_OVERALL_RISK (PS3 10, 50)
// --------------------------------------------------------------------------------------------
VecFloat TrafficEntityModule::GetAvoidPassImpactTimeMax() const
{
    return kfVehicle_AvoidancePassingFactor_Constants[0];
}

VecFloat TrafficEntityModule::GetAvoidPassImpactTimeScoreFactor() const
{
    return kfVehicle_AvoidancePassingFactor_Constants[1];
}

VecFloat TrafficEntityModule::GetAvoidPassMaxDistance() const
{
    return kfVehicle_AvoidancePassingFactor_Constants[2];
}

VecFloat TrafficEntityModule::GetAvoidPassHeightSkip() const
{
    return kfVehicle_AvoidancePassingFactor_Constants[3];
}

VecFloat TrafficEntityModule::GetAvoidOffcourseScoreFactor() const
{
    return kfVehicle_Avoidance_Constants[0];
}

VecFloat TrafficEntityModule::GetAvoidMaxOverallRisk() const
{
    return kfVehicle_Avoidance_Constants[1];
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::HideAllTraffic  @ 0x8273F418  (DWARF h:1905; crash parity FX-TRAFFICLIGHTS, 2026-09-25)
//
// Caller: HandleExternalRequests' arm 75, the online car select starting. While mbTrafficIsHidden is up the
// traffic renders nothing (RenderTrafficVehicles' entry gate), never turns physical and is never solid (the
// collidable caching); UnhideAllTraffic lowers it.
//   0x8273F424..0x8273F448  lbz +0x725E8 (mbTrafficIsHidden) ; bne -> return ; stb 1
//   0x8273F44C..0x8273F480  a STACK copy, ten 64-bit words: this+8*(0x5078+i) (mPhysicalVehicles, soa+240) AND
//                           this+8*(0x505A+i) (mAliveVehicles, soa+0) -- ClearupCrashedTraffic's snapshot, so a
//                           removal mid-walk never hides the next car
//   0x8273F484..0x8273F9CC  every set bit, through the inlined FastBitArray<600> iterator and its
//                           CgsFastBitArray.h tripwires: RemoveVehicle(i) (0x8272E370)
// Only the PHYSICAL cars are removed: every other alive car keeps its param and comes back with the traffic.
// ----------------------------------------------------------------------------
void TrafficEntityModule::HideAllTraffic()
{
    if (mbTrafficIsHidden)
    {
        return;
    }

    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> lVehicles_Alive_And_Physical;
    CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;

    mbTrafficIsHidden = true;

    lVehicles_Alive_And_Physical.SetAnd(mVehicleSoaData.mPhysicalVehicles, mVehicleSoaData.mAliveVehicles);
    for (lItVehicle = lVehicles_Alive_And_Physical.Begin();
         lItVehicle != lVehicles_Alive_And_Physical.End();
         ++lItVehicle)
    {
        u32 luVehicle = lItVehicle.GetIndex();
        RemoveVehicle(luVehicle);
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UnhideAllTraffic  @ 0x8274A500  (DWARF h:1908; crash parity FX-TRAFFICLIGHTS, 2026-09-25)
//
// Caller: HandleExternalRequests' arm 77, the online car select ending.
//   0x8274A510..0x8274A520  lbz +0x725E8 (mbTrafficIsHidden) ; beq -> return
//   0x8274A524..0x8274A534  lwzx +0x713F0 (meLocalPlayerIndex) ; cmpwi -1 ; beq -> skip the clear
//   0x8274A538..0x8274A558  KillAllTrafficInCylinder(mLocalPlayerPosition (lvx128 +0x713D0), 150.0f flt_820BA5A4,
//                           1000.0f flt_820BA604, false) -- no hidden car reappears on top of the player
//   0x8274A55C..0x8274A560  stb 0 -> mbTrafficIsHidden
// ----------------------------------------------------------------------------
void TrafficEntityModule::UnhideAllTraffic()
{
    if (!mbTrafficIsHidden)
    {
        return;
    }
    KillAllTrafficNearPlayer();   // DWARF: inlined here
    mbTrafficIsHidden = false;
}

// ============================================================================================
// DEBUG_ValidateEmDriverControls @0x82708FF8 (816 B). DWARF BrnTrafficEntityModule.h:1926 (`void
// DEBUG_ValidateEmDriverControls(BrnTrafficDriverControls &, const char *)`, the unit's definition
// takes `const BrnTrafficDriverControls & lDriverControls, const char * lpszWhosFault`, its four
// StrStream blocks on cpp :17833..:17836). Four NaN tests, one per control float in ARTIST's order
// mfGas (+4), mfBrake (+8), mfSteering (+0x10), mfHandBrake (+0xC): each `lvlx / vspltw / vcmpeqfp.`
// is IsValid(VecFloat(x)) (rw::math::vpu::IsValid, scalar_operation_inline.h:180). A failing test
// streams "Traffic Driver controls is invalid [<name>]: ", the caller's tag (the stream substitutes
// "<NULLSTRING>" for a null) and " contact Andre", with the baked lines 18048..18051.
// ============================================================================================
void TrafficEntityModule::DEBUG_ValidateEmDriverControls(
        const BrnPhysics::Vehicle::BrnTrafficDriverControls& lDriverControls,
        const char* lpszWhosFault )
{
    CGS_ASSERT_STREAM_AT( rw::math::vpu::IsValid( VecFloat( lDriverControls.mfGas ) ),
                          "Traffic Driver controls is invalid [mfGas]: " << lpszWhosFault << " contact Andre",
                          KAC_ARTIST_ASSERT_SOURCE, 18048 );
    CGS_ASSERT_STREAM_AT( rw::math::vpu::IsValid( VecFloat( lDriverControls.mfBrake ) ),
                          "Traffic Driver controls is invalid [mfBrake]: " << lpszWhosFault << " contact Andre",
                          KAC_ARTIST_ASSERT_SOURCE, 18049 );
    CGS_ASSERT_STREAM_AT( rw::math::vpu::IsValid( VecFloat( lDriverControls.mfSteering ) ),
                          "Traffic Driver controls is invalid [mfSteering]: " << lpszWhosFault << " contact Andre",
                          KAC_ARTIST_ASSERT_SOURCE, 18050 );
    CGS_ASSERT_STREAM_AT( rw::math::vpu::IsValid( VecFloat( lDriverControls.mfHandBrake ) ),
                          "Traffic Driver controls is invalid [mfHandbrake]: " << lpszWhosFault << " contact Andre",
                          KAC_ARTIST_ASSERT_SOURCE, 18051 );
}

}

#undef CGS_ARTIST_TRAFFIC_ENTITY_FILE
#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNTRAFFICSTATICPARAM_H
#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H
#undef CGS_ARTIST_FILE_BRNTRAFFICSECTION_H
#undef CGS_ARTIST_FILE_BURNOUTCONSTANTS_H
#undef CGS_ARTIST_FILE_CGSENTITYID_H
#undef CGS_ARTIST_FILE_BRNTRAFFICVEHICLE_H
#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP
