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
static const char KAC_ARTIST_ASSERT_HEADER[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficToRaceCarInterface.h";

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

    // Vehicle / param pool accessors. The three vehicle pools are one array (maVehicles)
    // addressed with three base element indices at a 128-byte stride: 85 / 485 / 684, which
    // differ by exactly 400 and 199. See BrnTrafficConstants.h for the derivation.

    // (GetVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStandardVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // (GetStaticVehicle(u32 luIndex) is header-inline: BrnTrafficEntityModule.h.)

    // @ 0x82707AA0 -- `((liIndex + 684) << 7) + this`; 684 == 485 + KU_MAX_STATIC_TRAFFIC.
    // The asm asserts the index in range via the streamed "Out of range trailer vehicle"
    // message; with KU_MAX_TRAILER_TRAFFIC == 1 that is `liIndex == 0`.
    Vehicle* TrafficEntityModule::GetTrailerVehicle(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(static_cast<u32>(liIndex) < KU_MAX_TRAILER_TRAFFIC,
                            "Out of range trailer vehicle: " << static_cast<u32>(liIndex),
                            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2451);
        return &maVehicles[KU_TRAILER_TRAFFIC_OFFSET + static_cast<u32>(liIndex)];
    }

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

    // DWARF BrnTrafficUnity.cpp:15022. No standalone ARTIST symbol: every caller inlines the
    // bounds assert plus the `8 * (luParam + 27856) + this` index (== &maParamListNodes[luParam]).
    ParamListNode* TrafficEntityModule::GetParamListNode(u32 luParam)
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        return &maParamListNodes[luParam];
    }

    // DWARF :1602 (BrnTrafficUnity.cpp:18527, .cpp 9146). Every X360 caller inlines it to the
    // list node's muPrevParam.
    u32 TrafficEntityModule::GetParamBehind(u32 luParam) const
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        return maParamListNodes[luParam].muPrevParam;
    }

    // (GetVehicleTransform(u32 luIndex) const is header-inline: BrnTrafficEntityModule.h.)

    // =========================================================================================
    // State / flag book-keeping.
    // =========================================================================================

    // @ 0x82707560 -- meState @ +0x300 must be E_STATE_RUNNING; returns
    // meRunningState @ +0x308 == E_RUNNINGSTATE_PAUSED (1).
    bool TrafficEntityModule::IsPaused()
    {
        CGS_ASSERT_AT(meState == E_STATE_RUNNING,
            "meState == E_STATE_RUNNING", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2132 /* ARTIST 0x82707588 */);

        return meRunningState == E_RUNNINGSTATE_PAUSED;
    }

    // @ 0x827075C8 --
    //   lfsx f13, r3, 0x7237C  ; if ( *(this + 467836) <= 0.0099999998 ) -> false
    //   lbzx r11, r3, 0x717E7  ; ...else gated on the bool at +464871
    //   lbzx r10, r3, 0x7286A  ; if ( *(this + 469098) ) return true
    //
    // The three offsets resolve as:
    //   * 0x717E7 == mbAllowDivergentBehaviour (:726), last of the eleven consecutive bools
    //     starting at mbPlayingShowtimeMode @0x717DD.
    //   * 0x7237C == mfCrashSliderFinalValue (:766), anchored by UpdateCrashSlider @0x82715A18:
    //     it writes :763/:764/:765 at +467824/+467828/+467832 (100.0 / 0.0 / 10.0), then makes
    //     +467836 its final store, the 0..1 normalisation of +467824. The showtime timers
    //     :772/:773/:775 sit 308 bytes higher at 468144/468148/468156, so this is not a timer.
    //   * 0x7286A == mbDEBUGTestSympCrash (:858), anchored by Prepare @0x8274A578 storing
    //     mpaDEBUGVehicleFuzzyLogic at +469100 and its count at +469104, which puts :865/:866 at
    //     469108/469109 (the byte NeedToTakeActionAgainstJunctionFUP @0x82707FD0 reads). That
    //     places the four-bool run :855/:856/:858/:860 at 469096..469099, with
    //     CalculateAndSetSteeringUsingAvoidance @0x8273D258 reading 0x72869 as its middle.
    bool TrafficEntityModule::ShouldBeHollywoodAction()
    {
        bool lbResult = !(mfCrashSliderFinalValue <= KF_CRASHSLIDER_HOLLYWOOD_ACTION_THRESHOLD) && mbAllowDivergentBehaviour; // 0x820BA5D4
        if (!mbDEBUGTestSympCrash && !lbResult)
            return false;
        return true;
    }

    // @ 0x82707FD0 -- forced flag @ +0x72875 (mbDEBUGOverrideJunctionFUP, :866); else if
    // mbAllowDivergentBehaviour @ +0x717E7 is set, true when the junction-FUP score
    // @ +0x725E0 (mfJunctionFUP, :785) >= 65.0 (flt_820BA290).
    bool TrafficEntityModule::NeedToTakeActionAgainstJunctionFUP()
    {
        if (mbDEBUGOverrideJunctionFUP)
            return true;
        // ARTIST 0x82707FFC: the not-allowed exit comes first (bne over li r3,0; blr).
        if (!mbAllowDivergentBehaviour)
            return false;
        return mfJunctionFUP >= KF_JUNCTION_FUP_SCORE_NEEDS_ACTION;
    }

    // DWARF h:1881, the online threshold (0x820BA294).
    bool TrafficEntityModule::NeedToTakeActionAgainstOnlineJunctionFUP() const
    {
        if (mbDEBUGOverrideJunctionFUP)
            return true;

        return mfJunctionFUP >= KF_JUNCTION_FUP_ONLINE_SCORE_NEEDS_ACTION;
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

    // ARTIST 0x8272DA80. Collect a record frame or publish playback readiness.
    void TrafficEntityModule::UpdateSerialiser()
    {
        mTrafficEntitySerialiser.Lock();

        if (mTrafficEntitySerialiser.IsRecording())
        {
            mTrafficEntitySerialiser.GetStaticLayout()->Clear();

            if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID && maaRaceCarHulls[meLocalPlayerIndex].GetLength() != 0)
            {
                mTrafficEntitySerialiser.GetStaticLayout()->muLocalPlayerHull = maaRaceCarHulls[meLocalPlayerIndex].GetItem(0);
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
        CGS_STATIC_ASSERT((offsetof(TrafficPhysicsInfo, muOwningVehicleIndex) == 4106),
                      "muOwningVehicleIndex @ +0x100A (TrafficPhysicsInfo::Construct sth)");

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
}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wQ7_01.cpp (wave Q7) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wQ7_01.cpp -- the traffic side of "a smashed traffic light changes
// the traffic system".
//
//   * TrafficEntityModule::HandlePropModuleRequests @0x82720A90 (118 insns)  REAL
//   * TrafficEntityModule::PrePhysicsUpdate         @0x8274C690 (120 insns)  PARTIAL
//
// The chain: the prop module's ChangePropState / SendTrafficLightRestoreEvents fill the two
// PropToTrafficInterface rings, WorldModule::BridgePropModuleToTrafficModule_PrePhysics
// @0x827AEA70 carries them into InputBuffer_PrePhysics, PrePhysicsUpdate calls
// HandlePropModuleRequests, and TrafficLightManager::TrafficLightGot{Smashed,Restored} set
// TrafficLightRuntimeState::mxStateBits bit 0x80.
//
// OPEN PARK: the VISIBLE consumer of bit 0x80 has no body anywhere in the tree.
// TrafficLightManager::RenderLightsForHull @0x8275DBF0 and
// ::RenderAllLightsToBeInStateForHull @0x8275DE50 skip RenderCoronasForInstance for a smashed
// light; both are driven by RenderTrafficLightCoronas @0x8271EC80. None of the three is
// reconstructed, so on this build a knock-down is provable in the log only. Do not promise a
// dark traffic light.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wQ7_02.cpp (wave Q7) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wQ7_02.cpp -- the traffic module's prepare and resource ladders.
//
//   * TrafficEntityModule::FindVehicleTypeAttribKey_EXPENSIVE @0x8273F0B8  COMPLETE
//   * TrafficEntityModule::LoadData @0x82746A88 (465 insns)  gate-free
//   * TrafficEntityModule::Prepare  @0x8274A578 (252 insns)  PARTIAL, one gate left
//
// Prepare stages 0, 1, 2, 3 and 5 are real, with the console's fall-through chaining and the
// default assert. Only stage 4's debug-UI half is gated, and it is the one LogMissingLeg_Q7Stage call
// site in the file. LoadData runs the whole ladder: LoadTrafficLanes, bind mpData and publish
// the streamer catalogue, GetVehicleList, N x LoadVehicle ATTRIBS, N x LoadVehicle PHYSICS,
// bind maTrafficVehiclePhysicsSpecs, done.
//
// BOOT RISK: Prepare is a resumable multi-frame ladder that returns false until each reply
// lands, so if a reply never arrives on this route the world Prepare ladder stalls at the
// traffic stage and the game never finishes loading. The revert is per-leg: restore a
// LogMissingLeg_Q7Stage call in whichever stage stalls.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_01.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_01.cpp -- the traffic spawn legs.
//
// The console reaches a parked car through one chain, from the module's state machine to a
// transform written into maVehicleTransforms:
//
//   Construct @0x82740220 -> ResetEventData @0x827088B8 -> Reset @0x8272CDA0
//                                            -> EnterStartingUpState @0x82708038
//   PostPhysicsUpdate @0x8274E6D0, state E_STATE_STARTING_UP
//     E_STARTINGUPSTATE_POPULATING
//       RecalculateActiveHulls @0x8274C870        -> the NEW hull set
//       SpawnNewTraffic        @0x82748A40        -> per new hull
//         FillNewHull          @0x82743600        -> per StaticTrafficVehicle record
//           PickVehicleToSpawn @0x827235F8        -> a vehicle TYPE from the flow type
//           StaticVehicles_Generate @0x82722680   -> pop a free StaticTrafficParam slot
//       StaticVehicles_CreateNewVehicles @0x827229F0
//         Vehicle::InitialiseAsStatic @0x827567F0
//         SetVehicleTransform  @0x827142B8        -> the car now has a place in the world
//     E_STARTINGUPSTATE_WAITING_FOR_STREAMING
//       EnterRunningState      @0x827080E8
//
// That ladder runs once, on the POPULATING frame. In steady state PostPhysicsUpdate's RUNNING
// arm dispatches to UpdateDecisionFrame @0x8274E508 or UpdateNonDecisionFrame @0x8274C1A8
// (both in _wT1_06.cpp), and UpdateDecisionFrame re-runs RecalculateActiveHulls,
// SpawnNewTraffic and the StaticVehicles_* updates bodied here.
//
// Every function on the STARTING_UP chain is bodied here. A leg that reaches code or data this
// tree cannot recover is a NAMED one-shot gate, never an invented body or a silent omission.
//
// TWO KNOBS THE REFERENCE GETS WRONG OR HIDES:
//   * mbDEBUGTurnTrafficOff ships FALSE, not the reference's true. Construct @0x82740220 stores
//     zero at 0x82740D2C (`stbx r30`, r30 == 0, offset 0x7287E), in a run whose neighbours pin
//     the offset with no slack. Ship traffic is on by default.
//   * mfTrafficAmountScale gates the PARKED half too: FillNewHull's first act is
//     `if (mfTrafficAmountScale == 0.0f) return;` @0x82743634. The chain is Construct's
//     mfBaseDensityScale = 1.0f, ResetEventData copying it into mfGameModeDensityScale, and
//     UpdateDensity copying that into mfTrafficAmountScale every frame, so a default-
//     constructed module runs at density 1.0. Never suppress a spawn half by zeroing the
//     density: it also gates the WAITING_FOR_PLAYER and POPULATING early-outs.
//
// Layout is host-native throughout: no member is reached by an X360 byte offset, and the
// console displacements in the comments only attest which member a line resolves to.
// ============================================================================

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

// ----------------------------------------------------------------------------
// TrafficEntityModule::IsDecisionFrame  @ 0x827074E0
//
//   meState == E_STATE_STARTING_UP (0)  -> TRUE unconditionally
//   otherwise assert(meState == E_STATE_RUNNING)   ; header baked line 2113
//   return mbDecisionFrame                          ; lbzx +463861
//
// The starting-up short-circuit is why every leg of the POPULATING arm can assert
// IsDecisionFrame() and still run on the very first frame after Reset.
// ----------------------------------------------------------------------------
bool TrafficEntityModule::IsDecisionFrame()
{
    // ARTIST 0x827074FC branches to the starting-up `return true` placed last.
    if (meState != E_STATE_STARTING_UP)
    {
        CGS_ASSERT_AT(meState == E_STATE_RUNNING, "meState == E_STATE_RUNNING", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2113);
        return mbDecisionFrame;
    }

    return true;
}

// ============================================================================
// SECTION 2 -- the console-inlined lookups the spawn ladder uses.
// ============================================================================

// ----------------------------------------------------------------------------
// TrafficEntityModule::GetHullRuntime  @ 0x8271D9D0   (header baked lines 2267 / 2270)
//   assert(luHull < mpData->muNumHulls);
//   luRuntime = mauHullRuntimeDataIndices[luHull];
//   assert(luRuntime != KU_INVALID_HULL_RUNTIME);
//   return &maHullRuntimeData[luRuntime];      ; 1176 * luRuntime + this + 257216
// ----------------------------------------------------------------------------
HullRuntime* TrafficEntityModule::GetHullRuntime(u32 luHull)
{
    CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
        BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2246);

    const u8 luHullRuntime = mauHullRuntimeDataIndices[luHull];
    CGS_ASSERT_AT(luHullRuntime != KU_INVALID_HULL_RUNTIME, "luHullRuntime != KU_INVALID_HULL_RUNTIME",
        BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2249);

    return &maHullRuntimeData[luHullRuntime];
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::GetHullRuntimeSafe  @ 0x8271DA70   (header baked line 2288)
// Same lookup, but an unallocated slot yields NULL instead of firing the assert.
// ----------------------------------------------------------------------------
HullRuntime* TrafficEntityModule::GetHullRuntimeSafe(u32 luHull)
{
    CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
        BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2288);

    const u8 luHullRuntime = mauHullRuntimeDataIndices[luHull];
    if (luHullRuntime == KU_INVALID_HULL_RUNTIME)
    {
        return 0;
    }
    return &maHullRuntimeData[luHullRuntime];
}

// The const overloads (DWARF :2270 / :2274). Same lookup.
const HullRuntime* TrafficEntityModule::GetHullRuntime(u32 luHull) const
{
    CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
        BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2267);

    const u8 luHullRuntime = mauHullRuntimeDataIndices[luHull];
    CGS_ASSERT_AT(luHullRuntime != KU_INVALID_HULL_RUNTIME, "luHullRuntime != KU_INVALID_HULL_RUNTIME",
        BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2270);

    return &maHullRuntimeData[luHullRuntime];
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::SetVehicleTransform  @ 0x827142B8   (header baked line 2491, .cpp 2492)
//
//   assert(luIndex < KU_MAX_TOTAL_TRAFFIC);
//   assert(RwMath::IsValid(lTransform));
//   maVehicleTransforms[luIndex] = lTransform;      ; (luIndex + 0x7B2) << 6, four stvx128
//
// The console spells IsValid as a per-lane `vcmpeqfp` self-equality cascade over the x/y/z
// lanes of all four rows, ANDed together, which is what rw::math::vpu::IsValid(Matrix44Affine)
// reduces to. 0x7B2 * 64 == 126080 is the end of maVehicleAxles (87680 + 600*64), so the
// transform array immediately follows it.
// ----------------------------------------------------------------------------
void TrafficEntityModule::SetVehicleTransform(u32 luIndex, const Matrix44Affine& lTransform)
{
    CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2491);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2492);

    maVehicleTransforms[luIndex] = lTransform;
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

    const u8 luRoll = static_cast<u8>(mRand.RandomUInt());

    u32  luEntry = 0;
    bool lbFound = false;
    for (luEntry = 0; luEntry < lpFlowType->muNumVehicleTypes; ++luEntry)
    {
        if (luRoll <= lpFlowType->mpauCumulativeProb[luEntry])
        {
            lbFound = true;
            break;
        }
    }

    if (!lbFound)
    {
        // TWO DISTINCT CONSOLE FALLBACKS, do not collapse them. This one (LABEL_12, assert
        // .cpp 9209) returns a LITERAL zero at 0x82723A38 and never touches the type-id table.
        // The `mpauVehicleTypeIds[0]` fallback is the other path, the not-acceptable tail at
        // 0x827238CC. Returning it here would dereference a table the console avoids: LABEL_12
        // is reached exactly when muNumVehicleTypes == 0 and the array may be empty.
        CGS_FAIL("Invalid flow type");
        return 0;
    }

    const u8 luVehicleType = static_cast<u8>(lpFlowType->mpauVehicleTypeIds[luEntry]);
    const VehicleTypeData* lpType = &mpData->mpaVehicleTypes[luVehicleType];

    bool lbAcceptable = true;

    if (lpType->muVehicleClass == E_VEHICLECLASS_BUS
        || lpType->muVehicleClass == E_VEHICLECLASS_BIGRIG)
    {
        const u32 luBigVehicleRoll = (mRand.RandomUInt() % KU_PERCENTAGE_ROLL_MODULUS) + 1u;
        if (static_cast<s32>(luBigVehicleRoll) > miBigVehicleAmount)
        {
            lbAcceptable = false;
        }
    }

    if (mbPlayingShowtimeMode)
    {
        // ARTIST 827238A0..827238B0 accepts unequal IDs, rejecting only TUSRV01.
        // This assignment also overrides the normal big-vehicle roll, as on ARTIST.
        lbAcceptable = (mpData->mpaVehicleAssets[lpType->muAssetId].GetVehicleId()
                        != KU_SHOWTIME_EXCLUDED_VEHICLE_ASSET_ID);
    }

    if (lbAcceptable)
    {
        return luVehicleType;
    }
    return static_cast<u8>(lpFlowType->mpauVehicleTypeIds[0]);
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
// TrafficEntityModule::FindFirstParamOnSection  (DWARF .cpp:9097, local lpHullRuntime :9099). ARTIST keeps no copy:
// SpawnNewTraffic inlines it (0x82748D48..0x82748D60).
// ----------------------------------------------------------------------------
u32 TrafficEntityModule::FindFirstParamOnSection(u32 luHull, u32 luSection) const
{
    const HullRuntime* lpHullRuntime = GetHullRuntime(luHull);
    return lpHullRuntime->GetFirstParamInSection(luSection);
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
                const f32 lfNextParamDistAlong = lpSection->CalcDistanceAlongSection(
                                                     lpNextParam->GetParamAlong(), lpNextParam->muCurrentSegment,
                                                     lpHull->GetRungLengthsForSection(luSection))
                                                 - lpNextParam->mfBackDist;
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

// ============================================================================
// SECTION 7 -- the active-hull set.
// ============================================================================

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

    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars =
        lpInput->GetActiveRaceCarOutputInterface();

    if (mbAllowDivergentBehaviour)
    {
        if (lpActiveRaceCars->IsPlayerCarActive())
        {
            const EActiveRaceCarIndex lePlayerCar = lpActiveRaceCars->GetPlayerActiveRaceCarIndex();

            // 0x82721508..0x82721550: eight Clear()s, one per active-race-car slot, with
            // the enum-walk assert the console bakes from BurnoutConstants.h:39. The
            // stride is 0x18 == sizeof(Array<u16,9>) and the base is the count word.
            for (s32 liRaceCar = 0; liRaceCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liRaceCar)
            {
                maaRaceCarHulls[liRaceCar].Clear();
                CGS_ASSERT_AT(liRaceCar + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_BURNOUTCONSTANTS_H, 39);
            }

            // The sim-box centre, console default (0x82721590): the player car's world
            // position, `GetRaceCarState(lePlay)->mTransform.wAxis` (asm `addi r11, state,
            // 0x1F0 ; lvx128 v126, r11, 0x30`, where 0x1F0 is RaceCarState::mTransform and
            // +0x30 its translation row). ARTIST 0x8227D690 also checks that the state is active.
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface::RaceCarState*
                lpPlayerState = lpActiveRaceCars->GetRaceCarState(lePlayerCar);
            Vector3 lSimCentre = lpPlayerState->mTransform.wAxis;

            // ARTIST 0x82721554..0x827215A8: the camera's current-state 0x4000 flag selects
            // its position instead of the player position. DecFIGS UpdateRaceCarHulls tests
            // the same CameraState word/bit; the named flag is E_FLAG_IS_PICTURE_PARADISE.
            if (mCameraLastFrame.GetState().IsFlagSet(
                    BrnDirector::Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE))
            {
                lSimCentre = mCameraLastFrame.GetTransform().Pos();
            }

            // ARTIST 0x827215A8..0x827215CC: if the component exists and its byte +0x34 is
            // enabled, it overrides either selected centre with mCameraLastFrame's position.
            // This is the original "Use camera position" row's runtime consumer.
            if (mpDebugComponent != 0 && mpDebugComponent->UseCameraPosition())
            {
                lSimCentre = mCameraLastFrame.GetTransform().Pos();
            }

            // The box half-extent, 0x827215CC..0x82721604: mfTrafficSimRadius through the
            // SDK's VecFloat -> Vector3 lane shuffle (w zeroed, y restored). Construct
            // seeds the member as a splat of 195.0f, so every lane the shuffle can select
            // is 195.0f, and only lanes 0 and 2 reach the Pvs. Written as the Vector3 it
            // produces rather than transcribed as VMX.
            Vector3 lHalfExtent;
            lHalfExtent.mV.x = mfTrafficSimRadius.mV.x;
            lHalfExtent.mV.y = mfTrafficSimRadius.mV.y;
            lHalfExtent.mV.z = mfTrafficSimRadius.mV.z;
            lHalfExtent.mV.w = 0.0f;

            Vector3 lBoxMin;                        // vsubfp128 v125, v126, v127
            lBoxMin.mV.x = lSimCentre.mV.x - lHalfExtent.mV.x;
            lBoxMin.mV.y = lSimCentre.mV.y - lHalfExtent.mV.y;
            lBoxMin.mV.z = lSimCentre.mV.z - lHalfExtent.mV.z;
            lBoxMin.mV.w = 0.0f;

            Vector3 lBoxMax;                        // vaddfp128 v127, v126, v127
            lBoxMax.mV.x = lSimCentre.mV.x + lHalfExtent.mV.x;
            lBoxMax.mV.y = lSimCentre.mV.y + lHalfExtent.mV.y;
            lBoxMax.mV.z = lSimCentre.mV.z + lHalfExtent.mV.z;
            lBoxMax.mV.w = 0.0f;

            // ---- corner -> grid coordinates -------------------------------------------
            // Each corner goes through TrafficData::operator-> then `lwz r3, 8(r3)`, i.e.
            // mpData->mpPvs (TrafficData +0x08, static_asserted in
            // BrnTrafficDataResourceType.h).
            const Pvs* lpPvs = mpData->mpPvs;

            s32 liMinX = 0;
            s32 liMinZ = 0;
            lpPvs->GetHullIndexForPoint(lBoxMin, liMinX, liMinZ);

            s32 liMaxX = 0;
            s32 liMaxZ = 0;
            lpPvs->GetHullIndexForPoint(lBoxMax, liMaxX, liMaxZ);

            // ---- walk the rectangle ---------------------------------------------------
            // Outer loop X (r29, 0x827216F4), inner loop Z (r31, 0x827216E8) -- that
            // order is the asm's, and it decides the order FillNewHull later visits hulls
            // in. Both bounds are INCLUSIVE (`ble`), and both loops are entered only when
            // min <= max (`bgt` skips), which is why an empty box produces no hulls
            // rather than wrapping.
            for (s32 liCellX = liMinX; liCellX <= liMaxX; ++liCellX)
            {
                for (s32 liCellZ = liMinZ; liCellZ <= liMaxZ; ++liCellZ)
                {
                    const u16 luHull =
                        static_cast<u16>(lpPvs->GetHullIndexForIndices(liCellX, liCellZ));
                    maaRaceCarHulls[lePlayerCar].Append(luHull);
                }
            }

            if (!mbInOfflineCarSelect)
            {
                // 0x82721700..0x827217FC. The console builds the message with the count
                // appended ("We ended up with too many hulls turned on: %u"); the budget
                // literal is `cmplwi r11, 4 ; ble ->`, i.e. the assert fires above FOUR
                // even though the array holds KU_MAX_ACTIVE_HULLS_PER_RACECAR (9).
                CGS_ASSERT(maaRaceCarHulls[lePlayerCar].GetLength() <= 4u,
                           "We ended up with too many hulls turned on");
            }
        }
    }
    else
    {
        // 0x82721870..0x82721B00 -- the ONLINE arm (crash parity FX-NETCRASH, 2026-09-25). Online the
        // box is NOT computed locally: every client replays the same hull changes on the same
        // decision frame (PredictHullChanges' own prediction, HandleIncomingNetworkData's remote
        // ones), so all of them turn the same hulls on at once.
        //   for each maPredictedHullChanges[i] (GetLength re-read every pass, CgsArray.h:336):
        //     (u16)(frame - muUpdateCount) < 0x7FFF   `subf ; clrlwi 16 ; subfc 0x7FFF ; subfe`
        //       frame == muUpdateCount -> maaRaceCarHulls[arc].Clear() (stwx 0), Append(hull),
        //                                 Append each hull of mpData->mpPvs->GetHullPvs(hull),
        //                                 EraseFast(i), examine slot i again (`addi -1 ; addi +1`)
        //       else                    -> ++i (not due yet)
        //     else (a HISTORICAL change: its frame has passed)
        //       assert(frame != muUpdateCount) (.cpp 7650, unreachable here), then when
        //       gxMessageFilterFlags & 1 print "HULL SYNC DIVERGENCE: hit historical prediction\n",
        //       DEBUGDumpHullPredictions(), mbHullSyncDivergence = true (stbx +0x725EC),
        //       EraseFast(i), examine slot i again
        for (u32 luInfoIndex = 0; luInfoIndex < maPredictedHullChanges.GetLength();)
        {
            if (static_cast<u16>(maPredictedHullChanges[luInfoIndex].muUpdateFrame - muUpdateCount) < 0x7FFFu)
            {
                if (maPredictedHullChanges[luInfoIndex].muUpdateFrame == muUpdateCount)
                {
                    const EActiveRaceCarIndex leRaceCar = maPredictedHullChanges[luInfoIndex].meActiveRaceCarIndex;
                    const u16 luNewHull = maPredictedHullChanges[luInfoIndex].muNewActiveHull;

                    maaRaceCarHulls[leRaceCar].Clear();
                    maaRaceCarHulls[leRaceCar].Append(luNewHull);

                    const CgsContainers::Set<u16, 8>& lrHullPvs = mpData->mpPvs->GetHullPvs(luNewHull);
                    for (u32 luPvsHull = 0; luPvsHull < lrHullPvs.GetLength(); ++luPvsHull)
                    {
                        maaRaceCarHulls[leRaceCar].Append(lrHullPvs[luPvsHull]);
                    }

                    maPredictedHullChanges.EraseFast(luInfoIndex);
                }
                else
                {
                    ++luInfoIndex;
                }
            }
            else
            {
                CGS_ASSERT(maPredictedHullChanges[luInfoIndex].muUpdateFrame != muUpdateCount,
                           "maPredictedHullChanges[luInfoIndex].muUpdateFrame != muUpdateCount");   // .cpp 7650
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "HULL SYNC DIVERGENCE: hit historical prediction\n";
                }
                DEBUGDumpHullPredictions();
                mbHullSyncDivergence = true;
                maPredictedHullChanges.EraseFast(luInfoIndex);
            }
        }
    }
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

namespace
{
    // UpdateEventStarts' online grid clear (0x82743D40 / 0x82743D44): KillAllTrafficInCylinder's radius
    // f1 = flt_820BA5E8 == 30.0f (0x41F00000) and height f2 = flt_820BA5E4 == 10.0f (0x41200000), x360rd.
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
void TrafficEntityModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();

    // ---- the vectorised tuning members, DWARF :799..:821 ---------------------------------
    // 0x8274028C..0x8274078C, one 16-byte store per member at this + 0x725F0 + 0x10*n. Every
    // source float was recovered from .rdata (0x820BA23C+); the two runtime-computed ones are
    // marked at their line. :816 mfVehicleRollFilterTime and :817 mTweakValues are NOT part of
    // this run: the console leaves the first to UpdateTimers and hands the second to
    // FuzzyBehaviourLogic::Construct (LANDED below -- it seeds all 21 mega-tweek constants).
    SetTuningSplat(KF_TWO_PI,                            6.2831855f);      // 0x725F0 flt_820BA250
    SetTuningSplat(KF_MAX_FLOAT,                         rw::math::fpu::MAX_FLOAT);         // 0x72600 flt_820BA23C
    SetTuningSplat(KF_APPROX_LANE_WIDTH,                 KF_APPROX_LANE_WIDTH_lhs);            // 0x72610 flt_820BA580
    SetTuningSplat(KF_MAX_DIST_ACROSS_LANE,              KF_MAX_DIST_ACROSS_LANE_lhs);     // 0x72620 flt_820BA4D0
    SetTuningSplat(KF_VEHICLE_STOPLINE_SIDE_SPACE,       KF_VEHICLE_STOPLINE_SIDE_SPACE_lhs);     // 0x72630 flt_820BA540
    SetTuningSplat(KF_VEHICLE_STOPLINE_SIDE_VARIATION,   KF_VEHICLE_STOPLINE_SIDE_VARIATION_lhs);           // 0x72640 flt_820BA544
    SetTuningSplat(KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE, KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE_lhs);     // 0x72650 flt_820BA554

