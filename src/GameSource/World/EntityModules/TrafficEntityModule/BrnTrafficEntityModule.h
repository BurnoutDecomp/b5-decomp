#pragma once

// =============================================================================
// BrnTrafficEntityModule.h -- owning header for BrnTraffic::TrafficEntityModule and the
// small per-frame record types it keeps in fixed-capacity containers.
//
// Member order is the DecFIGS DWARF's (each member carries its `:NNN` source line),
// confirmed against the X360 asm at three anchors: :602-:613 land on ten consecutive
// offsets from +0x2F0; the eleven bools :716-:726 on +0x717DD..+0x717E7; and
// maVehicleTypeRuntime (:940) at +0x76380, where 96*128 ends exactly at :941/:943/:944.
//
// HOST-NATIVE LAYOUT: nothing strides or offsets by an X360 byte, every access is by member
// name, and the _AssertLayout pins cover relative order plus asm-attested array counts only.
// Ship pool sizes differ from the DWARF (KU_MAX_STATIC_TRAFFIC 199, KU_MAX_TOTAL_TRAFFIC
// 600); see BrnTrafficConstants.h. The four original traffic-job wrappers own
// their parameter snapshots and physical-request lists at the DWARF position.
// =============================================================================

// The order is ARTIST's: both traffic unities' start-up tables run these headers' constants in this sequence (0x82CD22B0..0x82CD2318).
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // its resource names stand ahead of the rwmath constants (0x820BA220, 0x820C0B70)
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST 0x82CD22D8
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // ARTIST 0x82CD231C
#include "types.hpp"
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"        // u8/u16/u32/s8/s32/u64/f32
#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT (UpdateVehicleStuckSideTime inline)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"  // the inline pool accessors' ARTIST lines
#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Max (UpdateVehicleStuckSideTime)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// The original header's __FILE__ as ARTIST bakes it into the inline accessors (0x820BB3A0).
#define BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModule.h"
#include "BrnCommonTypes.h" // EntityId, Vector2/3/4, Vector3Plus, VecFloat, Matrix44Affine
#include "SharedClasses/BrnSharedConstants.h"   // BrnUpdateSet
#include "GameSource/BurnoutConstants.h"        // EActiveRaceCarIndex

#include "GameShared/GameClasses/Graphics/CgsModel.h"                  // Model::State (VehicleRenderInfo::mLOD)
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"     // base class (DWARF :400)
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"   // EventReceiverQueue<4096,16>
#include "GameShared/GameClasses/Module/CgsEventQueue.h"               // EventQueue<T,N>
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"     // ResourcePtr<T>
#include "GameShared/GameClasses/Containers/CgsArray.h"                // ::Array<T,N>
#include "GameShared/GameClasses/Containers/CgsSet.h"                  // ::Set<T,N>
#include "GameShared/GameClasses/Containers/CgsStack.h"                // CgsContainers::Stack<T,N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"             // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"         // CgsContainers::FastBitArray<N>
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                  // CgsNumeric::Random
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // PerfMonCpuMonitorData

#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"           // KU_MAX_VEHICLE_TYPES, ...
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"             // LightTriggerId (mTrafficLightTriggerId)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
// ARTIST's constant runs give the order: the camera's slow-motion factors (0x820BA4A4, 0x820C0DD8), the tweak constants, then the
// ICE headers' constants and menu styles (0x820BA614..0x820BA70F, 0x820C0E44..0x820C0F3F; the same in every unit with this header).
#include "GameSource/Network/Parameters/BrnNetworkCarDeformAmount.h"   // 0x820BA2A4
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"   // 15.0f, 0x820BA2A8
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"   // 0x820BA2AC
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"          // 0x820BA2B0
#include "GameShared/GameClasses/Graphics/CgsCamera.h"               // 0x820BA3D0
#include "rw/audio/core/plugins/LowPassFir64.h"                      // 0x820BA3D4
#include "rw/audio/core/util.h"                                      // 0x820BA3DC
#include "GameSource/Replays/Stream/BrnReplayStreamHeader.h"         // 0x820BA3E8
#include "GameSource/Network/Parameters/BrnNetworkPlayerParams.h"    // reads 0x820BA2A4
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"        // the vehicle physics constants, 0x820BA3F0
#include "GameSource/PhysicsConstants.h"             // KF_GRAVITY, 0x820BA4A0
#include "GameSource/Director/Camera/Camera.h"      // BrnDirector::Camera::Camera (mCameraLastFrame, DWARF :881)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"   // 0x820BA4AC, then the joint stress limits, then the tweak constants
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"          // Vehicle, VehicleAxles, VehicleSoaData
#include "SDKs/Packages/ICE/ICEMath.hpp"                             // 0x820BA624
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo.h"   // KF_VEHICLE_IS_STUCK_TIME, 0x820BA62C, ahead of the ICE menus
#include "SDKs/Packages/ICE/ICEController.hpp"
#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"            // Param, ParamSoaData, ParamTransform, ParamListNode, ParamNeedToSlowData
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"     // RaceCarStateData
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicalVehicleInfo.h" // PhysicalVehicleInfo
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"      // StaticTrafficParam
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h" // BrnTraffic::PhysicalReason
#include "GameSource/Jobs/Traffic/BrnTrafficJob.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"   // ETrafficType, eCrashTrafficType (promotion)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficHullRuntime.h"      // HullRuntime
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficLightManager.h"     // TrafficLightManager
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficCarStreamer.h"      // TrafficCarStreamer
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // TweakValues
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.h" // FuzzyBehaviourLogic
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // fpu::Vector2Template (SetGlassFractureConstants)
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"          // BrnTraffic::TrafficData (GetVehicleTypeRuntime's bound)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h" // NearMiss collections
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficAIInterfaces.h"       // BrnTrafficIO::KI_MAX_TRAFFIC_NEAR_A_RACECAR

// BrnBlobbyShadowManager::BrnBlobbyShadowBuffer is a nested class, so the render trio below
// cannot forward-declare it. Cheap include, and it reaches back to nothing here.
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"  // BrnBlobbyShadowManager::BrnBlobbyShadowBuffer

namespace CgsModule { struct IOBufferStack; }
namespace BrnPhysics { namespace Deformation { class StreamedDeformationSpec;
                                               struct DeformationOutputInterfaceForEntityModules; } }
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h" // KU_MAX_DETACHED_PARTS_PER_VEHICLE
// Wave-T3 promotion collaborators, pointer-only. Class keys match their single homes:
// BrnVehicleDriverControls.h:289 spells BrnTrafficDriverControls struct, and
// BrnVehicleInputInterface.h:29 spells VehicleInputInterface struct (the alignas belongs to
// the definition). MSVC mangles struct vs class, so these keys are load-bearing.
namespace BrnPhysics { namespace Vehicle { struct BrnTrafficDriverControls;
                                           struct VehicleInputInterface; } }
// HandleRecycledTraffic's parameter, by pointer only (forward-declaration exception (b)).
// The DWARF spells it VehicleManagerOutputInterface::RemovedTrafficEventQueue, which is that
// interface's own typedef for CgsModule::EventQueue<TrafficRemovedEvent, 25>
// (BrnVehicleOutputInterface.h:285). Naming it through the typedef would drag the whole
// physics vehicle-IO graph into this header, and BrnWorldModule.h includes this one; a
// pointer to the un-instantiated template is enough for the declaration, and the .cpp that
// defines the body includes BrnVehicleOutputInterface.h for the real thing.
namespace CgsModule { template <typename T, s32 N> class EventQueue; }
namespace BrnPhysics { namespace Vehicle { class TrafficRemovedEvent; } }
// HandleContactPoints / ProcessContactPoint / DEBUG_RenderContactPoint take the contact spy's
// traffic record by pointer only (forward-declaration exception (b)); its home is
// GameSource/Physics/ContactSpies/BrnContactSpyEvents.h (`struct TrafficContact : BaseContact`),
// which the defining .cpp includes.
namespace BrnPhysics { namespace ContactSpy { class TrafficContact; } }
// Pointer-only uses in the render declarations (forward-declaration exception (b)):
// including CgsDispatcher.h / BrnShadowMap.h here would pull the renderer and the
// shadow-cascade tail into every includer, and BrnWorldModule.h includes this header.
namespace CgsGraphics { class DispatchFrame; }
namespace BrnWorld { struct ShadowMap; }
namespace BrnResource { struct VehicleList; }   // mpVehicleList (:943) -- by pointer only
// CacheRaceCarState's parameter, by pointer only. Real home
// GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h;
// including it here would pull the race-car IO graph into BrnWorldModule.h.
namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }
// HandlePrepareForModeAction's action record, by pointer only (forward-declaration exception
// (b)). Real home GameSource/GameState/BrnGameActions.h; including it here would pull the whole
// game-action graph -- GameModeParams, the drive-thru manager, the progression trophy data --
// into BrnWorldModule.h through this header. Class key `struct` matches that home, and MSVC
// mangles struct vs class, so it is load-bearing.
namespace BrnGameState { namespace GameStateModuleIO { struct PrepareForModeAction; struct StopModeAction; } }
// The crash module's traffic-input interface, by pointer only (GenerateRemovedVehicleEvents /
// GenerateSlamRecoveryEvents publish into it). Real home GameSource/World/CrashModule/SharedIO/
// BrnCrashModuleTrafficIOInterfaces.h; BrnTrafficEntityModuleIO.h already includes it for the
// buffers, so every .cpp that calls the two sees the complete type.
namespace BrnWorld { namespace CrashIO { struct TrafficInputInterface; } }

namespace BrnTraffic
{
    // Pointer-only in the driving-traffic declarations below; real home
    // SharedClasses/Traffic/BrnTrafficSection.h.
    struct Section;

    struct TrafficData;
    // The DWARF spells mpVehicleList's type unqualified (:943), but it is
    // BrnResource::VehicleList (home SharedClasses/DataLists/VehicleList.h), not a
    // BrnTraffic type: FindVehicleTypeAttribKey_EXPENSIVE @0x8273F0B8 calls
    // BrnResource::VehicleList::GetVehicleIndex / ::GetVehicleData on it, and no
    // BrnTraffic::VehicleList exists in the image.
    class DebugComponent;
    // `struct`, the class-key of its real home BrnTrafficLogger.h.
    struct Logger;

namespace BrnTrafficIO { class InputBuffer_PrePhysics; class OutputBuffer_PrePhysics; class InputBuffer_PostScene; class OutputBuffer_PostScene; class InputBuffer_Dispatch; class InputBuffer_PreDispatch; class OutputBuffer_PreDispatch; }

namespace BrnTrafficIO { class OutputBuffer_Prepare; }

    // @0x82714848 (BrnTraffic::SetGlassFractureConstants) -- the traffic module's own copy of
    // BrnWorld::SetGlassFractureConstants @0x822BD280 (same body, not ICF-folded: the linker
    // kept both). Publishes the three glass-fracture shader constants 30/31/32. Sole caller:
    // TrafficEntityModule::RenderTrafficCar @0x82728B08. Body in
    // BrnTrafficEntityModule_ProcessDeformationData.cpp. Signature is the DWARF's for the
    // BrnWorld twin (BrnRaceCarEntityModule.cpp:4): two f32s in f1/f2, the Vector2 by const
    // reference in r3, the Vector4 by value in v1.
    void SetGlassFractureConstants(f32 lfFractureStrength,
                                   f32 lfEqualisationFactor,
                                   const rw::math::fpu::Vector2Template<f32>& lvUVScale,
                                   Vector4 lvUVOffsets);
// ADDITIVE (world-drive wave: WorldModule::EntityModulePreSceneUpdate @0x827BD1F0
// and EntityModulePostPhysicsUpdate @0x827D3F10 name these IO buffers).
namespace BrnTrafficIO { class InputBuffer_PreScene; class OutputBuffer_PreScene;
                         class InputBuffer_PostPhysics; class OutputBuffer_PostPhysics; }
// ProcessTrafficTypeRequests' response element, by pointer only (forward-declaration
// exception (b)): the real definition is SharedIO/BrnTrafficTypeInterface.h, which
// BrnTrafficEntityModuleIO.h already includes, and BrnWorldModule.h includes THIS header.
namespace BrnTrafficIO { class TrafficTypeResponse; }

    // The module's small record types. The DWARF homes every one of them in this header;
    // the `:NNN` on each is its source line there.

    // :105 -- where a traffic generator lives (a hull + a section on that hull).
    struct GeneratorAddress
    {
        u16 muHull;    // :107
        u8  muSection; // :108
    };

    // :121 -- one pending traffic-crash record. sizeof == 16 (X360: Array<TrafficCrashInfo,160>
    // count word at +0xA00 == 160*16, 16-byte per-element stride); pointer-free, so 16 here too.
    // muCrashTrafficType is BrnPhysics::Vehicle::eCrashTrafficType
    // (BrnTrafficPhysicsConstants.h:32), stored as its underlying 32-bit value because that
    // enum's home is not reconstructed. Enumerators: Standard=0, Checked=1, Spontaneous=2,
    // Slammed=3, Invalid=255.
    struct TrafficCrashInfo
    {
        CgsSceneManager::EntityId mVictimId;                   // :123
        CgsSceneManager::EntityId mCauserId;                   // :124
        u32      muCrashTrafficType;          // :125  (eCrashTrafficType, 4-byte)
        bool     mbNeedsToBeSentToCrashModule;// :126
    };

    // :138 -- one detached body part the physics side wants drawn this frame.
    struct DetachedPartRenderEvent
    {
        s32            miPartIndex; // :140
        Matrix44Affine mTransform;  // :141
    };

    // :239 -- a kill-zone the module fired and must remember for a few frames. sizeof == 16
    // (X360: Array<FiredKillZoneInfo,8> count word at +0x80 == 8*16, 16-byte stride).
    // mKillZoneId is TrafficData::KillZoneId == uint64_t (BrnTrafficData.h:40).
    struct FiredKillZoneInfo
    {
        u64 mKillZoneId;            // :241
        s32 miFramesLeftToRemember; // :242
    };

    // :255 -- the per-race-car snapshot of "which traffic entities are near this car" that
    // the AI module reads. X360-attested: Prepare @0x8274A578 stage 4 walks eight of these
    // with a 136-byte stride from `this + 0x79388`, writing meRaceCarIndex at +0 and
    // miNumTrafficIDs at +4; 4 + 4 + 32*4 == 136 attests both
    // BrnTrafficIO::KI_MAX_TRAFFIC_NEAR_A_RACECAR == 32 and a pointer-free record.
    // The extent constant's home is SharedIO/BrnTrafficAIInterfaces.h; do not copy it here.
    struct StoredAITrafficData
    {
        EActiveRaceCarIndex meRaceCarIndex;                                 // :257
        s32                 miNumTrafficIDs;                                // :258
        CgsSceneManager::EntityId            maTrafficEntityIDs[BrnTrafficIO::KI_MAX_TRAFFIC_NEAR_A_RACECAR]; // :259
    };

    // DWARF home BrnTrafficMiscRuntimeClasses.h:94 -- one purgatory-list record: a vehicle
    // index plus a countdown of decision frames left. sizeof == 4 (X360:
    // Array<PurgatoryInfo,1>::Append @0x8270AAC0 stores muIndex then muDecisionFramesLeft as
    // halfwords, count word @+0x4 == 1*4; Array<PurgatoryInfo,400> count word @+0x640 == 400*4).
    // Homed here with the module's other small records; move it, never redefine it, when the
    // BrnTrafficMiscRuntimeClasses slice lands.
    struct PurgatoryInfo
    {
        u16 muIndex;              // :96
        u16 muDecisionFramesLeft; // :97
    };

    // DWARF home BrnTrafficVehicle.h:159 -- one per-frame vehicle-render record (the dispatch
    // list the module hands the renderer). sizeof == 12 (X360:
    // Array<VehicleRenderInfo,64>::Append @0x8270A148 copies three dwords at a 12-byte stride,
    // count word @+0x300 == 64*12). mLOD is CgsGraphics::Model::State, a 4-byte enum.
    //
    // DO NOT REORDER: pinned by static_asserts in BrnWorldModule.cpp (mfDistanceSq @4,
    // mLOD @8) and in BrnActiveRaceCarRenderParams.cpp.
    struct VehicleRenderInfo
    {
        u32                      muEntityIndex; // :161
        f32                      mfDistanceSq;  // :162
        CgsGraphics::Model::State mLOD;         // :163
    };

    // :164 -- one predicted race-car-hull change: a pending collision-shape swap to apply to a
    // nearby race car (producers AddPredictedHullChange / UpdateRaceCarHulls, dumped by
    // DEBUGDumpHullPredictions). sizeof == 8 (X360: Array<HullChangeInfo,400>::Append
    // @0x8270ACA8 stores two dwords, count word @+0xC80 == 400*8), which is exactly the
    // 4+2+2 the three fields below occupy.
    struct HullChangeInfo
    {
        EActiveRaceCarIndex meActiveRaceCarIndex;
        u16                 muNewActiveHull;
        u16                 muUpdateFrame;
    };

    // :272 -- one "crashing thing" nearby traffic should react to this frame (producers and
    // consumers: UpdateParams_BuildListOfCrashingThings / _TryStartSympatheticCrashing /
    // _TryAvoidCrashing, all on Array<CrashingThingData,168>). sizeof == 32 (X360:
    // Array<CrashingThingData,168>::operator[] @0x8270BE68 returns 32*index + base, count word
    // @+0x1500 == 168*32) -- the 16-aligned Vector3, the EntityId and the bool, rounded up.
    struct CrashingThingData
    {
        Vector3  mPosition;            // :275
        CgsSceneManager::EntityId mEntityId;            // :276
        bool     mbShowtimeCrashMagnet;// :278
    };

    // NB: BrnTraffic::PhysicalVehicleInfo (the Array<PhysicalVehicleInfo,33> element) is NOT
    // homed here -- it has its own committed home BrnTrafficPhysicalVehicleInfo.h; do not
    // redefine it (ODR).