    // 0x72660, the one lane-wise Vector4 of the run (var_1E0 assembled at 0x82740370..0x827403B4).
    SetTuningLanes(kfVehicle_OptimalDistFromTarget_SpeedBalanceFactor_DirectionDampingFactor_MinDistToMove,
                   KF_VEHICLE_OPTIMAL_DISTANCE_FROM_TARGET_lhs, KF_VEHICLE_SPEED_BALANCE_FACTOR_lhs,
                   KF_VEHICLE_DIRECTION_DAMPING_FACTOR_lhs, KF_VEHICLE_MIN_DISTANCE_TO_MOVE_lhs);

    SetTuningSplat(KF_VEHICLE_MAX_STEERING_DELTA,        KF_VEHICLE_MAX_STEERING_DELTA_lhs);          // 0x72670 flt_820BA524

    // 0x72680: XMVectorSin(splat(flt_820BA528 == 25.0f) * splat(flt_820BA244 == KF_DEG_TO_RAD)).
    SetTuningSplat(KF_VEHICLE_SIN_MAX_STEERING_ANGLE,
                   std::sin(rw::math::fpu::DegToRad(KF_VEHICLE_MAX_STEERING_ANGLE_lhs)));

    // 0x72690: ARTIST reads flt_8300CB58 (DWARF BrnTrafficTweakConstants.h:151).
    SetTuningSplat(KF_VEHICLE_RECIP_ROLL_SPEED_MIN,      KF_VEHICLE_RECIP_ROLL_SPEED_MIN_lhs);

    SetTuningSplat(KF_VEHICLE_ROLL_FACTOR,               KF_VEHICLE_ROLL_FACTOR_lhs);           // 0x726A0 flt_8200D530
    SetTuningSplat(KF_VEHICLE_PITCH_RECIP_MAX_DECEL,     KF_VEHICLE_PITCH_RECIP_MAX_DECEL_lhs);            // 0x726B0 flt_82004744
    SetTuningSplat(KF_VEHICLE_PITCH_DAMPING_FACTOR,      KF_VEHICLE_PITCH_DAMPING_FACTOR_lhs);     // 0x726C0 flt_820BA57C
    SetTuningSplat(KF_VEHICLE_PITCH_SCALE,               KF_VEHICLE_PITCH_SCALE_lhs);    // 0x726D0 flt_820047C8

    // The four cones, {cos(half-angle), length, recip-Y-scale, w}. The console builds each with
    // a read-modify-write of the member's own lanes, so the lanes it never stores (W) keep
    // whatever the record held; they are written as 0.0f here. Angles: dbl_8200D500 == 10
    // degrees, dbl_820BFBF0 == 20 degrees, both in radians.
    SetTuningLanes(kfParamSympatheticCone_CosAngle_Length_RecipYScale_W,
                   rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_SPONTANEOUS_CONE_HALF_ANGLE_lhs)), KF_SPONTANEOUS_CONE_DEPTH_lhs, 1.0f / KF_SPONTANEOUS_CONE_SQUISHING_SCALE_lhs, 0.0f);   // 0x726E0
    // 0x726F0 (r11 from 0x827405D4, untouched to 0x82740680): lane 0 cos(dbl_820BFBF0) stored at
    // 0x827405F4, lane 1 flt_820BA5C0 == 50.0f at 0x82740610 (member write 0x82740620), lane 2
    // flt_820BA544 == 0x3E800000 == 0.25f at 0x82740658/0x82740670 (member write 0x82740680).
    // The Showtime cone squashes Y by 0.25 like the normal one (G58-X1: it was seeded 0.0f,
    // which zeroed the height offset of every crashing thing before the cone test).
    SetTuningLanes(kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W,
                   rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_SPONTANEOUS_CONE_SHOWTIME_HALF_ANGLE_lhs)), KF_SPONTANEOUS_CONE_SHOWTIME_DEPTH_lhs, 1.0f / KF_SPONTANEOUS_CONE_SHOWTIME_SQUISHING_SCALE_lhs, 0.0f);   // 0x726F0
    SetTuningLanes(kfVehicle_AvoidancePassingFactor_Constants,
                   KF_TRAFFIC_AVOIDANCE_IMPACT_TIME_MAX, KF_TRAFFIC_AVOIDANCE_IMPACT_TIME_SCORE_FACTOR,
                   KF_TRAFFIC_AVOIDANCE_PASSING_MAX_DISTANCE, KF_TRAFFIC_AVOIDANCE_HEIGHT_SKIP);                                             // 0x72770
    SetTuningLanes(kfVehicle_AvoidanceCone_CosAngle_Length_RecipYScale_W,
                   rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_AVOID_CONE_HALF_ANGLE_lhs)), KF_AVOID_CONE_DEPTH_lhs, 1.0f / KF_AVOID_CONE_SQUISHING_SCALE_lhs, 0.0f);   // 0x72780
    SetTuningLanes(kfVehicle_Avoidance_Constants,
                   KF_AVOID_OFFCOURSE_SCORE_FACTOR, 50.0f, 0.0f, 0.0f);                                             // 0x72790
    SetTuningLanes(kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W,
                   rw::math::fpu::Cos(rw::math::fpu::DegToRad(KF_AVOID_CRASH_CONE_HALF_ANGLE_lhs)), KF_AVOID_CRASH_CONE_DEPTH_lhs, 1.0f / KF_AVOID_CRASH_CONE_SQUISHING_SCALE_lhs, 0.0f);   // 0x727A0

    // 0x827407B8..0x827407CC is `for (4) maJobs[i].Construct()`; 0x827407D8/0x827407F8 is
    // `li r8, 4; stw r8, 0x2A00(r31)`.
    for (u32 luJob = 0; luJob < KU_MAX_JOBS; ++luJob)
        maJobs[luJob].Construct();
    muNumUpdateVehiclesJobs = KU_MAX_JOBS;

    // The console inlines EventReceiverQueue<4096,16>::Construct at 0x827407E0..0x82740844
    // (mpBuffer = &maBuffer, miCapacity = 0x1000, miAlignment = 0x10, miCount = 0, then the
    // alignment fix-up Clear() repeats). This is the de-inlined form, and it is what binds the
    // queue at construction time rather than in _wQ7_02.cpp's Prepare stage-0 safety net.
    mReceiverQueue.Construct();

    mStreamer.Construct();
    mTrafficEntitySerialiser.Construct();

    // 0x8274087C..0x8274088C -- FuzzyBehaviourLogic::Construct(this+0x71860, this+0x72710),
    // i.e. mFuzzyBehaviours.Construct(&mTweakValues). Without this call every fuzzy envelope
    // and all 21 mega-tweek constants stay at their zero-init values, ProcessParamRules returns
    // six zero scores, and the action pick (@0x827180FC, seeds best 0.0 / index 0 and replaces
    // only on `>`) elects action 0 == DRIVE_AROUND_OBSTRUCTION for every param.
    mFuzzyBehaviours.Construct(&mTweakValues);
    mbReplayPlayback = false;
    mbReplayAssetsReady = true;

    {


    }

    // ⭐⭐ THE 102,800-BYTE BULK CLEAR, RESTORED 2026-09-06 (traffic-demotion wave). It used to
    // be inside the gate above, with a note saying "every field Construct does not touch is
    // zero on the console and is whatever the host storage holds here. Every reader of those
    // fields is a gated physical-traffic leg, so the loop is safe to run without the memset."
    // THAT SECOND SENTENCE WENT STALE and nobody retired it: ProcessDeformationData
    // (2026-09-02) and RenderTrafficCar are both live now, and between them they read
    // maSkinningOffsets_Scratch, maWheelTransforms, mabWheelExists, maLightLocatorPositions and
    // maLightTagPointTypes -- exactly the members TrafficPhysicsInfo::Construct @0x82751E88
    // deliberately does NOT touch, precisely because this clear has already run
    // (see _wT1_03.cpp's "NOT ZEROED, DELIBERATELY" list).
    // ⚠️ AND THIS WAVE MADE IT MATTER MORE, not less. Until TryClearupOffscreenTraffic and
    // HandleRecycledTraffic landed, no slot was ever freed, so each of the 25 records was
    // claimed at most once per session; now they are RECYCLED, and a fresh occupant would
    // otherwise inherit the previous car's dent, wheel and light-locator state for the frames
    // before ProcessDeformationData refreshes them.
    //
    // ⛔⛔ THE "one-frame 4.86 m vertex spike" LEAD WAS ATTACHED HERE AND IS REFUTED (2026-09-06,
    // A/B run tdef_ab, exe 095054d26174, 200 s, BRN_DEFORM_TRACE=1; 2,803 [tdef] + 400
    // [tdef-upload] lines, so both probes are ARMED and this is not an absence).
    // The spike is REAL and reproduces -- three occurrences, and every one is the FIRST [tdef]
    // line for its vehicle, i.e. the promotion frame, pure +Y with x and z exactly 0:
    //     frame  5180  veh 208 phys 3  maxVerlet  6.113039  sum 24.42  nnz 52  deforming 0
    //     frame 10835  veh 122 phys 8  maxVerlet  6.044299  sum 24.15  nnz 52  deforming 0
    //     frame 11361  veh 327 phys 9  maxVerlet 12.409976  sum 49.50  nnz 59  deforming 0
    // and the next sample for each is 0.372 / 0.152 / 0.114 -- "gone the next frame", exactly the
    // reported shape. But THIS memset is not its mechanism, for a reason visible in the code and
    // not needing a run at all: ProcessDeformationData's copy loop overwrites ALL 128 rows of
    // maSkinningOffsets_Scratch from lrSkin.mpSkinOffsets_Scratch on every call, so what [tdef]
    // reads is the DeformationManager's OWN output for that frame and the record's prior contents
    // are unreachable. sum/max is ~4.0 on the spike frame AND on the frame after it, so the whole
    // block scales down uniformly -- a first-frame relaxation transient in the verlet points,
    // not stale memory.
    // ⭐ AND IT NEVER REACHES THE GPU. The render upload is gated on mbIsDeforming, which
    // TrafficPhysicsInfo::Construct sets false on EVERY claim -- first or recycled (the promotion
    // path calls it at 0x82721160, _wT3_01.cpp) -- and all three spikes read `deforming 0`.
    // Across all 400 [tdef-upload] lines the largest maxVerlet actually handed to constant 22 was
    // 0.312529 m. The console's head-leg order seals it: HandleExternalResponses (which sets
    // mbIsDeforming) runs IMMEDIATELY before ProcessDeformationData (0x8274E870..0x8274E8A4), so
    // the first frame a car can be flagged deforming is a frame whose offsets were already
    // refreshed.
    // ⚠️ WHAT THIS DOES NOT SETTLE: these probes only see the traffic deforming-arm upload. If a
    // 4.86 m spike was ever seen ON SCREEN, it did not come through this path, and where it did
    // come from is still open. Do not re-file it against this memset.
    // The memset stays -- it is the console's own call and it is what makes a slot's FIRST claim
    // read zeros instead of host storage. That is its whole justification; the spike never was.
    // THE CONSOLE'S OWN CALL, read out of Construct @0x82740220 (nobody had opened it):
    //     0x827408E8  addis r27, r31, 6       ; this + 0x60000
    //     0x827408F0  addi  r27, r27, -0x7DF0 ; this + 0x58210 == 360976 == the array base
    //     0x827408EC  lis   r5, 1
    //     0x827408F4  ori   r5, r5, 0x9190    ; Size == 0x19190 == 102800
    //     0x827408F8  li    r4, 0             ; Val
    //     0x827408FC  mr    r3, r27           ; Dst
    //     0x82740900  bl    memset
    //     0x82740904  li    r29, 0x19         ; 25 -- the Construct loop below starts here
    // The host record is byte-for-byte the console's size -- the eleven static_asserts in
    // BrnTrafficEntityModule.cpp pin sizeof(TrafficPhysicsInfo) == 4112 and 25 * 4112 == 102,800
    // -- so this is the console's memset, not an approximation of it.
    std::memset(maTrafficPhysicsInfoList, 0, sizeof(maTrafficPhysicsInfoList));

    // The 25 physical-traffic scratch records; body in BrnTrafficEntityModule_wT1_03.cpp. The
    // console's literal is a sign-extended -1, the same 16 bits the u16 member takes.
    // ORDER: the memset above runs FIRST, exactly as the console orders them.
    for ( u32 luSlot = 0; luSlot < KU_MAX_PHYSICAL_TRAFFIC_VEHICLES; luSlot++ )
    {
        maTrafficPhysicsInfoList[luSlot].Construct(
            static_cast< s32 >( TrafficPhysicsInfo::KU16_NO_OWNING_VEHICLE ) );
    }

    // The sim box and render caps. The source vector at .data 0x8300CF10 is
    // { 195.0f, 395.0f, 62500.0f, 160000.0f }, seeded by an unnamed MSVC dynamic-initialiser
    // thunk at 0x82C66F18 (not a function in the IDA database, so invisible to per-function
    // export scans). Lanes 2 and 3 corroborate the naming: 62500 == 250^2, 160000 == 400^2.
    //
    // Construct decides which lane goes where, no inference:
    //     0x8274079C  vspltw v0, v0, 0          ; SPLAT LANE 0 -> {195,195,195,195}
    //     0x827407A0  stvx128 v0, r31, r10      ; 0x713B0 == mfTrafficSimRadius
    //     0x827407A4  lfs f0, +8(r11)           ; LANE 2 == 62500
    //     0x827407AC  stfsx f0, r31, r9         ; 0x713C4 == mfRenderCullDistanceSq
    //     0x827407B0  stbx r30, r31, r7         ; 0x713C8 == mbInOfflineCarSelect (r30 == 0)
    //     0x827407B4  stwx r11, r31, r8         ; 0x713C0 == muMaxVehiclesToRender = 32
    // So mfTrafficSimRadius is a splat of lane 0, not the raw vector; lanes 1 and 3 are read by
    // other functions and never reach this member. A zero here would collapse the sim box to
    // one Pvs cell without ever producing a non-finite value.
    // 195 m is the half-extent of the box UpdateRaceCarHulls builds around the player, which at
    // the shipped Pvs cell size gives the handful of hulls its "> 4" assert polices.
    mfTrafficSimRadius = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.GetX();

    muMaxVehiclesToRender  = 32;
    mfRenderCullDistanceSq = kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq.GetZ();   // 0x827407A4: lane 2
    mbInOfflineCarSelect   = false;

    // X360 0x827409E4..0x82740B44: allocate the owner object from the debug heap (size 0x74,
    // 16-byte alignment), install its host vtable with placement new, then run the explicit
    // two-phase Construct(this) body. The base Construct resets the just-created base state.
    void* lpDebugComponentStorage = AllocateTrafficDebugResource(sizeof(DebugComponent), 16u);
    CGS_ASSERT(lpDebugComponentStorage != 0, "Unable to allocate traffic debug component");
    mpDebugComponent = new (lpDebugComponentStorage) DebugComponent;
    mpDebugComponent->Construct(this);

    // The Logger, straight after the debug component: one single-lane request to the debug
    // allocator for sizeof(Logger) (1) bytes at 16-byte alignment, every other lane empty
    // (size 0, alignment 1), no name. The result is not null-checked. Logger::Construct turns
    // divergent behaviour on and publishes the singleton. ResetEventData and Reset below both
    // write through mpLogger, so it has to exist before them.
    {
        rw::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0].m_size      = static_cast<u32>(sizeof(Logger));
        lDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;
        for (u32 luLane = 1; luLane < rw::KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            lDescriptor.m_baseResourceDescriptors[luLane].m_size      = 0;
            lDescriptor.m_baseResourceDescriptors[luLane].m_alignment = 1;
        }

        const rw::Resource lResource = BrnResource::GetDebugAllocator()->Allocate(lDescriptor, 0);
        mpLogger = static_cast<Logger*>(lResource.m_baseResources[0]);
        mpLogger->Construct();
    }

    // ---- the debug flag defaults, measured (0x82740C58..0x82740D2C) ---------------------
    mbDEBUGEnablePressureSystem = true;    // 0x72868 stbx r27 (r27 == 1)
    // 0x82740C58 `stbx r27, r31, 0x72869` with r27 from `li r27, 1` at 0x82740988 (non-volatile,
    // untouched in between): the avoidance steering is ON by default on the console, and
    // CalculateAndSetSteeringUsingAvoidance's third gate (0x8273D2F0) reads this byte.
    mbDEBUGEnableAvoidance      = true;    // 0x72869 stbx r27
    mbDEBUGTestSympCrash        = false;   // 0x7286A stbx r30 (r30 == 0 for the whole body)
    mbDEBUGRenderContacts       = false;   // 0x7286B
    mpaDEBUGVehicleFuzzyLogic   = 0;       // 0x7286C stwx r30
    muDEBUGVehicleFuzzyLogicCount = 0;     // 0x72870 stwx r30
    mbDEBUGShowtimeStuff        = false;   // 0x72874
    mbDEBUGOverrideJunctionFUP  = false;   // 0x72875
    mbDEBUGFakeShowtime         = false;   // 0x72876
    mbDEBUGPickVehicleFromCamera= false;   // 0x72877

    // [PC diagnostic only] The module member and its ARTIST "Fake Showtime" checkbox are both
    // real; OnActivate now registers the native component's original row. This environment
    // override remains a host-only startup convenience that writes that same member before UI
    // activation, and does not add a new showtime predicate.
    muDEBUGPickedVehicle        = 0xFFFFFFFFu; // 0x72878 stwx r10 (r10 == -1)
    mbDEBUGPick_StopVehicle     = false;   // 0x7287C
    mbDEBUGPick_DontStopForPickedVehicle = false; // 0x7287D
    mbDEBUGTurnTrafficOff       = false;   // 0x7287E  <-- THE SHIP DEFAULT. NOT the reference's `true`.

    mbDEBUGStopTrafficMoving          = false;  // 0x727B8
    miDEBUGOverrideVehicleToSpawn     = -1;     // 0x727C0 stwx r29 (r29 == -1)
    mbDEBUGDontRenderMeshes           = false;  // 0x727C8
    mbDEBUGAllowAnarchy               = false;  // 0x727C9
    mfDEBUGDistanceForAnarchy         = 250.0f;  // 0x727CC: flt_82004A24 (43 7A 00 00)
    mfDEBUGTrafficLightTimeMultiplier = 1.0f;   // 0x727D0 stfsx flt_82001C98 == 1.0f
    mbDEBUGEnableKillzones            = true;   // 0x727D4 stbx r27
    // LOAD-BEARING: PickVehicleToSpawn gates on `miDEBUGFlowtypeOverride >= 0`, so dropping
    // this store leaves the zero-initialised member reading as flow type 0 and forces every
    // spawn in the world onto that flow type's vehicle mix. Nothing asserts; the city just
    // looks like it owns one kind of car.
    miDEBUGFlowtypeOverride           = -1;     // 0x727D8 stwx r29
    mDEBUGRecentlyFiredKillZones.Clear();       // 0x72860 stwx r30 -- the live-count word

    // ---- the remaining plain stores of the console's body, in offset order ---------------
    mbAtStartLineSoProtectRaceCarsFromTraffic = false; // 0x717E1
    mbPlayerIsPowerParking                    = false; // 0x717E5
    mbShowtimePlayerOnGround                  = false; // 0x717E6
    mbWaitingForStreaming                     = false; // 0x7180E
    mbNeedToKillAllZombies                    = false; // 0x7180F

    // 0x827408B4..0x827408E4 -- the online hull replay starts DISARMED: `stbx r30(0), +0x558DF` and
    // eight `sth 0xFFFF` from +0x558CC. Without these the first online PREPARE_FOR_MODE (which parks
    // only the local player's hull when the event has no start grid) replayed hull 0 and its PVS for
    // the seven other slots out of zeroed memory (crash parity FX-NETCRASH, 2026-09-25; pair run
    // 20260925_101502: "counts=9,4,4,4,4,4,4,4").
    mbActivateOnlineHullsAfterReset = false;                              // 0x558DF
    for (u32 luSlot = 0; luSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++luSlot)
    {
        mau16HullsToActivateAfterReset[luSlot] = KU_INVALID_HULL;         // 0x558CC + 2 * slot
    }
    mfShowtimeTrafficDensityScale             = 1.0f;  // 0x71824 stfsx flt_82001C98
    muLastParamCalculated                     = 0;     // 0x71830

    muShowtimeVehicleInfoCount = 0;                    // 0x72480
    mShowtimePlayerLandingPos2D.SetZero();             // 0x72490
    mShowtimePlayerGroundPos.SetZero();                // 0x724A0

    mbNetworkHasDetectedDivergence = false;            // 0x72B54
    mbHullSyncDivergence           = false;            // 0x725EC
    mbDEBUGWorstCase               = false;            // 0x729F0 (0x82740E00 stbx r30(0))

    // X360 Construct 0x82740E14..0x82741330: page 2 counters, in registration order.
    // AddMonitor receives name/r3, page/r4, minimum/r5, budget/f1, scaled/r7.
    // The two unregistered subdivisions retain the original invalid handle.
    miPerfMon_UpdateParam_IncParam = -1;
    miPerfMon_UpdateParam_CalcSpeed = -1;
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
    CGS_ASSERT_AT(miPerfMon_UpdateCollidableVehicles >= 0, "miPerfMon_UpdateCollidableVehicles >= 0", CGS_ARTIST_FILE, 768);
    CGS_ASSERT_AT(miPerfMon_PostSceneUpdate >= 0, "miPerfMon_PostSceneUpdate >= 0", CGS_ARTIST_FILE, 758);
    CGS_ASSERT_AT(miPerfMon_PrePhysicsUpdate >= 0, "miPerfMon_PrePhysicsUpdate >= 0", CGS_ARTIST_FILE, 759);
    CGS_ASSERT_AT(miPerfMon_PostPhysicsUpdate >= 0, "miPerfMon_PostPhysicsUpdate >= 0", CGS_ARTIST_FILE, 760);
    CGS_ASSERT_AT(miPerfMon_ProcessDeformation >= 0, "miPerfMon_ProcessDeformation >= 0", CGS_ARTIST_FILE, 761);
    CGS_ASSERT_AT(miPerfMon_UpdateParam >= 0, "miPerfMon_UpdateParam >= 0", CGS_ARTIST_FILE, 762);
    CGS_ASSERT_AT(miPerfMon_UpdateParamNonDecision >= 0, "miPerfMon_UpdateParamNonDecision >= 0", CGS_ARTIST_FILE, 763);
    CGS_ASSERT_AT(miPerfMon_UpdateVehicle >= 0, "miPerfMon_UpdateVehicle >= 0", CGS_ARTIST_FILE, 764);
    CGS_ASSERT_AT(miPerfMon_UpdateDecision_Part0 >= 0, "miPerfMon_UpdateDecision_Part0 >= 0", CGS_ARTIST_FILE, 769);
    CGS_ASSERT_AT(miPerfMon_UpdateDecision_Part1 >= 0, "miPerfMon_UpdateDecision_Part1 >= 0", CGS_ARTIST_FILE, 770);
    CGS_ASSERT_AT(miPerfMon_RenderCoronas_ActiveHulls >= 0, "miPerfMon_RenderCoronas_ActiveHulls >= 0", CGS_ARTIST_FILE, 765);
    CGS_ASSERT(miPerfMon_RenderCoronas_InactiveHulls >= 0, "miPerfMon_RenderCoronas_InactiveHulls >= 0");
    CGS_ASSERT_AT(miPerfMon_RenderCoronas_Vehicles >= 0, "miPerfMon_RenderCoronas_Vehicles >= 0", CGS_ARTIST_FILE, 767);

    // ---- the density seed (0x827413E0: stfsx flt_82001C98 -> this + 0x71810) -------------
    mfBaseDensityScale = 1.0f;

    // ARTIST827409C8/D8/DC/E0 initializes these counts before the first Reset.
    mActiveHullsForLocalPlayer.Clear();
    mActiveHulls.Clear();
    mHullsToAddTriggersFor.Clear();
    mHullsToRemoveTriggersFor.Clear();

    ResetEventData();
    Reset();

    // ---- 96 per-vehicle-type runtimes (0x8274142C..0x82741440, `addi r26,r26,0x80`) -------
    for (u32 luVehicleType = 0; luVehicleType < KU_MAX_VEHICLE_TYPES; ++luVehicleType)
    {
        maVehicleTypeRuntime[luVehicleType].Construct();
    }

    // 0x82741448 `stw r30, 0x2FC(r31)`.
    meEmptyTrafficPoolState = E_EMPTYTRAFFICPOOLSTATE_IDLE;

    // ⭐ THE TWO NEAR-MISS COLLECTION CLEARS, RESTORED 2026-09-11. The console inlines both as
    // a bare store of zero over each Array's live-count word -- +0x2A8, which is
    // mNearMissTrafficCollection at +0x228 plus its 16*8 element buffer, and +0x2EC, which is
    // mNearMissRaceCarCollection at +0x2AC plus its 8*8 -- in this same slot, right after the
    // per-vehicle-type runtime loop and before the tail stores below.
    // LOAD-BEARING as of this wave: GenerateNearMissOutput publishes both collections into the
    // output buffer every pre-scene frame, INCLUDING the frames before the first sphere-query
    // batch has ever filled them. Without these two clears the published Arrays carry the
    // KI_UNCONSTRUCTED sentinel on those frames, and the race-car drain's GetLength() both
    // trips "Array used before Construct/Clear was called" and then walks 4,294,967,295
    // elements.
    mNearMissTrafficCollection.Clear();
    mNearMissRaceCarCollection.Clear();

    // The console's tail stores (0x827414D4..0x8274175C): everything Construct re-seeds after
    // ResetEventData and Reset have run. The crash-slider values and showtime timers are the
    // same numbers ResetEventData writes; mfJunctionFUP's partner is flt_82001C98 == 1.0f, the
    // datum mfBaseDensityScale is also seeded from.
    mfCrashSliderCrashScore       = 0.0f;   // 0x72370
    mfCrashSliderCrashScoreDecay  = KF_CRASHSLIDER_CRASH_SCORE_DECAY_DEFAULT;   // 0x72374
    mfCrashSliderCrashScoreFactor = KF_CRASHSLIDER_CRASH_SCORE_FACTOR_DEFAULT; // 0x72378
    mfCrashSliderFinalValue       = 0.0f;   // 0x7237C

    mfShowtimeTimer               = 0.0f;   // 0x724B0
    mfShowtimeTimeNextCrashSpike  = 0.0f;   // 0x724B4
    mfShowtimeMisBounceTimer      = 0.0f;   // 0x724BC
    mfPlayerIdleTime              = 0.0f;   // 0x72524

    mAveragePhysicalCentre.SetZero();       // 0x725D0
    mfJunctionFUP                          = 0.0f; // 0x725E0
    mfJunctionFUP_TimeTillNextPhysicalKill = 1.0f; // 0x725E4
    mbTrafficIsHidden                        = false; // 0x725E8
    mbDontCreateVehiclesNearAnyPlayers       = false; // 0x725E9
    mbDontCreateStaticVehiclesNearAnyPlayers = false; // 0x725EA
    mbInPictureParadise                      = false; // 0x725EB

    // 0x82741450..0x82741460. mLocalPlayerDirection @+0x713E0 is NOT written here; the console
    // leaves it to PostPhysicsUpdate's tail.
    mLocalPlayerPosition.SetZero();
    meLocalPlayerIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

    // The console's very last store, immediately before the epilogue: `li r11, 1 ; stb r11,
    // 4(r31)` @0x82741758. Byte +4 is CgsModule::Module::mbIsNewModule, which the base
    // Construct at the top of this function set to zero and the traffic module flips back.
    //
    // LOAD-BEARING for Prepare stage 1: ModuleSingleBuffered::Prepare @0x8286E7A0 tests that
    // byte at every stage. Non-zero skips the old-style DataStructure ladder and returns 1;
    // zero calls CreateInputDataStructure through the vtable, which this class does not
    // override, so the base placeholder returns null and Prepare returns FALSE every frame,
    // forever. That is a boot hang at WorldModule::Prepare's traffic stage.
    mbIsNewModule = true;
}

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_02.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_02.cpp
//
//   TrafficEntityModule::PreSceneUpdate @0x8274A968  PARTIAL, ARTIST EXPORT HOLE
//
// This function owns E_STARTINGUPSTATE_WAITING_FOR_PLAYER -> _POPULATING, the only door into
// the arm that creates parked cars (PostPhysicsUpdate's POPULATING arm, _wT1_01.cpp).
//
// FLAG rung-3: an earlier source revision is the primary source for this function's control flow.
// There is no per-function export for it, so rung 1 has no body.
// Control flow comes from the earlier revision of this function;
// every member, constant and callee below is attested elsewhere, and which legs exist comes
// from the ship's 36-entry `xrefs_to` inventory for 0x8274A968. An xref list carries no order,
// but the image does: where a leg's slot has been read out of the instruction stream it is
// placed (see the output-producer run below); the rest stay named gates.
// ============================================================================

namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T1 was dropped here -- this TU defines it once, above)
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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_03.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_03.cpp -- part of the BrnTrafficEntityModule.cpp ledger TU.
//
//   * BrnTraffic::TrafficPhysicsInfo::Construct @0x82751E88 (14 insns) PARTIAL
//   * BrnTraffic::TrafficPhysicsInfo::Destruct  @0x82751EE8 (2 insns)  COMPLETE
//
// OPEN PARK: nothing found so far binds mDetachedPartQueue.mpEvents. The console's
// Construct writes one zero byte inside the queue's span and nothing else, so the
// embedded EventQueue<DetachedPartRenderEvent,20> is constructed elsewhere if at all.
// Candidates: TrafficEntityModule::Construct @0x82740220's tail, and the 102,800-byte
// maTrafficPhysicsInfoList memset that runs before the 25 Construct calls.
//
// Shape from DecFIGS DWARF (BrnTrafficEntityModule.h:156-:224). LegacySrc has no
// TrafficPhysicsInfo, so the X360 asm arbitrates behaviour alone.
// ============================================================================

namespace BrnTraffic
{
namespace
{
    // One-shot leg gate, same pattern as the sibling partfiles. [DIAG] NOT IN THE X360 BINARY.

}

// ----------------------------------------------------------------------------
// BrnTraffic::TrafficPhysicsInfo::Construct  @ 0x82751E88  (14 insns)  PARTIAL
// DWARF BrnTrafficEntityModule.h:214  `void Construct(int32_t)`.
//
// Seeds one physical-traffic scratch record. The argument is the OWNING VEHICLE INDEX, not a
// slot index: RecordTrafficVehicleIsPhysical @0x82720EC0 picks a free bit out of
// maTrafficPhysicsInfoListBits, computes `record = this + 360976 + 4112 * slot`, and passes
// its own `luVehicle` (asserted < KU_MAX_TOTAL_TRAFFIC == 600). Destruct writes -1 to the
// same field, so it is a "which vehicle owns this slot, 0xFFFF for none" back-pointer.
//
// LAYOUT ATTESTATION -- the stores, with the offsets the C++ cannot show
// (r3 == this, r4 == the vehicle index, r11 == 0, f0 == flt_82001CC0 == 0.0f):
//
//   0x82751E9C  stfs f0, 0xFCC(r3)      4044   mfStuckTimeFront      = 0.0f
//   0x82751EA0  stfs f0, 0xFD0(r3)      4048   mfStuckTimeBack       = 0.0f
//   0x82751EA4  stfs f0, 0xFD4(r3)      4052   mfStuckTimerDebounce  = 0.0f
//   0x82751EB4  stfs f0, 0xFD8(r3)      4056   mfTimeNotDriving      = 0.0f
//   0x82751EA8  stfs f0, 0xFDC(r3)      4060   mfSteeringDirection   = 0.0f
//   0x82751EAC  stfs f0, 0xFE0(r3)      4064   mfDrivingDirection    = 0.0f
//   0x82751EB0  stb  r11, 0(r3)            0   mDetachedPartQueue.muNumParts = 0
//   0x82751EC0  stb  r11, 0xFE4(r3)     4068   miNumLightLocators    = 0
//   0x82751EB8  stb  r11, 0xFE5(r3)     4069   mbIsDeforming         = false
//   0x82751EBC  stb  r11, 0xFE6(r3)     4070   mbIsFatallyCrashing   = false
//   0x82751EC4  stb  r11, 0xFE7(r3)     4071   mu8RenderDamageFlags  = 0
//   0x82751ED0  stw  r11, 0(r10)++ x8   4072   mafGlassPaneFractureAmounts[0..7] = 0
//   0x82751EC8  stb  r11, 0x1008(r3)    4104   muContactSideFlags    = 0
//   0x82751EDC  sth  r4, 0x100A(r3)     4106   <the owner index -- GATED, below>
//
// The record stride is 4112 bytes (RecordTrafficVehicleIsPhysical, and 463776 - 360976 ==
// 102800 == 25 * 4112 from UpdateSerialiser @0x8272DA80); the DWARF order over the last eight
// members tiles the last 68 bytes with no slack. Four slots are pinned independently:
// UpdateVehicleStuckTimers @0x82708D48 passes +4104 as the contact-side flags and +4044/+4048
// as the front/back stuck times, and RecordTrafficVehicleIsPhysical writes its two float
// arguments to +4060 and +4064 (the steering/driving direction pair).
//
// NOT ZEROED, DELIBERATELY: mDetachedPartQueue's contents, mvRoadTestNormal_HeightAboveRoad,
// maSkinningOffsets_Scratch, maWheelTransforms, maLightLocatorPositions, maLightTagPointTypes,
// mabWheelExists. The owner bulk-clears the record once before the 25 Constructs run, so the
// console leaves them alone. Do not "complete" this.
// ----------------------------------------------------------------------------

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_04.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_04.cpp -- the traffic streamer pump.
//
//   * TrafficEntityModule::UpdateStreaming         @0x82748848  (DWARF :1554)
//   * TrafficEntityModule::AddVehiclesToTargetList @0x82722470  PARTIAL
//
// SetAssetList publishes the catalogue but requests nothing. Bundles are requested by
// TrafficCarStreamer::Update @0x8274F740 pushing entries into the base streamer's target
// list, and its only caller in the image is UpdateStreaming, itself called from two arms of
// PostPhysicsUpdate @0x8274E6D0.
//
// The DWARF scope tree names every blob the X360 inlined here (ClearAssetList, the
// AreAllAssetsUnloaded/AreAllAssetsLoaded pair, GetGuiEventQueue, Append<2048>), so no
// inlined loop below is a guess at its own name.
//
// DWARF-vs-SHIP DELTA, asm wins: the PS3 scope tree shows no call to
// AddVehiclesToTargetList and none to TrafficCarStreamer::Update. The X360 asm has both
// (0x82748944 / 0x82748984 and 0x827489F0), so both are here.
// ============================================================================

namespace BrnTraffic
{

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_05.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_05.cpp -- traffic scene presence.
//
//   TrafficEntityModule::CreateNewVehicleEntities @0x8272FA30  (DWARF :1317)
//   TrafficEntityModule::IsVehiclesParamAZombie   @0x82715D70  (DWARF :1323)
//
// CreateNewVehicleEntities registers alive-but-entity-less vehicles with the scene manager:
// bounding sphere from the vehicle-TYPE runtime record, then AddEntity into the pre-scene
// output buffer. Its only caller in the image is PreSceneUpdate @0x8274A968's
// E_STATE_RUNNING arm. Neither function has a gate; every console branch is reproduced.
//
// NO PER-FRAME POSITION LEG BELONGS HERE. AddEntity's fourth argument is the world-space
// sphere centre, so an entity enters the scene already positioned and a parked car needs
// nothing more. The per-frame mover is GenerateSceneUpdateEvents, called from
// PostPhysicsUpdate's RUNNING arm (0x8274E5xx); it is gated in
// BrnTrafficEntityModule_wT1_06.cpp.
// ============================================================================

namespace BrnTraffic
{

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_06.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_06.cpp -- the traffic steady-state loop.
//
//   TrafficEntityModule::UpdateTimers           @0x82715858  (DWARF :1287)
//   TrafficEntityModule::UpdateDecisionFrame    @0x8274E508  (DWARF :1476)  PARTIAL
//   TrafficEntityModule::UpdateNonDecisionFrame @0x8274C1A8  (DWARF :1479)  PARTIAL
//
// PostPhysicsUpdate's E_STATE_RUNNING arm @0x8274E6D0 calls none of the spawn ladder itself.
// It is a two-way dispatch: paused does nothing, IsDecisionFrame() picks UpdateDecisionFrame,
// otherwise UpdateNonDecisionFrame. The spawn ladder lives in UpdateDecisionFrame.
//
// Outside E_STATE_STARTING_UP, IsDecisionFrame() returns mbDecisionFrame, whose only writer in
// the whole image is UpdateTimers here (the +0x713F5 store), itself called only from
// PreSceneUpdate's E_STATE_RUNNING arm. Reset() seeds it false, so without UpdateTimers every
// frame takes the non-decision branch for ever. That is why the three land together and why
// _wT1_02.cpp un-gates the UpdateTimers call in the same change.
//
// Live legs: KillOutOfAreaTraffic, SpawnNewTraffic, SpawnShowtimeTraffic (_wT1_07.cpp),
// UpdateJunctions (crash parity FX-TRAFFICLIGHTS, 2026-09-25), UpdateParams, UpdateVehicles,
// UpdateLerpedParamTransforms, UpdateParams_DoTimeSlicedLogic and KillTrafficOnStartGridWholeSale
// (_wW_01.cpp). Still gated: UpdateTrailers, NukeTrafficJams; each gate names its own blocker and cost.
// ============================================================================

namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of LogMissingLeg_T1 was dropped here -- this TU defines it once, above)