    // :293 -- a structure-of-arrays packet holding four collidable vehicles at once (the "4" in
    // the name), cached in mCachedCollidableList (Array<CollidableVehicleInfo4,16>, so up to 64
    // vehicles == KU_MAX_COLLIDABLE_CACHED_TRAFFIC). Each Vector4 lane holds one field for all
    // four vehicles. sizeof == 128 (X360: Array<CollidableVehicleInfo4,16>::operator[]
    // @0x8270D260 returns (index<<7) + base, count word @+0x800 == 16*128) == eight Vector4s.
    struct CollidableVehicleInfo4
    {
        Vector4 mPosition_X;       // :295
        Vector4 mPosition_Y;       // :296
        Vector4 mPosition_Z;       // :297
        Vector4 mLinearVelocity_X; // :298
        Vector4 mLinearVelocity_Y; // :299
        Vector4 mLinearVelocity_Z; // :300
        Vector4 mHalfLengths;      // :302
        Vector4 mHalfWidths;       // :303
    };

    // DecFIGS :311 -- per-vehicle avoidance debug snapshot.
    struct DEBUG_VehicleAvoidance
    {
        Vector3 mPosition;         // :313
        Vector3 mCurrentDirection; // :314
        Vector3 mAvoidDirection;   // :315
        Vector3 mTarget;           // :316
        Vector3 maFeelers[KI_TRAFFIC_AVOIDANCE_FEELERS];    // :318
        f32     maFeelerScore[KI_TRAFFIC_AVOIDANCE_FEELERS];// :319
        s32     miBestFeeler;      // :320
        f32     mfOverallRisk;     // :321
        f32     maPassScore[KI_TRAFFIC_AVOIDANCE_FEELERS];  // :323
    };

    // :350 -- the per-vehicle fuzzy-logic debug snapshot. sizeof == 64 (X360: Prepare
    // @0x8274A578 stage 4 allocates 2560 bytes for KU_DEBUG_MAX_FUZZY_LOGIC == 40 of them),
    // which is what u32 + 16-aligned Vector3 + f32[6] comes to.
    struct DEBUG_VehicleFuzzyLogic
    {
        u32     muVehicle;              // :352
        Vector3 mRenderPosition;        // :353
        f32     mafParamOutputScores[6];// :354
    };

    // :367 -- one showtime-eligible traffic vehicle (the showtime "crash magnet" list).
    struct ShowtimeVehicleInfo
    {
        // DWARF :385. No out-of-line body in either build; GeneratePotentialLeapedAndStomped-
        // CarsOutput @0x8271F298 inlines it on the slot GetFirstUnusedShowtimeVehicleInfo hands
        // back: `stb r31(0), 4(r21)` then `stw r28(luVehicle), 0(r21)` at 0x8271F6C0/0x8271F6C4.
        void Construct(u32 luVehicleIndex)
        {
            muFlags        = 0;
            muVehicleIndex = luVehicleIndex;
        }

        u32 muVehicleIndex; // :378
        u8  muFlags;        // :379
    };

    // BrnTraffic::TrafficEntityModule (DWARF :400). The base class is DWARF-attested and
    // asm-attested: Prepare @0x8274A578 stage 1 calls
    // CgsModule::ModuleSingleBuffered::Prepare(a1) with `this` unadjusted, so the base
    // sub-object sits at offset 0.
    class TrafficEntityModule : public CgsModule::ModuleSingleBuffered
    {
    public:
        // --- DWARF-attested nested enums (:486-:559) ------------------------------------

        // :486
        enum EPrepareStage
        {
            E_PREPARESTAGE_START       = 0,
            E_PREPARESTAGE_MANAGER     = 1,
            E_PREPARESTAGE_LOADINGWORLD= 2,
            E_PREPARESTAGE_VOLUMES     = 3,
            E_PREPARESTAGE_DEBUG       = 4,
            E_PREPARESTAGE_DONE        = 5,
        };

        // :496
        enum EReleaseStage
        {
            E_RELEASESTAGE_START   = 0,
            E_RELEASESTAGE_MANAGER = 1,
            E_RELEASESTAGE_DONE    = 2,
        };

        // :503
        enum EResourceAcquireStage
        {
            E_RESOURCE_LOAD_BASEDATA_NOT_STARTED = 0,
            E_RESOURCE_LOAD_BASEDATA_REQUESTED   = 1,
            E_RESOURCE_LOAD_VEHICLELISTAQUIRE    = 2,
            E_RESOURCE_LOAD_WFVEHICLELISTAQUIRE  = 3,
            E_RESOURCE_LOAD_VEHICLES             = 4,
            E_RESOURCE_WFLOAD_VEHICLES           = 5,
            E_RESOURCE_LOAD_PHYSICS              = 6,
            E_RESOURCE_WFLOAD_PHYSICS            = 7,
            E_RESOURCE_LOAD_ATTRIBS              = 8,
            E_RESOURCE_WFLOAD_ATTRIBS            = 9,
            E_RESOURCE_LOAD_WHEELS               = 10,
            E_RESOURCE_WFLOAD_WHEELS             = 11,
            E_RESOURCE_ACQUIRE_COUNT             = 12,
        };

        // :521
        enum EState
        {
            E_STATE_INVALID      = -1,
            E_STATE_STARTING_UP  = 0,
            E_STATE_RUNNING      = 1,
            E_STATE_TEARING_DOWN = 2,
        };

        // :530
        enum EStartingUpState
        {
            E_STARTINGUPSTATE_INVALID              = -1,
            E_STARTINGUPSTATE_WAITING_FOR_PLAYER   = 0,
            E_STARTINGUPSTATE_POPULATING           = 1,
            E_STARTINGUPSTATE_WAITING_FOR_STREAMING= 2,
            E_STARTINGUPSTATE_FIRST                = 0,
            E_STARTINGUPSTATE_LAST                 = 2,
        };

        // :542
        enum ERunningState
        {
            E_RUNNINGSTATE_INVALID = -1,
            E_RUNNINGSTATE_NORMAL  = 0,
            E_RUNNINGSTATE_PAUSED  = 1,
        };

        // :550
        enum ETearingDownState
        {
            E_TEARINGDOWNSTATE_INVALID         = -1,
            E_TEARINGDOWNSTATE_WIPING          = 0,
            E_TEARINGDOWNSTATE_FLUSHING        = 1,
            E_TEARINGDOWNSTATE_WAITING_TO_RESET= 2,
        };

        // :559
        enum EEmptyTrafficPoolState
        {
            E_EMPTYTRAFFICPOOLSTATE_IDLE     = 0,
            E_EMPTYTRAFFICPOOLSTATE_EMPTYING = 1,
            E_EMPTYTRAFFICPOOLSTATE_EMPTY    = 2,
            E_EMPTYTRAFFICPOOLSTATE_FILLING  = 3,
        };

        // :596 -- the Array<PhysicalVehicleInfo,33> capacity (that Array instantiation TU is
        // already committed next to this header).
        static const u32 KU_MAX_PHYSICAL_VEHICLES_TO_CACHE = 33;

        // The event-receiver queue instantiation the DWARF names at :613.
        typedef CgsModule::EventReceiverQueue<4096, 16> TrafficReceiverQueue;

        // ---- lifecycle (attested by WorldModule::Construct @0x827CF540 /
        //      ::DestructWorld @0x827BD0F0 / ::ReleaseWorld @0x827BCE58) ----
        void Construct();
        void Destruct();
        bool Release();

        // ---- (WorldModule::EntityModulePrePhysicsUpdate @0x827BD5B8) ----
        void PrePhysicsUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                               CgsModule::IOBufferStack* lpOutputBufferStack,
                               BrnTrafficIO::InputBuffer_PrePhysics* lpInput,
                               BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                               BrnUpdateSet lUpdateSet );