    // 0x8274E694 `cmplwi r11, 0x64` is KU_START_PROTECT_UPDATE_FRAME_ONLINE == 100, already in
    // BrnTrafficConstants.h:153; the canonical one is used below.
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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT1_07.cpp (wave T1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT1_07.cpp -- the SHOWTIME traffic generator and the two
// spacing helpers UpdateDecisionFrame's showtime leg needs.
//
//   TrafficEntityModule::CountParamsOnSection  @0x82723D10  (DWARF :1611)
//   TrafficEntityModule::IsParamTooClose       @0x82726470  (DWARF :1548)
//   TrafficEntityModule::SpawnShowtimeTraffic  @0x82743038  (DWARF :1566)
//
// WHAT THIS LEG IS. UpdateDecisionFrame runs SpawnNewTraffic (the authored generator
// ladder) and then, only while showtime is running, SpawnShowtimeTraffic. The showtime
// spawner is a SECOND, INDEPENDENT source: it walks every section of every active hull
// and tops it up to a density derived from a fixed 20 vehicles-per-minute base rate
// scaled by mfShowtimeTrafficDensityScale -- it does NOT read the section's authored
// SectionFlow::muVehiclesPerMinute rate that FillNewHull / CalcTimeToNextGeneration use.
// The authored rate only acts as an on/off mask (a section whose authored rate is zero is
// skipped entirely). That substitution IS "the logic that increases the traffic for
// showtime": a lane authored at, say, 4 vpm is refilled at 20 vpm while showtime is up.
//
// THE CADENCE. The whole body sits behind a 2.0 s accumulator
// (mfTimeSinceLastShowtimeSpawn, +0x71838) so the top-up runs once every 2 s of sim time,
// not on every decision frame.
//
// THE PLACEMENT RULE (the reason it can top up aggressively without popping). Each
// candidate must survive, against mCameraLastFrame:
//   * 50 m <= distance <= 130 m                      (unk_8300CBA0 / unk_8300C9E0)
//   * NOT (within 20 deg of the view axis AND nearer than 110 m)  (unk_8300CED0/CAE0)
//   * NOT more than 50 deg off the view axis                       (unk_8300CAF0)
// plus IsParamTooClose, which enforces a 15 m gap to the car in front.
//
// ⚠️ Those five vector constants read as ZERO in the image: they are dyn-init splats,
// built by five one-per-constant CRT thunks at 0x82C66A68..0x82C66B2C, each of which is
// `lfs f0, <static .rdata float>` -> stack -> lvlx -> vspltw -> stvx. INIT-ORDER CHECKED:
// every source float is a plain static .rdata constant (0x820BA5C0, 0x8200544C,
// 0x820199F8, 0x820C07F4, 0x820C07F8), NOT another dyn-init global, so no thunk here can
// observe a partially-initialised dependency and the shipped values are the ones below.
//
// ============================================================================

namespace BrnTraffic
{
namespace
{


    // ---- SpawnShowtimeTraffic tuning -------------------------------------------------
    // 0x827430F4 flt_820BA86C. Sim seconds between showtime top-ups.
    // 0x82743300 flt_820BA7E4. The showtime base generation rate. The section's own
    // authored SectionFlow::muVehiclesPerMinute is NOT used -- only tested for zero.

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
                f32 lfParamAlong = lfParamPerVehicle * lfVehiclesLeftToSpawn;

                for (; luVehiclesToSpawn > 0; --luVehiclesToSpawn)
                {
                    // The console draws the jitter and then does not use it (0x827433CC..0x82743414).
                    mRand.RandomFloat();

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_01.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_01.cpp -- driving-traffic generation and the lane-param list.
//
// The console makes a moving car through one chain:
//   UpdateDecisionFrame -> RebuildGeneratorList @0x82742DD0 -> AddGenerator @0x82734B00
//   SpawnNewTraffic     -> FillNewHull @0x82743600 (driving half) / the generator tick
//                        -> GenerateNewVehicle @0x82736528
//                             -> TryAllocateParamId @0x82723370 -> Param::Initialise
//                             -> Section::CalcTransformAtParameter -> ParamTransform::Initialise
//   UpdateParams_UpdateLinkedList -> InsertParamIntoList / SwapParamsInList / RemoveParamFromList
//   KillOutOfAreaTraffic @0x82734C78 / KillAllZombies @0x82734DF8 -> KillParam @0x82721FB8
//                        -> PutParamInPurgatory @0x82716510 (the free-param recycle loop)
//   RecalculateActiveHulls @0x8274C870 tail -> RebuildGeneratorList (its only xref)
//
// Layout is host-native: every member is reached by name, and the console displacements in the
// comments only attest which member a line resolves to.
// ============================================================================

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

// Native VMX sequence used by UpdateTrailers_MoveToCab @0x82726758.
namespace
{
    __vector4 TrailerNormalizeOr(__vector4 value, __vector4 fallback)
    {
        const __vector4 squared = __vmsum3fp(value, value);
        const __vector4 zero = __vspltisw(0);
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        __vector4 estimate = __vrsqrtefp(squared);
        for (int i = 0; i < 2; ++i)
            estimate = __vmaddfp(__vmulfp(estimate, half),
                                 __vnmsubfp(squared, __vmulfp(estimate, estimate), one), estimate);
        return __vsel(__vmulfp(value, estimate), fallback, __vcmpeqfp(squared, zero));
    }

    __vector4 TrailerCross(__vector4 a, __vector4 b)
    {
        const __vector4 ayzx = __vpermwi(a, 0x63);
        const __vector4 byzx = __vpermwi(b, 0x63);
        return __vpermwi(__vnmsubfp(ayzx, b, __vmulfp(a, byzx)), 0x63);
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
    Vehicle* const trailer = GetTrailerVehicle(static_cast<s32>(luTrailer));
    if (trailer->GetCabIndex() == KU_INVALID_VEHICLE)
        return;
    CGS_ASSERT_AT(luTrailer < KU_MAX_TRAILER_TRAFFIC, "luTrailer < KU_MAX_TRAILER_TRAFFIC", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H, 2553);
    const u32 id = KU_TRAILER_TRAFFIC_OFFSET + luTrailer;
    VehicleAxles* const axles = GetVehicleAxles(id);
    Vehicle* const cab = GetStandardVehicle(trailer->GetCabIndex());
    CGS_ASSERT_AT(cab->GetTrailerIndex() == id, "lpCab->GetTrailerIndex() == luTrailerVehicle", CGS_ARTIST_FILE, 13767);
    Param* const param = GetParam(trailer->GetCabIndex());
    const Matrix44Affine cabMatrix = GetVehicleTransform(trailer->GetCabIndex());
    CGS_ASSERT(cab->IsAlive(), "IsAlive()");
    const u32 cabType = cab->GetVehicleType();
    CGS_ASSERT(trailer->IsAlive(), "IsAlive()");
    const u32 trailerType = trailer->GetVehicleType();
    (void)mpData.operator->();
    (void)mpData.operator->();
    const VehicleTypeRuntime* const cabRuntime = GetVehicleTypeRuntime(cabType);
    const VehicleTypeRuntime* const trailerRuntime = GetVehicleTypeRuntime(trailerType);
    const Vector3 tow = cab->CalcTowBarPos(cabMatrix, cabRuntime);
    const __vector4 pivot = trailerRuntime->GetTrailerPivotDistance().mV;
    const __vector4 initialAt = TrailerNormalizeOr(__vsubfp(tow.mV, axles->mBackAxle.mPosAndWheelRadius.GetVector()), cabMatrix.At().mV);
    const __vector4 negativePivot = __vmulfp(pivot, __vspltw(__vcfsx(__vspltisw(-1), 0), 0));
    const __vector4 initialPos = __vmaddfp(initialAt, negativePivot, tow.mV);
    Vector3 back;
    back.mV = __vmaddfp(initialAt, trailerRuntime->GetBackAxleOffset().mV, initialPos);
    axles->mBackAxle.mPosAndWheelRadius.SetVector3(back);
    axles->UpdateRearAxleForRoadCollision(param, mpData->mpapHulls);
    const __vector4 at = TrailerNormalizeOr(__vsubfp(tow.mV, axles->mBackAxle.mPosAndWheelRadius.GetVector()), cabMatrix.At().mV);
    const __vector4 pos = __vsubfp(tow.mV, __vmulfp(at, pivot));
    const __vector4 upBlend = TrailerNormalizeOr(__vaddfp(cabMatrix.Up().mV, axles->mBackAxle.mUpAndDebug.GetVector()), cabMatrix.Up().mV);
    const __vector4 right = TrailerNormalizeOr(TrailerCross(upBlend, at), cabMatrix.Right().mV);
    const __vector4 up = TrailerNormalizeOr(TrailerCross(at, right), cabMatrix.Up().mV);
    Matrix44Affine transform;
    transform.Right().mV = right;
    transform.Up().mV = up;
    transform.At().mV = at;
    transform.Pos().mV = pos;
    SetVehicleTransform(id, transform);
    axles->mFrontAxle.mUpAndDebug.SetVector3(axles->mBackAxle.mUpAndDebug.GetVector3());
    Vector3 front;
    front.mV = __vmaddfp(at, trailerRuntime->GetForwardAxleOffset().mV, pos);
    axles->mFrontAxle.mPosAndWheelRadius.SetVector3(front);
    trailer->SetWheelRot(cab->GetWheelRot());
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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_02.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_02.cpp -- the per-decision-frame param driver and the
// ordered "params on this section" list.
//
//   TrafficEntityModule::UpdateParams                     @0x82744A80  PARTIAL
//   TrafficEntityModule::UpdateParams_UpdateDead          @0x827369A8  PARTIAL
//   TrafficEntityModule::UpdateParams_UpdatePurgatoryList @0x827244E0
//   TrafficEntityModule::UpdateParams_UpdateLinkedList    @0x82739660
//   TrafficEntityModule::UpdateParams_UpdateNeighbours    @0x82708AC8
//   TrafficEntityModule::UpdateParams_TryToReinsertParam  @0x827247F0  GATED
//   TrafficEntityModule::UpdatePressure_Reset             @0x8272BB88
//   TrafficEntityModule::Pressure_PickSplitToTake         @0x8272BC68  PARTIAL
//   BrnTraffic::Neighbour::ConvertOurParameterToTheirs    @0x82705710  (EXPORT HOLE)
//
// Layout is host-native: every member is reached by name; the console displacements in the
// comments only attest which member a line resolves to.
// ============================================================================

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
}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_03.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_03.cpp -- per-param behaviour, speed and THE ADVANCE.
//
//   TrafficEntityModule::UpdateParams_UpdatePlan          @0x82737CE8  PARTIAL
//   TrafficEntityModule::UpdateParams_UpdateBehaviour     @0x82716C90
//   TrafficEntityModule::UpdateParams_CalcDesiredSpeed    @0x82717928
//   TrafficEntityModule::UpdateParams_CalcAcceleration    @0x827172B8  PARTIAL
//   TrafficEntityModule::UpdateParams_IncrementParam      @0x82738C80
//   TrafficEntityModule::UpdateParams_HandleLaneChanges   @0x82725880  PARTIAL
//   TrafficEntityModule::UpdateParam_CheckIfInsideParamInFront @0x82717A70  GATED
//   TrafficEntityModule::UpdateParams_PrecalcBehaviourParams   @0x82717C48  PARTIAL
//   TrafficEntityModule::UpdateParam_CheckIfNeedToSlow    @0x82738468  PARTIAL
//   TrafficEntityModule::DoesParamNeedToStopForStopline   @0x827249F8
//   TrafficEntityModule::FindNearestParamInFront          @0x82725060
//   TrafficEntityModule::EatParamsNextPlan                @0x827087D0
//   TrafficEntityModule::FindNextParam                    @0x82723A48
//   TrafficEntityModule::FindNextParamRelative            @0x82708400
//   TrafficEntityModule::FindFirstParamAfterPos           @0x82723B80
//
// Layout is host-native: every member is reached by name; the console displacements in the
// comments only attest which member a line resolves to.
// ============================================================================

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
                CGS_ASSERT_STREAM_AT((lpPlan->mChangeSectionData.muNewHull != lpParam->muHullIndex) ||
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
        const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lrAvoidSet) const
{
    const f32 lfLaneSpeed  = mfSpeedMultiplier * lpSection->mfSpeed;   // +0x72880 * section+0x24
    f32 lfMaxSpeed   = 500.0f /* 0x8200A034 */;
    f32 lfSpeedScale = 1.0f;

    if (mbAllowDivergentBehaviour)
    {
        if (mbPlayingShowtimeMode && meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            // 0x82717370..0x82717498. All four original VecFloat constants are splats: the namespace-scope
            // KF_CALCACCEL_SHOWTIME_* (DWARF :305..:308) at the top of this file. Initializers: CB40 <- .025 @82C66BA0,
            // CA30 <- .2 @82C66BC8, CCA0 <- .3 @82C66B50, CB20 <- 1.8 @82C66B78.
            const ParamTransform* const lpTransform = GetParamTransform(luParam);
            const Vector3 lToPlayer = mRaceCarState.maActiveRaceCarPositions[meLocalPlayerIndex]
                                   - lpTransform->GetLerpedPos();
            const f32 lfDistance = rw::math::vpu::Magnitude(lToPlayer);
            const Vector3 lParamDirection = lpTransform->GetDirection();
            // ARTIST masks zero length, but not the normalized direction (v5).
            // Keep its NaN for coincident positions: vminfp propagates NaNs, and
            // the scalar fsel clamps below then select the maximum acceleration.
            const f32 lfFacing = rw::math::vpu::Dot(lToPlayer / lfDistance, lParamDirection);
            const f32 lfScaledDistance = lfDistance * KF_CALCACCEL_SHOWTIME_DIST_TO_SLOW_RECIP;
            const f32 lfNonnegativeDistance = lfScaledDistance < 0.0f ? 0.0f : lfScaledDistance;
            const f32 lfDistanceBlend = lfNonnegativeDistance > 1.0f ? 1.0f : lfNonnegativeDistance;
            const f32 lfDistanceScale = KF_CALCACCEL_SHOWTIME_MIN_NEAR_SPEED_SCALE +
                (1.0f - KF_CALCACCEL_SHOWTIME_MIN_NEAR_SPEED_SCALE) * lfDistanceBlend;
            const f32 lfFacingScale = KF_CALCACCEL_SHOWTIME_MIN_SPEED_SCALE +
                (KF_CALCACCEL_SHOWTIME_MAX_SPEED_SCALE - KF_CALCACCEL_SHOWTIME_MIN_SPEED_SCALE) *
                ((lfFacing + 1.0f) * 0.5f);
            const f32 lfMinScale = __vminfp(XMVectorReplicate(lfFacingScale), XMVectorReplicate(lfDistanceScale)).x;
            lfMaxSpeed = lfLaneSpeed * lfMinScale;
            // PC diagnostic only: observe this restored arm without changing its inputs.
        }
        else
        {
            // 0x827174A0..0x82717590: the FastBitArray access owns this bounds check.
            if (lrAvoidSet.IsBitSet(luParam))
            {
                const Vehicle* const lpVehicle = GetVehicle(luParam);
                if (lpVehicle->IsRecoveringFromSlam() || lpVehicle->IsExtremeSwerving())
                {
                    const ParamTransform* const lpTransform = GetParamTransform(luParam);
                    const Vector3 lOffset = GetVehicleTransform(luParam).Pos() - lpTransform->GetLerpedPos();
                    const f32 lfDistance = rw::math::vpu::Dot(lOffset, lpTransform->GetDirection());
                    // 0x82717630..0x82717670: the open (-20,0) interval retains scale 1.
                    // Literals: 820BA8C0=-50, 820BA910=-20, 820139F8=1/60,
                    // 82004744=.2, 82005548=2.5.
                    if (!(lfDistance > -20.0f && lfDistance < 0.0f))
                    {
                        lfSpeedScale = (lfDistance + 50.0f) * 0.016666667f;
                        lfSpeedScale = (0.2f - lfSpeedScale >= 0.0f) ? 0.2f : lfSpeedScale;
                        lfSpeedScale = (2.5f - lfSpeedScale >= 0.0f) ? lfSpeedScale : 2.5f;
                    }
                    // flt_8300CB50, initializer 0x82C66B30: 90 * flt_82F31928.
                    // Unlike the crash-slow constants below, both inputs are immutable.
                    lfMaxSpeed = KF_CALCACCEL_MAX_SCALED_SPEED;
                    // PC diagnostic only: confirm that an actual recovering vehicle used this arm.
                }
            }
        }
    }

    f32 lfAcceleration = 0.0f;

    switch (lpParam->miBehaviour)
    {
        case 0:   // E_BEHAVIOUR_SLOWING_FOR_CRASH
        {
            // 0x82717844..0x8271789C. UN-GATED 2026-08-28: both constants are recovered and
            // both are 0.0f on the console, by the static-init ORDER bug documented in the
            // banner (their dyn-init thunks read flt_830180B0 527 initialisers before it is
            // written). Written as the console's expression so the zero is a result, not a
            // placeholder -- and so that anyone tempted to "correct" the constants has to
            // read the banner first.
            CGS_ASSERT_AT(mbAllowDivergentBehaviour, "AllowDivergentBehaviour()", CGS_ARTIST_FILE, 11021);   // .cpp 11021

            const f32 lfCrashSlowTargetSpeed = KF_CALCACCEL_MAX_SYMP_CRASH_SPEED;   // flt_8300C958
            const f32 lfCrashSlowMaxAccel    = KF_CALCACCEL_MAX_SYMP_CRASH_ACCEL;      // flt_8300C95C

            lfAcceleration = lfCrashSlowTargetSpeed - lpParam->mfSpeed;
            lfAcceleration = (-lfCrashSlowMaxAccel - lfAcceleration >= 0.0f)
                ? -lfCrashSlowMaxAccel : lfAcceleration;
            lfAcceleration = (lfCrashSlowMaxAccel - lfAcceleration >= 0.0f)
                ? lfAcceleration : lfCrashSlowMaxAccel;
            break;
        }

        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        {
            CGS_ASSERT_AT(mbAllowDivergentBehaviour || lpParam->miBehaviour != 2,
                       "AllowDivergentBehaviour() || "
                       "lpParam->miBehaviour != Param::E_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION", CGS_ARTIST_FILE, 10998);
            CGS_ASSERT_AT(mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic ||
                           lpParam->miBehaviour != 1,
                       "AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic || "
                       "lpParam->miBehaviour != Param::E_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION", CGS_ARTIST_FILE, 10999);
            CGS_ASSERT_AT(mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic ||
                           lpParam->miBehaviour != 3,
                       "AllowDivergentBehaviour() || mbAtStartLineSoProtectRaceCarsFromTraffic || "
                       "lpParam->miBehaviour != Param::E_BEHAVIOUR_FOLLOWING_RACE_CAR", CGS_ARTIST_FILE, 11000);

            if (lpParam->mfStopDist < mTweakValues.GetMinStopDist())
            {
                lfAcceleration = mTweakValues.GetMinAcceleration();
                break;
            }

            f32 lfTargetSpeed = lpParam->mfTargetSpeed * lfSpeedScale;
            // Transcribe fsel's unordered choice as well as its finite clamp.
            lfTargetSpeed = (-lfTargetSpeed >= 0.0f) ? 0.0f : lfTargetSpeed;
            lfTargetSpeed = (lfMaxSpeed - lfTargetSpeed >= 0.0f) ? lfTargetSpeed : lfMaxSpeed;

            lfAcceleration = ((lfTargetSpeed * lfTargetSpeed) -
                              (lpParam->mfSpeed * lpParam->mfSpeed)) /
                             (lpParam->mfStopDist * 2.0f);

            const f32 lfMinAcceleration = mTweakValues.GetMinAcceleration();
            const f32 lfMaxAcceleration = mTweakValues.GetMaxAcceleration();
            lfAcceleration = (lfMinAcceleration - lfAcceleration >= 0.0f) ? lfMinAcceleration : lfAcceleration;
            lfAcceleration = (lfMaxAcceleration - lfAcceleration >= 0.0f) ? lfAcceleration : lfMaxAcceleration;
            break;
        }

        case 6:   // KI_BEHAVIOUR_NORMAL
        {
            f32 lfDesiredSpeed = lfLaneSpeed * lfSpeedScale;
            lfDesiredSpeed = (-lfDesiredSpeed >= 0.0f) ? 0.0f : lfDesiredSpeed;
            lfDesiredSpeed = (lfMaxSpeed - lfDesiredSpeed >= 0.0f) ? lfDesiredSpeed : lfMaxSpeed;

            lfAcceleration = lfDesiredSpeed - lpParam->mfSpeed;

            const f32 lfMinAcceleration = mTweakValues.GetMinNormalAcceleration();
            const f32 lfMaxAcceleration = mTweakValues.GetMaxNormalAcceleration();
            lfAcceleration = (lfMinAcceleration - lfAcceleration >= 0.0f) ? lfMinAcceleration : lfAcceleration;
            lfAcceleration = (lfMaxAcceleration - lfAcceleration >= 0.0f) ? lfAcceleration : lfMaxAcceleration;
            break;
        }

        default:
            CGS_FAIL("Bad state in param behaviour");
            break;
    }

    return lfAcceleration;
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
// The behaviour pre-pass and its helpers. PrecalcBehaviourParams, FindNearestParamInFront,
// UpdateParam_CheckIfNeedToSlow and DoesParamNeedToStopForStopline are all landed below, so
// maParamNeedToSlowData carries a real behaviour and UpdateParams_UpdateBehaviour copies it.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// ARTIST 0x82716040. UpdateParams_PrecalcBehaviourParams calls this after scoring every param;
// the original body gates ring writes by the menu toggle and distance from the saved camera.
void TrafficEntityModule::DEBUG_AddFuzzyLogicData(u32 luParam, VecFloat* lpafFuzzyOutputs)
{
    CGS_ASSERT_AT(lpafFuzzyOutputs != 0, "lpafFuzzyOutputs", KAC_ARTIST_ASSERT_SOURCE, 6711);
    CGS_ASSERT_AT(mpaDEBUGVehicleFuzzyLogic != 0, "mpaDEBUGVehicleFuzzyLogic", KAC_ARTIST_ASSERT_SOURCE, 6712);

    if (!mFuzzyBehaviours.mbDEBUGRenderParamScores)
        return;

    const Vector3 lParamPosition = GetParamTransform(luParam)->GetDeterministicPos();
    const Vector3 lCameraPosition = mFuzzyBehaviours.mDEBUGLastCameraPos;
    const f32 lfDeltaX = lParamPosition.mV.x - lCameraPosition.mV.x;
    const f32 lfDeltaY = lParamPosition.mV.y - lCameraPosition.mV.y;
    const f32 lfDeltaZ = lParamPosition.mV.z - lCameraPosition.mV.z;
    const f32 lfDistanceSquared = lfDeltaX * lfDeltaX + lfDeltaY * lfDeltaY + lfDeltaZ * lfDeltaZ;
    if (!(900.0f > lfDistanceSquared))
        return;

    DEBUG_VehicleFuzzyLogic* lpDebugData =
        &mpaDEBUGVehicleFuzzyLogic[muDEBUGVehicleFuzzyLogicCount];
    for (u32 luRecord = 0; luRecord < 40; ++luRecord)
    {
        if (mpaDEBUGVehicleFuzzyLogic[luRecord].muVehicle == luParam)
        {
            lpDebugData = &mpaDEBUGVehicleFuzzyLogic[luRecord];
            break;
        }
    }
    ++muDEBUGVehicleFuzzyLogicCount;
    if (muDEBUGVehicleFuzzyLogicCount >= 40)
        muDEBUGVehicleFuzzyLogicCount = 0;

    CGS_ASSERT_AT(lpDebugData != 0, "lpDebugData", KAC_ARTIST_ASSERT_SOURCE, 6739);
    lpDebugData->muVehicle = luParam;
    CGS_ASSERT_AT(luParam < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2483);
    Vector3 lRenderPosition = maVehicleTransforms[luParam].Pos();
    lRenderPosition.mV.y += 2.5f;
    lpDebugData->mRenderPosition = lRenderPosition;
    for (u32 luOutput = 0; luOutput < 6; ++luOutput)
        lpDebugData->mafParamOutputScores[luOutput] = lpafFuzzyOutputs[luOutput].GetFloat();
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
                                                              Vector4 lConeA,
                                                              Vector4 lConeB,
                                                              Vector4 lConeC)
{
    CGS_ASSERT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS");
    (void)lpHull;   // r6 is on the console signature; the body never reads it

    Param*               lpParam      = &maParams[luParam];
    ParamNeedToSlowData* lpNeedToSlow = &maParamNeedToSlowData[luParam];

    // 0x82717CD8..0x82717D50 -- the sympathetic-crash HOLD. A param that UpdateParams_TryStart
    // SympatheticCrashing put into SLOWING_FOR_CRASH keeps that behaviour, and its current stop
    // distance and target speed, for as long as its latched target still resolves to a live
    // position; the moment it does not, the param drops back to NORMAL and re-enters the fuzzy
    // scoring below. Without this arm the crash decision was overwritten by NORMAL on the very
    // next decision frame, so it could never last more than one frame.
    //
    // [crash-surface wave 2026-08-28] THE GATE THAT STOOD HERE WAS STALE. It read
    // "GetSympCrashingTargetPos @0x82708C10 is an ARTIST export hole (no body)" -- but the
    // per-function export exists (77 asm lines) and every member it reads was already homed.
    // Body now in _wT2_06.cpp.
    //
    // ⚠️ THE OUT-POSITION IS DELIBERATELY DISCARDED. The console passes a stack Vector3
    // (var_160) and never reads it back: `b loc_827185AC` leaves for the function tail straight
    // after the three stores. Only the BOOL matters here -- the call is a liveness test, not a
    // steering input. Do not "fix" this into an aim point.
    if (lpParam->miBehaviour == Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH)
    {
        Vector3 lTargetPos;
        if (GetSympCrashingTargetPos(lpParam->mSympCrashTarget, &lTargetPos))
        {
            CGS_ASSERT_AT(mbAllowDivergentBehaviour, "AllowDivergentBehaviour()", CGS_ARTIST_FILE, 11415);   // .cpp 11415

            lpNeedToSlow->miBehaviour   = Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH; // 0x82717D38
            lpNeedToSlow->mfStopDist    = lpParam->mfStopDist;                   // 0x82717D40
            lpNeedToSlow->mfTargetSpeed = lpParam->mfTargetSpeed;                // 0x82717D48
            return;                                                             // 0x82717D4C
        }

        lpNeedToSlow->miBehaviour = Param::KI_BEHAVIOUR_NORMAL;   // 0x82717D50
    }

    if (mbAllowDivergentBehaviour)
    {
        const Vehicle* lpVehicle = GetVehicle(luParam);
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical())
        {
            const Vehicle::Manoeuvre leManoeuvre = lpVehicle->GetCurrentManoeuvre();

            if (leManoeuvre == Vehicle::E_MANOEUVRE_GIVE_UP)
            {
                // 0x82717DE0..0x82717EB8 -- a given-up car close enough to its param just stops.
                const Vector3 lVehiclePos = GetVehicleTransform(luParam).Pos();
                const Vector3 lDiff       = GetParamTransform(luParam)->GetLerpedPos() - lVehiclePos;

                if (Magnitude(lDiff) <= KF_PRECALC_MIN_DIST_FOR_STOP)
                {
                    lpNeedToSlow->miBehaviour   = Param::KI_BEHAVIOUR_NORMAL;
                    lpNeedToSlow->mfStopDist    = 0.0f;
                    lpNeedToSlow->mfTargetSpeed = 0.0f;
                    return;
                }
            }
            else if (leManoeuvre == Vehicle::E_MANOEUVRE_STUCK_REVERSE)
            {
                // 0x82717DA8..0x82717DDC
                lpNeedToSlow->miBehaviour   = 2;
                lpNeedToSlow->mfStopDist    = KF_PRECALC_DIST_TO_CHANGE_SPEED;
                lpNeedToSlow->mfTargetSpeed =
                    (lpParam->mfRandomVal + 1.0f) * KF_PRECALC_MIN_DRIVE_AROUND_SPEED;
                return;
            }
        }
    }

    CGS_ASSERT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS");

    // 0x82717EDC..0x82717F24 -- cache the param position for the debug render, then score.
    mFuzzyBehaviours.DEBUGSetCurrentParamPos(GetParamTransform(luParam)->GetDeterministicPos());

    VecFloat lafScores[KU_PARAM_NUM_BEHAVIOUR_SCORES];
    mFuzzyBehaviours.ProcessParamRules(lafScores, lConeA, lConeB, lConeC);
    DEBUG_AddFuzzyLogicData(luParam, lafScores);

    if (mbAtStartLineSoProtectRaceCarsFromTraffic)
    {
        lafScores[0] = SplatLane(0.0f);   // 0x82717F4C
    }

    // 0x82717F58..0x827180F8 -- the crash-slider cap, or the junction-FUP / physical-traffic
    // suppression of the drive-around score when the slider is not running.
    const bool lbCapScores =
        mbDEBUGTestSympCrash ||
        (mfCrashSliderFinalValue > KF_CRASHSLIDER_HOLLYWOOD_ACTION_THRESHOLD && mbAllowDivergentBehaviour);

    if (lbCapScores)
    {
        const VecFloat lfCap = SplatLane(1.0f - mfCrashSliderFinalValue);

        lafScores[1] = VecFloat(__vminfp(lfCap.GetVector(), lafScores[1].GetVector()));
        lafScores[0] = VecFloat(__vminfp(lfCap.GetVector(), lafScores[0].GetVector()));
        lafScores[2] = VecFloat(__vminfp(lfCap.GetVector(), lafScores[2].GetVector()));

        if (meGameMode != -1)
        {
            lafScores[3] = SplatLane(0.0f);
        }
    }
    else if (!NeedToTakeActionAgainstJunctionFUP() &&
             maTrafficPhysicsInfoListBits.CountSetBits() >= KU_PARAM_BUSY_PHYSICAL_TRAFFIC_COUNT)
    {
        lafScores[0] = SplatLane(0.0f);
    }

    // 0x827180FC..0x8271816C -- pick the highest score; a winner has to beat the running best
    // by more than 0.05, which is added to the best as it is taken.
    s32 liNewAction = 0;
    f32 lfBestScore = 0.0f;
    for (u32 luScore = 0; luScore < KU_PARAM_NUM_BEHAVIOUR_SCORES; ++luScore)
    {
        const f32 lfScore = lafScores[luScore].GetFloat();
        if (lfScore > lfBestScore)
        {
            liNewAction = static_cast<s32>(luScore);
            lfBestScore = lfScore + 0.05f /* 0x820047C8 */;
        }
    }

    CGS_ASSERT_AT(liNewAction >= 0, "liNewAction >= 0", CGS_ARTIST_FILE, 11580);

    const f32 lfLaneSpeed = mfSpeedMultiplier * lpSection->mfSpeed;   // +0x72880 * section+0x24

    switch (liNewAction)
    {
    case 0:   // DRIVE_AROUND_OBSTRUCTION (0x827181E8)
        CGS_ASSERT(mbAllowDivergentBehaviour, "Decided to DRIVE_AROUND_OBSTRUCTION online");

        lpNeedToSlow->miBehaviour   = 2;
        lpNeedToSlow->mfStopDist    = KF_PRECALC_DIST_TO_CHANGE_SPEED;
        lpNeedToSlow->mfTargetSpeed =
            (lpParam->mfRandomVal + 1.0f) * KF_PRECALC_MIN_DRIVE_AROUND_SPEED;
        break;

    case 1:   // STOP_FOR_PLAYER (0x8272725C)
    {
        CGS_ASSERT(mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic,
                   "Decided to STOP_FOR_PLAYER online");

        const f32 lfRCDistance        = lConeA.mV.x;
        const f32 lfStopForPlayerDist = lfRCDistance - mTweakValues.GetRaceCarStopDist();

        lpNeedToSlow->mfTargetSpeed = 0.0f;
        lpNeedToSlow->miBehaviour   = 1;
        lpNeedToSlow->mfStopDist    = (lfStopForPlayerDist > 0.0f) ? lfStopForPlayerDist : 0.0f;
        break;
    }

    case 2:   // FOLLOW_PLAYER (0x827182FC)
    {
        CGS_ASSERT(mbAllowDivergentBehaviour || mbAtStartLineSoProtectRaceCarsFromTraffic,
                   "Decided to FOLLOW_PLAYER online");

        const f32 lfRCDistance       = lConeA.mV.x;
        const f32 lfNPDistance       = lConeB.mV.y;
        const f32 lfRCSpeedInOurLane = lConeB.mV.w;

        const f32 lfRaw              = lfRCDistance - mTweakValues.GetRaceCarStopDist();
        const f32 lfFollowPlayerDist = (lfRaw > 0.0f) ? lfRaw : 0.0f;
        const f32 lfTargetSpeed1     = lfNPDistance * mTweakValues.GetGapClosingFactor();
        const f32 lfTargetSpeed2     = (lpParam->mfSpeed < lfRCSpeedInOurLane)
                                           ? lpParam->mfSpeed
                                           : lfRCSpeedInOurLane;
        const f32 lfTargetSpeed      = (lfTargetSpeed2 > lfTargetSpeed1) ? lfTargetSpeed2
                                                                        : lfTargetSpeed1;

        lpNeedToSlow->miBehaviour   = 3;
        lpNeedToSlow->mfStopDist    = lfFollowPlayerDist;
        lpNeedToSlow->mfTargetSpeed = (lfTargetSpeed < lfLaneSpeed) ? lfTargetSpeed : lfLaneSpeed;
        break;
    }

    case 3:   // STOP AT THE STOPLINE (0x82718494)
    {
        const f32 lfTLDistance = lConeB.mV.x;

        lpNeedToSlow->mfTargetSpeed = 0.0f;
        lpNeedToSlow->miBehaviour   = 4;
        lpNeedToSlow->mfStopDist =
            lfTLDistance - mTweakValues.GetStoplineVariation() * lpParam->mfRandomVal;
        break;
    }

    case 4:   // QUEUE BEHIND THE PARAM IN FRONT (0x82718430)
    {
        const Param* lpNextParam = GetParam(lpNeedToSlow->muParamInFront);

        const f32 lfNPDistance   = lConeB.mV.y;
        const f32 lfTargetSpeed1 = mTweakValues.GetGapClosingFactor() * lfNPDistance;
        const f32 lfTargetSpeed2 = (lpParam->mfSpeed < lpNextParam->mfSpeed)
                                       ? lpParam->mfSpeed
                                       : lpNextParam->mfSpeed;
        const f32 lfTargetSpeed  = (lfTargetSpeed2 > lfTargetSpeed1) ? lfTargetSpeed2
                                                                     : lfTargetSpeed1;

        lpNeedToSlow->miBehaviour   = 5;
        lpNeedToSlow->mfStopDist    = lfNPDistance;
        lpNeedToSlow->mfTargetSpeed = (lfTargetSpeed < lfLaneSpeed) ? lfTargetSpeed : lfLaneSpeed;
        break;
    }

    case 5:   // NORMAL (0x827184D8)
        lpNeedToSlow->miBehaviour   = Param::KI_BEHAVIOUR_NORMAL;
        lpNeedToSlow->mfTargetSpeed = lfLaneSpeed;
        lpNeedToSlow->mfStopDist    = rw::math::fpu::MAX_FLOAT;
        break;

    default:
        CGS_FAIL("Unknown param action");
        break;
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
u32 TrafficEntityModule::FindNearestParamInFront(u32 luParam, f32 lfMaxDist,
                                                 f32* lpfOutDist) const
{
    CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 11855);
    CGS_ASSERT_AT(lpfOutDist != 0, "lpfOutDistance", CGS_ARTIST_FILE, 11856);

    u32 luNearestParam = KU_INVALID_PARAM;
    f32 lfNearestDist  = lfMaxDist;

    const Param*   lpParam   = &maParams[luParam];
    const u32      luHull    = lpParam->muHullIndex;
    const u32      luSection = lpParam->muSectionIndex;
    const Hull*    lpHull    = GetHull(luHull);
    const Section* lpSection = lpHull->GetSection(luSection);

    // 1) the list successor, if it is still on our own section (0x827251B0).
    const u32 luNextParam = maParamListNodes[luParam].muNextParam;
    if (luNextParam != KU_INVALID_PARAM)
    {
        const Param* lpNextParam = &maParams[luNextParam];
        if (lpNextParam->muHullIndex == lpParam->muHullIndex &&
            lpNextParam->muSectionIndex == lpParam->muSectionIndex)
        {
            const f32 lfDistance = lpSection->CalcSignedDistanceAlongSection(
                lpParam->mfParamAlong, lpParam->muCurrentSegment,
                lpNextParam->mfParamAlong, lpNextParam->muCurrentSegment,
                lpHull->GetRungLengthsForSection(luSection));

            CGS_ASSERT(lfDistance >= 0.0f, "lfDistance >= 0.0f");

            if ((lpNextParam->mfBackDist + lfDistance) < lfMaxDist)
            {
                lfNearestDist  = lpNextParam->mfBackDist + lfDistance;
                luNearestParam = luNextParam;
            }
        }
    }

    // Distance from us to the end of our own lane; every later candidate measures from it.
    const f32 lfDistToEndOfSection =
        lpSection->CalcDistanceFromEndOfSection(lpParam->mfParamAlong, lpParam->muCurrentSegment,
                                                lpHull->GetRungLengthsForSection(luSection));

    if (lfDistToEndOfSection < lfMaxDist)
    {
        u16 lauExtraHullsToCheck[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        u8  lauExtraSectionsToCheck[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        f32 lafExtraDistances[KU_FIND_NEAREST_MAX_EXTRA_SECTIONS];
        u32 luNumExtraSectionsToCheck = 0;

        u16 lauMergingHullsToCheck[KU_FIND_NEAREST_MAX_MERGING_SECTIONS];
        u8  lauMergingSectionsToCheck[KU_FIND_NEAREST_MAX_MERGING_SECTIONS];
        u32 luNumMergingSectionsToCheck = 0;

        // 2) every forward section of our own (0x82725238..0x827254B0).
        for (u32 luForward = 0; luForward < 3; ++luForward)
        {
            const u32 luNextHull = lpSection->mauForwardHulls[luForward];
            if (luNextHull == KU_INVALID_HULL)
            {
                continue;
            }

            const u32 luNextSection = lpSection->mauForwardSections[luForward];
            CGS_ASSERT_AT(luNextSection != KU_INVALID_SECTION, "luNextSection != KU_INVALID_SECTION", CGS_ARTIST_FILE, 11925);

            const HullRuntime* lpNextHullRuntime = GetHullRuntimeSafe(luNextHull);
            if (lpNextHullRuntime != 0)
            {
                const u32 luFirstParam = lpNextHullRuntime->GetFirstParamInSection(luNextSection);
                if (luFirstParam != KU_INVALID_PARAM)
                {
                    const Hull*    lpFwdHull2    = GetHull(luNextHull);
                    const Section* lpFwdSection2 = lpFwdHull2->GetSection(luNextSection);
                    const Param*   lpFwdParam    = &maParams[luFirstParam];

                    const f32 lfDistance =
                        lpFwdSection2->CalcDistanceAlongSection(
                            lpFwdParam->mfParamAlong, lpFwdParam->muCurrentSegment,
                            lpFwdHull2->GetRungLengthsForSection(luNextSection)) +
                        lfDistToEndOfSection;

                    CGS_ASSERT(lfDistance >= 0.0f, "lfDistance >= 0.0f");

                    if ((lpFwdParam->mfBackDist + lfDistance) < lfNearestDist)
                    {
                        lfNearestDist  = lpFwdParam->mfBackDist + lfDistance;
                        luNearestParam = luFirstParam;
                    }
                }
            }

            const Hull*    lpFwdHull    = GetHull(luNextHull);
            const Section* lpFwdSection = lpFwdHull->GetSection(luNextSection);

            // 2a) book that section's own forward sections for pass 3.
            if ((lpFwdSection->mfLength + lfDistToEndOfSection) < lfMaxDist)
            {
                for (u32 luExtra = 0; luExtra < 3; ++luExtra)
                {
                    if (lpFwdSection->mauForwardHulls[luExtra] == KU_INVALID_HULL)
                    {
                        continue;
                    }

                    CGS_ASSERT_AT(luNumExtraSectionsToCheck < KU_FIND_NEAREST_MAX_EXTRA_SECTIONS,
                               "luNumExtraSectionsToCheck < KU_FIND_NEAREST_MAX_EXTRA_SECTIONS", CGS_ARTIST_FILE, 11970);

                    lauExtraHullsToCheck[luNumExtraSectionsToCheck] =
                        lpFwdSection->mauForwardHulls[luExtra];
                    lauExtraSectionsToCheck[luNumExtraSectionsToCheck] =
                        lpFwdSection->mauForwardSections[luExtra];
                    lafExtraDistances[luNumExtraSectionsToCheck] =
                        lpFwdSection->mfLength + lfDistToEndOfSection;
                    ++luNumExtraSectionsToCheck;
                }
            }

            // 2b) and its merging (backward) sections, but only from close in.
            if (lfDistToEndOfSection < KF_PARAM_MIN_MERGE_DISTANCE)
            {
                for (u32 luMerge = 0; luMerge < 3; ++luMerge)
                {
                    const u32 luMergerHull = lpFwdSection->mauBackwardHulls[luMerge];
                    if (luMergerHull == KU_INVALID_HULL)
                    {
                        continue;
                    }

                    const u32 luMergerSection = lpFwdSection->mauBackwardSections[luMerge];
                    CGS_ASSERT_AT(luMergerSection != KU_INVALID_SECTION,
                               "luMergerSection != KU_INVALID_SECTION", CGS_ARTIST_FILE, 11989);
                    CGS_ASSERT_AT(luNumMergingSectionsToCheck < KU_FIND_NEAREST_MAX_MERGING_SECTIONS,
                               "luNumMergingSectionsToCheck < KU_FIND_NEAREST_MAX_MERGING_SECTIONS", CGS_ARTIST_FILE, 11990);

                    if (luMergerSection != luSection || luMergerHull != luHull)
                    {
                        lauMergingHullsToCheck[luNumMergingSectionsToCheck] =
                            static_cast<u16>(luMergerHull);
                        lauMergingSectionsToCheck[luNumMergingSectionsToCheck] =
                            static_cast<u8>(luMergerSection);
                        ++luNumMergingSectionsToCheck;
                    }
                }
            }
        }

        // 3) the booked extra sections (0x827254D0..0x8272573C).
        for (u32 luExtra = 0; luExtra < luNumExtraSectionsToCheck; ++luExtra)
        {
            const u32 luExtraHull    = lauExtraHullsToCheck[luExtra];
            const u32 luExtraSection = lauExtraSectionsToCheck[luExtra];
            const f32 lfDistToThem   = lafExtraDistances[luExtra];

            const HullRuntime* lpExtraHullRuntime = GetHullRuntimeSafe(luExtraHull);
            if (lpExtraHullRuntime == 0)
            {
                continue;
            }

            const u32 luFirstParam = lpExtraHullRuntime->GetFirstParamInSection(luExtraSection);
            if (luFirstParam == KU_INVALID_PARAM)
            {
                continue;
            }

            const Hull*    lpExtraHull2   = GetHull(luExtraHull);
            const Section* lpExtraSection = lpExtraHull2->GetSection(luExtraSection);
            const Param*   lpExtraParam   = &maParams[luFirstParam];

            const f32 lfDistance =
                lpExtraSection->CalcDistanceAlongSection(
                    lpExtraParam->mfParamAlong, lpExtraParam->muCurrentSegment,
                    lpExtraHull2->GetRungLengthsForSection(luExtraSection)) +
                lfDistToThem;

            CGS_ASSERT(lfDistance >= 0.0f, "lfDistance >= 0.0f");

            if ((lpExtraParam->mfBackDist + lfDistance) < lfNearestDist)
            {
                lfNearestDist  = lpExtraParam->mfBackDist + lfDistance;
                luNearestParam = luFirstParam;
            }
        }

        // 4) the merging sections (0x82725760..0x82725860). A param already stopped at a
        //    light (behaviour 4) below 5 m/s does not count.
        for (u32 luMerge = 0; luMerge < luNumMergingSectionsToCheck; ++luMerge)
        {
            const u32 luMergerHull    = lauMergingHullsToCheck[luMerge];
            const u32 luMergerSection = lauMergingSectionsToCheck[luMerge];

            CGS_ASSERT_AT(!(luMergerHull == lpParam->muHullIndex &&
                         luMergerSection == lpParam->muSectionIndex),
                       "!( lauMergingHullsToCheck[luMergingSection] == lpParam->muHullIndex && "
                       "lauMergingSectionsToCheck[luMergingSection] == lpParam->muSectionIndex )", CGS_ARTIST_FILE, 12050);

            f32 lfDistFromEnd = 0.0f;
            const u32 luMergingParam = FindFirstParamAfterPos(luMergerHull, luMergerSection,
                                                              lfDistToEndOfSection,
                                                              &lfDistFromEnd);
            if (luMergingParam == KU_INVALID_PARAM)
            {
                continue;
            }

            const f32 lfDistance = lfDistToEndOfSection - lfDistFromEnd;
            CGS_ASSERT(lfDistance >= 0.0f, "lfDistance >= 0.0f");

            const Param* lpMergingParam = &maParams[luMergingParam];
            if ((lpMergingParam->mfBackDist + lfDistance) < lfNearestDist &&
                (lpMergingParam->miBehaviour != 4 ||
                 lpMergingParam->mfSpeed >= KF_PARAM_MIN_SPEED_FOR_STOPPED_AT_LIGHTS))
            {
                lfNearestDist  = lpMergingParam->mfBackDist + lfDistance;
                luNearestParam = luMergingParam;
            }
        }
    }

    *lpfOutDist = lfNearestDist;
    return luNearestParam;
}
}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_04.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_04.cpp -- the driving-traffic vehicle/scene wire.
//
//   TrafficEntityModule::UpdateVehicles_CreateNewVehicles @0x8273A308  PARTIAL
//   TrafficEntityModule::UpdateVehicles                   @0x82744F58  PARTIAL
//   TrafficEntityModule::CacheRaceCarState                @0x827185D0  (EXPORT HOLE)
//   TrafficEntityModule::GenerateSceneUpdateEvents        @0x8273B568
//   TrafficEntityModule::UpdateLerpedParamTransforms      @0x82739CD8  (EXPORT HOLE)
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_05.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_05.cpp
//
//   TrafficEntityModule::UpdateParams_DoTimeSlicedLogic @0x82743FE8  (asm, hole closed wave3 r2)
// ============================================================================

namespace BrnTraffic
{
namespace
{
// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

// (fold: an identical definition of TrafficDiagStream was dropped here -- this TU defines it once, above)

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT2_06.cpp (wave T2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT2_06.cpp -- THE CRASH SURFACE: what traffic reacts to, and
// the two reactions.
//
//   TrafficEntityModule::UpdateParams_BuildListOfCrashingThings   @0x82737270
//   TrafficEntityModule::UpdateParams_TryAvoidCrashing            @0x82716948
//   TrafficEntityModule::UpdateParams_TryStartSympatheticCrashing @0x827165D8
//
// These three were DECLARED in BrnTrafficEntityModule.h and defined NOWHERE; their live call
// sites in _wT2_02.cpp's UpdateParams logged a missing leg instead. The park note there read
// "crash surface, wave 3 (needs the gated CrashingThingData list)" -- STALE on every count:
// CrashingThingData has been homed in BrnTrafficEntityModule.h since wave T2, both
// Array<CrashingThingData,168> accessors have been committed since 2026-07-04
// (Array_CrashingThingData_168.cpp), and IsPointWithinSquishedCone -- the geometric core of
// both consumers -- landed with wave T3. The producer's OWN list is a plain stack local
// UpdateParams clears; nothing was ever gating it but the note.
//
// The producer/consumer contract, straight off the ARTIST asm:
//   BuildListOfCrashingThings fills an Array<CrashingThingData,168> from THREE sources --
//     (1) every alive+physical traffic vehicle that is crashing, or (with the junction-FUP
//         score up) is stopped near the physical centre;
//     (2) every active race car that is crashing (or either debug force);
//     (3) in showtime, every flagged entry of the showtime vehicle list.
//   TryAvoidCrashing then SWERVES a param whose forward cone contains one of them
//     (miBehaviour = 2, DRIVING_AROUND_OBSTRUCTION);
//   TryStartSympatheticCrashing CHAIN-CRASHES a param whose cone contains one
//     (miBehaviour = 0, SLOWING_FOR_CRASH, plus the target id in mSympCrashTarget).
//
// TUNING CONSTANTS. The two .data lane blocks these bodies read are dynamically initialised,
// so their values are not in the pseudocode. Both are recovered from their dyn-init thunks in
// the ARTIST image, and the DecFIGS PS3 build NAMES them (X360 leaves them `unk_`):
//   unk_8300CAD0 == BrnTraffic::KF_JUNCTION_FUP_MAX_RADIUS_SQ
//        dyn-init @0x82C65D08: splat(flt_8200D4E4 == 3600.0f) == 60 m squared.
//   unk_8300CC40 == BrnTraffic::kfSympCrash_MaxDistFromCameraSq_
//                                MaxDistFromCameraShowTimeSq_ZW
//        dyn-init @0x82C66ED8: lane0 = flt_820BA810 == 1600.0f (40 m^2),
//                              lane1 = flt_820BA4B8 == 10000.0f (100 m^2), lanes 2/3 = 0.
//   flt_820BA8F8 == 6.0f, flt_820BA5E4 == 10.0f (both read out of .rdata).
// The X360 lane->case mapping agrees with the PS3 name: showtime takes lane 1.
//
// FLAG (pre-existing, behaviour-neutral, NOT changed here). The ARTIST FastBitArray the SoA
// vehicle sets use reports its capacity as 600, not 601: TryAvoidCrashing's inlined IsBitSet
// range assert streams "max bits: 600" (`li r4, 0x258` @0x82716A3C) and
// BuildListOfCrashingThings' iterator parks at 600 (`li r10, 0x258` @0x82737420). This tree
// models VehicleSoaData::KU_MAX_VEHICLES as 601 (the DecFIGS DWARF value), which is the same
// ten 64-bit fields and the same bytes; only End() differs, and bit 600 is never set because
// the flat vehicle index space is KU_MAX_TOTAL_TRAFFIC == 600. The bound asserts below use
// the console's own 600 (KU_MAX_TOTAL_TRAFFIC) so they fire where the console's fire.
//
// Layout is host-native: every member is reached by name; the console displacements in the
// comments only attest which member a line resolves to.
// ============================================================================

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
}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT3_00.cpp (wave T3) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT3_00.cpp -- PHYSICAL TRAFFIC keystone leaves.
// The three tiny shared accessors every other wave-T3 cluster calls.
//
//   TrafficEntityModule::GetVehicle(u32) const                 DWARF :1230 (ICF twin of :1227)
//   TrafficEntityModule::GetTrafficPhysicsInfoForVehicl  @0x82714500 (153)
//   TrafficEntityModule::GetCarAssetAttribKey            @0x8273EFC8 (59)
//   TrafficEntityModule::CalculateInitialPhysicalState   @0x8271DD30 (96)
// ============================================================================

namespace BrnTraffic
{
    // (GetVehicle(u32 luIndex) const is header-inline: BrnTrafficEntityModule.h.)

    // @0x82714500 (153). DWARF :1242 `TrafficPhysicsInfo* GetTrafficPhysicsInfoForVehicle(u32)`
    // -- the ledger/X360 symbol truncates the name, which is the spelling kept here.
    // Six baked asserts, at the console's own file/lines (BrnTrafficEntityModule.h
    // :2500 / :2501 / :2504 / :2505 / :2506 / :2510, plus the inlined GetVehicle :2459 twice
    // and the BitArray.h:203 index message).
    // GetPhysicalPartsIndex returns int8_t (DWARF BrnTrafficVehicle.h:387): the callee hands back
    // the loaded byte and this caller sign-extends it (0x827145C4 extsb).
    TrafficPhysicsInfo* TrafficEntityModule::GetTrafficPhysicsInfoForVehicl(u32 luVehicle)
    {
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2500);
        CGS_ASSERT_AT(GetVehicle(luVehicle)->IsPhysical(), "GetVehicle( luVehicle )->IsPhysical()", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2501);

        const s32 liPartsIndex = GetVehicle(luVehicle)->GetPhysicalPartsIndex();
        CGS_ASSERT_AT(liPartsIndex >= 0, "liPartsIndex >= 0", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2504);
        CGS_ASSERT_AT(liPartsIndex < static_cast<s32>(KU_MAX_PHYSICAL_TRAFFIC_VEHICLES),
                   "liPartsIndex < (int32_t)KU_MAX_PHYSICAL_TRAFFIC_VEHICLES", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2505);
        CGS_ASSERT_AT(maTrafficPhysicsInfoListBits.IsBitSet(static_cast<u32>(liPartsIndex)),
                   "maTrafficPhysicsInfoListBits.IsBitSet( liPartsIndex )", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2506);

        TrafficPhysicsInfo* lpPhysicsInfo = &maTrafficPhysicsInfoList[liPartsIndex];

        // 0x8271472C `lhz 0x100A` + `extsh` + `cmpw`: the record's owning-vehicle halfword,
        // SIGN-extended, against luVehicle. The assert text names the DWARF's miVehicleIndex.
        CGS_ASSERT_AT(static_cast<s32>(static_cast<s16>(lpPhysicsInfo->muOwningVehicleIndex))
                       == static_cast<s32>(luVehicle),
                   "lpPhysicsInfo->miVehicleIndex == (int32_t)luVehicle", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2510);
        return lpPhysicsInfo;
    }

    // The const twin (DWARF :1245). One console body serves both.
    const TrafficPhysicsInfo* TrafficEntityModule::GetTrafficPhysicsInfoForVehicl(u32 luVehicle) const
    {
        return const_cast<TrafficEntityModule*>(this)->GetTrafficPhysicsInfoForVehicl(luVehicle);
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
        // 0x8271DD60 loads the transform row at +0x20 (zAxis == At()) and 0x8271DD7C scales it
        // by GetSpeed's broadcast lane.
        lOutInitialVelocity = rw::math::vpu::Mult(lVehicleTransform.At(),
                                                  lpInVehicle->GetSpeed().GetFloat());

        lOutAngularVelocity.SetZero();

        *lpuOutAttribsId = 0;

        CGS_ASSERT(lpInVehicle->IsAlive(), "IsAlive()");
        const VehicleTypeRuntime* lpVehicleTypeRuntime =
            GetVehicleTypeRuntime(lpInVehicle->GetVehicleType());

        // lOutTransform = Matrix44AffineFromTranslation( mBBoxOffset ) * lVehicleTransform.
        // The console emits the GENERIC affine product with the translation matrix's constant
        // rows unfolded (0x8271DE20..0x8271DE98), which is why the first three result rows are
        // the source rows and only the translation row picks the offset up in vehicle axes.
        // ⚠️ SIGN: the read-back (HandleExternalResponses) applies Negate(mBBoxOffset). Adding
        // here and subtracting there is the round trip; flipping either makes every promoted
        // car jump by the bbox offset on its first physical frame.
        // FLAG: rw::math::vpu has no Matrix44AffineFromTranslation on this tree; the identity
        // seed plus the offset row IS that helper (the console's three constant rows are
        // vspltisw/vcfsx-built at 0x8271DDE8..0x8271DE28, its fourth is the raw mBBoxOffset load).
        Matrix44Affine lBBoxTranslate;
        lBBoxTranslate.SetIdentity();
        lBBoxTranslate.wAxis = lpVehicleTypeRuntime->GetBBoxOffset();

        lOutTransform = rw::math::vpu::Mult(lBBoxTranslate, lVehicleTransform);
    }
}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT3_01.cpp (wave T3) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT3_01.cpp -- cluster C1: WORLD-SIDE PROMOTION.
// The five-step chain that turns a driving traffic car into a physics body request.
//
//   TrafficEntityModule::SendPhysicalRequests           @0x8274C510 (96)   DWARF :1569
//   TrafficEntityModule::SafeRequestMakeVehiclePhysical @0x8274AFD0 (234)  DWARF :1572
//   TrafficEntityModule::MakeVehiclePhysical            @0x82747200 (162)  DWARF :1575
//   TrafficEntityModule::AddVehicleToPhysics            @0x827425B0 (462)  DWARF :1405
//   TrafficEntityModule::RecordTrafficVehicleIsPhysical @0x82720EC0 (188)  DWARF :1170
//
// None of the five is in the LegacySrc reference; ARTIST pseudocode + asm are the only sources.
// Every X360 displacement quoted below is reached BY NAME, never by offset.
// ============================================================================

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
// muOwningVehicleIndex @+0x100A gives +4060 = mfSteeringDirection (:190) and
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
        TrafficCrashInfo* lpCrashInfo = &maNewCrashedVehicles.GetItem(luCrashedVehicle);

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
void TrafficEntityModule::GenerateCrashedVehicleEvents(BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5125);

    for (u32 luIndex = 0; luIndex < maNewCrashedVehicles.GetLength(); ++luIndex)
    {
        const TrafficCrashInfo& lrCrashInfo = maNewCrashedVehicles.GetItem(luIndex);

        // 0x827201BC..0x82720268 -- a TRIPWIRE on ordering, not a gate: by the time PreScene
        // runs, PostPhysics' GenerateVehicleCrashedEvents should have cleared every flag.
        // Streamed: "We forgot to tell the crash module about " << index << ", vehicle flags = "
        // << flags.
        CGS_ASSERT(!lrCrashInfo.mbNeedsToBeSentToCrashModule,
                   "We forgot to tell the crash module about ");

        const u32 luVehicle = EntityIndexOf(lrCrashInfo.mVictimId);
        CGS_ASSERT_AT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 5136);

        Vehicle* const lpVehicle = GetVehicle(luVehicle);

        // 0x827202A8..0x827202BC -- the vehicle's own liveness, read off its flag byte.
        if (!lpVehicle->IsAlive())
        {
            continue;
        }

        // 0x827202C0 -- the key the whole registration is done under.
        const CgsSceneManager::VolumeInstanceId lVolumeInstanceId =
            MakeTrafficVolumeInstanceId(luVehicle);

        // ---- the species-dispatched PARAM liveness test -------------------------------
        bool lbParamStillLive = false;                                          // `mr r28, r20`

        if (luVehicle < KU_MAX_STANDARD_TRAFFIC)                                // 0x827202E8
        {
            const Param* const lpParam = GetParam(luVehicle);                   // maParams[idx]

            if (lpParam->IsAlive() && !lpParam->IsDying() &&
                !lpParam->ShouldBeRemoved() && !lpParam->IsZombie())
            {
                // 0x82720330..0x827203AC. Streamed: "Param/vehicle got into a bizarre state:"
                // << index << ", vehicle flags = " << flags.
                CGS_ASSERT(lpVehicle->IsAlive(), "Param/vehicle got into a bizarre state:");
                lbParamStillLive = true;                                        // `mr r28, r21`
            }
        }
        else if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STATIC)     // 0x827203C0
        {
            const StaticTrafficParam* const lpParam = GetStaticTrafficParamFromFullV(luVehicle);

            // Same four bits, in the console's own order for this arm (0x827203D8 alive,
            // 0x827203E4 dying, 0x827203F0 zombie, 0x827203FC should-be-removed).
            if (lpParam->IsAlive() && !lpParam->IsDying() &&
                !lpParam->IsZombie() && !lpParam->ShouldBeRemoved())
            {
                lbParamStillLive = true;
            }
        }
        else if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_TRAILER)    // 0x82720418
        {
            // 0x82720420..0x8272043C -- a trailer has no param of its own; the vehicle answers.
            lbParamStillLive = GetVehicle(luVehicle)->IsAlive();
        }
        else
        {
            CGS_FAIL("Vehicle has unsupported species");
        }

        if (!lbParamStillLive)                                                  // 0x82720498
        {
            continue;
        }

        // ---- (a) it is ALREADY registered: just re-group and re-cache it ----------------
        if (lpVehicle->IsCollidable())                                          // 0x827204D0
        {
            lpOutput->GetSceneInputInterface()->SetVolumeInstanceCullingGroup(
                lVolumeInstanceId, KI_CULLING_GROUP_CRASHED_TRAFFIC);           // li r31, 3

            lpOutput->GetSceneInputInterface()->AddVolumeInstanceForCaching(
                lVolumeInstanceId,
                CgsSceneManager::SceneManagerIO::E_ADD_TO_CACHE_MANAGER_AS_NON_CACHED); // li r31, 1
            continue;
        }

        // ---- (b) register one from scratch ----------------------------------------------
        CGS_ASSERT(lpVehicle->IsAlive(), "IsAlive()");                          // 0x82720518

        const CgsSceneManager::VolumeId lVolumeId(
            static_cast<u64>(KU_HACK_BASE_VOLUME_ID + lpVehicle->GetVehicleType()));

        // ⚠️ THE RAW VEHICLE TRANSFORM. UpdateCollidableVehicles' own AddVolumeInstance moves
        // the translation row to TransformPoint(transform, mBBoxOffset) first; this site does
        // NOT (0x82720558 hands GetVehicleTransform's result straight to r6). Reproduced as the
        // console has it.
        const Matrix44Affine lTransform = GetVehicleTransform(luVehicle);

        lpOutput->GetSceneInputInterface()->AddVolumeInstance(
            lVolumeInstanceId, lVolumeId, lTransform);                          // 0x82720574

        // 0x8272057C..0x827205E0 -- the swept padding: the car's own At axis times the distance
        // it covers this frame. Same three factors UpdateCollidableVehicles uses.
        const Vector3 lPadding =
            lTransform.At() * (lpVehicle->GetSpeed().GetFloat() * mfSimTimeStepVec.mV.x);

        lpOutput->GetSceneInputInterface()->AddForCollision(
            lVolumeInstanceId,
            static_cast<CgsSceneManager::SceneManagerIO::InEventAddForCollision::CullingGroup>(
                KI_CULLING_GROUP_CRASHED_TRAFFIC),                              // event +0x18 = 3
            rw::physics::ACTIVE_BODY,                                           // event +0x1C = 4
            lPadding,
            CgsSceneManager::SceneManagerIO::E_ADD_TO_CACHE_MANAGER_AS_NON_CACHED); // +0x1D = 1

        // 0x82720674..0x8272069C -- SetCollidable takes an ITERATOR, and this site has none to
        // hand it, so the console builds an ORPHAN one on the stack: {miIndex = luVehicle,
        // mpxSourceMasks = 0, mxMask = 1 << (luVehicle & 63)}. That is the DWARF's
        // FastBitArray<601>::Iterator::ConstructOrphan(int) (CgsFastBitArray.h:211), recovered
        // for this site.
        CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator lItVehicle;
        lItVehicle.ConstructOrphan(static_cast<s32>(luVehicle));

        lpVehicle->SetCollidable(true, lItVehicle, mVehicleSoaData);
    }

    // 0x827206B8..0x827206C0 `lis r11, 5 ; ori r11, r11, 0x72EC ; stwx r20, r25, r11` -- a store
    // of ZERO over the count word at this + 0x572EC == 357100, i.e. maNewCrashedVehicles.Clear().
    // ⭐ THIS IS THE BOUND on the 160-slot array. See the section banner above.
    maNewCrashedVehicles.Clear();
}

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT3_02.cpp (wave T3) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule_wT3_02.cpp
//
// The driver-input producer leg.
//   TrafficEntityModule::UpdateVehicleStuckTimers @0x82708D48 (33 insns)
//   TrafficEntityModule::GenerateDriverInputs     @0x82748E78 (1,439 insns)
//   TrafficEntityModule::CalculateDriverGasBrake  @0x82718CD8
//   TrafficEntityModule::CalculateAndSetSteering  @0x82718E48
//   TrafficEntityModule::DriveTowardsTarget       @0x8273DFC0  PARTIAL
//   TrafficEntityModule::UpdateNormalPhysical     @0x8273EF08
//   TrafficEntityModule::UpdateExtremeSwerving    @0x8273E8D0
// The NORMAL and EXTREME_SWERVE manoeuvre arms are live; the other five are gated at the
// dispatch site.
// =================================================================================================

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
                        && (lpPhysicsInfo->mfStuckTimeFront > 0.05f || lpPhysicsInfo->mfStuckTimeBack > 0.05f))   // 0x820047C8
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
VecFloat TrafficEntityModule::Avoidance_CalculateDistancePosVelToOrigin(Vector2 lStart, Vector2 lVel)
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
VecFloat TrafficEntityModule::Avoidance_CalculatePassingScore(Vector3 lPositionA, Vector3 lVelocityA,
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

// ============================================================================================
// FX-TRAFFIC3 item 1c (crash parity wave 5, 2026-09-24) -- the GIVE_UP manoeuvre.
//
// UpdateGiveUpManoeuvre @0x8273EB60 (DWARF h:1392) was a GenerateDriverInputs gate (0x82749528)
// although three routes start the manoeuvre: the ten-second no-driving latch at 0x8274979C and
// CheckIfPhysicalVehicleIsStuck's both-ends arm (both at phase 1), and DriveTowardsTarget's slam
// give-up (phase 0). A given-up car kept the zero-control record for ever instead of braking to
// a stop, waiting out 4 s and handing itself back as a NORMAL physical car.
// ============================================================================================
namespace
{
    // DWARF :251 `KF_VEHICLE_IS_STUCK_TIME` has no word in ARTIST's constants block, so the threshold
    // TrafficPhysicsInfo::IsStuckFront / IsStuckBack compare against at 0x8273EE38 is a literal here
    // (0x820BA62C, also phase 0's steering, 0x8273EDB4).

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witnesses, capped: phase changes and the
    // hand-back, per vehicle.


}

// DWARF BrnTrafficEntityModule.h:221 / :224. No out-of-line symbol: UpdateGiveUpManoeuvre inlines
// both (0x8273EE30 `lfs 0xFCC` / 0x8273EE48 `lfs 0xFD0`, each `fcmpu` + `bgt` against 0.5).
bool TrafficPhysicsInfo::IsStuckFront() const
{
    return mfStuckTimeFront > 0.5f /* 0x820BA62C */;
}

bool TrafficPhysicsInfo::IsStuckBack() const
{
    return mfStuckTimeBack > 0.5f /* 0x820BA62C */;
}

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
// TrafficEntityModule::CleanUpCrashedVehiclePhysics  @0x82720960  (76 insns)
//
// Drain maNewRemovedVehicles into the physics RemoveTrafficEvent queue, then clear it. The
// console re-reads the array length every iteration (`lwz 0x140(r26)` inside the loop).
// --------------------------------------------------------------------------------------------
void TrafficEntityModule::CleanUpCrashedVehiclePhysics(
        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 5758);   // .cpp baked 0x167E

    for (u32 luEntry = 0; luEntry < maNewRemovedVehicles.GetLength(); ++luEntry)
    {
        const u16 lu16Vehicle = maNewRemovedVehicles.GetItem(luEntry);

        CGS_ASSERT(lu16Vehicle < 0x4000u,
                   "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_INDEX)");

        // 0x82720A18..0x82720A58 -- the folded 0x0200000000000000 owner splat plus the
        // index<<10 splice, spelled as the two field writes (the same idiom
        // AddVehicleToPhysics uses in _wT3_01.cpp).
        CgsSceneManager::VolumeInstanceId lVolumeInstanceId;
        lVolumeInstanceId.muId = 0;
        lVolumeInstanceId.SetEntityIDOwner(
            static_cast<u8>(BrnPhysics::Vehicle::KU_ENTITYTYPE_TRAFFIC_VEHICLE));
        lVolumeInstanceId.SetEntityIDEntityIndex(lu16Vehicle);

        lpOutput->GetVehicleInputInterface()->RemovePhysicalTraffic(lVolumeInstanceId);
    }

    maNewRemovedVehicles.Clear();   // 0x82720A78..0x82720A84 (`stwx 0` into the count word)
}

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT3_04.cpp (wave T3) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// BrnTrafficEntityModule_wT3_04.cpp -- PHYSICAL TRAFFIC, cluster C4.
//
//   BrnTraffic::TrafficEntityModule::HandleExternalResponses @0x82732C68 (1,302 insns, DWARF :1432)
//
// THE FUNCTION THAT MAKES THE HIT CAR MOVE ON SCREEN. PostPhysicsUpdate's RUNNING head leg
// (_wT1_01.cpp) calls it once per frame with the traffic module's post-physics INPUT buffer, which
// WorldModule::BridgePhysicsModuleToTrafficModule_PostPhysics @0x827AB910 has just staged from the
// physics module's output buffer.
//
// The LegacySrc reference has this function at BrnTrafficEntityModule.cpp and it is the STRUCTURAL
// key only: the ship carries four drain loops where the reference has two, and the ship's
// maTrafficPhysicsInfoList replaces the reference's maCrashingVehiclePartsList. Everything below is read
// off the ARTIST asm/pseudocode; the reference settles the bbox-offset SIGN and nothing else.
//
// THE FOUR LOOPS, in console order:
//   1  VehicleManagerOutputInterface::GetCrashedTrafficEventQueue()  (interface +0)
//        -> RecordTrafficVehicleIsPhysical + the crash-slider score + the parked-car alarm
//   2  VehicleManagerOutputInterface::GetSlammedTrafficEventQueue()  (interface +336 == 0x150)
//        -> the same promotion, carrying the slam's crash type and its two direction floats
//   3  VehicleOutputInterface::GetTrafficStateQueue()                (interface +9760 == 0x2620)
//        -> THE POSE READ-BACK: the loop that makes a hit car move on screen.
//   4  VehicleManagerOutputInterface::GetRaceCarCrashEventQueue()    (interface +928 == 0x3A0)
//        -> the crash-slider score again, weighted by whether the crasher was AI
//
// THE BBOX ROUND TRIP (loop 3). CalculateInitialPhysicalState (_wT3_00.cpp) promotes with
//     Matrix44AffineFromTranslation( mBBoxOffset ) * lVehicleTransform
// and this reads back with
//     Matrix44AffineFromTranslation( Negate(mBBoxOffset) ) * lEvent.mTransform
// (asm 0x82733E1C `vslw v9,v9,v9` -> 0x80000000 per lane, `vxor v8,v8,v9` == the negate, then the
// generic affine product at 0x82733E60..0x82733EE0). Flip either sign and every promoted car jumps
// by the bbox offset on its first physical frame.
//
// TWO RECOVERED CONSTANTS (headless idat dump of the ARTIST image):
//   flt_820BA5C0 == 50.0f     flt_820BA5C8 == 100.0f
// Both feed mfCrashSliderCrashScore, whose factor member is mfCrashSliderCrashScoreFactor
// (console +0x72370 / +0x72378 -- anchored by UpdateCrashSlider @0x82715A18, see
// BrnTrafficEntityModule.cpp:195).
//
// NAMED GATE INSIDE THIS FILE:
//   G-ARTIC      loop 1's cab/trailer pairing arms + Array<TrafficCrashInfo,160>::Append.
//                Unreachable: generation builds InitialiseAsStandard cars only, so
//                muOtherHalfIndex is always KU_INVALID_VEHICLE, and it needs
//                Vehicle::GetTrailerIndex, which does not exist in this tree.
//                DELETE-WHEN trailers land.
// =================================================================================================

// [T5-apply] DIAG state, DEFINED in
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_UpdateTrafficPhysics.cpp.
// NOT IN THE X360 BINARY. DELETE-WHEN-STABLE.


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

    // The 64-bit VolumeInstanceId's embedded entity word lives in its HIGH dword
    // (CgsVolumeInstanceId.h KU_ENTITY_ID_START_INDEX == 32); on the big-endian console that word
    // is what a 32-bit load of the id's first four bytes yields, which is what the crashed-traffic
    // loop reads. DWARF CgsVolumeInstanceId.h:85 names this accessor `EntityId GetEntityId() const`
    // but it is not declared in this tree, so the geometry is spelled locally through the class's
    // own named constant rather than adding an accessor to a header this cluster does not own.
    inline CgsSceneManager::EntityId EntityIdOfVolumeInstance(const CgsSceneManager::VolumeInstanceId& lrId)
    {
        CgsSceneManager::EntityId lResult;
        lResult = static_cast<u32>(
            lrId.muId >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX);
        return lResult;
    }

    // flt_820BA5C0 / flt_820BA5C8, dumped out of the ARTIST image with headless IDA 9.3
    // (BE u32 0x42480000 / 0x42C80000).

    // `vmsum3fp128 v1, v0, v126` -- the 3-lane dot the speed publish uses.
    inline f32 Dot3(const Vector3& lvA, const Vector3& lvB)
    {
        return lvA.mV.x * lvB.mV.x + lvA.mV.y * lvB.mV.y + lvA.mV.z * lvB.mV.z;
    }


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
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 6215);                                        // :6215
    if (lpInput == 0)
    {
        return;
    }

    const BrnPhysics::Vehicle::VehicleManagerOutputInterface* lpManagerOutput =
        lpInput->GetVehicleManagerOutputInterface();
    const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutput =
        lpInput->GetVehicleOutputInterface();
    if (lpManagerOutput == 0 || lpVehicleOutput == 0)
    {
        return;
    }

    // =============================================================================================
    // LOOP 1 -- the CRASHED-traffic queue (interface +0). 0x82732D80..0x827334xx.
    // =============================================================================================
    {
        const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficCrashedEventQueue*
            lpCrashedQueue = lpManagerOutput->GetCrashedTrafficEventQueue();

        for (s32 liEvent = 0; liEvent < lpCrashedQueue->GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::TrafficCrashedEvent& lrEvent =
                lpCrashedQueue->GetEvent(liEvent);

            const CgsSceneManager::EntityId lTrafficId = EntityIdOfVolumeInstance(lrEvent.mTrafficVolumeInstanceID);
            const CgsSceneManager::EntityId lCrasherId = lrEvent.mCrasherEntityID;

            CGS_ASSERT(static_cast<u32>(lTrafficId) != static_cast<u32>(lCrasherId),
                       "Vehicle crashed into itself");                                  // :6227
            CGS_ASSERT(EntityOwnerOf(lTrafficId) == KU_TRAFFIC_ENTITY_OWNER,
                       "Crashed traffic event not referring to traffic");                // :6230

            const u32 luVehicle = EntityIndexOf(lTrafficId);
            CGS_ASSERT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                       "Crashed traffic event referring to invalid traffic vehicle");    // :6233
            if (luVehicle >= KU_MAX_TOTAL_TRAFFIC)
            {
                continue;
            }

            const Vehicle* lpVehicle = GetVehicle(luVehicle);

            // `(*(v40 + 5) & 1) == 0` -- physics crashed a vehicle the world already reaped.
            // The console logs and skips (message filter bit 0); non-fatal either way.
            if (!lpVehicle->IsAlive())
            {
                if (CgsDev::Log::gpDebugPrint != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "TRAF WARNING: Physics told us that vehicle "
                        << static_cast<s32>(luVehicle) << " crashed, but it isn't even alive!\n";
                }
                continue;
            }

            RecordTrafficVehicleIsPhysical(luVehicle, lTrafficId, lCrasherId,
                                           BrnPhysics::Vehicle::eCrashTrafficType_Standard,
                                           0.0f, 0.0f);

            mfCrashSliderCrashScore +=
                mfCrashSliderCrashScoreFactor * KF_CRASHSLIDER_CRASH_SCORE_FOR_TRAFFIC;

            // 0x827330D8: species == E_SPECIES_STATIC (a PARKED car) and bit 1 of the vehicle
            // index set -- the console's own "every other parked car has an alarm" selector.
            if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STATIC
                && (luVehicle & 2u) == 2u)
            {
                GetVehicle(luVehicle)->SetAlarmOn(true);   // @0x8270FC10
            }

            // ARTIST82733100..82733450: the other articulated half is queued
            // for the existing emergency-crash drain. The two roles validate
            // their reciprocal links at different points; retain that order.
            u32 luOtherVehicle;
            const char* lpcPairSelfCrashMessage;
            if (lpVehicle->IsOfStandardSpecies())
            {
                lpcPairSelfCrashMessage = "Trailer's been told to crash into itself: ";
                luOtherVehicle = lpVehicle->GetOtherHalfIndex();
                if (luOtherVehicle == KU_INVALID_VEHICLE)
                {
                    continue;
                }
                const Vehicle* lpTrailer = GetVehicle(luOtherVehicle);
                CGS_ASSERT_AT(lpTrailer->IsOfTrailerSpecies(), "IsOfTrailerSpecies()", CGS_ARTIST_FILE_BRNTRAFFICVEHICLE_H, 778);
                CGS_ASSERT(lpTrailer->GetOtherHalfIndex() == luVehicle,
                           "Mismatched artic parts: cab id=");
                if (lpTrailer->IsCrashing() || EntityIndexOf(lCrasherId) == luOtherVehicle)
                {
                    continue;
                }
            }
            else if (lpVehicle->IsOfTrailerSpecies())
            {
                lpcPairSelfCrashMessage = "Cab's been told to crash into itself: ";
                if (lpVehicle->GetOtherHalfIndex() == KU_INVALID_VEHICLE)
                {
                    continue;
                }
                luOtherVehicle = lpVehicle->GetCabIndex();
                const Vehicle* lpCab = GetVehicle(luOtherVehicle);
                if (lpCab->IsCrashing() || EntityIndexOf(lCrasherId) == luOtherVehicle)
                {
                    continue;
                }
                CGS_ASSERT(lpCab->GetTrailerIndex() == luVehicle,
                           "Mismatched artic parts: trailer id=");
            }
            else
            {
                continue;
            }

            TrafficCrashInfo lPairedCrash;
            lPairedCrash.mVictimId = MakeTrafficEntityId(luOtherVehicle);
            lPairedCrash.mCauserId = lCrasherId;
            if (static_cast<u32>(lPairedCrash.mCauserId) == 0xFFFFFFFFu)
            {
                lPairedCrash.mCauserId = MakeTrafficEntityId(luVehicle);
            }
            lPairedCrash.muCrashTrafficType =
                static_cast<u32>(BrnPhysics::Vehicle::eCrashTrafficType_Standard);
            CGS_ASSERT(static_cast<u32>(lPairedCrash.mVictimId) != static_cast<u32>(lPairedCrash.mCauserId),
                       lpcPairSelfCrashMessage);
            // Original stores only victim, causer and type. The emergency drain
            // does not consume mbNeedsToBeSentToCrashModule; leave it unwritten.
            maEmergencyCrashingVehicles.Append(lPairedCrash);
        }
    }

    // =============================================================================================
    // LOOP 2 -- the SLAMMED-traffic queue (interface +336). 0x827335xx..0x82733Cxx.
    // =============================================================================================
    {
        const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficSlammedEventQueue*
            lpSlammedQueue = lpManagerOutput->GetSlammedTrafficEventQueue();

        for (s32 liEvent = 0; liEvent < lpSlammedQueue->GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::TrafficSlammedEvent& lrEvent =
                lpSlammedQueue->GetEvent(liEvent);

            CGS_ASSERT_AT(lrEvent.meCrashTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed,
                       "leCrashTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed", CGS_ARTIST_FILE, 6341); // :6341
            CGS_ASSERT(EntityOwnerOf(lrEvent.mTrafficId) == KU_TRAFFIC_ENTITY_OWNER,
                       "Slammed traffic event not referring to traffic");                       // :6344

            const u32 luVehicle = EntityIndexOf(lrEvent.mTrafficId);
            CGS_ASSERT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                       "Slammed traffic event referring to invalid traffic vehicle");           // :6347
            if (luVehicle >= KU_MAX_TOTAL_TRAFFIC)
            {
                continue;
            }

            const Vehicle* lpVehicle = GetVehicle(luVehicle);
            if (!lpVehicle->IsAlive())
            {
                if (CgsDev::Log::gpDebugPrint != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "TRAF WARNING: Physics told us that vehicle "
                        << static_cast<s32>(luVehicle) << " slammed, but it isn't even alive!\n";
                }
                continue;
            }

            if (GetVehicleSpecies(luVehicle) == Vehicle::E_SPECIES_STATIC
                && (luVehicle & 2u) == 2u)
            {
                GetVehicle(luVehicle)->SetAlarmOn(true);   // @0x8270FC10 (slam site)
            }

            // `(v143[5] & 8) == 0` -- only promote a car that is not already physical.
            if (!lpVehicle->IsPhysical())
            {
                RecordTrafficVehicleIsPhysical(luVehicle, lrEvent.mTrafficId,
                                               lrEvent.mEntityThatSlammedIt,
                                               lrEvent.meCrashTrafficType,
                                               lrEvent.mfSteeringDirection,
                                               lrEvent.mfDriveDirection);
            }
        }
    }