        // ---- (WorldModule::EntityModulePostSceneUpdate @0x827C3C58) ----
        void PostSceneUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                              CgsModule::IOBufferStack* lpOutputBufferStack,
                              BrnTrafficIO::InputBuffer_PostScene* lpInput,
                              BrnTrafficIO::OutputBuffer_PostScene* lpOutput,
                              BrnUpdateSet lUpdateSet );

        // ---- the five post-scene stage helpers PostSceneUpdate calls, plus the AI-entity
        //      builder one of them uses. Bodies in BrnTrafficEntityModule_wG_PostScene.cpp. ----

        // The player-centred coarse sphere query; results come back through
        // ProcessNearbyTrafficSceneQueryResults.
        void PostNearbyTrafficSceneQueryRequest( const BrnTrafficIO::InputBuffer_PostScene* lpInput,
                                                 BrnTrafficIO::OutputBuffer_PostScene* lpOutput );

        // Drain the crash module's cleanup queue. DISTINCT from CleanUpCrashedVehiclePhysics,
        // which takes the pre-physics OUTPUT buffer.
        void CleanUpCrashedVehicles( const BrnTrafficIO::InputBuffer_PostScene* lpInput );

        // Online only: queue the network-replicated traffic the crash module says must crash.
        void HandleCrashingNetworkTraffic( const BrnTrafficIO::InputBuffer_PostScene* lpInput );

        // Pre-physics: the per-race-car AI frustum-query answers (AIPostSceneQueryRequests' queries,
        // answered by the scene pass) -> maStoredAITrafficData, the lists the NEXT post-scene publishes.
        // X360 @0x82728400; DWARF BrnTrafficEntityModule.h:1759 (BrnTrafficEntityModule.cpp:14621).
        void StoreAISceneResultsForNextFrame( const BrnTrafficIO::InputBuffer_PrePhysics* lpInput );

        // Last frame's per-race-car nearby-traffic lists -> this frame's AI interface.
        void ConvertSceneResultsToTrafficDataForAI( BrnTrafficIO::OutputBuffer_PostScene* lpOutput );

        // One coarse frustum query per active race car, feeding maStoredAITrafficData.
        void AIPostSceneQueryRequests( const BrnTrafficIO::InputBuffer_PostScene* lpInput,
                                       BrnTrafficIO::OutputBuffer_PostScene* lpOutput );

        // Build one AI-visible traffic record (planar centre/velocity + eight world-space
        // bounding-box corners) for traffic vehicle luIndex.
        void CreateTrafficAIEntity( u32 luVehicle,
                                    const VehicleTypeRuntime* lpRuntime,
                                    EActiveRaceCarIndex leAICarIndex,
                                    BrnTrafficIO::TrafficAIEntity* lpResultTrafficEntity );   // DWARF :1767

        // ---- (WorldModule::EntityModulePreSceneUpdate @0x827BD1F0) ----
        void PreSceneUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                             CgsModule::IOBufferStack* lpOutputBufferStack,
                             BrnTrafficIO::InputBuffer_PreScene* lpInput,
                             BrnTrafficIO::OutputBuffer_PreScene* lpOutput,
                             BrnUpdateSet lUpdateSet );

        // ---- (WorldModule::EntityModulePostPhysicsUpdate @0x827D3F10 +
        //      WorldModule::UpdateForBootUpVideo @0x827CFDE0) ----
        void PostPhysicsUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput,
                                BrnUpdateSet lUpdateSet );

        // DWARF h:1263: the point the behaviour simulation is centred on, the last camera position (+0x728C0).
        Vector3 GetBehaviourCentre() const { return mCameraLastFrame.GetTransform().Pos(); }

        // ---- the render trio (WorldModule::GenerateDispatchLists @0x827D1CE8) ----
        // Bodies in BrnTrafficEntityModule_Render.cpp. Each signature is the DecFIGS DWARF's
        // parameter list (:19315 / :23926 / :23103), cross-checked against the X360 call site
        // and callee prologue.

        // @0x8274D900 (export hole -- no .ida-exports/.../0x8274D900.json). DWARF :19315.
        // Visible-id walk -> IsAlive skip -> distance cull at mfRenderCullDistanceSq ->
        // near-far sort -> cap at muMaxVehiclesToRender. Takes the BUFFER (X360
        // @0x827D249C `mr r5, r19`), unlike GenerateDispatchLists below.
        void PreDispatchUpdate( const BrnTrafficIO::InputBuffer_PreDispatch* lpInput,
                                BrnTrafficIO::OutputBuffer_PreDispatch* lpOutput );

        // @0x8273B280, DWARF :23926.
        // Arg 2 is the ARRAY, not the buffer: X360 `addi r22, r19, 4` @0x827D24B0 (r19 == the
        // OutputBuffer_PreDispatch) feeds the call @0x827D2824, and the callee's first use is
        // `bl Array<VehicleRenderInfo,64>::GetLength` @0x8273B328. On the host the two
        // addresses genuinely differ (IOBuffer leads with a 1-byte FlagSet8), so a body written
        // against the buffer would read miCount out of the status byte.
        // The four vector arguments come from v1..v4 at the console call site (@0x827D27F8..
        // @0x827D2810); the callee forwards (position, direction) to both corona producers and
        // (position, scattering, colour) to RenderTrafficCar. Camera is a reference, per DWARF.
        void GenerateDispatchLists( const BrnTrafficIO::InputBuffer_Dispatch* lpInput,
                                    const CgsContainers::Array<VehicleRenderInfo, 64u>& laTrafficRenderInfos,
                                    Vector4 lFogScattering,
                                    Vector4 lFogColourPlusWhiteLevel,
                                    Vector3 lCameraPosition,
                                    Vector3 lCameraDirection,
                                    s32 liModelOnlyDisplayList,
                                    s32 liOpaqueList,
                                    s32 liTransparentList,
                                    const BrnDirector::Camera::Camera& lBrnCamera );

        // @0x82728B08, DWARF :23103 (parameter names and order verbatim). lFrontLights /
        // lRearLights are the out-pair SubmitCoronasForVehicle (DWARF :22445) writes and this
        // function consumes, not a corona-only side channel.
        // lpiUpdatedNumDamagedVehiclesRendered is the shared per-frame budget
        // GenerateDispatchLists seeds to 0 once for the whole loop (`*a52 < 5`, pseudocode :1254).
        void RenderTrafficCar( CgsGraphics::DispatchFrame* lpDispatchFrame,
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
                               s32* lpiUpdatedNumDamagedVehiclesRendered );

        // ARTIST 0x82727BB0; light vectors are output references in r6/r7.
        void SubmitCoronasForVehicle(BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                     u32 luVehicle, Vector3 lCameraPosition, Vector3 lCameraDirection,
                                     Vector4& lFrontLights, Vector4& lRearLights);

        // @0x8271EC80, DWARF :1845 (L3 RACEINTRO 2026-09-27). The traffic lights' coronas: the active hulls' lights
        // in their own (or the countdown's) state, every other hull in the camera frustum GREEN. Called by
        // GenerateDispatchLists off the shadow pass. Body in BrnTrafficEntityModule_Render.cpp.
        void RenderTrafficLightCoronas( BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                        Vector3 lCameraPosition,
                                        Vector3 lCameraDirection );

        // No member sits at X360 +0x71870: GenerateDispatchLists' `stvx128 v127, r29, r11`
        // @0x8273B2DC is the inlined `mFuzzyBehaviours.DEBUGSetLastCameraPos(lCameraPosition)`.
        // mpData is at +0x71840 and a console ResourcePtr is 32 bytes, so mFuzzyBehaviours
        // (:753) starts at 0x71860 and its mDEBUGLastCameraPos is at +0x10 == 0x71870.
        // PARKED: the sibling unnamed word at +0x72A38 is a ship-only PerfMonCpu id, past the
        // DWARF's perfmon block. Leave it unnamed until something attests it.

        // @0x8274A578. PARTIAL body in BrnTrafficEntityModule_wQ7_02.cpp: the six-stage ladder
        // is real, stages 1/3/4 are named one-shot gates.
        // DWARF :1079 declares it `virtual`. The base's `virtual bool Prepare()` takes no
        // argument, so this overload hides rather than overrides it and adds the module's first
        // own slot, 16 (+0x40): WorldModule::Prepare dispatches it through the member's vtable
        // (ARTIST 0x827D5954: lwz vptr / lwz 0x40 / mtctr / bctrl on WorldModule+0x18A80).
        virtual bool Prepare( BrnTrafficIO::OutputBuffer_Prepare* lpOutputBuffer );

        // @0x82746A88 (465 insns), DWARF :1266 `bool LoadData(OutputBuffer_Prepare*)`.
        // The module's resource-acquire ladder, driven by Prepare stage 2. PARTIAL body in
        // BrnTrafficEntityModule_wQ7_02.cpp.
        bool LoadData( BrnTrafficIO::OutputBuffer_Prepare* lpOutputBuffer );

        // @0x82720A90, DWARF :1443. Drains the two prop->traffic rings (traffic-light
        // knock-downs and restores) that
        // WorldModule::BridgePropModuleToTrafficModule_PrePhysics @0x827AEA70 copied into the
        // pre-physics input buffer, applying each to mTrafficLightManager.
        // Body in BrnTrafficEntityModule_wQ7_01.cpp.
        void HandlePropModuleRequests( const BrnTrafficIO::InputBuffer_PrePhysics* lpInput,
                                       BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput );

        // ---- pool accessors. Each indexes a named pool; the address on each line is the
        //      console accessor whose element-index arithmetic attests the pool bounds. ----
        Vehicle* GetVehicle(u32 luIndex);
        // DWARF :1230 -- the const twin the console ICF-folds onto :1227. Body in
        // _wT3_00.cpp; added so the const accessors reach the vehicle pool.
        const Vehicle* GetVehicle(u32 luIndex) const;                // DWARF :1230
        Vehicle* GetStandardVehicle(u32 luIndex);                    // @ 0x82707A38
        Vehicle* GetStaticVehicle(u32 luIndex);                      // @ 0x827079D0
        Vehicle* GetTrailerVehicle(s32 liIndex);                     // @ 0x82707AA0
        VehicleAxles* GetVehicleAxles(u32 luIndex);                  // @ 0x82707C28
        StaticTrafficParam* GetStaticTrafficParam(u32 luIndex);      // @ 0x82707858
        const StaticTrafficParam* GetStaticTrafficParamFro(u32 luIndex) const; // @0x82707950, DecFIGS h:1212
        StaticTrafficParam* GetStaticTrafficParamFromFullV(u32 luIndex); // @ 0x827078D0
        u32   GetVehicleIndexFromStaticIndex(u32 luStaticVehicle);   // @ 0x82707D18
        u32   GetVehicleIndexFromTrailerIndex(u32 luTrailer) const;   // DWARF :1251, inlined at 0x827267C0
        Param* GetParam(u32 luParam);
        const Param* GetParam(u32 luParam) const;                   // DWARF :2440
        ParamPlan* GetParamPlan(u32 luParam, u32 luPlan);            // @ 0x82707D70
        // const overload -- DoesParamNeedToStopForStopline @0x827249F8 is a const method and
        // calls it (sub_82707E38 in its listing).
        const ParamPlan* GetParamPlan(u32 luParam, u32 luPlan) const;
        const VehicleTypeRuntime* GetVehicleTypeRuntime(u32 luVehicleType) const;

        // @ 0x827077D0. Bounds-asserts luParam < KU_MAX_PARAMS AND
        // muLastParamCalculated >= KU_MAX_PARAMS, then returns &maParamNeedToSlowData[luParam].
        // FLAG: DWARF :2469 spells only the const overload; the ship needs the mutable one
        // (UpdateParams_PrecalcBehaviourParams @0x82717C48 writes through it).
        ParamNeedToSlowData* GetParamNeedToSlowData(u32 luParam);

        // @ 0x82707700 (EXPORT HOLE -- no per-function JSON; DEBUG_AddFuzzyLogicData
        // @0x82716040 calls it by name). DWARF :2455. Shape is GetParam's: bounds assert then
        // &maParamTransforms[luParam].
        ParamTransform* GetParamTransform(u32 luParam);
        // ARTIST 0x82707768; DWARF :2462, same bounds and pool as the mutable accessor.
        const ParamTransform* GetParamTransform(u32 luParam) const;

        // @ 0x82707C90 (EXPORT HOLE -- GetSympCrashingTargetPos @0x82708C10 calls it by name).
        // DWARF :2558 returns Matrix44Affine BY VALUE; SetVehicleTransform @0x827142B8 is the
        // writer.
        Matrix44Affine GetVehicleTransform(u32 luIndex) const;

        // DWARF :2698 (const overload) / BrnTrafficUnity.cpp:15022. No standalone ARTIST
        // symbol: every X360 caller inlines the bounds assert plus the array index. Declared
        // mutable because UpdateParams_UpdateLinkedList @0x82739660 relinks through it.
        ParamListNode* GetParamListNode(u32 luParam);
        const ParamListNode* GetParamListNode(u32 luParam) const;   // DWARF :1191, inlined at 0x82725158

        // DWARF :1602 (BrnTrafficUnity.cpp:18527, .cpp 9146). Reads the param's list node
        // and returns muPrevParam. No standalone ARTIST symbol: every caller inlines it.
        u32 GetParamBehind(u32 luParam) const;

        // X360 @0x8273F0B8. Body in BrnTrafficEntityModule_wQ7_02.cpp beside its one caller,
        // LoadData stage 7. It is a TrafficEntityModule member: its pseudocode reaches mpData
        // and mpVehicleList, and its three baked asserts cite BrnTrafficEntityModule.cpp.
        // Return width is 64 bits, not Attribute::Key (u32 tree-wide): it tail-returns
        // CgsAttribSys::AttribSysCollectionKey::GetHashKey, which this tree models as u64, and
        // VehicleTypeRuntime::Prepare stores the whole register with `std`. Spelled through
        // VehicleTypeRuntime's AttribKey typedef so producer and consumer cannot drift.
        // _EXPENSIVE is the console's own name: it does a linear VehicleList::GetVehicleIndex
        // scan per vehicle type, so LoadData calls it once per type at load, never per frame.
        VehicleTypeRuntime::AttribKey FindVehicleTypeAttribKey_EXPENSIVE(u32 luVehicleType) const;

        bool  IsPaused();                                            // @ 0x82707560
        bool  AllowDivergentBehaviour() const { return mbAllowDivergentBehaviour; }   // DWARF h:2247, expanded everywhere
        // DWARF h:1146, ARTIST 0x827075C8. Its threshold (0x820BA5D4) is in the constant run of every unit that includes
        // this header (0x820C0E38, 0x820C8EE0, 0x820F7734), so the body is here.
        bool  ShouldBeHollywoodAction() const
        {
            bool lbResult = !(mfCrashSliderFinalValue <= KF_CRASHSLIDER_HOLLYWOOD_ACTION_THRESHOLD) && mbAllowDivergentBehaviour;
            if (!mbDEBUGTestSympCrash && !lbResult)
                return false;
            return true;
        }
        bool  NeedToTakeActionAgainstJunctionFUP();                  // @ 0x82707FD0
        bool  NeedToTakeActionAgainstOnlineJunctionFUP() const;      // DWARF h:1881; ARTIST inlines it (0x82745B3C..0x82745B78)
        void  EnterReplay();                                         // @ 0x827081D8
        void  LeaveReplay();                                         // @ 0x82708248
        void  RestartTraffic();                                      // @ 0x82708F98

        // ---- the avoidance steering, FX-TRAFFIC4 item 3 (2026-09-24), in the DWARF shapes.
        //      Bodies in BrnTrafficEntityModule.cpp beside CalculateAndSetSteering. ----
        // DWARF h:1368. @0x8273D258, called by DriveTowardsTarget at 0x8273E56C. lNewDirection
        // is the unit direction to the target on the way IN (r5, var_180) and the direction the
        // car is steered onto on the way OUT; lfOverallRisk (r7, var_150) is written through.
        void     CalculateAndSetSteeringUsingAvoidance(u32 luVehicle, Vector3& lNewDirection,
                                                       VecFloat lfDistFromTarget,
                                                       BrnPhysics::Vehicle::BrnTrafficDriverControls* lpOutControls,
                                                       VecFloat& lfOverallRisk);
        // DWARF h:1890. @0x82708E78, called by Reset at 0x8272D7E8. Fills maFeelerCosSin.
        void     PrecalculateAvoidanceFeelerData();
        // DWARF h:1893. @0x827199B8: r3 the sret VecFloat, r4 this, v1..v6 the six arguments
        // (v5 / v6, the half extents, are never read by the X360 body).
        VecFloat Avoidance_CalculatePassingScore(Vector3 lPositionA, Vector3 lVelocityA,
                                                 Vector3 lPositionB, Vector3 lVelocityB,
                                                 VecFloat lfObjectBHalfLength,
                                                 VecFloat lfObjectBHalfWidth);
        // DWARF h:1896. @0x82708DD0: r3 the sret VecFloat, v1 lStart, v2 lVel (`this` unread).
        VecFloat Avoidance_CalculateDistancePosVelToOrigin(Vector2 lStart, Vector2 lVel);
        // DWARF h:1899. @0x8272C248, called by CalculateAndSetSteeringUsingAvoidance at 0x8273D298.
        void     Avoidance_GetBestVehicleDirection(u32 luVehicle, Vector3& lNewDirection,
                                                   VecFloat& lfOverallRisk);
        // DWARF h:1902. No out-of-line body: inlined at 0x8272C344..0x8272C4EC.
        void     Avoidance_CalculateFeelers(Vector3 lDirection, Vector3 lRight, Vector3* laFeelers);
        // DWARF h:1113..:1128. No out-of-line bodies: each is a vperm splat of one lane of
        // kfVehicle_AvoidancePassingFactor_Constants (+0x72770) or kfVehicle_Avoidance_Constants
        // (+0x72790), inlined at its reader.
        VecFloat GetAvoidPassImpactTimeMax() const;
        VecFloat GetAvoidPassImpactTimeScoreFactor() const;
        VecFloat GetAvoidPassMaxDistance() const;
        VecFloat GetAvoidPassHeightSkip() const;
        VecFloat GetAvoidOffcourseScoreFactor() const;
        VecFloat GetAvoidMaxOverallRisk() const;
        // @ 0x82718CD8. r3 is the sret VecFloat, r4 this, r5 luVehicle, v1 the forward
        // distance to the target, v2 the param's linear velocity. Bodied in _wT3_02.cpp.
        VecFloat CalculateDriverGasBrake(u32 luVehicle, VecFloat lfDistToTarget,
                                         Vector3 lParamLinearVelocity) const;   // DWARF h:1359 `const`: the const GetVehicle's tripwire (h:2467, ARTIST li r5,0x9A3)
        // @0x82716040. The caller runs this after ProcessParamRules; the body gates ring writes
        // on the original menu toggle and camera-distance check.
        void  DEBUG_AddFuzzyLogicData(u32 luParam, VecFloat* lpafFuzzyOutputs);
        // @0x827082B8 (51). DWARF h:1920 `void DEBUG_RenderContactPoint(const TrafficContact*)`.
        // HandleContactPoints' debug arrow, drawn only while mbDEBUGRenderContacts is set.
        void  DEBUG_RenderContactPoint(const BrnPhysics::ContactSpy::TrafficContact* lpContact);
        // @0x82708FF8 (816). DWARF h:1926 (the unit's definition takes the controls by const reference); four
        // NaN asserts on the driver controls the caller names in `lpszWhosFault`.
        void  DEBUG_ValidateEmDriverControls(const BrnPhysics::Vehicle::BrnTrafficDriverControls& lDriverControls,
                                             const char* lpszWhosFault);
        // @0x8273EFC8 (59). BODIED in _wT3_00.cpp. DWARF :1812 spells it
        // `const Attribute::Key GetCarAssetAttribKey(uint32_t) const` -- the trailing const
        // is restored here (the body only reads; it reaches Vehicle through the const
        // GetVehicle overload below). Return width is the console's 8-byte key.
        VehicleTypeRuntime::AttribKey GetCarAssetAttribKey(u32 luVehicle) const;
        // DWARF h:2449 `Vector3 GetDeterministicParamPos(uint32_t) const`, header-inline after the pool accessors; ARTIST keeps one out-of-line copy (0x82714258, 96 B) that UpdateParams_HandleLaneChanges 0x82725880 calls.
        Vector3 GetDeterministicParamPos(u32 luParam) const;
        // @0x82708C10. SIGNATURE CORRECTED 2026-08-28 from the asm, which was never a
        // `void f(u32, void*)`: r4 is the sympathetic-crash target's EntityId (the body splits
        // its owner byte and 14-bit index), r5 is a Vector3 out-slot, and r3 returns 0/1
        // ("found a live target position"). The FLAG that stood here said it was an ARTIST
        // export hole with no body -- STALE, the per-function export exists (77 asm lines) and
        // the body is in _wT2_06.cpp.
        bool  GetSympCrashingTargetPos(CgsSceneManager::EntityId lTargetId, Vector3& lOutTargetPos) const;
        // @0x82714500 (153). BODIED in _wT3_00.cpp. DWARF :1242/:1245
        // (`GetTrafficPhysicsInfoForVehicle`; the X360/ledger symbol truncates the name).
        // Returns &maTrafficPhysicsInfoList[ GetVehicle(luVehicle)->GetPhysicalPartsIndex() ].
        TrafficPhysicsInfo*       GetTrafficPhysicsInfoForVehicl(u32 luVehicle);
        const TrafficPhysicsInfo* GetTrafficPhysicsInfoForVehicl(u32 luVehicle) const;
        // DWARF :1905 / :1908. BODIED (crash parity FX-TRAFFICLIGHTS, 2026-09-25) beside their one caller,
        // HandleExternalRequests: action 75 (the ONLINE car select starts) hides the traffic, action 77 (the
        // online car select ends) brings it back.
        void  HideAllTraffic();                                      // @ 0x8273F418
        void  UnhideAllTraffic();                                    // @ 0x8274A500
        // DWARF :1911, body in this header at h:2819 (no ARTIST copy of its own): inlined by UnhideAllTraffic
        // 0x8274A524..0x8274A558 and DebugComponent::OnKillNearPlayer 0x82750748 (DWARF lists the call).
        void  KillAllTrafficNearPlayer();
        // DWARF :1473 `void FireKillZone(TrafficData::KillZoneId)`. ADDITIVE (crash parity FX-TRAFFICLIGHTS,
        // 2026-09-25), bodied beside HandleExternalRequests, whose KILLZONE arm (110) calls it once per kill-zone
        // id the player's trigger region names: every alive, non-physical car on the zone's lane spans in the
        // active hulls is removed. TrafficData::KillZoneId is u64 (BrnTrafficDataResourceType.h); this header
        // only forward-declares TrafficData, so the parameter is spelled u64 (as FiredKillZoneInfo's is).
        void  FireKillZone(u64 lKillZoneId);                         // @ 0x827343B8
        bool IsVehiclesParamAZombie(u32 luVehicle) const; // @0x82715D70 and DWARF h:1323
        // @0x82719868 / @0x8273F2E8. SIGNATURES CORRECTED 2026-08-28 from the asm; BODIES in
        // _wT5_01.cpp. The FLAG that stood here carried TWO wrong declarations:
        // `void JunctionFUP_StopOffscreenTraffic(void*, bool)` and, worse,
        // `void JunctionFUP_TryClearupNonMovingPhysical()` -- no parameters and a void return
        // for a function the console calls with two arguments and whose r3 returns 0/1
        // (0x8273F308 `li r3,0` / 0x8273F408 `li r3,1`). The first parameter is the LIVE
        // FastBitArray iterator, not an opaque blob: both bodies do `lwz r11, 0(r4)` == its
        // miIndex, and both DWARF dumps spell it `const FastBitArray<601>::Iterator&`
        // (BrnTrafficEntityModule.h:1884/:1887). Spelled through VehicleSoaData's own
        // KU_MAX_VEHICLES so the iterator type matches the sets UpdateJunctionFUP walks.
        void  JunctionFUP_StopOffscreenTraffic(
                  const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrItVehicle,
                  bool lbRenderedLastFrame);
        bool  JunctionFUP_TryClearupNonMovingPhysical(
                  const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrItVehicle,
                  bool lbRenderedLastFrame);
        // @ 0x82741E40 / @ 0x8272EB40 -- the REMOVE half of the scene registration (bodies in
        // BrnTrafficEntityModule_KillDyingVehicleEntities.cpp). The output buffer is the same
        // PreScene one CreateNewVehicleEntities takes (assert .cpp 4410/4463); the callee takes
        // the LIVE iterator because Vehicle::SetCollidable consumes its cached word mask.
        void  KillDyingVehicleEntities(BrnTrafficIO::OutputBuffer_PreScene* lpOutput);
        void  KillDyingVehicleEntity(
                  u32 luVehicle,
                  const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrItVehicle,
                  BrnTrafficIO::OutputBuffer_PreScene* lpOutput);
        void  PutParamInPurgatory(u32 luParam);                      // @ 0x82716510 (FLAG: Array interior)
        void  RebuildGeneratorList();                                // @ 0x82742DD0 (FLAG)
        void  UpdateSerialiser();                                    // @ 0x8272DA80
        // @ 0x82707F00. Console defines it here (its assert names BrnTrafficEntityModule.h:2637).
        // The fsel else-value flt_82001CC0 is 0.0f: Param::Construct @0x82751B60 loads it as the
        // SetParamAlong argument `0.0`, ParamListNode::Construct @0x82751C38 as `mfParamAlong = 0.0`.
        // DWARF h:2716: (uint32_t, TrafficPhysicsInfo::EContactSideFlag, float32_t, float32_t,
        // float32_t*) -- the flag test is an unsigned `and`/cmplwi (0x82707F54/0x82707F5C), and the
        // underflow clamp is rw::math::fpu::Max's fsel against 0.0 (0x82707FB4).
        void  UpdateVehicleStuckSideTime(u32 luFlags, TrafficPhysicsInfo::EContactSideFlag leSide,
                                         f32 lfReset, f32 lfThreshold, f32* lpfTimer);
        // DWARF h:1869 `void UpdateVehicleStuckTimers(TrafficPhysicsInfo *)`: the ramp-up pair is the file's
        // KF_VEHICLE_STUCK_TIME_RAMP_UP / _THRES constants, passed by the body (ARTIST 0x82708D9C / 0x82708DA0).
        void  UpdateVehicleStuckTimers(TrafficPhysicsInfo* lpPhysicsInfo); // @ 0x82708D48

        // =====================================================================================
        // WAVE T3 ROUND 1 -- PHYSICAL TRAFFIC. The world-side promotion chain plus the driver
        // producer, declared together so every cluster compiles against one header.
        // Signatures are the DecFIGS DWARF's (BrnTrafficEntityModule.h :1170..:1578).
        // =====================================================================================

        // The per-vehicle "made physical this frame" set the promotion chain threads through.
        // DWARF spells it BitArray<601u>; the ship pool is 600 (asserted as 0x258 everywhere),
        // the same off-by-one the DWARF carries on the index map.
        typedef CgsContainers::BitArray<KU_MAX_TOTAL_TRAFFIC> TotalTrafficBitArray;

        // @0x8274C510 (96). DWARF :1569. PrePhysicsUpdate's RUNNING arm: walk each
        // TrafficJobStub's PhysicalRequestInfoList, promote, then clear the list.
        void SendPhysicalRequests(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                  TotalTrafficBitArray* lpMadePhysical);

        // @0x82747BB8 (231). DWARF :1350. PrePhysicsUpdate's RUNNING arm, right after
        // SendPhysicalRequests (0x8274C7DC): crash every car queued in maEmergencyCrashingVehicles
        // (the other half of a crashed cab/trailer, queued by HandleExternalResponses) -- a
        // physical car gets SetTrafficCrashing, a non-physical one is promoted as CRASHING --
        // then clear the queue.
        void SendEmergencyCrashEvents(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                      TotalTrafficBitArray* lpCreatedBodies);

        // @0x8274B4B0 (108). DWARF :1419. PrePhysicsUpdate's RUNNING arm, after
        // SendEmergencyCrashEvents (0x8274C7EC): promote every traffic car a remote player crashed
        // (maNewCrashedNetworkVehicles, filled online by HandleCrashingNetworkTraffic) as a
        // CRASHING body caused by the local player, then clear the list.
        void CreateBodiesForCrashingNetworkTraffic(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                                   TotalTrafficBitArray* lpCreatedBodies);

        // @0x8274AFD0 (234). DWARF :1572. Vehicle::GetPhysicalReason is SIGN-extended
        // (0x82705540 lbz + extsb) and 0x8274B184 compares cmpwi r3, -1: == -1 is correct here.
        void SafeRequestMakeVehiclePhysical(u32 luVehicle, PhysicalReason leReason,
                                            CgsSceneManager::EntityId lTargetEntityId,
                                            BrnPhysics::Vehicle::ETrafficType leTrafficType,
                                            BrnPhysics::Vehicle::eCrashTrafficType leCrashType,
                                            BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                            TotalTrafficBitArray* lpMadePhysical);

        // @0x82747200 (162). DWARF :1575.
        void MakeVehiclePhysical(u32 luVehicle,
                                 BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                 TotalTrafficBitArray* lpMadePhysical,
                                 CgsSceneManager::EntityId lTargetEntityId,
                                 BrnPhysics::Vehicle::ETrafficType leTrafficType,
                                 BrnPhysics::Vehicle::eCrashTrafficType leCrashType);

        // @0x827425B0 (462). DWARF :1405. Posts the spawn event onto the physics input
        // interface (CreatePhysicalTraffic, or CreateArticulatedTraffic on the trailer arm).
        void AddVehicleToPhysics(u32 luVehicle, CgsSceneManager::EntityId lTargetEntityId,
                                 BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInput,
                                 BrnPhysics::Vehicle::ETrafficType leTrafficType,
                                 TotalTrafficBitArray* lpMadePhysical);

        // ---- THE DEMOTION HALF. Bodies in _wT3_02.cpp beside their caller.
        // The chain, end to end: DriveTowardsTarget -> ReturnPhysicalVehicleToTraffic ->
        // StopVehicleBeingPhysical (frees the module's TrafficPhysicsInfo slot AND queues the
        // vehicle index in maNewRemovedVehicles) -> CleanUpCrashedVehiclePhysics (drains that
        // array into the physics RemoveTrafficEvent queue) -> PhysicalTrafficManager::
        // ProcessRemoveEvents frees the 20-slot physical pool. Without it the pool only ever
        // fills.

        // @0x8273DCD0 (188). Hand a physical car back to the param sim: re-seat its axles on
        // its current transform, stop it being physical, un-stick a DRIVE_AROUND param, then
        // recurse into the articulated other half.
        void ReturnPhysicalVehicleToTraffic(u32 luVehicle);

        // @0x8271FED0 (88). The third console argument is a byte; the append to
        // maNewRemovedVehicles (and therefore the physics RemoveTrafficEvent) is skipped when
        // it is non-zero, so it names "physics already knows". FLAG: name inferred from that
        // single use, not from a symbol.
        void StopVehicleBeingPhysical(u32 luVehicle, bool lbSuppressPhysicsRemoval);

        // @0x82720960 (76). Drain maNewRemovedVehicles into the physics RemoveTrafficEvent
        // queue and clear it. Called from PrePhysicsUpdate's three arms.
        void CleanUpCrashedVehiclePhysics(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput);

        // BODIED in _wT3_00.cpp.
        void CalculateInitialPhysicalState(const Vehicle* lpInVehicle,
                                           Matrix44Affine lVehicleTransform,
                                           Vector3& lOutInitialVelocity,
                                           Vector3& lOutAngularVelocity,
                                           u8* lpuOutAttribsId,
                                           Matrix44Affine& lOutTransform) const;

        // @0x82720EC0 (188). DWARF :1170. Claims the maTrafficPhysicsInfoList slot, Constructs
        // the record, and flips Vehicle::SetPhysical / OnPhysical.
        void RecordTrafficVehicleIsPhysical(u32 luVehicle, CgsSceneManager::EntityId lEntityId,
                                            CgsSceneManager::EntityId lTargetEntityId,
                                            BrnPhysics::Vehicle::eCrashTrafficType leCrashType,
                                            f32 lfArg4, f32 lfArg5);

        // @0x82748E78 (1439). DWARF :1356. The PRODUCER of BrnTrafficDriverControls -- the one
        // missing piece for "the promoted car keeps driving".
        void GenerateDriverInputs(BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput);

        // The manoeuvre arms GenerateDriverInputs dispatches to (DWARF :1371..:1398).
        // UpdateExtremeSwerving is @0x8273E8D0 (164 insns) -- it has no per-function export
        // JSON, but IDA names it and the body was dumped headless.
        // lpOutput is the console's r5 (GenerateDriverInputs' arg_1C); the arm never reads it.
        void UpdateExtremeSwerving(u32 luVehicle,
                                   BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                   BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        void UpdateRecoveringFromSlam(u32 luVehicle,
                                      BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        void Update3PointTurnManoeuvre(u32 luVehicle,
                                       BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        void UpdateGiveUpManoeuvre(u32 luVehicle,
                                   BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        void UpdateStuckReverseManoeuvre(u32 luVehicle,
                                         BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        void UpdateNormalPhysical(u32 luVehicle,
                                  BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        // @0x8273DFC0 (DWARF :1400). The shared "drive at Vehicle::GetTargetPos" body every
        // non-swerving physical traffic car runs. lbAllowReturnToTraffic is the console's r5
        // (UpdateNormalPhysical passes 1).
        void DriveTowardsTarget(u32 luVehicle, bool lbAllowReturnToTraffic,
                                BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls);
        // @0x8272C010 (DWARF :1863). Bodied (FX-TRAFFIC3 item 1b) below DriveTowardsTarget, its
        // caller at 0x8273E150: a car wedged past KF_MIN_TIME_FOR_STUCK (3.2 s) at its nose
        // may start STUCK_REVERSE (UpdateStuckReverseManoeuvre @0x82719430), at both ends gives up.
        bool CheckIfPhysicalVehicleIsStuck(u32 luVehicle);
        // @0x8273D378 (594). DWARF :1394. The four-state chain-crash driver
        // (HEADON / ACCELERATE / HANDBRAKE / LOCKUP) that aims a nearby traffic car at a wreck
        // and then crashes it.
        void UpdateSympatheticCrashing(u32 luVehicle, CgsSceneManager::EntityId lEntityId,
                                       BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                       BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls,
                                       f32 lfTimeStep);

        // @0x8272BA08 (95). DWARF :1587. The commit every arm of UpdateSympatheticCrashing ends
        // on: reason = CRASHED, crash type = Standard, and the SetTrafficCrashingEvent that
        // PhysicalTrafficManager::ProcessSetTrafficCrashingEvents drains. Same TU.
        void CrashVehicleForSympatheticCrashState(u32 luVehicle,
                                                  BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput);

        // @0x82718E48 (153). DWARF :1365.
        void CalculateAndSetSteering(u32 luVehicle, Vector3 lTargetDirection,
                                     BrnPhysics::Vehicle::BrnTrafficDriverControls* lpControls,
                                     VecFloat lvfScale);

        // @0x82732C68 (1302). DWARF :1432. PostPhysicsUpdate's RUNNING head leg:
        // drains mCrashedTrafficEventQueue and the PhysicalTrafficState queue back onto the
        // world vehicles. SIGN: the read-back applies Negate(mBBoxOffset) where
        // CalculateInitialPhysicalState added it.
        void HandleExternalResponses(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);

        // @0x8271DEB0 (883). DWARF: `void ProcessDeformationData(const BrnPhysics::Deformation::
        // DeformationOutputInterfaceForEntityModules*)`. PostPhysicsUpdate's RUNNING head leg
        // right after HandleExternalResponses (0x8274E8A4): pulls the physics side's
        // per-frame deformation output for every PHYSICAL traffic vehicle into its
        // TrafficPhysicsInfo -- the 128-point skinning offsets (and the fatal-deformation
        // test), the four wheel transforms + mabWheelExists, the light-locator table, the
        // detached-part records and the glass smash/crack state. Body in
        // BrnTrafficEntityModule_ProcessDeformationData.cpp.
        void ProcessDeformationData(
            const BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules* lpDefInterface);

        // @0x82742CE8 (58). DWARF h:1446 `void HandleResetRaceCarEvents(const InputBuffer_PostPhysics*)`.
        // PostPhysicsUpdate's RUNNING head leg at 0x8274EA5C (after HandleExternalResponses,
        // before HandleContactPoints): for every RaceCarResetEvent the vehicle manager published
        // for the LOCAL player that is a reset after a wreck, KillAllTrafficInCylinder around the
        // reset position (75 m offline, 12 m online, 10 m half-height, parked cars included), so
        // the player resumes on a clear road.
        void HandleResetRaceCarEvents(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);

        // @0x827340C0 (190). DWARF h:1462 `void HandleContactPoints(const InputBuffer_PostPhysics*)`.
        // PostPhysicsUpdate's RUNNING head leg at 0x8274EA68 (after HandleResetRaceCarEvents,
        // before ProcessDeformationData): runs down every used TrafficPhysicsInfo's
        // mfStuckTimerDebounce by mfSimTimeStep and clears its muContactSideFlags once it has
        // run out, then hands both ends of every traffic contact the physics side published to
        // ProcessContactPoint. Its flags are what UpdateVehicleStuckTimers accumulates into the
        // front / back stuck timers GenerateDriverInputs' wedge arm reads.
        void HandleContactPoints(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);

        // @0x82720C68 (150). DWARF h:1470 `void ProcessContactPoint(const TrafficContact*,
        // const EntityId&)`. One end of one contact: if it is a physical, alive traffic car and
        // the point on it lies inside its widened sides, a point far enough forward marks the
        // car E_CONTACT_SIDE_FRONT and one far enough back E_CONTACT_SIDE_BACK, re-arming the
        // debounce timer. The id is the contact's own member (the console passes &idA / &idB).
        void ProcessContactPoint(const BrnPhysics::ContactSpy::TrafficContact* lpContact,
                                 const CgsSceneManager::EntityId& lEntityId);

        // ---- the spawn legs. Bodies in BrnTrafficEntityModule_wT1_01.cpp; the address on
        //      each line is its ARTIST entry point. ----

        // The active-hull set the spawn ladder passes around. X360-attested as Set<u16,72>:
        // SpawnNewTraffic @0x82748A40 reads the length word at +0x90 == 144 == 72 * sizeof(u16),
        // and RecalculateActiveHulls @0x8274C870 memcpy's 148 bytes of it.
        typedef CgsContainers::Set<u16, KU_MAX_ACTIVE_HULLS> ActiveHullSet;

        // ---- module lifecycle / state machine ----
        void Reset();                    // @ 0x8272CDA0
        void ResetEventData();           // @ 0x827088B8
        void EnterStartingUpState();     // @ 0x82708038
        void EnterTearingDownState();    // @ 0x82708168
        void EnterRunningState();        // @ 0x827080E8
        bool IsDecisionFrame();          // @ 0x827074E0
        void UpdateDensity(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);            // @ 0x82716318

        // DWARF :1140 gives the shape; the X360 has no standalone export because every call
        // site inlines it to the flag load (SpawnShowtimeTraffic @0x82743088:
        // `lis r11,7 / ori r11,r11,0x17DD / lbzx r11,r30,r11 / cmplwi r11,0`). Inline here for
        // the same reason.
        bool IsPlayingShowtimeGameMode() const { return mbPlayingShowtimeMode; }

        // DWARF h:2221 `bool IsPlayingOnlineGameMode() const`. No standalone export either; the
        // one reader here inlines it to the flag load (CreateBodiesForCrashingNetworkTraffic
        // 0x8274B518..0x8274B528 `lis r11,7 / ori r11,r11,0x17DC / lbzx r11,r29,r11`) and names it
        // in its assert text ("IsPlayingOnlineGameMode() || ...", .cpp 5796).
        bool IsPlayingOnlineGameMode() const { return mbIsOnlineGameMode; }
        const RaceCarStateData& GetRaceCarState() const { return mRaceCarState; }          // DWARF :2648
        bool DEBUGGetStopTrafficMoving() const { return mbDEBUGStopTrafficMoving; }        // DWARF :2803

        // ---- the streamer pump. Bodies in BrnTrafficEntityModule_wT1_04.cpp. ----
        //
        // DWARF :1554 returns void even though the X360 body leaves the tail Append's bool in
        // r3; that is a tail-position value, not a return.
        //
        // UpdateStreaming is what makes the game ask for a VEH_T* bundle. LoadData's stage-1
        // SetAssetList publishes the catalogue, but nothing requests a bundle until
        // TrafficCarStreamer::Update runs, and UpdateStreaming is its only pump (both call
        // sites are arms of PostPhysicsUpdate @0x8274E6D0).
        void UpdateStreaming(BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);   // @ 0x82748848

        // @0x82722470 -- the MODULE-level half (TrafficCarStreamer has a same-named member
        // @0x8274F6A0 that takes the list; this one FINDS the list). Console signature is
        // `this` only. Called from UpdateStreaming's meEmptyTrafficPoolState arms 0 and 3.
        void AddVehiclesToTargetList();                                          // @ 0x82722470

        // ---- hull / vehicle-type lookups (console-inlined accessors, out-of-line here) ----
        const Hull*   GetHull(u32 luIndex) const;             // @ 0x8271D8B0
        HullRuntime*  GetHullRuntime(u32 luHull);             // @ 0x8271D9D0
        HullRuntime*  GetHullRuntimeSafe(u32 luHull);         // @ 0x8271DA70 (returns 0 when unallocated)
        // DWARF :2270 / :2274 spell both accessors const; the ship needs the mutable pair too.
        const HullRuntime* GetHullRuntime(u32 luHull) const;
        const HullRuntime* GetHullRuntimeSafe(u32 luHull) const;
        // DecFIGS h:2411. ARTIST FireKillZone passes the narrowed u16 key to Set::Contains (the
        // temporary is spilled to 0x50(r1) before Set::Find at 0x827344D0).
        bool IsHullActive(u32 luHull) const { return mActiveHulls.Contains(static_cast<u16>(luHull)); }

        // @ 0x827142B8 -- validity-asserts the affine and stores it into maVehicleTransforms.
        void SetVehicleTransform(u32 luIndex, const Matrix44Affine& lTransform);

        // ---- the spawn ladder ----
        void RecalculateActiveHulls(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput,
                                    ActiveHullSet* lpOutNewHulls,
                                    ActiveHullSet* lpOutOldHulls);        // @ 0x8274C870
        // ---- the online hull set (crash parity FX-NETCRASH, 2026-09-25), DWARF shapes ----
        // DWARF .cpp:7471. @0x82721460, RecalculateActiveHulls' last leg before the rebuild
        // (0x8274C99C). Both arms: the local sim box offline, the replayed hull changes online.
        void UpdateRaceCarHulls(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);
        // DWARF .cpp:7421. @0x827348E8 (export hole), online RUNNING only, from RecalculateActiveHulls.
        void PredictHullChanges(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);
        // DWARF .cpp:7337. @0x82734680. Callers PredictHullChanges / HandleIncomingNetworkData.
        void AddPredictedHullChange(const HullChangeInfo& lrInfo);
        // DWARF .cpp:7392. @0x827211B0 (export hole). The divergence dump.
        void DEBUGDumpHullPredictions();
        void DEBUGValidateSoaData();   // body in BrnTrafficEntityModule_wBT_01.cpp
        void UpdateDEBUG();             // @0x8271DC78; ages fired-kill-zone entries, then validates SoA
        // DWARF .cpp:3905. @0x82741AF8, PreSceneUpdate's RUNNING arm (0x8274ABBC).
        void HandleIncomingNetworkData(const BrnTrafficIO::InputBuffer_PreScene* lpInput);
        void SpawnNewTraffic(ActiveHullSet* lpNewHulls);      // @ 0x82748A40
        void FillNewHull(u32 luHullIndex);                                // @ 0x82743600
        u8   PickVehicleToSpawn(u32 luFlowTypeId);                        // @ 0x827235F8

        // The SHOWTIME half of the ladder (bodies in _wT1_07.cpp). DWARF :1566 / :1548 /
        // :1611; shapes are the DWARF's. SpawnShowtimeTraffic is UpdateDecisionFrame's
        // showtime-only second spawn source, and the two helpers are the spacing tests it
        // and the authored generator both need.
        void SpawnShowtimeTraffic();                                       // @ 0x82743038
        bool IsParamTooClose(u32 luHullIndex, u32 luSectionIndex, f32 lfParamAlongNewSection);  // @ 0x82726470 (DWARF names)
        u32  CountParamsOnSection(u32 luHull, u32 luSection) const;        // @ 0x82723D10

        // ---- the static (parked) vehicle sub-system ----
        void StaticVehicles_Generate(u8 luVehicleType, u16 luHull, u8 luIndexOnHull); // @ 0x82722680
        void StaticVehicles_CreateNewVehicles(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput); // @ 0x827229F0
        // Takes the post-physics INPUT buffer and forwards it (DWARF :1839). IDA's prototype
        // for @0x82722F98 shows one argument, a Hex-Rays artefact of a pass-through: the body
        // never touches r4, and its only caller UpdateDecisionFrame @0x8274E508 loads it
        // (`0x8274E61C mr r4, r30`, r30 == lpInput) right before the `bl`, so r4 flows straight
        // into StaticVehicles_CreateNewVehicles. Dropping the parameter would pass a literal
        // null there, a null deref once that function's race-car proximity arm is un-gated.
        void StaticVehicles_UpdateVehicles(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput); // @ 0x82722F98
        void StaticVehicles_UpdateStaticParams();                         // @ 0x82722F28
        void StaticVehicles_UpdatePurgatory();                            // @ 0x827228A8
        void StaticVehicles_KillParam(u32 luParam);                       // @ 0x82721C50
        void StaticVehicles_RemoveDeadParam(u32 luParam);                 // @ 0x827163D0

        // ---- the steady-state loop and scene presence ----

        // @0x82715858, DWARF :1287. Body in BrnTrafficEntityModule_wT1_06.cpp.
        // It is the image's only writer of mbDecisionFrame (the +0x713F5 store). Without it
        // IsDecisionFrame() returns Reset's `false` for ever once meState leaves
        // E_STATE_STARTING_UP, so PostPhysicsUpdate's RUNNING arm can only take the
        // non-decision branch and RecalculateActiveHulls / SpawnNewTraffic / the
        // StaticVehicles_* updates never run. Its one caller is PreSceneUpdate's
        // E_STATE_RUNNING arm (@0x8274A968).
        void UpdateTimers(const BrnTrafficIO::InputBuffer_PreScene* lpInput);

        // @0x82715A18, DWARF :1290. Body in BrnTrafficEntityModule_wT5_01.cpp.
        // THE ONLY WRITER of mfCrashSliderFinalValue, i.e. the only producer of the input
        // ShouldBeHollywoodAction() reads. Called from PreSceneUpdate's E_STATE_RUNNING arm
        // immediately after UpdateTimers (`bl 0x82715A18` @0x8274ABF0), inside the same
        // `!IsPaused() && !lbSimPaused` guard.
        void UpdateCrashSlider();

        // @0x8271FBE8 (185 insns). Body in BrnTrafficEntityModule_wT5_01.cpp.
        // Takes a vehicle back out of the physics/crash module's books: clears its
        // mVehiclesAddedToCrashModule bit and queues it on maRecentlyRemovedVehicles, then --
        // if it was mid-slam-recovery -- queues it on maRecentlyRecoveredSlammedTraffic and
        // resets its crash type to eCrashTrafficType_Invalid. Callers: StopVehicleBeingPhysical,
        // StaticVehicles_KillParam, KillParam and RemoveVehicle -- the last of which is now
        // bodied beside it (below), so this one is live on the shipped path.
        void EnsureVehicleRemovedFromCrashModule(u32 luVehicle);

        // @0x8272E370 (499 insns), DWARF BrnTrafficEntityModule.h:1797. Body in
        // BrnTrafficEntityModule_wT5_01.cpp.
        // THE JUNCTION-FUP RELIEF VALVE, and the module's single kill entry point: eleven
        // callers (UpdateJunctionFUP, JunctionFUP_TryClearupNonMovingPhysical,
        // ReturnPhysicalVehicleToTraffic, TryClearupOffscreenTraffic, ClearupCrashedTraffic,
        // CleanUpCrashedVehicles, HandleRecycledTraffic, KillAllTrafficInCylinder,
        // FireKillZone, HideAllTraffic, PostPhysicsUpdate). It retires the vehicle's SoA
        // liveness and its crash-module registration and breaks any cab/trailer articulation;
        // it marks the PARAM (zombie or should-be-removed depending on
        // mbAllowDivergentBehaviour) rather than freeing it -- the actual pool recycle is
        // KillDyingVehicleEntities' job, and the scene/collision teardown stays there too.
        void RemoveVehicle(u32 luVehicle);

        // @0x8273CBE0, DWARF BrnTrafficEntityModule.h:1860. RemoveVehicle every alive PHYSICAL
        // car that is fatally crashing or has given up (E_MANOEUVRE_GIVE_UP). Sole caller:
        // HandleExternalRequests' drive-thru arm (actions 97..100, offline only).
        void ClearupCrashedTraffic();

        // @0x82741C58 (121 insns), DWARF BrnTrafficEntityModule.h:1788 (parameters unnamed
        // there). RemoveVehicle every alive car whose position lies within lfRadius of lvCentre
        // horizontally (y ignored) and within lfHeight of it vertically; parked (STATIC-species)
        // cars only when lbIncludeStatic. ABI: r3 this, v1 centre, f1 radius, f2 height, r6 the
        // bool (the two floats eat the r4/r5 slots).
        void KillAllTrafficInCylinder(Vector3 lvCentre, f32 lfRadius, f32 lfHeight, bool lbIncludeStatic);
        // DWARF h:1791 (.cpp 4062). ARTIST inlines it in HandleExternalRequests (0x8274C118..0x8274C19C).
        void KillAllTrafficInCylinderWhenCameraIsNotLooking(const Vector3 lCentre, f32 lfRadius, f32 lfHalfHeight,
                                                            bool lbKillStatic, const VecFloat lfMinDistFromCameraSq);

        // While the race cars are protected on the start line and the module is RUNNING, on a decision
        // frame, clear every car (parked ones too) from a 200 m x 10 m cylinder on lPlayerPosition.
        // Called by UpdateDecisionFrame and HandlePrepareForModeAction (the latter inlines it on the
        // console). Body in BrnTrafficEntityModule_wW_01.cpp.
        void KillTrafficOnStartGridWholeSale(Vector3 lPlayerPosition);

        // @0x8273C4C8 (452 insns). DWARF `void TryClearupOffscreenTraffic(
        // const FastBitArray<601>::Iterator&)` (BrnTrafficUnity.cpp:14258); the X360 asm
        // arbitrates the RETURN -- 0x8273CAD4 `li r3,1` on the removal path, 0x8273CBC4
        // `li r3,0` otherwise, and its one caller GenerateDriverInputs @0x82749238 tests r3
        // as a byte and `continue`s on true. Body in _wT3_02.cpp beside that caller.
        // ⭐ THE PER-FRAME DEMOTION VALVE for physical traffic: GenerateDriverInputs runs it
        // over EVERY alive physical vehicle before the manoeuvre dispatch, so it is the only
        // route that reaches a car promoted with E_PHYSICALREASON_CRASHED (those take the
        // early-SEND branch and never reach a manoeuvre arm at all).
        bool TryClearupOffscreenTraffic(
            const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator&
                lrItVehicle);

        // @0x82741780 (218 insns). DWARF `void HandleRecycledTraffic(
        // const VehicleManagerOutputInterface::RemovedTrafficEventQueue*)`
        // (BrnTrafficUnity.cpp:14952). PostPhysicsUpdate's FIRST RUNNING head leg
        // (0x8274E884, fed by GetVehicleManagerOutputInterface() + 0x7A0). The physics side
        // recycles a traffic body (PhysicalTrafficManager::RecycleTrafficVehicle /
        // ::CheckForTrafficHittingWater post the events); this hands the world side's half
        // back -- StopVehicleBeingPhysical with the physics-removal half SUPPRESSED, because
        // physics is the one telling us. Body in _wT3_02.cpp beside StopVehicleBeingPhysical.
        void HandleRecycledTraffic(
            const CgsModule::EventQueue<BrnPhysics::Vehicle::TrafficRemovedEvent, 25>*
                lpRemovedTrafficQueue);

        // @0x8272B880 (ARTIST EXPORT HOLE -- read out of the image with tools/re/ppcdis.py; the
        // PS3 twin is Burnout_External_PS3 @0x4C4C1C, whose mangled name gives the signature).
        // DWARF `void ProcessTrafficTypeRequests(
        //   const VehicleManagerOutputInterface::TrafficTypeRequestQueue*,
        //   OutputBuffer_PostPhysics::TrafficTypeResponseQueue*)` (BrnTrafficEntityModule.cpp:15533).
        // ⭐ THE ANSWERING HALF OF THE TAKEDOWN-TYPE QUERY. Physics pushes a crashing traffic
        // car's GLOBAL entity index onto VehicleManagerOutputInterface::mTrafficTypeRequestQueue
        // (AddRemappedEntityIdEvent); this walks that queue and answers one TrafficTypeResponse
        // per request -- vehicle index, VehicleClass (car/van/bus/bigrig) and the asset CgsID --
        // which is the ONLY input TakedownManager::GetTakedownTypeFromTrafficVehicleIndex
        // @0x82366288 has for choosing INTO_CAR / INTO_VAN / INTO_BUS.
        // Body in BrnTrafficEntityModule_ProcessTrafficTypeRequests.cpp; the two queue types are
        // named through the forward-declared template (same reason as HandleRecycledTraffic
        // above -- the real headers are included by the .cpp).
        void ProcessTrafficTypeRequests(
            const CgsModule::EventQueue<u16, 32>* lpRequestQueue,
            CgsModule::EventQueue<BrnTrafficIO::TrafficTypeResponse, 32>* lpResponseQueue);

        // @0x827287A8. DWARF `void GenerateNetworkUpdateEvents(const InputBuffer_PostPhysics*,
        // OutputBuffer_PostPhysics*)` (BrnTrafficEntityModule.cpp:14792). PostPhysicsUpdate's tail
        // calls it every frame at 0x8274EEA0, between UpdateEventStarts and
        // ProcessTrafficTypeRequests. It fills the network OUTPUT interface: the active hull per race
        // car, the hull-sync divergence byte and, online, the pending hull broadcast and the data
        // hash. That table is what TrafficManager::HandleSendingRestartTrafficMessages reads.
        void GenerateNetworkUpdateEvents(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                         BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x82723EA0. DWARF `void UpdateJunctions()` (h:1617, locals at BrnTrafficEntityModule.cpp:9358..9376).
        // ADDITIVE (crash parity FX-TRAFFICLIGHTS, 2026-09-25). UpdateDecisionFrame calls it on every decision
        // frame at 0x8274E5EC: every active hull's junctions run their phase timers down and, on a phase change,
        // set their stop lines red / green and change their lights; then TrafficLightManager::UpdateHull.
        void UpdateJunctions();

        // @0x82743B80. DWARF `void UpdateEventStarts()` (h:1620, BrnTrafficEntityModule.cpp:9477). ADDITIVE
        // (crash parity FX-NETCRASH, 2026-09-25). PostPhysicsUpdate calls it every frame at 0x8274EE90, right
        // before GenerateNetworkUpdateEvents: an event start that clears the traffic sets up its start line's
        // lights once the trigger hull is active.
        void UpdateEventStarts();

        // ---- THE TWO DRAINS OF maNewCrashedVehicles. Bodies in _wT3_01.cpp beside its one
        //      producer, RecordTrafficVehicleIsPhysical.
        // @0x82720030 (428 insns). DWARF `void GenerateCrashedVehicleEvents(
        // OutputBuffer_PreScene*)` (BrnTrafficUnity.cpp:6847). The LAST leg of PreSceneUpdate's
        // `!IsPaused() && !lbSimPaused` block (0x8274AC20, right after UpdateCollidableVehicles):
        // it re-registers each freshly crashed car's collision volume with the CRASH culling
        // group, and then CLEARS the array (0x827206C0 `stwx r20, r25, 0x572EC` -- a store of 0
        // over the count word at this + 357100). ⭐ That Clear is the ONLY thing that bounds the
        // array: it holds 160 TrafficCrashInfo and RecordTrafficVehicleIsPhysical appends one per
        // promotion, so with this gated append #161 overwrites the count word with an entity id.
        void GenerateCrashedVehicleEvents(BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // @0x82715C30 (DWARF :1293 `void GenerateSympatheticCrasherOutput(const
        // InputBuffer_PreScene*, OutputBuffer_PreScene*)`, BrnTrafficUnity.cpp :3612). The first
        // of PreSceneUpdate's output producers (0x8274AAE4). In Showtime it writes, for every
        // standard traffic slot, whether that car is a live crashing car with a latched
        // sympathetic-crash target into the race-car interface's mSympatheticCrashers bit set
        // (set or cleared, all 400); outside Showtime the bit set is left untouched. lpInput is the
        // family's shared argument and is never read. Body at the end of BrnTrafficEntityModule.cpp.
        void GenerateSympatheticCrasherOutput(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                              BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // One of PreSceneUpdate's per-frame output producers: copies mNearMissTrafficCollection
        // and mNearMissRaceCarCollection wholesale into the output buffer's traffic->race-car
        // pre-scene interface. Body in _wG_NearMissOutput.cpp. lpInput is the family's shared
        // argument and is never read.
        // @0x82747518 (DWARF :1320). PreSceneUpdate calls it unconditionally after the four output
        // producers (0x8274AB20): every light-trigger box of each hull in
        // mHullsToRemoveTriggersFor is removed from the world and every one of each hull in
        // mHullsToAddTriggersFor is added (owner-57 ids), then both lists are cleared. Body at the
        // end of BrnTrafficEntityModule.cpp.
        void ManageTriggers(BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        void GenerateNearMissOutput(BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                    BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // @0x8271F298 (DWARF `void GeneratePotentialLeapedAndStompedCarsOutput(const
        // InputBuffer_PreScene*, OutputBuffer_PreScene*)`, BrnTrafficUnity.cpp:7320). The third
        // of PreSceneUpdate's output producers (0x8274AB04). In Showtime it predicts where the
        // airborne player lands and publishes (a) the on-screen traffic cars inside the landing
        // ring as the race-car module's potential stompees (the ONLY caller of
        // AddPotentialStompee), (b) the on-screen cars within the score radius as the GUI's
        // potential scorees, and (c) this frame's Showtime vehicle list (maShowtimeVehicleInfoList
        // -- the crash magnets). Body at the end of BrnTrafficEntityModule.cpp.
        void GeneratePotentialLeapedAndStompedCarsOutput(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                                         BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // @0x8271FA18 (116 insns). DWARF h:1302 `void GenerateNearbyParkedTrafficOutput(const
        // InputBuffer_PreScene*, OutputBuffer_PreScene*)` (BrnTrafficEntityModule.cpp:3836). The
        // fourth of PreSceneUpdate's output producers (0x8274AB14): while the player is power
        // parking, measure every alive parked car (no alarm, not crashing, not a divergent-only
        // record) against the player with BrnWorld::CheckVehicleForPowerPark and publish the
        // count and the closest / second-closest / angle / perpendicular measurements to the
        // race-car module (TrafficToRaceCarInterface_PreScene::SetNearbyParkedTrafficData).
        void GenerateNearbyParkedTrafficOutput(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                               BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // DWARF :1872 (body .h:2746, local `lpInfo`). The next free slot of
        // maShowtimeVehicleInfoList, or NULL once all KU_MAX_SHOWTIME_TRAFFIC_VEHICLES are taken;
        // luInfoIndex receives the slot's index. The slot is only CLAIMED when its owner bumps
        // muShowtimeVehicleInfoCount. No out-of-line body; inlined by
        // GeneratePotentialLeapedAndStompedCarsOutput @0x8271F298:
        //   0x8271F69C  lwz r11, 0(r26)        ; muShowtimeVehicleInfoCount (+0x72480)
        //   0x8271F6A0  cmplwi r11, 0x20 ; bge -> NULL (0x8271F908 `mr r21, r31`)
        //   0x8271F6A8  r21 = this + 0x72380 + 8 * count   ; &maShowtimeVehicleInfoList[count]
        // (the console never materialises luInfoIndex -- its one caller does not read it).
        ShowtimeVehicleInfo* GetFirstUnusedShowtimeVehicleInfo(u32& luInfoIndex)
        {
            if (muShowtimeVehicleInfoCount < KU_MAX_SHOWTIME_TRAFFIC_VEHICLES)
            {
                luInfoIndex = muShowtimeVehicleInfoCount;
                ShowtimeVehicleInfo* lpInfo = &maShowtimeVehicleInfoList[luInfoIndex];
                return lpInfo;
            }
            return 0;
        }

        // @0x82727768 (273 insns). DWARF `void GenerateVehicleCrashedEvents(
        // OutputBuffer_PostPhysics*)` (BrnTrafficUnity.cpp:20156). One of PostPhysicsUpdate's
        // RUNNING tail legs. It does NOT shrink the array -- it walks the same records, hands
        // each one that still needs it to the CRASH MODULE as an AddCrashingTrafficEvent, and
        // clears its mbNeedsToBeSentToCrashModule flag (which is exactly what
        // GenerateCrashedVehicleEvents' "We forgot to tell the crash module about ..." assert
        // then checks).
        void GenerateVehicleCrashedEvents(BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x82745218, DWARF :1875. Body in BrnTrafficEntityModule_wT5_01.cpp.
        // THE ONLY WRITER of mfJunctionFUP, i.e. the only producer of the input
        // NeedToTakeActionAgainstJunctionFUP() reads -- which gates UpdateParams_TryAvoidCrashing
        // AND SpawnNewTraffic @0x82748A40. Called from PrePhysicsUpdate between
        // BuildPotentialCollisionList and GenerateDriverInputs (`bl 0x82745218` @0x8274C7B0,
        // r3 == this only).
        void UpdateJunctionFUP();

        // @0x8274E508, DWARF :1476. The per-decision-frame call set the console runs in
        // E_STATE_RUNNING. Body in _wT1_06.cpp, PARTIAL: the driving-traffic legs are named
        // gates, the parked ladder is real.
        void UpdateDecisionFrame(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                 BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x8274C1A8, DWARF :1479. The cheap frames between decision frames. Body in
        // _wT1_06.cpp, PARTIAL for the same reason.
        void UpdateTrailers(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                            BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);
        void UpdateTrailers_UpdatePurgatory();
        void UpdateTrailers_MoveToCab(u32 luTrailer);

        void UpdateNonDecisionFrame(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x8274B660 (.cpp 5833). The post-physics game-action dispatch: walks the input
        // buffer's game-action queue and fans out to sixteen per-action arms. Body in
        // _wT6_03.cpp, PARTIAL -- only action 23 (PREPARE_FOR_MODE) is reconstructed; the
        // other fifteen are named gates blocked on callees with no body here.
        void HandleExternalRequests(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                    BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x827480D8. The per-event arming handler, dispatched from HandleExternalRequests
        // @0x8274B660 on game action 23 (E_ACTION_PREPARE_FOR_MODE). ⭐ Sole non-debug writer
        // of mbPlayingShowtimeMode, and the writer of meGameMode, the swerve/killzone/
        // clear-traffic flags, mfGameModeDensityScale, miBigVehicleAmount, mfSpeedMultiplier
        // and the crash-slider block. THREE arguments (this / lpInput / lpPFMAction) -- the
        // prologue reads r3/r4/r5 only; Hex-Rays' a4/a5 are phantoms. Body in _wT6_02.cpp.
        void HandlePrepareForModeAction(
            const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
            const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPFMAction);

        // @0x82716280 -- an ARTIST EXPORT HOLE (no .json; read from the image with
        // tools/re/ppcdis.py off the `bl` at HandleExternalRequests+0x7E4). The game-action 39
        // (E_ACTION_STOP_MODE) handler: assert both pointers ("lpInput" :6955 / "lpStopModeAction"
        // :6956), latch mbNeedToKillAllZombies when the simulation is lockstep
        // (!mbAllowDivergentBehaviour), then ResetEventData() -- which is what puts
        // mfGameModeDensityScale / mfTrafficAmountScale back to mfBaseDensityScale and drops every
        // per-event flag when an event ends. Body in _wT6_03.cpp.
        void HandleStopModeAction(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                                  const BrnGameState::GameStateModuleIO::StopModeAction* lpStopModeAction);

        // @0x827206E8 / @0x827207E0. The two crash-module publishes PostPhysicsUpdate makes after the
        // RUNNING legs and after the TEARING_DOWN wipe: drain maRecentlyRemovedVehicles into
        // RemoveCrashedTrafficEvents and maRecentlyRecoveredSlammedTraffic into
        // RemoveSlammedTrafficEvents (skipping, while RUNNING, an alive vehicle that is still
        // crashing or sympathetically crashing). Bodies in _wT1_01.cpp.
        void GenerateRemovedVehicleEvents(BrnWorld::CrashIO::TrafficInputInterface* lpCrashInputInterface);
        void GenerateSlamRecoveryEvents(BrnWorld::CrashIO::TrafficInputInterface* lpCrashInputInterface);

        // The post-physics drain of the player-centred coarse sphere query
        // PostNearbyTrafficSceneQueryRequest posts: it fills the traffic->director and
        // traffic->sound output interfaces and is the SOLE producer of the two near-miss
        // collections below. Body in BrnTrafficEntityModule_wG_NearbyTrafficResults.cpp.
        void ProcessNearbyTrafficSceneQueryResults(
            const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
            BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput);

        // @0x827353E8, DWARF :1551. The jam relief valve UpdateNonDecisionFrame runs when
        // mbNeedToRunTrafficJamNuker is latched: collect each maximal run of consecutive
        // behaviour-5 params under 5 m/s and, when a run is longer than four, mark every third
        // of them SetShouldBeRemoved. Independent of the junction FUP score, so a junction
        // pinned below the 65 threshold cannot starve it. Body in _wT6_01.cpp.
        void NukeTrafficJams();

        // ---- the driving-traffic set. DECLARATIONS ONLY: every body belongs to a later
        //      cluster of this round. Each signature is the DecFIGS DWARF's, checked argument
        //      for argument against the X360 call site where one exists; the address on each
        //      line is its ARTIST entry point. `EXPORT HOLE` means the image has the function
        //      (a named call site proves it) but no per-function JSON.

        // generation
        void AddGenerator(u32 luHull, u32 luSection, f32* lpfTimeTillNextGeneration); // @0x82734B00
        f32  CalcTimeToNextGeneration(u32 luHull, u32 luSection);    // @0x82721B08
        f32  CalcModifiedDensity(u32 luVehiclesPerMinute) const;     // DWARF h:1560 (.cpp 8227); every ARTIST caller inlines it
        void GenerateNewVehicle(u32 luHull, u32 luSection, u32 luVehicleType, f32 lfParamAlong); // @0x82736528
        u32  TryAllocateParamId();                                   // @0x82723370
        void InsertParamIntoList(u32 luParam, u32 luHull, u32 luSection, f32 lfParamAlong); // @0x82725CB8
        void RemoveParamFromList(u32 luParam);                       // @0x82726340
        // @0x827261E8 (EXPORT HOLE -- UpdateParams_UpdateLinkedList @0x82739660 calls it
        // by name). DWARF BrnTrafficEntityModule.cpp:12824.
        void SwapParamsInList(u32 luParamA, u32 luParamB);

        // per-decision-frame param simulation
        // @0x82744A80 (DWARF :1626). lpInput is forwarded to UpdateParams_BuildListOfCrashingThings:
        // `mr r29, r4` @0x82744A94, `mr r5, r29` @0x82744C20, `bl ..._BuildListOfCrashingThings`
        // @0x82744C6C -- and that callee asserts r5 non-null against the string "lpInput".
        void UpdateParams(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput);
        void UpdateParams_UpdateDead();                              // @0x827369A8
        void UpdateParams_UpdatePurgatoryList();                     // @0x827244E0
        void UpdateParams_UpdatePlan(u32 luParam, u32 luSectionIndex); // @0x82737CE8
        void UpdateParams_UpdateBehaviour(u32 luParam);              // @0x82716C90
        void UpdateParams_PrecalcBehaviourParams(u32 luParam,
                                                 const Section* lpSection,
                                                 const Hull* lpHull,
                                                 Vector4 lConeA,
                                                 Vector4 lConeB,
                                                 Vector4 lConeC);    // @0x82717C48
        void UpdateParams_CalcDesiredSpeed(u32 luParam,
                                           const Section* lpSection,
                                           const Hull* lpHull,
                                           const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lrAvoidSet); // @0x82717928
        f32  UpdateParams_CalcAcceleration(u32 luParam,
                                           const Param* lpParam,
                                           const Section* lpSection,
                                           const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lVehicles_Alive_And_Physical) const; // @0x827172B8
        void UpdateParams_IncrementParam(u32 luParam,
                                         const Hull** lpapHull,
                                         const Section** lpapSection); // @0x82738C80
        void UpdateParams_HandleLaneChanges(u32 luParam,
                                            const Hull* lpHull,
                                            const Section** lpapSection); // @0x82725880
        void UpdateParams_UpdateLinkedList();                        // @0x82739660
        // @0x82743FE8 (ARTIST EXPORT HOLE; DWARF :1635, BrnTrafficUnity.cpp:18355, .cpp 9770).
        // The non-decision-frame param time-slicer: it is what advances muLastParamCalculated.
        void UpdateParams_DoTimeSlicedLogic(
            u32 luBeginParam,
            u32 luEndParam,
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                lpActiveRaceCarInterface);
        void UpdateParams_UpdateNeighbours(Param* lpParam,
                                           const Section* lpSection,
                                           const Hull* lpHull);      // @0x82708AC8
        void UpdateParams_TryToReinsertParam(u32 luParam);           // @0x827247F0
        void UpdateParam_CheckIfNeedToSlow(u32 luParam,
                                           const Hull* lpHull,
                                           u32 luSectionIndex,
                                           const Section* lpSection,
                                           const CgsContainers::Array<PhysicalVehicleInfo,
                                                         KU_MAX_PHYSICAL_VEHICLES_TO_CACHE>* lpaPhysicalVehicles); // @0x82738468
        // UpdateParam_CheckIfNeedToSlow's start-grid replacement for its race-car cone scan: the nearest
        // grid slot ahead of the param stands in for a race car. The five outputs are left untouched
        // when no slot is ahead. Body in BrnTrafficEntityModule_wW_01.cpp.
        void CalcRaceCarOnStartGridFuzzyScores(u32 luParam,
                                               VecFloat& lfRCDistance,
                                               VecFloat& lfRCHeight,
                                               VecFloat& lfRCClosingSpeed,
                                               VecFloat& lfRCLanePos,
                                               VecFloat& lfRCSpeedInOurLane) const;
        void UpdateParam_CheckIfInsideParamInFront(u32 luParam);     // @0x82717A70
        bool DoesParamNeedToStopForStopline(u32 luParam,
                                            u32 luSectionIndex,
                                            const Section* lpSection,
                                            const Hull* lpHull,
                                            f32* lpfOutStopDist) const; // @0x827249F8
        void EatParamsNextPlan(u32 luParam);                         // @0x827087D0
        u32  FindNextParam(u32 luParam, u32 luSectionIndex, f32 lfParamAlong) const; // @0x82723A48
        u32  FindNextParamRelative(u32 luParam, f32 lfParamAlong) const; // @0x82708400
        u32  FindNearestParamInFront(u32 luParam, f32 lfDistanceLimit, f32* lpfOutDistance) const; // @0x82725060
        u32  FindFirstParamAfterPos(u32 luHull, u32 luSection, f32 lfDistanceFromEndOfLane,
                                    f32* lpfOutParamDistFromEndOfLane) const;    // @0x82723B80
        void UpdatePressure_Reset();                                 // @0x8272BB88
        void Pressure_PickSplitToTake(const Section* lpSection,
                                      u8* lpuOutSplit,
                                      u16* lpuOutHull,
                                      u8* lpuOutSection) const;      // @0x8272BC68
        void KillParam(u32 luParam);                                 // @0x82721FB8
        void KillAllZombies();                                       // @0x82734DF8
        void KillOutOfAreaTraffic(ActiveHullSet* lpActiveHulls);     // @0x82734C78

        // crash surface -- GATED, declared so the two consumers above link.
        void UpdateParams_BuildListOfCrashingThings(
                CgsContainers::Array<CrashingThingData, 168u>* lpaOut,
                const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                const CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS>& lrAvoidSet); // @0x82737270
        void UpdateParams_TryAvoidCrashing(u32 luParam,
                                           const CgsContainers::Array<CrashingThingData, 168u>* lpaCrashingThings); // @0x82716948
        void UpdateParams_TryStartSympatheticCrashing(u32 luParam,
                                                      const CgsContainers::Array<CrashingThingData, 168u>* lpaCrashingThings); // @0x827165D8

        // vehicle creation + the kinematic move
        u32 TryAllocateTrailerId(); // @0x827234B0
        void UpdateVehicles_CreateNewVehicles(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput); // @0x8273A308
        void UpdateVehicles(const BrnTrafficIO::InputBuffer_PostPhysics* lpInput,
                            BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput); // @0x82744F58
        // @0x827185D0 (EXPORT HOLE -- UpdateVehicles calls it by name). DWARF :1716 spells the
        // parameter InputBuffer_PreScene::ActiveRaceCarOutputInterface, which is a typedef for
        // the type below; spelled through the real type because the IO buffers are only
        // forward-declared here.
        void CacheRaceCarState(
                const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                    lpRaceCars);
        // DWARF BrnTrafficEntityModule.h, cpp:13266. ARTIST never calls it, so its linker drops the body.
        void UpdatePlayerIdle(
                const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                    lpActiveRaceCarInterface);

        // scene presence
        void GenerateSceneUpdateEvents(BrnTrafficIO::OutputBuffer_PostPhysics* lpOutput); // @0x8273B568
        // @0x82739CD8 (EXPORT HOLE -- UpdateNonDecisionFrame @0x8274C1A8 calls it by name).
        void UpdateLerpedParamTransforms();

        // DWARF :1596, .cpp 9097. ARTIST inlines it (SpawnNewTraffic 0x82748D48..0x82748D60).
        u32 FindFirstParamOnSection(u32 luHull, u32 luSection) const;

        // @0x8272FA30, DWARF :1317. Per-vehicle scene registration: it turns an alive traffic
        // vehicle into an entity the scene manager can hand to the renderer. Body in
        // BrnTrafficEntityModule_wT1_05.cpp; its only caller is PreSceneUpdate's
        // E_STATE_RUNNING arm.
        void CreateNewVehicleEntities(BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // =====================================================================================
        // WAVE 4 -- THE COLLISION half of the scene registration, and the overlap-pair half of
        // the promotion chain. Bodies in BrnTrafficEntityModule_wT4_01.cpp / _wT4_02.cpp.
        // =====================================================================================

        // @0x827302C8 (~1030 insns). PreSceneUpdate's E_STATE_RUNNING leg, immediately after
        // CreateNewVehicleEntities. Prologue r3 this, r4 lpInput, r5 lpOutput; asserts
        // "lpInput != NULL" / "lpOutput != NULL" at .cpp 4807/4808. It is the ONLY producer of
        // mVehicleSoaData.mCollidableVehicles and the only caller of AddVolumeInstance /
        // AddForCollision for a traffic vehicle -- without it traffic has no broad-phase
        // presence at all.
        void UpdateCollidableVehicles(const BrnTrafficIO::InputBuffer_PreScene* lpInput,
                                      BrnTrafficIO::OutputBuffer_PreScene* lpOutput);

        // @0x8274B378 (78 insns). PrePhysicsUpdate's E_STATE_RUNNING else-arm, first leg.
        // Asserts .cpp 5550/5551/5552. Walks the scene's RAW overlap-pair list and promotes
        // every traffic half that is not already physical.
        void BuildPotentialCollisionList(const BrnTrafficIO::InputBuffer_PrePhysics* lpInput,
                                         BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                         TotalTrafficBitArray* lpCreatedBodies);

        // @0x82747F58 (~120 insns). BuildPotentialCollisionList's per-half worker.
        // lu64HalfVolumeInstanceId is the console's r5 -- the WHOLE 64-bit OutOverlapPair id
        // whose high dword luHalfEntityWord already is. The body never reads it (r5 is not even
        // saved in the prologue); it is kept so the argument list matches the console's and a
        // later reader is not left wondering which of the six arguments went missing.
        void HandleHalfPotentialContact(CgsSceneManager::EntityId lVehicleEntity,
                                        CgsSceneManager::VolumeInstanceId lVehicleVolumeId,
                                        CgsSceneManager::EntityId lOtherEntity,
                                        BrnTrafficIO::OutputBuffer_PrePhysics* lpOutput,
                                        TotalTrafficBitArray* lpCreatedBodies);

        static void _AssertLayout();

        // Logger::HashState snapshots the module's pools, free lists and active hulls by
        // direct member read (every read in its body is an inlined member load).
        friend struct Logger;
        // The traffic debug overlay reads the module's hull lists directly (DrawPressure).
        friend class DebugComponent;

    private:
        // MEMBERS in DWARF/ship order. Every `:NNN` is the DWARF's source line.
        // No member is placed by an X360 byte offset; the offsets noted are attestation only.

        BrnTrafficIO::TrafficToRaceCarInterface_PreScene::NearMissTrafficCollection
                              mNearMissTrafficCollection;        // :599
        BrnTrafficIO::TrafficToRaceCarInterface_PreScene::NearMissRaceCarCollection
                              mNearMissRaceCarCollection;        // :600

        EPrepareStage         mePrepareStage;                    // :602  (X360 +0x2F0)
        EReleaseStage         meReleaseStage;                    // :603  (+0x2F4)
        EResourceAcquireStage meResourceStage;                   // :604  (+0x2F8)
        EEmptyTrafficPoolState meEmptyTrafficPoolState;          // :605  (+0x2FC)

        EState                meState;                           // :607  (+0x300)
        EStartingUpState      meStartingUpState;                 // :608  (+0x304)
        ERunningState         meRunningState;                    // :609  (+0x308)
        ERunningState         meRunningStateToUseAfterStartup;   // :610  (+0x30C)
        ETearingDownState     meTearingDownState;                // :611  (+0x310)

        TrafficReceiverQueue  mReceiverQueue;                    // :613  (+0x314)

        CgsNumeric::Random    mRand;                             // :615
        CgsNumeric::Random    mEffectRand;                       // :616

        TrafficJobStub        maJobs[KU_MAX_JOBS];                // :619
        u32                   muNumUpdateVehiclesJobs;           // :620

        // ---- the vehicle pools: three pools in one array (X360-attested). Standard is
        // elements [0, KU_MAX_STANDARD_TRAFFIC), static (parked) is
        // [KU_STATIC_TRAFFIC_OFFSET, +KU_MAX_STATIC_TRAFFIC), and the single trailer slot is
        // KU_TRAILER_TRAFFIC_OFFSET. The console accessors differ only by base element index
        // (85 / 485 / 684 at a 128-byte stride), which is 400 / 199 / 1 apart exactly.
        // ARTIST 0x82707A7C anchors this 128-byte-aligned pool at +0x2A80.
        CGS_ALIGN(128) Vehicle maVehicles[KU_MAX_TOTAL_TRAFFIC];  // :631
        VehicleAxles          maVehicleAxles[KU_MAX_TOTAL_TRAFFIC]; // :632
        Matrix44Affine        maVehicleTransforms[KU_MAX_TOTAL_TRAFFIC]; // :633
        CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC>
                              mVehiclesAddedToCrashModule;       // :634
        VehicleSoaData        mVehicleSoaData;                   // :635

        // ARTIST 0x82707DD8/0x82707DE4 anchors the pool at +0x28580.
        CGS_ALIGN(128) Param maParams[KU_MAX_PARAMS];           // :637
        // Console bases close with zero slack across all four pool arrays: maParams +165248
        // (GetParam @0x82707630), maParamNeedToSlowData +216448 == 165248 + 400*128
        // (GetParamNeedToSlowData @0x827077D0), maParamListNodes +222848 == 216448 + 400*16
        // (Reset @0x8272CDA0 Constructs 400 of them from there at an 8-byte stride), and
        // maParamTransforms +226048 == 222848 + 400*8 (the base UpdateVehicles @0x82744F58
        // passes as mpaParamTransforms).
        ParamNeedToSlowData   maParamNeedToSlowData[KU_MAX_PARAMS]; // :638
        ParamListNode         maParamListNodes[KU_MAX_PARAMS];   // :639
        ParamTransform        maParamTransforms[KU_MAX_PARAMS];  // :640
        ParamSoaData          mParamSoaData;                     // :641
        CgsContainers::Array<u16, 1u>      mParamsToReinsert;                 // :642

        CgsContainers::Array<PurgatoryInfo, KU_MAX_PARAMS>  maPurgatoryList;  // :644
        CgsContainers::Stack<u16, KU_MAX_PARAMS> mFreeParams;    // :645

        StaticTrafficParam    maStaticTrafficParams[KU_MAX_STATIC_TRAFFIC];     // :648
        CgsContainers::Array<PurgatoryInfo, KU_MAX_STATIC_TRAFFIC> mStaticParamPurgatoryList;// :649
        CgsContainers::Stack<u8, KU_MAX_STATIC_TRAFFIC> mFreeStaticParamStack;  // :650

        CgsContainers::Array<PurgatoryInfo, KU_MAX_TRAILER_TRAFFIC> mTrailerPurgatoryList;   // :653
        CgsContainers::Stack<u16, KU_MAX_TRAILER_TRAFFIC> mFreeTrailerStack;    // :654

        CgsContainers::Set<u16, KU_MAX_ACTIVE_HULLS> mActiveHulls;                // :656
        CgsContainers::Set<u16, KU_MAX_ACTIVE_HULLS> mActiveHullsForLocalPlayer;  // :657
        u8                    mauHullRuntimeDataIndices[KU_MAX_HULLS]; // :658
        // X360 attestation for this run: GetHullRuntimeSafe @0x8271DA70 and GetHullRuntime
        // @0x8271D9D0 both read mauHullRuntimeDataIndices[luHull] at +256816 and index the
        // record array at +257216 with a 1176-byte stride (sizeof(HullRuntime) == 0x498);
        // Reset @0x8272CDA0 Constructs 72 of them from +257216 and clears mUsedHullRuntimeData's
        // two 64-bit fields at +341888/+341896. 257216 + 72*1176 == 341888, so nothing hides
        // between the array and the bit array.
        HullRuntime           maHullRuntimeData[KU_MAX_ACTIVE_HULLS];      // :659
        CgsContainers::BitArray<KU_MAX_ACTIVE_HULLS> mUsedHullRuntimeData; // :660
        TrafficLightManager   mTrafficLightManager;                 // :661  (X360 +0x53790)

        CgsContainers::Array<u16, KU_MAX_ACTIVE_HULLS> mHullsToAddTriggersFor;    // :663
        CgsContainers::Array<u16, KU_MAX_ACTIVE_HULLS> mHullsToRemoveTriggersFor; // :664

        CgsContainers::Array<HullChangeInfo, KU_MAX_HULL_CHANGES> maPredictedHullChanges; // :666
        CgsContainers::Array<u16, KU_MAX_ACTIVE_HULLS_PER_RACECAR>
                              maaRaceCarHulls[E_ACTIVE_RACE_CAR_INDEX_COUNT];      // :667
        u16                   mau16HullsToActivateAfterReset[E_ACTIVE_RACE_CAR_INDEX_COUNT]; // :668
        u16                   muCurrentlyPredictedHull;             // :669
        bool                  mbNeedToBroadcastHullChange;          // :670
        bool                  mbActivateOnlineHullsAfterReset;      // :671
        HullChangeInfo        mHullChangeToBroadcast;               // :672

        GeneratorAddress      maGenerators[KU_MAX_GENERATORS];              // :674
        f32                   mafTimesTillNextGeneration[KU_MAX_GENERATORS];// :675
        u32                   muNumGenerators;                              // :676

        // Extent 160 on all six: the literal the DWARF prints (Array<...,160u>) and the
        // capacity the committed Array_TrafficCrashInfo_160.cpp instantiation carries. It stays
        // a literal, not KU_MAX_NEW_CRASHED_VEHICLES / KU_MAX_NEW_REMOVED_VEHICLES (both 25),
        // which are the per-frame budgets the producers check, not the array extents.
        // PARKED: nothing names the constant that spells 160. Find it, do not invent one.
        CgsContainers::Array<TrafficCrashInfo, 160u> maNewCrashedVehicles;        // :678
        CgsContainers::Array<TrafficCrashInfo, 160u> maEmergencyCrashingVehicles; // :679
        CgsContainers::Array<u16, 160u> maNewCrashedNetworkVehicles;              // :680
        CgsContainers::Array<u16, 160u> maRecentlyRemovedVehicles;                // :681
        CgsContainers::Array<u16, 160u> maNewRemovedVehicles;                     // :682
        CgsContainers::Array<u16, 160u> maRecentlyRecoveredSlammedTraffic;        // :683

        TrafficPhysicsInfo    maTrafficPhysicsInfoList[KU_MAX_PHYSICAL_TRAFFIC_VEHICLES]; // :685
        CgsContainers::BitArray<KU_MAX_PHYSICAL_TRAFFIC_VEHICLES>
                              maTrafficPhysicsInfoListBits;                 // :686

        VecFloat              mfTrafficSimRadius;                   // :688
        u32                   muMaxVehiclesToRender;                // :689
        f32                   mfRenderCullDistanceSq;               // :690
        bool                  mbInOfflineCarSelect;                 // :691

        Vector3               mLocalPlayerPosition;                 // :693
        Vector3               mLocalPlayerDirection;                // :694
        EActiveRaceCarIndex   meLocalPlayerIndex;                   // :695

        u8                    muFramesSinceDecision;                // :697
        bool                  mbDecisionFrame;                      // :698
        f32                   mfSimTimeSinceLastDecision;           // :699
        f32                   mfSimTimeStep;                        // :700
        f32                   mfSimTimeStepMultiplier;              // :701

        bool                  mbNeedToRunTrafficJamNuker;           // :703

        f32                   mfTrafficLightChangeBackDelay;        // :705
        VecFloat              mfSimTimeStepVec;                     // :706

        // Filled once per UpdateVehicles @0x82744F58 by CacheRaceCarState @0x827185D0, then
        // handed to the vehicle job by const pointer (UpdateVehiclesJobParams).
        // ARTIST 0x827E49F4 anchors the 128-byte-aligned race-car state at +0x71480.
        CGS_ALIGN(128) RaceCarStateData mRaceCarState;                     // :708

        Vector3               maEventGridStartPositions[E_ACTIVE_RACE_CAR_INDEX_COUNT]; // :710
        u8                    muNumberOfParticipantsInCurrentEvent;              // :711

        // :713 -- DWARF type BrnTraffic::LightTriggerId (SharedClasses/Traffic/BrnTrafficLightTrigger.h:55).
        LightTriggerId        mTrafficLightTriggerId;               // :713
        // :714 -- DWARF type BrnGameState::GameStateModuleIO::EGameModeType, stored as its
        // underlying 32-bit value so this header stays out of the GameState IO include graph.
        // FLAG: same-width retype.
        s32                   meGameMode;                           // :714
        bool                  mbIsOnlineGameMode;                   // :715
        bool                  mbPlayingShowtimeMode;                // :716 (X360 +0x717DD)
        bool                  mbGameModeAllowsSwerving;             // :717
        bool                  mbHardcoreSwerveForMode;              // :718
        bool                  mbGameModeAllowsKillzones;            // :719
        bool                  mbAtStartLineSoProtectRaceCarsFromTraffic; // :720
        bool                  mbEnsureTrafficLightDelay;            // :721
        bool                  mbGameModeClearsTraffic;              // :722
        bool                  mbNeedToSetUpLightsForEventStart;     // :723
        bool                  mbPlayerIsPowerParking;               // :724
        bool                  mbShowtimePlayerOnGround;             // :725
        bool                  mbAllowDivergentBehaviour;            // :726 (X360 +0x717E7)

        // DecFIGS NetworkPlayerID is the 32-bit network player handle. ARTIST's
        // +0x717E7 flag and +0x71840 resource pointer bracket these fields.
        CgsNetwork::NetworkPlayerID maGameModeNetworkPlayerID[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        CgsNetwork::NetworkPlayerID mNetworkLocalPlayerID;

        bool                  mbAllVehiclesDead;                    // :731
        u8                    muNumFramesBeforeStateChange;         // :732
        bool                  mbWaitingForStreaming;                // :733
        bool                  mbNeedToKillAllZombies;               // :734

        f32                   mfBaseDensityScale;                   // :736

        f32                   mfGameModeDensityScale;               // :738
        f32                   mfGameModeLargeVehicleProbability;    // :739
        f32                   mfTrafficAmountScale;                 // :740
        s32                   miBigVehicleAmount;                   // :741
        f32                   mfShowtimeTrafficDensityScale;        // :742

        f32                   mfTimeSincePlayerHullChange;          // :744
        f32                   mfTimeSincePlayerWasDrivingQuickly;   // :745
        u32                   muLastParamCalculated;                // :746
        u16                   muPreviousPlayerHull;                 // :747
        f32                   mfTimeSinceLastShowtimeSpawn;         // :748

        u16                   muNumTrafficInsertionsThisFrame;      // :750

        CgsResource::ResourcePtr<TrafficData> mpData;               // :752 (X360 +0x71840)
        Fuzzy::FuzzyBehaviourLogic mFuzzyBehaviours;                     // :753

        u16                   muUpdateCount;                        // :755

        // DWARF :757 mbInReplay is not in this build: 0x71B32 is PS3's :758 (PreSceneUpdate PS3 lines 2226 / 2230 store it),
        // and mbReplayPlayback below carries the replay flag.
        bool                  mbAllowTrafficDeformationSkinning;    // :758 (X360 +0x71B32)

        CgsContainers::Array<CollidableVehicleInfo4, KU_MAX_COLLIDABLE_CACHED_TRAFFIC_ARRAY>
                              mCachedCollidableList;                // :760
        Vector2               maFeelerCosSin[KI_TRAFFIC_AVOIDANCE_FEELERS_CALC_COUNT]; // :761

        f32                   mfCrashSliderCrashScore;              // :763
        f32                   mfCrashSliderCrashScoreDecay;         // :764
        f32                   mfCrashSliderCrashScoreFactor;        // :765
        f32                   mfCrashSliderFinalValue;              // :766

        ShowtimeVehicleInfo   maShowtimeVehicleInfoList[KU_MAX_SHOWTIME_TRAFFIC_VEHICLES]; // :768
        u32                   muShowtimeVehicleInfoCount;           // :769
        Vector3               mShowtimePlayerLandingPos2D;          // :770
        Vector3               mShowtimePlayerGroundPos;             // :771
        f32                   mfShowtimeTimer;                      // :772
        f32                   mfShowtimeTimeNextCrashSpike;         // :773
        f32                   mfShowtimeTimeLastCrashSpike;         // :774
        f32                   mfShowtimeMisBounceTimer;             // :775

        BrnReplays::TrafficEntitySerialiser mTrafficEntitySerialiser; // ARTIST +0x724C0
        bool mbReplayPlayback;        // ARTIST +0x72520; name inferred from playback reads
        bool mbReplayAssetsReady;     // ARTIST +0x72521; name inferred from asset-load test

        f32                   mfPlayerIdleTime;                     // :778

        CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC> mVehiclesToUpdateCollidables;  // :780
        CgsContainers::FastBitArray<KU_MAX_TOTAL_TRAFFIC> mVehiclesAvoidableLastFrame;   // :781

        Vector3               mAveragePhysicalCentre;               // :784
        f32                   mfJunctionFUP;                        // :785 (X360 +0x725E0)
        f32                   mfJunctionFUP_TimeTillNextPhysicalKill; // :786

        bool                  mbTrafficIsHidden;                    // :789

        bool                  mbDontCreateVehiclesNearAnyPlayers;       // :791
        bool                  mbDontCreateStaticVehiclesNearAnyPlayers; // :792

        bool                  mbInPictureParadise;                  // :794

        bool                  mbHullSyncDivergence;                 // :796

        // :799-:821 -- per-object copies of the vectorised tuning constants. Both builds make
        // them members, not file-scope constants, so the debug tools can retune them live.
        // Construct @0x82740220 seeds the values.
        VecFloat              KF_TWO_PI;                                  // :799
        VecFloat              KF_MAX_FLOAT;                               // :800
        VecFloat              KF_APPROX_LANE_WIDTH;                       // :801
        VecFloat              KF_MAX_DIST_ACROSS_LANE;                    // :802
        VecFloat              KF_VEHICLE_STOPLINE_SIDE_SPACE;             // :803
        VecFloat              KF_VEHICLE_STOPLINE_SIDE_VARIATION;         // :804
        VecFloat              KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE;       // :805
        Vector4               kfVehicle_OptimalDistFromTarget_SpeedBalanceFactor_DirectionDampingFactor_MinDistToMove; // :806
        VecFloat              KF_VEHICLE_MAX_STEERING_DELTA;              // :807
        VecFloat              KF_VEHICLE_SIN_MAX_STEERING_ANGLE;          // :808
        VecFloat              KF_VEHICLE_RECIP_ROLL_SPEED_MIN;            // :809
        VecFloat              KF_VEHICLE_ROLL_FACTOR;                     // :810
        VecFloat              KF_VEHICLE_PITCH_RECIP_MAX_DECEL;           // :811
        VecFloat              KF_VEHICLE_PITCH_DAMPING_FACTOR;            // :812
        VecFloat              KF_VEHICLE_PITCH_SCALE;                     // :813
        Vector4               kfParamSympatheticCone_CosAngle_Length_RecipYScale_W;         // :814
        Vector4               kfParamSympatheticConeShowTime_CosAngle_Length_RecipYScale_W; // :815
        VecFloat              mfVehicleRollFilterTime;                    // :816
        TweakValues           mTweakValues;                               // :817
        Vector4               kfVehicle_AvoidancePassingFactor_Constants;                   // :818
        Vector4               kfVehicle_AvoidanceCone_CosAngle_Length_RecipYScale_W;        // :819
        Vector4               kfVehicle_Avoidance_Constants;                                // :820
        Vector4               kfParamAvoidCrashCone_CosAngle_Length_RecipYScale_W;          // :821

        DebugComponent*       mpDebugComponent;                     // :834
        Logger*               mpLogger;                             // :836

        bool                  mbDEBUGStopTrafficMoving;             // :842
        // :843 -- DWARF type BrnTraffic::AirRams::AirRamType. Its home
        // (BrnTrafficDebugComponent.h) includes this header, so including it back is a cycle.
        // Stored as the enum's underlying 32-bit value.
        // FLAG: same-width retype if the enum ever moves to a leaf header.
        s32                   meDEBUGAirRamToFire;                  // :843
        s32                   miDEBUGOverrideVehicleToSpawn;        // :844
        s32                   miDEBUGOverBudgetness;                // :845
        bool                  mbDEBUGDontRenderMeshes;              // :846
        bool                  mbDEBUGAllowAnarchy;                  // :847
        f32                   mfDEBUGDistanceForAnarchy;            // :848
        f32                   mfDEBUGTrafficLightTimeMultiplier;    // :849
        bool                  mbDEBUGEnableKillzones;               // :850
        s32                   miDEBUGFlowtypeOverride;              // :851

        CgsContainers::Array<FiredKillZoneInfo, 8u> mDEBUGRecentlyFiredKillZones; // :853

        // This four-bool run is pinned by the fuzzy-logic allocation either side of it: Prepare
        // @0x8274A578 stores the 2560-byte block to +469100 and 0 to +469104, so the
        // pointer/count pair is 469100/469104 and :865/:866 follow at 469108/469109 (0x72875 is
        // the byte NeedToTakeActionAgainstJunctionFUP @0x82707FD0 and UpdateJunctionFUP
        // @0x82745218 read). The four bools fill 469096..469099 below the pointer, the middle
        // one anchored by CalculateAndSetSteeringUsingAvoidance @0x8273D258 reading 0x72869.
        bool                  mbDEBUGEnablePressureSystem;          // :855 (X360 +0x72868)
        bool                  mbDEBUGEnableAvoidance;               // :856 (X360 +0x72869)

        bool                  mbDEBUGTestSympCrash;                 // :858 (X360 +0x7286A)

        bool                  mbDEBUGRenderContacts;                // :860 (X360 +0x7286B)

        DEBUG_VehicleFuzzyLogic* mpaDEBUGVehicleFuzzyLogic;         // :862 (X360 +0x7286C; Prepare stage 4 allocs 40*64)
        u32                   muDEBUGVehicleFuzzyLogicCount;        // :863 (X360 +0x72870)

        bool                  mbDEBUGShowtimeStuff;                 // :865 (X360 +0x72874)
        bool                  mbDEBUGOverrideJunctionFUP;           // :866 (X360 +0x72875)

        bool                  mbDEBUGFakeShowtime;                  // :868 (X360 +0x72876)

        bool                  mbDEBUGPickVehicleFromCamera;         // :870
        u32                   muDEBUGPickedVehicle;                 // :871

        bool                  mbDEBUGPick_StopVehicle;              // :873
        bool                  mbDEBUGPick_DontStopForPickedVehicle; // :874

        bool                  mbDEBUGTurnTrafficOff;                // :877

        f32                   mfSpeedMultiplier;                    // :879

        // :881. X360 +0x72890; the position lane the proximity culls and the job split read
        // at +0x728C0 is this camera's transform Pos row (+0x30). Written by
        // GenerateDispatchLists @0x8273B280 (Camera::operator= @0x8273B2C8).
        BrnDirector::Camera::Camera mCameraLastFrame;                // :881

        // ARTIST +0x729F0: the "Running Worst Case" checkbox, followed immediately by
        // the monitor handles. DecFIGS :883 names this byte mbDEBUGWorstCase; its
        // avoidance debug members at :886..:891 are not attested in this X360 interval.
        bool                  mbDEBUGWorstCase;

        s32                   miPerfMon_PreSceneUpdate;             // :896
        s32                   miPerfMon_PostSceneUpdate;            // :897
        s32                   miPerfMon_PrePhysicsUpdate;           // :898 (X360 +0x729FC)
        s32                   miPerfMon_Driving;                    // :899
        s32                   miPerfMon_PostPhysicsUpdate;          // :900
        s32                   miPerfMon_PostPhysicsUpdate_Pre0;     // :901
        s32                   miPerfMon_PostPhysicsUpdate_Pre1;     // :902
        s32                   miPerfMon_ProcessDeformation;         // :903
        s32                   miPerfMon_UpdateParam;                // :904
        s32                   miPerfMon_UpdateParam_IncParam;       // :905
        s32                   miPerfMon_UpdateParam_CalcSpeed;      // :906
        s32                   miPerfMon_UpdateParamNonDecision;     // :907
        s32                   miPerfMon_UpdateVehicle;              // :908
        s32                   miPerfMon_PostPhysicsUpdate_Post0;    // :909
        s32                   miPerfMon_PostPhysicsUpdate_Post1;    // :910
        s32                   miPerfMon_RenderCoronas_ActiveHulls;  // :911
        s32                   miPerfMon_RenderCoronas_InactiveHulls;// :912
        s32                   miPerfMon_RenderCoronas_Vehicles;     // :913
        s32                   miPerfMon_UpdateCollidableVehicles;   // :914
        s32                   miPerfMon_UpdateDecision_Part0;       // :915
        s32                   miPerfMon_UpdateDecision_Part1;       // :916

        bool                  mbDEBUGRenderSpecialPerfmons;         // :923

        CgsDev::PerfMonCpuMonitorData mPostPhysPerfmonData_Decision;    // :925
        CgsDev::PerfMonCpuMonitorData mParamPerfmonData_Decision;       // :926
        CgsDev::PerfMonCpuMonitorData mVehiclePerfmonData_Decision;     // :927

        CgsDev::PerfMonCpuMonitorData mPostPhysPerfmonData_NonDecision; // :929
        CgsDev::PerfMonCpuMonitorData mParamPerfmonData_NonDecision;    // :930
        CgsDev::PerfMonCpuMonitorData mVehiclePerfmonData_NonDecision;  // :931

        bool                  mbNetworkHasDetectedDivergence;       // :935

        TrafficCarStreamer    mStreamer;                            // :938
        CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>
                              maTrafficVehiclePhysicsSpecs[KU_MAX_VEHICLE_ASSETS];  // :939
        // X360-ATTESTED BASE: Prepare stage 3 walks &maVehicleTypeRuntime[i].mBBoxHalfSize
        // from this+0x76390 with a 128-byte stride, bounded by mpData->muNumVehicleTypes.
        VehicleTypeRuntime    maVehicleTypeRuntime[KU_MAX_VEHICLE_TYPES];           // :940
        s32                   miResourceRequestCount;               // :941

        const BrnResource::VehicleList* mpVehicleList;              // :943 (see the note
                                                                    //  by the forward decls)
        // X360-ATTESTED: Prepare stage 4 seeds eight 136-byte records from this+0x79388.
        StoredAITrafficData   maStoredAITrafficData[E_ACTIVE_RACE_CAR_INDEX_COUNT];       // :944

    };

    // ---- The pool accessors, header-inline as in the original. ARTIST inlines them at their
    //      call sites and also emits out-of-line copies; every copy carries the header line of
    //      its assert (the DecFIGS DWARF definition lines sit 75-79 lines later in the PS3 header:
    //      GetParam :2425 -> ARTIST h:2350, GetVehicle :2534 -> h:2459, ...).
    inline bool TrafficEntityModule::IsDecisionFrame()
    {
        // ARTIST 0x827074FC branches to the starting-up `return true` placed last.
        if (meState != E_STATE_STARTING_UP)
        {
            CGS_ASSERT_AT(meState == E_STATE_RUNNING, "meState == E_STATE_RUNNING", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2113);
            return mbDecisionFrame;
        }

        return true;
    }

    // @ 0x82707560 -- meState @ +0x300 must be E_STATE_RUNNING; returns
    // meRunningState @ +0x308 == E_RUNNINGSTATE_PAUSED (1).
    inline bool TrafficEntityModule::IsPaused()
    {
        CGS_ASSERT_AT(meState == E_STATE_RUNNING,
            "meState == E_STATE_RUNNING", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2132 /* ARTIST 0x82707588 */);

        return meRunningState == E_RUNNINGSTATE_PAUSED;
    }

    // DWARF h:2227 (assert line 2229): header-inline. ARTIST keeps one out-of-line copy (0x8271D8B0) and inlines it with its
    // assert (li r5, 0x8B5) in the debug component's hull loops (DrawSegments 0x827586F8.., DrawParamTrails 0x8275A490..0x8275A4D0).
    inline const Hull* TrafficEntityModule::GetHull(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < mpData->muNumHulls, "luIndex < (mpData->muNumHulls)",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2229);
        return mpData->mpapHulls[luIndex];
    }

    inline HullRuntime* TrafficEntityModule::GetHullRuntime(u32 luHull)
    {
        CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2246);

        const u8 luHullRuntime = mauHullRuntimeDataIndices[luHull];
        CGS_ASSERT_AT(luHullRuntime != KU_INVALID_HULL_RUNTIME, "luHullRuntime != KU_INVALID_HULL_RUNTIME",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2249);

        return &maHullRuntimeData[luHullRuntime];
    }

    // The const overloads (DWARF :2270 / :2274). Same lookup.
    inline const HullRuntime* TrafficEntityModule::GetHullRuntime(u32 luHull) const
    {
        CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2267);

        const u8 luHullRuntime = mauHullRuntimeDataIndices[luHull];
        CGS_ASSERT_AT(luHullRuntime != KU_INVALID_HULL_RUNTIME, "luHullRuntime != KU_INVALID_HULL_RUNTIME",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2270);

        return &maHullRuntimeData[luHullRuntime];
    }

    inline HullRuntime* TrafficEntityModule::GetHullRuntimeSafe(u32 luHull)
    {
        CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2288);

        const u32 luHullRuntime = mauHullRuntimeDataIndices[luHull];
        if (luHullRuntime == KU_INVALID_HULL_RUNTIME)
        {
            return 0;
        }
        return &maHullRuntimeData[luHullRuntime];
    }

    // DWARF :2274 (assert line 2313): header-inline, ARTIST expands it in Pressure_PickSplitToTake (0x8272BE7C..0x8272BECC).
    // An unallocated slot yields NULL.
    inline const HullRuntime* TrafficEntityModule::GetHullRuntimeSafe(u32 luHull) const
    {
        CGS_ASSERT_AT(luHull < mpData->muNumHulls, "luHull < (mpData->muNumHulls)",
            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2313);

        const u32 luHullRuntime = mauHullRuntimeDataIndices[luHull];
        if (luHullRuntime == KU_INVALID_HULL_RUNTIME)
            return 0;

        return &maHullRuntimeData[luHullRuntime];
    }

    inline Param* TrafficEntityModule::GetParam(u32 luParam)                         // @0x82707630
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2350);
        return &maParams[luParam];
    }

    inline const Param* TrafficEntityModule::GetParam(u32 luParam) const             // sub_82707698
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2365);
        return &maParams[luParam];
    }

    inline ParamTransform* TrafficEntityModule::GetParamTransform(u32 luParam)       // @0x82707700
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2380);
        return &maParamTransforms[luParam];
    }

    inline const ParamTransform* TrafficEntityModule::GetParamTransform(u32 luParam) const   // sub_82707768
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2387);
        return &maParamTransforms[luParam];
    }

    // DWARF h:2449 (BrnTrafficUnity2.cpp:5839; the header places it just before GetParamTransform). ARTIST's copy
    // 0x82714258 (96 B) asserts the const GetParamTransform's own line (h:2387, `li r5,0x953`) and calls
    // ParamTransform::GetDeterministicPos (0x82712430, the Vector3 through the caller's result pointer).
    inline Vector3 TrafficEntityModule::GetDeterministicParamPos(u32 luParam) const
    {
        return GetParamTransform(luParam)->GetDeterministicPos();
    }

    // @0x827077D0. The second assert is the pool-warm-up guard (muLastParamCalculated is seeded
    // past KU_MAX_PARAMS).
    inline ParamNeedToSlowData* TrafficEntityModule::GetParamNeedToSlowData(u32 luParam)
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2394);
        CGS_ASSERT_AT(muLastParamCalculated >= KU_MAX_PARAMS, "muLastParamCalculated >= KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2395);
        return &maParamNeedToSlowData[luParam];
    }

    // @0x82707858 -- `6 * (luIndex + 42384) + this`; stride 6 == sizeof(StaticTrafficParam).
    inline StaticTrafficParam* TrafficEntityModule::GetStaticTrafficParam(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_STATIC_TRAFFIC, "luIndex < KU_MAX_STATIC_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2402);
        return &maStaticTrafficParams[luIndex];
    }

    // @0x827078D0 / @0x82707950 -- the same inline indexed from the FULL vehicle index space
    // (42384 - 41984 == 400 == KU_STATIC_TRAFFIC_OFFSET); the two truncated ledger names are two
    // out-of-line copies at h:2410 and h:2418.
    inline StaticTrafficParam* TrafficEntityModule::GetStaticTrafficParamFromFullV(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex >= KU_STATIC_TRAFFIC_OFFSET && luIndex < KU_STATIC_TRAFFIC_OFFSET + KU_MAX_STATIC_TRAFFIC,
                   "( luIndex >= KU_STATIC_TRAFFIC_OFFSET ) && ( luIndex < KU_STATIC_TRAFFIC_OFFSET + KU_MAX_STATIC_TRAFFIC )", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2410);
        return &maStaticTrafficParams[luIndex - KU_STATIC_TRAFFIC_OFFSET];
    }

    inline const StaticTrafficParam* TrafficEntityModule::GetStaticTrafficParamFro(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex >= KU_STATIC_TRAFFIC_OFFSET && luIndex < KU_STATIC_TRAFFIC_OFFSET + KU_MAX_STATIC_TRAFFIC,
                   "( luIndex >= KU_STATIC_TRAFFIC_OFFSET ) && ( luIndex < KU_STATIC_TRAFFIC_OFFSET + KU_MAX_STATIC_TRAFFIC )", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2418);
        return &maStaticTrafficParams[luIndex - KU_STATIC_TRAFFIC_OFFSET];
    }

    // @0x827079D0 -- `((luIndex + 485) << 7) + this`; 485 == 85 + KU_MAX_STANDARD_TRAFFIC.
    inline Vehicle* TrafficEntityModule::GetStaticVehicle(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_STATIC_TRAFFIC, "luIndex < KU_MAX_STATIC_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2426);
        return &maVehicles[KU_STATIC_TRAFFIC_OFFSET + luIndex];
    }

    // @0x82707A38 -- `((luIndex + 85) << 7) + this` == &maVehicles[luIndex].
    inline Vehicle* TrafficEntityModule::GetStandardVehicle(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_STANDARD_TRAFFIC, "luIndex < KU_MAX_STANDARD_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2434);
        return &maVehicles[luIndex];
    }

    // @ 0x82707AA0 -- `((liIndex + 684) << 7) + this`; 684 == 485 + KU_MAX_STATIC_TRAFFIC.
    // The asm asserts the index in range via the streamed "Out of range trailer vehicle"
    // message; with KU_MAX_TRAILER_TRAFFIC == 1 that is `liIndex == 0`.
    inline Vehicle* TrafficEntityModule::GetTrailerVehicle(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(static_cast<u32>(liIndex) < KU_MAX_TRAILER_TRAFFIC,
                            "Out of range trailer vehicle: " << static_cast<u32>(liIndex),
                            BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2451);
        return &maVehicles[KU_TRAILER_TRAFFIC_OFFSET + static_cast<u32>(liIndex)];
    }

    // @0x82707B58. The flat vehicle index space [0, KU_MAX_TOTAL_TRAFFIC).
    inline Vehicle* TrafficEntityModule::GetVehicle(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2459);
        return &maVehicles[luIndex];
    }

    // sub_82707BC0 -- the const twin, with its own assert (DWARF :2542).
    inline const Vehicle* TrafficEntityModule::GetVehicle(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2467);
        return &maVehicles[luIndex];
    }

    // @0x82707C28 -- `((luIndex + 1370) << 6) + this`; the axle array follows the trailer slot.
    inline VehicleAxles* TrafficEntityModule::GetVehicleAxles(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2475);
        return &maVehicleAxles[luIndex];
    }

    // @0x82707C90 (export hole; DWARF :2558 returns Matrix44Affine by value). Inlined at eight
    // call sites with its h:2483 assert (e.g. DrawAxles @0x827612C8). SetVehicleTransform
    // @0x827142B8 is the writer.
    inline Matrix44Affine TrafficEntityModule::GetVehicleTransform(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2483);
        return maVehicleTransforms[luIndex];
    }

    inline void TrafficEntityModule::SetVehicleTransform(u32 luIndex, const Matrix44Affine& lTransform)
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_TOTAL_TRAFFIC, "luIndex < KU_MAX_TOTAL_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2491);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2492);

        maVehicleTransforms[luIndex] = lTransform;
    }

    // @0x82714500 (153). DWARF :1242 `TrafficPhysicsInfo* GetTrafficPhysicsInfoForVehicle(u32)`
    // -- the ledger/X360 symbol truncates the name, which is the spelling kept here.
    // Six baked asserts, at the console's own file/lines (BrnTrafficEntityModule.h
    // :2500 / :2501 / :2504 / :2505 / :2506 / :2510, plus the inlined GetVehicle :2459 twice
    // and the BitArray.h:203 index message).
    // GetPhysicalPartsIndex returns int8_t (DWARF BrnTrafficVehicle.h:387): the callee hands back
    // the loaded byte and this caller sign-extends it (0x827145C4 extsb).
    inline TrafficPhysicsInfo* TrafficEntityModule::GetTrafficPhysicsInfoForVehicl(u32 luVehicle)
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
        CGS_ASSERT_AT(static_cast<s32>(static_cast<s16>(lpPhysicsInfo->miVehicleIndex))
                       == static_cast<s32>(luVehicle),
                   "lpPhysicsInfo->miVehicleIndex == (int32_t)luVehicle", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2510);
        return lpPhysicsInfo;
    }

    // The const twin (DWARF :1245). One console body serves both.
    inline const TrafficPhysicsInfo* TrafficEntityModule::GetTrafficPhysicsInfoForVehicl(u32 luVehicle) const
    {
        return const_cast<TrafficEntityModule*>(this)->GetTrafficPhysicsInfoForVehicl(luVehicle);
    }

    // @0x82707D18 -- map a static-vehicle index into the full vehicle index space (+400).
    inline u32 TrafficEntityModule::GetVehicleIndexFromStaticIndex(u32 luStaticVehicle)
    {
        CGS_ASSERT_AT(luStaticVehicle < KU_MAX_STATIC_TRAFFIC, "luStaticVehicle < KU_MAX_STATIC_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2545);
        return luStaticVehicle + KU_STATIC_TRAFFIC_OFFSET;
    }

    // DWARF :1251. ARTIST keeps no copy; UpdateTrailers_MoveToCab 0x827267C0..0x827267E8 expands it.
    inline u32 TrafficEntityModule::GetVehicleIndexFromTrailerIndex(u32 luTrailer) const
    {
        CGS_ASSERT_AT(luTrailer < KU_MAX_TRAILER_TRAFFIC, "luTrailer < KU_MAX_TRAILER_TRAFFIC", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2553);
        return luTrailer + KU_TRAILER_TRAFFIC_OFFSET;
    }

    // DWARF h:2642 (its local lStrStream is a streamed assert): header-inline, ARTIST inlines it at every caller and keeps
    // one out-of-line copy (0x8271DBB0). The bound is mpData->muNumVehicleTypes, read through ResourcePtr::operator-> (0x8271DBCC,
    // the u16 at TrafficData + 0x16), the message "Out-of-range vehicle type: " followed by the index (0x820BD560), the header's
    // own path and line 2561.
    inline const VehicleTypeRuntime* TrafficEntityModule::GetVehicleTypeRuntime(u32 luVehicleType) const
    {
        CGS_ASSERT_STREAM_AT(luVehicleType < mpData->muNumVehicleTypes,
                             "Out-of-range vehicle type: " << luVehicleType,
                             BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2561);
        return &maVehicleTypeRuntime[luVehicleType];
    }

    // @0x82707D70 -- &maParams[luParam].maPlans[luPlan], guarded by IsAlive() (the flag byte at
    // Param +0x40).
    inline ParamPlan* TrafficEntityModule::GetParamPlan(u32 luParam, u32 luPlan)
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2584);
        CGS_ASSERT_AT(luPlan < KU_PARAM_NUM_PLANS, "luPlan < KU_PARAM_NUM_PLANS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2585);
        CGS_ASSERT_AT((maParams[luParam].mxFlags & Param::E_FLAG_ALIVE) != 0, "maParams[luParam].IsAlive()", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2586);
        return &maParams[luParam].maPlans[luPlan];
    }

    // sub_82707E38 -- the const twin with its own asserts (DWARF :2681; DoesParamNeedToStopForStopline
    // @0x827249F8 calls it).
    inline const ParamPlan* TrafficEntityModule::GetParamPlan(u32 luParam, u32 luPlan) const
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2602);
        CGS_ASSERT_AT(luPlan < KU_PARAM_NUM_PLANS, "luPlan < KU_PARAM_NUM_PLANS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2603);
        CGS_ASSERT_AT((maParams[luParam].mxFlags & Param::E_FLAG_ALIVE) != 0, "maParams[luParam].IsAlive()", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2604);
        return &maParams[luParam].maPlans[luPlan];
    }

    // DWARF :1191. ARTIST keeps no copy; FindNearestParamInFront 0x82725158..0x82725188 expands it.
    inline const ParamListNode* TrafficEntityModule::GetParamListNode(u32 luParam) const
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        return &maParamListNodes[luParam];
    }

    // DWARF BrnTrafficUnity.cpp:15022. No standalone ARTIST symbol: every caller inlines the
    // bounds assert plus the `8 * (luParam + 27856) + this` index (== &maParamListNodes[luParam]).
    inline ParamListNode* TrafficEntityModule::GetParamListNode(u32 luParam)
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        return &maParamListNodes[luParam];
    }

    inline void TrafficEntityModule::UpdateVehicleStuckSideTime(u32 luFlags, TrafficPhysicsInfo::EContactSideFlag leSide, f32 lfReset, f32 lfThreshold, f32* lpfTimer)
    {
        CGS_ASSERT_AT(lpfTimer != 0,
                   "lpfTimer", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2637);   // 0x82707F3C

        if ((luFlags & leSide) != 0)
        {
            if (*lpfTimer < lfThreshold)    // 0x82707F64 fcmpu / bge
            {
                *lpfTimer = lfReset;
            }
            *lpfTimer = mfSimTimeStep + *lpfTimer;   // 0x82707F80 fadds
        }
        else
        {
            // Two statements: ARTIST stores the decayed timer (0x82707FAC stfs) and then the
            // clamped one (0x82707FB4 fsel f0, f0, f0, 0.0f; 0x82707FB8 stfs).
            *lpfTimer -= mfSimTimeStep;
            *lpfTimer = rw::math::fpu::Max(*lpfTimer, 0.0f);
        }
    }

    // @ 0x82707FD0 -- forced flag @ +0x72875 (mbDEBUGOverrideJunctionFUP, :866); else if
    // mbAllowDivergentBehaviour @ +0x717E7 is set, true when the junction-FUP score
    // @ +0x725E0 (mfJunctionFUP, :785) >= 65.0 (flt_820BA290).
    inline bool TrafficEntityModule::NeedToTakeActionAgainstJunctionFUP()
    {
        if (mbDEBUGOverrideJunctionFUP)
            return true;
        // ARTIST 0x82707FFC: the not-allowed exit comes first (bne over li r3,0; blr).
        if (!mbAllowDivergentBehaviour)
            return false;
        return mfJunctionFUP >= KF_JUNCTION_FUP_SCORE_NEEDS_ACTION;
    }

    // DWARF h:1881, the online threshold (0x820BA294).
    inline bool TrafficEntityModule::NeedToTakeActionAgainstOnlineJunctionFUP() const
    {
        if (mbDEBUGOverrideJunctionFUP)
            return true;

        return mfJunctionFUP >= KF_JUNCTION_FUP_ONLINE_SCORE_NEEDS_ACTION;
    }

    // DWARF h:2819. Both inliners read the radius / height from the header constants' own .rdata slots
    // (BrnTrafficUnity2 0x820C0E3C / 0x820C0E40, BrnTrafficTweakConstants.h:295/:296).
    inline void TrafficEntityModule::KillAllTrafficNearPlayer()
    {
        if (meLocalPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            KillAllTrafficInCylinder(mLocalPlayerPosition, KF_VEHICLE_KILL_NEAR_PLAYER_RADIUS,
                                     KF_VEHICLE_KILL_NEAR_PLAYER_HEIGHT, false);
        }
    }
}


namespace BrnTraffic {
    // DWARF :1602 (BrnTrafficUnity.cpp:18527, .cpp 9146). Every X360 caller inlines it to the
    // list node's muPrevParam.
    inline u32 TrafficEntityModule::GetParamBehind(u32 luParam) const
    {
        CGS_ASSERT_AT(luParam < KU_MAX_PARAMS, "luParam < KU_MAX_PARAMS", BRN_TRAFFICENTITYMODULE_H_ASSERT_FILE, 2619);
        const ParamListNode* lpParamNode = &maParamListNodes[luParam];
        return lpParamNode->muPrevParam;
    }
}


namespace BrnTraffic {
inline void TrafficEntityModule::EatParamsNextPlan(u32 luParam)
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
}