    // =============================================================================================
    // LOOP 3 -- THE POSE READ-BACK. mTrafficStateQueue (interface +9760). 0x82733Cxx..0x82734010.
    // =============================================================================================
    {
        const BrnPhysics::Vehicle::VehicleOutputInterface::PhysicalTrafficStateQueue*
            lpStateQueue = lpVehicleOutput->GetTrafficStateQueue();

        for (s32 liEvent = 0; liEvent < lpStateQueue->GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::PhysicalTrafficState& lrState =
                lpStateQueue->GetEvent(liEvent);

            CGS_ASSERT(EntityOwnerOf(lrState.mEntityID) == KU_TRAFFIC_ENTITY_OWNER,
                       "Crashed traffic state not referring to traffic");                // :6396

            const u32 luVehicle = EntityIndexOf(lrState.mEntityID);
            CGS_ASSERT(luVehicle < KU_MAX_TOTAL_TRAFFIC,
                       "Crashed traffic update referring to invalid traffic vehicle");    // :6399
            if (luVehicle >= KU_MAX_TOTAL_TRAFFIC)
            {
                continue;
            }

            Vehicle* lpVehicle = GetVehicle(luVehicle);

            // ARTIST's `(v143[5] & 1) != 0` gate excludes dead vehicles from this update.
            if (!lpVehicle->IsAlive())
            {
                continue;
            }

            // NON-GATING tripwire (:6405): the physics side published a state for a vehicle the
            // world does not think is physical. Both paths reach the transform apply --
            // 0x827339DC rlwinm r11,r11,0,28,28 (vehicle+5 & 8 == IsPhysical), 0x827339E4 bne
            // SKIPS the assert when physical, and the not-physical arm falls out at 0x82733B00
            // into the SAME 0x82733B04 / 0x82733B0C GetTrafficPhysicsInfoForVehicl.
            // FIX ROUND: an invented `continue` used to sit here; it froze a promoted car at its
            // promotion pose whenever the world flag lagged the publish by a frame.
            CGS_ASSERT(lpVehicle->IsPhysical(), "Vehicle is alive but not physical");     // :6405

            // 0x82733B0C. The accessor never returns null (it always hands back
            // &maTrafficPhysicsInfoList[partsIndex]); this guard is a never-taken bring-up
            // net, NOT a console branch. Do not read it as one.
            TrafficPhysicsInfo* lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luVehicle);
            if (lpPhysicsInfo == 0)
            {
                continue;
            }

            const VehicleTypeRuntime* lpVehicleTypeRuntime =
                GetVehicleTypeRuntime(lpVehicle->GetVehicleType());

            // ---- the bbox round trip: Translate(-mBBoxOffset) * lrState.mTransform -------------
            // Same shape as CalculateInitialPhysicalState's outbound product (_wT3_00.cpp), with
            // the offset negated. Only the translation row changes; rows 0-2 pass straight through.
            Matrix44Affine lBBoxTranslate;
            lBBoxTranslate.SetIdentity();
            {
                const Vector3 lvOffset = lpVehicleTypeRuntime->GetBBoxOffset();
                lBBoxTranslate.wAxis.mV.x = -lvOffset.mV.x;
                lBBoxTranslate.wAxis.mV.y = -lvOffset.mV.y;
                lBBoxTranslate.wAxis.mV.z = -lvOffset.mV.z;
                lBBoxTranslate.wAxis.mV.w = lvOffset.mV.w;
            }
            const Matrix44Affine lTransform =
                rw::math::vpu::Mult(lBBoxTranslate, lrState.mTransform);

            // |delta| for the [T5-apply] probe below.
            f32 lfDeltaLength = 0.0f;
            {
                const Matrix44Affine lPrevious = GetVehicleTransform(luVehicle);
                const f32 lfDX = lTransform.wAxis.mV.x - lPrevious.wAxis.mV.x;
                const f32 lfDY = lTransform.wAxis.mV.y - lPrevious.wAxis.mV.y;
                const f32 lfDZ = lTransform.wAxis.mV.z - lPrevious.wAxis.mV.z;
                lfDeltaLength = std::sqrt(lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ);
            }

            SetVehicleTransform(luVehicle, lTransform);

            // `memcpy(info + 3376, event + 544, 256)` -- maWheelTransforms[4], whole-array copy.
            for (s32 liWheel = 0; liWheel < TrafficPhysicsInfo::KU_NUM_WHEELS; ++liWheel)
            {
                lpPhysicsInfo->maWheelTransforms[liWheel] = lrState.maWheelTransforms[liWheel];
            }

            // The road-test normal, then its .w height corrected for the bbox shift the transform
            // above just applied (`vsubfp` of the two translation rows, lane .y only).
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV.x = lrState.mvRoadTestNormal_HeightAboveRoad.mV.x;
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV.y = lrState.mvRoadTestNormal_HeightAboveRoad.mV.y;
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV.z = lrState.mvRoadTestNormal_HeightAboveRoad.mV.z;
            lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV.w =
                lrState.mvRoadTestNormal_HeightAboveRoad.mV.w
                - (lrState.mTransform.wAxis.mV.y - lTransform.wAxis.mV.y);

            // `*(info + 4069) = info->mbIsDeforming || event.mbIsDeforming` -- an OR-accumulate,
            // not a copy: the flag is cleared elsewhere in the deformation pass.
            if (lpPhysicsInfo->mbIsDeforming || lrState.mbIsDeforming)
            {
                lpPhysicsInfo->mbIsDeforming = true;
            }

            lpVehicle->SetFrozen(lrState.mbFrozen);
            lpVehicle->SetLinearVelocity(lrState.mLinearVelocity);

            // `vmsum3fp128 v1, v0, v126` with v126 == the RESULT transform's row 2 (the At axis):
            // the world-side speed is the forward component of the physics velocity, NOT the
            // event's own mfSpeed field, which this function never reads.
            {
                const f32 lfForwardSpeed = Dot3(lrState.mLinearVelocity, lTransform.zAxis);
                lpVehicle->SetSpeed(SplatDrive(lfForwardSpeed));
            }

            lpVehicle->SetSteering(lrState.mfSteering);

            // ---- [T5-apply] DIAG. NOT IN THE X360 BINARY. DELETE-WHEN-STABLE. ---------------
            // The MODULE-side half of [T5-ram]: what the world (and therefore the renderer and
            // the scene volume) actually believes about the rammed car, printed on the same
            // 10-frame cadence as the physics-side probe.

        }
    }

    // =============================================================================================
    // LOOP 4 -- the RACE-CAR crash queue (interface +928). 0x82733Fxx..0x827340A0.
    // Nothing but the crash slider: a primary crash scores 50 when the crasher was AI and 100
    // when it was not (`lbz +0x38` == mbIsPrimaryCrash, `lbz +0x3A` == mbCarIsAI).
    // =============================================================================================
    {
        const BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarCrashEventQueue*
            lpRaceCarCrashQueue = lpManagerOutput->GetRaceCarCrashEventQueue();

        for (s32 liEvent = 0; liEvent < lpRaceCarCrashQueue->GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::RaceCarCrashEvent& lrEvent =
                lpRaceCarCrashQueue->GetEvent(liEvent);

            if (lrEvent.mbIsPrimaryCrash)
            {
                const f32 lfScore = lrEvent.mbCarIsAI ? KF_CRASHSLIDER_CRASH_SCORE_FOR_RACECAR
                                                      : KF_CRASHSLIDER_CRASH_SCORE_FOR_PLAYER;
                mfCrashSliderCrashScore += mfCrashSliderCrashScoreFactor * lfScore;
            }
        }
    }
}

}  // namespace BrnTraffic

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

}  // namespace BrnTraffic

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

}  // namespace BrnTraffic

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT4_01.cpp (wave T4) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT4_01.cpp
//
//   TrafficEntityModule::UpdateCollidableVehicles @0x827302C8   (~1030 insns)
//
// THE COLLISION HALF OF THE SCENE REGISTRATION -- the wave-4 root break.
// CreateNewVehicleEntities registers a traffic car as a scene ENTITY; nothing in the tree
// gave it a collision VOLUME, so the broad phase never emitted a race-car-vs-traffic overlap
// pair, nothing ever asked for a promotion, and the race car drove straight through. This
// function is the only producer of mVehicleSoaData.mCollidableVehicles and the only caller of
// AddVolumeInstance / AddForCollision for a traffic vehicle.
//
// MOUNT REQUIRED (conductor-owned): add
//   echo "%SRC%\GameSource\World\EntityModules\TrafficEntityModule\BrnTrafficEntityModule_wT4_01.cpp"
// to tools/build/build_game_exe.bat beside the other TrafficEntityModule mounts, in the SAME
// change that retires the gate in _wT1_02.cpp, or the exe link fails with LNK2019.
//
// SHAPE, off the export. The console is VMX-heavy (vperm lane splices into a
// struct-of-arrays packet, vrlimi128 masks, a vrefp + one Newton-Raphson step for the
// reciprocal). It is written here as a plain scalar loop: behaviour
// parity is the bar, mCachedCollidableList's only other readers are DebugComponent::
// DrawAvoidance and the avoidance steering, and every lane assignment below is transcribed
// from the vperm control-mask index (mask A == component x, B == y, C == z) rather than
// guessed.
//
// THE THREE .data CONSTANTS, dumped from their dyn-init thunks (a dyn-init `unk_` reads ZERO
// off the section -- the initialiser is the source of truth):
//   unk_8300CEF0 = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W, seeded @0x82C66318..
//                  0x82C6635C from { flt_820BA858, flt_8200889C, flt_820BA23C, flt_82001CC0 }
//                  == { 2500.0f, 400.0f, FLT_MAX, 0.0f } -- a 50 m AVOID radius and a 20 m
//                  COLLIDE radius. The console's own name for it comes from the baked assert
//                  string at .cpp 4953.
//   unk_8300C980 = splat(flt_82013F90) == 0.001f. NOT a radius:
//                  it is the epsilon that decides whether a car's
//                  velocity is worth caching or whether its facing direction should stand in.
//   flt_82001CC0 = 0.0f (already attested in-tree).
// ============================================================================

namespace BrnTraffic
{
namespace
{
    // NAMED LEG GATE, file-local. NOT IN THE X360 BINARY.


    // ---- the two .data constants (see the banner for their dyn-init provenance) ----------

    // unk_8300C980 == splat(0.001f): KF_IS_SIMILAR_TOLLERANCE.

// (fold: an identical definition of KU8_TRAFFIC_ENTITY_OWNER was dropped here -- this TU defines it once, above)

    // AddForCollision's three literal arguments (`li r5,2 ; li r6,4 ; li r7,2`). Culling group
    // 2 == KU8_CULLING_GROUP_CARS; the body state is a LIVE body, not the props' FROZEN_BODY.
    const u32 KU_TRAFFIC_CULLING_GROUP = 2;

    // ---- lane helpers ---------------------------------------------------------------------
    //
    // The console's packet is a struct-of-arrays: each Vector4 member holds ONE field for FOUR
    // vehicles, spliced in with vperm through three 16-byte control masks indexed by lane
    // (unk_8327F140/150/160 + lane*64). Mask A selects component x, B y, C z -- read off the
    // race-car fill, where v120 (mPosition_X) takes mask A, v119 (mPosition_Y) mask B and v118
    // (mPosition_Z) mask C from the SAME source vector. mHalfLengths takes mask C (the box's z
    // half-extent == half LENGTH) and mHalfWidths mask A (x == half WIDTH).
    // One lane of a Vector4, by name rather than by pointer arithmetic (the host Vector4 is a
    // plain x/y/z/w record; indexing it as f32[4] would be a layout assumption this file does
    // not need to make).
    inline void SetLane(Vector4& lrVector, u32 luLane, f32 lfValue)
    {
        switch (luLane)
        {
        case 0:  lrVector.mV.x = lfValue; break;
        case 1:  lrVector.mV.y = lfValue; break;
        case 2:  lrVector.mV.z = lfValue; break;
        default: lrVector.mV.w = lfValue; break;
        }
    }

    inline void SetPacketLane(CollidableVehicleInfo4& lrPacket,
                              u32 luLane,
                              Vector3 lPosition,
                              Vector3 lMotion,
                              Vector3 lHalfExtent)
    {
        CGS_ASSERT(luLane < 4u, "luLane < 4");

        SetLane(lrPacket.mPosition_X, luLane, lPosition.mV.x);
        SetLane(lrPacket.mPosition_Y, luLane, lPosition.mV.y);
        SetLane(lrPacket.mPosition_Z, luLane, lPosition.mV.z);

        SetLane(lrPacket.mLinearVelocity_X, luLane, lMotion.mV.x);
        SetLane(lrPacket.mLinearVelocity_Y, luLane, lMotion.mV.y);
        SetLane(lrPacket.mLinearVelocity_Z, luLane, lMotion.mV.z);

        SetLane(lrPacket.mHalfLengths, luLane, lHalfExtent.mV.z);
        SetLane(lrPacket.mHalfWidths,  luLane, lHalfExtent.mV.x);
    }

// (fold: an identical definition of MakeTrafficVolumeInstanceId was dropped here -- this TU defines it once, above)

    inline Vector3 PickMotionLane(Vector3 lMotion, Vector3 lFacing)
    {
        const f32 lfAbsX = (lMotion.mV.x < 0.0f) ? -lMotion.mV.x : lMotion.mV.x;
        const f32 lfAbsY = (lMotion.mV.y < 0.0f) ? -lMotion.mV.y : lMotion.mV.y;
        const f32 lfAbsZ = (lMotion.mV.z < 0.0f) ? -lMotion.mV.z : lMotion.mV.z;

        if (lfAbsX > KF_IS_SIMILAR_TOLLERANCE ||
            lfAbsY > KF_IS_SIMILAR_TOLLERANCE ||
            lfAbsZ > KF_IS_SIMILAR_TOLLERANCE)
        {
            return lMotion;
        }
        return lFacing;
    }
}

// ----------------------------------------------------------------------------
// TrafficEntityModule::UpdateCollidableVehicles  @ 0x827302C8   (.cpp 4807)
//
// Three passes, in the console's order:
//   1. build the collision SOURCE list -- every ACTIVE race car plus every ALIVE PHYSICAL
//      traffic car -- into a 33-slot stack Array<Vector3,33> (8 race cars + the 25-slot
//      physical-traffic budget), accumulating their average into mAveragePhysicalCentre and
//      splicing each into the 4-wide mCachedCollidableList packets;
//   2. walk (mAliveVehicles & mVehiclesWithEntities) and, for the half of the pool
//      mVehiclesToUpdateCollidables selects this frame plus every physical car, find the
//      nearest source and classify: inside 50 m == AVOIDABLE (cached for the avoidance
//      steering, and remembered in mVehiclesAvoidableLastFrame), inside 20 m == COLLIDABLE (a
//      real scene volume); a car of the OTHER half is still cached (never made collidable)
//      when mVehiclesAvoidableLastFrame remembers it, and that bit is consumed;
//   3. flip mVehiclesToUpdateCollidables so the OTHER half of the pool is re-evaluated next
//      frame -- Construct seeds its first 300 bits (_wT1_01.cpp:2294..:2298), so the wholesale
//      `~` at the tail is a two-frame amortisation, not an on/off toggle.
// ----------------------------------------------------------------------------
void TrafficEntityModule::UpdateCollidableVehicles(
        const BrnTrafficIO::InputBuffer_PreScene* lpInput,
        BrnTrafficIO::OutputBuffer_PreScene* lpOutput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 4807);     // 0x82730320, baked .cpp 4807
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 4808);   // 0x82730344, baked .cpp 4808
    // (crash parity FX-NETCRASH, REVIEW_G: the `if (lpInput == 0 || lpOutput == 0) return;` that
    // stood here was a PC-safety guard -- the console asserts both and runs on.)

    {
        // GATE: the console's PerfMonCpu Start/StopMonitor(miPerfMon_UpdateCollidableVehicles)
        // bracket (0x82730300 / 0x827329C0). The handle is never issued because Construct's
        // twenty AddMonitor registrations are gated. DELETE WHEN those registrations land.


    }

    typedef CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> TrafficBitArray;
    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface
            ActiveRaceCarOutputInterface;

    // 0x82730388 `stwx r20, this, 0x72340` -- the count word of mCachedCollidableList.
    // Reset order matters: Reset() SetFullCount()s this array (_wT1_01.cpp:2256), so the
    // Clear() has to run before any GetLength() below (CgsArray.h:336 fires on the -1
    // sentinel, not on 16).
    mCachedCollidableList.Clear();

    // ================================================================================
    // PASS 1 -- the collision SOURCE list.
    // ================================================================================

    // 0x82730390 `stvx128 v122(zero), r0, r18` where r18 == this+0x725D0.
    mAveragePhysicalCentre.SetZero();

    // The console's own 33-slot stack list (Array<rw::math::vpu::Vector3,33>, the committed
    // CgsArrayVpuVector3_33.cpp instantiation): 8 active race cars + the 25-slot physical
    // traffic budget.
    CgsContainers::Array<Vector3, KU_MAX_PHYSICAL_TRAFFIC_VEHICLES + E_ACTIVE_RACE_CAR_INDEX_COUNT>
        lSourcePositions;
    lSourcePositions.Clear();

    Vector3 lSourceSum;
    lSourceSum.SetZero();
    f32 lfSourceCount = 0.0f;   // v127, incremented by a splatted 1.0f per source

    CollidableVehicleInfo4 lPacket = {};   // var_590..var_520, the 4-lane staging packet
    u32 luPacketLane = 0;                  // r16 -- counts SOURCES, lane == luPacketLane & 3

    const ActiveRaceCarOutputInterface* lpActiveRaceCars =
        lpInput->GetActiveRaceCarOutputInterface();
    CGS_ASSERT_AT(lpActiveRaceCars != 0, "lpActiveRaceCarOutputInterface", CGS_ARTIST_FILE, 4833);   // baked .cpp 4833

    if (lpActiveRaceCars != 0)
    {
        for (s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar)
        {
            // The two bounds asserts the console folds in from BurnoutConstants.h:0x356/0x357.
            CGS_ASSERT(liCar >= 0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID");
            CGS_ASSERT(liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT");

            const EActiveRaceCarIndex leCar = static_cast<EActiveRaceCarIndex>(liCar);
            if (!lpActiveRaceCars->IsRaceCarActive(leCar))
            {
                continue;   // 0x827304B8: the lane counter does NOT advance for an idle slot
            }

            const BrnPhysics::Vehicle::RaceCarState* lpState =
                lpActiveRaceCars->GetRaceCarState(leCar);

            // RaceCarState displacements, all reached BY NAME: +0x220 mTransform.wAxis,
            // +0x210 mTransform.zAxis, +0x330 mLinearVelocity, +0x350 mHalfExtent.
            const Vector3 lPosition = lpState->mTransform.Pos();

            lSourcePositions.Append(lPosition);
            lSourceSum = lSourceSum + lPosition;
            lfSourceCount += 1.0f;

            SetPacketLane(lPacket,
                          luPacketLane & 3u,
                          lPosition,
                          PickMotionLane(lpState->mLinearVelocity, lpState->mTransform.At()),
                          lpState->mHalfExtent);

            if ((luPacketLane & 3u) == 3u &&
                mCachedCollidableList.GetLength() != KU_MAX_COLLIDABLE_CACHED_TRAFFIC_ARRAY)
            {
                mCachedCollidableList.Append(lPacket);   // 0x82730630
            }
            ++luPacketLane;
        }
    }

    // The ALIVE PHYSICAL traffic cars are collision sources too: a physical traffic car can
    // hit another traffic car, so the cars around it must be solid as well.
    // 0x82730668..0x827306A8 == `this[(0x505A+i)*8] & this[(0x5078+i)*8]`, soa+0 & soa+240.
    TrafficBitArray lPhysicalAlive;
    lPhysicalAlive.SetAnd(mVehicleSoaData.mAliveVehicles, mVehicleSoaData.mPhysicalVehicles);

    for (TrafficBitArray::Iterator lIt = lPhysicalAlive.Begin();
         lIt != lPhysicalAlive.End();
         ++lIt)
    {
        const u32 luVehicle = static_cast<u32>(lIt.GetIndex());

        // 0x827308D4: this + luVehicle*64 + 0x1ECB0 == maVehicleTransforms[i].wAxis.
        const Vector3 lPosition = GetVehicleTransform(luVehicle).Pos();

        lSourcePositions.Append(lPosition);
        lSourceSum = lSourceSum + lPosition;
        lfSourceCount += 1.0f;
    }

    // 0x82730C80..0x82730CAC: vrefp + one Newton-Raphson step == the reciprocal of the source
    // count, times the accumulated sum. The console has NO zero test: with no active race car
    // and no physical traffic the reciprocal is +inf and the centre is NaN (0 * inf), which is
    // what is written here too (FX-TRAFFIC5: the guard that used to stand here was invented).
    // Both readers (the junction-FUP scorers) walk alive & physical cars, so a NaN centre can
    // only meet a car promoted later in the same frame, where `radius >= Dot(NaN)` is false --
    // the console's own outcome.
    mAveragePhysicalCentre = lSourceSum * (1.0f / lfSourceCount);

    // 0x82730CB0..0x82730CE0 -- the THIRD source, appended AFTER the average is taken (so it
    // never moves mAveragePhysicalCentre): `ld +0x729D0` is mCameraLastFrame's current flag set
    // (camera +0x140, one 64-bit BitArray<30>) and `rlwinm 0,4,4` keeps bit 0x08000000 of its low
    // word == flag 27 == DWARF CameraState::E_FLAG_ROAD_FOLLOWING_CAM (BrnCameraState.h:36). The
    // Pos row appended is mCameraLastFrame +0x30 (this+0x728C0). The flag's only setter in
    // ARTIST is BehaviourRoadRunner::Update (0x822488A0 `oris r11, r11, 0x800` on its camera's
    // +0x140): the road-following attract/roaming camera makes the traffic around ITSELF solid.
    if (mCameraLastFrame.GetState().IsFlagSet(
            BrnDirector::Camera::CameraState::E_FLAG_ROAD_FOLLOWING_CAM))
    {
        lSourcePositions.Append(mCameraLastFrame.GetTransform().Pos());
    }

    // ================================================================================
    // PASS 2 -- classify every alive vehicle that owns a scene entity.
    // ================================================================================

    // [DIAG] NOT IN THE X360 BINARY -- the two counts the [T-collidable] witness prints at the tail.


    // 0x82730CE4..0x82730D1C == `this[(0x5064+i)*8] & this[(0x505A+i)*8]`, soa+80 & soa+0.
    TrafficBitArray lAliveWithEntities;
    lAliveWithEntities.SetAnd(mVehicleSoaData.mVehiclesWithEntities,
                              mVehicleSoaData.mAliveVehicles);

    // 0x82730D20..0x82730D88 builds the candidate set as a third stack bit array,
    //   (mVehiclesToUpdateCollidables & mVehiclesWithEntities & mAliveVehicles) | (alive & physical)
    // and then walks (alive & withEntities). The `& lAliveWithEntities` term is redundant with
    // the walk itself, so the two remaining terms are tested per vehicle below instead of
    // materialising the array -- value-identical, and it sidesteps the fact that
    // mVehiclesToUpdateCollidables is a FastBitArray<600> while the SoA sets are
    // FastBitArray<601> (same ten fields, different C++ types).

    // (FX-TRAFFIC5: the "[PC SAFETY]" sweep that stood here -- RemoveForCollision /
    // RemoveVolumeInstance / SetCollidable(false) over ~alive & collidable -- is NOT in the X360
    // binary and is retired. Its DELETE-WHEN is met: KillDyingVehicleEntities @0x82741E40 is
    // bodied and runs immediately before this function inside the same `!IsPaused() &&
    // !lbSimPaused` block of PreSceneUpdate (KillDying -> CreateNewVehicleEntities -> here), and
    // its collidable arm tears down exactly those registrations, so the sweep could never fire.)

    for (TrafficBitArray::Iterator lIt = lAliveWithEntities.Begin();
         lIt != lAliveWithEntities.End();
         ++lIt)
    {
        const u32 luVehicle = static_cast<u32>(lIt.GetIndex());

        bool lbCollidable = false;   // r15
        bool lbAvoidable  = false;   // r25
        bool lbCandidate  = false;   // r16

        const bool lbPhysical = mVehicleSoaData.mPhysicalVehicles.IsBitSet(luVehicle);

        if (mVehiclesToUpdateCollidables.IsBitSet(luVehicle) || lbPhysical)
        {
            lbCandidate = true;

            if (lbPhysical)
            {
                // 0x827318F4: a physical car is unconditionally both, no distance test.
                lbCollidable = true;
                lbAvoidable  = true;
                mVehiclesAvoidableLastFrame.SetBit(luVehicle);
            }
            else
            {
                // 0x82731634..0x827318E8. Nearest source, seeded with the constant's FLT_MAX
                // lane so an empty source list leaves every car non-collidable.
                const Vector3 lPosition = GetVehicleTransform(luVehicle).Pos();

                f32 lfNearestSq = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.z;
                for (u32 luSource = 0; luSource < lSourcePositions.GetLength(); ++luSource)
                {
                    const Vector3 lToSource = lPosition - lSourcePositions[luSource];
                    const f32 lfDistSq = rw::math::vpu::Dot(lToSource, lToSource);
                    // 0x827316C4 `vminfp128 v127, v127, v0`: a NaN distance (a NaN race-car /
                    // physical / camera source) becomes the nearest and stays it, so the two
                    // `vcmpgtfp128.` gates below fail -- neither avoidable nor collidable. (A plain
                    // `<` skipped the NaN source and could still classify the car; REVIEW_G.)
                    lfNearestSq = AvoidVmxMin(lfNearestSq, lfDistSq);
                }

                if (kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.x > lfNearestSq)
                {
                    lbAvoidable = true;
                    mVehiclesAvoidableLastFrame.SetBit(luVehicle);

                    CGS_ASSERT_AT(kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.y <
                               kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.x,
                               "kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[1] < "
                               "kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W[0]", CGS_ARTIST_FILE, 4953);  // .cpp 4953

                    if (kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.y > lfNearestSq)
                    {
                        lbCollidable = true;   // 0x827318EC
                    }
                }
            }
        }
        else if (mVehiclesAvoidableLastFrame.IsBitSet(luVehicle))
        {
            // 0x82731A54..0x82731D18 (PS3 twin 0x921484, the same leg with DWARF names). A car in
            // the half this frame does NOT re-evaluate stays in the avoidance cache when it was
            // avoidable at its last evaluation: `ldx` of mVehiclesAvoidableLastFrame (+0x72578),
            // bit set -> r25 = 1 (avoidable, never collidable -- r15 stays 0), and the carry-over
            // is consumed (`andc` + `stdx` at 0x82731D14). A car that is still avoidable sets the
            // bit again on its next evaluated frame, so the cache holds BOTH halves of the pool
            // every frame; without this leg it held only the evaluated half and alternated.
            lbAvoidable = true;
            mVehiclesAvoidableLastFrame.UnSetBit(luVehicle);

        }

        // 0x82731D20: hidden traffic is never solid and never cached.
        if (mbTrafficIsHidden)
        {
            lbAvoidable  = false;
            lbCollidable = false;
        }

        // 0x82731D58: this + (luVehicle + 0x55)*128 == &maVehicles[luVehicle].
        Vehicle* lpVehicle = GetVehicle(luVehicle);
        CGS_ASSERT_AT(lpVehicle->IsAlive(),    "lpVehicle->IsAlive()", CGS_ARTIST_FILE, 4987);     // baked .cpp 4987
        CGS_ASSERT_AT(lpVehicle->HasEntity(),  "lpVehicle->HasEntity()", CGS_ARTIST_FILE, 4988);   // baked .cpp 4988

        if (lbAvoidable)
        {
            // 0x82731DE4..0x82731FF0 -- cache this car in the 4-wide packet list.
            const Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
            const Vector3 lFacing   = lTransform.At();    // +0x20, the zAxis row
            const Vector3 lPosition = lTransform.Pos();   // +0x30

            CGS_ASSERT(lpVehicle->IsAlive(), "IsAlive()");   // BrnTrafficVehicle.h:0x26B
            const f32 lfSpeed = lpVehicle->GetSpeed().GetFloat();

            const VehicleTypeRuntime* lpVehicleTypeRuntime =
                GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
            CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_FILE, 5020);   // baked .cpp 5020

            SetPacketLane(lPacket,
                          luPacketLane & 3u,
                          lPosition,
                          PickMotionLane(lFacing * lfSpeed, lFacing),
                          lpVehicleTypeRuntime->GetBBoxHalfSize());

            if ((luPacketLane & 3u) == 3u &&
                mCachedCollidableList.GetLength() != KU_MAX_COLLIDABLE_CACHED_TRAFFIC_ARRAY)
            {
                mCachedCollidableList.Append(lPacket);   // 0x82731FE4
            }
            ++luPacketLane;

        }

        if (!lbCandidate && !mbTrafficIsHidden)
        {
            // 0x82731FF4..0x82732008: a car this frame's half does not cover keeps whatever
            // collision state it already has. Next frame's `~` covers it.
            continue;
        }

        // 0x8273222C: the CURRENT SoA bit, read through the iterator's own field/mask.
        const bool lbWasCollidable = mVehicleSoaData.mCollidableVehicles.IsBitSet(luVehicle);

        if (lbCollidable == lbWasCollidable)
        {
            // 0x8273228C: nothing to post; just tripwire the flag against the SoA bit.
            CGS_ASSERT(lpVehicle->IsCollidable() == lbCollidable,
                       "Collidable flag out of sync for vehicle");   // baked .cpp 5041
            continue;
        }

        // 0x82732300.
        const CgsSceneManager::VolumeInstanceId lVolumeInstanceId =
            MakeTrafficVolumeInstanceId(luVehicle);

        if (lbCollidable)
        {
            CGS_ASSERT(lpVehicle->IsAlive(), "IsAlive()");   // BrnTrafficVehicle.h:0x312

            const VehicleTypeRuntime* lpVehicleTypeRuntime =
                GetVehicleTypeRuntime(lpVehicle->GetVehicleType());

            // 0x82732360..0x82732424. The three axis rows are multiplied by a vector the
            // console builds out of vspltisw 1 -> vcsxwfp == 1.0f, i.e. the rotation is
            // UNCHANGED; the only real edit is the translation row, which becomes
            // TransformPoint(transform, mBBoxOffset). That is the same bbox-offset transform
            // GenerateSceneUpdateEvents' collidable arm publishes each frame -- the shared
            // per-TYPE BoxVolume Prepare stage 3 registers already carries the real
            // half-extents, so no scale belongs here.
            Matrix44Affine lTransform = GetVehicleTransform(luVehicle);
            const Vector3 lForward = lTransform.At();
            lTransform.wAxis = rw::math::vpu::TransformPoint(
                lTransform, lpVehicleTypeRuntime->GetBBoxOffset());

            CGS_ASSERT(lpVehicle->IsAlive(), "IsAlive()");   // BrnTrafficVehicle.h:0x312

            // 0x82732454 `addi r11, r11, 0x24` -- VolumeId(KU_HACK_BASE_VOLUME_ID + type), the
            // id space Prepare stage 3 (_wQ7_02.cpp:721-792) already registered one shared
            // rw::collision::BoxVolume per vehicle TYPE into.
            const CgsSceneManager::VolumeId lVolumeId(
                static_cast<u64>(36u + lpVehicle->GetVehicleType()));

            lpOutput->GetSceneInputInterface()->AddVolumeInstance(
                lVolumeInstanceId, lVolumeId, lTransform);

            // 0x8273248C..0x827324BC: the swept padding == the car's facing axis times the
            // distance it covers this frame (GetSpeed() * mfSimTimeStepVec, this+0x71410).
            const Vector3 lPadding = lForward * (lpVehicle->GetSpeed().GetFloat() * mfSimTimeStepVec.mV.x);

            lpOutput->GetSceneInputInterface()->AddForCollision(
                lVolumeInstanceId,
                static_cast<CgsSceneManager::SceneManagerIO::InEventAddForCollision::CullingGroup>(
                    KU_TRAFFIC_CULLING_GROUP),                            // li r5, 2
                rw::physics::ACTIVE_BODY,                                 // li r6, 4
                lPadding,
                CgsSceneManager::SceneManagerIO::E_DO_NOT_ADD_TO_CACHE_MANAGER);   // li r7, 2

            lpVehicle->SetCollidable(true, lIt, mVehicleSoaData);
        }
        else
        {
            // 0x82732508: the exact mirror -- collision first, then the volume instance.
            lpOutput->GetSceneInputInterface()->RemoveForCollision(lVolumeInstanceId);
            lpOutput->GetSceneInputInterface()->RemoveVolumeInstance(lVolumeInstanceId);
            lpVehicle->SetCollidable(false, lIt, mVehicleSoaData);
        }
    }

    // ================================================================================
    // PASS 3 -- flush the partial packet, then flip the half-pool selector.
    // ================================================================================

    // 0x8273284C..0x82732984. The unused lanes are padded with position == the constant's
    // FLT_MAX lane (so the avoidance search can never pick them) and velocity == 0. The two
    // half-extent lanes are deliberately left as they were: the console writes neither.
    const u32 luPartialLanes = luPacketLane & 3u;
    if (luPartialLanes != 0 &&
        mCachedCollidableList.GetLength() != KU_MAX_COLLIDABLE_CACHED_TRAFFIC_ARRAY)
    {
        const f32 lfFar = kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W.mV.z;
        for (u32 luLane = luPartialLanes; luLane < 4u; ++luLane)
        {
            SetLane(lPacket.mPosition_X, luLane, lfFar);
            SetLane(lPacket.mPosition_Y, luLane, lfFar);
            SetLane(lPacket.mPosition_Z, luLane, lfFar);

            SetLane(lPacket.mLinearVelocity_X, luLane, 0.0f);   // flt_82001CC0
            SetLane(lPacket.mLinearVelocity_Y, luLane, 0.0f);
            SetLane(lPacket.mLinearVelocity_Z, luLane, 0.0f);
        }
        mCachedCollidableList.Append(lPacket);
    }

    // 0x82732988..0x827329B4: `this[(0xE4A5+i)*8] = ~this[(0xE4A5+i)*8]` over all ten fields.
    // Construct seeds the first 300 bits, so this alternates which half of the 600-car pool is
    // re-evaluated. It is NOT a clear-and-rebuild: dropping it pins the sweep to one half.
    mVehiclesToUpdateCollidables.SetInverse(mVehiclesToUpdateCollidables);

    // [DIAG] NOT IN THE X360 BINARY -- BRN_TRAFFIC_DIAG witness of the carry-over leg: six
    // consecutive frames out of every 120, capped. `carried` is how many cars of the half NOT
    // re-evaluated this frame stayed in the avoidance cache through mVehiclesAvoidableLastFrame
    // (0x82731A54..0x82731D18); on a pre-FX-TRAFFIC5 exe that count was always 0 and the packet
    // count alternated between the two halves.

}

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT4_02.cpp (wave T4) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT4_02.cpp
//
//   TrafficEntityModule::BuildPotentialCollisionList  @0x8274B378   (78 insns)
//   TrafficEntityModule::HandleHalfPotentialContact   @0x82747F58   (~120 insns)
//
// THE OVERLAP-PAIR HALF OF THE PROMOTION CHAIN. Once UpdateCollidableVehicles (_wT4_01.cpp)
// gives a traffic car a scene collision volume, the broad phase starts emitting race-car-vs-
// traffic overlap pairs; the scene publishes them RAW (BridgeOverlapGenerationToOutputBuffer
// deliberately ignores mbCull) and WorldModule::BridgeSceneContactsToTrafficModule_PrePhysics
// @0x827ABC50 -- LIVE and mounted -- copies them into InputBuffer_PrePhysics. These two
// functions are what turns such a pair into a physics body.
//
// MOUNT REQUIRED (conductor-owned): add
//   echo "%SRC%\GameSource\World\EntityModules\TrafficEntityModule\BrnTrafficEntityModule_wT4_02.cpp"
// to tools/build/build_game_exe.bat beside the other TrafficEntityModule mounts, in the SAME
// change that retires the gate in _wQ7_01.cpp, or the exe link fails with LNK2019.
//
// DELIBERATELY NOT HARDENED. This route does NOT go through SafeRequestMakeVehiclePhysical:
// it does not test mbTrafficIsHidden, does not read GetPhysicalReason and does not consult the
// 25-slot maTrafficPhysicsInfoListBits budget. That is the console (0x827480AC jumps straight
// to AddVehicleToPhysics). The real budget is the physics side's 20 slots, whose recycler
// GetLeastInterestingFullyPhysicalVehicle + RecycleTrafficVehicle is already bodied.
//
// GLOBAL vs PHYSICAL, the recurring wave-3 bug: `(id >> 10) & 0x3FFF` is the scene EntityId's
// 14-bit entity index, i.e. a GLOBAL traffic index in [0,600), and AddVehicleToPhysics's
// luVehicle is global too. The 20-slot PHYSICAL index only exists on the far side of
// PhysicalTrafficManager::mu8GlobalToPhysicalEntityIndexMap. Do not cross them.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT5_01.cpp (wave T5) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT5_01.cpp -- THE TWO PRODUCERS THE CRASH SURFACE WAS WAITING ON.
//
//   TrafficEntityModule::UpdateCrashSlider                      @0x82715A18  (133 insns)
//   TrafficEntityModule::JunctionFUP_StopOffscreenTraffic       @0x82719868  (83 insns)
//   TrafficEntityModule::JunctionFUP_TryClearupNonMovingPhysical@0x8273F2E8  (75 insns)
//   TrafficEntityModule::UpdateJunctionFUP                      @0x82745218  (1365 insns)
//   TrafficEntityModule::EnsureVehicleRemovedFromCrashModule    @0x8271FBE8  (185 insns)
//
// WHY THIS FILE EXISTS. Wave T2/T6 landed the whole crash surface -- the crashing-things
// producer and both reactions (UpdateParams_TryAvoidCrashing / _TryStartSympatheticCrashing,
// _wT2_06.cpp) -- and measured them working when FORCED. On the shipped path both arms were
// still dead, because their two GATE INPUTS had no producer anywhere in the tree:
//
//   NeedToTakeActionAgainstJunctionFUP()  reads mfJunctionFUP           <- UpdateJunctionFUP
//   ShouldBeHollywoodAction()             reads mfCrashSliderFinalValue <- UpdateCrashSlider
//
// Both predicates were bodied and correct and both were CONSTANT FALSE. These are the writers.
//
// ⚠️ TWO STALE PARK NOTES, both false, both checked against the image before being deleted:
//   * _wQ7_01.cpp logged `UpdateJunctionFUP (no export dumped)`. The per-function export
//     EXISTS (.ida-exports/BURNOUT_X360_ARTIST.XEX/0x82745218.json, 1365 asm lines).
//   * BrnTrafficEntityModule.h declared
//         void JunctionFUP_TryClearupNonMovingPhysical();
//     with NO parameters and a void return. The console is
//         bool JunctionFUP_TryClearupNonMovingPhysical(const FastBitArray<601>::Iterator&, bool)
//     -- r4 is the live iterator (`lwz r11, 0(r28)` == miIndex), r5 the bool (`clrlwi r11,r5,24`),
//     and r3 returns 0/1 at 0x8273F308 / 0x8273F408. Both DWARF dumps agree with the asm.
//     Its sibling was declared `void f(void*, bool)`; the first parameter is the iterator too.
//     Corrected in the header. This is the third wrong declaration found in this cluster.
//
// ⛔⛔ THE CONSTANT TRAP THIS FILE WALKED THROUGH. Every score/radius UpdateJunctionFUP uses is
// a `VecFloat` in the DYNAMICALLY-INITIALISED .data page at 0x8300Cxxx. Reading that page out
// of the image gives 0.0 for ALL of them -- the whole 0x8300C000..0x8300D000 page is zero in
// the loaded image (verified word by word). Taking those zeros would have made every vehicle
// score 0, left mfJunctionFUP identically 0, and produced a perfectly plausible "the avoid arm
// still never fires" -- the project's placeholder-identity failure class, silent and total.
// The values below come from the DYN-INIT THUNKS, each `lfs f0,<src> ; stfs -0x10(r1) ;
// lvx v0,r0,r10 ; vspltw v0,v0,0 ; stvx128 v0,r0,r11` i.e. dst_quad = splat(src_scalar):
//
//   thunk @0x82C66CF0  0x8300CC50 <- splat(flt_8200426C) ==     5.0f
//   thunk @0x82C66D18  0x8300CEC0 <- splat(flt_820BA5E8) ==    30.0f
//   thunk @0x82C66D40  0x8300C9D0 <- splat(flt_820BA7E4) ==    20.0f
//   thunk @0x82C66D68  0x8300CB00 <- splat(flt_820C07FC) == 14400.0f
//   thunk @0x82C65D08  0x8300CAD0 <- splat(flt_8200D4E4) ==  3600.0f
//
// ⭐ THE MAPPING IS CONFIRMED TWICE, INDEPENDENTLY. (a) By behaviour: the 30.0f arm is the one
// guarded by mbIsFatallyCrashing, the 20.0f arm by mfTimeNotDriving >= 6.0f, the 5.0f arm is
// the fall-through. (b) By ORDER: C++ static initialisers run in declaration order within a
// TU, and the thunks in the 0x82C66Cxx run fire 0.001 -> 5.0 -> 30.0 -> 20.0 -> 14400.0, which
// is exactly the DecFIGS declaration order of
//   KF_IS_SIMILAR_TOLLERANCE (.cpp:339), KF_JUNCTION_FUP_PHYSICAL_SCORE (:345),
//   KF_JUNCTION_FUP_FATAL_SCORE (:346), KF_JUNCTION_FUP_NOT_DRIVING_SCORE (:347),
//   KF_JUNCTION_FUP_FAR_FROM_BEHAVIOUR_CENTRE_SQ (:351).
// The two derivations agree constant for constant, and 3600.0f reproduces the value an earlier
// wave recovered for KF_JUNCTION_FUP_MAX_RADIUS_SQ from a different call site.
// (The .rdata reader used is scratchpad/x360rd.py, re-verified against the
// CrashedStuntHudState::GetResourcesToLoad @0x82508510 listing before any value was taken.)
//
// PLAIN .rdata constants (static, read directly, no thunk):
//   flt_820BA290 ==  65.0f  KF_JUNCTION_FUP_SCORE_NEEDS_ACTION
//   flt_820BA294 == 200.0f  KF_JUNCTION_FUP_ONLINE_SCORE_NEEDS_ACTION
//   flt_820BA8F8 ==   6.0f  KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME
//   flt_82001C98 ==   1.0f  KF_JUNCTION_FUP_TIME_TILL_NEXT_PHYSICAL_KILL
//   flt_820BA62C ==   0.5f  KF_JUNCTION_FUP_TIME_TILL_NEXT_ONLINE_PHYSICAL_KILL
//   flt_820BA5C8/5E4/5F4/5E8/5DC/8200426C/82004014/820BC59C -- the crash-slider set, below.
//
// MOUNT REQUIRED (conductor-owned): add
//   echo "%SRC%\GameSource\World\EntityModules\TrafficEntityModule\BrnTrafficEntityModule_wT5_01.cpp"
// to tools/build/build_game_exe.bat in the SAME change that retires the gates in _wQ7_01.cpp
// and _wT1_02.cpp, or the exe link fails with LNK2019.
//
// Layout is host-native: every member is reached by name. The console displacements in the
// comments only attest which member a line resolves to.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT6_01.cpp (wave T6) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT6_01.cpp -- the traffic-jam relief valve.
//
//   TrafficEntityModule::NukeTrafficJams  @0x827353E8  (DWARF :1551, .cpp 8056)  1104 insns
//
// The console's answer to a self-inflicted jam. The reactive AI (swerve / give-up /
// stop-for-obstruction) can wedge a run of cars nose-to-tail at walking pace, and once that
// happens nothing else in the module can reach them: RemoveVehicle is driven by the junction
// FUP score, which for a stalled junction pins below its 65 threshold and stays there.
// NukeTrafficJams NEVER CONSULTS THAT SCORE. That is the whole point of it -- it is a second,
// independent path to Param::SetShouldBeRemoved that a stuck junction cannot starve.
//
// The consumer half of the valve is ALREADY LIVE: UpdateParams (_wT2_02.cpp:223) tests
// E_FLAG_SHOULD_BE_REMOVED and calls the bodied KillParam. So this one function closes it.
//
// ---- WHAT THE ASM ACTUALLY DOES (read 2026-08-29; Hex-Rays FAILED on this body) ------------
// The IDA pseudocode carries "local variable allocation has failed, the output may be wrong!"
// and it is wrong in ways that matter -- it aliases the stack iterator with the Vector3 out-
// slot, renders the run-walk links through a u16* it never scales consistently, and drops the
// early-outs. Every statement below is off the DISASSEMBLY, with the address range in-line.
//
// Outer walk: FastBitArray<600>::Iterator over mParamSoaData.mAliveParams (this+0x3D700).
// For each alive param not already swallowed by an earlier run:
//   1. walk the doubly-linked param list BOTH ways from it, collecting the maximal run of
//      consecutive params that are (a) miBehaviour == 5 and (b) mfSpeed < 5.0 m/s;
//   2. if the run is LONGER THAN FOUR params, it is a jam -- drain it;
//   3. draining marks EVERY THIRD collected param SetShouldBeRemoved, skipping any the player
//      can see (rendered last frame, or within 40 m of the camera).
//
// ⭐ THREE THINGS THE PROSE DESCRIPTION OF THIS FUNCTION HAS BEEN GETTING WRONG, all measured:
//   * THE DRAIN STRIDE IS THREE, NOT ONE (`addi r25, r25, 3` @0x827361FC). The console thins a
//     jam to a third of its cars; it does not delete it. A stride-1 reconstruction would empty
//     a whole queue in one frame and read as a spawn bug.
//   * A JAM IS FIVE CARS, NOT TWO (`cmplwi r11, 4 / ble` @0x82735F0C). Four stopped cars in a
//     row are a red light, not a jam, and the console leaves them alone.
//   * THE CAMERA TEST IS GATED ON mbAllowDivergentBehaviour (+0x717E7, @0x82735F5C), NOT on
//     mbIsOnlineGameMode. Those are different conditions: the flag is
//     `!mbIsOnlineGameMode || mbPlayingShowtimeMode` (_wT1_01.cpp:207), so ONLINE SHOWTIME
//     still runs the camera test. "offline tests, online skips" is only true off-showtime.
//
// ---- what is NOT here, deliberately ---------------------------------------------------------
// The console composes six of its asserts through CgsDev::StrStream ("Index " << i << " is out
// of range (max bits: " << 600 << "\n"). Every one of those belongs to a FastBitArray or Array
// accessor, not to this function -- per this tree's convention (see RemoveVehicle's banner in
// _wT5_01.cpp) an accessor's own assert is NOT restated at the call site. The ONE assert baked
// against BrnTrafficEntityModule.cpp -- "luCurrParam < KU_MAX_PARAMS" at .cpp 8056 -- is this
// function's own and is kept.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT6_02.cpp (wave T6) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT6_02.cpp -- the traffic module's per-event arming.
//
//   TrafficEntityModule::HandlePrepareForModeAction @0x827480D8 (DWARF .cpp 6808)  475 insns
//
// ⭐⭐⭐ THIS IS THE REAL SHOWTIME GATE. mbPlayingShowtimeMode (+0x717DD) has exactly TWO
// writers in the whole ARTIST image: UpdateCrashSlider @0x82715A28's mbDEBUGFakeShowtime
// mirror (bodied, _wT5_01.cpp) and this function. Everything downstream of showtime --
// SpawnShowtimeTraffic, the crash-magnet list, the killzone suppression, the divergent-
// behaviour split -- reads that one byte, so until this function existed a player who
// entered showtime through the actual mode path got ordinary traffic. That is why the
// previous wave had to drive showtime through the console's own "Fake Showtime" debug member
// to measure the spawner at all.
//
// It is also where the mode's traffic personality is set, which is why it feeds the
// responsive-traffic work as much as the showtime work:
//   meGameMode, mbIsOnlineGameMode, mbGameModeAllowsSwerving, mbHardcoreSwerveForMode,
//   mbGameModeAllowsKillzones, mbGameModeClearsTraffic, mbAllowDivergentBehaviour,
//   mfGameModeDensityScale, miBigVehicleAmount, mfSpeedMultiplier, and the four crash-slider
//   scalars.
//
// ---- THE PARAMETER LIST IS THREE, NOT FIVE -------------------------------------------------
// Hex-Rays prints `(int result, unsigned __int8 *a2, int a3, int a4, int a5)`. The prologue
// reads r3/r4/r5 and NOTHING else (`mr r16,r4` @0x827480EC, `mr r31,r3` @0x827480F4,
// `mr r30,r5` @0x827480F8); a4/a5 are decompiler noise from the variadic-looking StrStream
// call in the online-reset warning arm. The console's own assert strings name the two real
// arguments: "lpInput" (.cpp 6808) and "lpPFMAction" (.cpp 6809).
//
// ---- lpGameModeParams IS EMBEDDED, NOT A POINTER -------------------------------------------
// `addi r26, r30, 0x30` then the "lpGameModeParams != NULL" assert (.cpp 6812) on r26: the
// GameModeParams sits INSIDE the action at +0x30, and the console still null-checks the
// interior address (which can only be null if the action itself is at -0x30). The check is
// reproduced, because it is what the binary does; it is not a bug worth "fixing".
// BrnPhysicsModuleGameActions.cpp:109 records the identical `event + 0x30 ; lbz 0x94 ;
// lwz 0x148 ; ld 0x860` triple from the physics module's own copy of this handler.
//
// ---- constants -----------------------------------------------------------------------------
// ⛔ INIT-ORDER CHECKED, BOTH EDGES (2026-08-29). Every literal below is a plain static
// .rdata constant: scanning the ASSEMBLY of all 30,084 exported ARTIST functions finds ZERO
// store instructions targeting flt_820BA5C8 / flt_82001CC0 / flt_820BA5E4 / flt_82001C98 /
// flt_820BA2A8 / flt_820BA5E8 / flt_82004744 / flt_820BA5DC / flt_820BA294. No CRT thunk
// writes them, so no thunk can observe a half-built dependency and there is no init-order
// question to answer -- the image value IS the shipped value, and "recovering a truer value"
// would be the wrong move. Six of the nine are independently confirmed by _wT5_01.cpp's
// already-committed crash-slider table, derived by a different wave from a different function.
// ============================================================================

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wT6_03.cpp (wave T6) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wT6_03.cpp -- the traffic module's game-action dispatch.
//
//   TrafficEntityModule::HandleExternalRequests @0x8274B660 (.cpp 5833)  491 insns
//
// ⭐ WHY THIS STARTED AS A PARTIAL. HandlePrepareForModeAction (_wT6_02.cpp) is the only
// non-debug writer of mbPlayingShowtimeMode, and this is its ONLY caller. Without it the
// handler is not merely unreached -- it is DISCARDED: /Gy + /OPT:REF drops a function with no
// caller, and it is measurably absent from Burnout_PC.map. So "the showtime gate is bodied"
// and "showtime is reachable through the real mode path" are two different claims, and only
// this file joins them.
//
// ✅ COMPLETE since crash parity FX-TRAFFICLIGHTS (2026-09-25). The console's switch has
// seventeen arms over twenty-one action ids of the post-physics game-action queue (13, 23, 28,
// 30, 34, 39, 47, 73, 75, 77, 97..100 in one arm, 110, 143, 192, 225 + 226 in one arm, 236,
// 244) plus the post-loop Picture Paradise tail, and every one is reconstructed below. The last wave added 13, 30, 73, 75, 77, 110, 192, 244, the
// tail, and the three callees they needed (HideAllTraffic, UnhideAllTraffic, FireKillZone,
// bodied after this function; TrafficData::FindKillZone in BrnTrafficData.cpp). The switch
// DEFAULT is the console's own: an id the table does not list is skipped.
//
// ---- the switch value is the ACTION ID, not the jump-table index ---------------------------
// IDA labels the arm below "jumptable 8274B7EC case 10", which is the TABLE index; the console
// biases the id by 13 before indexing (`cmplwi r11, 0xE7` @0x8274B7D0 bounds a 232-entry
// table). The real id is 23 -- the same E_ACTION_PREPARE_FOR_MODE that
// RaceCarEntityModule's own dispatch takes (BrnRaceCarEntityModule.cpp:2499). Reading the
// table index as the case label would have wired this handler to action 10.
// ============================================================================

namespace BrnTraffic
{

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wG_Stages.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wG_Stages.cpp -- TrafficEntityModule::PostSceneUpdate.
// ============================================================================

namespace BrnTraffic
{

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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wG_PostScene.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wG_PostScene.cpp
//
// The post-scene stage helpers TrafficEntityModule::PostSceneUpdate calls, plus the
// AI-entity builder one of them uses:
//   PostNearbyTrafficSceneQueryRequest   -- the player-centred coarse sphere query
//   CleanUpCrashedVehicles               -- drain the crash module's cleanup queue
//   HandleCrashingNetworkTraffic         -- drain the network crash-start queue
//   ConvertSceneResultsToTrafficDataForAI-- last frame's per-race-car nearby-traffic
//                                           lists into the AI interface
//   AIPostSceneQueryRequests             -- one coarse frustum query per active race car
//   CreateTrafficAIEntity                -- build one AI-visible traffic record
// ============================================================================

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
// CreateTrafficAIEntity
//
// Build one AI-visible record for traffic vehicle luIndex: its planar centre and velocity
// (both world XZ) and its eight world-space bounding-box corners.
// ----------------------------------------------------------------------------
void TrafficEntityModule::CreateTrafficAIEntity( u32                             luIndex,
                                                 const VehicleTypeRuntime*       lpVehicleTypeRuntime,
                                                 EActiveRaceCarIndex             leRaceCarIndex,
                                                 BrnTrafficIO::TrafficAIEntity*  lpOutEntity ) const
{

    const Matrix44Affine lTransform = GetVehicleTransform( luIndex );
    const Vehicle*       lpVehicle  = GetVehicle( luIndex );

    const Vector3 lBBoxOffset   = lpVehicleTypeRuntime->GetBBoxOffset();
    const Vector3 lBBoxHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();

    lpOutEntity->meNearbyRaceCarIndex = leRaceCarIndex;
    lpOutEntity->mVelocity.SetZero();

    // The AI works in the world XZ plane: lane 0 is world X, lane 1 is world Z. Only those
    // two lanes of mCentre are written -- the record's remaining centre lanes are not read.
    lpOutEntity->mCentre.mV.x = lTransform.Pos().mV.x + lBBoxOffset.mV.x;
    lpOutEntity->mCentre.mV.y = lTransform.Pos().mV.z + lBBoxOffset.mV.z;

    const f32 lfSpeed = lpVehicle->GetSpeed().GetFloat();
    lpOutEntity->mVelocity.mV.x = lTransform.At().mV.x * lfSpeed;
    lpOutEntity->mVelocity.mV.y = lTransform.At().mV.z * lfSpeed;

    // Corner i takes +X for bit 0, +Y for bit 1 and -Z for bit 2, all about the box offset,
    // then rides the vehicle transform into world space.
    for ( s32 liCorner = 0; liCorner < BrnTrafficIO::KI_BB_NUM_CORNERS; ++liCorner )
    {
        const f32 lfLocalX = lBBoxOffset.mV.x
                           + ( ( liCorner & 1 ) != 0 ?  lBBoxHalfSize.mV.x : -lBBoxHalfSize.mV.x );
        const f32 lfLocalY = lBBoxOffset.mV.y
                           + ( ( liCorner & 2 ) != 0 ?  lBBoxHalfSize.mV.y : -lBBoxHalfSize.mV.y );
        const f32 lfLocalZ = lBBoxOffset.mV.z
                           + ( ( liCorner & 4 ) != 0 ? -lBBoxHalfSize.mV.z :  lBBoxHalfSize.mV.z );

        Vector3 lWorld;
        lWorld.mV.x = lTransform.Right().mV.x * lfLocalX + lTransform.Up().mV.x * lfLocalY
                 + lTransform.At().mV.x    * lfLocalZ + lTransform.Pos().mV.x;
        lWorld.mV.y = lTransform.Right().mV.y * lfLocalX + lTransform.Up().mV.y * lfLocalY
                 + lTransform.At().mV.y    * lfLocalZ + lTransform.Pos().mV.y;
        lWorld.mV.z = lTransform.Right().mV.z * lfLocalX + lTransform.Up().mV.z * lfLocalY
                 + lTransform.At().mV.z    * lfLocalZ + lTransform.Pos().mV.z;
        lWorld.mV.w = 0.0f;

        lpOutEntity->maBBCorners[ liCorner ] = lWorld;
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

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wG_NearbyTrafficResults.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wG_NearbyTrafficResults.cpp
//
// TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults -- the post-physics drain of
// the player-centred coarse sphere query PostNearbyTrafficSceneQueryRequest posts.
//
// One matching result batch carries the entity ids the sphere swept up. Per traffic id the
// drain publishes a traffic->director record and a traffic->sound record; per traffic AND
// race-car id it records a near-miss candidate. It is the SOLE producer of the module's two
// near-miss collections.
// ============================================================================

namespace BrnTraffic
{

namespace
{
// (fold: an identical definition of KU_NEARBY_TRAFFIC_SPHERE_QUERY_ID was dropped here -- this TU defines it once, above)

    // The player has to be moving for a pass to count as a near miss at all.
    // ...and has to pass this close. Traffic and race cars carry different bounds.

    // Showtime keeps at most this many traffic horns sounding at once, and only for cars
    // inside a flat disc about the player's ground position. The radius is carried squared.
    const s32 KI_MAX_HOOTING_VEHICLES           = 10;


// (fold: an identical definition of TrafficDiagEnabled was dropped here -- this TU defines it once, above)

    // One-shot: the first matching result batch that carried anything. This is the TRANSPORT
    // witness -- query posted, sphere answered, bridge carried, drain reached -- and it is
    // independent of whether any of those entities turns out to be close enough to be a near
    // miss, which the drain witness on the consumer side reports.
    bool s_bResultBatchLogged = false;

    // The vector zero test both tripwires expand inline. rw::math::vpu::IsZero is declared in
    // the vendor math home but has no body in this tree, so the lane comparison is written
    // out here rather than left as an unresolved call. The ship's fourth lane is a copy of
    // the first, so only x/y/z are distinct.
    bool IsZeroPosition( const Vector3& lrPosition )
    {
        return std::fabs( lrPosition.mV.x ) <= rw::math::fpu::EPSILON
            && std::fabs( lrPosition.mV.y ) <= rw::math::fpu::EPSILON
            && std::fabs( lrPosition.mV.z ) <= rw::math::fpu::EPSILON;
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
        BrnTrafficIO::OutputBuffer_PostPhysics*      lpOutput )
{
    CGS_ASSERT_AT( lpOutput != NULL, "lpOutput != NULL" , CGS_ARTIST_FILE, 14212);                      // baked line 14212

    const BrnTrafficIO::InputBuffer_PostPhysics::SceneResultQueue* lpResultQueue =
        lpInput->GetSceneResultQueue();

    if ( lpResultQueue->GetLength() == 0 )
    {
        return;
    }

    // The hooting tally spans the WHOLE drain: it is set up once, before the first batch, and
    // is never reset per batch or per result.
    s32 liHootingVehicles = 0;

    const CgsModule::Event* lpEvent     = NULL;
    s32                     liEventSize = 0;
    lpResultQueue->GetFirstEvent( &lpEvent, &liEventSize );

    while ( lpEvent != NULL )
    {
        const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult* lpResults =
            static_cast<const CgsSceneManager::SceneManagerIO::OutCoarseQueryResult*>( lpEvent );

        if ( lpResults->mQueryId.mId == K_TRAFFIC_VOLUME_QUERY_ID.mId )
        {
            // DIAG. NOT IN THE ORIGINAL BINARY. DELETE-WHEN-STABLE.

            const Vector3 lPlayerPosition =
                lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition();

            const EActiveRaceCarIndex lePlayerCar =
                lpInput->GetActiveRaceCarOutputInterface()->GetPlayerActiveRaceCarIndex();

            const f32 lfPlayerSpeedMPH =
                lpInput->GetActiveRaceCarOutputInterface()
                       ->GetRaceCarState( lePlayerCar )->mfSpeedMPH;

            // Both collections are rebuilt from scratch out of THIS batch.
            mNearMissTrafficCollection.Clear();
            mNearMissRaceCarCollection.Clear();

            for ( s32 liResult = 0; liResult < lpResults->miNumResults; ++liResult )
            {
                const CgsSceneManager::EntityId lEntityId = lpResults->GetEntityIds()[ liResult ];
                const u32                       luIndex   = lEntityId.GetEntityIndex();

                if ( lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
                {
                    CGS_ASSERT_AT( luIndex < KU_MAX_TOTAL_TRAFFIC,
                                "lEntityId.GetEntityIndex() < KU_MAX_TOTAL_TRAFFIC" , CGS_ARTIST_FILE, 14255);  // baked line 14255

                    // The duplicate tripwire walks the rest of the batch. ⚠️ Its bound is the
                    // ATTEMPTED count, not the WRITTEN one -- the producer keeps the two equal,
                    // and this is the bound the ship uses.
                    for ( s32 liOther = liResult + 1;
                          liOther < lpResults->miNumResultsAttempted;
                          ++liOther )
                    {
                        CGS_ASSERT( static_cast<u32>( lpResults->GetEntityIds()[ liOther ] )
                                        != static_cast<u32>( lEntityId ),
                                    "Found duplicate traffic entity in scene query result" ); // baked line 14261
                    }

                    const Vehicle* lpVehicle = GetVehicle( luIndex );

                    if ( lpVehicle->IsAlive() )
                    {
                        const Matrix44Affine lTransform = GetVehicleTransform( luIndex );

                        CGS_ASSERT( lpVehicle->HasEntity(), "lpVehicle->HasEntity()" ); // baked line 14273

                        const u32              luVehicleType = lpVehicle->GetVehicleType();
                        const VehicleTypeData* lpVehicleTypeData =
                            &mpData->mpaVehicleTypes[ luVehicleType ];
                        const CgsID lVehicleId =
                            mpData->mpaVehicleAssets[ lpVehicleTypeData->muAssetId ].GetVehicleId();

                        const VehicleTypeRuntime* lpVehicleTypeRuntime =
                            GetVehicleTypeRuntime( luVehicleType );
                        const Vector3 lBBoxOffset   = lpVehicleTypeRuntime->GetBBoxOffset();
                        const Vector3 lBBoxHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();

                        // The director is handed the BOX centre in world space, not the
                        // vehicle origin; the rest of the transform rides through unchanged.
                        BrnTrafficIO::TrafficDirectorEntity lDirectorEntity;
                        lDirectorEntity.mLocalTransform       = lTransform;
                        lDirectorEntity.mLocalTransform.Pos() = lTransform.Pos()
                                                              + lTransform.Right() * lBBoxOffset.mV.x
                                                              + lTransform.Up()    * lBBoxOffset.mV.y
                                                              + lTransform.At()    * lBBoxOffset.mV.z;
                        lDirectorEntity.mVelocity       = lTransform.At() * lpVehicle->GetSpeed().GetFloat();
                        lDirectorEntity.mHalfExtents    = lBBoxHalfSize;
                        lDirectorEntity.mVehicleId      = lVehicleId;
                        lDirectorEntity.mu16EntityIndex = static_cast<u16>( luIndex );

                        CgsContainers::Array<BrnTrafficIO::TrafficDirectorEntity, 32u>& lrDirectorEntities =
                            lpOutput->GetTrafficDirectorOutputInterface()
                                    ->GetTrafficDirectorEntityArray();

                        if ( !lrDirectorEntities.IsFull() )
                        {
                            lrDirectorEntities.Append( lDirectorEntity );
                        }

                        // The sound system gets everything EXCEPT the trailer slot.
                        if ( GetVehicleSpecies( luIndex ) != Vehicle::E_SPECIES_TRAILER )
                        {
                            CGS_ASSERT( lpVehicle->HasEntity(), "lpVehicle->HasEntity()" ); // baked line 14298

                            const u8 lu8VehicleClass =
                                mpData->mpaVehicleTypes[ lpVehicle->GetVehicleType() ].muVehicleClass;

                            bool lbIsEngineOn = true;
                            bool lbIsHooting  = lpVehicle->IsHornOn();
                            u8   lu8AlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_NONE;

                            if ( lpVehicle->IsOfStaticSpecies() )
                            {
                                // A parked car has no engine running and never sounds its horn
                                // as a horn. What it can do is set an alarm off, and the two
                                // alarm flavours alternate by vehicle index so a street of
                                // parked cars does not all wail the same way.
                                lbIsEngineOn = false;
                                lbIsHooting  = false;

                                if ( lpVehicle->IsAlarmOn() )
                                {
                                    if ( ( luIndex & 1 ) != 0 )
                                    {
                                        lbIsHooting  = lpVehicle->IsHornOn();
                                        lu8AlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_HORN;
                                    }
                                    else
                                    {
                                        lu8AlarmType = BrnTrafficIO::TrafficSoundEntity::E_ALARM_CLASSIC;
                                    }
                                }
                            }

                            if ( mbPlayingShowtimeMode && lbIsHooting )
                            {
                                if ( liHootingVehicles >= KI_MAX_HOOTING_VEHICLES )
                                {
                                    lbIsHooting = false;
                                }
                                else
                                {
                                    const Vector3 lToShowtimePlayer =
                                        lTransform.Pos() - mShowtimePlayerGroundPos;

                                    if ( rw::math::vpu::Dot( lToShowtimePlayer, lToShowtimePlayer )
                                             > kfShowTime_HornMaxDistSq_HornMaxHeight_ZW.GetX()
                                         || std::fabs( lToShowtimePlayer.mV.y )
                                             > kfShowTime_HornMaxDistSq_HornMaxHeight_ZW.GetY() )
                                    {
                                        lbIsHooting = false;
                                    }
                                }
                            }

                            if ( lbIsHooting )
                            {
                                ++liHootingVehicles;
                            }

                            const bool lbIsPhysical = lpVehicle->IsPhysical();

                            BrnTrafficIO::TrafficSoundEntity lSoundEntity;
                            lSoundEntity.mLocalTransform   = lTransform;
                            lSoundEntity.mEntityId = static_cast<u32>( lEntityId );
                            lSoundEntity.mfSpeed           = lpVehicle->GetSpeed().GetFloat();
                            lSoundEntity.mu16EntityIndex   = static_cast<u16>( luIndex );
                            lSoundEntity.muVehicleClass    = lu8VehicleClass;
                            lSoundEntity.mbIsEngineOn      = lbIsEngineOn;
                            lSoundEntity.mbIsHooting       = lbIsHooting;
                            lSoundEntity.mbIsCrashed       = lpVehicle->IsCrashing();
                            lSoundEntity.mbIsPhysical      = lbIsPhysical;
                            lSoundEntity.muAlarmType       = lu8AlarmType;

                            lpOutput->GetTrafficSoundOutputInterface()->AddTrafficEntity( lSoundEntity );
                        }
                    }

                    // ⚠️ OUTSIDE the IsAlive() arm, deliberately: the near-miss leg runs for
                    // every traffic id the query returned, alive or not, and re-reads the
                    // transform rather than reusing the one the alive arm loaded.
                    if ( lfPlayerSpeedMPH > KF_MIN_PLAYER_SPEED_FOR_NEAR_MISS )
                    {
                        const f32 lfDistance = rw::math::vpu::Magnitude(
                            GetVehicleTransform( luIndex ).Pos() - lPlayerPosition );

                        if ( lfDistance <= KF_MIN_PLAYER_DISTANCE_FOR_NEAR_MISS )
                        {
                            BrnTrafficIO::NearMissData lNearMiss;
                            lNearMiss.muCarId    = luIndex;
                            lNearMiss.mfDistance = lfDistance;

                            if ( !mNearMissTrafficCollection.IsFull() )
                            {
                                mNearMissTrafficCollection.Append( lNearMiss );
                            }
                        }
                    }
                }
                else if ( lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR
                          && lfPlayerSpeedMPH > KF_MIN_PLAYER_SPEED_FOR_NEAR_MISS )
                {
                    CGS_ASSERT_AT( !IsZeroPosition( lPlayerPosition ),
                                "!RwMathVPU::IsZero(lPlayerPosition)" , CGS_ARTIST_FILE, 14402);        // baked line 14402

                    const Vector3 lActiveRaceCarPosition =
                        lpInput->GetVehicleOutputInterface()->GetRaceCarState( luIndex )->mTransform.Pos();

                    CGS_ASSERT_AT( !IsZeroPosition( lActiveRaceCarPosition ),
                                "!RwMathVPU::IsZero(lActiveRaceCarPosition)" , CGS_ARTIST_FILE, 14405); // baked line 14405

                    // The player's own slot is not a near miss with itself.
                    if ( static_cast<u16>( lePlayerCar ) != static_cast<u16>( luIndex ) )
                    {
                        const f32 lfDistance = rw::math::vpu::Magnitude(
                            lPlayerPosition - lActiveRaceCarPosition );

                        if ( lfDistance <= KF_MIN_PLAYER_DISTANCE_AGAINST_OTHER_PLAYER_FOR_NEAR_MISS )
                        {
                            BrnTrafficIO::NearMissData lNearMiss;
                            lNearMiss.muCarId    = luIndex;
                            lNearMiss.mfDistance = lfDistance;

                            if ( !mNearMissRaceCarCollection.IsFull() )
                            {
                                mNearMissRaceCarCollection.Append( lNearMiss );
                            }
                        }
                    }
                }
            }
        }

        lpResultQueue->GetNextEvent( lpEvent, &lpEvent, &liEventSize );
    }
}

}

// ============================================================================
// FOLDED FROM BrnTrafficEntityModule_wG_NearMissOutput.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnTrafficEntityModule_wG_NearMissOutput.cpp
//
// TrafficEntityModule::GenerateNearMissOutput -- one of PreSceneUpdate's per-frame output
// producers. It copies the module's two near-miss collections wholesale into the
// traffic->race-car pre-scene interface, which is what carries them across the module
// boundary to the race-car module's post-scene drain.
//
// The collections are filled by ProcessNearbyTrafficSceneQueryResults (the post-physics drain
// of the player-centred sphere query). This publish is the only reader of them.
// ============================================================================

namespace BrnTraffic
{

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
            "lpNearMissTrafficCollection != NULL", KAC_ARTIST_ASSERT_HEADER, 291 /* ARTIST 0x82715CFC */);


        std::memcpy( lpInterface->GetNearMissTrafficCollection(),
                     lpNearMissTrafficCollection,
                     sizeof( TrafficInterface::NearMissTrafficCollection ) );
    }

    {
        TrafficInterface::NearMissRaceCarCollection* lpNearMissRaceCarCollection =
                &mNearMissRaceCarCollection;

        TrafficInterface* lpInterface = lpOutput->GetTrafficToRaceCarInterface_PreScene();

        CGS_ASSERT_AT( lpNearMissRaceCarCollection != 0,
            "lpNearMissRaceCarCollection != NULL", KAC_ARTIST_ASSERT_HEADER, 305 /* ARTIST 0x82715D40 */);


        std::memcpy( lpInterface->GetNearMissRaceCarCollection(),
                     lpNearMissRaceCarCollection,
                     sizeof( TrafficInterface::NearMissRaceCarCollection ) );
    }
}

}   // namespace BrnTraffic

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
            mShowtimePlayerGroundPos.mV.y -= lfGroundHeight;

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
        if (CgsNumeric::SolveQuadratic(VecFloat(-4.905f),
                                       VecFloat(lpPlayerRaceCarState->mLinearVelocity.GetY()),
                                       VecFloat(lfGroundHeight),
                                       lfT0, lfT1).GetBool())
        {
            // 0x8271F4CC `vminfp` ; 0x8271F4E0 `fcmpu f0, f31(0.0) ; bge` ; 0x8271F4E8 `vmaxfp`.
            lfTimeUntilLanding = VecFloat(__vminfp(lfT0.GetVector(), lfT1.GetVector())).GetFloat();
            if (lfTimeUntilLanding < 0.0f)
            {
                lfTimeUntilLanding = VecFloat(__vmaxfp(lfT0.GetVector(), lfT1.GetVector())).GetFloat();
            }

            // 0x8271F4F8 `fcmpu f30, f31 ; blt` -> 0x8271F584.
            if (lfTimeUntilLanding < 0.0f)
            {
                // 0x8271F584..0x8271F594: t = 0 and the landing point is where the car is. The
                // ring stays at its -1 seeds, so no traffic car can be a stompee this frame.
                lfTimeUntilLanding          = 0.0f;
                mShowtimePlayerLandingPos2D = lpPlayerRaceCarState->mTransform.Pos();
            }
            else
            {
                // 0x8271F500 `lvx128 v1, +0x330` ; `bl BrnMath::Magnitude2D` ; 0x8271F514 `fmuls f0, f1, f30`.
                const f32 lfDistanceTravelledXZ =
                    BrnMath::Magnitude2D(lpPlayerRaceCarState->mLinearVelocity) * lfTimeUntilLanding;

                // 0x8271F564 `vrlimi128 v0, v12(0), 4, 3` -- the velocity with its Y lane zeroed.
                Vector3 lLinearVelocityXZ = lpPlayerRaceCarState->mLinearVelocity;
                lLinearVelocityXZ.mV.y       = 0.0f;

                // 0x8271F570 `vmaddfp v0, v0, v13, v11` (D = A*C + B: vXZ * t + pos) ; 0x8271F57C
                // `stvx128 v0, +0x72490`.
                mShowtimePlayerLandingPos2D = lpPlayerRaceCarState->mTransform.Pos()
                                            + lLinearVelocityXZ * lfTimeUntilLanding;

                // 0x8271F54C `fsubs f12, f0, f13` ; 0x8271F574 `fsel f0, f12, f12, f31(0)` ;
                // 0x8271F578 `fmuls f28, f0, f0`. fsel is `f12 >= 0 ? f12 : 0`, so a NaN distance
                // gives 0 here; rw::math::fpu::Max ((a < b) ? b : a) would keep the NaN.
                const f32 lfMinDistRaw = lfDistanceTravelledXZ - KF_TRAFFIC_STOMP_DISTANCE;
                const f32 lfMinDist    = (lfMinDistRaw >= 0.0f) ? lfMinDistRaw : 0.0f;
                lfMinDistSq = lfMinDist * lfMinDist;
                // 0x8271F550 `fadds f0, f0, f13` ; 0x8271F56C `fmuls f26, f0, f0`.
                const f32 lfMaxDist = lfDistanceTravelledXZ + KF_TRAFFIC_STOMP_DISTANCE;
                lfMaxDistSq = lfMaxDist * lfMaxDist;
            }
        }

        // 0x8271F598 `lbzx +0x72874` ; `beq` -> 0x8271F608. The automatic DebugInterface (ctor
        // 0x821F1F20; its release is the `lbz var_14C ; ThreadSafeRelease` at 0x8271F5F4) and two
        // spheres on the player. The colours are the packed words the console passes in r5
        // (`lis r5, 0x4600 ; ori r5, r5, 0x6400 / 0x6464`); rw::RGBA::RGBA @0x821F05B0 packs
        // (a<<24)|(b<<16)|(g<<8)|r, so they are RGBA(0,100,0,70) and RGBA(100,100,0,70). The
        // tree's CgsDev::RGBA is that packed u32.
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
        const Vector3 lPlayerPosition = lpInput->GetActiveRaceCarOutputInterface()->GetPlayerPosition();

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
            u32 luShowtimeInfoIndex = 0;
            ShowtimeVehicleInfo* lpShowtimeInfo = GetFirstUnusedShowtimeVehicleInfo(luShowtimeInfoIndex);
            if (lpShowtimeInfo)
            {
                lpShowtimeInfo->Construct(luVehicle);
            }

            // 0x8271F6D4 `lvx128 v127, r24` (the transform's Pos row) ; 0x8271F6EC
            // `bl Vehicle::GetLinearVelocity` ; 0x8271F718 `vmaddfp128 v127, v13, v12, v127`
            // (vmx128.py: v127 = v13 * v12 + v127 -- velocity * t + position).
            const Vector3 lTrafficStompPos = maVehicleTransforms[luVehicle].Pos()
                                           + lpVehicle->GetLinearVelocity() * lfTimeUntilLanding;

            // 0x8271F710 `vsubfp128 v0, v13, v126` ; 0x8271F730 `vsubfp128 v13, v127, v126`.
            const Vector3 lPlayerToVehicle  = maVehicleTransforms[luVehicle].Pos() - lPlayerPosition;
            const Vector3 lPlayerToStompPos = lTrafficStompPos - lPlayerPosition;

            // XZ only, Z first (DWARF: operator*<Z,Z> then operator+= of operator*<X,X>):
            // 0x8271F72C / 0x8271F734 -> var_130 ; 0x8271F748 / 0x8271F754 -> var_140.
            f32 lfDistanceSq = lPlayerToVehicle.mV.z * lPlayerToVehicle.mV.z;
            lfDistanceSq    += lPlayerToVehicle.mV.x * lPlayerToVehicle.mV.x;
            f32 lfDistanceStompSq = lPlayerToStompPos.mV.z * lPlayerToStompPos.mV.z;
            lfDistanceStompSq    += lPlayerToStompPos.mV.x * lPlayerToStompPos.mV.x;

            // 0x8271F7FC..0x8271F834 -- FastBitArray IsBitSet on +0x28460.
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
                s32 liScore      = 0;
                s32 liMultiplier = 0;
                BrnTraffic::VehicleScoreCategory leCategory = BrnTraffic::E_VEHICLESCORE_CAR;
                const VehicleTypeData* lpVehicleType = &mpData->mpaVehicleTypes[lpVehicle->GetVehicleType()];
                const VehicleClass leClass = static_cast<VehicleClass>(lpVehicleType->muVehicleClass);
                const CgsID lTypeID = mpData->mpaVehicleAssets[lpVehicleType->muAssetId].GetVehicleId();
                BrnGameState::CrashModeScoring::GetVehicleScoreData(leClass, lTypeID,
                                                                    &liScore, &liMultiplier, &leCategory);
                Vector3 lVehiclePos = maVehicleTransforms[luVehicle].Pos();
                lVehiclePos.mV.y += KF_SCORE_HEIGHT_TWEAK_BY_VEHICLE_CLASS[leClass];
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
            if (mfCrashSliderCrashScoreFactor > 1.5f && !(lfDistanceSq > KF_SHOWTIME_CRASHMAGNET_DISTANCESQ))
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

}   // namespace BrnTraffic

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

}   // namespace BrnTraffic

// FOLDED FROM BrnTrafficEntityModule_KillDyingVehicleEntities.cpp
// ============================================================================
// BrnTrafficEntityModule_KillDyingVehicleEntities.cpp -- the REMOVE half of the traffic
// scene registration: KillDyingVehicleEntities @0x82741E40 and its only callee
// KillDyingVehicleEntity @0x8272EB40. DWARF home BrnTrafficEntityModule.cpp (:4410..:4546).
//
// WHY THIS TU EXISTS (user report 2026-08-24, "the traffic despawn, like it is anchored to
// the junkyard and doesn't follow the player"): offline param retirement is
//   KillParam -> param DYING + Vehicle::SetDead/SetOrphan (entity/collision/physics regs KEPT)
//   -> KillDyingVehicleEntities tears the registrations down       [was UNRECONSTRUCTED]
//   -> UpdateParams_UpdateDead sees (dying & !alive & !entity & !collidable)
//   -> ClearDying + PutParamInPurgatory -> 5 decision frames -> mFreeParams.
// Without the middle leg every driving car that registered a scene entity held onto its
// param id on death; mFreeParams fell monotonically (~1.4/s measured) and hit 0 a few
// minutes into a session, after which no traffic could generate anywhere for the rest of
// the run. The junkyard neighbourhood is filled at boot before the pool empties, so the
// user-visible symptom is "traffic exists only around the junkyard".
//
// Layout is host-native: every member is reached by name; console displacements in comments
// only attest which member a line resolves to (mVehicleSoaData arrays: mAliveVehicles
// +164560, mVehiclesWithEntities +164640, mCollidableVehicles +164720, mPhysicalVehicles
// +164800, mArticulatedVehicles +164880; maRecentlyRecoveredSlammedTraffic +0x580C0 ==
// maNewRemovedVehicles' +0x57F7C + 324, per the _wT3_02.cpp demotion-chain attestation;
// mTrailerPurgatoryList +256504; mbAllVehiclesDead +464908, beside mfBaseDensityScale
// +464912).
// ============================================================================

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

}

// FOLDED FROM BrnTrafficEntityModule_wBT_01.cpp
// BrnTrafficEntityModule_wBT_01.cpp -- TrafficEntityModule::DEBUGValidateSoaData, the debug
// consistency check between each param / vehicle record's own flags and the module's SoA bit sets.

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

namespace BrnTraffic
{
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
}

// FOLDED FROM BrnTrafficEntityModule_wS34_00.cpp
// BrnTrafficEntityModule_wS34_00.cpp -- TrafficEntityModule's release machine and teardown
// (the Release / Destruct half of the lifecycle in BrnTrafficEntityModule.cpp).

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

    #undef CGS_ARTIST_TRAFFIC_ENTITY_FILE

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
}

// FOLDED FROM BrnTrafficEntityModule_wW_01.cpp
// ============================================================================
// BrnTrafficEntityModule_wW_01.cpp -- the race start grid: keeping traffic off it.
//
//   TrafficEntityModule::KillTrafficOnStartGridWholeSale
//   TrafficEntityModule::CalcRaceCarOnStartGridFuzzyScores
//
// HandlePrepareForModeAction latches mbAtStartLineSoProtectRaceCarsFromTraffic from
// mbGameModeClearsTraffic and caches the event's grid in maEventGridStartPositions; the intro
// clears the flag again once the race cars are away. While it is set the traffic does two things:
//   * every decision frame, UpdateDecisionFrame sweeps every car out of a 200 m x 10 m cylinder
//     on the player (KillTrafficOnStartGridWholeSale), so nothing spawns into the grid;
//   * each param's fuzzy race-car inputs come from the nearest grid slot ahead of it instead of
//     the physical race cars (CalcRaceCarOnStartGridFuzzyScores), and the drive-around score is
//     zeroed (UpdateParams_PrecalcBehaviourParams), so traffic already on the road stops short
//     of the grid rather than swerving through it.
// ============================================================================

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

    if (!mbGameModeClearsTraffic)
    {
        return;
    }

    // Streamed on the console into the assert buffer; the condition is the participant count's
    // byte test.
    CGS_ASSERT_AT(muNumberOfParticipantsInCurrentEvent != 0,
               "There should have been at least one car starting this event!", KAC_ARTIST_ASSERT_SOURCE, 10855);

    const ParamTransform* const lpParamTransform = GetParamTransform(luParam);

    const Vector3 lZero(0.0f, 0.0f, 0.0f);

    f32     lfNearestDistance        = rw::math::fpu::MAX_FLOAT;
    Vector3 lNearestStartingPosition = lZero;

    const VecFloat lfConeCosAngle(0.984f);
    const VecFloat lfConeLength(100.0f);
    const VecFloat lfConeRecipY(1.0f);

    for (u8 luiIndex = 0; luiIndex < muNumberOfParticipantsInCurrentEvent; ++luiIndex)
    {
        CGS_ASSERT_AT(maEventGridStartPositions[luiIndex] != lZero,
                   "maEventGridStartPositions[luiIndex] != RwMath::GetVector3_Zero()", KAC_ARTIST_ASSERT_SOURCE, 10865);

        if (IsPointWithinSquishedCone(lpParamTransform->GetLerpedPos(),
                                      lpParamTransform->GetDirection(),
                                      lfConeCosAngle, lfConeLength, lfConeRecipY,
                                      maEventGridStartPositions[luiIndex]))
        {
            const f32 lfDistance =
                rw::math::vpu::Magnitude(maEventGridStartPositions[luiIndex] - lpParamTransform->GetLerpedPos());

            if (lfDistance < lfNearestDistance)
            {
                lfNearestDistance        = lfDistance;
                lNearestStartingPosition = maEventGridStartPositions[luiIndex];
            }
        }
    }

    if (lNearestStartingPosition != lZero)
    {
        const Vector3 lDiff = lNearestStartingPosition - lpParamTransform->GetLerpedPos();

        lfRCDistance = VecFloat(rw::math::vpu::Dot(lDiff, lpParamTransform->GetDirection()));
        lfRCHeight   = VecFloat(rw::math::vpu::Dot(lDiff, lpParamTransform->CalcUp()));
        lfRCLanePos  = VecFloat(0.0f);

        // The grid slot does not move, so the closing velocity is the param's own. The console
        // normalises lDiff with a refined reciprocal square root and no zero guard. A coincident
        // slot therefore retains the console's degenerate-input behavior.
        const Vector3 lParamLinearVel = lpParamTransform->GetDirection() * lpParamTransform->GetSpeed();
        const Vector3 lClosingVel     = lParamLinearVel;
        const Vector3 lRCDirection    = lDiff * (1.0f / std::sqrt(rw::math::vpu::Dot(lDiff, lDiff)));

        lfRCClosingSpeed   = VecFloat(rw::math::vpu::Dot(lRCDirection, lClosingVel));
        lfRCSpeedInOurLane = VecFloat(0.0f);
    }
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

} // namespace BrnTraffic

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNTRAFFICSTATICPARAM_H
#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H
#undef CGS_ARTIST_FILE_BRNTRAFFICSECTION_H
#undef CGS_ARTIST_FILE_BURNOUTCONSTANTS_H
#undef CGS_ARTIST_FILE_CGSENTITYID_H
#undef CGS_ARTIST_FILE_BRNTRAFFICVEHICLE_H
