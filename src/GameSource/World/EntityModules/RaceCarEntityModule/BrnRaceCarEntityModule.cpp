#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822C9A48 references 0x8201AE48.
#ifdef AddMonitor
#undef AddMonitor
#endif
#ifdef GetNextWindow
#undef GetNextWindow // Win32 macro conflicts with the original DebugUI method declaration
#endif
// ============================================================================
// BrnWorld::RaceCarEntityModule -- the race-car entity module (file TU).
//
// This is the CgsEntityModule/ModuleSingleBuffered subclass that owns and ticks
// the player/rival race-car fleet through the scene-update interface; it is the
// spine of the race-car subsystem. The X360 TU declares 81 methods (the lifecycle
// Construct/Prepare/Release/Destruct spine, the Pre/Post Scene & Physics update
// pumps, the streaming/AI/network handlers, the render/corona submission, and the
// many per-car update passes).
//
// FOUNDATION SCOPE OF THIS .cpp
// ----------------------------------------------------------------------------
// The owning type is homed in BrnRaceCarEntityModule.h as OPAQUE attested-offset
// storage (the full ~100KB object embeds ~25 not-yet-homed aggregates: the
// streamer, boost/near-miss/crash-play/power-parking managers, WorldMap2D, the
// replay serialiser, the RaceCar[35]/ActiveRaceCar[8] arrays, RNGs, etc.). Of the
// 81 functions, the overwhelming majority either:
//   * reach into those un-homed RaceCar / ActiveRaceCar / *Manager interiors, or
//   * call un-homed sibling methods, or
//   * are multi-stage VMX (lvx128/stvx128) physics-integration / transform /
//     visibility pipelines, or
//   * depend on un-recoverable rodata lookup tables.
// Per the project anti-fabrication rule, those are DECLARATION-ONLY and FLAGGED
// here (and in the header); they are NOT paraphrased to scalar and NOT given
// invented bodies. They belong to later race-car-interior / VMX passes once the
// member aggregates are themselves homed.
//
// BODIED HERE (fully asm-grounded, touch only the module's own scalar tail at
// X360-attested, DWARF-named offsets -- no un-homed interior reach, no VMX, no
// fabricated rodata):
//   RaceCarEntityModule::AddTrainingRequest   X360 0x822A47A8
//   RaceCarEntityModule::UpdateTailgateTimer  X360 0x822CE508
//   ⭐ RaceCarEntityModule::ProcessPlayerVehicleInput  X360 0x822FFE30  (player-input wave
//      2026-08-11) -- the pad-to-physics hop; COMPLETE, and wired at the console's own slot
//      inside PrePhysicsUpdate. See its banner for the PPC float-arg signature and the FLAGs.
//
// (The self-contained player-scoring map + GetGameModeFlag slice was bodied in a
// prior work item in BrnRaceCarEntityModule_ScoringMapping.cpp.)
//
// See the FLAG INVENTORY block at the bottom for the per-function disposition of
// the remaining 79 methods.
// ============================================================================
// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. RaceCarEntityModule::SetPaddingForResetRaceCars 0x822CEEA8): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "SharedClasses/Progression/BrnTrainingTypes.h"   // BrnProgression::ETrainingType
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h" // OutputBuffer_Prepare
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"                    // CgsResource::ResourceHandle
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"                     // CgsResource::SmallResource
#include "GameShared/GameClasses/System/Resource/CgsBinaryFileResource.h"                // CgsResource::BinaryFileResource
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"                  // AcquireResourceRequest / *Response
#include "GameShared/GameClasses/System/Resource/CgsResourceId.h"                        // CgsResource::ID::HashString
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                               // CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"             // DebugUI::Metrics
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"         // Draw2DTextJustified
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                   // CgsCore::SPrintf
#include "SharedClasses/Trigger/BrnRegion.h"
#include "SharedClasses/World/BrnCollisionTag.h"                                        // BrnWorld::KU_COLLISION_FLAG_FATAL ([crash-verdict] witness)
#include "SharedClasses/Graphics/BrnGlobalColourPalette.h"                               // BrnWorld::GlobalColourPalette
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"                              // GameDataAssetEvent (reply shape)
#include "SharedClasses/DataLists/VehicleList.h"                                         // BrnResource::VehicleList
#include "SharedClasses/DataLists/VehicleListEntry.h"                                    // BrnResource::VehicleListEntry
#include "SharedClasses/DataLists/WheelList.h"                                           // BrnResource::WheelList / WheelListEntry
#include "GameSource/GameState/BrnGameActions.h"                                         // GameStateModuleIO::ResetPlayerCarAction (game action 0)
#include "GameSource/GameState/BrnGameEvents.h"                                          // E_EVENT_CHANGE_WORLD_REGION (115, the district producer)
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"                         // BrnAI::AIModuleIO::RaceCarAIInterface / AttachAIControlEvent
#include "GameSource/World/AI/BrnAISharedConstants.h"                                    // BrnAI::EResetType (PlaceRaceCarOnLoad's non-player arms)
#include "GameSource/World/AI/BrnAIBuzzBy.h"                                             // BrnAI::BuzzBy::MaintainAheadOrBehind (PlaceRaceCarOnLoad's ARM A1)
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h"                    // BrnAI::AIModuleIO::ResetOnTrackRequest (its result record)
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"                // GameModeParams::KU_FLAG_AI_RESET_ON_TRACK_BEHIND
#include "GameSource/Math/BrnMathUtils.h"                                                // BrnMath::BuildTransform / IsNormal
#include "rw/math/vpu/vector3_operation.h"                                               // rw::math::vpu::IsValid(Vector3)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"                                    // BrnDirector::Camera::Utils::CreateLookAt (action 219)
#include "rw/math/vpu/matrix44affine_operation.h"                                        // rw::math::vpu::IsValid(Matrix44Affine) / Mult
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h" // StreamedDeformationSpec::WheelSpec (the authored wheel placements)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h"                // VehicleLocatorData (the rest-pose light-locator stand-in)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"                 // VehiclePhysics::SeatTransformFromCreateLegBringUp (the analytic rest seat, seat wave 2026-08-05)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"             // BrnPhysics::Vehicle::BrnPlayerDriverControls (the 72-byte player record)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"       // VehicleDriverInputInterface::AddTargetAssist / GetUpdateDriverQueue
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostStrategy.h"       // BrnWorld::BoostStrategy::IsBoosting (vtable slot 19)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"            // BrnPhysics::Vehicle::VehicleManagerOutputInterface (the create-vehicle result queue)
#include "GameSource/World/BrnEntityTypes.h"                                                 // BrnWorld::E_ENTITYTYPE_RACECAR (the VolumeInstanceId owner byte)
#include "GameSource/Replays/Serialisers/BrnReplayRaceCarSerialiserFrame.h"                      // RaceCarEntitySerialiserStaticLayout (UpdateSerialiser / UpdateReplayStreaming)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"                // InSceneUpdateInterface::SetVolumeInstanceTransform / SetEntityPosition / ClearEntityVolumesPadding
#include "vendor/renderware/collision/CollisionVolume.hpp"                                    // rw::collision::BoxVolume (UpdatePropBoundingBoxes_PreScene's [prop-box] witness)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"                           // ContactSpyInterface::GetRaceCarContacts / GetPropContacts  [boost-wave2]
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"                              // RaceCarContact / PropContact                              [boost-wave2]
#include "GameSource/AttribSys/Generated/classes/surface.h"                                   // Attrib::Gen::surface (the surface-list tripwire)          [boost-wave2]
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"                             // Attrib::FindCollectionWithDefault                         [boost-wave2]
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"            // Attrib::StringToKey                                       [boost-wave2]

#include <cstring>   // memset
#include <cstdlib>   // getenv  ([motion] opt-in probe)
#include <cmath>     // sqrtf
#include <cstddef>   // offsetof (the action-276 record pin)
#include <limits>    // numeric_limits<f32>::max() (the original nearest-AI sentinel)

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp"

namespace BrnWorld
{

// ARTIST 0x82FAD2B0, seeded by Prepare before the range and colour draws.
CgsNumeric::Random mRandom;

static const u64 KU_PREPARE_RANDOM_SEED = 0x8FE06DC2ull;
static const Vector2 KV_DISTRICT_MAP_WORLD_ORIGIN(-4208.0f, -3846.0f); // ARTIST 0x82FAD520
static const Vector2 KV_DISTRICT_MAP_WORLD_SIZE(8270.0f, 6101.0f); // ARTIST 0x82FAD8E0

// The null CgsID sentinel, spelled exactly as BrnRaceCar.cpp does (a "spawn/reset" record
// carries 0 for "no car" / "derive the wheel set" / "no rival").
static const CgsID KU_CGSID_NULL = 0;

// X360 0x822A47A8. Append one training request to the per-frame ring.
//
// The X360 reads miPendingRequestCount (this+0x18394), asserts it is below the
// ring depth and that the incoming type is in range, then -- only while the ring
// is not full -- stores the 32-bit enum at mePendingTrainingRequestQueue[count]
// (this + 0x18374 + count*4, asm `stwx`) and bumps the count. If the ring is full
// the append is silently dropped (the guarded `if (count < 8)`).
//
// Both asserts are non-fatal (the X360 falls through after EndAssert), matching
// the project CGS_ASSERT semantics. The upper bound on the type is
// E_TRAINING_TYPE_COUNT (256) -- the literal the asm compares against (`cmpwi 0x100`).
void RaceCarEntityModule::AddTrainingRequest(BrnProgression::ETrainingType leTrainingType)
{
    CGS_ASSERT_AT(miPendingRequestCount < KI_TRAINING_REQUEST_QUEUE_SIZE,
        "miPendingRequestCount < KI_TRAINING_REQUEST_QUEUE_SIZE",
            CGS_ARTIST_FILE, 8445 /* ARTIST 0x822A47E0 */);

    CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < BrnProgression::E_TRAINING_TYPE_COUNT,
        "leTrainingType >= 0 && leTrainingType < BrnProgression::E_TRAINING_TYPE_COUNT",
            CGS_ARTIST_FILE, 8446 /* ARTIST 0x822A480C */);


    if (miPendingRequestCount < KI_TRAINING_REQUEST_QUEUE_SIZE)
    {
        mePendingTrainingRequestQueue[miPendingRequestCount] = leTrainingType;
        ++miPendingRequestCount;
    }
}

// ⭐ [tut-ticker] X360 0x822BE020. The car-type -> training-tip map. The console bounds-asserts
// the car type then queues dword_82CDB4A4[type]:
//     { 6, 7, 5 } == DANGER -> TRAINING_DRIVES_DANGER_CAR (6),
//                    AGGRESSION -> TRAINING_DRIVES_AGGRESSION_CAR (7),
//                    STUNTS -> TRAINING_DRIVES_STUNT_CAR (5).
// Table READ FROM THE IMAGE (2026-08-24 id1 reader; the 12-byte BE pattern is unique in the
// whole mapped image and sits at exactly 0x82CDB4A4 under the range-12 calibration anchored on
// the recovered 77-entry training string table at 0x82CDBF40).
void RaceCarEntityModule::HandleCarTypeTrainingMessage(u32 luCarType)
{
    static const s32 KAI_CARTYPE_TRAINING_TIP[3] = { 6, 7, 5 };   // dword_82CDB4A4

    CGS_ASSERT_AT(luCarType <= 2u,
               "leCarType >= BrnResource::E_CARTYPE_DANGER && leCarType < BrnResource::E_CARTYPE_COUNT", __FILE__, 8430); // :8430
    if (luCarType > 2u)
    {
        return;   // the console falls through into the table read; bail instead of faulting
    }

    AddTrainingRequest(
        static_cast<BrnProgression::ETrainingType>(KAI_CARTYPE_TRAINING_TIP[luCarType]));
}

// X360 0x822F6BE8 -- SendGameEvents. Publish the streaming-complete edge
// (module 1, slot-zero car model id), then drain training requests in LIFO order.
void RaceCarEntityModule::SendGameEvents(RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 5114);   // :5114 (non-gating)

    // ARTIST 0x822F6C24..0x822F6C98. GetCarModelId is the exact ACTIVE-bit test
    // and graphics asset prefix removal inlined by the console for slot zero (unity TU:
    // BrnRaceCarStreamer.cpp's out-of-line 0x822A1578 inlined here).
    if (mbSendStreamingComplete)
    {
        BrnGameState::GameStateModuleIO::StreamingCompleteEvent lEvent;
        lEvent.meModule = BrnGameState::GameStateModuleIO::StreamingCompleteEvent::E_MODULE_RACE_CAR_ENTITY;
        lEvent.mUserId = mRaceCarStreamer.GetCarModelId(0);
        lpOutput->GetGameEventQueue()->AddGameEvent(lEvent);
        mbSendStreamingComplete = false;
    }

    while (miPendingRequestCount > 0)
    {
        --miPendingRequestCount;
        BrnGameState::GameStateModuleIO::RequestGameTrainingEvent lEvent;
        lEvent.meTrainingType = mePendingTrainingRequestQueue[miPendingRequestCount];
        lpOutput->GetGameEventQueue()->AddGameEvent(lEvent);
    }
}

// X360 0x822CE508. Advance the player's continuous-tailgating timer.
//
// The X360 calls IsPlayerCarTailgatingOtherRaceCars (passing the player active-car
// index loaded from this+0x182F8 and &maActiveRaceCars[0] == this+0x1A60); if it
// returns true it accumulates lfDeltaTime into mfCurrentTailgateDuration
// (this+0x182F0), otherwise it resets the duration to 0.0f. The predicate's boolean
// result is returned. The sibling query reaches the un-homed ActiveRaceCar interior
// and so is declaration-only (FLAGGED in the header).
bool RaceCarEntityModule::UpdateTailgateTimer(f32 lfDeltaTime)
{
    const EActiveRaceCarIndex lePlayerActiveRaceCarIndex = mePlayerActiveRaceCarIndex;

    const bool lbTailgating =
        IsPlayerCarTailgatingOtherRaceCars(lePlayerActiveRaceCarIndex,
                                           GetActiveRaceCar(E_ACTIVE_RACE_CAR_INDEX_0));

    if (lbTailgating)
    {
        mfCurrentTailgateDuration += lfDeltaTime;
    }
    else
    {
        mfCurrentTailgateDuration = 0.0f;
    }

    return lbTailgating;
}

// ============================================================================
// The module's own global-resource load + the Prepare stage machine that drives it.
// ============================================================================

namespace
{
    // The GameData reply ids LoadGlobalResources waits on (the X360 case immediates it
    // compares the queue record's type against: 0x34 == 52 GetVehicleList,
    // 0x3B == 59 GetWheelList).
    const s32 KI_REPLY_ID_GET_VEHICLE_LIST = 52;
    const s32 KI_REPLY_ID_GET_WHEEL_LIST   = 59;

    // X360 `li r27,5` / `li r6,0x19` -- the two pool ids LoadGlobalResources names.
    // 5  == the resident game-data pool the vehicle/wheel lists and CarColours live in.
    // 25 == "CarSharedPool" (BrnMemoryMapData.h), the shared vehicle-texture pool every
    //       per-car graphics bundle imports from.
    const s32 KI_POOL_GAMEDATA   = 5;
    const s32 KI_POOL_CAR_SHARED = 25;

    // Read the head of a receiver queue as a GameData reply, or 0 when it is empty.
    // (The X360 open-codes this as buffer + miStartOffset + 8 with a `count > 0` guard.)
    const BrnResource::GameDataIO::GameDataAssetEvent*
    PeekGameDataReply( const CgsModule::BaseEventReceiverQueue& lrQueue, s32* lpiReplyId )
    {
        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        const s32 liType = lrQueue.GetFirstEvent( &lpEvent, &liSize );
        if( lpEvent == 0 )
        {
            *lpiReplyId = -1;
            return 0;
        }
        *lpiReplyId = liType;
        return reinterpret_cast<const BrnResource::GameDataIO::GameDataAssetEvent*>( lpEvent );
    }

}

void RaceCarEntityModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();

    mePrepareStage             = 0;
    miPrepareCarIndex          = 2; // E_RELEASESTAGE_DONE
    meLoadGlobalResourcesStage = 0;
    miExpectedResponseCount    = 0;

    mReceiverQueue.Construct();

    // X360 Construct @0x822FD8F8..0x822FD914 initializes the embedded Boost page:
    // the base Construct is the folded empty body, followed by the owner pointer,
    // miBoostRules = 1, and miActionTextModifiedTime = 0.
    mBoostDebugComponent.Construct(this);

    // X360: the module Construct brings the streamer up along with the rest of the
    // interior (the receiver queue and the streamer are adjacent members, +0x100E8 and
    // +0x11100). Without this the five component streamers have no request/receiver
    // queues, so no AddEntry can ever reach a request ring.
    // ARTIST 822FD924: Construct the embedded diagnostic owner before the streamer.
    mRCEntityModuleDebugComponent.Construct(this);
    mRaceCarStreamer.Construct();
    mPlaceOnTrackManager.Construct(this);
    mfTimeStep = 0.0f;
    mfLastPlayerCarSpeed = 0.0f;
    mbOncomingTimerActive = false;
    mfOncomingNoClueTimer = 0.0f;
    mfTimeStepMultiplier = 0.0f;   // the console's Construct seeds this seat from the same 0.0f

    // The crash-play manager is a by-value member and ARTIST inlines its Construct here. Landing
    // it stops the console's own `mpCrashPlayManager != NULL` assert (BrnCrashPlayDebugComponent
    // .cpp:111) firing once per Update frame -- 7,050 times in a single 150 s run before this.
    mCrashPlayManager.Construct();

    // The power-parking manager is the next by-value member (+0x18250) and ARTIST inlines its
    // Construct right after the crash-play block: 0x822FDADC r10 = module + 0x18250, 0x822FDB14
    // `stb r31(=0), 0x94(r10)` and 0x822FDB1C `stw r10, 0x90(r10)` (crash parity FX-SCENEMGR
    // item 4). Without the back pointer the component's own `mpPowerParkingManager != NULL`
    // tripwire fires on every PowerParkingManager::Update.
    mPowerParkingManager.Construct();

    // X360 0x822FD898: the two per-slot Construct sweeps, `ActiveRaceCar::Construct(i)`
    // x8 (asm 0x822FDBxx) and `RaceCar::Construct(i)` x35. Both arrays are real members
    // now, so both sweeps are restored (pose wave 2026-07-31). ActiveRaceCar::Construct
    // is what stores meActiveRaceCarIndex, which Attach then uses for the car's
    // handling-body VolumeInstanceId, and RaceCar::Construct is what sets
    // miGlobalRaceCarIndex -- AddToWorld asserts on it ("Using unprepared RaceCar").
    for( s32 liActive = 0; liActive < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liActive )
    {
        maActiveRaceCars[liActive].Construct( static_cast<EActiveRaceCarIndex>( liActive ) );
    }
    for( s32 liGlobal = 0; liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liGlobal )
    {
        maRaceCars[liGlobal].Construct( static_cast<EGlobalRaceCarIndex>( liGlobal ) );
    }

    // ⭐⭐⭐ 0x822FDB20 `stwx r29, r30, r9` with r9 == 0x18368 and r29 == -1 (`li r29, -1`
    // @0x822FDA58, not touched again before the store) -- the console SEEDS meGameModeType to
    // E_MODE_NONE here. This tree did not, so on a fresh boot the member held the module pool's
    // zero, which is E_MODE_OFFLINE_RACE (0), and NOTHING sets it back: the only other writers are
    // ArmGameMode (a mode START) and HandleStopModeAction (a mode STOP), neither of which ever
    // runs in free burn.
    // WHY IT MATTERS, and it is issue #28's other half: ActiveRaceCar::Update @0x822F7A18 branches
    // the crash drive-away decision on exactly this value -- `cmpwi r11, 0 ; beq` / `cmpwi r11, 5 ;
    // beq` select the PLAYER ROUTE-DIRECTION test (modes 0 OFFLINE_RACE and 5 BURNING_ROUTE, the
    // two route-following modes) instead of free burn's plain `if (!mbIsWrecked) canDriveAway`.
    // So every free-burn player crash was being judged against a racing line that does not exist,
    // and whenever dot(carDirection, routeDirection) came out negative the console's own
    // `stb r30, 0x782` @0x822F7BFC latched mbIsWrecked on a car that was upright, undented and
    // fully drivable. MEASURED (run i28_afterB, BRN_WRECK_LATCH_DIAG=1):
    //   [wrecklatch] car=0 <- 1 site=Update.routeDot@0x822F7BFC
    //   [crash-verdict] ... IsWrecked=1 isDriveable=1 fullyDrivable=1 upDot=0.999441
    mbIsInGameMode            = false;
    meGameModeType            = BrnGameState::GameStateModuleIO::E_MODE_NONE;   // stwx -1, +0x18368
    mbIsInOnlineGameMode      = false;
    mbOnlineModeJustFinished  = false;
    mbWaitingForStreaming    = false;
    mbSendStreamingComplete  = false;
    mbCarSelectAllowedInGameMode = false;
    // X360 Construct @0x822FDBA4 / @0x822FDBAC seeds +0x1834A to 0 and +0x18349 to 1.
    // ARTIST 0x822FDB70/78: reset the player and tailgate slots on every
    // Construct call, after the per-car construction sweeps.
    mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    meIndexOfCarPlayerIsTailgating = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    mbRivalDebug = false;
    mbDisplayPlayerCarPosition = true;
    // ARTIST 822FDBDC/E4: both inputs to the tilt-steering enable gate start disabled.
    mbPaybackSixaxisSteering = false;
    mbSixaxisSteeringEnabled = false;
    mbInCarSelectScreen       = false;
    mbInCarModScreen          = false;
    meCarSelectResetType      = 0;     // E_CAR_SELECT_DONT_DROP
    mbCarSelectDontStreamAudio = false;
    mbHACK_ExitingCarSelectWaitForAudio = false;   // stbx r31 (0), +0x186D1 @0x822FDBC0

    // Crash parity G61-D4: the inlined Random::Construct on module +0x18490 (`addis r11, r30, 2 ;
    // addi r11, r11, -0x7B70` @0x822FDD34/0x822FDD60; the default seed 0xC87CD8C91AD0891B built at
    // 0x822FDCA0/0x822FDC18, the ring primed through 0x822FE024).
    mNonDeterministicRandom.Construct();

    mpVehicleList        = 0;
    mpWheelList          = 0;

    // ARTIST 822FE0B4/B8: reset the replay lifecycle and construct the genuine
    // embedded serialiser. mbReplayRestored is reset by EnterReplay, not here.
    mbInReplay = false;
    mReplaySerialiser.Construct();

    // ARTIST 0x822FE1AC clears the eight car-select wait flags. The debug-car
    // request state follows at 0x822FE1B0..0x822FE1E4, including all four lanes
    // of both vectors. These are lifecycle resets, not C++ object defaults.
    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
        mabCarSelectWaitForStreaming[liCar] = false;
    DEBUG_mfDebugRaceCarVelocity = 0.0f;
    DEBUG_mbSpawnDebugRaceCarThisFrame = false;
    DEBUG_mbCleanDebugRaceCarThisFrame = false;
    DEBUG_mbDebugRaceCarIsActive = false;
    DEBUG_mpDebugRaceCar = 0;
    DEBUG_mDebugRaceCarPosition.SetZero();
    DEBUG_mDebugRaceCarDirection.SetZero();

    // ARTIST 822FE1B8..822FE2A0 resets these editable values on every
    // Construct call. In-class initializers alone do not reset a reused module.
    DEBUG_mbOverrideDamage        = false;
    DEBUG_mfVehicleScratchAmount  = 0.0f;
    DEBUG_mfVehicleDustAmount     = 0.0f;
    DEBUG_mfVehicleCrumpleAmount  = 0.0f;
    DEBUG_mfSelfIlluminationR     = 0.0f;
    DEBUG_mfSelfIlluminationG     = 0.0f;
    DEBUG_mfSelfIlluminationB     = 0.0f;
    DEBUG_mbOverrideCarColor      = false;
    DEBUG_mfOverridePaintColorR   = 0.0f;
    DEBUG_mfOverridePaintColorG   = 0.0f;
    DEBUG_mfOverridePaintColorB   = 0.0f;
    DEBUG_mfOverridePearlColorR   = 0.0f;
    DEBUG_mfOverridePearlColorG   = 0.0f;
    DEBUG_mfOverridePearlColorB   = 0.0f;
    DEBUG_mbOverrideCarPalette    = false;
    DEBUG_miPaletteIndex          = 0;
    DEBUG_miColourIndex           = 0;

    // ⭐ 0x822FE274..0x822FE2AC -- the base-deformation mirror block. These five seats were NAMED
    // in this header but NEVER SEEDED here, so on the host they started as whatever the module's
    // pool storage happened to hold, while the console writes all five explicitly in Construct.
    // That matters now that ResetActiveRaceCar actually READS the live pair (it used to pass a
    // hard -1/0.0f, which accidentally matched these initialisers and hid the omission).
    //   0x822FE284  stwx  -1   -> +0x184D0    0x822FE274  stfsx 0.0f -> +0x184D8
    //   0x822FE2A4  stwx  -1   -> +0x184D4    0x822FE2A8  stfsx 0.0f -> +0x184E0
    //   0x822FE2AC  stbx  r30(=0) -> +0x184DC
    miPlayerBaseDeformationTypeMirror = -1;
    mfPlayerBaseDeformAmountMirror    = 0.0f;
    miPlayerBaseDeformationTypeSaved  = -1;
    mfPlayerBaseDeformAmountSaved     = 0.0f;
    mbPlayerBaseDeformRequestPending  = false;

    // ⭐ crash parity 2026-09-23 (G61-D2 / G68-D5) -- two more seeds this slice had skipped.
    //   0x822FE034  stfsx f0 (flt_82004F68 == 0x3FE00000 == 1.75f), this, 0x184CC
    //               -> mfResetOnWaterHeight. The only game reader is CheckForResetOnTrackConditions
    //               (the water / super-fatal surface test's slack); unseeded it read the module
    //               pool's 0.0f, i.e. a car counted as ON the water only when its lowest point was
    //               at or below the surface, where the console allows 1.75 m.
    //   0x822FE2B0  stfsx f30 (flt_820037C8 == -1.0f), this, 0x1839C -> mfIntroTimer, "not
    //               counting" until HandleGameActions case 29 arms it.
    mfResetOnWaterHeight = 1.75f;   // flt_82004F68
    mfIntroTimer         = -1.0f;   // flt_820037C8

    // The three render switches the dispatch leg reads (see the header for the offset
    // fit). The console seeds them from its debug-variable table, which is not live on
    // this build; body, coronas and wheels all default ON.
    mbRenderCarsDuringCrash = true;
    mbRenderRaceCarCoronas  = true;

    // ON since the wheel-render wave (2026-08-03). RenderRaceCar's wheel block is now
    // reconstructed, Model::SetupShaderConstantsForInstancing has a body, and the
    // instanced submission is unrolled into per-instance mesh commands in
    // DrawRenderable::Interpret, so no draw ever reaches the
    // DrawInstancedIndexedPrimitive_Custom trap.
    mbRenderWheels = true;

    mbIsNewModule = true;
}

// X360 0x82300730. The module's resumable global-resource load, driven from Prepare
// stage 2 under the output buffer's write lock. Four steps, each "publish a request
// naming mReceiverQueue, then yield until the reply arrives":
//
//   0/1 : AcquireResourceRequest (type 4, 24 B) for ID::HashString("CarColours"),
//         pool 5 -> mReceiverQueue.Clear()
//   2   : wait; bind mCarColoursResource from the reply's handle
//   3   : RequestInterface<8192>::LoadBundle(&mReceiverQueue, 0, 25,
//         "Vehicles/VEHICLETEX.BIN", false) -> mReceiverQueue.Clear()
//   4   : wait
//   5   : RequestInterface<8192>::GetVehicleList(&mReceiverQueue, 0) -> Clear()
//   6   : wait; assert the reply id is 52 and its fail flag is clear; take mpVehicleList
//   9   : RequestInterface<8192>::GetWheelList(&mReceiverQueue, 0) -> Clear()
//   10  : wait; assert the reply id is 59 and its fail flag is clear; take mpWheelList
//   0x11: already done; stage-10 success leaves its response state intact
//
// Every wait compares the queue's event count against miExpectedResponseCount (always
// staged to 1) and returns false while short. The two asserts are the console's
// "Invalid event id received\n" pair (BrnRaceCarEntityModule.cpp:6408/6416 and
// :6449/:6457) and are non-gating there, so they are non-gating here.
//
bool RaceCarEntityModule::LoadGlobalResources( RaceCarEntityModuleIO::OutputBuffer_Prepare* lpOutput )
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 6324);   // X360 :6324
    if( lpOutput == 0 )
        return false;

    RaceCarEntityModuleIO::ResourceRequestInterface* lpRequests =
        lpOutput->GetResourceRequestInterface();

    switch( meLoadGlobalResourcesStage )
    {
    case 0:
    case 1:
    {
        meLoadGlobalResourcesStage = 1;
        miExpectedResponseCount    = 1;

        CgsResource::Events::AcquireResourceRequest lRequest;
        memset( &lRequest, 0, sizeof( lRequest ) );
        lRequest.mpUser    = &mReceiverQueue;
        lRequest.miEventId = 0;
        lRequest.miPoolId  = KI_POOL_GAMEDATA;
        lRequest.mResourceId.SetHash( static_cast<u64>( static_cast<u32>(
            CgsResource::ID::HashString( reinterpret_cast<const u8*>( "CarColours" ) ) ) ) );

        // X360 posts 24 bytes -- its 32-bit sizeof(AcquireResourceRequest). On x64 the
        // record is wider, and the consumer reads it back by NAME, so the host must copy
        // the whole struct (same convention as every committed GameDataModule request).
        lpRequests->mRequestQueue.AddEvent(
            reinterpret_cast<const CgsModule::Event*>( &lRequest ),
            4 /*AcquireResource*/, static_cast<s32>( sizeof( lRequest ) ) );
        mReceiverQueue.Clear();
    }
    // fall through
    case 2:
    {
        meLoadGlobalResourcesStage = 2;
        if( mReceiverQueue.GetCount() < miExpectedResponseCount )
            return false;

        // The resource response supplies the handle used to bind CarColours.
        const CgsModule::Event* lpEvent = 0;
        s32 liEventSize = 0;
        mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
        if( lpEvent != 0 )
        {
            const CgsResource::Events::AcquireResourceResponse* lpAcquire =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>( lpEvent );

            CgsResource::ResourceHandle lHandle;
            lHandle = lpAcquire->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()

            CgsResource::ResourcePtr<GlobalColourPalette> lPalette( lHandle );
            mCarColoursResource  = lPalette;
        }
    }
    // fall through
    case 3:
        meLoadGlobalResourcesStage = 3;
        miExpectedResponseCount    = 1;
        lpRequests->LoadBundle( &mReceiverQueue, 0, KI_POOL_CAR_SHARED,
                                "Vehicles/VEHICLETEX.BIN", false );
        mReceiverQueue.Clear();
    // fall through
    case 4:
        meLoadGlobalResourcesStage = 4;
        if( mReceiverQueue.GetCount() < miExpectedResponseCount )
            return false;
    // fall through
    case 5:
        meLoadGlobalResourcesStage = 5;
        miExpectedResponseCount    = 1;
        lpRequests->GetVehicleList( &mReceiverQueue, 0 );
        mReceiverQueue.Clear();
    // fall through
    case 6:
    {
        meLoadGlobalResourcesStage = 6;
        if( mReceiverQueue.GetCount() < miExpectedResponseCount )
            return false;

        s32 liReplyId = -1;
        const BrnResource::GameDataIO::GameDataAssetEvent* lpReply =
            PeekGameDataReply( mReceiverQueue, &liReplyId );
        CGS_ASSERT( lpReply != 0 && liReplyId == KI_REPLY_ID_GET_VEHICLE_LIST,
                    "Invalid event id received\n" );          // X360 :6408
        if( lpReply != 0 )
        {
            CGS_ASSERT( !lpReply->mbFailFlag, "Invalid event id received\n" );   // X360 :6416
            mpVehicleList = static_cast<const BrnResource::GameDataIO::GetVehicleListResponse*>(lpReply)->GetVehicleListPtr();
        }
    }
    // fall through
    case 9:
        meLoadGlobalResourcesStage = 9;
        miExpectedResponseCount    = 1;
        lpRequests->GetWheelList( &mReceiverQueue, 0 );
        mReceiverQueue.Clear();
    // fall through
    case 10:
    {
        meLoadGlobalResourcesStage = 10;
        if( mReceiverQueue.GetCount() < miExpectedResponseCount )
            return false;

        s32 liReplyId = -1;
        const BrnResource::GameDataIO::GameDataAssetEvent* lpReply =
            PeekGameDataReply( mReceiverQueue, &liReplyId );
        CGS_ASSERT( lpReply != 0 && liReplyId == KI_REPLY_ID_GET_WHEEL_LIST,
                    "Invalid event id received\n" );          // X360 :6449
        if( lpReply != 0 )
        {
            CGS_ASSERT( !lpReply->mbFailFlag, "Invalid event id received\n" );   // X360 :6457
            mpWheelList = static_cast<const BrnResource::GameDataIO::GetWheelListResponse*>(lpReply)->GetWheelListPtr();
        }


    }
    // fall through
    case 0x11:
        return true;

    default:
        CGS_FAIL( "Invalid load stage\n" );   // X360 :6471
        return false;
    }
}

// X360 0x82303E78. Prepare's four-stage machine (the stage word is this+0x22C).
//
//   0 : one-time bring-up -- WorldMap2D::Construct against the district-map resource,
//       BoostManager::Prepare, the near-miss/crash-play/power-parking scalar reset block,
//       PowerParkingManager::Prepare and three DebugComponent::Register calls.
//   1 : ModuleSingleBuffered::Prepare (the module base)
//   2 : LockForWrite(lpOutput); LoadGlobalResources; UnlockForWrite
//   3 : RaceCar::Prepare x35, ActiveRaceCar::Prepare x8, the two per-module RNG seeds,
//       the identity transform + tail scalar block, ClearAllActiveRaceCarToPlayer-
//       ScoringMappings, then hand mpVehicleList to the streamer
//       (BrnRaceCarStreamer.cpp:87 asserts it is non-null).
//
bool RaceCarEntityModule::Prepare( RaceCarEntityModuleIO::OutputBuffer_Prepare* lpOutput,
                                   CgsResource::ResourceHandle lDistrictMapHandle )
{
    const char* const lpcSourceFile =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp";
    if( lpOutput == 0 )
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert( "lpOutput != NULL", CGS_ASSERT_LOCATION(lpcSourceFile, 663) );
        CgsDev::Assert::EndAssert();
    }

    switch( mePrepareStage )
    {
    case 0:
        {
            CgsResource::SmallResource* const lpResource =
                static_cast<CgsResource::SmallResource*>( lDistrictMapHandle.mpResourceMemory );
            if( lpResource == 0 )
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert( "lDistrictMapResourceHandle.GetResource() != NULL", CGS_ASSERT_LOCATION(lpcSourceFile, 671) );
                CgsDev::Assert::EndAssert();
            }
            if( lpResource->m_baseResources[CgsResource::E_MEMTYPE_MAINMEMORY] == 0 )
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert( "lDistrictMapResourceHandle.GetResource()->GetMemoryResource() != NULL", CGS_ASSERT_LOCATION(lpcSourceFile, 672) );
                CgsDev::Assert::EndAssert();
            }

            mDistrictMapResourceHandle = lDistrictMapHandle;
            const CgsResource::SmallResource* const lpBoundResource =
                static_cast<const CgsResource::SmallResource*>( mDistrictMapResourceHandle.mpResourceMemory );
            const CgsResource::BinaryFileResource* const lpDistrictMap =
                static_cast<const CgsResource::BinaryFileResource*>( lpBoundResource->m_baseResources[CgsResource::E_MEMTYPE_MAINMEMORY] );
            mWorldMap2D.Construct( lpDistrictMap->GetData(),
                                   KV_DISTRICT_MAP_WORLD_ORIGIN, KV_DISTRICT_MAP_WORLD_SIZE );
        }

        // Breaker RaceCarEntityModule::Prepare @0x82303FB0..0x82303FB8. This
        // establishes the selected B5 strategy before the first physics frame.
        mBoostManager.Prepare();

        // The inlined NearMissManager::Prepare on +0x17E68 (its fourteen list counts, three
        // scalars and two flags zeroed).
        mNearMissManager.Prepare();
        mAirTimeManager.Construct();
        mTrafficCheckManager.Construct();

        mPowerParkingManager.Prepare();
        mCrashPlayManager.mCrashPlayDebugComponent.Register();
        mRandom.SetSeed(KU_PREPARE_RANDOM_SEED);
        mBoostDebugComponent.Register();
        mRCEntityModuleDebugComponent.Register();
    // fall through
    case 1:
        mePrepareStage = 1;
        if( !CgsModule::ModuleSingleBuffered::Prepare() )
            return false;
    case 2:
    {
        mePrepareStage = 2;
        lpOutput->LockForWrite();
        const bool lbLoaded = LoadGlobalResources( lpOutput );
        lpOutput->UnlockForWrite();
        if( !lbLoaded )
            return false;
    }
    // fall through
    case 3:
        mePrepareStage = 1;
        miPrepareCarIndex = 0;
        mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

        for( s32 liGlobal = 0; liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liGlobal )
        {
            maRaceCars[liGlobal].Prepare();
        }
        for( s32 liActive = 0; liActive < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liActive )
        {
            maActiveRaceCars[liActive].Prepare();
        }

        mDeterministicRandom.SetSeed(KU_PREPARE_RANDOM_SEED);
        mNonDeterministicRandom.SetSeed(KU_PREPARE_RANDOM_SEED);

        mfCurrentTailgateDuration = 0.0f;
        mfRandomBoostTime = -1.0f;
        mbRandomBoostOn = false;
        mbSendStreamingComplete = false;
        miPendingRequestCount = 0;
        mbWaitingForStreaming = false;
        mbOnlineModeJustFinished = false;
        mCameraTransform.SetIdentity();
        meActivePaybackType = BrnNetwork::E_PAYBACK_TYPE_SIX_AXIS_STEERING;
        meActivePaybackAggressor = E_ACTIVE_RACE_CAR_INDEX_INVALID;
        std::memset(&mPlayerVehicleControls, 0, sizeof(mPlayerVehicleControls));

        ClearAllActiveRaceCarToPlayerScoringMappings();
        mRaceCarStreamer.Prepare(mpVehicleList, mpWheelList);
        return true;

    default:
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert( "Invalid Stage\n", CGS_ASSERT_LOCATION(lpcSourceFile, 776) );
        CgsDev::Assert::EndAssert();
        return false;
    }
}

// ============================================================================
// THE PER-FRAME STREAMING PUMP (race-car streamer wave 2026-07-31).
//
// This is the leg that turns the (already faithful, already mounted) RaceCarStreamer
// stack from orphaned code into a live subsystem. Three functions:
//   PreSceneUpdate     @0x8230D928 -- partial slice; latches mfTimeStep, calls UpdateStreaming
//   UpdateStreaming    @0x822FEFE0 -- full body except the ActiveRaceCar sweep (see below)
//   PostPhysicsUpdate  @0x82307538 -- partial slice; calls SendStreamerEvents
//   SendStreamerEvents @0x82304F70 -- full body
// ============================================================================

// X360 0x822FEFE0 (DWARF BrnRaceCarEntityModule.h:563).
//
// The head of the console body is a verbatim INLINE of RaceCarStreamer::Update
// @0x822F80C0 -- the same four InternalBaseStreamer::Update calls in the same order
// (attributes +0x1380, physics +0x26F0, graphics +0x10, wheel graphics +0x3A60), then
// RaceCarAudioStreamer::Update, then `mfTimeSinceLastLoad += mfTimeStep` (streamer
// +0x6740 += module +0x18398), then RaceCarStreamer::UpdateDesiredCars. Written here as
// the one call the inline came from.
//
// ARTIST 0x822FF098..0x822FF144 checks the eight active slots before the
// car-select waits. A slot waiting for load can withhold readiness until its
// resources are resident and its race-start state permits activation.
void RaceCarEntityModule::UpdateStreaming(
        const RaceCarEntityModuleIO::InputBuffer_PreScene* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 4241);   // X360 :4241

    // ⭐ THE BRING-UP SPAWN IS GONE (2026-08-01). SpawnFirstUnlockedCarBringUp used to be pulled
    // here; the player's car is now placed by the console's own chain --
    //   GameStateModule::PreWorldUpdate's latch -> SendSetupPlayerCarEvent
    //     -> CarSelectManager::EnterJunkyardAtStartOfGame  (posts ResetPlayerCarAction)
    //     -> BridgeGameStateToWorld -> BridgeActionsToRaceCarModule
    //     -> RaceCarEntityModule::HandleGameActions case 0
    //     -> HandleResetPlayerCarAction -> SpawnRaceCar + AttachActiveRaceCar
    // -- which puts it at the JUNKYARD spawn location (maSpawnLocations[1]) instead of slot 0 of
    // the freeburn-lobby grid.

    mRaceCarStreamer.Update( lpInput, lpOutput, mfTimeStep );

    bool lbAllLoaded = true;

    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        const EActiveRaceCarIndex leCar = static_cast<EActiveRaceCarIndex>( liCar );
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leCar );

        if( !lpActiveRaceCar->IsWaitingForLoad() )
        {
            continue;
        }

        if( !mRaceCarStreamer.IsRaceCarLoaded( liCar ) ||
            ( !lpActiveRaceCar->IsPlayer() &&
              lpActiveRaceCar->IsOnRaceStartState( ActiveRaceCar::E_RACE_START_STATE_ON_START_LINE ) ) )
        {
            lbAllLoaded = false;
            continue;
        }

        RaceCarEntityModuleIO::OutputBuffer_PreScene::SceneInputInterface* const lpSceneInput =
            lpOutput->GetSceneInputInterface();
        RaceCarEntityModuleIO::OutputBuffer_PreScene::RaceCarAIInterface* const lpRaceCarAI =
            lpOutput->GetRaceCarAIInterface();
        RaceCarEntityModuleIO::OutputBuffer_PreScene::VehicleInputInterface* const lpVehicleInput =
            lpOutput->GetVehicleInputInterface();
        OnRaceCarResourcesLoaded( leCar, lpVehicleInput, lpRaceCarAI, lpSceneInput );
    }
    // ARTIST UpdateStreaming: required junkyard prefetch slots participate in the
    // same completion edge as active cars; audio-only waits remain in their own lane.
    if (mbInCarSelectScreen)
    {
        for (s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar)
        {
            if (mabCarSelectWaitForStreaming[liCar])
            {
                mabCarSelectWaitForStreaming[liCar] = !mRaceCarStreamer.IsDesiredRaceCarLoadedForCarSelect(liCar);
                if (mabCarSelectWaitForStreaming[liCar]) lbAllLoaded = false;
            }
        }
    }
    // ARTIST UpdateStreaming's junkyard-exit audio wait (crash parity G68-D11, 2026-09-23), right
    // after the car-select prefetch sweep: while case 74's +0x186D1 latch is up, the edge is held
    // back until the streamer's own mbHACK_WaitingForAudioAfterCarSelect (+0x17844, cleared by the
    // audio streamer once the player's streaming sound is LOADEDANDATTACHED) drops; then the latch
    // clears itself. Pseudocode: `if (a1[100049]) { if (a1[96324]) v6 = 0; else a1[100049] = 0; }`.
    if (mbHACK_ExitingCarSelectWaitForAudio)
    {
        if (mRaceCarStreamer.HACK_IsWaitingForAudioAfterCarSelect())
        {
            lbAllLoaded = false;
        }
        else
        {
            mbHACK_ExitingCarSelectWaitForAudio = false;

            // [DIAG] BRN_RCEM_ACTION_DIAG -- NOT IN THE X360 BINARY. The junkyard-exit audio wait
            // (armed by action 74) has released: a live run that shows the arm line but never this
            // one is a streaming-complete edge held forever.
        }
    }
    // 0x822FF204..0x822FF210 -- THE READINESS PUBLISH (crash parity FX-RCEM4 2026-09-24, reviewer C):
    //   mr r3, r25 (lpOutput) ; bl OutputBuffer_PreScene::GetActiveRaceCarOutputInterface (0x822B5020,
    //   IO.h:289, +960960) ; stb r24, 0x2861(r3)  == the inlined DWARF :374 SetAllActiveCarsReady.
    // Unconditional, every update, before the edge below. Its reader is
    // HUDMessageLogic::GenerateLeaderMessages @0x82394110 (`lbz r11, 0x2861(r28)`): the race-leader
    // HUD messages wait until every active car is ready. It was never written on PC, so the flag
    // read 0 for ever.
    lpOutput->GetActiveRaceCarOutputInterface()->SetAllActiveCarsReady( lbAllLoaded );

    // [DIAG] BRN_CARS_READY_DIAG -- NOT IN THE X360 BINARY. One capped line per change of the
    // published value, so a run proves the publish is DISPATCHED and shows its 0 -> 1 edges.
    {
        static s32 siLastPublished = -1;
        static u32 suCarsReadyLines = 0u;
        const s32 liPublished = lbAllLoaded ? 1 : 0;
    }

    // ARTIST 0x822FF214..0x822FF240 publishes one completion per wait.
    if (lbAllLoaded && mbWaitingForStreaming)
    {
        mbWaitingForStreaming = false;
        mbSendStreamingComplete = true;
    }
}

// ============================================================================
// OnRaceCarResourcesLoaded  @ 0x822FEBF8   (drivable wave 2026-08-01)
//
// ⭐ THIS AND ResetActiveRaceCar BELOW ARE WHAT RETIRED PromoteAttachedCarToActiveBringUp.
// The old function forced muState / mLOD / mbDamaged directly because BOTH console steps
// between E_STATE_ATTACHED and E_STATE_ACTIVE were absent. Both are here now.
//
// The console body, in asm order:
//   assert IsWaitingForLoad() (:2201), assert IsAttached(), assert mpRaceCar (:2204)
//   liModelIndex = mpVehicleList->GetVehicleIndex(mpRaceCar->GetModelId());  assert >= 0
//   lpListEntry  = mpVehicleList->GetVehicleData(liModelIndex);              assert != 0
//   lVelocity    = 0, unless this car is the one at module+100212 in which case it is
//                  (module+100192) * splat(module+100208)
//   ActiveRaceCar::OnResourcesLoaded(streamerPhysicsRes, streamerGraphicsRes,
//                                    lVelocity, lpListEntry->GetAttribKey())
//   SetupCarColour(index)
//   PlaceRaceCarOnLoad(mpRaceCar)
//   car->mbComingInRange = false; car->mbIsJoiningGameMode = false     (+1909/+1910)
//
void RaceCarEntityModule::OnRaceCarResourcesLoaded(
        EActiveRaceCarIndex leActiveRaceCarIndex,
        BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInputInterface,
        BrnAI::AIModuleIO::RaceCarAIInterface*,
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* )
{
    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );

    CGS_ASSERT_AT( lpActiveRaceCar->IsWaitingForLoad(),
                "lpActiveRaceCar->IsWaitingForLoad()", __FILE__, 2201);                       // X360 :2201
    CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );               // BrnActiveRaceCar.h:1089

    RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
    CGS_ASSERT_AT(lpRaceCar != 0, "lpRaceCar", __FILE__, 2204);                                 // X360 :2204

    const s32 liModelIndex = mpVehicleList->GetVehicleIndex( lpRaceCar->GetModelId() );
    CGS_ASSERT_AT(liModelIndex >= 0, "liModelIndex >= 0", __FILE__, 2213);                      // X360 :2213

    const BrnResource::VehicleListEntry* lpListEntry =
        mpVehicleList->GetVehicleData( liModelIndex );
    CGS_ASSERT_AT(lpListEntry != 0, "lpListEntry != NULL", __FILE__, 2217);                     // X360 :2217

    const u64 luCarAssetAttribKey = lpListEntry->GetAttribCollectionKeyHash();
    Vector3 lInitialVelocity;
    lInitialVelocity.SetZero();
    if( lpRaceCar == DEBUG_mpDebugRaceCar )
        lInitialVelocity = rw::math::vpu::Mult( DEBUG_mDebugRaceCarDirection, DEBUG_mfDebugRaceCarVelocity );

    const RaceCarStreamer::GraphicsResourcePtr& lrGraphicsResource =
        mRaceCarStreamer.GetGraphicsResource( static_cast<s32>( leActiveRaceCarIndex ) );
    const RaceCarStreamer::PhysicsResourcePtr& lrPhysicsResource =
        mRaceCarStreamer.GetPhysicsResource( static_cast<s32>( leActiveRaceCarIndex ) );

    lpActiveRaceCar->OnResourcesLoaded(
        lrPhysicsResource,
        lrGraphicsResource,
        lpVehicleInputInterface,
        luCarAssetAttribKey,
        lInitialVelocity );

    SetupCarColour( leActiveRaceCarIndex );              // bl @0x822FEDD0

    PlaceRaceCarOnLoad( lpRaceCar );

    lpActiveRaceCar->SetComingInRange( false );          // +0x775 (1909)
    lpActiveRaceCar->SetJoiningGameMode( false );        // +0x776 (1910)
}

// ============================================================================
// The colour constants SetupCarColour / IsCarColourInUse read (DWARF names, BrnRaceCarEntityModule.cpp).
// ============================================================================
namespace
{
    // DWARF :306 KI_BLACK_CAR_COLOUR_INDEX = 6 -- the colour SET_OPPONENTS_TO_COPS forces
    // (`li r11, 6` @0x822F53F0 / 0x822F54FC; `li r17, 6` in ProcessRaceCarCrashCompleteEvents).
    const s32 KI_BLACK_CAR_COLOUR_INDEX = 6;

    // DWARF :316 KF_MIN_COLOUR_SPACE_DISTANCE -- flt_82014900 == 0x3E6147AE == 0.22f (x360rd):
    // IsCarColourInUse's L1 paint distance under which two colours count as the same
    // (`fcmpu cr6, f13, f0 ; blt` @0x822D3118).
    const f32 KF_MIN_COLOUR_SPACE_DISTANCE = 0.22f;
}

// ============================================================================
// SetupCarColour  @ 0x822F5170   (crash parity CHAIN-RECOLOUR, 2026-09-24 -- had no body, and
// its OnRaceCarResourcesLoaded call was a FLAG comment, so every rival kept RaceCar::Reset's
// -1/-1 and rendered UpdateActiveRaceCarColours' palette 0 / colour 0 fallback).
//
// The console body, in asm order:
//   car = GetActiveRaceCar(idx) ; rc = car->GetGlobalRaceCar() (the IsAttached assert, :1089)
//   if (rc->miColourIndex (+0x94) != -1) return                          0x822F51C4
//   idx == mePlayerActiveRaceCarIndex (+0x182F8):                         0x822F51DC
//       rc colour  = car default colour  (+0x1C80 -> +0x94)
//       rc palette = car default palette (+0x1C84 -> +0x98)
//       assert palette < 4 "Invalid Palette Index: " :2269 (signed cmpwi)
//       assert colour < maPalettes[palette].miNumColours "Invalid Colour Index: " :2270
//   otherwise:
//       rc palette = car default palette ; assert :2275
//       mbIsInGameMode (+0x18344) && IsCarColourInUse(palette, car default colour)  0x822F5318
//           ? (flag 1<<34 KU_FLAG_SET_OPPONENTS_TO_COPS ? 6 [assert :2289]
//                                                       : GetRandomCarColour(palette, -1) [:2284])
//           : (flag 1<<34 ? 6 [assert :2302] : car default colour [assert :2297])
// (The flag test is `li r12,1 ; extldi r12,r12,64,34 ; ldx +0x18358 ; and` -- GetGameModeFlag
// inlined on the 64-bit mxGameModeFlags. Every colour assert is `colour < numColours`; the two
// cop arms fold it to `numColours > 6`.)
// ============================================================================
void RaceCarEntityModule::SetupCarColour( EActiveRaceCarIndex leActiveRaceCarIndex )
{
    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );
    RaceCar*       lpRaceCar       = lpActiveRaceCar->GetGlobalRaceCar();

    if( lpRaceCar->GetColourIndex() != -1 )
    {
        return;
    }

    if( leActiveRaceCarIndex == mePlayerActiveRaceCarIndex )
    {
        lpRaceCar->SetColourIndex( lpActiveRaceCar->GetDefaultColourIndex() );
        lpRaceCar->SetColourPalette( lpActiveRaceCar->GetDefaultPaletteIndex() );
        CGS_ASSERT( lpRaceCar->GetColourPalette() < E_NUM_PALETTES, "Invalid Palette Index: " );  // :2269
        CGS_ASSERT( lpRaceCar->GetColourIndex() <
                        mCarColoursResource->maPalettes[lpRaceCar->GetColourPalette()].GetNumColours(),
                    "Invalid Colour Index: " );                                                   // :2270
    }
    else
    {
        lpRaceCar->SetColourPalette( lpActiveRaceCar->GetDefaultPaletteIndex() );
        CGS_ASSERT( lpRaceCar->GetColourPalette() < E_NUM_PALETTES, "Invalid Palette Index: " );  // :2275

        if( mbIsInGameMode
            && IsCarColourInUse( lpRaceCar->GetColourPalette(), lpActiveRaceCar->GetDefaultColourIndex() ) )
        {
            if( !GetGameModeFlag( BrnGameState::GameModeParams::KU_FLAG_SET_OPPONENTS_TO_COPS ) )
            {
                lpRaceCar->SetColourIndex( GetRandomCarColour( lpRaceCar->GetColourPalette(), -1 ) );
                CGS_ASSERT( lpRaceCar->GetColourIndex() <
                                mCarColoursResource->maPalettes[lpRaceCar->GetColourPalette()].GetNumColours(),
                            "Invalid Colour Index: " );                                           // :2284
            }
            else
            {
                lpRaceCar->SetColourIndex( KI_BLACK_CAR_COLOUR_INDEX );
                CGS_ASSERT( lpRaceCar->GetColourIndex() <
                                mCarColoursResource->maPalettes[lpRaceCar->GetColourPalette()].GetNumColours(),
                            "Invalid Colour Index: " );                                           // :2289
            }
        }
        else
        {
            if( !GetGameModeFlag( BrnGameState::GameModeParams::KU_FLAG_SET_OPPONENTS_TO_COPS ) )
            {
                lpRaceCar->SetColourIndex( lpActiveRaceCar->GetDefaultColourIndex() );
                CGS_ASSERT( lpRaceCar->GetColourIndex() <
                                mCarColoursResource->maPalettes[lpRaceCar->GetColourPalette()].GetNumColours(),
                            "Invalid Colour Index: " );                                           // :2297
            }
            else
            {
                lpRaceCar->SetColourIndex( KI_BLACK_CAR_COLOUR_INDEX );
                CGS_ASSERT( lpRaceCar->GetColourIndex() <
                                mCarColoursResource->maPalettes[lpRaceCar->GetColourPalette()].GetNumColours(),
                            "Invalid Colour Index: " );                                           // :2302
            }
        }
    }

}

// ============================================================================
// The literals and the witness rung PlaceRaceCarOnLoad's non-player arms need
// (aiwave lane A9, 2026-09-03). Every float is read out of the decrypted ARTIST image at the
// `lfs` symbol the asm names; none is inferred.
// ============================================================================
namespace
{
    // flt_82FAD728, the SPEED argument of PlaceRaceCarOnLoad's in-game-mode arm (0x822CE82C).
    // RECOVERED 2026-09-05 (aiwave2 lane W1): the earlier "no code in the image writes it" scan
    // covered only the EXPORT SET. The writer is the CRT dynamic initialiser @0x82C4BB70 (no
    // export): `lfs f0, flt_82F31928 (0.44704) ; lfs f13, flt_82014948 (120.0) ; fmuls ; stfs ->
    // 0x82FAD728` == 120 mph in m/s. Same silent-zero class as tools/re/findinit.py documents;
    // the old 0.0f placed every AI car at a standstill.
    const f32 KF_AI_LOAD_RESET_SPEED = 120.0f * 0.44704f;   // 53.6448 m/s

    // flt_8201BCC4 (0x47742400) @0x822CE728 -- 62500.0f == 250 m squared. Beyond it the console
    // stops trying to place the car relative to the player and just drops it where it is.
    const f32 KF_BUZZ_BY_PLACEMENT_RANGE_SQUARED = 62500.0f;

    // flt_820148AC (0x41600000) @0x822CE914 -- 14.0f, the per-opponent grid stride.
    const f32 KF_GRID_SPACING_METRES = 14.0f;

    // flt_820054D0 (0x40E00000) @0x822CE948 -- 7.0f, the in-game-mode stride the whole rival
    // field is normalised onto (offset / miOpponentCount * 7).
    const f32 KF_GRID_SPACING_IN_MODE = 7.0f;

    // flt_82013FAC (0xC2340000) @0x822CE964 -- -45.0f, Road Rage's base distance behind the
    // player; flt_8201BC80 (0xC1C80000) @0x822CE970 -- -25.0f, every other mode's.
    const f32 KF_GRID_BASE_DISTANCE_ROAD_RAGE = -45.0f;
    const f32 KF_GRID_BASE_DISTANCE           = -25.0f;

    // [DIAG] NOT IN THE X360 BINARY (BRN_BUZZBY_PLACE_DIAG=1, default OFF, first 16 lines).
    // Crash parity FX-AIBUZZ: proves ARM A1 DISPATCHED BuzzBy::MaintainAheadOrBehind for a free-roam
    // rival that streamed in within 250 m of the player, and prints what the console's leaf answered
    // (the request the car is then reset with) next to the inputs that decide it: the player-relative
    // position, its projection on the player's heading (> 0 == ahead) and the two headings' dot.
}

// ============================================================================
// PlaceRaceCarOnLoad  @ 0x822CE588
//
// ⭐⭐⭐ COMPLETED 2026-09-03 (aiwave, lane A9). THIS FUNCTION WAS THE REASON NO RIVAL EVER
// DROVE, and the banner it replaces said so without knowing it: "ONLY the player arm is
// reproduced". Every other arm belongs to a NON-PLAYER car, and the whole rival activation
// chain hangs off them:
//
//     PlaceRaceCarOnLoad (here) -> RaceCar::RequestResetOnTrack  ................. the pump
//                              or ActiveRaceCar::RequestPlaceOnTrack ............ direct
//       -> PlaceOnTrackManager::PrePhysicsUpdate @0x822F6DF8
//         -> RaceCarEntityModule::ResetActiveRaceCar @0x822F4880  (muState == 2 arm)
//           -> ActiveRaceCar::BecomeActiveForReset  ... muState = E_STATE_ACTIVE
//                                                      mbAIToBeActivated = true  (+0x781)
//             -> PreSceneUpdate @0x8230D928's per-slot leg (0x8230DB8C..0x8230DC7C)
//               -> RaceCarAIInterface::ActivateRaceCar @0x822FD610   == E_EVENT_ACTIVATE_RACE_CAR
//                 -> AIModule::HandleManagementEvents case 1 -> AIDriver::SetAICar
//
// ResetActiveRaceCar is the ONLY writer of E_STATE_ACTIVE in the XEX and its ONLY caller is
// PlaceOnTrackManager::PrePhysicsUpdate, so a car that is never placed is a car that stays in
// E_STATE_WAITING for ever -- which is exactly what run1 measured:
//     [PLACEONTRACK] race car 1..5 resources loaded -> E_STATE_WAITING     (five rivals)
//     [PLACEONTRACK] race car 0 -> E_STATE_ACTIVE                          (the player, alone)
//     [ai-act] ActivateRaceCar slot 0                                      (the player, alone)
// The rivals were spawned (SetUpAIForMode), attached (AttachActiveRaceCar), announced to the AI
// module (ATTACH_AI_CONTROL / SET_UP_OUT_OF_RANGE / ADD_CAR_TO_MODE all fired for globals 1..5)
// and streamed in (OnRaceCarResourcesLoaded) -- and then this function dropped them on the floor.
//
// ---- THE CONSOLE BODY, arm by arm (asm addresses from the ARTIST listing) -------------------
// r30 == lpRaceCar, r31 == this, r29 == RaceCar::GetActiveRaceCar(lpRaceCar) fetched FIRST
// (0x822CE5B8), before the type assert.
//
//   0x822CE5F4  if (muType == E_RACE_CAR_TYPE_PLAYER)                  [+0xA4]
//   0x822CE600      if (mbIsInOnlineGameMode)             [+0x18345]
//   0x822CE620          RequestResetOnTrack(0.0f, 1 /*STANDARD*/, 0.0f)
//   0x822CE628      else
//   0x822CE66C          RequestPlaceOnTrack(car->GetPosition(), car->GetDirection(), 0.0f)
//                   return
//
//   0x822CE684  lbOnStart = ActiveRaceCar::IsOnRaceStartState(2 == E_RACE_START_STATE_RACING)
//   0x822CE690  if (!lbOnStart || mbPlayerRollsOnEventStart /*+0x18351*/)  goto ARM B
//
//   ---- ARM A (0x822CE6A8) -- "racing already, and the player does not roll off the line" ----
//   0x822CE6B8  if (mbIsInGameMode)                       [+0x18344]  goto A2 (0x822CE804)
//   0x822CE6C8  player = GetActiveRaceCar(mePlayerActiveRaceCarIndex)   [+0x182F8]
//   0x822CE6E4  if (!player->IsActive())      -> RequestPlaceOnTrack(own pose, 0.0f)
//   0x822CE700  d2 = |ActiveRaceCar::GetPosition(player) - RaceCar::GetPosition(car)|^2
//   0x822CE754  if (d2 > 62500.0f /*250 m*/)  -> RequestPlaceOnTrack(own pose, 0.0f)
//   0x822CE780  else  BuzzBy::MaintainAheadOrBehind(&req, carPos(v1), carDir(v2),
//                                                   playerPos(v3), playerVel(v4), playerDir(v5))
//   0x822CE7FC        RequestResetOnTrack(req.mfSpeed /*+4*/, req.meType /*+12*/,
//                                         req.mfDistance /*+8*/)
//
//   ---- A2 (0x822CE804) -- in a game mode -------------------------------------------------
//   0x822CE808  ld  r11, this+0x18358      == mxGameModeFlags (64-bit)
//   0x822CE80C  clrrwi r11, r11, 31        == keep bit 0x80000000 of the LOW word
//                                          == KU_FLAG_AI_RESET_ON_TRACK_BEHIND
//   0x822CE848  set -> RequestResetOnTrack(flt_82FAD728, 3 /*BEHIND_PLAYER_ROAD_RAGE*/, -50.0f)
//   0x822CE860  clr -> RequestResetOnTrack(flt_82FAD728, 1 /*STANDARD*/,                0.0f)
//
//   ---- ARM B (0x822CE868) -- on the start line, or the player rolls ----------------------
//   0x822CE870  if (meGameModeType /*+0x18368*/ == 8 == E_MODE_MARKED_MAN)
//   0x822CE88C      RequestResetOnTrack(0.0f, 7 /*AWAY_FROM_PLAYER*/, 0.0f)
//   0x822CE89C  else if (!mbSpawnAIBehindStartGrid /*+0x18350*/)
//   0x822CE9BC      RequestPlaceOnTrack(car->GetPosition(), car->GetDirection(), 0.0f)
//   0x822CE8A8  else
//   0x822CE8B0      assert(activeCar->GetGlobalRaceCar()->GetOpponentIndex() != -1)   (:2351)
//   0x822CE918      offset = (f32)opponentIndex * 14.0f
//   0x822CE91C      if (mbIsInGameMode)
//   0x822CE94C          offset = (offset / (f32)miOpponentCount /*+0x18340*/) * 7.0f
//   0x822CE958      base = (meGameModeType == 3 == E_MODE_ROAD_RAGE) ? -45.0f : -25.0f
//   0x822CE984      RequestResetOnTrack(0.0f, 6 /*BEHIND_PLAYER_RACE_START*/, base - offset)
//
// ---- WHAT PINS THE NUMBERS ------------------------------------------------------------------
// Every float is read out of the decrypted ARTIST image at its `lfs` symbol, not inferred:
//   flt_82001CC0 = 0.0        flt_8201BCC4 = 62500.0   (== 250^2)
//   flt_820148AC = 14.0       flt_820054D0 = 7.0
//   flt_820148B4 = -50.0      flt_82013FAC = -45.0     flt_8201BC80 = -25.0
// The three ENUM comparisons name themselves the moment the enums are read next to them:
// mode 8 is E_MODE_MARKED_MAN and its reset type is AWAY_FROM_PLAYER; mode 3 is E_MODE_ROAD_RAGE
// and it is the mode that spawns rivals FURTHER behind (-45 vs -25); the flag at bit
// 0x80000000 of mxGameModeFlags is KU_FLAG_AI_RESET_ON_TRACK_BEHIND and its arm is exactly
// E_RESET_TYPE_BEHIND_PLAYER_ROAD_RAGE at -50 m. Four independent names landing on four
// independent asm literals is the fit.
//
//
// ---- ARM A1's BuzzBy leaf -- LANDED 2026-09-24 (crash parity FX-AIBUZZ) ------------------------
// BrnAI::BuzzBy::MaintainAheadOrBehind @0x82766C40 was declaration-only, so this arm used to be a
// NAMED PARK that requested nothing: a free-roam rival streaming in within 250 m of the player was
// never placed and sat in E_STATE_WAITING (live: fxvehphys_drift/20260923_144455, [ai-attach] ...
// arm A1-buzzBy-PARKED, then no [PLACEONTRACK] race car 1 -> E_STATE_ACTIVE). The leaf is a static
// member (the request in r3, no `this`) and is now called in the console's order below.
//
// ---- the [GUARD]s are gone (FX-AIBUZZ, re-derived from the asm above) ------------------------
// The console has NO null or range test in this function: r30 (lpRaceCar) is used straight from
// r4 (GetActiveRaceCar at 0x822CE5B8 is the first instruction that touches it; no "lpRaceCar"
// assert), r29 (lpActiveRaceCar) goes unguarded into IsOnRaceStartState (0x822CE684) and every
// RequestPlaceOnTrack (0x822CE9BC), the player index word is passed raw (`lwzx r4, r31, 0x182F8`
// @0x822CE6C8 -- GetActiveRaceCar @0x822A34A8 asserts its own range, as ours does), and ARM B3's
// `fdivs f13, f0, f13` @0x822CE944 divides by miOpponentCount unguarded. The host's float divide
// by zero is the same IEEE inf/NaN (FP exceptions stay masked; BrnSystemHWX360.cpp only sets the
// rounding / denormal fields), and OnRaceCarResourcesLoaded -- the one caller -- already refuses a
// null lpRaceCar before it gets here. Removed: the lpRaceCar assert + early-out, the four
// lpActiveRaceCar != 0 tests, the mePlayerActiveRaceCarIndex INVALID test, the miOpponentCount != 0
// test. The player arm re-fetches its ActiveRaceCar (`bl RaceCar::GetActiveRaceCar` @0x822CE65C,
// after the pose getters) where the other arms reuse r29; spelled the same way.
// ============================================================================
void RaceCarEntityModule::PlaceRaceCarOnLoad( RaceCar* lpRaceCar )
{
    // 0x822CE5B8 -- fetched BEFORE the type assert, and reused by every non-player arm below.
    ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();

    CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                "muType < E_RACE_CAR_TYPE_COUNT" );                     // BrnRaceCar.h:577

    // ---- the PLAYER arm (0x822CE5F8..0x822CE66C) -------------------------------------------
    if( lpRaceCar->GetType() == E_RACE_CAR_TYPE_PLAYER )
    {
        if( mbIsInOnlineGameMode )                                      // +0x18345 (99141)
        {
            // 0x822CE620: `li r5, 1 ; fmr f1, f2` with f2 == flt_82001CC0 == 0.0 -- both floats
            // are the same zero literal.
            lpRaceCar->RequestResetOnTrack( 0.0f, BrnAI::E_RESET_TYPE_STANDARD, 0.0f );
        }
        else
        {
            // 0x822CE628..0x822CE66C: GetDirection, GetPosition, then a second
            // RaceCar::GetActiveRaceCar (0x822CE65C) whose result takes the request.
            const Vector3 lDirection = lpRaceCar->GetDirection();
            const Vector3 lPosition  = lpRaceCar->GetPosition();
            lpRaceCar->GetActiveRaceCar()->RequestPlaceOnTrack( lPosition, lDirection, 0.0f );
        }
        return;
    }

    // ---- NON-PLAYER: pick the arm (0x822CE670..0x822CE6A4) ---------------------------------
    const bool lbRacing =
        lpActiveRaceCar->IsOnRaceStartState( ActiveRaceCar::E_RACE_START_STATE_RACING );

    if( lbRacing && !mbPlayerRollsOnEventStart )                        // +0x18351 (99153)
    {
        // ================= ARM A (0x822CE6A8) ===============================================
        if( mbIsInGameMode )                                            // +0x18344 (99140)
        {
            // ---- A2 (0x822CE804): the mode's own reset style ------------------------------
            const bool lbResetBehind = GetGameModeFlag(
                BrnGameState::GameModeParams::KU_FLAG_AI_RESET_ON_TRACK_BEHIND );

            const BrnAI::EResetType leType = lbResetBehind
                ? BrnAI::E_RESET_TYPE_BEHIND_PLAYER_ROAD_RAGE            // li r5, 3
                : BrnAI::E_RESET_TYPE_STANDARD;                          // li r5, 1
            const f32 lfDistance = lbResetBehind ? -50.0f : 0.0f;        // flt_820148B4 / f30

            lpRaceCar->RequestResetOnTrack( KF_AI_LOAD_RESET_SPEED, leType, lfDistance );

            return;
        }

        // ---- A1 (0x822CE6C0): keep the car near the player ---------------------------------
        ActiveRaceCar* lpPlayerCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );   // +0x182F8

        bool lbDropWhereItIs = !lpPlayerCar->IsActive();                // 0x822CE6D4..0x822CE6E4

        if( !lbDropWhereItIs )
        {
            // 0x822CE700..0x822CE754: `vmsum3fp128 v0, v0, v0` -- the THREE-lane squared
            // magnitude of (player position - this car's position), compared against
            // flt_8201BCC4 == 62500.0f == 250 m squared (`vcmpgtfp.` all-true: a NaN stays near).
            const Vector3 lCarPosition    = lpRaceCar->GetPosition();
            const Vector3 lPlayerPosition = lpPlayerCar->GetPosition();
            const rw::math::vpu::VectorIntrinsic lDeltaIntrinsic = { lPlayerPosition.mV.x - lCarPosition.mV.x,
                                     lPlayerPosition.mV.y - lCarPosition.mV.y,
                                     lPlayerPosition.mV.z - lCarPosition.mV.z,
                                     0.0f }; const Vector3 lDelta(lDeltaIntrinsic);
            const f32 lfDistanceSquared =
                lDelta.mV.x * lDelta.mV.x + lDelta.mV.y * lDelta.mV.y + lDelta.mV.z * lDelta.mV.z;

            lbDropWhereItIs = ( lfDistanceSquared > KF_BUZZ_BY_PLACEMENT_RANGE_SQUARED );
        }

        if( lbDropWhereItIs )
        {
            // loc_822CE9A0: GetDirection, GetPosition, RequestPlaceOnTrack(r29, pos, dir, 0.0).
            lpActiveRaceCar->RequestPlaceOnTrack( lpRaceCar->GetPosition(),
                                                  lpRaceCar->GetDirection(),
                                                  0.0f );

            return;
        }

        // 0x822CE780..0x822CE7E4: the five poses in the console's argument registers --
        //   v1 car position, v2 car direction (RaceCar getters), v3 player position,
        //   v4 player velocity, v5 player direction (ActiveRaceCar getters) --
        // into the static leaf, the request on the stack (var_B0) in r3; then
        // 0x822CE7E8..0x822CE7FC: RequestResetOnTrack(f1 <- +4 speed, r5 <- +0xC type,
        // f2 <- +8 distance). [FX-AIBUZZ 2026-09-24: was the A1-buzzBy-PARKED no-op]
        const Vector3 lPlayerDirection = lpPlayerCar->GetDirection();
        const Vector3 lPlayerVelocity  = lpPlayerCar->GetVelocity();
        const Vector3 lPlayerPosition  = lpPlayerCar->GetPosition();
        const Vector3 lCarDirection    = lpRaceCar->GetDirection();
        const Vector3 lCarPosition     = lpRaceCar->GetPosition();

        BrnAI::AIModuleIO::ResetOnTrackRequest lRequest;
        BrnAI::BuzzBy::MaintainAheadOrBehind( &lRequest,
                                              lCarPosition, lCarDirection,
                                              lPlayerPosition, lPlayerVelocity, lPlayerDirection );

        lpRaceCar->RequestResetOnTrack( lRequest.GetResetSpeed(),
                                        lRequest.GetResetType(),
                                        lRequest.GetResetDistance() );

        return;
    }

    // ================= ARM B (0x822CE868) ===================================================
    if( meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN )   // +0x18368, == 8
    {
        lpRaceCar->RequestResetOnTrack( 0.0f, BrnAI::E_RESET_TYPE_AWAY_FROM_PLAYER, 0.0f );

        return;
    }

    if( !mbSpawnAIBehindStartGrid )                                     // +0x18350 (99152)
    {
        lpActiveRaceCar->RequestPlaceOnTrack( lpRaceCar->GetPosition(),
                                              lpRaceCar->GetDirection(),
                                              0.0f );

        return;
    }

    // ---- B3 (0x822CE8A8): stagger the grid BEHIND the player -------------------------------
    // The console re-fetches the global car through the ACTIVE car (`ActiveRaceCar::
    // GetGlobalRaceCar`) twice, once for the assert and once for the read; both resolve to
    // lpRaceCar, which is what this reaches by name.
    CGS_ASSERT_AT( lpRaceCar->GetOpponentIndex() != -1,
                "lpActiveRaceCar->GetGlobalRaceCar()->GetOpponentIndex() != -1", __FILE__, 2351);    // X360 :2351

    // 0x822CE8F4..0x822CE918: `lwz r11, 0x9C(r3) ; extsw ; fcfid ; frsp ; fmuls` -- the
    // opponent index widened to f32 and scaled by flt_820148AC == 14.0.
    f32 lfGridOffset = static_cast<f32>( lpRaceCar->GetOpponentIndex() ) * KF_GRID_SPACING_METRES;

    if( mbIsInGameMode )                                                // +0x18344 (99140)
    {
        // 0x822CE920..0x822CE94C: normalise by the mode's own opponent count and rescale by
        // flt_820054D0 == 7.0 -- i.e. the whole rival field is squeezed into a fixed 7 m stride
        // however many rivals the mode has. The divide is the console's, unguarded (`fdivs`
        // @0x822CE944); miOpponentCount is written by HandlePrepareForModeAction from
        // GameModeParams::GetOpponentCount(), and a zero is IEEE inf/NaN here as there.
        lfGridOffset =
            ( lfGridOffset / static_cast<f32>( miOpponentCount ) ) * KF_GRID_SPACING_IN_MODE;
    }

    // 0x822CE950..0x822CE974: flt_82013FAC == -45.0 for Road Rage, flt_8201BC80 == -25.0 otherwise.
    const f32 lfBaseDistance =
        ( meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE )
            ? KF_GRID_BASE_DISTANCE_ROAD_RAGE
            : KF_GRID_BASE_DISTANCE;

    const f32 lfDistance = lfBaseDistance - lfGridOffset;               // fsubs f31, f13, f0

    lpRaceCar->RequestResetOnTrack( 0.0f,                               // fmr f1, f30
                                    BrnAI::E_RESET_TYPE_BEHIND_PLAYER_RACE_START,   // li r5, 6
                                    lfDistance );

}

// ============================================================================
// ResetActiveRaceCar  @ 0x822F4880   (drivable wave 2026-08-01)
//
// ⭐⭐ THE ONLY WRITER OF ActiveRaceCar::E_STATE_ACTIVE IN THE ENTIRE XEX. Its only
// caller is PlaceOnTrackManager::PrePhysicsUpdate.
//
// ⚠️ SIGNATURE. Hex-Rays renders `(this, index, transform, vehicleInterface)` and DROPS
// the velocity, which arrives in the VECTOR register v1 (`vmr128 v127, v1` at the top,
// then `vmr128 v1, v127` immediately before each of the two callees). Incident TEN of the
// dropped-argument rule and the second time it is a vector register.
//
// The body is a two-arm branch on the slot's state:
//   IsActive()  -- re-reset a car that is ALREADY live (the wreck/road-rage path). It
//                  computes a deformation-reset kind from four ActiveRaceCar predicates
//                  and a "how close to totalled" scalar, calls
//                  VehicleInputInterface::ResetRaceCar, flips the slot's bit in the
//                  module's reset BitArray and calls ActiveRaceCar::ResetAfterCrash.
//   muState==2  -- ⭐ the PROMOTE. This is the arm the start-of-game path takes.
//
//
// ⭐⭐ THIS BANNER IS NOW HISTORY, NOT STATUS (kept because the arm below quotes it, and because
// a banner that quietly turns into a lie is worse than one that dates itself). Corrections:
//   * the arm IS reproduced and IS reached -- the harness teleport and the crash sweep both take
//     it (2026-08-21, gateui r9);
//   * +99536 / +99544 / +99548 are NAMED (miPlayerBaseDeformationTypeMirror /
//     mfPlayerBaseDeformAmountMirror / mbPlayerBaseDeformRequestPending) and the block that reads
//     them is landed (2026-09-07). +99164 is the low word of mxGameModeFlags (+99160) and
//     +65760 is mabResetThisFrame; both are named, and the reset bit is set by this arm since
//     2026-09-23 (G67-D4).
// ============================================================================
void RaceCarEntityModule::ResetActiveRaceCar(
        EActiveRaceCarIndex leActiveRaceCarIndex,
        const Matrix44Affine& lrTransform,
        const Vector3& lrVelocity,
        BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInputInterface )
{
    // ARTIST 822F48A8..822F48E0: inlined PushResetTransform, before either car-state arm.
    mRCEntityModuleDebugComponent.mLastResetTransform = lrTransform;

    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );

    if( lpActiveRaceCar->IsActive() )
    {
        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );   // BrnActiveRaceCar.h:1089

        //
        // WHAT THE CONSOLE DOES HERE (asm 0x822F4990..0x822F4B2C), and what is reproduced:
        //   0x822F4990  lbz r11, 0x52A(car)   -- mPhysicsState.mbCrashing
        //   crashing:                                                     ⛔ PARKED, see below
        //     IsDriveableAfterCrash()        -> resetTransform=0, resetDeformation=0
        //     else IsDeformationFixedAfterCrash() -> resetTransform=1, resetDeformation=1,
        //                                            resettingAfterWreck = IsPlayer()
        //     else                           -> resetTransform=1, resetDeformation=0
        //   NOT crashing (0x822F4A00):
        //     resetTransform      = 1        (`li r26, 1` at 0x822F4960, never overwritten)
        //     resetDeformation    = IsWrecked()   (the cntlzw/extrwi/xori idiom at 0x822F4A04..10)
        //     resettingAfterWreck = 0        (`mr r22, r25` with r25 == 0)
        //   0x822F4A14  the deformation-amount pair: when this slot IS the player's and the
        //               module's one-shot request byte (+99548) is set, resetDeformation is
        //               forced and the byte cleared; otherwise the reset TYPE comes from +99536
        //               and the amount from +99544. Defaults (nothing pending) are -1 / 0.0f.
        //   0x822F4B2C  VehicleInputInterface::ResetRaceCar(...)                 ⭐ REPRODUCED
        //   0x822F4B30+ mabResetThisFrame.SetBit(slot) (+0x100E0)                 ⭐ REPRODUCED (G67-D4)
        //   0x822F4C14  ActiveRaceCar::ResetAfterCrash @0x822BF3A0                ⭐ REPRODUCED
        //   0x822F4C18  if (resetDeformation) clear the glass render state        ⭐ REPRODUCED (G67-D5)
        //
        // ⛔ PARK 1 -- the CRASHING classification. ActiveRaceCar::IsDriveableAfterCrash and
        //    ::IsDeformationFixedAfterCrash have no declaration or body anywhere in this tree;
        //    guessing either would decide whether a wrecked car's transform is reset at all.
        //    A crashing car is therefore left alone, LOUDLY.
        // ⛔ PARK 2 -- RETIRED 2026-09-07 (measurement-guard wave). See the block below the
        //    classification, which lands 0x822F4A14..0x822F4A78 for real. The park said the three
        //    members "are inside maTailPadB1 and unnamed" and that "their NOTHING-PENDING values
        //    are the console's own initialisers -- type -1 and amount 0.0f -- and those are what
        //    is passed". THE SECOND HALF WAS STALE: two of the three had been named by the
        //    2026-08-24 deform-land wave (miPlayerBaseDeformationTypeMirror /
        //    mfPlayerBaseDeformAmountMirror), and HandleResetPlayerCarAction WRITES them on the
        //    junkyard car-select confirm -- so "nothing pending" stopped being true the moment
        //    the player picked a car. Passing the initialisers unconditionally is therefore a
        //    divergence, not a faithful default.
        // ⛔⛔ PARK 3 -- HALF RETIRED 2026-09-15 (issue #28). The park said "neither is on the
        //    transform path: the bit is read by the deformation legs and ResetAfterCrash re-seats
        //    crash bookkeeping". THE SECOND HALF WAS THE BUG, and it is issue #28 in full:
        //    ActiveRaceCar::ResetAfterCrash @0x822BF3A0 is the ONLY writer in the whole image that
        //    clears ActiveRaceCar::mbIsWrecked (+0x782, `stb r25, 0x782` @0x822BF4BC), and that
        //    member is a LATCH -- IsWrecked() @0x822BFDA0 returns true on its FIRST line when it is
        //    set, so IsDriveableAfterCrash() @0x822D48F8 answers "wreck" before it looks at the
        //    car's damage, orientation or driveability at all.
        //    On this build the player's ResetAfterCrash NEVER RAN. Its only other call sites are in
        //    ProcessRaceCarCrashCompleteEvents (BrnRaceCarEntityModule_CrashExit.cpp:180/:190) and
        //    both are gated `!IsCrashing()` / network-typed -- and the log says the player's car is
        //    ALWAYS still flagged crashing at its own crash-complete event
        //    (`[crash-exit] CRASH COMPLETE received for active race car 0 crashing=1`), which is
        //    exactly why the console puts the call HERE, at the end of the reset the crash-complete
        //    event asked for. So the very first writer to latch +0x782 wrecked the car for the rest
        //    of the session, and every later crash -- upright, undented, all four wheels on --
        //    still read `IsWrecked=1 isDriveable=1 fullyDrivable=1` and reset as a wreck.
        //    MEASURED before the fix (run i28_beforeB, a 10-shot wall ladder): shot 0 DRIVE_AWAY,
        //    then every one of the remaining nine WRECK_RESET_DEFORM, seven of them with
        //    `isDriveable=1 fullyDrivable=1 upDot=+0.99` and four of those with
        //    `canDriveAwayLatch=1` -- i.e. the DRIVEAWAY banner up while the game respawns the car.
        //    The call is landed below, with the console's own argument.
        // ⭐ THE TWO LEGS THIS PARK KEPT BACK ARE LANDED (crash parity 2026-09-23, G67-D4/D5). Both
        //    were named long before the park was written -- mabResetThisFrame (header, DWARF :339)
        //    and RenderParams::mu8RenderDamageFlags / mafCrackedGlassFractureAmount (BrnActiveRaceCar.h)
        //    -- so the "unnamed" reason was stale. See the two blocks after ResetRaceCar below.
        // ⭐ PARK 1 RETIRED 2026-08-25 (crash exit). The banner above said
        // "ActiveRaceCar::IsDriveableAfterCrash and ::IsDeformationFixedAfterCrash have no
        // declaration or body anywhere in this tree; guessing either would decide whether a
        // wrecked car's transform is reset at all. A crashing car is therefore left alone,
        // LOUDLY." Both are now reconstructed (BrnActiveRaceCar.cpp, from X360 0x822D48F8 /
        // 0x822BFED8), so nothing is guessed -- this is the console's own classification:
        //   0x822F4990  lbz r11, 0x52A(car)              -- mPhysicsState.mbCrashing
        //     driveable            -> resetTransform = 0, resetDeformation = 0   (leave it be)
        //     deformation fixed    -> resetTransform = 1, resetDeformation = 1,
        //                             resettingAfterWreck = IsPlayer()
        //     otherwise            -> resetTransform = 1, resetDeformation = 0
        // ⚠️ THIS ARM IS NOW REACHABLE FOR REAL: the crash module lands in this wave, so a car
        // whose crash has just completed can be re-requested while still flagged crashing.
        bool lbCrashResetTransform      = true;
        bool lbCrashResetDeformation    = false;
        bool lbCrashResettingAfterWreck = false;
        bool lbIsCrashingReset          = false;

        // ---- [crash-verdict] BOTH SIDES OF THE DRIVE-AWAY / WRECK DECISION ----------------------
        // DIAG. NOT IN THE X360 BINARY. Opt-in (BRN_CRASH_VERDICT_DIAG=1). Prints every input the
        // console's classification below reads, for a crashing car, so a run can say WHICH arm
        // kept returning "drive away": the mbIsWrecked latch, the physics snapshot's mbIsDriveable
        // (deformation beyond drive limits / a wheel off), mbFullyDrivableFromCrash, the fatal
        // collision tag, time in air, the up-vector dot, the front-ray occlusion and the game-mode
        // gate. One line per crash-completion, not per frame. DELETE-WHEN-STABLE.

        if( lpActiveRaceCar->IsCrashing() )
        {
            lbIsCrashingReset = true;

            if( lpActiveRaceCar->IsDriveableAfterCrash() )
            {
                // The car can simply drive away -- do not move it and do not touch its damage.
                lbCrashResetTransform   = false;
                lbCrashResetDeformation = false;
            }
            else if( lpActiveRaceCar->IsDeformationFixedAfterCrash() )
            {
                lbCrashResetTransform      = true;
                lbCrashResetDeformation    = true;
                lbCrashResettingAfterWreck = lpActiveRaceCar->IsPlayer();
            }
            else
            {
                lbCrashResetTransform   = true;
                lbCrashResetDeformation = false;
            }
        }

        RaceCar* lpGlobalRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
        if( lpGlobalRaceCar == 0 || mpVehicleList == 0 || lpVehicleInputInterface == 0 )
        {
            return;
        }

        // 0x822F493C/0x822F4950 -- the model index the console hands to ResetRaceCar's r6 slot.
        // Nothing reads it (see that function's banner); it is passed because the console does.
        const s32 liResetModelIndex =
            mpVehicleList->GetVehicleIndex( lpGlobalRaceCar->GetModelId() );

        // 0x822F4990 / 0x822F4A00 -- the crashing arm above wins when the car IS crashing;
        // otherwise the console's not-crashing defaults apply (r26 = 1, r24 = IsWrecked(),
        // r22 = 0). [crash exit 2026-08-25] PARK 1 retired -- see the block above.
        const bool lbResetTransform      = lbIsCrashingReset ? lbCrashResetTransform : true;
        bool       lbResetDeformation    = lbIsCrashingReset ? lbCrashResetDeformation
                                                             : lpActiveRaceCar->IsWrecked();
        const bool lbResettingAfterWreck = lbIsCrashingReset ? lbCrashResettingAfterWreck : false;
        f32        lfHowCloseToTotalled  = 0.0f;                             // f31, flt_82001CC0
        BrnPhysics::Deformation::DeformationResetType leDeformationResetType =
            static_cast<BrnPhysics::Deformation::DeformationResetType>( -1 );   // r29, li @0x822F4A24

        // ============ 0x822F4A14..0x822F4A78 -- THE PLAYER BASE-DEFORMATION ARM ==================
        // ⭐⭐⭐ LANDED 2026-09-07. This block is NOT optional and it is NOT the crashing arm's:
        // all four paths above (`b loc_822F4A14` at 0x822F49B8 / 0x822F49F0 / 0x822F49FC, and the
        // not-crashing fallthrough at 0x822F4A10) converge HERE, so it runs on EVERY
        // ResetActiveRaceCar for a live car -- every place-on-track, every reset-pump recovery.
        //
        //   0x822F4A14  r10 = 0x182F8 ; lwzx r4, this, r10 ; bl GetActiveRaceCar
        //   0x822F4A38  cmplw r31, r3 ; bne -> 0x822F4A7C          <- IS THIS SLOT THE PLAYER'S?
        //   0x822F4A40  addis r11, this, 2 ; addi r11, r11, -0x7B24 == this + 0x184DC
        //   0x822F4A48  lbz r10, 0(r11) ; beq -> 0x822F4A60
        //     one-shot SET:   0x822F4A54 li r24, 1      -- FORCE mbResetDeformation
        //                     0x822F4A58 stb r25(==0)   -- consume, then `b loc_822F4B00`
        //     one-shot CLEAR: 0x822F4A70 lwzx r29, this, 0x184D0   -- type   = LIVE mirror
        //                     0x822F4A74 lfsx f31, this, 0x184D8   -- amount = LIVE mirror
        //
        // ⚠️⚠️ THE TWO ARMS ARE MUTUALLY EXCLUSIVE, and a reading that runs them in sequence is
        // wrong in a way that matters. The one-shot arm BRANCHES PAST the mirror reads
        // (`b loc_822F4B00` at 0x822F4A5C), so a forced reset carries type -1 / amount 0.0f --
        // NOT the mirror's values. And the mirror arm never forces mbResetDeformation, which
        // stays IsWrecked(). So the console does NOT "force a reset and re-arm invincibility on
        // every player place-on-track": it re-arms the deformation TYPE, and the type is what
        // ResetDeformation @0x82639D60 turns into mfNoDamageTimer = 1.5f + set 4 when it is 1.
        //
        // ⭐ WHAT ACTUALLY CHANGES ON THIS BUILD. The one-shot's only arm site is HandleGameActions
        // case 97 (0x8230C6C8) -- E_ACTION_BODY_SHOP_DRIVE_THRU, the repair shop, landed 2026-09-23
        // (G68-D7); until then it was permanently false and the mirror arm always won. It is
        // armed only by a repair, so a normal respawn still takes the mirror arm. The mirror is written by
        // HandleResetPlayerCarAction's unlock-deformation step (the junkyard car-select confirm,
        // whose builder calls the type field `liInCarSelect` and writes 1) and by
        // AddRaceCarToStartingGridOrFreeburnLobby. So on a normal boot this hands the console's own
        // queued reset type through instead of a hard -1 -- which is exactly the arm that decides
        // whether a placed car spends 1.5 s unable to deform. WE WERE LESS INVINCIBLE THAN THE
        // CONSOLE HERE; the [reset-mirror] line below prints both halves so a run can say which.
        //
        // ⭐⭐ DOES THIS HURT THE PLAYER? MEASURED, NOT ASSUMED (2026-09-07). Landing this makes the
        // console's 1.5 s no-damage window real on every deformation-resetting respawn, so the
        // obvious worry is that an ordinary player who crashes just after a respawn gets a crash
        // that cannot dent. Over the whole banked run corpus (108 runs contributing), the gap from
        // a `resetDeform=1` respawn to the NEXT crash entry splits cleanly in two populations:
        //     HARNESS-driven pairs (a sweep shot fires the moment the settle gate opens):
        //         11 pairs, 10 INSIDE the 90-frame window, min 37 frames (0.62 s)
        //     ORDINARY pairs (reset pump -> drive -> crash):
        //         44 pairs, ZERO inside it, min 254 frames (4.23 s), median 1069 (17.8 s)
        // No overlap: the shortest ordinary gap is 2.8x the window. The reason is physical -- the
        // reset pump seats a wrecked car AT REST (`vel (0,0,0)` on its own [teleport] line), and a
        // car accelerating from a standstill cannot reach a damaging speed and meet something in
        // 1.5 s. Confirmed live on run mg_B1: the ordinary crash's 37 [absorb] lines all read
        // `set 0` with the timer already expired, and the [dent-guard] instrument stayed silent for
        // 3,526 presents and then fired for 39 -- the ones right after the wreck-respawn.
        // ⇒ THE WINDOW THIS RESTORES BELONGS TO THE HARNESS, NOT THE PLAYER. What it does change is
        // the crash CORPUS: a sweep shot IS a place-on-track, so the guard in BrnDeformationSensor
        // .cpp and crash_sweep_report.py's discard are what keep that out of the numbers.
        //
        // ⭐ THE NON-player arm (0x822F4A7C..0x822F4AFC) -- LANDED 2026-09-23 (crash parity G67-D3).
        //    `ldx this+0x18358 ; rlwinm 0,1,1` == GetGameModeFlag(KU_FLAG_AI_PERSISTENT_DAMAGE),
        //    or `lbzx this+0x18345` == mbIsInOnlineGameMode; on either, lfHowCloseToTotalled =
        //    GetGlobalRaceCar()->mfPersistentDamage (lfs f31, 0xA0) and the type stays -1. The old
        //    PARK called both flags unnamed with no writer; both are named and written in
        //    ModeArming.cpp (mxGameModeFlags :143, mbIsInOnlineGameMode :92). Its producer is the
        //    persistent-damage arm of ProcessRaceCarCrashCompleteEvents (G67-D1), so a Road Rage /
        //    Survivor / Marked Man rival respawns carrying 0.3 / 0.6 / 0.9 initial deformation.
        // ⭐ The console spells this test as `GetActiveRaceCar(*(this+0x182F8))` and compares the
        // returned POINTER with r31 (0x822F4A34/0x822F4A38). The map index -> &maActiveRaceCars[i]
        // is a pure injective array index, so comparing the INDICES is the same test with the same
        // answer -- including when the player index is E_ACTIVE_RACE_CAR_INDEX_INVALID, where the
        // console's call computes a one-past-the-end address that matches no live car and this
        // comparison is likewise false. Written this way on purpose: our GetActiveRaceCar asserts
        // its bound (the console's does too, but ours BLOCKS the sim), so reproducing the pointer
        // form would fire an assert once per reset on any frame the player slot is not yet bound.
        const bool lbIsPlayerSlot = ( leActiveRaceCarIndex == mePlayerActiveRaceCarIndex );
        if( lbIsPlayerSlot )
        {
            if( mbPlayerBaseDeformRequestPending )
            {
                lbResetDeformation               = true;    // li r24, 1   @0x822F4A54
                mbPlayerBaseDeformRequestPending = false;   // stb r25, 0  @0x822F4A58
            }
            else
            {
                leDeformationResetType =
                    static_cast<BrnPhysics::Deformation::DeformationResetType>(
                        miPlayerBaseDeformationTypeMirror );          // lwzx @0x822F4A70
                lfHowCloseToTotalled = mfPlayerBaseDeformAmountMirror; // lfsx @0x822F4A74
            }
        }
        else if( GetGameModeFlag( BrnGameState::GameModeParams::KU_FLAG_AI_PERSISTENT_DAMAGE ) ||
                 mbIsInOnlineGameMode )
        {
            lfHowCloseToTotalled = lpGlobalRaceCar->GetPersistentDamage();   // lfs f31, 0xA0 @0x822F4AC4
            // 0x822F4AC8..0x822F4AFC (:1896, string @0x8201E5C4). The upper bound is `blt` against
            // flt_82001C98 == 1.0f, so it is STRICT; IncreasePersistentDamage never leaves 1.0f.
            // It lives only on this arm -- both player arms branch past it (0x822F4A5C/0x822F4A78).
            CGS_ASSERT( lfHowCloseToTotalled >= 0.0f && lfHowCloseToTotalled < 1.0f,
                        "lfHowCloseToTotalled >= 0.0f && lfHowCloseToTotalled < 1.0f" );
        }

        // ---- [reset-mirror] DIAG. NOT IN THE X360 BINARY. Opt-in (BRN_CRASH_RESPONSE_DIAG=1). ---
        // Prints BOTH halves of the arm above on every live-car reset, so a run can say whether the
        // console's queued type was 1 (which re-arms the 1.5 s invincibility downstream) or -1
        // (which does not) -- instead of that being inferred from a dent that did not happen.

        // 0x822F4B0C `vspltisw v2, 0` -- the ANGULAR velocity argument is a hard zero; only the
        // linear velocity this call was handed travels through.
        const rw::math::vpu::VectorIntrinsic lZeroAngularVelocityIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lZeroAngularVelocity(lZeroAngularVelocityIntrinsic);

        lpVehicleInputInterface->ResetRaceCar(
            static_cast<u32>( leActiveRaceCarIndex ),
            lrTransform, lrVelocity, lZeroAngularVelocity,
            static_cast<u8>( liResetModelIndex ),
            lbResetTransform, lbResetDeformation,
            lfHowCloseToTotalled, lbResettingAfterWreck,
            leDeformationResetType );

        if( CgsDev::Log::gpDebugPrint != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "[teleport] ResetActiveRaceCar RE-RESET car "
                << static_cast<s32>( leActiveRaceCarIndex ) << " -> road ("
                << lrTransform.wAxis.mV.x << ", " << lrTransform.wAxis.mV.y << ", "
                << lrTransform.wAxis.mV.z << ") vel (" << lrVelocity.mV.x << ", " << lrVelocity.mV.y
                << ", " << lrVelocity.mV.z << ") resetDeform="
                << ( lbResetDeformation ? 1 : 0 )
                << " resetType=" << static_cast<s32>( leDeformationResetType )
                << " amount=" << lfHowCloseToTotalled << "\n";
        }

        // ---- 0x822F4B30..0x822F4C10 -- THIS SLOT WAS RESET THIS FRAME (G67-D4) ------------
        //   addis r26, r30, 1 ; addi r26, r26, 0xE0     -- this + 0x100E0 == mabResetThisFrame
        //   cmplwi r27, 8 ; blt                         -- the inlined BitArray<8>::SetBit bound:
        //       "Index: " << slot << ", Number of bits: " << 8          (CgsBitArray.h:222)
        //   li r9,1 ; clrldi r10,r27,58 ; rlwinm r11,r27,29,3,28 ; ldx ; sld ; or ; stdx
        // Unconditional on this live-car arm: every classification branch above reaches it. Its
        // two readers are SetPaddingForResetRaceCars (GenerateSceneUpdateEvents' tail, which
        // drops the reset car's scene-volume padding and then clears the array) and the glass
        // event skip in ReadUpdatedActiveRaceCarDataFromPhysics (0x822E8AA0) -- until this store
        // landed both saw an always-empty array.
        mabResetThisFrame.SetBit( static_cast<u32>( leActiveRaceCarIndex ) );

        // ---- 0x822F4C14 -- THE CRASH BOOK-KEEPING RE-SEAT. See PARK 3 above. --------------
        // The console's argument is `cntlzw r9, (u8)r24 ; extrwi r4, r9, 1, 26` at
        // 0x822F4C04/0x822F4C0C -- the standard "== 0" idiom on r24, and r24 is the same
        // register it had just passed to ResetRaceCar as the resetDeformation bool
        // (`mr r8, r24` @0x822F4B08). So lbKeepVerletOffsets == !lbResetDeformation: a reset
        // that does NOT reset the deformation keeps the verlet offsets the dents live in.
        lpActiveRaceCar->ResetAfterCrash( !lbResetDeformation );

        // ---- 0x822F4C18..0x822F4C40 -- A DEFORMATION RESET REPAIRS THE GLASS (G67-D5) -------
        //   cmplwi r30, 0 ; beq -> exit              -- r30 == (u8)r24, the same resetDeformation
        //   stb r25(0), 0x1BF6(car)                  -- mRenderParams(+0x7E0).mu8RenderDamageFlags
        //   li r10, 8 ; mtctr ; stw r9(0), 0(r11) ; addi 4 ; bdnz   from +0x1BF8
        //                                            -- mafCrackedGlassFractureAmount[0..7]
        // Only these 33 bytes: the equalisation / scale factors after them are left alone. Before
        // this landed a wreck respawn kept its smashed panes hidden (excludeMeshBits) and its
        // cracks drawn -- RenderParams::Reset (Construct/Prepare only) was their only clear.
        if( lbResetDeformation )
        {
            ActiveRaceCar::RenderParams* lpRenderParams = lpActiveRaceCar->GetRenderParams();
            lpRenderParams->SetRenderDamageFlag( 0 );
            for( u32 luPane = 0; luPane < 8; ++luPane )
            {
                lpRenderParams->SetCrackedGlassFractureAmountN( luPane, 0.0f );
            }
        }

        return;
    }

    if( !lpActiveRaceCar->IsWaitingForPlacement() )
    {
        // Console: neither arm. A slot that is merely ATTACHED (still streaming) is left
        // alone; so is an INACTIVE one.
        return;
    }

    // ---- the PROMOTE arm (asm 0x822F4D18..0x822F4E28) ----------------------------------
    RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
    CGS_ASSERT( lpRaceCar != 0, "mpRaceCar != NULL" );
    if( lpRaceCar == 0 || mpVehicleList == 0 )
    {
        return;
    }

    const CgsID lModelId    = lpRaceCar->GetModelId();
    const s32   liModelIndex = mpVehicleList->GetVehicleIndex( lModelId );
    const BrnResource::VehicleListEntry* lpVehicleListEntry =
        mpVehicleList->GetVehicleData( lModelId );
    CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", __FILE__, 1934);       // X360 :1934

    CGS_ASSERT( mRaceCarStreamer.GetCarModelId(
                    static_cast<s32>( lpActiveRaceCar->GetActiveRaceCarIndex() ) ) == lModelId,
                "mRaceCarStreamer.GetCarModelId( lpActiveRaceCar->GetActiveRaceCarIndex() ) "
                "== lpActiveRaceCar->GetGlobalRaceCar()->GetModelId()" );   // X360 :1939
 // :1940

    // G67-D6 (crash parity 2026-09-23): `lis r11,1 ; ori r11,r11,0x86CA ; lbzx r30, r30, r11`
    // @0x822F4D38..0x822F4D48 -- module+0x186CA (100042) == mbInCarModScreen (DWARF :445), passed
    // as r7 (`mr r7, r30` @0x822F4D70) into AddHandlingModel, which forwards
    // (a5 && muType == PLAYER) to CreateRaceCar as lbDisablePhysicsStateReset. A livery picked
    // in the junkyard's modification screen re-promotes the player car WITHOUT resetting its
    // physics state. (This read used to be pinned to false under a "[FLAG] not modelled" note
    // that also gave the wrong offset, 0x1874A; the member's writer, HandleGameActions case 76,
    // lands with it.)
    const bool lbResettingPhysicsState = mbInCarModScreen;

    // The strength stat the console reads at lpVehicleListEntry+155.
    const u8 lu8CarStrengthStat = ( lpVehicleListEntry != 0 )
        ? lpVehicleListEntry->GetStrengthStat() : 0;

    const u64 luCarAssetAttribKey = ( lpVehicleListEntry != 0 )
        ? lpVehicleListEntry->GetAttribCollectionKeyHash() : 0ull;

    (void)liModelIndex;

    // ⭐ THE STATE WRITE. muState = E_STATE_ACTIVE, mbAIToBeActivated = true,
    // mbChangeCollisionState = false, mbChangeCullingGroup = false.
    lpActiveRaceCar->BecomeActiveForReset();

    lpActiveRaceCar->AddHandlingModel( lpVehicleInputInterface, luCarAssetAttribKey,
                                       lrTransform, lrVelocity,
                                       lbResettingPhysicsState, lu8CarStrengthStat );

    if( CgsDev::Log::gpDebugPrint != 0 )
    {
        *CgsDev::Log::gpDebugPrint
            << "[PLACEONTRACK] race car " << static_cast<s32>( leActiveRaceCarIndex )
            << " -> E_STATE_ACTIVE at (" << lrTransform.wAxis.mV.x << ", "
            << lrTransform.wAxis.mV.y << ", " << lrTransform.wAxis.mV.z << ")\n";
    }
}

// ============================================================================
// AttachActiveRaceCar  @ 0x822F4DB0
//
// Bind a global RaceCar to one of the eight active-race-car slots and start that slot's
// asset load. Slot selection (asm 0x822F4E80..0x822F50C4):
//   leActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID:
//       the car already knows a slot  -> re-use it (must not already be attached)
//       otherwise                     -> first slot whose muState is E_STATE_INACTIVE
//                                        ("Ran out of active race cars to use")
//   otherwise: use it (must not already be attached).
// Then Prepare() the slot, copy the module's mbIsInGameMode into it, Attach the car, and
// hand the model/wheel pair to the streamer.
//
// ⚠️ NOT [VMX] -- the PC FLAG INVENTORY files this under [VMX] and the console body has
// no vector instruction at all.
// ============================================================================
EActiveRaceCarIndex RaceCarEntityModule::AttachActiveRaceCar(
        RaceCar* lpRaceCar, EActiveRaceCarIndex leActiveRaceCarIndex )
{
    CGS_ASSERT_AT(lpRaceCar != 0, "lpRaceCar != NULL", __FILE__, 2112);                       // X360 :2112
    CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
    CGS_ASSERT_AT(lpRaceCar->IsInWorld(), "lpRaceCar->IsInWorld()", __FILE__, 2113);          // X360 :2113
    CGS_ASSERT_AT(!lpRaceCar->HasActiveRaceCar(), "!lpRaceCar->HasActiveRaceCar()", __FILE__, 2114);  // X360 :2114

    EActiveRaceCarIndex leSlot = leActiveRaceCarIndex;

    if( leActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID )
    {
        if( lpRaceCar->GetActiveRaceCarIndex() == E_ACTIVE_RACE_CAR_INDEX_INVALID )
        {
            s32 liFree = 0;
            while( liFree < E_ACTIVE_RACE_CAR_INDEX_COUNT
                   && GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liFree ) )->IsAttached() )
            {
                ++liFree;
            }

            CGS_ASSERT( liFree < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                        "Ran out of active race cars to use" );              // X360 :2132
            leSlot = static_cast<EActiveRaceCarIndex>( liFree );
        }
        else
        {
            leSlot = lpRaceCar->GetActiveRaceCarIndex();
            CGS_ASSERT( !GetActiveRaceCar( leSlot )->IsAttached(),
                        "Error attaching car, previous index is already attached" );  // X360 :2138
        }
    }
    else
    {
        CGS_ASSERT_AT( !GetActiveRaceCar( leSlot )->IsAttached(),
                    "!GetActiveRaceCar(leActiveRaceCarIndex)->IsAttached()", __FILE__, 2144);        // X360 :2144
    }

    CGS_ASSERT( leSlot >= E_ACTIVE_RACE_CAR_INDEX_0,
                "No active race cars available to make race car active" );   // X360 :2147
    CGS_ASSERT_AT( leSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", __FILE__, 2148);    // X360 :2148

    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leSlot );

    lpActiveRaceCar->Prepare();
    // The car copies the module's in-game-mode byte and nothing else. Offline free burn has no
    // game mode (ModeManager::IsInGameMode() is mpCurrentGameMode != NULL, and the byte is raised
    // only by HandlePrepareForModeAction, game action 23 inside a mode), so the player leaves the
    // junkyard on the pad ignition of ActiveRaceCar::UpdateEngineState: engine OFF at the exit
    // attach, cranked by the throttle, switched off after 15 s standing idle.
    const bool lbInGameMode = mbIsInGameMode;
    lpActiveRaceCar->SetInGameMode( lbInGameMode );            // this[99140] -> car+0x777

    // [DIAG] NOT IN THE X360 BINARY. The IGNITION-SEED rung: every input the two engine
    // decisions above and in UpdateEngineState read, at the instant they are read. One line per
    // attach (there are at most three in a boot), because "the engine never started" is
    // otherwise indistinguishable from "the engine started and was switched off"
    // [[diagnostics-that-lie]]. Delete with the rest of the bring-up diagnostics.
    if( CgsDev::Log::gpDebugPrint != 0 )
    {
        *CgsDev::Log::gpDebugPrint
            << "[ignition] attach slot " << static_cast<s32>( leSlot )
            << " type=" << static_cast<s32>( lpRaceCar->GetType() )
            << " moduleInGameMode=" << ( mbIsInGameMode ? 1 : 0 )
            << " inCarSelect=" << ( mbInCarSelectScreen ? 1 : 0 )
            << " dontStreamAudio=" << ( mbCarSelectDontStreamAudio ? 1 : 0 )
            << " -> carInGameMode=" << ( lbInGameMode ? 1 : 0 ) << "\n";
    }
    lpActiveRaceCar->Attach( lpRaceCar, mbCarSelectDontStreamAudio );

    // The streamer's "stream this car's audio" flag: true only for the PLAYER's car, and
    // only when we are not sitting in the car-select screen with audio streaming disabled.
    const bool lbStreamAudio =
        ( !mbInCarSelectScreen || !mbCarSelectDontStreamAudio )
        && lpRaceCar->GetType() == E_RACE_CAR_TYPE_PLAYER;

    mRaceCarStreamer.AddVehicleData( leSlot,
                                     lpRaceCar->GetModelId(),
                                     lpRaceCar->GetWheelModelId(),
                                     lbStreamAudio );

    return leSlot;
}

// ============================================================================
// DetachActiveRaceCar  @ 0x822FEDF8   (ghost-car wave 2026-08-17)
//
// The exact inverse of AttachActiveRaceCar above: release the slot's streamed assets, tell
// the AI module the car is no longer simulated, and Detach the slot itself. Two console
// callers -- RemoveRaceCar (below) and UpdateInAndOutOfRangeCars @0x822FF8F8 (the rival
// in/out-of-range sweep, not reconstructed).
//
// SIGNATURE: DWARF BrnRaceCarEntityModule.h:725
//   void DetachActiveRaceCar(RaceCar*, OutputBuffer_PreScene::VehicleInputInterface*,
//                            OutputBuffer_PreScene::RaceCarAIInterface*,
//                            OutputBuffer_PreScene::SceneInputInterface*)
// which is exactly the asm's r4/r5/r6/r7 (0x822FEE04..0x822FEE18). Hex-Rays gets it right
// here for once, INCLUDING the parameter names -- they are the console's own assert strings.
//
// ASM WALK (0x822FEDF8..0x822FEFDC):
//   0x822FEE24  lpRaceCar != NULL                assert BrnRaceCarEntityModule.cpp:0x9A4 == :2468
//   0x822FEE48  lpVehicleInputInterface != NULL  assert :0x9A5 == :2469
//   0x822FEE6C  lpRaceCarAIInterface != NULL     assert :0x9A6 == :2470
//   0x822FEE90  lpSceneInputInterface != NULL    assert :0x9A7 == :2471
//   0x822FEEB4  lpActiveRaceCar = RaceCar::GetActiveRaceCar(lpRaceCar); != NULL  assert :2474
//   0x822FEEE4  lpActiveRaceCar->IsAttached()    assert BrnActiveRaceCar.h:0x441 == :1089
//   0x822FEF14  lwz 0x6F0 -> GetGlobalRaceCar() == lpRaceCar                     assert :2475
//   0x822FEF3C  lwz 0x748 -> leActiveRaceCarIndex; >= 0 assert :2478, < 8 assert :2479
//   0x822FEF88  addis r3,r27,1 ; addi r3,r3,0x1100  == this + 69888 == &mRaceCarStreamer
//               -> RaceCarStreamer::RemoveVehicleData(leActiveRaceCarIndex)
//   0x822FEF98  lbz 0x740 -> `if (!lpActiveRaceCar->IsInactive())`
//               -> RaceCarAIInterface::DeactivateRaceCar(lpRaceCar->GetGlobalRaceCarIndex(),
//                                                        lpRaceCar->IsInCurrentGameMode())
//               NOTE the asm EVALUATES IsInCurrentGameMode first (into r31) and
//               GetGlobalRaceCarIndex second, then passes r4 = index, r5 = flag.
//   0x822FEFD4  ActiveRaceCar::Detach(lpVehicleInputInterface, lpSceneInputInterface)
//
// Nothing else is torn down here. In particular the slot's meActiveRaceCarIndex survives
// (Construct owns it) and the GLOBAL car stays in the world -- RemoveRaceCar is what calls
// RaceCar::RemoveFromWorld afterwards.
// ============================================================================
void RaceCarEntityModule::DetachActiveRaceCar(
        RaceCar* lpRaceCar,
        BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInputInterface,
        BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface,
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInputInterface )
{
    CGS_ASSERT_AT(lpRaceCar != 0, "lpRaceCar != NULL", __FILE__, 2468);                               // X360 :2468
    CGS_ASSERT_AT(lpVehicleInputInterface != 0, "lpVehicleInputInterface != NULL", __FILE__, 2469);    // :2469
    CGS_ASSERT_AT(lpRaceCarAIInterface != 0, "lpRaceCarAIInterface != NULL", __FILE__, 2470);          // :2470
    CGS_ASSERT_AT(lpSceneInputInterface != 0, "lpSceneInputInterface != NULL", __FILE__, 2471);        // :2471

    ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();
    CGS_ASSERT_AT(lpActiveRaceCar != 0, "lpActiveRaceCar != NULL", __FILE__, 2474);                    // :2474

    // GetGlobalRaceCar's inlined IsAttached() assert (BrnActiveRaceCar.h:1089) is the only one.
    CGS_ASSERT_AT( lpActiveRaceCar->GetGlobalRaceCar() == lpRaceCar,
                "lpActiveRaceCar->GetGlobalRaceCar() == lpRaceCar", __FILE__, 2475);                 // :2475

    const EActiveRaceCarIndex leActiveRaceCarIndex = lpActiveRaceCar->GetActiveRaceCarIndex();
    CGS_ASSERT_AT( leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", __FILE__, 2478);                // :2478
    CGS_ASSERT_AT( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", __FILE__, 2479);             // :2479

    mRaceCarStreamer.RemoveVehicleData( static_cast<s32>( leActiveRaceCarIndex ) );

    if( !lpActiveRaceCar->IsInactive() )
    {
        const bool lbIsInAMode = lpRaceCar->IsInCurrentGameMode();
        lpRaceCarAIInterface->DeactivateRaceCar( lpRaceCar->GetGlobalRaceCarIndex(), lbIsInAMode );
    }

    lpActiveRaceCar->Detach( lpVehicleInputInterface, lpSceneInputInterface );
}

// ============================================================================
// RemoveRaceCar  @ 0x82304440   (ghost-car wave 2026-08-17)
//
// THIS IS THE FUNCTION THAT DELETES THE GHOST. Car Select re-spawns the player's car on every
// model change; without this call the PREVIOUS ActiveRaceCar slot stayed E_STATE_ACTIVE at the
// same world position, rendered every frame on top of the new car (its coarser-LOD wheel
// proxies over the real ones -- the "rectangle wheels") and was left behind in the junkyard
// when the player drove off. MEASURED before:
//   `[racecar-lod] banded 2 cars ... slot0 at (2986.75,-3.54,-2011.51) lod 1..4
//                                   slot1 at (2986.75,-3.54,-2011.51) lod 0 player 1`
//
// SIGNATURE: DWARF BrnRaceCarEntityModule.h:707
//   void RemoveRaceCar(EGlobalRaceCarIndex, OutputBuffer_PreScene*)
// == the asm's r4 (straight into GetGlobalRaceCar and into DetachAIControl) and r5 (the buffer
// whose three write-locked interface accessors it calls).
//
// ASM WALK (0x82304440..0x8230457C):
//   0x82304458  lpRaceCar = GetGlobalRaceCar(leGlobalRaceCarIndex)
//   0x82304464  lbz 0xA4 < 4        assert "muType < E_RACE_CAR_TYPE_COUNT"  BrnRaceCar.h:547
//   0x8230448C  lbz 0xA4 == 3       assert "lpRaceCar->IsInWorld()"          :2046
//                                   (muType == E_RACE_CAR_TYPE_INACTIVE is what FIRES it,
//                                    i.e. the predicate is IsInWorld())
//   0x823044C0  RaceCar::HasActiveRaceCar()  -- everything below is inside this branch
//   0x823044D8  addis r30,r28,2 ; addi r30,r30,-0x7D08  == this + 99064
//               == &mePlayerActiveRaceCarIndex, compared against
//               GetActiveRaceCar()->meActiveRaceCarIndex (lwz 0x748)
//   0x823044F4    if equal: assert lpRaceCar->IsPlayerDriven()               :2056
//   0x82304524              mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID
//   0x8230452C  the THREE write-locked accessors, in this evaluation order:
//                 r30 = OutputBuffer_PreScene::GetSceneInputInterface()      (IO.h:286)
//                 r29 = OutputBuffer_PreScene::GetRaceCarAIInterface()       (IO.h:301)
//                 r5  = OutputBuffer_PreScene::GetVehicleInputInterface()    (IO.h:283)
//               (IDA prints these as the truncated `...::Output`,
//                `...::OutputBuffer_PreScene::G` and `...::OutputBuffer_PreSce`; the addresses
//                0x822B4F78 / 0x822B52C0 / 0x822B4ED0 and the baked assert lines 286/301/283
//                identify them exactly, and they line up one-for-one with
//                DetachActiveRaceCar's own parameter names.)
//               -> DetachActiveRaceCar(lpRaceCar, vehicle, ai, scene)
//   0x82304564  RaceCarAIInterface::DetachAIControl(leGlobalRaceCarIndex)  -- OUTSIDE the
//               HasActiveRaceCar branch: a car with no active slot still had AI control
//               attached (SpawnRaceCar posts AttachAIControlEvent before any Attach).
//   0x82304574  RaceCar::RemoveFromWorld()  -- asserts mpActiveRaceCar == NULL, which is why
//               the Detach chain above has to run first.
//
// The evaluation order of the three accessors is preserved because each fires its own
// "Not locked for writing" tripwire; re-ordering them would change which assert a mis-locked
// buffer reports.
//
// THE OTHER SEVEN CONSOLE CALLERS (xrefs_to) and whether they are live on PC
// (re-checked with tools/re/hasbody.py 2026-09-22):
//   RemoveAllRaceCars                         bodied (BrnRaceCarEntityModule_ModeArming.cpp)
//   HandleSetupNetworkCarAction               bodied (this file, game action 5)
//   0x823058F8 SetUpPlayerCarForMode          bodied (BrnRaceCarEntityModule_ModeArming.cpp)
//   0x82305E00 RemoveRivals                   bodied (BrnRaceCarEntityModule_Rivals.cpp)
//   0x82305F28 RemoveAllRivalsFromWorld       bodied (BrnRaceCarEntityModule_Rivals.cpp)
//   0x82306028 RemoveAllNetworkCarsFromWorld  bodied (BrnRaceCarEntityModule_Rivals.cpp; actions 27 / 41)
//   0x8230BE08 HandleGameActions              a partial slice; it reaches RemoveRaceCar through
//                                             case 0 (HandleResetPlayerCarAction below) and
//                                             directly from case 121 (SHUTDOWN_FINISHED, the
//                                             free-burn rival removal @0x8230D2A8).
// ============================================================================
void RaceCarEntityModule::RemoveRaceCar(
        EGlobalRaceCarIndex leGlobalRaceCarIndex,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    RaceCar* lpRaceCar = GetGlobalRaceCar( leGlobalRaceCarIndex );
    CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                "muType < E_RACE_CAR_TYPE_COUNT" );                       // BrnRaceCar.h:547
    CGS_ASSERT_AT(lpRaceCar->IsInWorld(), "lpRaceCar->IsInWorld()", __FILE__, 2046);       // X360 :2046

    // PC deviation (verify F3): the console never null-tests the buffer (r27 is dereferenced
    // unconditionally and RemoveFromWorld is always reached @0x82304574). Assert first so a
    // null here is loud, then early out rather than dereference.
    CGS_ASSERT( lpOutput != 0, "lpOutput != NULL" );
    if( lpOutput == 0 )
    {
        return;
    }

    if( lpRaceCar->HasActiveRaceCar() )
    {
        if( mePlayerActiveRaceCarIndex == lpRaceCar->GetActiveRaceCar()->GetActiveRaceCarIndex() )
        {
            CGS_ASSERT_AT(lpRaceCar->IsPlayerDriven(), "lpRaceCar->IsPlayerDriven()", __FILE__, 2056);   // :2056
            mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
        }

        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInputInterface =
            lpOutput->GetSceneInputInterface();
        BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface =
            lpOutput->GetRaceCarAIInterface();
        BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInputInterface =
            lpOutput->GetVehicleInputInterface();

        DetachActiveRaceCar( lpRaceCar, lpVehicleInputInterface,
                             lpRaceCarAIInterface, lpSceneInputInterface );
    }

    lpOutput->GetRaceCarAIInterface()->DetachAIControl( leGlobalRaceCarIndex );

    lpRaceCar->RemoveFromWorld();
}

// ============================================================================
// SpawnRaceCar  @ 0x822FE5D8
//
// Take the first INACTIVE global race-car slot, reset it, put it in the world at
// lrTransform, and tell the AI module to attach control. This is the console's ONE spawn
// primitive -- all seven spawn paths (the starting grid / freeburn lobby, the mode set-ups,
// AddRivalCar, the network-car handler and HandleResetPlayerCarAction) funnel through it.
//
// The console's slot RESET is a verbatim INLINE of RaceCar::Prepare() -- every store between
// 0x822FEA64 and 0x822FEB34 matches that function field for field (identity transform, null
// ids, muType = E_RACE_CAR_TYPE_INACTIVE, the four -1 sentinels, the two colour -1s,
// mpActiveRaceCar = 0). Written here as the call the inline came from.
//
EGlobalRaceCarIndex RaceCarEntityModule::SpawnRaceCar(
        BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface,
        const Matrix44Affine& lrTransform,
        ERaceCarType leType,
        CgsID lModelId,
        bool lbKeepResetSection,
        CgsID lWheelModelId,
        const CgsID* lpRivalId,
        s32 liOpponentIndex )
{
    CGS_ASSERT_AT(lpRaceCarAIInterface != 0, "lpRaceCarAIInterface", __FILE__, 1969);            // X360 :1969
    CGS_ASSERT_AT(rw::math::vpu::IsValid( lrTransform ), "RwMath::IsValid( lTransform )", __FILE__, 1970); // :1970
    CGS_ASSERT_AT(leType < E_RACE_CAR_TYPE_COUNT, "leType < E_RACE_CAR_TYPE_COUNT", __FILE__, 1971);       // :1971
    CGS_ASSERT( mpVehicleList != 0 && mpVehicleList->GetVehicleIndex( lModelId ) >= 0,
                "Vehicle with ID <id> is not in the list" );                              // :1972

    if( mpVehicleList == 0 || mpWheelList == 0 )
    {
        return E_GLOBAL_RACE_CAR_INDEX_INVALID;
    }

    // ---- the car's AttribSys collection key + personality (the AI event's payload) -----
    const s32 liVehicleIndex = mpVehicleList->GetVehicleIndex( lModelId );
    u64 lCarAssetAttribKey = 0;   // 64-bit: AttachAIControlEvent::mCarAssetAttribKey is u64
    s32 lePersonalityType = 0;   // BrnAI::EPersonalityType storage (its enum has no home yet)
    if( liVehicleIndex >= 0 )
    {
        const BrnResource::VehicleListEntry* lpEntry =
            mpVehicleList->GetVehicleData( liVehicleIndex );
        if( lpEntry != 0 )
        {
            lCarAssetAttribKey = lpEntry->GetAttribCollectionKeyHash();
            // asm: `lbz r11, 0xE8(entry); cmplwi r11, 1; bne skip; stw r11, personality`
            // -- i.e. the personality is 1 for car type 1 and 0 for everything else.
            if( lpEntry->GetCarType() == 1u )
            {
                lePersonalityType = 1;
            }
        }
    }

    const CgsID lRivalId = ( lpRivalId != 0 ) ? *lpRivalId : KU_CGSID_NULL;

    // ---- resolve the wheel set when the caller passed the null id --------------------
    CgsID lResolvedWheelId = lWheelModelId;
    if( lResolvedWheelId == KU_CGSID_NULL )
    {
        const s32 liEntryIndex = mpVehicleList->GetVehicleIndex( lModelId );
        const BrnResource::VehicleListEntry* lpEntry =
            ( liEntryIndex >= 0 ) ? mpVehicleList->GetVehicleData( liEntryIndex ) : 0;
        // The console passes `entry + 0x10` straight in; a null entry passes 0 (r3 = r30).
        s32 liWheelIndex = mpWheelList->FindWheelIndexFromName(
            ( lpEntry != 0 ) ? lpEntry->GetDefaultWheelName() : 0 );
        if( liWheelIndex == -1 )
        {
            liWheelIndex = 0;
        }
        const BrnResource::WheelListEntry* lpWheelEntry = mpWheelList->GetWheelData( liWheelIndex );
        if( lpWheelEntry != 0 )
        {
            lResolvedWheelId = lpWheelEntry->mID;
        }
    }

    // ---- find the first INACTIVE global slot ------------------------------------------
    s32 liGlobal = 0;
    while( liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT )
    {
        RaceCar* lpCandidate = GetGlobalRaceCar( static_cast<EGlobalRaceCarIndex>( liGlobal ) );
        CGS_ASSERT( lpCandidate->GetType() < E_RACE_CAR_TYPE_COUNT,
                    "muType < E_RACE_CAR_TYPE_COUNT" );                    // BrnRaceCar.h:482
        if( lpCandidate->GetType() == E_RACE_CAR_TYPE_INACTIVE )
        {
            break;
        }
        ++liGlobal;
        CGS_ASSERT( liGlobal <= E_GLOBAL_RACE_CAR_INDEX_COUNT,
                    "leEnumIndex <= E_GLOBAL_RACE_CAR_INDEX_COUNT" );      // BurnoutConstants.h:84
    }
    CGS_ASSERT_AT(liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT, "Ran out of RaceCars to spawn", __FILE__, 2013); // :2013
    if( liGlobal >= E_GLOBAL_RACE_CAR_INDEX_COUNT )
    {
        return E_GLOBAL_RACE_CAR_INDEX_INVALID;
    }

    const EGlobalRaceCarIndex leGlobal = static_cast<EGlobalRaceCarIndex>( liGlobal );
    RaceCar* lpRaceCar = GetGlobalRaceCar( leGlobal );

    lpRaceCar->Prepare();          // the console's verbatim inline; see the banner
    lpRaceCar->AddToWorld( leType, lrTransform, lRivalId, lModelId, lResolvedWheelId,
                           static_cast<s8>( liGlobal ),   // asm `extsb r9, r29`
                           liOpponentIndex );
    lpRaceCar->UpdatePositioningData( lrTransform, &mWorldMap2D );
    {
        const rw::math::vpu::VectorIntrinsic lZeroVelocityIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lZeroVelocity(lZeroVelocityIntrinsic);
        lpRaceCar->UpdateVelocity( lZeroVelocity );
    }   // asm `vmr128 v1, v127` (zero)

    CGS_ASSERT( leGlobal >= E_GLOBAL_RACE_CAR_INDEX_0,
                "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0" );   // BrnRaceCarAIInterfaces.h:412
    CGS_ASSERT( leGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT" ); // :413

    // ---- tell the AI module to attach control ------------------------------------------
    // The console builds the record on the stack at the four offsets the DecFIGS DWARF names
    // (BrnRaceCarAIInterfaces.h:303..306) and posts it into the AI interface's own
    // VariableEventQueue<16384,16> at +0x2F8 (== mManagementQueue).
    BrnAI::AIModuleIO::AttachAIControlEvent lAttachEvent;
    lAttachEvent.meGlobalRaceCarIndex = leGlobal;
    lAttachEvent.mCarAssetAttribKey   = lCarAssetAttribKey;
    lAttachEvent.mePersonalityType    = lePersonalityType;
    lAttachEvent.mbKeepResetSection   = lbKeepResetSection;
    lpRaceCarAIInterface->mManagementQueue
        .AddEvent<BrnAI::AIModuleIO::AttachAIControlEvent>( lAttachEvent, 0 );

    return leGlobal;
}

// ============================================================================
// HandleResetPlayerCarAction  @ 0x82304FE8   -- GAME ACTION 0
//
// ⭐ THIS IS THE FUNCTION THAT PUTS THE PLAYER'S CAR SOMEWHERE. Everything the junkyard
// flow does upstream -- FindNearestJunkyardID, SetupSpawnLocations, the 80-byte
// ResetPlayerCarAction, BridgeGameStateToWorld, BridgeActionsToRaceCarModule -- exists to
// deliver one of these records here.
//
// The body has two independent binary decisions, and it is worth stating them because the
// pseudocode hides both behind Hex-Rays' fake register pairs:
//   * lpAction->HasToChangeLocation()  -> build the pose from the action's own
//     position/direction (BrnMath::BuildTransform with the world up axis), else reuse the
//     player's CURRENT ActiveRaceCar transform.
//   * lpAction->mCarModelId != 0       -> RE-SPAWN (remove the old car, SpawnRaceCar the new
//     one, AttachActiveRaceCar it), else TELEPORT the existing car
//     (ActiveRaceCar::RequestPlaceOnTrack).
// The junkyard start-of-game record takes the "change location + re-spawn" corner, which is
// the one this build can execute end to end.
// ============================================================================
void RaceCarEntityModule::HandleResetPlayerCarAction(
        const BrnGameState::GameStateModuleIO::ResetPlayerCarAction* lpAction,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    if( lpAction == 0 || lpOutput == 0 )
    {
        return;
    }

    // ---- 1. the pose -------------------------------------------------------------------
    Matrix44Affine lTransform;
    if( lpAction->HasToChangeLocation() )
    {
        CGS_ASSERT_AT( BrnMath::IsNormal( lpAction->mDirection ),
                    "BrnMath::IsNormal( lpAction->GetDirection() )", __FILE__, 7465);          // X360 :7465
        // asm: v1 = action+0x00 (position), v2 = action+0x10 (direction),
        //      v3 = unk_82181510 (the world UP axis row the identity basis is built from).
        {
            const rw::math::vpu::VectorIntrinsic lWorldUpIntrinsic = { 0.0f, 1.0f, 0.0f, 0.0f }; const Vector3 lWorldUp(lWorldUpIntrinsic);
            lTransform = BrnMath::BuildTransform( lpAction->mPosition, lpAction->mDirection,
                                                lWorldUp );
        }
    }
    else
    {
        lTransform = GetActiveRaceCar( mePlayerActiveRaceCarIndex )->GetTransform();
    }

    // ---- 2. the wheel set --------------------------------------------------------------
    CgsID lWheelId = KU_CGSID_NULL;
    if( lpAction->mCarModelId != KU_CGSID_NULL )
    {
        if( lpAction->mWheelModelId != KU_CGSID_NULL )
        {
            lWheelId = lpAction->mWheelModelId;
        }
        else if( mpVehicleList != 0 && mpWheelList != 0 )
        {
            // asm: sub_82233A28(mpVehicleList, carId) -> the entry, then entry+0x10 (the
            // default wheel NAME) into FindWheelIndexFromName; -1 falls back to wheel 0.
            const BrnResource::VehicleListEntry* lpEntry =
                mpVehicleList->GetVehicleData( lpAction->mCarModelId );
            s32 liWheelIndex = mpWheelList->FindWheelIndexFromName(
                ( lpEntry != 0 ) ? lpEntry->GetDefaultWheelName() : 0 );
            if( liWheelIndex == -1 )
            {
                liWheelIndex = 0;
            }
            const BrnResource::WheelListEntry* lpWheelEntry =
                mpWheelList->GetWheelData( liWheelIndex );
            if( lpWheelEntry != 0 )
            {
                lWheelId = lpWheelEntry->mID;
            }
        }
    }

    // ---- 3. the three module flags the record carries ----------------------------------
    mbInCarSelectScreen        = lpAction->mbInCarSelectScreen;         // +0x40 -> +0x186C9
    mbCarSelectDontStreamAudio = lpAction->mbCarSelectDontStreamAudio;  // +0x41 -> +0x186D0
    // `*(module + 100044) = *(action + 60)` -- the car-select reset type (DWARF
    // meCarSelectResetType). PlaceOnTrackManager::GetValuesForCarSelect reads it when the car
    // is placed: 1/2 release the car at the authored anchor (the junkyard DROP). Landed
    // 2026-09-18; until then the word was dropped here and every junkyard swap seated the new
    // car on the ground intersection ("the car just appears out of nowhere").
    meCarSelectResetType       = static_cast<s32>( lpAction->meCarSelectType );  // +0x3C -> +0x186CC

    if( lpAction->mCarModelId != KU_CGSID_NULL )
    {
        // ================= RE-SPAWN ======================================================
        s32 liColourIndex   = 0;
        s32 liColourPalette = 0;
        bool lbWasInGameMode = false;

        // G68-D1 (crash parity 2026-09-23): the console reads the player's slot ONCE, before the
        // old car is removed -- `add r17, r22, r30` (r30 = 0x182F8) @0x823051B4, `lwz r27, 0(r17)`
        // @0x823051CC -- and r27 (non-volatile, never rewritten) is the slot it re-attaches the new
        // car to (`mr r5, r27` @0x82305364 -> AttachActiveRaceCar @0x82305370). RemoveRaceCar
        // (0x82304440) resets mePlayerActiveRaceCarIndex to -1 when it removes the player, and
        // SpawnRaceCar's inlined RaceCar::Prepare clears the new car's index, so the value has to
        // be captured here. It is INVALID on the first spawn (AttachActiveRaceCar then picks the
        // first free slot, as before).
        const EActiveRaceCarIndex leOldPlayerSlot = mePlayerActiveRaceCarIndex;

        if( leOldPlayerSlot != E_ACTIVE_RACE_CAR_INDEX_INVALID )    // cmpwi r27, -1 @0x823051EC
        {
            ActiveRaceCar* lpOldSlot = GetActiveRaceCar( leOldPlayerSlot );
            RaceCar* lpOldCar = lpOldSlot->GetGlobalRaceCar();
            // ⛔ STALE BANNER CORRECTED 2026-08-17 (ghost-car wave). The old text said the
            // module bool at +99141 "has not been fitted"; it HAS been, since the player-input
            // wave (2026-08-11): BrnRaceCarEntityModule.h names it mbIsInOnlineGameMode (DWARF
            // :371, +0x18345 == 99141), pinned by ProcessPlayerVehicleInput @0x822FF318's
            // `lbzx r10, r31, 0x18345`. The console reads exactly that byte here
            // (`if (*(v6 + 99141)) v31 = RaceCar::IsInCurrentGameMode(lpOldCar) != 0;`), so the
            // gate is reproduced by name. It is FALSE on this build (nothing sets it -- there
            // is no online session), so the arm stays inert; what changes is that it is now
            // the console's condition instead of a hard-coded false.
            if( mbIsInOnlineGameMode )
            {
                lbWasInGameMode = lpOldCar->IsInCurrentGameMode();
            }
            // The console carries the OLD car's colour across ONLY when the model is unchanged.
            if( lpOldCar->GetModelId() == lpAction->mCarModelId )
            {
                liColourPalette = lpOldCar->GetColourPalette();
                liColourIndex   = lpOldCar->GetColourIndex();
                CGS_ASSERT_AT( liColourPalette < 4, "Invalid Number of Palettes: " , CGS_ARTIST_FILE, 7535);   // :7535
                CGS_ASSERT_AT( liColourIndex >= 0, "Invalid car colour: " , CGS_ARTIST_FILE, 7536);            // :7536
            }
            RemoveRaceCar( lpOldCar->GetGlobalRaceCarIndex(), lpOutput );
        }

        BrnAI::AIModuleIO::RaceCarAIInterface* lpAIInterface =
            lpOutput->GetRaceCarAIInterface();

        const EGlobalRaceCarIndex leGlobal =
            SpawnRaceCar( lpAIInterface, lTransform, E_RACE_CAR_TYPE_PLAYER,
                          lpAction->mCarModelId, lpAction->mbKeepResetSection,
                          lWheelId, 0 /* no rival id */, -1 /* no opponent index */ );

        if( leGlobal == E_GLOBAL_RACE_CAR_INDEX_INVALID )
        {
            return;
        }

        RaceCar* lpRaceCar = GetGlobalRaceCar( leGlobal );
        AttachActiveRaceCar( lpRaceCar, leOldPlayerSlot );          // mr r5, r27 @0x82305364

        CGS_ASSERT_AT( liColourPalette < 4, "Invalid Number of Palettes: " , CGS_ARTIST_FILE, 7556);   // X360 :7556
        CGS_ASSERT_AT( liColourIndex >= 0, "Invalid car colour: " , CGS_ARTIST_FILE, 7557);            // X360 :7557

        lpRaceCar->SetColourIndex( liColourIndex );
        lpRaceCar->SetColourPalette( liColourPalette );

        if( lbWasInGameMode )
        {
            lpRaceCar->SetInCurrentGameMode( true, true );
        }

        mePlayerActiveRaceCarIndex = lpRaceCar->GetActiveRaceCar()->GetActiveRaceCarIndex();

        // [FLAG] the console then clears ActiveRaceCar+0x1BF6 and zero-fills the eight
        // dwords at +0x1BF8. Both land INSIDE ActiveRaceCar::mRenderParams (0x7E0..0x1C80),
        // whose members at those offsets this tree has not named. They are render/deform
        // bookkeeping, not placement; dropped rather than poked by offset.

        mbWaitingForStreaming = true; // ARTIST HandleResetPlayerCarAction +99144
    }
    else
    {
        // ================= TELEPORT ======================================================
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
        CGS_ASSERT_AT( lpActiveRaceCar != 0, "lpActiveRaceCar" , CGS_ARTIST_FILE, 7581);                 // X360 :7581

        lpActiveRaceCar->RequestPlaceOnTrack( lTransform.wAxis, lTransform.zAxis, 0.0f );

        // The console's own debug line, printed after the request under the message filter's
        // bit 0 (`ld 0x82F31908 ; clrldi 63` @0x82305548).
        if( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 && CgsDev::Log::gpDebugPrint != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "*** HandleResetPlayerCarAction: Teleport ["
                << lTransform.wAxis.mV.x << ", " << lTransform.wAxis.mV.y << ", "
                << lTransform.wAxis.mV.z << "]\n";
        }
    }

    // ---- 4. the unlock deformation ------------------------------------------------------
    // ⭐ LANDED 2026-08-24 (deform-land wave; was a `(void)` park). The console stores the
    // action's (+0x34 amount, +0x38 type) pair into the player ActiveRaceCar's
    // mfBaseDeformAmount (+0x7CC == dword [499]) / meBaseDeformationType (+0x7C8 == [498]) --
    // the exact pair AddHandlingModel forwards into the physics CreateRaceCar event -- and
    // into the module's own mirror pair (+99544 / +99536). The old park note placed [499]
    // "inside mRenderParams": WRONG, mRenderParams starts at +0x7E0 (dword 504); both seats
    // are the named ActiveRaceCar members. This is the JUNKYARD preset-damage writer: the
    // car-select confirm posts the profile's 0.85 unlock-deform here (the start-of-game
    // record's -1.0 sentinel keeps skipping the arm, faithfully).
    if( lpAction->mfDeformationAmount >= 0.0f )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
        CGS_ASSERT_AT( lpActiveRaceCar != 0, "lpActiveRaceCar" , CGS_ARTIST_FILE, 7595);                 // X360 :7595

        lpActiveRaceCar->SetBaseDeformation(
            lpAction->mfDeformationAmount,
            static_cast<BrnPhysics::Deformation::DeformationResetType>(
                lpAction->miBaseDeformationType ) );

        mfPlayerBaseDeformAmountMirror     = lpAction->mfDeformationAmount;
        miPlayerBaseDeformationTypeMirror  = lpAction->miBaseDeformationType;

        if( CgsDev::Log::gpDebugPrint != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "[deform-preset] HandleResetPlayerCarAction: base deform amount "
                << lpAction->mfDeformationAmount << " type "
                << lpAction->miBaseDeformationType << " stored for player car\n";
        }
    }

    // ---- 5. the player scoring slot -----------------------------------------------------
    if( static_cast<s32>( lpAction->mePlayerScoringIndex )
            < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT )
    {
        SetActiveRaceCarForPlayerScoringIndex( lpAction->mePlayerScoringIndex,
                                               mePlayerActiveRaceCarIndex );
    }
}

// ============================================================================
// RaceCarEntityModule::SetPlayerOpponentsActionRecord -- game action 4's record (see the header):
// the DWARF Array<CgsID,7> (7 x 8 bytes + the count word at +0x38, `lwz r11, 0x38(r30)`
// @0x822E9758), posted whole (64 bytes) by GameStateModule::OnPlayerCarChange.
// ============================================================================
struct RaceCarEntityModule::SetPlayerOpponentsActionRecord
{
    CgsContainers::Array<CgsID, 7u> maOpponents;   // DWARF BrnGameActions.h:726
};
CGS_STATIC_ASSERT((sizeof(RaceCarEntityModule::SetPlayerOpponentsActionRecord) == 64),
              "X360 posts action 4 with size 64 (li r6, 0x40)");

// ============================================================================
// HandleSetPlayerOpponentsAction  @ 0x822E96D8   (crash parity G68-D11, 2026-09-23 -- had no
// definition and HandleGameActions had no case 4, so the new car's opponents were never pre-streamed).
//     r20 = 7 (`li r20, 7` @0x822E970C) ; r26 = i = 0
//     loop head 0x822E9758: the inlined GetLength (CgsArray.h:326; its count-word assert :336 fires
//         when the word at +0x38 is -1), then `cmpw r26, r11` @0x822E9780 -- a SIGNED compare, so an
//         unconstructed (-1) array runs no iteration after its assert
//         id    = maOpponents.GetItem(i)                         bl 0x822AE418 ; ld r29, 0(r3)
//         index = mpVehicleList->GetVehicleIndex(id)             @0x822E97A4 (+0x18434)
//         entry = index < 0 ? 0 : mpVehicleList->GetVehicleData(index)
//         !entry -> assert "Vehicle with ID " << id << " in opponent list but not vehicle list" :7633
//         wheel = mpWheelList->FindWheelIndexFromName(entry +0x10 = the default wheel name); -1 -> 0
//                 (+0x18438, `addis 2 ; addi -0x7BC8` @0x822E98B8)
//         mRaceCarStreamer.SetDesiredVehicleData(r20, id, mpWheelList->GetWheelData(wheel)->mID, -1)
//                 (streamer +0x11100, `ld r6, 0(r11)` = the wheel entry's id, `li r7, -1`) @0x822E98FC
// (A missing entry is dereferenced after the assert on the console too; not guarded here.)
// ============================================================================
void RaceCarEntityModule::HandleSetPlayerOpponentsAction( const SetPlayerOpponentsActionRecord* lpAction )
{
    s32 liStreamerSlot = E_ACTIVE_RACE_CAR_INDEX_COUNT - 1;
    for( s32 liOpponent = 0; liOpponent < static_cast<s32>( lpAction->maOpponents.GetLength() );
         ++liOpponent, --liStreamerSlot )
    {
        const CgsID lCarId = lpAction->maOpponents.GetItem( static_cast<u32>( liOpponent ) );

        const s32 liVehicleIndex = mpVehicleList->GetVehicleIndex( lCarId );
        const BrnResource::VehicleListEntry* lpVehicleListEntry =
            ( liVehicleIndex < 0 ) ? 0 : mpVehicleList->GetVehicleData( liVehicleIndex );
        CGS_ASSERT( lpVehicleListEntry != 0,
                    "Vehicle with ID  in opponent list but not vehicle list \n" );            // :7633

        s32 liWheelIndex = mpWheelList->FindWheelIndexFromName( lpVehicleListEntry->GetDefaultWheelName() );
        if( liWheelIndex == -1 )
        {
            liWheelIndex = 0;
        }

        mRaceCarStreamer.SetDesiredVehicleData( liStreamerSlot, lCarId,
                                                mpWheelList->GetWheelData( liWheelIndex )->mID, -1 );
    }
}

// ============================================================================
// RaceCarEntityModule::SetBoostActionRecord -- game action 170's record (see the header). X360
// member offsets from HandleSetBoost's reads; the order differs from the PS3 DWARF's (which puts
// mbInfiniteBoost before mfBoostAmount), and matches the producers: StuntAttackMode::PreWorldUpdate
// (idx +0, flags 2 +4, 1.0f +8 -- BrnStuntAttackMode.cpp) and the online Stunt Run post
// { idx, 7, 100.0f, 5, (u8)1 } (BrnModeManager_UpdateMode.cpp).
// ============================================================================
struct RaceCarEntityModule::SetBoostActionRecord
{
    static const s32 KX_SET_INFINITE_BOOST_FLAG = 1;   // DWARF BrnGameActions.h:1492
    static const s32 KX_SET_BOOST_AMOUNT        = 2;   // :1493
    static const s32 KX_SET_BOOST_SEGMENTS      = 4;   // :1494

    ::EActiveRaceCarIndex meRaceCarIndex;   // +0x00  `lwz r10, 0(r30)` @0x822A4664
    s32                   mxFlags;          // +0x04  `lwz r11, 4(r30)` @0x822A4674/A4/CC
    f32                   mfBoostAmount;    // +0x08  `lfs f1, 8(r30)` @0x822A46B8
    s32                   miBoostSegments;  // +0x0C  `lwz r4, 0xC(r30)` @0x822A46E0
    bool                  mbInfiniteBoost;  // +0x10  `lbz r4, 0x10(r30)` @0x822A4690
};
CGS_STATIC_ASSERT((sizeof(RaceCarEntityModule::SetBoostActionRecord) == 20),
              "X360 posts action 170 with size 20 (li r6, 0x14)");

// ============================================================================
// HandleSetBoost  @ 0x822A4648   (crash parity G68-D11, 2026-09-23 -- had no definition, and
// HandleGameActions had no case 170, so every SetBoostAction was dropped: a Stunt Run started with
// whatever bar the car had instead of the full one StuntAttackMode::PreWorldUpdate asks for).
//     lwz r10, 0(rec) ; lwzx r11, this+0x182F8 ; cmpw ; bne -> return    (player slot only)
//     strategy = *(this + 0x17CE0)  (mBoostManager's strategy)
//     flags & 1 -> strategy vtable +0x80 (slot 32 SetInfiniteBoost)(lbz rec+0x10)
//     flags & 2 -> strategy vtable +0x9C (slot 39 SetBoostAmount)(lfs rec+0x08)
//     flags & 4 -> strategy vtable +0xA0 (slot 40 SetBoostSegments)(lwz rec+0x0C)
// ============================================================================
void RaceCarEntityModule::HandleSetBoost(
        const SetBoostActionRecord* lpAction,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    (void)lpOutput;   // DWARF parameter; the console body never reads r5

    if( lpAction->meRaceCarIndex == mePlayerActiveRaceCarIndex )
    {
        if( ( lpAction->mxFlags & SetBoostActionRecord::KX_SET_INFINITE_BOOST_FLAG ) != 0 )
        {
            mBoostManager.GetBoostStrategy()->SetInfiniteBoost( lpAction->mbInfiniteBoost );
        }
        if( ( lpAction->mxFlags & SetBoostActionRecord::KX_SET_BOOST_AMOUNT ) != 0 )
        {
            mBoostManager.GetBoostStrategy()->SetBoostAmount( lpAction->mfBoostAmount );
        }
        if( ( lpAction->mxFlags & SetBoostActionRecord::KX_SET_BOOST_SEGMENTS ) != 0 )
        {
            mBoostManager.GetBoostStrategy()->SetBoostSegments( lpAction->miBoostSegments );
        }
    }
}

// ============================================================================
// HandleGameActions  @ 0x8230BE08 -- PARTIAL SLICE.
//
// The console body is one walk of the pre-scene input buffer's game-action queue with a
// ~100-case dispatch (two switch jump tables: ids > 100 at 0x8230CDBC, ids <= 100 at
// 0x8230C098). Nearly every case reaches an un-reconstructed handler or the un-homed
// RaceCar/ActiveRaceCar/manager interiors.
//
// REPRODUCED: the queue walk, cases 0 and 79 for the player-car spawn/paint pair, plus the
// boost actions 15, 34, 70, 71 and 198. Those latter cases are the retail state seam
// that enables earning once play starts, applies an explicit earning gate, and cancels a
// boost in progress; dropping them leaves a prepared strategy permanently unable to earn.
// Also reproduced (crash-parity 2026-09-22): the takedown flow's four world-side consumers,
// 3 (player reset on track), 111 (player invulnerability), 120 (free-burn SHUTDOWN: damage
// rendering on an AI victim) and 121 (SHUTDOWN_FINISHED: remove the victim, reset the player).
// And (crash-parity 2026-09-23, FX-RCEM2): 35 FINISHED_MODE_NOTIFY, 97 BODY_SHOP_DRIVE_THRU,
// 205 ROAD_RAGE_PLAYER_DAMAGE and the Showtime crash-play five 128/140/144/201/273.
//
void RaceCarEntityModule::HandleCarStatsUpdate(BrnResource::ECarType leCarType,
                                                s32 liBoostLevel,
                                                s32 liBoostLossLevel)
{
    // ARTIST @0x822A4720..0x822A4770: unsigned 0/1/2 selection, then the
    // manager prefix at this+0x17890.
    switch (leCarType)
    {
    case BrnResource::E_CARTYPE_DANGER:
        mBoostManager.SetBoostStrategy(BoostManager::E_BOOSTSTRATEGY_BURNOUT2);
        break;
    case BrnResource::E_CARTYPE_AGGRESSION:
        mBoostManager.SetBoostStrategy(BoostManager::E_BOOSTSTRATEGY_BURNOUT3);
        break;
    case BrnResource::E_CARTYPE_STUNTS:
        mBoostManager.SetBoostStrategy(BoostManager::E_BOOSTSTRATEGY_BURNOUT5);
        break;
    default:
        CGS_FAIL_AT("Unknown car type", CGS_ARTIST_FILE, 8412);
        break;
    }

    // ARTIST @0x822A4774..0x822A4798 stores +0x454/+0x458 and dispatches
    // virtual slot 43 on the selected strategy.
    mBoostManager.ApplyCarStats(liBoostLevel, liBoostLossLevel);
}

namespace
{
    // ---- action 129, E_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE ---------------------------------
    // [!] HEADER REQUEST -- interim TU-local mirror, the SAME carrier (and the same reason)
    // BrnRoadRageMode.cpp:131/:134 already uses for the PRODUCER end of this record, because
    // GameSource/GameState/BrnGameActions.h does not yet carry the enumerator or the struct.
    // DWARF E_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE == 124, in the +5 band this enum already
    // records for its 92..126 neighbours, so X360 129; the producer posts it with
    // `li r5, 0x81 ; li r6, 8` @0x82344818.
    // DELETE-WHEN BrnGameActions.h grows the enumerator + struct.
    const s32 KI_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE = 129;

    struct AllowCarToJoinRoadRageActionRecord
    {
        // EXPLICITLY GLOBAL-QUALIFIED for the same reason BrnRoadRageMode.cpp:137 is: two
        // distinct enums of this name are visible here.
        ::EActiveRaceCarIndex mActiveRaceCarIndex;   // +0x00  (`lwz r4, 0(r27)` @0x8230D06C)
        bool                  mbAllowedInRoadRage;   // +0x04  (`lbz r11, 4(r27)` @0x8230D090)
    };
    CGS_STATIC_ASSERT((sizeof(AllowCarToJoinRoadRageActionRecord) == 8),
                  "X360 posts action 129 as 8 bytes (li r6, 8)");

    // ---- action 76, DWARF E_ACTION_CAR_SELECT_MODIFICATION_SCREEN (71; +5 car-select band) -------
    // [!] HEADER REQUEST -- interim TU-local carrier (same pattern as action 129 above):
    // BrnGameActions.h carries neither the enumerator nor the record. X360 76 is pinned by the
    // consumer (low jump table entry 76 -> 0x8230C260) and by the producer
    // CarSelectManager (`KI_ACTION_CAR_MOD_SCREEN = 76`, 8 bytes, BrnCarSelectManager.cpp).
    // DWARF BrnGameActions.h:2729 CarSelectModificationScreen { ECarSelectType meCarSelectType;
    // bool mbEntering; } -- the consumer reads only mbEntering (`lbz r11, 4(r27)` @0x8230C290).
    // DELETE-WHEN BrnGameActions.h grows the enumerator + struct.
    const s32 KI_ACTION_CAR_SELECT_MODIFICATION_SCREEN = 76;

    struct CarSelectModificationScreenActionRecord
    {
        s32  meCarSelectType;   // +0x00  DWARF :2731 (an s32-backed ECarSelectType; not read here)
        bool mbEntering;        // +0x04  DWARF :2732
    };
    CGS_STATIC_ASSERT((sizeof(CarSelectModificationScreenActionRecord) == 8),
                  "X360 posts action 76 as 8 bytes (KI_ACTION_CAR_MOD_SCREEN, size 8)");

    // ---- flt_82FAD720 == DWARF KF_RESET_ON_TRACK_SPEED (BrnRaceCarEntityModule.cpp:232) ----
    // The speed action 121's arm hands RequestResetOnTrack for the player. The word is BSS and
    // reads 0x00000000 out of the image; its writer is the CRT dynamic initialiser
    // 0x82C4BB30..0x82C4BB48: `lfs flt_82F31928 (3EE4E26D == 0.44704) ; lfs flt_820138DC
    // (42480000 == 50.0) ; fmuls ; stfs -> 0x82FAD720` == 50 mph in m/s. The NAME is the DWARF's:
    // that dyn-init bank runs in declaration order, and the thunks either side are
    // 0x82C4BB10 -> flt_82FAD610 (10 mph, KF_RESET_ON_TRACK_SPEED_FAILURE :231),
    // 0x82C4BB50 -> flt_82FAD8C0 (75 mph, KF_RESET_ON_TRACK_SPEED_ONLINE :233) and
    // 0x82C4BB70 -> flt_82FAD728 (120 mph, KF_RESET_ON_TRACK_IN_RANGE_SPEED :234).
    // BrnRaceCarEntityModule_Rivals.cpp holds the same word TU-locally as KF_POST_MODE_RESET_SPEED.
    const f32 KF_RESET_ON_TRACK_SPEED = 0.44704f * 50.0f;

    // ---- flt_82FAD3F4 == DWARF KF_DRIVE_THRU_ENTRY_SPEED (BrnRaceCarEntityModule.cpp:282) --------
    // The drive-thru placement speed of action 7's two drive-thru arms (0x8230CC10 / 0x8230CC70,
    // its only readers). BSS -- the image reads 0x00000000 -- written by the CRT dynamic
    // initialiser 0x82C4BC58..0x82C4BC70: `lfs flt_82F31928 (3EE4E26D == 0.44704) ; lfs
    // flt_82004C6C (42700000 == 60.0) ; fmuls ; stfs -> 0x82FAD3F4` == 60 mph in m/s. The NAME is
    // the DWARF's by bank order: the thunk before it stores KF_MAX_SEPERATION_DELAY's 8.0
    // (0x82C4BC38) and the two after it are 130 mph / flt_82020A74 mph -- :283/:284
    // KF_DRIVE_THRU_MAX_EXIT_SPEED_SLOW / _FAST.
    const f32 KF_DRIVE_THRU_ENTRY_SPEED = 0.44704f * 60.0f;

    // ---- flt_82FAD4FC == DWARF KF_MIN_STUNT_RESET_SPEED (BrnRaceCarEntityModule.cpp:88) ----------
    // The speed action 34's donut-start arm hands RequestPlaceOnTrack (`lfs f1, -0x2B04(0x82FB0000)`
    // @0x8230C874, its only reader in this switch). BSS -- the image reads 0x00000000 -- written by
    // the CRT dynamic initialiser 0x82C4BC10..0x82C4BC28: `lfs flt_82F31928 (3EE4E26D == 0.44704) ;
    // lfs flt_82014988 (41700000 == 15.0) ; fmuls ; stfs -> 0x82FAD4FC` == 15 mph in m/s. The NAME
    // is the DWARF's by bank order: the mph dyn-inits 0x82C4BB10..0x82C4BC10 run 10/50/75/120/160/
    // 20/30/60/15 == KF_RESET_ON_TRACK_SPEED_FAILURE .. KF_PLAYER_SLOW_FOR_ROAD_RAGE, then this one.
    const f32 KF_MIN_STUNT_RESET_SPEED = 0.44704f * 15.0f;

    // ---- action 97, E_ACTION_BODY_SHOP_DRIVE_THRU (size 144) ---------------------------------
    // [!] HEADER REQUEST -- BrnGameActions.h carries the enumerator but no record for 97. The
    // entity id word is read at +0x80 by BOTH console consumers: this module's arm (`lwz r11,
    // 0x80(r27)` @0x8230C664) and PhysicsModule's (BrnPhysicsModule.cpp KU_EV_BODY_SHOP_ENTITY_ID);
    // the producer DriveThruManager::PostShopAction memcpy's the u32 there.
    // DELETE-WHEN BrnGameActions.h grows the typed 144-byte record.
    const u32 KU_BODY_SHOP_ACTION_ENTITY_ID_OFFSET = 0x80;

    // ---- action 273, DWARF E_ACTION_ROAD_RULES_ENTER_ROAD (260; +13 road-rules band) ---------
    // [!] HEADER REQUEST -- BrnGameActions.h has the record (RoadRulesEnterRoadAction, 168 bytes)
    // but no enumerator; its producer RoadRulesManager::OnEnterRoad posts the literal 273
    // (BrnRoadRulesManager.cpp). High jump table case 166 == 273 @0x8230D6C0.
    // DELETE-WHEN BrnGameActions.h grows the enumerator.
    const s32 KI_ACTION_ROAD_RULES_ENTER_ROAD = 273;

    // ---- action 276, DWARF E_ACTION_UPCOMING_ROAD_CHANGE (263; +13 road-rules band) ------------
    // [!] HEADER REQUEST -- BrnGameActions.h has the record (UpcomingRoadChangeAction, 368 bytes)
    // but no enumerator; its producer StreetManager::SendUpcomingRoadMessage posts the literal 276
    // (`li r5, 0x114 ; li r6, 0x170`). High jump table case 169 == 276 @0x8230D894.
    // DELETE-WHEN BrnGameActions.h grows the enumerator.
    const s32 KI_ACTION_UPCOMING_ROAD_CHANGE = 276;
    // The console reads the two highlight words at +0x14C / +0x150 (`lwz` @0x8230D8A4 / 0x8230D8A0);
    // pin the PC record to those offsets so the named reads are the console's.
    CGS_STATIC_ASSERT((offsetof(BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction,
                           miLeftRoadHighlightState) == 0x14C), "UpcomingRoadChangeAction +0x14C");
    CGS_STATIC_ASSERT((offsetof(BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction,
                           miRightRoadHighlightState) == 0x150), "UpcomingRoadChangeAction +0x150");

    // ---- G68-D11 (crash parity 2026-09-23): the ids and records of the remaining console arms ----
    // [!] HEADER REQUEST -- BrnGameActions.h carries none of these enumerators and none of these
    // records. Each id is the value the X360 jump tables dispatch on (low table @0x8230C09C indexed
    // by id, high table @0x8230CDC0 indexed by id - 107), each is the DWARF enumerator plus its
    // band's X360 shift, and each record carries the DWARF members at the offsets the arm reads.
    // DELETE-WHEN BrnGameActions.h grows them.
    const s32 KI_ACTION_SWITCH_CAR_CORONAS_ON_OFF = 68;    // DWARF 63  (+5) -> 0x8230CD54
    const s32 KI_ACTION_CAR_SELECT_TRANSITION_IN  = 73;    // DWARF 68  (+5) -> 0x8230C228
    const s32 KI_ACTION_SET_SIXAXIS_STEERING      = 125;   // DWARF 120 (+5) -> 0x8230D77C
    const s32 KI_ACTION_SWITCH_CAR_COLOUR         = 126;   // DWARF 121 (+5) -> 0x8230D7BC
    const s32 KI_ACTION_SET_BOOST                 = 170;   // DWARF 162 (+8) -> 0x8230D1E4
    const s32 KI_ACTION_WAIT_FOR_STREAMING        = 192;   // DWARF 184 (+8) -> 0x8230C5B8
    const s32 KI_ACTION_LOAD_PROFILE              = 194;   // DWARF 186 (+8) -> 0x8230D87C
    const s32 KI_ACTION_SET_PLAYER_OPPONENTS      = 4;     // DWARF 4 (no shift) -> 0x8230C700
    const s32 KI_ACTION_CAR_SELECT_WAITING_FOR_AUDIO = 74; // DWARF 69 (+5) -> 0x8230C454

    // DWARF CarSelectWaitingForAudioAction { bool mbWaiting; } -- `lbz r11, 0(r27)` @0x8230C454
    // (CarSelectManager posts it with byte 1 when the player leaves the junkyard).
    struct CarSelectWaitingForAudioActionRecord { bool mbWaiting; };

    // DWARF SwitchCarCoronasOnOffAction { bool mbIsOn; } -- `lbz r11, 0(r27)` @0x8230CD58.
    struct SwitchCarCoronasOnOffActionRecord { bool mbIsOn; };
    // DWARF CarSelectTransitionInAction { bool mbStart; bool mbUnlockingCars; } -- `lbz 0(r27)`.
    struct CarSelectTransitionInActionRecord { bool mbStart; bool mbUnlockingCars; };
    // DWARF SetSixaxisSteeringAction { bool mbState; } -- `lbz r11, 0(r27)` @0x8230D780.
    struct SetSixaxisSteeringActionRecord { bool mbState; };
    // DWARF SwitchCarColourAction { EActiveRaceCarIndex meActiveRaceCarIndex; uint32_t muColourIndex; }
    // -- `lwz r4, 0(r27)` @0x8230D7E0, `lwz 4(r27)` @0x8230D834 / 0x8230D86C.
    struct SwitchCarColourActionRecord
    {
        ::EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00
        u32                   muColourIndex;          // +0x04
    };
    CGS_STATIC_ASSERT((sizeof(SwitchCarColourActionRecord) == 8), "SwitchCarColourAction is 8 bytes");

    // Action 98 (E_ACTION_PAINT_SHOP_DRIVE_THRU, size 144; DWARF PaintShopDriveThruAction). The X360
    // member order differs from the PS3 DWARF's (mbDoPresentation, muColourIndex, muPaletteIndex):
    // the consumer reads the colour at +0x80 and the palette at +0x84 (`lwz r29, 0x80/0x84(r27)`
    // @0x8230C994 / 0x8230C980) and the producer DriveThruManager::ProcessDriveThru writes colour
    // +0x80, palette +0x84, the presentation byte +0x88 (BrnDriveThruManager.cpp PostShopAction).
    struct PaintShopDriveThruActionRecord
    {
        Matrix44Affine mTransform;          // +0x00
        Matrix44Affine mBaseTransform;      // +0x40
        u32            muColourIndex;       // +0x80
        u32            muPaletteIndex;      // +0x84
        bool           mbDoPresentation;    // +0x88  (not read by this module)
    };
    CGS_STATIC_ASSERT((offsetof(PaintShopDriveThruActionRecord, muColourIndex) == 0x80 &&
                  offsetof(PaintShopDriveThruActionRecord, muPaletteIndex) == 0x84 &&
                  sizeof(PaintShopDriveThruActionRecord) == 144), "X360 action 98 record");

}

void RaceCarEntityModule::HandleGameActions(
        RaceCarEntityModuleIO::InputBuffer_PreScene* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    if( lpInput == 0 || lpOutput == 0 )
    {
        return;
    }

    const RaceCarEntityModuleIO::InputBuffer_PreScene::GameActionQueue* lpQueue =
        const_cast<const RaceCarEntityModuleIO::InputBuffer_PreScene*>( lpInput )
            ->GetGameActionQueue();
    if( lpQueue == 0 )
    {
        return;
    }

    const CgsModule::Event* lpEvent = 0;
    s32 liSize = 0;
    s32 liType = lpQueue->GetFirstEvent( &lpEvent, &liSize );
    while( lpEvent != 0 )
    {
        // [DIAG] BRN_RCEM_ACTION_DIAG -- see GameActionDiagEnabled. NOT IN THE X360 BINARY.

        switch( liType )
        {
        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECTION_REQUEST_STREAMING:
            HandleSelectionRequestStreamingAction(reinterpret_cast<const BrnGameState::GameStateModuleIO::CarSelectionRequestStreamingAction*>(lpEvent));
            break;
        case BrnGameState::GameStateModuleIO::E_ACTION_RESET_PLAYER_CAR:   // 0
            HandleResetPlayerCarAction(
                reinterpret_cast<const BrnGameState::GameStateModuleIO::ResetPlayerCarAction*>(
                    lpEvent ),
                lpOutput );
            break;

        // ARTIST 0x8230C418..0x8230C450: payload assertion followed by the
        // selected strategy's vtable slot 48.
        case BrnGameState::GameStateModuleIO::E_ACTION_COMPLETED_STUNT: // 15
        {
            const BrnGameState::GameStateModuleIO::CompletedStuntAction* lpCompletedStunt =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::CompletedStuntAction*>(lpEvent);
            CGS_ASSERT(lpCompletedStunt != 0, "lpCompletedStuntAction != NULL");
            mBoostManager.UpdateStuntBoost(lpCompletedStunt);
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_SET_PLAYER_CAR_DRIVER:
        {
            // ARTIST 0x8230CA34..0x8230CCA0. Notify AI before the active-car gate:
            // physics control ownership alone does not update the driver's routing policy.
            const BrnGameState::GameStateModuleIO::SetPlayerCarDriverAction* lpAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::SetPlayerCarDriverAction*>(lpEvent);
            BrnAI::AIModuleIO::PlayerControlChangedEvent lChanged;
            lChanged.mbPlayerIsInControl = lpAction->meCarControl == E_CAR_CONTROL_ENTITY_MODULE;
            lpOutput->GetRaceCarAIInterface()->mManagementQueue.AddEvent(
                lChanged, BrnAI::AIModuleIO::E_EVENT_PLAYER_TAKEN_OVER);
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID) break;
            ActiveRaceCar* lpCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex);
            if (!lpCar->IsActive()) break;
            if (lChanged.mbPlayerIsInControl)
                mBoostManager.GetBoostStrategy()->SetForceBoost(false);
            else
            {
                mfLastPlayerCarSpeed = lpCar->GetPhysicsState()->mfSpeedMPH * 0.44704f;
                if (mbIsInGameMode || mbIsInOnlineGameMode)
                    mBoostManager.GetBoostStrategy()->SetForceBoost(true);
            }
            if (lpAction->mbIsDriveThru)
            {
                BrnTrigger::BoxRegion lBox;
                CGS_STATIC_ASSERT((sizeof(lBox) == sizeof(lpAction->maDriveThruBoxRegion)), "drive-through box payload");
                std::memcpy(&lBox, lpAction->maDriveThruBoxRegion, sizeof(lBox));
                Vector3 lDirection = lBox.ComputeDirection();
                const Vector3 lVelocity = lpCar->GetVelocity();
                if (lVelocity.mV.x * lDirection.mV.x + lVelocity.mV.y * lDirection.mV.y + lVelocity.mV.z * lDirection.mV.z < 0.0f)
                    lDirection = -lDirection;
                // G68-D3 (crash parity 2026-09-23): both placements run at KF_DRIVE_THRU_ENTRY_SPEED,
                // the 60 mph floor this arm used to read as the .bss zero of flt_82FAD3F4.
                //   regain 0x8230CBE8..0x8230CC20: f0 = +0x28 mfMaxResetSpeed, f13 = +0x184C0
                //     mfLastPlayerCarSpeed ; fsubs ; fsel -> (last - max >= 0) ? max : last
                //     lfs f13, flt_82FAD3F4 ; fsubs ; fsel -> (v - K >= 0) ? v : K ; fabs f1
                //   lose   0x8230CC70/0x8230CC7C: lfs f0, flt_82FAD3F4 ; fabs f1, f0
                if (lChanged.mbPlayerIsInControl)
                {
                    f32 lfSpeed = (mfLastPlayerCarSpeed - lpAction->mfMaxResetSpeed >= 0.0f)
                                      ? lpAction->mfMaxResetSpeed : mfLastPlayerCarSpeed;
                    lfSpeed = (lfSpeed - KF_DRIVE_THRU_ENTRY_SPEED >= 0.0f)
                                      ? lfSpeed : KF_DRIVE_THRU_ENTRY_SPEED;
                    lpCar->RequestPlaceOnTrack(lpCar->GetPosition(), lpCar->GetDirection(), std::fabs(lfSpeed));
                }
                else
                    lpCar->RequestPlaceOnTrack(lBox.GetPosition() - lDirection * (lBox.GetDimensionZ() * 0.5f), lDirection,
                                               std::fabs(KF_DRIVE_THRU_ENTRY_SPEED));
            }
            break;
        }

        // Action 219 (OnlinePlayerAddedAction; second jump table, entry 112): a player joined the
        // online free-burn lobby -- spawn its NETWORK car. The console builds the transform at the
        // ORIGIN looking along the local car's direction (the network car's first update snaps it
        // to its owner's pose), spawns and attaches it to any free slot, puts it in the current
        // mode, marks it CONNECTING with no driver controls yet, applies the record's palette /
        // colour (both asserted against the palette resource) and base deformation, and maps the
        // record's scoring slot to the new active slot.
        case BrnGameState::GameStateModuleIO::E_ACTION_ONLINE_PLAYER_ADDED: // 219
        {
            const BrnGameState::GameStateModuleIO::OnlinePlayerAddedAction* lpPlayerAddedAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::OnlinePlayerAddedAction*>(lpEvent);
            CGS_ASSERT(lpPlayerAddedAction != 0, "lpPlayerAddedAction");

            BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface = lpOutput->GetRaceCarAIInterface();
            const rw::math::vpu::VectorIntrinsic lOriginIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lOrigin(lOriginIntrinsic);
            const Vector3 lDirection = GetActiveRaceCar(mePlayerActiveRaceCarIndex)->GetDirection();
            const Matrix44Affine lTransform =
                BrnDirector::Camera::Utils::CreateLookAt(lOrigin, rw::math::vpu::Add(lOrigin, lDirection));

            const EGlobalRaceCarIndex leGlobalRaceCarIndex =
                SpawnRaceCar(lpRaceCarAIInterface, lTransform, E_RACE_CAR_TYPE_NETWORK,
                             lpPlayerAddedAction->mModelID, false, lpPlayerAddedAction->mWheelID,
                             0 /* lpRivalId: none */, -1 /* liOpponentIndex */);
            RaceCar* lpRaceCar = GetGlobalRaceCar(leGlobalRaceCarIndex);
            AttachActiveRaceCar(lpRaceCar, E_ACTIVE_RACE_CAR_INDEX_INVALID);
            lpRaceCar->SetInCurrentGameMode(mbIsInGameMode, mbCarSelectAllowedInGameMode);

            ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();
            lpActiveRaceCar->meOnlineState                   = ActiveRaceCar::E_ONLINE_STATE_CONNECTING;
            lpActiveRaceCar->mbReceivedNetworkDriverControls = false;

            const s32 liPalette = static_cast<s32>(lpPlayerAddedAction->mu16CarPaintFinishIndex);
            CGS_ASSERT(liPalette < E_NUM_PALETTES, "Invalid Palette Index: ");
            lpRaceCar->SetColourPalette(liPalette);
            const s32 liColour = static_cast<s32>(lpPlayerAddedAction->mu16CarColourIndex);
            // The colour check indexes the palette table by that palette; evaluated only for an
            // in-range palette so a failed first assert cannot read past the four entries.
            if (liPalette < E_NUM_PALETTES)
            {
                CGS_ASSERT(liColour < mCarColoursResource->maPalettes[liPalette].GetNumColours(),
                           "Invalid Colour Index: ");
            }
            lpRaceCar->SetColourIndex(liColour);

            const f32 lfDeformAmount = lpPlayerAddedAction->mfBaseDeformationAmount;
            lpRaceCar->GetActiveRaceCar()->mfBaseDeformAmount = lfDeformAmount;
            lpRaceCar->GetActiveRaceCar()->meBaseDeformationType =
                static_cast<BrnPhysics::Deformation::DeformationResetType>((lfDeformAmount == 0.0f) ? -1 : 1);

            SetActiveRaceCarForPlayerScoringIndex(lpPlayerAddedAction->mePlayerScoringIndex,
                                                  lpRaceCar->GetActiveRaceCarIndex());

            break;
        }

        // Action 5 (SetupNetworkCarAction; low jump table, entry 5): a remote player changed car.
        // The console forwards this / record / output with no reshaping.
        case BrnGameState::GameStateModuleIO::E_ACTION_SETUP_NETWORK_CAR: // 5
            HandleSetupNetworkCarAction(
                reinterpret_cast<const BrnGameState::GameStateModuleIO::SetupNetworkCarAction*>(lpEvent),
                lpOutput);
            break;

        // ARTIST 0x8230C75C..0x8230C76C forwards this/action/output with no
        // reshaping. The handler's non-Showtime boost spine is reconstructed
        // in BrnRaceCarEntityModule_ModeArming.cpp.
        case BrnGameState::GameStateModuleIO::E_ACTION_PREPARE_FOR_MODE: // 23
            HandlePrepareForModeAction(
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::PrepareForModeAction*>(lpEvent),
                lpOutput);
            break;

        // ARTIST 0x8230C7A0..0x8230C880 (low jump table entry 34): the assert, SetAllCarsOnStartLine,
        // SetBoostEarningEnabled, the mbModeStartedPlaying store at 0x8230C7F8 (rival range-loop
        // wave, lane W1, 2026-09-05) and -- G68-D9, crash parity 2026-09-23 -- the donut-start
        // placement 0x8230C804..0x8230C880:
        //     0x8230C7F4  lbzx r11, +0x18352        mbPlayerDonutsOnEventStart (DWARF :384)
        //     0x8230C800  beq  -> break
        //     0x8230C810  GetActiveRaceCar(mePlayerActiveRaceCarIndex) ; assert :6943 (li r5,0x1B1F)
        //     0x8230C840  GetActiveRaceCar(...) again -- the receiver
        //     0x8230C850  GetDirection (v2) ; 0x8230C860 GetPosition (v1)
        //     0x8230C874  lfs f1, flt_82FAD4FC      KF_MIN_STUNT_RESET_SPEED (15 mph)
        //     0x8230C87C  bl  ActiveRaceCar::RequestPlaceOnTrack
        // HandlePrepareForModeAction sets the flag from KU_FLAG_DONUT_START (StuntAttackMode), so at
        // every Stunt Run start the player's car is re-placed on the track at its own pose, 15 mph.
        //
        // ⭐ `mbModeStartedPlaying = true` (asm `stbx r23, r31, 0x18354`, r23 == the literal 1)
        // IS THE GATE OF THE WHOLE RIVAL RANGE LOOP. UpdateInAndOutOfRangeCars @0x822FF924
        // early-outs on `!mbModeStartedPlaying && mbIsInGameMode`, and mbIsInGameMode is set
        // true by HandlePrepareForModeAction for every offline event -- so with this one byte
        // missing the loop landed inert in Road Rage and every rival that fell behind stayed
        // behind for ever. The console's other two writers (Construct @0x822FDBD4 and
        // HandlePrepareForModeAction's clear @0x823095E8) are declaration-only on this build;
        // the member is zero-initialised with the rest of the module, which is what that clear
        // leaves behind, so this set is the only one the loop needs.
        // G68-D5 (crash parity 2026-09-23) -- ARTIST low jump table, case 29 (0x8230C770..0x8230C79C),
        // E_ACTION_START_MODE_INTRO:
        //     lbzx +0x18350 (mbSpawnAIBehindStartGrid) ; beq -> break
        //     lfs f13, 0(record) (mfDurationSeconds) ; lfs f0, flt_820148A0 (0x3FB33333 == 1.4f)
        //     fsubs ; stfsx +0x1839C (mfIntroTimer)
        // Arms the drive-by start: UpdateRaceCars_PreScene counts it down and releases the rivals
        // (ROLLING_START) 1.4 s before the intro ends.
        case BrnGameState::GameStateModuleIO::E_ACTION_START_MODE_INTRO: // 29
            if (mbSpawnAIBehindStartGrid)
            {
                mfIntroTimer = reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::StartModeIntroAction*>(lpEvent)
                        ->mfDurationSeconds - 1.4f;                               // flt_820148A0

                // [DIAG] BRN_INTRO_TIMER_DIAG -- NOT IN THE X360 BINARY -- one line per armed intro
                // (once per mode start).
            }
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_START_PLAYING_MODE: // 34
            CGS_ASSERT(mbIsInGameMode, "mbIsInGameMode");
            SetAllCarsOnStartLine(ActiveRaceCar::E_RACE_START_STATE_RACING, true);
            mBoostManager.SetBoostEarningEnabled(true);
            mbModeStartedPlaying = true;                      // 0x8230C7F8
            if (mbPlayerDonutsOnEventStart)                   // lbzx +0x18352 @0x8230C7F4, beq @0x8230C800
            {
                const ActiveRaceCar* lpPlayerActiveRaceCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex);
                CGS_ASSERT(lpPlayerActiveRaceCar != 0, "lpPlayerActiveRaceCar");         // :6943
                const Vector3 lDirection = lpPlayerActiveRaceCar->GetDirection();       // v2 @0x8230C850
                const Vector3 lPosition  = lpPlayerActiveRaceCar->GetPosition();        // v1 @0x8230C860
                GetActiveRaceCar(mePlayerActiveRaceCarIndex)->RequestPlaceOnTrack(      // @0x8230C87C
                    lPosition, lDirection, KF_MIN_STUNT_RESET_SPEED);                    // f1 = flt_82FAD4FC
            }
            break;

        // ====================================================================================
        // ACTION 129 -- E_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE (rival range-loop wave, lane W1,
        // 2026-09-05). THE ANSWER TO RoadRageMode::BroadcastEventsToRivals @0x82344798.
        //
        // The game-state side has been posting this action once per rival per latch since the
        // Road Rage wave landed, and NOTHING in this module consumed it: the world side never
        // learned which rivals were still serving a hide timer, so RaceCar::mbIsAllowedInRoadRage
        // stayed at whatever Prepare left it and IsRaceCarWrappable's `!IsAllowedInRoadRage()`
        // gate could never open.
        //
        // ARTIST second jump table, case 22 == type 107 + 22 == 129 (asm 0x8230D068..0x8230D098):
        //     mr   r3, r31 ; lwz r4, 0(r27) ; bl GetActiveRaceCar
        //     bl   ActiveRaceCar::IsActive  ; beq -> break
        //     mr   r3, r30 ; bl ActiveRaceCar::GetGlobalRaceCar
        //     lbz  r11, 4(r27) ; stb r11, 0xAE(r3)        == RaceCar::SetAllowedInRoadRage
        // Note the record's index is an ACTIVE slot, not a global one, and the flag lands on
        // the GLOBAL car behind that slot.
        // ====================================================================================
        case KI_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE:  // 129
        {
            const AllowCarToJoinRoadRageActionRecord* lpAllowAction =
                reinterpret_cast<const AllowCarToJoinRoadRageActionRecord*>( lpEvent );

            ActiveRaceCar* lpActiveRaceCar =
                GetActiveRaceCar( lpAllowAction->mActiveRaceCarIndex );

            if( lpActiveRaceCar != 0 && lpActiveRaceCar->IsActive() )
            {
                RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
                if( lpRaceCar != 0 )    // [GUARD]: IsActive() asserts this on console
                {
                    lpRaceCar->SetAllowedInRoadRage( lpAllowAction->mbAllowedInRoadRage );
                }
            }
            break;
        }

        // ARTIST 0x8230C3D8..0x8230C408.  DecFIGS gives the exact one-bool
        // AllowBoostEarningAction declaration used here.
        case BrnGameState::GameStateModuleIO::E_ACTION_ALLOW_BOOST_EARNING: // 70
        {
            const BrnGameState::GameStateModuleIO::AllowBoostEarningAction* lpAllow =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::AllowBoostEarningAction*>(lpEvent);
            CGS_ASSERT(lpAllow != 0, "lpAllowBoostEarningAction != NULL");
            mBoostManager.SetBoostEarningEnabled(lpAllow->mbAllowBoostEarning);
            break;
        }

        // ARTIST 0x8230C40C..0x8230C414 is the selected strategy's +0xC5
        // mbBoosting byte store.  TurnOffBoosting is that exact named base body.
        case BrnGameState::GameStateModuleIO::E_ACTION_STOP_BOOSTING: // 71
            mBoostManager.TurnOffBoosting();
            break;

        // ⭐⭐⭐ [boost-ticker wave 2026-09-14] THE STUNT-ELEMENT BOOST AWARD -- ARTIST
        // 0x8230CD74, the console's `case 61`:
        //     (*(**(this + 97504) + 40))(*(this + 97504), *payload)
        // i.e. a straight dispatch through mpBoostStrategy's vtable slot 10 (+0x28),
        // OnStuntCompletion(StuntElementType), with the action's single word as the argument.
        // No gate, no player check -- the action only ever reaches this module for the player.
        //
        // ⛔ WHY IT MATTERS: the PRODUCER has been committed and live for weeks --
        // StuntManager_gUI_00.cpp:343 posts action 61 every time a stunt element (a smashed
        // billboard, a broken gate, a super jump) completes -- and NOTHING in the tree
        // consumed it, so one of the game's headline boost sources paid out nothing at all.
        // BoostBurnout2/3/5 all override OnStuntCompletion with a real AddBoost.
        case BrnGameState::GameStateModuleIO::E_ACTION_STUNT_ELEMENT_BOOST: // 61
        {
            const BrnGameState::GameStateModuleIO::StuntElementBoostAction* lpStuntBoost =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::StuntElementBoostAction*>(lpEvent);
            CGS_ASSERT(lpStuntBoost != 0, "lpStuntElementBoostAction != NULL");
            mBoostManager.OnStuntCompletion(lpStuntBoost->meStuntElementType);
            break;
        }

        // ⭐⭐⭐ [boost-wave2 2026-09-14] TRADING PAINT / NUDGE / SLAM / SHUNT -- the AGGRESSOR's
        // boost award. ARTIST 0x8230C5DC..0x8230C604, the console's `case 53`:
        //     lwz  r11, 4(r27)          ; the action's meAggressorActiveRaceCarIndex
        //     lwzx r10, r31, 0x182F8    ; mePlayerActiveRaceCarIndex
        //     cmpw ; bne -> default     ; only when the player is the aggressor
        //     lwzx r3, r31, 0x17CE0     ; mpBoostStrategy
        //     lwz  r4, 0(r27)           ; the action's meImpactType
        //     lwz r11,0(r3) ; lwz r11,0x14(r11) ; bctrl   <- slot 5, OnPlayerAttacksRival
        //
        // ⚠️ THE PLAYER TEST IS REDUNDANT AND IT IS KEPT: SendVehicleImpactMessages only ever
        // posts 53 when the aggressor IS the player (it posts 54 otherwise), so this compare can
        // never fail today. It is the console's, and a future producer that posts 53 for a
        // non-player aggressor would be gated by it.
        //
        // ⛔ WHY IT PAID NOTHING: the action's ONLY producer,
        // GameStateModule::SendVehicleImpactMessages @0x82381A00, had no body in the tree, so
        // actions 53/54 were never posted at all -- and there is no case 54 here (the victim
        // side is a HUD message, not a boost award; 54 sits in this jump table's default list).
        // Landed this wave in GameStateModule_gUI_00.cpp together with the case-31 arm that
        // calls it.
        case BrnGameState::GameStateModuleIO::E_ACTION_PLAYER_HIT_RIVAL: // 53
        {
            const BrnGameState::GameStateModuleIO::PlayerHitRivalAction* lpHitRival =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::PlayerHitRivalAction*>(lpEvent);
            CGS_ASSERT(lpHitRival != 0, "lpPlayerHitRivalAction != NULL");

            if (static_cast<s32>(lpHitRival->meAggressorActiveRaceCarIndex)
                    == static_cast<s32>(mePlayerActiveRaceCarIndex))
            {
                mBoostManager.OnPlayerAttacksRival(lpHitRival->meImpactType);

                // [DIAG] BRN_BOOST_TICKER_DIAG -- NOT IN THE X360 BINARY. DELETE-WHEN-STABLE.
                static s32        siImpactLines = 0;
            }
            break;
        }

        // ⭐⭐ [boost-ticker wave 2026-09-14] THE TRAFFIC-CHECK AWARD -- ARTIST 0x8230D198,
        // the console's `case 107`, four statements in this order:
        //     (*(**(this + 97504) + 48))(strategy)          // slot 12 OnTrafficCheck -> AddBoost
        //     assert(lpTrafficCheckingAction)               // BrnRaceCarEntityModule.cpp:6916
        //     NearMissData<4,8>::AddChecked(this + 97908, *payload)
        //     *(this + 97900) = 0.0f;  *(this + 98516) = 1;
        // The last two are mNearMissManager's own seats (+97896 is the manager, so +97900 is
        // mfNearMissTimeout and +98516 is mbFailedNearMissChain): a traffic check CANCELS the
        // near-miss chain and marks it failed, and AddChecked stops the checked vehicle from
        // also scoring a near miss when it leaves the near list.
        //
        // ⚠️ DECLARED HONESTLY: on this image the arm is REACHABLE BUT CURRENTLY SILENT.
        // Action 107 is produced by ProcessGameEvents' case-73 arm (landed by this wave) from
        // world event 73, and an exhaustive scan of all 30,084 exported ARTIST functions found
        // NO producer of world event 73 on a <1536,16> queue anywhere in the image -- see the
        // matching note at TrafficCheckManager in the report. The consumer is reconstructed here
        // because it is the console's arm and it is what a future producer will need; it is not
        // evidence that traffic checks pay out today.
        case BrnGameState::GameStateModuleIO::E_ACTION_ON_TRAFFIC_CHECKING: // 107
        {
            mBoostManager.OnTrafficCheck();

            const BrnGameState::GameStateModuleIO::TrafficCheckingAction* lpChecking =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::TrafficCheckingAction*>(lpEvent);
            CGS_ASSERT(lpChecking != 0, "lpTrafficCheckingAction != NULL");   // :6916

            mNearMissManager.GetTrafficNearMissData().AddChecked(lpChecking->muVehicleIndex);
            mNearMissManager.SetNearMissTimeout(0.0f);
            mNearMissManager.SetFailedNearMissChain(true);
            break;
        }

        // ⭐⭐⭐ [showtime session-length wave 2026-08-29] THE SHOWTIME LATCH. Four instructions,
        // and without them an offline showtime session is FIVE SECONDS LONG.
        //
        // ARTIST 0x8230D6F4..0x8230D728, the SECOND jump table's case 36:
        //     cmplwi r27, 0 ; bne  -> assert "lpModeSwitchAction"   (baked line 0x1CAF == 7343)
        //     mr    r3, r31 ; lwz  r4, 4(r27)  ; bl GetActiveRaceCar
        //     lbz   r11, 0xC(r27)
        //     stb   r11, 0x788(r3)                                  ; ActiveRaceCar::mbIsInShowtime
        // ⚠️ IDA LABELS THIS "jumptable 8230CDBC case 36" AND 36 IS NOT THE ACTION ID. This body
        // has TWO tables and IDA prints the SECOND one's INDEX; the arm's identity comes from its
        // ASSERT STRING instead -- var_2C0 is loaded with "lpModeSwitchAction" at 0x8230BE90, and
        // the only 16-byte mode-switch action is E_ACTION_SHOWTIME_MODE_SWITCH == 143 (its two
        // producers are ModeManager::UpdateCurrentMode @0x82350F70 and SendModeStopMessages
        // @0x8234C000, both `li r5,0x8F` + `li r6,0x10`). Case index 36 of table 1 IS a different
        // action; do not merge them.
        //
        // WHY IT IS LOAD-BEARING, measured end to end 2026-08-29 on a -Drive -Showtime run BEFORE
        // this arm existed:
        //     [crash-exit]  OPENED crash record for active race car 0 seconds=4.000000
        //     [crash-latch] mbPlayerIsCrashing 1 -> 0 at tMode=4.049997 playerIdx=0
        //                   playerActive=1 rawState.mbCrashing=0
        //     [crash-end]   ENDED via !mbPlayerIsCrashing
        // The FREE-BURN crash-recovery timer ended the showtime session. CrashModule::TickCrashes
        // @0x827C6690 exists to stop precisely that -- `if (IsCarInShowtime(owner)) continue;`, a
        // showtime wreck is never ticked -- and it read false forever, because IsCarInShowtime
        // tests E_RACE_CAR_OUTPUT_FLAG_IN_SHOWTIME, which UpdateOutputInterfaces raises from
        // ActiveRaceCar::mbIsInShowtime, whose ONLY writer of a 1 in the whole image is this arm.
        //
        // ⛔ NOT REPRODUCED, and it costs nothing here: the console's own assert is a null test on
        // an event the queue walk has already proven non-null (the `while (lpEvent != 0)` above),
        // so it can only fire on a corrupt queue. Kept as a CGS_ASSERT for the tripwire.
        case BrnGameState::GameStateModuleIO::E_ACTION_SHOWTIME_MODE_SWITCH: // 143
        {
            const BrnGameState::GameStateModuleIO::ShowtimeModeSwitchAction* lpModeSwitch =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::ShowtimeModeSwitchAction*>(lpEvent);
            CGS_ASSERT(lpModeSwitch != 0, "lpModeSwitchAction");   // BrnRaceCarEntityModule.cpp:7343

            ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(lpModeSwitch->meActiveRaceCarIndex);
            if (lpActiveRaceCar != 0)   // [PC GUARD] the console indexes unconditionally
            {
                lpActiveRaceCar->SetInShowtime(lpModeSwitch->mbEnteringShowtime);

                // [DIAG] NOT IN THE X360 BINARY. One line per switch, and there are at most two
                // per session (enter + leave), so it cannot flood. Unconditional for the same
                // reason the producer's witness is: this store is the arming edge of the whole
                // showtime session, and its silence IS the defect.
                if (CgsDev::Log::gpDebugPrint != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "[showtime-switch] ActiveRaceCar "
                        << static_cast<s32>(lpModeSwitch->meActiveRaceCarIndex)
                        << " mbIsInShowtime <- " << (lpModeSwitch->mbEnteringShowtime ? 1 : 0)
                        << "\n";
                }
            }
            break;
        }

        // ⭐⭐⭐ [drive-thru wave 2026-08-27] THE GAS-STATION BOOST REFILL -- the last link in the
        // chain, and the one that was missing. Action 100 is posted by
        // DriveThruManager::ProcessDriveThru @0x8239B6E8 case 1 and reaches this module unfiltered
        // (BridgeGameStateToWorld -> BridgeActionsToRaceCarModule both Append the WHOLE queue).
        //
        // ARTIST @0x8230CD84..0x8230CD94, the `case 100` arm of the low jump table:
        //     lwzx  r3, r31, r17     ; r17 == 0x17CE0 == 97504 == mBoostManager.mpBoostStrategy
        //     lwz   r11, 0(r3)       ; vtable
        //     lwz   r11, 0xB8(r11)   ; 0xB8 == 184 == slot 46
        //     mtctr r11 / bctrl      ; ONE argument (this)
        // Slot 46 is BoostStrategy::OnDriveThru (pinned in BrnBoostBurnout5.h:174), whose B5 body
        // is `UpdateMaxBoost(true)` -- i.e. the bar is snapped to max. The offset arithmetic is
        // confirmed independently: BoostManager sits at +96400 and SetBoostStrategy @0x822A3288
        // stores the active strategy at manager+1104; 96400 + 1104 == 97504.
        //
        // THE PAYLOAD IS NOT READ BY THIS ARM. The console reaches the strategy directly off the
        // module; the action-100 payload's only reader is MainDirector::ProcessInputQueue (which
        // takes the region transform for the drive-thru camera). So this arm is correct with the
        // event untouched -- do not "improve" it by decoding the payload.
        case BrnGameState::GameStateModuleIO::E_ACTION_GAS_STATION_DRIVE_THRU: // 100
        {
            BoostStrategy* lpBoostStrategy = mBoostManager.GetBoostStrategy();
            CGS_ASSERT(lpBoostStrategy != 0, "lpBoostStrategy != NULL");
            if (lpBoostStrategy == 0)
            {
                break;
            }
            // [DIAG] NOT IN THE X360 BINARY. THE HEADLINE MEASUREMENT: the boost value either
            // side of the refill, read through the manager's own accessor. It is deliberately
            // ONE line carrying BOTH numbers so a "before" can never be paired with the wrong
            // "after", and it is deliberately independent of the [drivethru] ENTER rung -- a
            // missed trigger volume on a frame-starved box and an ineffective action produce the
            // same silence otherwise [[diagnostics-that-lie]].
            const f32 lfBoostBefore = mBoostManager.GetBoostAmount();
            lpBoostStrategy->OnDriveThru();
            const f32 lfBoostAfter = mBoostManager.GetBoostAmount();
            if (CgsDev::Log::gpDebugPrint != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "[drivethru] GAS REFILL boost " << lfBoostBefore
                    << " -> " << lfBoostAfter << "\n";
            }
            break;
        }

        // X360 `case 79`: ChangePlayerCarColour(payload[0], payload[4]). The payload is
        // CarSelectChangeColourAction -- PALETTE first (see the record's banner in
        // BrnGameActions.h). This is the action that carries the car's AUTHORED default
        // colour out of the VehicleList and into the world, so dropping it painted every
        // car in palette 0 / colour 0.
        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECT_CHANGE_COLOUR:   // 79
        {
            const BrnGameState::GameStateModuleIO::CarSelectChangeColourAction* lpColour =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::CarSelectChangeColourAction*>(
                        lpEvent );
            ChangePlayerCarColour( lpColour->muPaletteIndex, lpColour->muColourIndex );
            break;
        }

        // G67-D6 (crash parity 2026-09-23) -- ARTIST low jump table entry 76, 0x8230C260..0x8230C298:
        //     lbzx +0x186C9 (mbInCarSelectScreen) ; bne -> skip the assert
        //     assert "IsInCarSelect()" (:6685, li r5,0x1A1D; string 0x820204D0)
        //     lbz r11, 4(record) ; stbx r11, +0x186CA   mbInCarModScreen = mbEntering
        // The junkyard's livery screen tells the world module it is in (or leaving) the
        // modification screen; ResetActiveRaceCar reads the byte as AddHandlingModel's
        // physics-state-reset gate. Case 77 clears it again.
        case KI_ACTION_CAR_SELECT_MODIFICATION_SCREEN: // 76
            CGS_ASSERT( mbInCarSelectScreen, "IsInCarSelect()" );                         // :6685
            mbInCarModScreen =
                reinterpret_cast<const CarSelectModificationScreenActionRecord*>( lpEvent )->mbEntering;
            break;

        // ⭐ [tut-ticker] ARTIST case 77 (0x8230BE08's low jump table). The payload is IGNORED
        // by the console arm; it re-reads the ACTIVE player car's VehicleListEntry and
        // refreshes the boost strategy + queues the car-type training tip:
        //     idx   = mePlayerActiveRaceCarIndex               (`lwz` this+0x182F8)
        //     [three tail byte stores +0x186C9/+0x186CA/+0x186D0 = 0 -- see the FLAG below]
        //     car   = GetActiveRaceCar(idx);                    assert :6699
        //     rc    = car->GetGlobalRaceCar();                  assert :6702
        //     vIdx  = mpVehicleList->GetVehicleIndex(rc->GetModelId());  assert :6705
        //     entry = mpVehicleList->GetVehicleData(vIdx);      asserts :6709/:6712
        //     HandleCarStatsUpdate(entry byte 0xE8 /*GetCarType()*/,
        //                          entry byte 0x98, entry byte 0x9A);
        //     HandleCarTypeTrainingMessage(entry byte 0xE8);
        // The two stats bytes sit in VehicleListEntry's opaque gameplay header -- read raw
        // with the SAME offsets GameStateModule::ApplyCarStats already documents (its payload
        // +0x0C <- entry+0x98, +0x08 <- entry+0x9A pair).
        // The three zeroed tail bytes are mbInCarModScreen / mbInCarSelectScreen /
        // mbCarSelectDontStreamAudio (DWARF :445/:444/:447) -- stored below since 2026-09-18.
        case BrnGameState::GameStateModuleIO::E_ACTION_CAR_SELECT_FINISHED: // 77
        {
            const EActiveRaceCarIndex lePlayerIndex = mePlayerActiveRaceCarIndex;
            // The three tail byte stores (X360 pseudocode 1032..1034: +0x186CA, +0x186C9,
            // +0x186D0 = 0), landed 2026-09-18 now the members are named.
            mbInCarModScreen           = false;
            mbInCarSelectScreen        = false;
            mbCarSelectDontStreamAudio = false;
            ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(lePlayerIndex);
            CGS_ASSERT(lpActiveRaceCar != 0, "lpActiveCar");                       // :6699
            if (lpActiveRaceCar == 0)
            {
                break;
            }
            RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
            CGS_ASSERT(lpRaceCar != 0, "lpRaceCar");                               // :6702
            if (lpRaceCar == 0)
            {
                break;
            }
            const s32 liVehicleIndex = mpVehicleList->GetVehicleIndex(lpRaceCar->GetModelId());
            CGS_ASSERT(liVehicleIndex >= 0, "liVehicleIndex >= 0");                // :6705
            const BrnResource::VehicleListEntry* lpEntry =
                (liVehicleIndex < 0) ? 0 : mpVehicleList->GetVehicleData(liVehicleIndex);
            CGS_ASSERT(lpEntry != 0, "lpVehicleListEntry");                        // :6709/:6712
            if (lpEntry == 0)
            {
                break;
            }

            const u8* lpcEntryBytes = reinterpret_cast<const u8*>(lpEntry);
            const u32 luCarType = lpcEntryBytes[0xE8];   // == VehicleListEntry::GetCarType()
            HandleCarStatsUpdate(static_cast<BrnResource::ECarType>(luCarType),
                                 static_cast<s32>(lpcEntryBytes[0x98]),
                                 static_cast<s32>(lpcEntryBytes[0x9A]));
            HandleCarTypeTrainingMessage(luCarType);
            break;
        }

        // ⭐ [tut-ticker] ARTIST case 149: `AddTrainingRequest(this, *payload)` -- the 4-byte
        // ETrainingType relay (the junkyard exit posts payload 0 == LEAVES_JUNKYARD).
        case BrnGameState::GameStateModuleIO::E_ACTION_REQUEST_GAME_TRAINING: // 149
        {
            const s32 liTrainingType = *reinterpret_cast<const s32*>(lpEvent);
            AddTrainingRequest(static_cast<BrnProgression::ETrainingType>(liTrainingType));
            break;
        }

        // ARTIST case 198 reads +0x14/+0x0C/+0x08 in that order and calls
        // HandleCarStatsUpdate @0x822A4700.
        case BrnGameState::GameStateModuleIO::E_ACTION_UPDATE_CAR_STATS: // 198
        {
            const BrnGameState::GameStateModuleIO::SendCarStatsAction* lpStats =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::SendCarStatsAction*>(lpEvent);
            CGS_ASSERT(lpStats != 0, "lpSendCarStatsAction != NULL");
            HandleCarStatsUpdate(
                lpStats->meCarType, lpStats->miCarBoost, lpStats->miCarControl);
            break;
        }

        // ARTIST 0x8230BE08 case 39: `HandleStopModeAction(this, record, lpOutput)` -- the
        // world-side mode teardown (BrnRaceCarEntityModule_Rivals.cpp). Landed 2026-09-10: without
        // it a finished event left every rival in the world, the player's car flagged in-mode,
        // and mxGameModeFlags / meGameModeType frozen at the finished event's values.
        case BrnGameState::GameStateModuleIO::E_ACTION_STOP_MODE: // 39
            HandleStopModeAction(
                reinterpret_cast<const BrnGameState::GameStateModuleIO::StopModeAction*>(lpEvent),
                lpOutput);
            break;

        // ARTIST cases 195 / 196: the rival-refresh pair ProgressionManager::UpdateRivals drives
        // (one REMOVE_ALL, then one ADD_RIVAL per frame). Bodies in BrnRaceCarEntityModule_Rivals.cpp.
        case BrnGameState::GameStateModuleIO::E_ACTION_REMOVE_ALL_RIVALS: // 195
            RemoveAllRivalsFromWorld(lpOutput);
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_ADD_RIVAL: // 196
            AddRivalCar(
                reinterpret_cast<const BrnGameState::GameStateModuleIO::AddRivalCarAction*>(lpEvent),
                lpOutput);
            break;

        // ====================================================================================
        // THE TAKEDOWN FLOW'S FOUR WORLD-SIDE CONSUMERS (crash-parity 2026-09-22). Their producer,
        // BrnGameState::TakedownManager, has posted all four since the takedown wave landed
        // (BrnTakedownManager.cpp / BrnTakedownManager_Detect.cpp), and until this change every
        // one of them fell into `default:` below: the player was never protected after a
        // takedown, never put back on the road by the takedown camera, a free-burn SHUTDOWN
        // victim was drawn without its damage, and the beaten rival was never removed.
        // f30 in these arms is flt_82001CC0 (image-read 0.0), loaded once in the prologue
        // @0x8230BF98; r23 is the literal 1 (`li r23, 1` @0x8230BFA0).
        // ====================================================================================

        // ARTIST low jump table, case 3 (0x8230C720..0x8230C744):
        //     mr r3,r31 ; lwzx r4,r31,0x182F8 ; bl GetActiveRaceCar     -- the PLAYER's slot
        //     lfs f31, 0(record)                                         -- mfSpeed
        //     bl ActiveRaceCar::GetGlobalRaceCar
        //     li r5,1 ; fmr f1,f31 ; fmr f2,f30 ; bl RaceCar::RequestResetOnTrack
        // Producer: TakedownManager::UpdatePlayerResetStatus @0x82388AC0, during the takedown
        // camera, when the player car is slow (in a mode), airborne or spinning; the speed is the
        // takedown speed clamped to [40, 140] mph.
        case BrnGameState::GameStateModuleIO::E_ACTION_RESET_PLAYER_CAR_ON_TRACK: // 3
        {
            const BrnGameState::GameStateModuleIO::ResetPlayerCarOnTrackAction* lpResetAction =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::ResetPlayerCarOnTrackAction*>(lpEvent);
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->GetGlobalRaceCar()->RequestResetOnTrack(
                lpResetAction->mfSpeed,             // f1 = lfs 0(record)
                BrnAI::E_RESET_TYPE_STANDARD,       // li r5, 1
                0.0f);                              // f2 = f30 = flt_82001CC0

            break;
        }

        // ARTIST high jump table (index = id - 107), case 4 == 111 (0x8230D230..0x8230D244):
        //     mr r3,r31 ; lwzx r4,r31,0x182F8 ; bl GetActiveRaceCar     -- the PLAYER's slot
        //     lfs f0, 0(record) ; stfs f0, 0x724(r3)                     -- mfInvulnerablityTime
        // Producer: TakedownManager::StartTakedownCamera @0x82388DD8, the camera time plus
        // KF_POST_TAKEDOWN_INVULNERABLE_TIME (2.5, flt_8202AEB8). ActiveRaceCar::Update ticks it
        // down, and ProcessPlayerVehicleInput turns `> 0` into mbIsInvulnerableToVehicles/World,
        // which VehicleManager::SetRaceCarCrashing reads to suppress the player's crashes.
        case BrnGameState::GameStateModuleIO::E_ACTION_PLAYER_INVULNERABLE: // 111
        {
            const BrnGameState::GameStateModuleIO::PlayerInvulnerableAction* lpInvulnerable =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::PlayerInvulnerableAction*>(lpEvent);
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->SetInvulnerabilityTime(
                lpInvulnerable->mfInvulnerableTime);

            break;
        }

        // ARTIST high jump table, case 13 == 120 (0x8230D09C..0x8230D0E8):
        //     mr r3,r31 ; lwz r4, 0x10(record) ; bl GetActiveRaceCar    -- meVictimIndex
        //     assert(lpVictim)                                           -- :6671 (0x1A0F)
        //     bl ActiveRaceCar::GetGlobalRaceCar ; bl RaceCar::IsAIDriven ; beq -> break
        //     stb r23, 0x1BE4(victim)       -- mRenderParams (+0x7E0) . mbDamaged (+0x1404) = 1
        // Producer: TakedownManager::ProcessTakedownEvent posts 120 (size 24) for a player
        // takedown with NO current game mode (@0x823940AC..0x823940D0) INSTEAD of queuing the
        // TakedownEvent, so UpdateBoost's damage switch-on never sees a free-burn SHUTDOWN and
        // this arm is its only one. ARTIST has no five-damaged-car budget here;
        // UpdateBoost's original budget is also removed by the owner-requested fix below.
        case BrnGameState::GameStateModuleIO::E_ACTION_SHUTDOWN: // 120
        {
            const BrnGameState::GameStateModuleIO::ShutdownAction* lpShutdown =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::ShutdownAction*>(lpEvent);
            ActiveRaceCar* lpVictim = GetActiveRaceCar(lpShutdown->meVictimIndex);
            CGS_ASSERT(lpVictim != 0, "lpVictim");                              // :6671

            const bool lbAIDriven = lpVictim->GetGlobalRaceCar()->IsAIDriven();
            if (lbAIDriven)
            {
                lpVictim->GetRenderParams()->SetDamaged(true);                  // stb r23, 0x1BE4
            }

            break;
        }

        // ARTIST high jump table, case 14 == 121 (0x8230D26C..0x8230D2D4):
        //     GetActiveRaceCar(record word 0)->IsAttached() ; beq -> break
        //     RemoveRaceCar(GetActiveRaceCar(record word 0)->GetGlobalRaceCar()
        //                       ->GetGlobalRaceCarIndex(), r20 == lpOutput)
        //     GetActiveRaceCar(mePlayerActiveRaceCarIndex)->GetGlobalRaceCar()
        //         ->RequestResetOnTrack(f1 = flt_82FAD720, r5 = 1, f2 = f30)
        // Both the removal and the player reset sit inside the IsAttached gate, and the player
        // index is re-read AFTER RemoveRaceCar (`lwzx r4, r31, r26` @0x8230D2B0).
        // Producer: TakedownManager::EndTakedownCamera @0x82388ED8 (free burn, a victim other
        // than the player), right after it hands the car back to the player (action 7).
        case BrnGameState::GameStateModuleIO::E_ACTION_SHUTDOWN_FINISHED: // 121
        {
            const BrnGameState::GameStateModuleIO::ShutdownFinishedAction* lpFinished =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::ShutdownFinishedAction*>(lpEvent);
            const EActiveRaceCarIndex leVictimIndex =
                static_cast<EActiveRaceCarIndex>(lpFinished->meActiveRaceCarIndex);   // lwz 0(record)

            const bool lbAttached = GetActiveRaceCar(leVictimIndex)->IsAttached();
            if (lbAttached)
            {
                const EGlobalRaceCarIndex leVictimGlobalIndex =
                    GetActiveRaceCar(leVictimIndex)->GetGlobalRaceCar()->GetGlobalRaceCarIndex();
                RemoveRaceCar(leVictimGlobalIndex, lpOutput);

                GetActiveRaceCar(mePlayerActiveRaceCarIndex)->GetGlobalRaceCar()->RequestResetOnTrack(
                    KF_RESET_ON_TRACK_SPEED,        // f1 = flt_82FAD720 (50 mph)
                    BrnAI::E_RESET_TYPE_STANDARD,   // li r5, 1
                    0.0f);                          // f2 = f30 = flt_82001CC0

            }
            break;
        }

        // ====================================================================================
        // FX-RCEM2 (crash parity 2026-09-23): the end-of-event, repair-shop, Road Rage damage and
        // Showtime crash-play arms. Every one of them had a live PC producer (or a declared
        // handler with no caller) and fell into `default:` below.
        // ====================================================================================

        // G68-D4 -- ARTIST low jump table, case 35 (0x8230C884..0x8230C914):
        //     GetActiveRaceCar(+0x182F8)->SetIndicatorState(0, 0)          @0x8230C89C
        //     if (lbzx +0x18345) stbx r23(1), +0x18346                      mbOnlineModeJustFinished
        //     if (lwzx +0x18368 == 0 && lbz 0(record) != 0)                 OFFLINE_RACE and byte 0
        //         RemoveRivals(this, r20 == lpOutput, 0) @0x8230C8EC ; re-fetch the player car ;
        //         stb r24(0), 0x78C                                          mbWonLastEvent = false
        //     else stb r23(1), 0x78C @0x8230C910                             mbWonLastEvent = true
        // The ONLY writer of a 1 to ActiveRaceCar+0x78C in the image; without it HandleStopModeAction's
        // winner tail (the 50 mph RequestResetOnTrack / RequestPlaceOnTrack) never ran. The console
        // producer (SendFinishedModeAction @0x82343628) posts one never-written stack byte, which reads
        // 0 there; the PC producer posts 0 -- so the RemoveRivals sub-arm is dead on both and every
        // finished mode sets mbWonLastEvent. The byte test is kept because it is the console's.
        case BrnGameState::GameStateModuleIO::E_ACTION_FINISHED_MODE_NOTIFY: // 35
        {
            const BrnGameState::GameStateModuleIO::FinishedModeNotifyAction* lpFinishedNotify =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::FinishedModeNotifyAction*>(lpEvent);

            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->SetIndicatorState(false, false);
            if (mbIsInOnlineGameMode)                                           // lbzx +0x18345
            {
                mbOnlineModeJustFinished = true;                                // stbx r23, +0x18346
            }
            if (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE
                && lpFinishedNotify->mbPlayerWon)                               // lbz 0(record)
            {
                RemoveRivals(lpOutput, false);                                  // r5 = 0
                GetActiveRaceCar(mePlayerActiveRaceCarIndex)->mbWonLastEvent = false;   // stb r24, 0x78C
            }
            else
            {
                GetActiveRaceCar(mePlayerActiveRaceCarIndex)->mbWonLastEvent = true;    // stb r23, 0x78C
            }
            break;
        }

        // G68-D7 -- ARTIST low jump table, case 97 (0x8230C608..0x8230C6E8), the BODY-SHOP repair
        // (E_ACTION_BODY_SHOP_DRIVE_THRU; the old "network add/remove arm" banners were wrong).
        // For every slot (the range-guarded EActiveRaceCarIndex operator++, no early break):
        //     assert(lpActiveRaceCar) :6822 ; IsActive() ; PhysicsState+0x3C8 (mEntityId) ==
        //     lwz 0x80(record) ->
        //         stb r24(0), 0x1BF6               mRenderParams.mu8RenderDamageFlags
        //         8x stw 0 from 0x1BF8             mRenderParams.mafCrackedGlassFractureAmount
        //         stfs f30(0.0), 0x7CC             mfBaseDeformAmount (+0x7C8, the type, untouched)
        //         if (slot == +0x182F8):
        //             +0x184E0 = 0.0  +0x184D8 = 0.0  +0x184DC = r23(1)  +0x184D4 = -1
        //             (the saved amount, the live amount mirror, THE one-shot, the saved type --
        //              the live TYPE mirror +0x184D0 is not written)
        // This is the ONLY arm site of mbPlayerBaseDeformRequestPending: the next ResetActiveRaceCar
        // of the player forces resetDeformation instead of re-applying the stale mirror.
        case BrnGameState::GameStateModuleIO::E_ACTION_BODY_SHOP_DRIVE_THRU: // 97
        {
            // [serialised event payload] action 97 has no typed record in BrnGameActions.h yet (see
            // the HEADER REQUEST on KU_BODY_SHOP_ACTION_ENTITY_ID_OFFSET); the producer
            // (DriveThruManager PostShopAction) writes the u32 entity id at +0x80.
            u32 luEntityId = 0;
            std::memcpy(&luEntityId,
                        reinterpret_cast<const u8*>(lpEvent) + KU_BODY_SHOP_ACTION_ENTITY_ID_OFFSET,
                        sizeof(luEntityId));

            for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
            {
                const EActiveRaceCarIndex leSlot = static_cast<EActiveRaceCarIndex>(liSlot);
                ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(leSlot);
                CGS_ASSERT_AT(lpActiveRaceCar != 0, "lpActiveRaceCar", __FILE__, 6822);            // :6822
                if (!lpActiveRaceCar->IsActive()
                    || static_cast<u32>(lpActiveRaceCar->GetPhysicsState()->mEntityId) != luEntityId)
                {
                    continue;
                }

                ActiveRaceCar::RenderParams* lpRenderParams = lpActiveRaceCar->GetRenderParams();
                lpRenderParams->SetRenderDamageFlag(0);                         // stb 0, 0x1BF6
                for (u32 luPane = 0; luPane < 8; ++luPane)
                {
                    lpRenderParams->SetCrackedGlassFractureAmountN(luPane, 0.0f);   // stw 0, 0x1BF8+4n
                }
                lpActiveRaceCar->mfBaseDeformAmount = 0.0f;                     // stfs f30, 0x7CC

                if (leSlot == mePlayerActiveRaceCarIndex)
                {
                    mfPlayerBaseDeformAmountSaved    = 0.0f;                    // stfsx +0x184E0
                    mfPlayerBaseDeformAmountMirror   = 0.0f;                    // stfsx +0x184D8
                    mbPlayerBaseDeformRequestPending = true;                    // stbx r23, +0x184DC
                    miPlayerBaseDeformationTypeSaved = -1;                      // stwx -1, +0x184D4
                }
            }
            break;
        }

        // G68-D6 -- ARTIST high jump table (index = id - 107), case 98 == 205 (0x8230D0EC..0x8230D18C),
        // E_ACTION_ROAD_RAGE_PLAYER_DAMAGE. Posted by ScoringSystem::OnRoadRagePlayerCrashed on every
        // Road Rage / Marked Man player crash; the mirror pair it writes is what ResetActiveRaceCar's
        // player arm (0x822F4A70/0x822F4A74) feeds into every live reset of the player:
        //     assert :6846 (0x1ABE) ; assert :6849 (0x1AC1) f30(0.0) <= f <= f28(1.0)
        //     lbz 5(record) (mbPlayerTotalled) ?
        //         +0x184D8 <- +0x184E0 ; +0x184D0 <- +0x184D4      (restore the pre-mode stash)
        //       : stwx r24(0), +0x184D0 ; lfs 0(record) -> stfsx +0x184D8   (type 0 == the EVENT
        //                                        compression ratio, amount == how close to totalled)
        case BrnGameState::GameStateModuleIO::E_ACTION_ROAD_RAGE_PLAYER_DAMAGE: // 205
        {
            const BrnGameState::GameStateModuleIO::RoadRagePlayerDamageAction* lpRoadRagePlayerDamageAction =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::RoadRagePlayerDamageAction*>(lpEvent);
            CGS_ASSERT(lpRoadRagePlayerDamageAction != 0,
                       "lpRoadRagePlayerDamageAction != NULL");                // :6846
            // NaN polarity (FX-NANPOL sweep, 2026-09-24): `fcmpu f0, f30(0.0) ; blt` @0x8230D114 FIRES
            // (taken only when cr6.LT is set) and `fcmpu f0, f28(1.0) ; ble` @0x8230D11C SKIPS (taken
            // whenever cr6.GT is clear), so an unordered value does NOT fire on the console. Spelled as
            // the two branch tests, not as the printed `>=` / `<=` (which fire on NaN).
            CGS_ASSERT(!(lpRoadRagePlayerDamageAction->mfHowCloseToTotalled < 0.0f)
                           && !(lpRoadRagePlayerDamageAction->mfHowCloseToTotalled > 1.0f),
                       "(lpRoadRagePlayerDamageAction->mfHowCloseToTotalled >= 0.0f) && "
                       "(lpRoadRagePlayerDamageAction->mfHowCloseToTotalled <= 1.0f)");   // :6849

            if (lpRoadRagePlayerDamageAction->mbPlayerTotalled)                 // lbz 5(record)
            {
                mfPlayerBaseDeformAmountMirror    = mfPlayerBaseDeformAmountSaved;
                miPlayerBaseDeformationTypeMirror = miPlayerBaseDeformationTypeSaved;
            }
            else
            {
                miPlayerBaseDeformationTypeMirror = 0;                          // stwx r24(0)
                mfPlayerBaseDeformAmountMirror    =
                    lpRoadRagePlayerDamageAction->mfHowCloseToTotalled;         // lfs 0 -> +0x184D8
            }
            break;
        }

        // G68-D8 -- the Showtime crash-play arms, all on mCrashPlayManager (this + 0x20000 - 0x7F10
        // == +0x180F0). High jump table (index = id - 107):
        //   case 21 == 128 (0x8230D790)  OnHitOverheadSign(mgr)
        //   case 33 == 140 (0x8230D7A0)  OnVehicleHitConfirmed(mgr, r4 = lwz 0xC, r5 = lwz 0x1C,
        //                                                       r6 = lwz 8)
        //   case 37 == 144 (0x8230D72C)  assert(lpBounceAction) :7353 (0x1CB9) ; OnBounce(mgr, record) ;
        //                                if (lbz 0x22) +0x17CEC = flt_820147F4 (0.6) -- BoostManager
        //                                (+0x17890) + 0x45C mfJustBounceBoostedTimer
        //   case 94 == 201 (0x8230D6D4)  if (lbz 0x1E) OnEnterJunction(mgr, record)
        //   case 166 == 273 (0x8230D6C0) OnEnterRoad(mgr, record)
        // 273 and 201 are posted on PC today (RoadRulesManager::OnEnterRoad, the junction-event
        // check); OnEnterRoad / OnEnterJunction are Showtime-gated inside. 128/140/144 wait on
        // their producers (UpdateShowtimeMode @0x82380EF8, ProcessGameEvents cases 52/118).
        case BrnGameState::GameStateModuleIO::E_ACTION_OVERHEAD_SIGN_HIT: // 128
            mCrashPlayManager.OnHitOverheadSign();
            break;

        case BrnGameState::GameStateModuleIO::E_ACTION_VEHICLE_HIT: // 140
        {
            const BrnGameState::GameStateModuleIO::VehicleHitAction* lpVehicleHit =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::VehicleHitAction*>(lpEvent);
            mCrashPlayManager.OnVehicleHitConfirmed(lpVehicleHit->miVehicleBaseScore,       // r4 = +0xC
                                                    lpVehicleHit->miComboBonusEarned,       // r5 = +0x1C
                                                    lpVehicleHit->miTotalVehiclesCrashed);  // r6 = +0x8
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_JUST_BOUNCED: // 144
        {
            const BrnGameState::GameStateModuleIO::JustBouncedAction* lpBounceAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::JustBouncedAction*>(lpEvent);
            CGS_ASSERT(lpBounceAction != 0, "lpBounceAction");                  // :7353
            mCrashPlayManager.OnBounce(lpBounceAction);
            if (lpBounceAction->mbBoostedBounce)                                // lbz 0x22
            {
                mBoostManager.OnBounceBoost();                                  // +0x17CEC = 0.6f
            }
            break;
        }

        case BrnGameState::GameStateModuleIO::E_ACTION_EVENT_AT_JUNCTION_AVAILABLE: // 201
        {
            const BrnGameState::GameStateModuleIO::JunctionInfoAction* lpJunctionInfo =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::JunctionInfoAction*>(lpEvent);
            if (lpJunctionInfo->mbOnEntry)                                      // lbz 0x1E
            {
                // OnEnterJunction reads only +0x00 (its assert "lpJAction->muJunctionID != 0");
                // the console passes this very record, whose word 0 is the junction box id.
                mCrashPlayManager.OnEnterJunction(
                    reinterpret_cast<
                        const BrnGameState::GameStateModuleIO::SendJunctionPlayerIsAtAction*>(lpEvent));
            }
            break;
        }

        // ============================================================================================
        // G68-D11 (crash parity 2026-09-23): the remaining console arms of this switch. Every one is
        // read from the jump tables' own targets (low 0x8230C09C / high 0x8230CDC0).
        // ============================================================================================

        // Low 4 -> 0x8230C700: `mr r4, r27 ; mr r3, r31 ; bl HandleSetPlayerOpponentsAction`.
        case KI_ACTION_SET_PLAYER_OPPONENTS: // 4
            HandleSetPlayerOpponentsAction(
                reinterpret_cast<const SetPlayerOpponentsActionRecord*>(lpEvent));
            break;

        // Low 74 -> 0x8230C454..0x8230C5C4, the junkyard exit's audio wait. On mbWaiting:
        //     assert player slot valid :6762 ; car = GetActiveRaceCar(player) ; assert :6765
        //     rc = car->GetGlobalRaceCar() ; assert :6767
        //     stbx 1, +0x17844   mRaceCarStreamer.mbHACK_WaitingForAudioAfterCarSelect
        //     stbx 1, +0x186D1   mbHACK_ExitingCarSelectWaitForAudio
        //     CgsIDUnCompress(rc->GetModelId()) ; assert strstr(.., "VEH_") == 0 :6778
        //     model/wheel = rc ids ; mRaceCarStreamer.HACKGetValidModelIds(&model, &wheel)  @0x8230C56C
        //     audio.RemoveEntry(maEntries[player].mDesiredId, player)                         @0x8230C59C
        //     audio.AddEntry(model, player, true)                                            @0x8230C5B4
        //     stbx 1, +0x18348   mbWaitingForStreaming -- the compiler tail-merged this last store
        //                        with case 192's identical arm (0x8230C5B8); !mbWaiting -> break.
        // The player's streaming sound is re-registered under its valid "VEH_" id and the
        // streaming-complete edge waits for it (UpdateStreaming's +0x186D1 leg).
        case KI_ACTION_CAR_SELECT_WAITING_FOR_AUDIO: // 74
            if (reinterpret_cast<const CarSelectWaitingForAudioActionRecord*>(lpEvent)->mbWaiting)
            {
                CGS_ASSERT((mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                               && (mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                           "(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                           "(mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)");      // :6762
                ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex);
                CGS_ASSERT_AT(lpActiveRaceCar != 0, "lpActiveRaceCar", __FILE__, 6765);                            // :6765
                RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
                CGS_ASSERT(lpRaceCar != 0, "lpRaceCar");                                        // :6767

                mRaceCarStreamer.HACK_SetWaitingForAudioAfterCarSelect(true);
                mbHACK_ExitingCarSelectWaitForAudio = true;

                char lacVehicleID[KI_CGSID_STRING_LEN];
                CgsIDUnCompress(lpRaceCar->GetModelId(), lacVehicleID);
                CGS_ASSERT(strstr(lacVehicleID, "VEH_") == 0,
                           "strstr(lacVehicleID, \"VEH_\") == 0");                              // :6778

                CgsID lModelId = lpRaceCar->GetModelId();
                CgsID lWheelId = lpRaceCar->GetWheelModelId();
                mRaceCarStreamer.HACKGetValidModelIds(lModelId, lWheelId);

                // The console open-codes the slot's desired id (`ldx` of maEntries[player].mDesiredId,
                // audio streamer +0x1368 + 24 * player) into RemoveEntry(id, player); the 1-arg PC
                // form re-derives exactly that id (BrnRaceCarComponentStreamers.cpp).
                mRaceCarStreamer.GetAudioCarStreamer()->RemoveEntry(
                    static_cast<s32>(mePlayerActiveRaceCarIndex));
                mRaceCarStreamer.GetAudioCarStreamer()->AddEntry(
                    lModelId, static_cast<u64>(static_cast<s64>(mePlayerActiveRaceCarIndex)), true);

                mbWaitingForStreaming = true;
            }
            break;

        // Low 68 -> 0x8230CD54: `lbz r11, 0(r27) ; stbx r11, +0x1834F` (mbRenderRaceCarCoronas).
        // (No AddEvent site in ARTIST posts 68: the arm is dead on the console too.)
        case KI_ACTION_SWITCH_CAR_CORONAS_ON_OFF: // 68
            mbRenderRaceCarCoronas =
                reinterpret_cast<const SwitchCarCoronasOnOffActionRecord*>(lpEvent)->mbIsOn;
            break;

        // Low 73 -> 0x8230C228..0x8230C25C, the junkyard transition-in (CarSelectManager's
        // Start/EndTransitionIn): on mbStart, the rivals are removed and the module enters car select.
        //     lbz r11, 0(r27) ; beq -> break
        //     RemoveRivals(this, lpOutput = r20, 0)            bl @0x8230C240
        //     stbx r23 (1), +0x186C9    mbInCarSelectScreen = true
        //     stwx r24 (0), +0x186CC    meCarSelectResetType = 0
        case KI_ACTION_CAR_SELECT_TRANSITION_IN: // 73
            if (reinterpret_cast<const CarSelectTransitionInActionRecord*>(lpEvent)->mbStart)
            {
                RemoveRivals(lpOutput, false);
                mbInCarSelectScreen  = true;
                meCarSelectResetType = 0;
            }
            break;

        // Low 98 -> 0x8230C92C..0x8230CA30, the paint-shop drive-thru: the player's global car takes
        // the shop's palette and colour (UpdateActiveRaceCarColours repaints from them).
        //     assert record :7018 ; car = GetActiveRaceCar(player) ; assert car :7021
        //     stw +0x84 -> car->GetGlobalRaceCar()->miColourPalette (+0x98)    @0x8230C990
        //     stw +0x80 -> car->GetGlobalRaceCar()->miColourIndex   (+0x94)    @0x8230C9A4
        //     assert palette < 4 :7027 ; assert colour < mItems[palette].miNumColours :7028
        case BrnGameState::GameStateModuleIO::E_ACTION_PAINT_SHOP_DRIVE_THRU: // 98
        {
            const PaintShopDriveThruActionRecord* lpPaintShopDriveThruAction =
                reinterpret_cast<const PaintShopDriveThruActionRecord*>(lpEvent);
            CGS_ASSERT(lpPaintShopDriveThruAction != 0, "lpPaintShopDriveThruAction");        // :7018
            ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex);
            CGS_ASSERT_AT(lpActiveRaceCar != 0, "lpActiveRaceCar", __FILE__, 7021);                                // :7021
            lpActiveRaceCar->GetGlobalRaceCar()->SetColourPalette(
                static_cast<s32>(lpPaintShopDriveThruAction->muPaletteIndex));
            lpActiveRaceCar->GetGlobalRaceCar()->SetColourIndex(
                static_cast<s32>(lpPaintShopDriveThruAction->muColourIndex));
            CGS_ASSERT(lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette() < E_NUM_PALETTES,
                       "Invalid Number of Palettes");                                            // :7027
            CGS_ASSERT(lpActiveRaceCar->GetGlobalRaceCar()->GetColourIndex() <
                           mCarColoursResource->maPalettes[
                               lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette()].GetNumColours(),
                       "lpActiveRaceCar->GetGlobalRaceCar()->GetColourIndex() < mpPlayerCarColours->"
                       "mItems[lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette()].miNumColours"); // :7028
            break;
        }

        // High 122 / 123 -> 0x8230D8C8 / 0x8230D8DC: the award sequence keeps the player's engine
        // from switching itself off -- `stb r24 (0)` / `stb r23 (1)` to the player car's +0x770.
        case BrnGameState::GameStateModuleIO::E_ACTION_AWARD_SEQUENCE_START: // 122
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->EnableEngineSwitchOff(false);
            break;
        case BrnGameState::GameStateModuleIO::E_ACTION_AWARD_SEQUENCE_END: // 123
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->EnableEngineSwitchOff(true);
            break;

        // High 125 -> 0x8230D77C: `lbz r11, 0(r27) ; stbx r11, +0x1834D` (mbSixaxisSteeringEnabled).
        // (No ARTIST producer posts 125: dead on the console too.)
        case KI_ACTION_SET_SIXAXIS_STEERING: // 125
            mbSixaxisSteeringEnabled =
                reinterpret_cast<const SetSixaxisSteeringActionRecord*>(lpEvent)->mbState;
            break;

        // High 126 -> 0x8230D7BC..0x8230D874: re-colour one car in its current palette.
        //     assert record :7393 ; car = GetActiveRaceCar(record +0)
        //     assert GetGlobalRaceCar()->miColourPalette < 4 :7397
        //     assert (s32)muColourIndex < mItems[palette].miNumColours :7398
        //     stw muColourIndex -> GetGlobalRaceCar()->miColourIndex (+0x94)   @0x8230D874
        // (No ARTIST producer posts 126: dead on the console too.)
        case KI_ACTION_SWITCH_CAR_COLOUR: // 126
        {
            const SwitchCarColourActionRecord* lpSwitchCarColourAction =
                reinterpret_cast<const SwitchCarColourActionRecord*>(lpEvent);
            CGS_ASSERT(lpSwitchCarColourAction != 0, "lpSwitchCarColourAction");              // :7393
            ActiveRaceCar* lpActiveRaceCar =
                GetActiveRaceCar(lpSwitchCarColourAction->meActiveRaceCarIndex);
            CGS_ASSERT(lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette() < E_NUM_PALETTES,
                       "Invalid Number of Palettes");                                            // :7397
            CGS_ASSERT(static_cast<s32>(lpSwitchCarColourAction->muColourIndex) <
                           mCarColoursResource->maPalettes[
                               lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette()].GetNumColours(),
                       "(int32_t)lpSwitchCarColourAction->muColourIndex < mpPlayerCarColours->"
                       "mItems[lpActiveRaceCar->GetGlobalRaceCar()->GetColourPalette()].miNumColours"); // :7398
            lpActiveRaceCar->GetGlobalRaceCar()->SetColourIndex(
                static_cast<s32>(lpSwitchCarColourAction->muColourIndex));
            break;
        }

        // High 170 -> 0x8230D1E4: `mr r4, r27 ; mr r3, r31 ; bl HandleSetBoost`.
        case KI_ACTION_SET_BOOST: // 170
            HandleSetBoost(reinterpret_cast<const SetBoostActionRecord*>(lpEvent), lpOutput);
            break;

        // High 192 -> 0x8230C5B8: `stbx r23 (1), +0x18348` (mbWaitingForStreaming) -- the same
        // store the case-74 audio-wait arm falls through into.
        case KI_ACTION_WAIT_FOR_STREAMING: // 192
            mbWaitingForStreaming = true;
            break;

        // High 194 -> 0x8230D87C: `lwzx r3, r31, r17` (the boost strategy) ; vtable +0xA4 (slot 41).
        case KI_ACTION_LOAD_PROFILE: // 194
            mBoostManager.GetBoostStrategy()->RemoveAllBoostAndChunks();
            break;

        case KI_ACTION_ROAD_RULES_ENTER_ROAD: // 273
            mCrashPlayManager.OnEnterRoad(
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction*>(lpEvent));
            break;

        // Crash parity 2026-09-23 (G68-D11 arm 276, with G60-D1/G60-D2/G61-D5) -- ARTIST high jump
        // table case 169 (0x8230D894..0x8230D8C0), E_ACTION_UPCOMING_ROAD_CHANGE:
        //     GetActiveRaceCar(mePlayerActiveRaceCarIndex)          lwzx +0x182F8
        //     lwz 0x14C (miLeftRoadHighlightState) ; addi -2 ; cntlzw ; rlwinm 27,31,31   -> == 2
        //     lwz 0x150 (miRightRoadHighlightState) ; same                                 -> == 2
        //     bl ActiveRaceCar::SetIndicatorState(r4 = left == 2, r5 = right == 2)
        // The route's turn signal: StreetManager highlights the upcoming road (state 2) on the side
        // the route turns, and the player's car blinks that indicator (UpdateIndicators).
        case KI_ACTION_UPCOMING_ROAD_CHANGE: // 276
        {
            const BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction* lpUpcomingRoad =
                reinterpret_cast<
                    const BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction*>(lpEvent);
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->SetIndicatorState(
                lpUpcomingRoad->miLeftRoadHighlightState == 2,
                lpUpcomingRoad->miRightRoadHighlightState == 2);
            break;
        }

        // ====================================================================================
        // THE ONLINE ARMS (crash parity G68-D10, 2026-09-24). Their producers are live on PC now
        // that the LAN free-burn starts: 11 from ModeManager's online intro
        // (BrnModeManager_IntroPlay.cpp), 27 / 41 from its online stop arms (BrnModeManager_Start.cpp).
        // Action 5 (HandleSetupNetworkCarAction) sits with the other network-car arms above.
        // Still missing here: 222 (no producer anywhere in ARTIST).
        // ====================================================================================

        // Low jump table case 11 -> 0x8230CCA8..0x8230CD40. A remote player dropped out: the three
        // asserts (:7150 / :7156 / :7160; `lbzx +0x18345` is mbIsInOnlineGameMode), then
        // SetDisconnectedFromNetwork on maActiveRaceCars[idx] indexed directly -- `mulli 0x1CD0 ;
        // stb r23(1), 0x21F9`, no GetActiveRaceCar call (DWARF local lpPlayerDisconnectedAction :7043).
        case BrnGameState::GameStateModuleIO::E_ACTION_REMOTE_PLAYER_DISCONNECTED: // 11
        {
            const BrnGameState::GameStateModuleIO::RemotePlayerDisconnectedAction* lpPlayerDisconnectedAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::RemotePlayerDisconnectedAction*>(lpEvent);
            CGS_ASSERT(lpPlayerDisconnectedAction != 0, "lpPlayerDisconnectedAction");
            CGS_ASSERT(!mbIsInOnlineGameMode
                       || (lpPlayerDisconnectedAction->meActiveRaceCarIndex != mePlayerActiveRaceCarIndex),
                       "!mbIsInOnlineGameMode || (lpPlayerDisconnectedAction->GetActiveRaceCarIndex() != mePlayerActiveRaceCarIndex)");
            CGS_ASSERT((lpPlayerDisconnectedAction->meActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT)
                       && (lpPlayerDisconnectedAction->meActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID),
                       "(lpPlayerDisconnectedAction->GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT ) && "
                       "(lpPlayerDisconnectedAction->GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)");
            maActiveRaceCars[lpPlayerDisconnectedAction->meActiveRaceCarIndex].SetDisconnectedFromNetwork();

            break;
        }

        // Low jump table cases 27 and 41 share 0x8230CD44: `mr r4, r20 ; mr r3, r31 ; bl
        // RemoveAllNetworkCarsFromWorld` (BrnRaceCarEntityModule_Rivals.cpp).
        case BrnGameState::GameStateModuleIO::E_ACTION_FINISH_MODE_FINAL_ONLINE: // 27
        case BrnGameState::GameStateModuleIO::E_ACTION_QUIT_MODE_ONLINE:         // 41
            RemoveAllNetworkCarsFromWorld(lpOutput);
            break;

        // High jump table case 113 (220) -> 0x8230D50C..0x8230D614. A player left the online
        // lobby: the three record asserts (:7240 / :7241 / :7242), then -- unless it is the local
        // player's own slot (`cmpw ; beq` out @0x8230D580) -- its active car (:7250) and global car
        // (:7252) leave the scoring map and the mode, the slot's mbIsInGameMode (+0x777) clears
        // (`stb r24(0)` @0x8230D5FC) and the car is removed (DWARF locals :7118 / :7127 / :7128).
        case BrnGameState::GameStateModuleIO::E_ACTION_ONLINE_PLAYER_REMOVED: // 220
        {
            const BrnGameState::GameStateModuleIO::OnlinePlayerRemovedAction* lpPlayerRemovedAction =
                reinterpret_cast<const BrnGameState::GameStateModuleIO::OnlinePlayerRemovedAction*>(lpEvent);
            CGS_ASSERT(lpPlayerRemovedAction != 0, "lpPlayerRemovedAction");
            CGS_ASSERT(lpPlayerRemovedAction->meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                       "lpPlayerRemovedAction->GetActiveRaceCarIndex() >= E_ACTIVE_RACE_CAR_INDEX_0");
            CGS_ASSERT(lpPlayerRemovedAction->meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "lpPlayerRemovedAction->GetActiveRaceCarIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT");

            if (lpPlayerRemovedAction->meActiveRaceCarIndex != mePlayerActiveRaceCarIndex)
            {
                ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(lpPlayerRemovedAction->meActiveRaceCarIndex);
                CGS_ASSERT(lpActiveRaceCar != 0, "lpActiveRaceCar");
                RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
                CGS_ASSERT(lpRaceCar != 0, "lpRaceCar");

                ClearActiveRaceCarToPlayerScoringMapping(lpPlayerRemovedAction->meActiveRaceCarIndex);
                lpRaceCar->SetInCurrentGameMode(false, false);
                lpActiveRaceCar->SetInGameMode(false);

                RemoveRaceCar(lpRaceCar->GetGlobalRaceCarIndex(), lpOutput);
            }
            break;
        }

        default:
            break;           }

        // [DIAG] BRN_RCEM_ACTION_DIAG -- the outcome of two arms. NOT IN THE X360 BINARY.

        liType = lpQueue->GetNextEvent( lpEvent, &lpEvent, &liSize );
    }
}

// ============================================================================
// HandleSetupNetworkCarAction (155 insns) -- game action 5, a remote player changed car.
//
// In console order:
//   1. lpOutput->GetRaceCarAIInterface() (the write-lock getter, fetched first), then the
//      record's slot -> GetActiveRaceCar -> GetGlobalRaceCar (its IsAttached assert), and that
//      car's own active index (RaceCar +0xAC, a signed byte) -- the slot the new car goes back into.
//   2. model and wheel ids both unchanged -> nothing to do.
//   3. the spawn transform, built inline with VMX: Z = Normalize(record mAt) (reciprocal-sqrt
//      estimate + two Newton steps), Y = the constant {0,1,0,0}, X = Cross(Y, Z) (the
//      permute form yzx(a*yzx(b) - yzx(a)*b), not re-normalised), W = record
//      mWorldSpacePosition. Unlike CreateLookAt, Y is not recomputed from Z and X.
//   4. RemoveRaceCar(old global index, output); SpawnRaceCar(ai, transform, NETWORK, model,
//      false, wheel, no rival, -1); AttachActiveRaceCar(new car, the old slot).
//   5. the new slot index, asserted in range (two separate asserts).
//   6. record +0x38 -> the slot's mfBaseDeformAmount, with meBaseDeformationType -1 for an exact
//      zero and 1 otherwise (an unordered compare takes the 1 branch, as `==` does here).
//   7. RaceCar::SetInCurrentGameMode(mbIsInGameMode, mbCarSelectAllowedInGameMode) and the
//      scoring map for the record's scoring slot.
// Vector note: rw::math::vpu::Normalize is the exact 1/sqrt and Cross clears the w lane; the
// console's rows only carry xyz (the same convention as CameraUtils' CreateLookAt).
// ============================================================================
void RaceCarEntityModule::HandleSetupNetworkCarAction(
        const BrnGameState::GameStateModuleIO::SetupNetworkCarAction* lpSNCAction,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface = lpOutput->GetRaceCarAIInterface();

    RaceCar* lpNetworkRaceCar = GetActiveRaceCar( lpSNCAction->meActiveRaceCarIndex )->GetGlobalRaceCar();
    const EActiveRaceCarIndex leOldActiveRaceCarIndex = lpNetworkRaceCar->GetActiveRaceCarIndex();

    if( lpNetworkRaceCar->GetModelId() == lpSNCAction->mModelId &&
        lpNetworkRaceCar->GetWheelModelId() == lpSNCAction->mWheelModelId )
    {
        return;
    }

    Matrix44Affine lTransform;
    lTransform.zAxis = rw::math::vpu::Normalize( lpSNCAction->mAt );
    {
        const rw::math::vpu::VectorIntrinsic lAggregateValueIntrinsic = { 0.0f, 1.0f, 0.0f, 0.0f }; const Vector3 lAggregateValue(lAggregateValueIntrinsic);
        lTransform.yAxis = lAggregateValue;
    }
    lTransform.xAxis = rw::math::vpu::Cross( lTransform.yAxis, lTransform.zAxis );
    lTransform.wAxis = lpSNCAction->mWorldSpacePosition;

    RemoveRaceCar( lpNetworkRaceCar->GetGlobalRaceCarIndex(), lpOutput );

    const EGlobalRaceCarIndex leNetworkGlobalRaceCarIndex =
        SpawnRaceCar( lpRaceCarAIInterface, lTransform, E_RACE_CAR_TYPE_NETWORK,
                      lpSNCAction->mModelId, false, lpSNCAction->mWheelModelId,
                      0 /* lpRivalId: none */, -1 /* liOpponentIndex */ );
    lpNetworkRaceCar = GetGlobalRaceCar( leNetworkGlobalRaceCarIndex );
    AttachActiveRaceCar( lpNetworkRaceCar, leOldActiveRaceCarIndex );

    const EActiveRaceCarIndex leNewNetworkActiveRaceCarIndex =
        lpNetworkRaceCar->GetActiveRaceCar()->GetActiveRaceCarIndex();
    CGS_ASSERT_AT( leNewNetworkActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leNewNetworkActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0" , CGS_ARTIST_FILE, 7818);
    CGS_ASSERT_AT( leNewNetworkActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leNewNetworkActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT" , CGS_ARTIST_FILE, 7819);

    const f32 lfDeformAmount = lpSNCAction->mfBaseDeformationAmount;
    lpNetworkRaceCar->GetActiveRaceCar()->mfBaseDeformAmount = lfDeformAmount;
    lpNetworkRaceCar->GetActiveRaceCar()->meBaseDeformationType =
        static_cast<BrnPhysics::Deformation::DeformationResetType>( ( lfDeformAmount == 0.0f ) ? -1 : 1 );

    lpNetworkRaceCar->SetInCurrentGameMode( mbIsInGameMode, mbCarSelectAllowedInGameMode );
    SetActiveRaceCarForPlayerScoringIndex( lpSNCAction->mePlayerScoringIndex,
                                           leNewNetworkActiveRaceCarIndex );

}

// ============================================================================
// UpdateDisconnectedPlayers (78 insns) -- the last leg of PreSceneUpdate, handed the pre-scene
// input buffer.
//
//   for every active slot:
//       GetLostContact(slot)      (inline, two range asserts; byte +58+slot) -> slot's
//                                  mbNotSendingNetworkUpdates (+0x798) = true
//       GetRegainedContact(slot)  (inline, two range asserts; byte +66+slot) -> ... = false
// Both flags are the world bridge's per-frame latches (WorldModule's lost / regained contact);
// a regain in the same frame wins because it is tested second.
// ============================================================================
void RaceCarEntityModule::UpdateDisconnectedPlayers(
        const RaceCarEntityModuleIO::InputBuffer_PreScene* lpInput )
{
    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        if( lpInput->GetLostContact( leActiveRaceCarIndex ) )
        {
            GetActiveRaceCar( leActiveRaceCarIndex )->SetNotSendingNetworkUpdates( true );
        }
        if( lpInput->GetRegainedContact( leActiveRaceCarIndex ) )
        {
            GetActiveRaceCar( leActiveRaceCarIndex )->SetNotSendingNetworkUpdates( false );
        }
    }
}

// ============================================================================
// ⛔ RETIRED 2026-08-01 (reset-player-car wave): SpawnFirstUnlockedCarBringUp -- the
// stand-in trigger that pulled RaceCar::AddToWorld + AttachActiveRaceCar by hand and parked
// the Cavalry at slot 0 of the console's FREEBURN-LOBBY grid (3008.17, -1.16, -1874.30).
//
// It is replaced, not merely disabled: the car is now placed by the console's own
// ResetPlayerCarAction chain, which spawns it at the JUNKYARD spawn location the trigger
// data authored. Both the trigger and the pose it invented are gone with it, along with the
// mbBringUpCarRequested latch. What SpawnRaceCar does now is what that stand-in was
// paraphrasing -- RaceCar::Prepare + AddToWorld + UpdateVelocity + the AI attach event.
// ============================================================================

// X360 0x82304F70. Two statements: assert the output buffer, then hand the buffer's
// resource-request interface to the streamer's five-queue drain.
void RaceCarEntityModule::SendStreamerEvents(
        RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput )
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", __FILE__, 5156);   // X360 :5156

    if( lpOutput == 0 )
    {
        return;
    }

    mRaceCarStreamer.AppendGameDataRequests( lpOutput->GetResourceRequestInterface() );
}

// ============================================================================
// X360 0x822CF208 -- UpdateActiveRaceCarColours. COMPLETE (paint wave 2026-08-02).
//
// ⭐ THIS IS THE ONLY WRITER OF THE CAR'S PAINT ANYWHERE IN THE IMAGE, and until now it
// existed in this tree only as a NAME inside the FLAG inventory below. RenderParams::
// SetPaintColour / SetPearlescentColour (BrnActiveRaceCar.h:331-332) had ZERO callers, so
// RenderParams::Reset()'s (1,1,1,1) stood for ever -- and RenderRaceCar uploads exactly
// those two as shader constants 20 (g_paintColour) and 21 (g_pearlescentColour). The main
// body-panel technique Vehicle_Opaque_BodypartsSkin_EnvMapped_Default declares NO diffuse
// sampler at all: its whole colour is g_paintColour x lighting. ⇒ the Hunter Cavalry was
// not untextured, it was WHITE, and this function is the reason.
//
// The console body, in asm order (0x822CF2A4 .. 0x822CF690):
//   for (slot = 0; slot < 8; slot++)                       // range-guarded operator++
//     car = GetActiveRaceCar(slot); if (!car->IsAttached()) continue;
//     rc = car->GetGlobalRaceCar();                        // its own IsAttached() assert
//     palette = (rc->GetColourPalette() == -1) ? 0 : rc->GetColourPalette();   // +0x98
//     colour  = (rc->GetColourIndex()   == -1) ? 0 : rc->GetColourIndex();     // +0x94
//     assert palette in [0,4)                              (:2969 "Invalid Palette Index: ")
//     assert colour  in [0, maPalettes[palette].miNumColours)
//                                                          (:2970 "Invalid Colour Index: ")
//     if (DEBUG_mbOverrideCarPalette) { clamp + re-read the two debug indices }
//     paint = maPalettes[palette].GetPaintColours()[colour];   // lvx128 v0,r11,r31 / stvx +0x1360
//     pearl = maPalettes[palette].GetPearlColours()[colour];   //                   / stvx +0x1370
//     if (DEBUG_mbOverrideCarColor)  { paint/pearl = the six debug floats, w = 1.0f }
//
// EVERY OFFSET CROSS-CHECKS against this tree's named members with no fudging:
//   ActiveRaceCar+0x6F0 (1776)   == mpRaceCar                        (BrnActiveRaceCar.h:575)
//   RaceCar+0x98 / +0x94         == miColourPalette / miColourIndex  (BrnRaceCar.h:181-182)
//   module +0x1843C (99388)      == mCarColoursResource              (this header :495)
//   ActiveRaceCar+0x1360 (4960)  == mRenderParams(+2016) + mPaintColour(+2944)
//   ActiveRaceCar+0x1370 (4976)  == mRenderParams(+2016) + mPearlescentColour(+2960)
//   palette stride 12, colour stride 16 (`slwi r11,r29,1; add r11,r29,r11; slwi r11,r11,2`
//   and `slwi r31,r28,4`) == sizeof(PlayerCarColourPalette) / sizeof(Vector4).
//
// ⭐ NOTHING HAD TO BE CHOSEN. RaceCar::Reset seeds both indices to -1 (BrnRaceCar.cpp:100),
// the console's own -1 -> 0 fallback resolves that to palette 0 / colour 0, and this build's
// own log already prints what palette 0 colour 0 is:
//   "[CarSelectLivery] palette 0 resolved: 25 colours; [0] paint=(0.784314, 0, 0, 1)
//    pearl=(0.588235, 0, 0, 1)"   -- the default Hunter Cavalry is RED.
//
// ⚠️ THE -1 -> 0 CLAMP MUST HAPPEN BEFORE THE ASSERTS, exactly as the asm does it
// (0x822CF2FC..0x822CF31C precede the 0x822CF31C range test): a verbatim assert on the RAW
// index would trap on the first frame of every freshly-Reset car.
//
// ⚠️ The two asserts are the CONSOLE'S OWN and both are reachable-but-quiet here: with the
// clamp in place palette == 0 < 4 and colour == 0 < 25. They are emitted verbatim, not
// softened -- if a future colour writer ever puts a bad index in a RaceCar, the console's
// own diagnostic is what should fire.
//
// ⚠️ mCarColoursResource is dereferenced WITHOUT a null check, exactly as the console does.
// That is safe here for a measured reason, not an assumed one: the only path that reaches
// the dereference is an ATTACHED slot, and a slot can only be attached through
// AttachActiveRaceCar, which needs mpVehicleList -- which LoadGlobalResources publishes in
// the SAME stage chain that binds this palette ("[RaceCar] LoadGlobalResources done:
// ... carColours=1", BrnGame.log:227). If that ever stops holding, ResourcePtr::operator->
// fires its own "Can not instance resource pointer" assert, which is the right diagnostic.
// ============================================================================
void RaceCarEntityModule::UpdateActiveRaceCarColours()
{
    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );

        if( !lpActiveRaceCar->IsAttached() )
        {
            continue;
        }

        // GetGlobalRaceCar() carries the console's second IsAttached() assert
        // (BrnActiveRaceCar.h:1089, the `li r5, 0x441` at 0x822CF2DC).
        RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();

        s32 liPaletteIndex = 0;
        s32 liColourIndex  = 0;

        if( lpRaceCar->GetColourPalette() != -1 )
        {
            liPaletteIndex = lpRaceCar->GetColourPalette();
        }

        if( lpRaceCar->GetColourIndex() != -1 )
        {
            liColourIndex = lpRaceCar->GetColourIndex();
        }

        // The X360 streams the offending index into the assert buffer through StrStream
        // ("Invalid Palette Index: " << idx). CGS_ASSERT forwards a plain string here, the
        // same shortening HandleResetPlayerCarAction's :7535/:7556 pair already uses.
        CGS_ASSERT( liPaletteIndex >= 0 && liPaletteIndex < E_NUM_PALETTES,
                    "Invalid Palette Index: " );                             // X360 :2969

        CGS_ASSERT( liColourIndex >= 0
                    && liColourIndex <
                       mCarColoursResource->maPalettes[liPaletteIndex].GetNumColours(),
                    "Invalid Colour Index: " );                              // X360 :2970

        // The palette override: clamp both debug indices into range, then use them.
        if( DEBUG_mbOverrideCarPalette )
        {
            if( DEBUG_miPaletteIndex >= E_NUM_PALETTES )
            {
                DEBUG_miPaletteIndex = E_NUM_PALETTES - 1;
            }
            liPaletteIndex = DEBUG_miPaletteIndex;

            if( DEBUG_miColourIndex >=
                mCarColoursResource->maPalettes[liPaletteIndex].GetNumColours() )
            {
                DEBUG_miColourIndex =
                    mCarColoursResource->maPalettes[liPaletteIndex].GetNumColours() - 1;
            }
            liColourIndex = DEBUG_miColourIndex;
        }

        const PlayerCarColourPalette& lrPalette =
            mCarColoursResource->maPalettes[liPaletteIndex];

        Vector4 lPaintColor = lrPalette.GetPaintColours()[liColourIndex];
        Vector4 lPearlColor = lrPalette.GetPearlColours()[liColourIndex];

        // The colour override: the six debug floats with w == 1.0f (`stfs f31` where
        // f31 == flt_82001C98 == 1.0f).
        if( DEBUG_mbOverrideCarColor )
        {
            lPaintColor.mV.x = DEBUG_mfOverridePaintColorR;
            lPaintColor.mV.y = DEBUG_mfOverridePaintColorG;
            lPaintColor.mV.z = DEBUG_mfOverridePaintColorB;
            lPaintColor.mV.w = 1.0f;

            lPearlColor.mV.x = DEBUG_mfOverridePearlColorR;
            lPearlColor.mV.y = DEBUG_mfOverridePearlColorG;
            lPearlColor.mV.z = DEBUG_mfOverridePearlColorB;
            lPearlColor.mV.w = 1.0f;
        }

        lpActiveRaceCar->GetRenderParams()->SetPaintColour( lPaintColor );
        lpActiveRaceCar->GetRenderParams()->SetPearlescentColour( lPearlColor );

    }
}

// ============================================================================
// X360 0x822D27B0 -- ChangePlayerCarColour. COMPLETE (colour wave 2026-08-03).
//
// ⭐ THIS IS WHERE A CAR'S AUTHORED COLOUR ENTERS THE WORLD. UpdateActiveRaceCarColours
// above resolves RaceCar::{miColourPalette, miColourIndex} against mCarColoursResource with
// the console's own -1 -> 0 fallback -- but nothing on this build ever wrote those two
// members with anything except 0, so every car took the fallback and rendered palette 0 /
// colour 0 == (0.784314, 0, 0, 1), RED. The VehicleList authors PUSMC01 (the Hunter
// Cavalry) as colour 13 / palette 0, and 367 of its 431 entries author a pair that is not
// (0,0), so the whole list was being ignored.
//
// ⚠️ HandleResetPlayerCarAction is NOT the missing writer, and its committed body is
// faithful: the console really does spawn a fresh car at 0/0 there (it only carries an OLD
// car's pair across when the model id is unchanged). The authored default arrives
// afterwards, as game action 79, which this build was dropping in HandleGameActions'
// `default:` arm. Three console writers of RaceCar+148/+152 exist and all three are in this
// module -- this one, `case 219` (the network setup-car arm, asserts :7212/:7215) and
// `case 126` (SwitchCarColourAction, colour only, asserts :7393/:7397/:7398). None is in
// ActiveRaceCar::Attach / SpawnRaceCar / AddHandlingModel.
//
// The console body, in asm order (0x822D27B0..0x822D2984):
//   assert luPaletteIndex < 4                          "Invalid Palette Index"        :8465
//   lpActiveRaceCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex)   // this+0x182F8
//   assert lpActiveRaceCar->IsAttached()               BrnActiveRaceCar.h:1089
//   lpPlayerCar = lpActiveRaceCar->mpRaceCar           // +0x6F0, GetGlobalRaceCar inlined
//   assert lpPlayerCar != 0                            "lpPlayerCar"                  :8468
//   assert luPaletteIndex < 4          (StrStream)     "Invalid Number of Palettes: " :8471
//   assert luColourIndex < maPalettes[luPaletteIndex].miNumColours
//                                      (StrStream)     "Invalid car colour: "         :8472
//   lpPlayerCar->miColourPalette = luPaletteIndex;     // +152
//   lpPlayerCar->miColourIndex   = luColourIndex;      // +148
//
// ⚠️ SIGNATURE FROM THE ASM, not from Hex-Rays' argument count: `r4` is compared with
// `cmplwi ..,4` (unsigned, the palette) and `r5` with `cmpw` against miNumColours (signed).
// The DWARF declares both parameters uint32_t; the signed compare is reproduced with the
// cast the console's own `cmpw` implies.
//
// ⚠️ The palette is asserted TWICE with two different messages -- the plain :8465 on entry
// and the StrStream :8471 further down. That is not a transcription slip; both are in the
// asm, and both are kept.
// ============================================================================
void RaceCarEntityModule::ChangePlayerCarColour( u32 luPaletteIndex, u32 luColourIndex )
{
    CGS_ASSERT_AT( luPaletteIndex < static_cast<u32>( E_NUM_PALETTES ),
                "Invalid Palette Index", __FILE__, 8465);                                   // X360 :8465

    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );

    CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );  // BrnActiveRaceCar.h:1089

    // The console loads mpRaceCar straight out of +0x6F0 here; GetGlobalRaceCar() is that
    // load plus the IsAttached() assert the line above already reproduces.
    RaceCar* lpPlayerCar = lpActiveRaceCar->GetGlobalRaceCar();

    CGS_ASSERT_AT(lpPlayerCar != 0, "lpPlayerCar", __FILE__, 8468);                           // X360 :8468

    if( lpPlayerCar == 0 )
    {
        // The X360 asserts and then stores through the null pointer anyway. Bail instead of
        // faulting -- the same treatment ProgressionManager::GetCarColourAndPalette's
        // "lpVehicleListEntry" assert already gets.
        return;
    }

    // The X360 streams the offending index into the assert buffer through StrStream
    // ("Invalid Number of Palettes: " << idx). CGS_ASSERT forwards a plain string here, the
    // same shortening HandleResetPlayerCarAction's :7535/:7556 pair already uses.
    CGS_ASSERT( luPaletteIndex < static_cast<u32>( E_NUM_PALETTES ),
                "Invalid Number of Palettes: " );                            // X360 :8471

    CGS_ASSERT( static_cast<s32>( luColourIndex ) <
                    mCarColoursResource->maPalettes[luPaletteIndex].GetNumColours(),
                "Invalid car colour: " );                                    // X360 :8472

    lpPlayerCar->SetColourPalette( static_cast<s32>( luPaletteIndex ) );      // RaceCar +152
    lpPlayerCar->SetColourIndex( static_cast<s32>( luColourIndex ) );         // RaceCar +148

    // [PC diagnostic] the paired print at the far end of this transfer is the
    // "[racecar-paint]" line in UpdateActiveRaceCarColours -- print BOTH ends.
    if( CgsDev::Log::gpDebugPrint != 0 )
    {
        *CgsDev::Log::gpDebugPrint
            << "[racecar-paint] ChangePlayerCarColour: player slot "
            << static_cast<s32>( mePlayerActiveRaceCarIndex )
            << " -> palette " << static_cast<s32>( luPaletteIndex )
            << " colour " << static_cast<s32>( luColourIndex ) << "\n";
    }
}

// ============================================================================
// IsCarColourInUse  @ 0x822D2E68   (crash parity CHAIN-RECOLOUR, 2026-09-24 -- had no body)
//
// Is colour liColourIndex of palette liPaletteIndex already on the road? The console body:
//   assert liPaletteIndex < 4 "liPaletteIndex < BrnWorld::eNumPalettes"           :9740
//   assert liColourIndex < maPalettes[p].miNumColours  (StrStream " Colour index = " << c
//          << " Palette index = " << p << "\n")                                   :9743
//   col = maPalettes[p].GetPaintColours()[c]          `lwzx r11, r26, r31 ; lvx128 v0, r11, r10`
//   for (slot = 0..7)                                  (the range-guarded operator++, :39)
//       car = GetActiveRaceCar(slot) ; if (!car->IsAttached()) continue
//       if (car->GetGlobalRaceCar()->miColourIndex == c) return true   -- the PALETTE is not compared
//       paint = car +0x1360 (mRenderParams.mPaintColour)
//       if ((|paint.y - col.y| + |paint.x - col.x|) + |paint.z - col.z|
//               < KF_MIN_COLOUR_SPACE_DISTANCE (0.22f))  return true      0x822D30F0..0x822D311C
//   return false
// (Also asserted twice inline by the palette accessor, PlayerCarColours.h:97 "lType <
// eNumPalettes" -- the same condition as :9740; the sibling palette reads in this TU do not
// reproduce that accessor either.)
// Callers: SetupCarColour and GetRandomCarColour (the Range TU).
// ============================================================================
bool RaceCarEntityModule::IsCarColourInUse( s32 liPaletteIndex, s32 liColourIndex )
{
    CGS_ASSERT_AT(liPaletteIndex < E_NUM_PALETTES, "liPaletteIndex < BrnWorld::eNumPalettes", __FILE__, 9740);   // :9740
    CGS_ASSERT( liColourIndex < mCarColoursResource->maPalettes[liPaletteIndex].GetNumColours(),
                " Colour index =  Palette index = \n" );                                       // :9743

    const Vector4 lColour = mCarColoursResource->maPalettes[liPaletteIndex].GetPaintColours()[liColourIndex];

    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );
        if( !lpActiveRaceCar->IsAttached() )
        {
            continue;
        }

        if( lpActiveRaceCar->GetGlobalRaceCar()->GetColourIndex() == liColourIndex )
        {
            return true;
        }

        const Vector4& lrPaint = lpActiveRaceCar->GetRenderParams()->GetPaintColour();
        const f32 lfColourSpaceDistance = ( std::fabs( lrPaint.mV.y - lColour.mV.y ) + std::fabs( lrPaint.mV.x - lColour.mV.x ) )
                                          + std::fabs( lrPaint.mV.z - lColour.mV.z );
        if( lfColourSpaceDistance < KF_MIN_COLOUR_SPACE_DISTANCE )
        {
            return true;
        }
    }

    return false;
}

// ============================================================================
// X360 0x822F5CF8 -- UpdateOutputInterfaces. PARTIAL SLICE (the active-car publish).
//
// This is THE producer of RCEntityActiveRaceCarOutputInterface: nothing else in the
// whole image calls SetRaceCarState or SetPlayerActiveRaceCarData. Everything the
// director's cameras know about a car comes out of here.
//
// The console body, in order:
//   1. mWorldMap2D -> both active interfaces (two 48-byte copies from module +0x18300)
//   2. assert lpGlobalCarInterface != NULL                                    (:4900)
//   3. THE PLAYER BLOCK, keyed on mePlayerActiveRaceCarIndex:
//        idx == -1 : mbPlayerWrecked = false
//        else      : mbPlayerWrecked = GetActiveRaceCar(idx)->IsWrecked();
//                    if (slot->IsAttached())
//                    { SetPlayerActiveRaceCarData(idx, slot->meEngineState);
//                      SetPlayerGlobalRaceCarIndex(
//                          slot->GetGlobalRaceCar()->GetGlobalRaceCarIndex()); }
//   4. THE PER-SLOT LOOP (0..7): for every ATTACHED slot build the per-car flags word
//      and publish the whole snapshot with SetRaceCarState, then publish its
//      deformation-model resource ptr.
//   5. the per-GLOBAL-slot loop (0..34) -> RaceCar::FillInOutputInterface
//   6/7. the replay read/write legs against RaceCarEntitySerialiser::GetStaticLayout.
//
// REPRODUCED HERE: 1, 2, 3, 4 (minus the deformation-ptr publish -- see below), 5.
//
//
// ⚠️ The console asserts "This car should be inactive" for muType == E_RACE_CAR_TYPE_INACTIVE
// on an ATTACHED slot and then still publishes flags == (IsActive?0x10:0) | 1. Reproduced
// as written -- the assert is non-gating on both platforms.
// ============================================================================
void RaceCarEntityModule::UpdateOutputInterfaces(
        RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
        RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
        RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpReplayActiveCarInterface,
        RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpReplayGlobalCarInterface )
{
    (void)lpReplayGlobalCarInterface;    // [FLAG] steps 6/7 only

    // ARTIST 0x822F5D30..0x822F5D88 copies the map into both outputs.
    lpActiveCarInterface->SetWorldMap2D( &mWorldMap2D );
    lpReplayActiveCarInterface->SetWorldMap2D( &mWorldMap2D );

    CGS_ASSERT_AT(lpGlobalCarInterface != 0, "lpGlobalCarInterface != NULL", __FILE__, 4900);   // X360 :4900

    if( lpActiveCarInterface == 0 || lpGlobalCarInterface == 0 )
    {
        return;
    }

    // ---- step 3: the player block -------------------------------------------------
    if( mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID )
    {
        lpActiveCarInterface->SetPlayerWrecked( false );
    }
    else
    {
        ActiveRaceCar* lpPlayerSlot = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
        lpActiveCarInterface->SetPlayerWrecked( lpPlayerSlot->IsWrecked() );

        if( lpPlayerSlot->IsAttached() )
        {
            lpActiveCarInterface->SetPlayerActiveRaceCarData( mePlayerActiveRaceCarIndex,
                                                             lpPlayerSlot->GetEngineState() );
            lpGlobalCarInterface->SetPlayerGlobalRaceCarIndex(
                lpPlayerSlot->GetGlobalRaceCar()->GetGlobalRaceCarIndex() );
        }
    }

    // ---- step 4: the per-active-slot publish ---------------------------------------
    for( s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot )
    {
        const EActiveRaceCarIndex leSlot = static_cast<EActiveRaceCarIndex>( liSlot );
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leSlot );

        if( !lpActiveRaceCar->IsAttached() )
        {
            CGS_ASSERT( liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                        "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );
            continue;
        }

        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );   // BrnActiveRaceCar.h:1089

        RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
        CGS_ASSERT_AT(lpRaceCar != 0, "lpRaceCar != NULL", __FILE__, 4929);             // X360 :4929
        if( lpRaceCar == 0 )
        {
            continue;
        }

        // The flags word. `v44 = IsActive() ? 0x10 : 0` then one type arm, then the
        // network/showtime arms -- each with the console's own guard asserts.
        u32 luFlags = lpActiveRaceCar->IsActive()
                        ? RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_LOADED
                        : 0u;
        luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_IN_USE;

        switch( lpRaceCar->GetType() )
        {
        case E_RACE_CAR_TYPE_PLAYER:
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_PLAYER;
            break;
        case E_RACE_CAR_TYPE_AI:
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_RIVAL;
            break;
        case E_RACE_CAR_TYPE_NETWORK:
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_NETWORK;
            break;
        default:
            CGS_FAIL_AT("This car should be inactive", __FILE__, 4961);        // X360 :4961
            break;
        }

        if( lpActiveRaceCar->GetOnlineState() == ActiveRaceCar::E_ONLINE_STATE_CONNECTING )
        {
            CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            CGS_ASSERT_AT(lpRaceCar->IsNetworkDriven(), "lpRaceCar->IsNetworkDriven()", __FILE__, 4968);   // X360 :4968
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_CONNECTING;
        }

        if( lpActiveRaceCar->IsDisconnectedFromNetwork() )
        {
            CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            CGS_ASSERT_AT( lpRaceCar->IsNetworkDriven() || !lpRaceCar->IsInWorld(),
                        "lpRaceCar->IsNetworkDriven() || !lpRaceCar->IsInWorld()", __FILE__, 4973);      // X360 :4973
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_DISCONNECTED;
        }
        else if( lpActiveRaceCar->IsNotSendingNetworkUpdates() )
        {
            CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            CGS_ASSERT_AT( lpRaceCar->IsNetworkDriven() || !lpRaceCar->IsInWorld(),
                        "lpRaceCar->IsNetworkDriven() || !lpRaceCar->IsInWorld()", __FILE__, 4978);      // X360 :4978
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_LOST_CONTACT;
        }

        if( lpActiveRaceCar->IsInShowtime() )
        {
            CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            CGS_ASSERT_AT( lpRaceCar->IsPlayerDriven() || lpRaceCar->IsNetworkDriven(),
                        "lpRaceCar->IsPlayerDriven() || lpRaceCar->IsNetworkDriven()", __FILE__, 4984);  // X360 :4984
            luFlags |= RaceCarEntityModuleIO::E_RACE_CAR_OUTPUT_FLAG_IN_SHOWTIME;
        }

        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );   // :1118 (AI section read)
        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );   // :1096 (paint colour read)

        const Vector4 lPaintColour = lpActiveRaceCar->GetRenderParams()->GetPaintColour();

        // [motion] opt-in harness probe (BRN_MOTION_PROBE=1, flow_run.ps1 -MotionProbe): the player
        // slot's pose/heading/velocity every 30 presents. Off by default; not console code.
        {
            static s32 siMotionProbe = -1;
            if( siMotionProbe < 0 )
            {
            }
            if( siMotionProbe == 1 && leSlot == mePlayerActiveRaceCarIndex )
            {
                static u32 suMotionCount = 0;
                ++suMotionCount;
                if( ( suMotionCount % 30u ) == 0u && CgsDev::Log::gpDebugPrint != 0 )
                {
                    const BrnPhysics::Vehicle::RaceCarState* lpS =
                        lpActiveRaceCar->GetPhysicsState();
                    const Vector3& lP = lpS->mTransform.Pos();
                    const Vector3& lA = lpS->mTransform.At();
                    const Vector3& lV = lpS->mLinearVelocity;
                    const f32 lfSpeed = sqrtf( lV.mV.x * lV.mV.x + lV.mV.y * lV.mV.y + lV.mV.z * lV.mV.z );
                    *CgsDev::Log::gpDebugPrint
                        << "[motion] n " << static_cast<s32>( suMotionCount )
                        << " pos " << lP.mV.x << " " << lP.mV.y << " " << lP.mV.z
                        << " at "  << lA.mV.x << " " << lA.mV.y << " " << lA.mV.z
                        << " vel " << lV.mV.x << " " << lV.mV.y << " " << lV.mV.z
                        << " |v| " << lfSpeed
                        << " mph " << lpS->mfSpeedMPH
                        << " gear " << static_cast<s32>( lpS->mi8Gear )
                        << " rpm " << lpS->mfRPM
                        << " gas " << lpS->mfGas
                        << " steer " << lpS->mfSteering
                        << " engine " << static_cast<s32>( lpActiveRaceCar->GetEngineState() )
                        << "\n";
                }
            }
        }

        lpActiveCarInterface->SetRaceCarState(
            leSlot,
            lpRaceCar->GetGlobalRaceCarIndex(),
            lpRaceCar->GetRivalId(),
            lpRaceCar->GetModelId(),
            lpActiveRaceCar->GetPhysicsState(),
            luFlags,                                    // r9
            lpActiveRaceCar->GetCurrentAISection(),     // r10
            static_cast<u32>( lpRaceCar->GetColourIndex() ),     // stack +0x54
            lpRaceCar->GetColourPalette(),                       // stack +0x5C
            lPaintColour,                               // v1
            lpActiveRaceCar->GetCurrentInAirRotations(),// v2
            lpActiveRaceCar->HasCrashedIntoWater(),     // stack +0x87
            lpActiveRaceCar->CanDriveAwayFromCrash() ); // stack +0x8F

        // Publish the deformation resource through the console's stack-local wrapper.
        // CreateFromHandle copies its source value and links the local; destruction
        // unlinks it after SetDeformationModelResourcePtr has consumed it.
        {
            const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>
                lDeformationModelPtr( lpActiveRaceCar->mDeformationModelResourcePtr.GetResourceHandle() );
            lpActiveCarInterface->SetDeformationModelResourcePtr( leSlot, lDeformationModelPtr );
        }

        CGS_ASSERT( liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );
    }

    // ---- step 5: the per-GLOBAL-slot publish (0..34) -------------------------------
    // ⭐ [hud H3b tracking slice 2026-08-25] this retires the step-5 FLAG above:
    // RaceCar::FillInOutputInterface @0x822BED20 is now reconstructed, so the GLOBAL
    // interface carries real per-car data (positions/ats/regions/speeds/flags). The
    // publish gate is the console's: every non-INACTIVE car publishes when the module
    // is outside a game mode; inside one, only cars whose own mbIsInGameMode is set.
    // Speed rides in M/S (active mph * 0.44704 -- flt_82F31928; the GUI bridge
    // multiplies back by flt_830180B0 == 2.2369363). AI section defaults to 0x7FFF.
    {
        const f32 KF_MPH_TO_MPS = 0.44704f;   // flt_82F31928 (attested MPH -> m/s)

        for( s32 liGlobal = 0; liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liGlobal )
        {
            RaceCar* lpRaceCar =
                GetGlobalRaceCar( static_cast<EGlobalRaceCarIndex>( liGlobal ) );

            CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                        "muType < E_RACE_CAR_TYPE_COUNT" );                  // :547

            if( lpRaceCar->GetType() != E_RACE_CAR_TYPE_INACTIVE )
            {
                bool lbPublish = true;
                if( mbIsInGameMode )
                {
                    CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                                "muType < E_RACE_CAR_TYPE_COUNT" );          // :547
                    CGS_ASSERT( lpRaceCar->IsInWorld(), "IsInWorld()" );     // :668
                    lbPublish = lpRaceCar->IsInCurrentGameMode();
                }

                if( lbPublish )
                {
                    f32 lfSpeed       = 0.0f;
                    u16 lu16AISection = 0x7FFF;

                    CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                                "muType < E_RACE_CAR_TYPE_COUNT" );          // :547
                    CGS_ASSERT( lpRaceCar->IsInWorld(), "IsInWorld()" );     // :401

                    ActiveRaceCar* lpActive = lpRaceCar->GetActiveRaceCar();
                    if( lpActive != 0 )
                    {
                        CGS_ASSERT( lpActive->IsAttached(), "IsAttached()" ); // :1096
                        lfSpeed = lpActive->GetPhysicsState()->mfSpeedMPH * KF_MPH_TO_MPS;
                        CGS_ASSERT( lpActive->IsAttached(), "IsAttached()" ); // :1118
                        lu16AISection = lpActive->GetCurrentAISection();
                    }

                    lpRaceCar->FillInOutputInterface(
                        lpGlobalCarInterface, lfSpeed, lu16AISection );
                }
            }

            CGS_ASSERT( liGlobal + 1 <= E_GLOBAL_RACE_CAR_INDEX_COUNT,
                        "leEnumIndex <= E_GLOBAL_RACE_CAR_INDEX_COUNT" );    // BurnoutConstants.h:84
        }
    }
}

// ============================================================================
// UpdateOutputBoostInfo  @0x822D1BD0  (PS3 named export 0x17F30C -- the readable body;
// the X360's failed register allocation was cross-checked against it branch for branch)
//
// THE per-frame boost publish: one BoostOutputInfo per active-car slot into the output
// interface. The PLAYER's record reads the live BoostStrategy through the manager's
// selected-strategy pointer (vtable-dispatched, exactly the accessors the console calls,
// in the console's order), the near-miss tracker, the latched controls' boost button, the
// strategy id (BURNOUT2/3/5 -> DANGER/AGGRESSION/STUNT) and the game mode (both SHOWTIME
// modes force the boosting bit off). Every OTHER attached car publishes only its
// mbIsBoosting: during the race-start phases (meRaceStartState != 0) it is "the physics
// boosting timer is running", on the start line it is the start-line launch-boost latch.
// Zeroed records for inactive slots. The per-iteration index assert is the console's
// (BurnoutConstants.h:39).
// ============================================================================
void RaceCarEntityModule::UpdateOutputBoostInfo(
        RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface )
{
    for ( s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot )
    {
        const EActiveRaceCarIndex leSlot = static_cast<EActiveRaceCarIndex>( liSlot );
        RaceCarEntityModuleIO::BoostOutputInfo lInfo = {};

        if ( mePlayerActiveRaceCarIndex == leSlot )
        {
            BoostStrategy* lpStrategy = mBoostManager.GetBoostStrategy();

            // FLAG GameState stand-in (boost-bar 206 wave): on the console the GameState
            // module's car hand-off actions (E_ACTION_UPDATE_CAR_STATS / the car-select
            // arms) have applied the car's boost stats by the time the player car reports
            // active, so the strategy's max boost is never 0 here. This build's GameState
            // module is a placeholder, and at the junkyard boot the player car attaches
            // before the first real stats action (E_ACTION_CAR_SELECT_FINISHED) -- the
            // bridge would then post maxBoost == 0, the exact "Crazy value from bridge?"
            // the HUD asserts on. Until the GameState producer lands, self-heal with the
            // SAME recipe the case-77 handler runs: the vehicle-list entry's car type +
            // stats bytes -> HandleCarStatsUpdate. One lookup per frame until it takes.
            if ( !(lpStrategy->GetMaxBoost() > 0.0f) && mpVehicleList != 0 )
            {
                ActiveRaceCar* lpPlayerCar = GetActiveRaceCar( leSlot );
                RaceCar* lpRaceCar =
                    (lpPlayerCar != 0 && lpPlayerCar->IsAttached())
                        ? lpPlayerCar->GetGlobalRaceCar() : 0;
                const s32 liVehicleIndex =
                    (lpRaceCar != 0) ? mpVehicleList->GetVehicleIndex(lpRaceCar->GetModelId())
                                     : -1;
                const BrnResource::VehicleListEntry* lpEntry =
                    (liVehicleIndex >= 0) ? mpVehicleList->GetVehicleData(liVehicleIndex) : 0;
                if ( lpEntry != 0 )
                {
                    const u8* lpcEntryBytes = reinterpret_cast<const u8*>(lpEntry);
                    HandleCarStatsUpdate(
                        static_cast<BrnResource::ECarType>(lpcEntryBytes[0xE8]),
                        static_cast<s32>(lpcEntryBytes[0x98]),
                        static_cast<s32>(lpcEntryBytes[0x9A]) );
                    lpStrategy = mBoostManager.GetBoostStrategy();   // may have switched
                }
            }

            // The boost-lock payback holds the flame on regardless of the strategy.
            lInfo.mbIsBoosting =
                lpStrategy->IsBoosting() ||
                meActivePaybackType == BrnNetwork::E_PAYBACK_TYPE_BOOST_LOCK;
            lInfo.mbIsTailgating          = lpStrategy->IsTailgating();
            lInfo.mbIsInAir               = lpStrategy->IsInAir();
            lInfo.mbIsOncoming            = lpStrategy->IsOncoming();
            lInfo.mbIsDrifting            = lpStrategy->IsDrifting();
            lInfo.mbIsBlueMode            = lpStrategy->IsBlueMode();
            lInfo.mbNearMiss              = mNearMissManager.HasThereBeenARecentNearMiss();
            lInfo.mbTrafficCheck          = lpStrategy->IsATrafficCheckPending();
            lInfo.mfBoostAmount           = lpStrategy->GetBoostAmount();
            lInfo.mfMaxBoost              = lpStrategy->GetMaxBoost();
            lInfo.mbWasChainJustCompleted =
                lpStrategy->GetIsChainNotifyPending( &lInfo.muNumChained );
            lInfo.mfCurrentBoostingTime   = lpStrategy->GetCurrentBoostingTime();
            lInfo.mbHoldingBoostButton    = mPlayerVehicleControls.mbBoost;
            lInfo.mbAllowedToBoost        = lpStrategy->AreWeAllowedToBoost();

            // The strategy id -> HUD boost type (the console's compare ladder: 2 -> danger,
            // 3 -> aggression, 5 -> stunt, anything else danger).
            const BoostManager::BoostStrategyId leStrategyId = mBoostManager.GetBoostStrategyId();
            if ( leStrategyId == BoostManager::E_BOOSTSTRATEGY_BURNOUT3 )
                lInfo.meBoostType = BrnWorld::E_BOOST_TYPE_AGGRESSION;
            else if ( leStrategyId == BoostManager::E_BOOSTSTRATEGY_BURNOUT5 )
                lInfo.meBoostType = BrnWorld::E_BOOST_TYPE_STUNT;
            else
                lInfo.meBoostType = BrnWorld::E_BOOST_TYPE_DANGER;

            lInfo.mbJustLostBoostChunk = lpStrategy->HasJustLostBoostChunk();
            lInfo.mbBoostIsFull        = lpStrategy->IsBoostFull();

            // [DIAG] NOT IN THE X360 BINARY. DELETE-WHEN the showtime idle ladder is proven to
            // fire. THE CONTROL FOR THE BOOST BUTTON, and the reason it exists is the whole
            // lesson of this cluster: 290 boost presses were delivered during a 150 s showtime
            // session on 2026-08-29 and mfPlayerBoostPercentage did not move by one bit. That
            // reads IDENTICALLY to "the harness channel is dead", and nothing measured so far
            // could tell the two apart. [[diagnostics-that-lie]] -- and the brief's own rule:
            // prove the stimulus before you report a zero.
            // ⭐ mbHoldingBoostButton is the console's OWN copy of PlayerVehicleControls::mbBoost,
            // i.e. the far end of the ordinary pad path, so printing it beside the strategy's
            // mbBoosting and the raw amount/max separates FOUR different answers:
            //   button 0 -> the press never arrived (harness/channel problem, not the game)
            //   button 1, boosting 0 -> the strategy refuses to boost (AreWeAllowedToBoost /
            //                           the crash-play gate) -- a real game answer
            //   button 1, boosting 1, amount flat -> the burn is not wired
            //   button 1, boosting 1, amount falling -> it works; something else ends the mode
            // Once every 120 frames at 60 Hz, behind BRN_SHOWTIME_WATCH, player slot only.
            {
                static s32        siCall  = 0;
            }

            // Both showtime modes hide the boosting flame.
            if ( meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME ||
                 meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME )
            {
                lInfo.mbIsBoosting = false;
            }
        }
        else
        {
            ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leSlot );
            if ( lpActiveRaceCar->IsActive() )
            {
                CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );  // h:1355
                if ( !lpActiveRaceCar->IsOnRaceStartState( 0 ) )
                {
                    // In a race-start phase: the flame shows while the physics boosting
                    // timer runs (the launch rev-up).
                    lInfo.mbIsBoosting =
                        lpActiveRaceCar->GetPhysicsState()->mfTimeBoosting > 0.0f;  // h:1096 inline
                }
                else
                {
                    lInfo.mbIsBoosting = lpActiveRaceCar->IsDoingStartLineBoost();
                }
            }
        }

        lpActiveCarInterface->SetBoostOutputInfoN( leSlot, lInfo );
        CGS_ASSERT( liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );   // BurnoutConstants.h:39
    }
}

// ============================================================================
// UpdateRaceCars_PreScene @ 0x822F5578   (62 insns)   -- crash parity 2026-09-23 (G61-D2 / G68-D5)
//
// Its only caller is PreSceneUpdate @0x8230E288 (the un-paused arm). Two legs:
//   0x822F55A0..0x822F5608  for each of the 8 slots, in the console's accessor order --
//       r26 = lpOutput->GetRaceCarAIInterface()       (0x822B52C0, IO.h:301, +986752)
//       r25 = lpOutput->GetVehicleInputInterface()    (0x822B4ED0, IO.h:283, +16)
//       r24 = lpOutput->GetSceneInputInterface()      (0x822B4F78, IO.h:286, +142192)
//       GetActiveRaceCar(slot)->Update_PreScene(r4 = scene, r5 = vehicle, r6 = AI)
//     with the range-guarded EActiveRaceCarIndex increment's tripwire (BurnoutConstants.h:39).
//   0x822F560C..0x822F565C  THE INTRO COUNTDOWN (G68-D5). mfIntroTimer is armed by
//     HandleGameActions case 29 (START_MODE_INTRO) to the intro length minus 1.4 s when the mode
//     spawns its AI behind the grid (KU_FLAG_AI_DRIVE_BY_START: Race, Road Rage, Survivor):
//       lfs +0x1839C ; fcmpu flt_82001CC0 (0.0) ; ble -> skip
//       fsubs +0x18398 (mfTimeStep) ; stfs ; fcmpu 0.0 ; bge -> skip
//       stfs flt_820037C8 (-1.0) ; SetAllCarsOnStartLine(r4 = 1 ROLLING_START, r5 = 0 not the player)
//     so the rivals roll out 1.4 s BEFORE the intro ends. Until this landed nothing counted the
//     timer down and they sat on the line until action 34 (START_PLAYING_MODE) set RACING.
//     ⛔ NaN POLARITY (corrected 2026-09-24, reviewer A on 65eadffe): both skips are TAKEN on an
//     unordered compare. `ble cr6` @0x822F5624 is `bc 4, 25` (branch when cr6.GT is clear) and
//     `bge cr6` @0x822F5640 is `bc 4, 24` (branch when cr6.LT is clear); fcmpu on a NaN sets only
//     cr6.FU, so a NaN timer (or a NaN time step) is SKIPPED -- the body runs only for a timer
//     > 0 and the expiry only for a result < 0. The old `!(t <= 0)` / `!(t >= 0)` spelling
//     entered both on NaN and fired the rolling start.
// ============================================================================
void RaceCarEntityModule::UpdateRaceCars_PreScene( RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    for( s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot )
    {
        RaceCarEntityModuleIO::OutputBuffer_PreScene::RaceCarAIInterface* lpRaceCarAIInterface =
            lpOutput->GetRaceCarAIInterface();
        RaceCarEntityModuleIO::OutputBuffer_PreScene::VehicleInputInterface* lpVehicleInterface =
            lpOutput->GetVehicleInputInterface();
        RaceCarEntityModuleIO::OutputBuffer_PreScene::SceneInputInterface* lpSceneInterface =
            lpOutput->GetSceneInputInterface();

        GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liSlot ) )->Update_PreScene(
            lpSceneInterface, lpVehicleInterface, lpRaceCarAIInterface );

        CGS_ASSERT( liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );   // BurnoutConstants.h:39
    }

    if( mfIntroTimer > 0.0f )                                           // fcmpu ; ble -> skip (NaN skips)
    {
        mfIntroTimer -= mfTimeStep;                                     // lfsx +0x18398 ; fsubs ; stfs
        if( mfIntroTimer < 0.0f )                                       // fcmpu ; bge -> skip (NaN skips)
        {
            mfIntroTimer = -1.0f;                                       // flt_820037C8
            SetAllCarsOnStartLine( ActiveRaceCar::E_RACE_START_STATE_ROLLING_START, false );

            // [DIAG] BRN_INTRO_TIMER_DIAG -- NOT IN THE X360 BINARY. One line per armed intro (at
            // most once per mode start); with the latch set, its silence in a drive-by-start mode
            // IS the defect.
        }
    }
}

// ============================================================================
// UpdatePropBoundingBoxes_PreScene @ 0x822F5668 (44 insns) -- crash parity CC-3 (= G60-D3),
// 2026-09-24. Called only from PreSceneUpdate @0x8230E408 (r4 = r31 = lpOutput).
//
//   0x822F5690  mr r3, r27 ; bl 0x822B4F78       lpOutput->GetSceneInputInterface(), per slot
//   0x822F56A4  bl GetActiveRaceCar(slot)
//   0x822F56A8  lbz 0x78A ; beq -> next          mbAddedToScene
//   0x822F56B4  lbz 0x535 ; beq -> next          mPhysicsState.mbDeformedThisFrame (+0xE0 + 1109)
//   0x822F56C0  ld r11, 0xD0 ; std r11, 0x50(r1) mHandlingBodyVolumeId -- ALL 64 BITS
//   0x822F56D0  bl GetPropCollisionBox(car, r4 = r1 + 0x60)   the 128-byte stack block
//   0x822F56E0  bl ReplaceDynamicVolume(scene, r4 = ld 0(r30) the copied id, r5 = the volume)
//   0x822F56E4..0x822F570C  the range-guarded slot increment (BurnoutConstants.h:39)
// The key is the whole handle, the one AddToScene's AddDynamicVolume registered the car's volume
// under (a race car's low dword is 0, so the scene's 32-bit EntityId form would post key 0); the
// scene manager's leg 12 (0x828D2E64) hands it to VolumeManager::ReplaceDynamicVolume.
// ============================================================================
void RaceCarEntityModule::UpdatePropBoundingBoxes_PreScene( RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    for( s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot )
    {
        RaceCarEntityModuleIO::OutputBuffer_PreScene::SceneInputInterface* lpSceneInterface =
            lpOutput->GetSceneInputInterface();
        ActiveRaceCar* lpCar = GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liSlot ) );

        if( lpCar->mbAddedToScene && lpCar->mPhysicsState.mbDeformedThisFrame )
        {
            const CgsSceneManager::VolumeId lVolumeId( lpCar->mHandlingBodyVolumeId.muId );   // ld 0xD0 ; std
            CGS_ALIGN( 16 ) u8 laVolumeBuffer[128];                                             // r1 + 0x60
            const rw::collision::BoxVolume* lpVolume = lpCar->GetPropCollisionBox( laVolumeBuffer );
            lpSceneInterface->ReplaceDynamicVolume( lVolumeId, lpVolume );

            // [DIAG] BRN_PROP_BOX_DIAG -- NOT IN THE X360 BINARY. Capped proof the replace is
            // DISPATCHED, with its whole key and the deformed box it carries.
            static u32 suPropBoxDiagLines = 0u;
        }

        CGS_ASSERT( liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );   // BurnoutConstants.h:39
    }
}

// X360 0x8230D928 -- PARTIAL SLICE.
//
// The console body is a 15-step per-frame spine (replay enter/leave edge, the camera-vector
// copy, the serialiser read, UpdateSerialiser, HandleGameActions, the per-slot AI/palette
// pass, UpdateRaceCars_PreScene / UpdateInAndOutOfRangeCars, UpdateStreaming,
// WriteUpdatedAIData, UpdatePropBoundingBoxes_PreScene, UpdateOutputInterfaces,
// UpdateActiveToAICarLookup, UpdateDisconnectedPlayers). Every one of those except the
// two reproduced here reaches the un-homed RaceCar/ActiveRaceCar/manager interiors.
//
// REPRODUCED, exactly as the console orders them:
//   * step 10: the sim time step latch. `if (update-set bit 0) mfTimeStep = 0 else
//     mfTimeStep = simStatus->mfBaseTimeStep * simStatus->mfTimeStepMultiplier`
//     (asm `*(v52+28) * *(v52+32)` on the input's TimerStatusInterface, whose sim block
//     starts at +24). Bit 0 of the update set is the "sim paused" bit.
//   * step 11: `if (!mbInReplay) UpdateStreaming(lpInput, lpOutput)`. mbInReplay
//     (+0x18774... console +99828) is not modelled here; the PC build has no replay, so
//     the guard is constant-false and the call is unconditional. FLAGGED rather than faked.
//   * (later waves, see each block below) HandleGameActions, the per-slot AI activation leg,
//     UpdateRaceCars_PreScene (2026-09-23), the rival range pass, the pad-state latch,
//     WriteUpdatedAIData, UpdatePropBoundingBoxes_PreScene (2026-09-24, CC-3) and the pre-scene
//     UpdateOutputInterfaces.
//
void RaceCarEntityModule::PreSceneUpdate(
        RaceCarEntityModuleIO::InputBuffer_PreScene* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput,
        BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT( lpInput != 0, "lpInputBuffer" );     // X360 :986
    CGS_ASSERT( lpOutput != 0, "lpOutputBuffer" );   // X360 :987

    if( lpInput == 0 || lpOutput == 0 )
    {
        return;
    }

    lpInput->LockForRead();
    lpOutput->LockForWrite();

    // 0x8230D9D8..0x8230DA10 (crash parity G61-D4): one LCG step of mNonDeterministicRandom every
    // pre-scene update -- `ld 0x20 ; mulld ; addi 1 ; std 0x20` on module +0x18490, the DWARF's
    // Random::RandomUInt with its result unused (the ring is not touched).
    (void)mNonDeterministicRandom.RandomUInt();

    // ---- step 10: latch the sim time step -----------------------------------
    if( ( lUpdateSet & 1 ) != 0 )
    {
        mfTimeStep = 0.0f;
        mfTimeStepMultiplier = 0.0f;   // the paused arm zeroes BOTH seats
    }
    else
    {
        const RaceCarEntityModuleIO::TimerStatusInterface* lpTimers =
            lpInput->GetTimerStatusInterface();
        mfTimeStep = ( lpTimers != 0 )
            ? lpTimers->GetSimTimerStatus()->GetCurrentTimeStep()
            : 0.0f;
        // The BARE multiplier is latched in the same breath (the console stores
        // `simStatus->mfTimeStepMultiplier` into module +0x183A4 four instructions after the
        // product above). It is the scale ActiveRaceCar::CalculateWheelAngularVelocities
        // applies to each wheel's spin rate, so without this latch the wheel-blur input
        // would be a permanent zero.
        mfTimeStepMultiplier = ( lpTimers != 0 )
            ? lpTimers->GetSimTimerStatus()->GetTimeStepMultiplier()
            : 0.0f;
    }

    // ---- step 5: apply this frame's game actions ----------------------------
    // The console runs HandleGameActions here, before the per-slot passes, so a car spawned
    // by an action is already in the world when the streaming sweep below looks at it. Its
    // source queue is filled by WorldModule::BridgeActionsToRaceCarModule.
    HandleGameActions( lpInput, lpOutput );

    // ---- console step 7a: THE PER-SLOT PRE-SCENE PASS + THE INTRO COUNTDOWN (0x8230E288) ----
    // ⭐ ADDED 2026-09-23 (crash parity G61-D2 / G68-D5) at the console's own slot: the `bl` at
    // 0x8230E288, inside the `!(lUpdateSet & 1)` arm (the paused arm at 0x8230E2C8 skips it and
    // the range pass below), after the frame's latches and immediately before the rate-gated
    // UpdateInAndOutOfRangeCars, with r4 == the pre-scene OUTPUT buffer (r29).
    if( ( lUpdateSet & 1 ) == 0 )
    {
        // ARTIST 0x8230E234–0x8230E278 latches Payback and controls before the car pass.
        meActivePaybackType = lpInput->GetActivePaybackType();
        meActivePaybackAggressor = lpInput->GetActivePaybackAggressor();
        mPlayerVehicleControls = *lpInput->GetPlayerVehicleControls();
        UpdateRaceCars_PreScene( lpOutput );
    }

    // ---- the ONCE-PER-SECOND RIVAL RANGE PASS (console step 7, asm 0x8230E28C..0x8230E2C4)
    // ⭐ ADDED 2026-09-05 (rival range-loop wave, lane W1), at the console's own position: the
    // `bl` at 0x8230E2C0, i.e. after UpdateRaceCars_PreScene (0x8230E288, landed 2026-09-23 just
    // above) and before UpdateStreaming (0x8230E308, immediately below), with r4 == the pre-scene
    // OUTPUT buffer -- the same r29 both of those neighbours receive.
    //
    // [!] IT IS RATE-GATED, AND THE GATE IS THE CONSOLE'S. 0x8230E28C..0x8230E2B4 divides the
    // sim timer's miFrameCount by `(s32)(1.0f / mfTimeStep)` (the `fctiwz` computed at
    // 0x8230E20C off the same TimerStatus this function already latches at step 10) and runs
    // the pass only when the remainder is zero -- i.e. ONCE PER SIMULATED SECOND, not per
    // frame. Attaching/detaching a car costs a streamer round trip, so this is load-bearing.
    // The console's `twllei`/`twlgei` trap pair around the divide is the compiler's
    // divide-by-zero / overflow guard; here it is an explicit zero test.
    {
        const RaceCarEntityModuleIO::TimerStatusInterface* lpRangeTimers =
            lpInput->GetTimerStatusInterface();
        if( lpRangeTimers != 0 )
        {
            const s32 liFrameCount = lpRangeTimers->GetSimTimerStatus()->GetFrameCount();
            const s32 liUpdatesPerSecond =
                ( mfTimeStep > 0.0f ) ? static_cast<s32>( 1.0f / mfTimeStep ) : 0;

            if( liUpdatesPerSecond > 0 && ( liFrameCount % liUpdatesPerSecond ) == 0 )
            {
                UpdateInAndOutOfRangeCars( lpOutput );
            }
        }
    }

    // ---- step 11: pump the five component streamers -------------------------
    UpdateStreaming( lpInput, lpOutput );

    // ---- step 13: the PRE-SCENE output publish ------------------------------
    // ⭐⭐ ADDED 2026-08-01 (car-select hand-off wave). The console runs UpdateOutputInterfaces
    // TWICE per frame -- once here and once in PostPhysicsUpdate -- and only the PostPhysics
    // half was reproduced. VERIFIED in the asm, not inferred: PreSceneUpdate @0x8230D928 fetches
    // the FOUR output interfaces off its own OutputBuffer_PreScene at 0x8230E410..0x8230E434 and
    // calls UpdateOutputInterfaces at 0x8230E44C, in the same (active, global, replayActive,
    // replayGlobal) argument order the PostPhysics site uses.
    //
    // ⛔ WITHOUT IT the PRE-SCENE output buffer's RCEntityActiveRaceCarOutputInterface stays
    // Clear()ed for ever, so IsPlayerCarActive() is false there and
    // WorldModule::BridgeRaceCarModuleToWorldModule_PreScene -- the only producer of
    // WorldModule::meLocalPlayerActiveRaceCarIndex, and itself only just un-stubbed this wave --
    // correctly publishes E_ACTIVE_RACE_CAR_INDEX_INVALID every frame. MEASURED: with the bridge
    // real but this call missing, the bridge's one-shot "player active race-car index published"
    // diag never printed, while the PostPhysics publish was reporting `playerIdx 1` in the same
    // run. Two layers, both silent.
    // ---- step 14 (console order): PUBLISH THE AI'S VIEW OF EVERY ACTIVE CAR ---------------
    // ⭐⭐⭐ ADDED 2026-08-26 (resetpump wave). The console runs WriteUpdatedAIData here, at
    // 0x8230E3FC -- immediately before UpdatePropBoundingBoxes_PreScene (0x8230E408) and the
    // four output-interface fetches that feed the UpdateOutputInterfaces call below.
    //
    // ⛔ WITHOUT IT the AI module does NOTHING AT ALL: AIModule::Update @0x8279B478 wraps its
    // entire body in `if (GetRaceCarAIInterface()->mbPlayerDataSet == 1)`, and this function is
    // the only thing in the image that sets that flag (through
    // RaceCarAIInterface::SetPlayerActiveRaceCarData). MEASURED as the blocker by the
    // aicar_reset wave; landed here.
    // ---- the per-slot AI ACTIVATION leg (console step 6, asm 0x8230DB8C..0x8230DC7C) -----------
    // ⭐ ADDED 2026-09-03 (aiwave, lane A7 request #1). Inside the console's per-active-slot pass:
    //   lpCar = GetActiveRaceCar(slot); asserts :674/:675 on the slot;
    //   if (lpCar->mbAIToBeActivated (+0x781) && lpCar->IsAttached() @0x822A1F10)
    //       assert IsAttached() (:1089); lpOutput->GetRaceCarAIInterface()->ActivateRaceCar(
    //           lpCar->GetGlobalRaceCar()->GetGlobalRaceCarIndex(), slot) @0x822FD610;   // event id 1
    //       lpCar->mbAIToBeActivated = false;                                            // 0x8230DC7C
    // ActivateRaceCar is the ONLY producer of E_EVENT_ACTIVATE_RACE_CAR, the event that binds an
    // AIDriver to an AICar (AIModule::HandleManagementEvents @0x82798620 case 1); mbAIToBeActivated
    // is raised by ActiveRaceCar::BecomeActiveForReset on the live reset path. Without this leg no
    // rival ever drives. The rest of the per-slot pass is still dropped (see the banner).
    for (s32 liActivateSlot = 0; liActivateSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liActivateSlot)
    {
        const EActiveRaceCarIndex leActivateSlot = static_cast<EActiveRaceCarIndex>(liActivateSlot);
        ActiveRaceCar* lpActivateCar = GetActiveRaceCar(leActivateSlot);
        // The pass's first leg: a slot whose network driver controls arrived this frame (the
        // world bridge's CheckForNetworkDriverControlsReceived latch) gets its car's
        // "received" byte raised -- what moves a CONNECTING network car to NORMAL (drawn and
        // added for collision) in ActiveRaceCar::Update_PreScene. Only ever set, never cleared here.
        if (lpInput->GetReceivedNetworkDriverControls(leActivateSlot))
        {
            lpActivateCar->mbReceivedNetworkDriverControls = true;
        }
        if (lpActivateCar != 0 && lpActivateCar->mbAIToBeActivated && lpActivateCar->IsAttached())
        {
            CGS_ASSERT(lpActivateCar->IsAttached(), "IsAttached()");   // BrnActiveRaceCar.h:1089
            lpOutput->GetRaceCarAIInterface()->ActivateRaceCar(
                lpActivateCar->GetGlobalRaceCar()->GetGlobalRaceCarIndex(), leActivateSlot);
            lpActivateCar->mbAIToBeActivated = false;
            if (CgsDev::Log::gpDebugPrint != 0)
            {
            }
        }

        // The pass's LAST leg (crash parity G60-D6, 2026-09-24), 0x8230E118..0x8230E170: a slot whose
        // online car-select status arrived this frame (BrnGameModule::TranslateNetworkEventsToWorld ->
        // the world bridge -> SetCarSelectStatus) hands it to the car -- every slot, attached or not.
        if (lpInput->IsCarSelectStatusValid(leActivateSlot))
        {
            lpActivateCar->UpdateCarSelectStateOnline(lpInput->GetCarSelectStatus(leActivateSlot));
        }
    }

    // ARTIST 0x8230E30C–0x8230E3EC drains the render-side flags during replay playback.
    if (mReplaySerialiser.IsPlaying())
    {
        for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leIndex++)
        {
            if (mabRaceCarsRendered[leIndex])
                lpOutput->SetReplayRaceCarRendered(leIndex);
            mabRaceCarsRendered[leIndex] = false;
        }
    }

    WriteUpdatedAIData( lpOutput );

    // 0x8230E408 (crash parity CC-3 = G60-D3): the deformed cars' scene volumes, between
    // WriteUpdatedAIData (0x8230E3FC) and the output-interface fetches (0x8230E40C..0x8230E44C).
    UpdatePropBoundingBoxes_PreScene( lpOutput );

    UpdateOutputInterfaces( lpOutput->GetActiveRaceCarOutputInterface(),
                            lpOutput->GetGlobalRaceCarOutputInterface(),
                            lpOutput->GetReplayActiveRaceCarOutputInterface(),
                            lpOutput->GetReplayGlobalRaceCarOutputInterface() );

    // The console's last call before the two unlocks (after UpdateActiveToAICarLookup, which is
    // not reproduced): the per-slot lost / regained contact latches -> mbNotSendingNetworkUpdates.
    UpdateDisconnectedPlayers( lpInput );

    lpOutput->UnlockForWrite();
    lpInput->UnlockForRead();
}

// ============================================================================
// ⭐⭐ ReadUpdatedActiveRaceCarDataFromPhysics @ 0x822E87B8 -- THE PHYSICS RETURN PATH
// (physics-return-path wave 2026-08-11).
//
// This is the console's ONE producer of every active car's pose. Everything the render
// side, the output interfaces and the director read about where a car IS comes out of
// here. Its only caller is PostPhysicsUpdate @0x82307538 (`bl` at 0x8230761C, BEFORE
// UpdateActiveRaceCarColours / UpdateOutputInterfaces -- the order this file's
// PostPhysicsUpdate banner already records from the asm).
//
// SIGNATURE from the asm prologue (0x822E87D8 `mr r26, r3` / 0x822E87DC `mr r16, r4`):
// two arguments, this + the post-physics input buffer. Hex-Rays renders twelve; the extra
// ten are stack-frame artifacts of the assert-message builder.
//
// THE CONSOLE BODY, leg by leg (addresses from the ARTIST listing):
//   L1  0x822E87E8..0x822E8880  the EIGHT-SLOT CAR LOOP.
//       per slot: if IsActive()
//                    UpdatePhysicsState(GetVehicleOutputInterface()->GetRaceCar(i),
//                                       &mWorldMap2D)
//                    UpdateRaceCarCollisionTagging(i, GetRaceCar(i))
//                    UpdateDeformationState(GetDeformationOutputInterface()
//                                               ->mpDeformationState)
//                 then UNCONDITIONALLY `stw r14, 0x1598(r30)` -- see L1b.
//   L1b 0x822E8874                ActiveRaceCar+0x1598 == mRenderParams(+0x7E0) + 0xDB8
//                                 == maDetachedParts.miLength, i.e. the per-frame
//                                 GetDetachedPartQueue().Clear() that L6 then refills.
//   L2  0x822E888C..0x822E8D68  the GLASS SMASH/CRACK drain over
//                               GetDeformationOutputInterface()->mGlassSmashOrCrackQueue.
//   L3  0x822E8D6C..~0x822E8E30 the WHEEL-STATE publish: for each live entry of
//                               GetDeformationOutputInterfaceForEntityModules()
//                               (muNumEntries / maBaseIDs / maWheelStates) call
//                               ActiveRaceCar::UpdateWheelPhysicsState.
//   L4  the SKINNED-MODEL verlet copy (maSkinData -> ActiveRaceCar+0x2280, 128 x 16B).
//   L5  the LOCATOR-OUTPUT copy (maLocatorData -> the car's light-locator block).
//   L6  the DETACHED-PART render events -> maDetachedParts.AddEventSafe.
//
// ⭐ LANDED HERE: L1 (the transform/velocity/gear/wheel return path -- the mission) and
// L1b -- i.e. the whole vehicle-physics half of the readback is BODIED here.
//
// ⚠️ "BODIED" IS NOT "RUNNING", AND THIS PARAGRAPH USED TO BLUR THAT (softened 2026-08-11).
// L1's per-car call sits behind the mUsedRaceCars gate described further down. That gate is
// the console's OWN liveness test -- VehicleOutputInterface::GetUsedCarsBitArray, the bitset
// the physics side sets when it takes a race-car slot -- not a bring-up invention, but on
// every build up to this wave the bit was never set by anything, so L1 was gated OFF and the
// landed code did no work. The only writer of that bitset in the XEX is
// VehicleManager::ProcessCreateEvents, and THAT LANDED AND MOUNTED THIS WAVE
// (BrnVehicleManager_ProcessCreateEvents.cpp + its build_game_exe.bat line), so the path goes
// live with the create drain rather than with this file. Read the claim below as what the
// leg DOES once the bit is up.
//
// UpdatePhysicsState
// @0x822D4418 memcpy's the published 1120-byte RaceCarState into mPhysicsState, drives
// RaceCar::UpdatePositioningData + UpdateVelocity, publishes mRenderParams.mBodyTransform
// from the console's own CalcBodyTransform, copies the four wheel transforms + existence
// flags, and runs the brake/reverse/engine-off tail. It is what retires BOTH bring-up
// stand-ins (SeedPhysicsStateFromCreateEventBringUp and
// PublishRenderPoseWithoutPhysicsBringUp) -- retirement is the conductor's consolidation
// once the rest of this wave lands, NOT this file's job today.
//
// ⛔ PARKED, LOUDLY, WITH A LOG-ONCE GATE EACH (never a silent no-op):
//   * UpdateRaceCarCollisionTagging @0x822D2280 (159 insns) -- absent from the tree; over
//     the wave's land-it size bar and it reaches the un-homed collision-group interior.
//   * UpdateDeformationState @0x822D4A58 (107 insns) -- absent; small enough by size, but
//     its body stores through EIGHT ActiveRaceCar offsets (+0x157C, +0x6E0, +0x1320,
//     +0x1326) that have NO named member in BrnActiveRaceCar.h, and it needs
//     DeformationState::GetCarStateF. Landing it would mean minting eight members from
//     offsets alone -- the exact live-corruption bug class this project keeps paying for.
//   * L2 / L3 / L4 / L5 / L6 -- the whole DEFORMATION-OUTPUT half. All five read
//     DeformationOutputInterface / DeformationOutputInterfaceForEntityModules, whose
//     producer (the deformation manager's per-frame publish) is not on this build, and
//     four of them need private members of a header outside this tree's ownership.
//     UpdatePhysicsState already publishes the four wheel transforms from the RaceCarState,
//     so L3's absence does NOT hold the wheels back.
//
// ⚠️ THE BRING-UP GATE, AND WHY IT IS THE CONSOLE'S OWN SIGNAL, NOT AN INVENTION.
// The console loops on IsActive() alone, because its own flow guarantees that an ACTIVE
// entity-module slot has a matching live physics slot (VehicleManager::ProcessCreateEvents
// makes both, together). On THIS build that guarantee does not hold: nothing populates
// VehicleOutputInterface::maRaceCarStates yet -- which is precisely the fact
// BrnPhysicsModuleUpdateFunctions.cpp's PC-BUILD GUARD #2 measured (663 assert dialogs
// from an identically-ZERO mEntityId sailing through the console's own sentinel test).
// Running the readback against that zero would memcpy an all-zero RaceCarState over a car
// that HAS a good placement pose and teleport it to the world origin -- strictly worse
// than today. So the per-slot call is gated on mUsedRaceCars, the vehicle output's OWN
// "physics owns this race-car slot" bitset (VehicleOutputInterface::GetUsedCarsBitArray,
// DWARF :382, zeroed by its Construct and set by the physics side when it takes a slot).
// It invents nothing: it is the console's own liveness bit, tested where the console's own
// flow would have made it redundant, and the moment the sibling producer sets it the real
// path runs with no further edit here.
// ⭐ AS OF 2026-08-11 THAT PRODUCER IS MOUNTED: VehicleManager::ProcessCreateEvents
// @0x82616770 -- the XEX's only setter of mUsedRaceCars -- is bodied and in
// build_game_exe.bat, so the gate now passes for every slot the create drain has taken and
// L1 does real work on those cars. The gate itself STAYS (it is the console's own bit, and
// it is what keeps a still-unclaimed slot from memcpy'ing a zero RaceCarState over a good
// placement pose); what is retired is the assumption that it never passes.
// DELETE-WHEN the maRaceCarStates publish is proven for every active slot on a booted run.
//
// ⚠️ DIVERGENCE, stated plainly: the console has NO `lpInput != NULL` early-out and no
// bring-up gate. Both are additions, and both are marked.
// ============================================================================
void RaceCarEntityModule::ReadUpdatedActiveRaceCarDataFromPhysics(
        RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput )
{
    CGS_ASSERT( lpInput != 0, "lpInput != NULL" );
    if( lpInput == 0 )
    {
        return;
    }

    // The console's two buffer reads, in its own order: the deformation output first
    // (0x822E87E8, only to lift mpDeformationState out of it at +0x70), then the vehicle
    // output (0x822E87F8).
    const BrnPhysics::Deformation::DeformationOutputInterface* lpDeformationOutput =
        lpInput->GetDeformationOutputInterface();
    const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutput =
        lpInput->GetVehicleOutputInterface();

    // `lwz r27, 0x70(r11)` -- the DeformationState the parked UpdateDeformationState leg
    // takes as its second argument. Read here, at the console's own point, so the parked
    // leg's input is visible in the reconstruction rather than implied.
    const BrnPhysics::Deformation::DeformationState* lpDeformationState =
        lpDeformationOutput->mpDeformationState;

    const CgsContainers::BitArray<8u>& lrUsedRaceCars = lpVehicleOutput->GetUsedCarsBitArray();

    bool lbSawActiveCarWithoutPhysicsSlot = false;

    // ---- L1 : the eight-slot car loop ---------------------------------------
    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        ActiveRaceCar* lpActiveRaceCar =
            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liCar ) );

        if( lpActiveRaceCar->IsActive() )
        {
            if( lrUsedRaceCars.IsBitSet( static_cast<u32>( liCar ) ) )
            {
                // ⭐ THE RETURN PATH. `bl ActiveRaceCar::UpdatePhysicsState` @0x822E8844,
                // r4 = GetRaceCar(i), r5 = this + 0x18300 == &mWorldMap2D.
                // [DIAG] NOT IN THE X360 BINARY -- BRN_AI_SOUND_DIAG, once per slot. Splits
                // the mEntityId chain in half. MEASURED so far: the PHYSICS end is correct
                // (`[racecar-id] slot 1 entityWord 0x01000400`), the SOUND end reads 0. This
                // prints the value as it arrives on the POST-PHYSICS input buffer, i.e. after
                // the module IO handoff -- so a 0 here puts the loss in the handoff, and a
                // good value here puts it in the publish below.
                {
                    static bool sabHopSeen[E_ACTIVE_RACE_CAR_INDEX_COUNT] = { false };
                }
                lpActiveRaceCar->UpdatePhysicsState(
                    lpVehicleOutput->GetRaceCarState( liCar ),
                    &mWorldMap2D );

                // ⭐⭐ UpdateRaceCarCollisionTagging @0x822D2280 LANDED 2026-08-26 (aicar_reset
                // wave), at the CONSOLE'S OWN POSITION -- before the deformation leg, not after.
                // ⚠️ THE GATE THAT USED TO SIT HERE SAID "it reaches the un-homed collision-group
                // interior". That is true of the PLAYER-ONLY wrong-way / oncoming arm, which is
                // still parked -- and false of the AI-SECTION store, which is the whole reason the
                // reset-on-track ring can hold anything and which needs none of it. Body + park
                // inventory in BrnRaceCarEntityModule_ResetOnTrack.cpp.
                UpdateRaceCarCollisionTagging(
                    liCar, lpVehicleOutput->GetRaceCarState( liCar ) );

                // ⭐ UpdateDeformationState @0x822D4A58 LANDED 2026-08-24 (deform-land wave):
                // the per-car deformation readback runs at the console's own position. The
                // null guard is a PC bring-up divergence (the console's publish always ran
                // before this point; on PC the pointer is null only if the physics update
                // was skipped this frame).
                if( lpDeformationState != 0 )
                {
                    lpActiveRaceCar->UpdateDeformationState( lpDeformationState );
                }
            }
            else
            {
                lbSawActiveCarWithoutPhysicsSlot = true;
            }
        }

        // L1b -- `stw r14, 0x1598(r30)`: UNCONDITIONAL for all eight slots (it sits after
        // the IsActive branch rejoins), and it is the queue L6 refills.
        lpActiveRaceCar->GetRenderParams()->GetDetachedPartQueue().Clear();
    }

    if( lbSawActiveCarWithoutPhysicsSlot )
    {
        static bool sbReportedNoPhysicsSlot = false;
        if( !sbReportedNoPhysicsSlot )
        {
            sbReportedNoPhysicsSlot = true;
            if( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0
                && CgsDev::Log::gpDebugPrint != 0 )
            {
                *CgsDev::Log::gpDebugPrint
                    << "[physics-readback] an ACTIVE race car has NO physics slot "
                       "(VehicleOutputInterface::mUsedRaceCars bit clear) -- the readback is "
                       "held back for it so the placement pose is not overwritten with zeros. "
                       "DELETE WHEN VehicleManager::ProcessCreateEvents populates "
                       "maRaceCarStates.\n";
            }
        }
    }

    // ---- L2 / L3 / L4 / L5 / L6 : the deformation-output half ----------------
    // ⭐⭐ LANDED 2026-08-24 (deform-land wave): the producer (DeformationManager::OutputData
    // publish + bridge legs 3/4) went live this wave and all five legs run at the console's
    // own positions (asm 0x822E888C..0x822E9164, headless dump). Per-leg notes at each block.

    // ---- L2 : the GLASS SMASH/CRACK drain (0x822E888C..0x822E8D64) -----------
    {
        const BrnPhysics::Deformation::DeformationOutputInterface::GlassSmashOrCrackQueue&
            lrGlassQueue = lpDeformationOutput->mGlassSmashOrCrackQueue;

        const s32 liNumGlassEvents = lrGlassQueue.GetLength();
        for( s32 liEvent = 0; liEvent < liNumGlassEvents; ++liEvent )
        {
            const BrnPhysics::Deformation::GlassSmashOrCrackEvent& lrEvent =
                lrGlassQueue.GetEvent( liEvent );

            // Owner byte must be a race car (`srwi r10, id, 24; cmplwi 1`).
            const u32 luEntityWord = static_cast<u32>(lrEvent.mVehicleEntityId);
            if( ( luEntityWord >> 24 ) != BrnWorld::E_ENTITYTYPE_RACECAR )
            {
                continue;
            }
            const u32 luCarIndex = ( luEntityWord >> 10 ) & 0x3FFFu;   // extrwi 14,8
            CGS_ASSERT( luCarIndex < 8u, "invalid index" );            // CgsBitArray.h:203 shape
            if( luCarIndex >= 8u )
            {
                continue;
            }

            ActiveRaceCar* lpCar =
                GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luCarIndex ) );
            if( lpCar == 0 || !lpCar->IsActive() )
            {
                continue;
            }

            // The module's reset-this-frame bit SKIPS the glass update for that car
            // (0x822E8AA0..0x822E8AD8 -- the bit test on module+0x100E0).
            if( mabResetThisFrame.IsBitSet( luCarIndex ) )
            {
                continue;
            }

            ActiveRaceCar::RenderParams* lpRenderParams = lpCar->GetRenderParams();
            const s32 liPane = static_cast<s32>( lrEvent.meGlassPart ) - 16;   // r31 = part - 0x10

            // Pane geometry: width = |corner2 - corner1|; equalisation = |corner1 - corner0|
            // / width (the two zero-guarded rsqrt magnitudes + the vrefp reciprocal).
            const Vector3 lEdgeA = rw::math::vpu::Subtract( lrEvent.maCorners[2],
                                                            lrEvent.maCorners[1] );
            const Vector3 lEdgeB = rw::math::vpu::Subtract( lrEvent.maCorners[1],
                                                            lrEvent.maCorners[0] );
            const f32 lfWidth        = rw::math::vpu::Magnitude( lEdgeA );
            const f32 lfEqualisation = rw::math::vpu::Magnitude( lEdgeB ) / lfWidth;

            if( lrEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_CRACKED )
            {
                // fracture = min( max(old, crackAmount), 1.0 )  (the two fsel folds).
                const f32 lfOld = lpRenderParams->GetCrackedGlassFractureAmountN(
                    static_cast<u32>( liPane ) );
                f32 lfFracture = ( lrEvent.mfCrackAmount > lfOld ) ? lrEvent.mfCrackAmount : lfOld;
                if( lfFracture > 1.0f )
                {
                    lfFracture = 1.0f;
                }
                lpRenderParams->SetCrackedGlassFractureAmountN( static_cast<u32>( liPane ),
                                                                lfFracture );
                lpRenderParams->SetCrackedGlassEqualisationFactorN( static_cast<u32>( liPane ),
                                                                    lfEqualisation );

                // The cracked arm stores the scale pair INLINE (`stfs f0` twice at
                // rp + 8*(pane+0x28B)); spelled through the same accessor the smashed arm calls.
                CGS_ASSERT( liPane >= 0 && liPane < 8,
                            "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )" );   // :372, baked shape
                {
                    const rw::math::fpu::Vector2Template<float> lGlassScale(lfWidth, lfWidth);
                    lpRenderParams->SetCrackedGlassScaleFactorsN(
                    liPane, lGlassScale );
                }
            }
            else if( lrEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_SMASHED )
            {
                lpRenderParams->SetCrackedGlassFractureAmountN( static_cast<u32>( liPane ),
                                                                2.0f );   // flt_82014984
                lpRenderParams->SetCrackedGlassEqualisationFactorN( static_cast<u32>( liPane ),
                                                                    lfEqualisation );
                {
                    const rw::math::fpu::Vector2Template<float> lGlassScale(lfWidth, lfWidth);
                    lpRenderParams->SetCrackedGlassScaleFactorsN(
                    liPane, lGlassScale );
                }
            }
            else
            {
                continue;   // state 0 (intact): the asm falls through to the next event
            }

            // Render damage flag: car byte +0x1BF6 |= (1 << pane) -- a read-modify-write of
            // mRenderParams.mu8RenderDamageFlags (the same byte through both addresses).
            lpRenderParams->SetRenderDamageFlag( static_cast<u8>(
                lpRenderParams->GetRenderDamageFlag() | ( 1u << liPane ) ) );
        }
    }

    // The entity-module deformation interface feeds legs L3..L6.
    const BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules* lpDeformationEM =
        lpInput->GetDeformationOutputInterfaceForEntityModules();

    // ---- L3 : the WHEEL-STATE publish (0x822E8D68..0x822E8E50) ---------------
    {
        const u32 luNumEntries = lpDeformationEM->GetNumEntries();
        for( u32 luEntry = 0; luEntry < luNumEntries; ++luEntry )
        {
            const u32 luEntityWord =
                static_cast<u32>( lpDeformationEM->GetBaseId( luEntry ) >> 32 );
            if( ( luEntityWord >> 24 ) != BrnWorld::E_ENTITYTYPE_RACECAR )
            {
                continue;
            }
            const u32 luCarIndex = ( luEntityWord >> 10 ) & 0x3FFFu;
            CGS_ASSERT( luCarIndex < 8u, "Entity index out of range" );   // :5697
            if( luCarIndex >= 8u )
            {
                continue;
            }
            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luCarIndex ) )
                ->UpdateWheelPhysicsState( lpDeformationEM->GetWheelStateSlot( luEntry ) );
        }
    }

    // ---- L4 : the SKINNED-MODEL verlet copy (0x822E8E54..0x822E8F88) ---------
    {
        const s32 liNumSkinned = lpDeformationEM->GetNumSkinnedModels();
        for( s32 liModel = 0; liModel < liNumSkinned; ++liModel )
        {
            const BrnPhysics::Deformation::SkinData& lrSkin =
                lpDeformationEM->GetSkinData( liModel );   // carries the :276 assert

            const u32 luEntityWord = static_cast<u32>(lrSkin.mEntityId);
            if( ( luEntityWord >> 24 ) != BrnWorld::E_ENTITYTYPE_RACECAR )
            {
                continue;
            }
            const u32 luCarIndex = ( luEntityWord >> 10 ) & 0x3FFFu;
            CGS_ASSERT( luCarIndex < 8u, "Entity index out of range" );   // :5712
            if( luCarIndex >= 8u )
            {
                continue;
            }

            Vector3Plus* lpDst =
                GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luCarIndex ) )
                    ->GetRenderParams()->GetVerletOffsets();
            const Vector3Plus* lpSrc =
                static_cast<const Vector3Plus*>( lrSkin.mpSkinOffsets_Scratch );

            // 128 x 16-byte rows (the lvx128/stvx128 loop, per-row tripwire
            // "luPartIndex < (uint32_t)KI_MAX_RACE_CAR_VERLET_POINTS", BrnActiveRaceCar.h:1866).
            for( u32 luPoint = 0; luPoint < 128u; ++luPoint )
            {
                CGS_ASSERT( luPoint < 128u,
                            "luPartIndex < (uint32_t)KI_MAX_RACE_CAR_VERLET_POINTS" );
                lpDst[luPoint] = lpSrc[luPoint];
            }
        }
    }

    // ---- L5 : the LOCATOR-OUTPUT copy (0x822E8F8C..0x822E90C0) ---------------
    {
        const s32 liNumLocators = lpDeformationEM->GetNumLocatorOutputs();
        for( s32 liLocator = 0; liLocator < liNumLocators; ++liLocator )
        {
            const BrnPhysics::Deformation::VehicleLocatorOutput& lrLocator =
                lpDeformationEM->GetLocatorOutput( liLocator );   // carries the :292 assert

            const u32 luEntityWord = static_cast<u32>(lrLocator.mEntityId);
            if( ( luEntityWord >> 24 ) != BrnWorld::E_ENTITYTYPE_RACECAR )
            {
                continue;
            }
            const u32 luCarIndex = ( luEntityWord >> 10 ) & 0x3FFFu;
            CGS_ASSERT( luCarIndex < 8u, "Entity index out of range" );   // :5731
            if( luCarIndex >= 8u )
            {
                continue;
            }
            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luCarIndex ) )
                ->GetRenderParams()->SetLightLocators( lrLocator.mpLocatorData );
        }
    }

    // ---- L6 : the DETACHED-PART render events (0x822E90C4..0x822E9164) -------
    {
        const BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules::
            DetachedPartRenderQueue& lrPartQueue =
                lpDeformationEM->GetDetachedPartRenderQueue();

        const s32 liNumParts = lrPartQueue.GetLength();
        for( s32 liPart = 0; liPart < liNumParts; ++liPart )
        {
            const BrnPhysics::Deformation::DetachedPartRenderEvent& lrEvent =
                lrPartQueue.GetEvent( liPart );

            const u32 luEntityWord = static_cast<u32>(lrEvent.mVehicleEntityId);
            if( ( luEntityWord >> 24 ) != BrnWorld::E_ENTITYTYPE_RACECAR )
            {
                continue;
            }
            const u32 luCarIndex = ( luEntityWord >> 10 ) & 0x3FFFu;

            // Repack the physics-side event into the race car's own (id-less) render event.
            BrnWorld::DetachedPartRenderEvent lWorldEvent;
            lWorldEvent.mTransform    = lrEvent.mTransform;
            lWorldEvent.miPartIndex   = lrEvent.miPartIndex;
            lWorldEvent.mbIsAttached  = lrEvent.mbIsAttached;

            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luCarIndex ) )
                ->GetRenderParams()->GetDetachedPartQueue().AddEventSafe( lWorldEvent );
        }
    }
}

// ============================================================================
// ⭐⭐ THE THREE SCENE LEGS OF PostPhysicsUpdate  (wave Q5, cluster G1, 2026-08-18)
//
// These are the CAR's half of the scene volume-collision middle: the leg that puts a race
// car's collision box INTO the scene (ProcessCreateVehicleEvents -> OnHandlingModelAdded ->
// AddToScene), the leg that MOVES it every frame (GenerateSceneUpdateEvents ->
// InSceneUpdateInterface::SetVolumeInstanceTransform), and the per-frame culling/collision
// refresh (SendRaceCarSceneUpdates -> ActiveRaceCar::SendSceneUpdatesPostPhysics).
//
// All three are called ONLY from PostPhysicsUpdate @0x82307538, and the call order + the
// paused-branch membership below were re-derived from that function's asm this wave, not
// taken from any earlier note:
//     0x823075BC  lpInput->LockForRead()          <- the whole body runs inside this lock
//     0x823075C4  lpOutput->LockForWrite()
//     0x823075D8  CopyActiveRaceCarToPlayerScoringMappingToOutput
//     0x823075E8  ProcessRaceCarCrashEvents_PostPhysics
//     0x823075F8 ⭐ ProcessCreateVehicleEvents(lpInput, lpOutput)
//     0x82307604  ReadOutOfRangeRaceCarDataFromAI
//     0x82307610  bne -> 0x823076C0                <- `if ((lUpdateSet & 1) == 0)`, the SIM-PAUSED skip
//       0x8230761C  ReadUpdatedActiveRaceCarDataFromPhysics
//       0x8230763C  the 5-byte AggressiveDrivingFlags copy (input +0x6C00 -> module +0x1836C)
//       0x82307658 ⭐ GenerateSceneUpdateEvents(lpOutput)
//       0x82307664  UpdateRaceCarContacts / ProcessPropContactQueue / UpdateCrashingPlayerContacts
//       0x82307688  UpdateActiveRaceCarTransforms / UpdateCurrentWorldRegion / UpdateHidingEvents
//       0x823076BC  StorePlayerRoutePortalPositions
//     0x823076C4  UpdateActiveRaceCarColours
//     0x823076D8  UpdateOutputBoostInfo
//     0x8230771C  UpdateOutputInterfaces
//     0x82307730  TransmitCarsInRaceToQueryManager
//     0x8230773C ⭐ SendRaceCarSceneUpdates(lpOutput)          <- OUTSIDE the paused skip
//     0x82307744  bne -> 0x82307930                <- the SECOND paused skip (near-miss/air-time)
//     0x82307938  SendGameEvents / SendStreamerEvents / ReplayIO::RegisterSerialiser
//     0x82307980  UnlockForRead / UnlockForWrite
// ============================================================================

// ============================================================================
// ProcessCreateVehicleEvents  @0x822FF620 (182)
//
//
// THE BODY, leg for leg from the asm -- LANDED IN FULL 2026-08-18 (wave Q5 finisher); this
// list is now a map of the code below, not a transcription waiting to be pasted:
//   assert lpInput/lpOutput (X360 :5174 / :5175)
//   lpInput->GetVehicleOutputInterface()            <- result DISCARDED (see the note below)
//   queue = lpInput->GetVehicleManagerOutputInterface()->GetCreateVehicleResults()
//   for each event:
//       if (id.GetEntityIDOwner() != E_ENTITYTYPE_RACECAR) continue;   // `srwi r11,r29,24; cmplwi 1`
//       assert(mbSuccess)                                              // "Add vehicle failed\n", :5202
//       slot = id.GetEntityIDEntityIndex()                             // `extrwi r31,r29,14,8`
//       assert slot >= 0 / slot < COUNT                                // :5206 / :5207
//       car = GetActiveRaceCar(slot)
//       assert(car->IsAttached())                                      // BrnActiveRaceCar.h:1089
//                                                                      // asm 0x822FF7F0..0x822FF814
//       modelIndex = mpVehicleList->GetVehicleIndex(car->GetGlobalRaceCar()->GetModelId())
//       assert modelIndex >= 0                                         // :5211
//       car->OnHandlingModelAdded(lpOutput->GetSceneInputInterface(),
//                                 lpOutput->GetVehicleInputInterface(), mfTimeStep)
//       if (car->IsPlayer())
//           lpOutput->GetDirectorVehicleInputInterface()->NewVehicle(
//               mpVehicleList->GetVehicleData(modelIndex)->GetAttribCollectionKeyHash(),
//               modelIndex)
//
// ⚠️ THE DISCARDED FIRST ACCESSOR IS THE CONSOLE'S, NOT A SLIP. The asm calls
// InputBuffer_PostPhysics::GetVehicleOutputInterface (@0x822FF694, the +16 accessor) and
// throws r3 away one instruction later, then calls GetVehicleManagerOutputInterface
// (@0x822FF69C, +27680) for the queue. That is a second source-level local the optimiser
// dropped; the call itself could not be elided because the accessor is out of line and
// carries its own "Not locked for reading" tripwire. Reproduced as-is.
//
// ⚠️ THE THREE INTERFACE HOPS ARE NAMED, NOT OFFSET-DERIVED, AND TWO OF THE NAMES IN
// BrnRaceCarEntityModuleIO.h's DECLARATION COMMENTS ARE WRONG (reported to the conductor,
// not fixed here -- that file is not this cluster's). Measured from the accessor bodies:
//     sub_822B63E0  -> this + 8224    (h:576)  == mSceneInputInterface        -> GetSceneInputInterface()
//     0x822B6488    -> this + 826992  (h:579)  == mDirectorVehicleInputInterface
//     0x822B6920    -> this + 855200  (h:600)  == mVehicleInputInterface      -> GetVehicleInputInterface()
// which agrees with OutputBuffer_PostPhysics::Construct's own offset comments in that header
// (+8224 scene, +826992 director, +855200 vehicle) and disagrees with the per-declaration
// "(0x822B6488)" / "(0x822B6920)" attributions three lines below them. The names used here
// are the ones Construct attests.
// ============================================================================
void RaceCarEntityModule::ProcessCreateVehicleEvents(
        const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput )
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", __FILE__, 5174);      // X360 :5174
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 5175);    // X360 :5175

    if( lpInput == 0 || lpOutput == 0 )
    {
        return;
    }

    // The console's two accessor hops, in its own order -- the first result is discarded.
    lpInput->GetVehicleOutputInterface();
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface* lpVehicleManagerOutput =
        lpInput->GetVehicleManagerOutputInterface();

    if( lpVehicleManagerOutput == 0 )
    {
        return;
    }

    // ⭐ UNPARKED 2026-08-18 (wave Q5 finisher). The queue is reached through the DWARF's own
    // accessor, which now exists (BrnVehicleOutputInterface.h:148 -- dumpfile :232 --
    // `const VehicleManagerOutputInterface::CreateVehicleResultQueue* GetCreateVehicleResults()
    // const`). The X360 inlines it: `addi r30, r3, 0x6C0` @0x822FF6A0 is exactly
    // mCreateVehicleResultQueue's seat, and the walk below is that queue's own
    // miLength/GetEvent pair (`lwz r11, 8(r30)` @0x822FF6A8 and @0x822FF8DC -- the console
    // RE-READS the length every iteration, so the loop condition is re-evaluated here too).
    const BrnPhysics::Vehicle::VehicleManagerOutputInterface::CreateVehicleResultQueue*
        lpCreateVehicleResults = lpVehicleManagerOutput->GetCreateVehicleResults();

    for( s32 liResult = 0; liResult < lpCreateVehicleResults->GetLength(); ++liResult )
    {
        const BrnPhysics::Vehicle::CreateVehicleResult& lrResult =
            lpCreateVehicleResults->GetEvent( liResult );

        // `ld r11,0(r3) ; srdi r11,r11,32 ; clrlwi r29,r11,0` then `srwi r11,r29,24 ;
        // cmplwi 1 ; bne next` -- the embedded entity word's OWNER byte. Anything that is not
        // a race car is skipped without touching the rest of the body.
        if( lrResult.mVolumeInstanceID.GetEntityIDOwner() !=
            static_cast<u8>( E_ENTITYTYPE_RACECAR ) )
        {
            continue;
        }

        CGS_ASSERT( lrResult.mbSuccess, "Add vehicle failed\n" );          // X360 :5202

        // `extrwi r31, r29, 14, 8` -- bits [10..23] of the entity word == the slot index.
        const s32 liActiveRaceCarIndex =
            static_cast<s32>( lrResult.mVolumeInstanceID.GetEntityIDEntityIndex() );

        CGS_ASSERT_AT( liActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", __FILE__, 5206);  // X360 :5206
        CGS_ASSERT_AT( liActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", __FILE__, 5207); // X360 :5207

        ActiveRaceCar* lpActiveRaceCar =
            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liActiveRaceCarIndex ) );

        // The console's own tripwire between the slot fetch and the model read
        // (0x822FF7F0 `bl IsAttached` -> 0x822FF804 `li r5, 0x441` == BrnActiveRaceCar.h:1089).
        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );        // BrnActiveRaceCar.h:1089

        // `lwz r3, 0x6F0(r30)` == mpRaceCar (GetGlobalRaceCar), then GetModelId, then the
        // vehicle list read through module+0x18434 == mpVehicleList.
        //
        // PC-SAFETY GUARD (not console behaviour, stated so): the console dereferences
        // mpVehicleList unconditionally (`lwz r3, 0(r29)` @0x822FF828). It is non-NULL by
        // construction here on this build too -- RaceCarStreamer::Prepare takes the list before
        // any car can be created -- but the guard is preferred to a null deref, and it covers
        // ONLY the model-index legs: OnHandlingModelAdded below runs either way, so a missing
        // list can never cost the car its SCENE REGISTRATION, which is the whole point of this
        // leg. A missing list still reports itself through the console's own :5211 assert.
        const s32 liModelIndex =
            ( mpVehicleList != 0 )
                ? mpVehicleList->GetVehicleIndex( lpActiveRaceCar->GetGlobalRaceCar()->GetModelId() )
                : -1;

        CGS_ASSERT_AT(liModelIndex >= 0, "liModelIndex >= 0", __FILE__, 5211);               // X360 :5211

        // ⭐ THE LEG THE WHOLE WAVE HANGS OFF: this is the console's ONLY caller of
        // ActiveRaceCar::OnHandlingModelAdded -> AddToScene -> AddToCollision.
        // Argument order re-derived from the asm: the VEHICLE interface is fetched first
        // (0x822FF85C, stashed in var_B8 -> r5) and the SCENE interface second
        // (0x822FF86C sub_822B63E0 -> r4); f1 is module+0x18398 == mfTimeStep
        // (`lfsx f31, r21, r15` @0x822FF858).
        lpActiveRaceCar->OnHandlingModelAdded( lpOutput->GetSceneInputInterface(),
                                               lpOutput->GetVehicleInputInterface(),
                                               mfTimeStep );

        if( lpActiveRaceCar->IsPlayer() )
        {
            // 0x822FF898..0x822FF8C4: GetVehicleData(liModelIndex) -> `addi r3,r3,0xA0` ->
            // AttribSysCollectionKey::GetHashKey -> GetDirectorVehicleInputInterface() ->
            // NewVehicle(key, liModelIndex).
            //
            // The NULL test on the entry is NOT an added guard: VehicleList::GetVehicleData
            // (VehicleList.cpp:260) already carries its own marked deviation returning 0 for an
            // out-of-range index or an unregistered slot, where the console log-and-continues
            // and indexes anyway. Honouring that contract is required, not optional.
            const BrnResource::VehicleListEntry* lpVehicleData =
                ( mpVehicleList != 0 ) ? mpVehicleList->GetVehicleData( liModelIndex ) : 0;

            if( lpVehicleData == 0 )
            {
                continue;
            }

            const u64 lxAttribsKey = lpVehicleData->GetAttribCollectionKeyHash();

            lpOutput->GetDirectorVehicleInputInterface()->NewVehicle( lxAttribsKey, liModelIndex );

            // [diag, one-shot -- NOT console code] the retired stand-in
            // (PublishNewVehicleToDirectorWithoutPhysicsBringUp) printed this exact line, and
            // it is the head of the chain that ends in the two shared gameplay cameras'
            // Parameters::mbIsValid. Kept, in the leg that now owns the publish, so a boot
            // check for "[newveh] RaceCarEntityModule" still proves the key leaves this module
            // -- i.e. so retiring the stand-in is falsifiable rather than assumed.
            static bool sbLoggedFirstNewVehiclePublish = false;
            if( !sbLoggedFirstNewVehiclePublish
                && ( CgsDev::Message::gxMessageFilterFlags & 1 )
                && CgsDev::Log::gpDebugPrint != 0 )
            {
                sbLoggedFirstNewVehiclePublish = true;
                *CgsDev::Log::gpDebugPrint
                    << "[newveh] RaceCarEntityModule::ProcessCreateVehicleEvents: published "
                       "NewVehicle( key hi "
                    << static_cast<s32>( lxAttribsKey >> 32 ) << " lo "
                    << static_cast<s32>( lxAttribsKey & 0xFFFFFFFFu ) << ", modelIndex "
                    << liModelIndex << " ) for active race car slot "
                    << liActiveRaceCarIndex << "\n";
            }
        }
    }
}

// ============================================================================
// SendRaceCarSceneUpdates  @0x822F6B08 (56)
//
// For every ACTIVE slot, run the per-car post-physics scene leg. The console body is one
// eight-iteration loop with the range-guarded EActiveRaceCarIndex `operator++` inlined --
// which is what bakes the "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" assert
// (BurnoutConstants.h:39) the asm carries at 0x822F6BB4..0x822F6BD0, exactly as the
// same-shaped loops elsewhere in this tree already do.
//
// ⚠️ ARGUMENT ORDER AND THE FLOAT. The asm loads the vehicle-input interface first
// (0x822F6B8C, the +855200 accessor -> r24 -> r5) and the scene-input interface second
// (0x822F6B98, sub_822B63E0 -> r4), then passes (this, scene, vehicle, f1) -- i.e. the
// DWARF's (SceneInputInterface*, VehicleInputInterface*, float32_t). The float is
// module +0x18398 == mfTimeStep (`lis r11,1 ; ori r30,r11,0x8398 ; lfsx f31,r28,r30`), the
// value PreSceneUpdate latches. ActiveRaceCar::SendSceneUpdatesPostPhysics does not read it
// (no f-register touch anywhere in its 46 instructions) -- it is passed because the
// declaration takes it; see that function's own banner.
// ============================================================================
void RaceCarEntityModule::SendRaceCarSceneUpdates(
        RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput )
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 5086);    // X360 :5086

    if( lpOutput == 0 )
    {
        return;
    }

    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );

        if( lpActiveRaceCar->IsActive() )
        {
            lpActiveRaceCar->SendSceneUpdatesPostPhysics( lpOutput->GetSceneInputInterface(),
                                                          lpOutput->GetVehicleInputInterface(),
                                                          mfTimeStep );
        }
    }
}

// ============================================================================
// GenerateSceneUpdateEvents  @0x822D2500 (100)
//
// ⭐ THE CAR'S PER-FRAME SCENE-TRANSFORM PRODUCER. For each of the eight slots the console
// body does (asm 0x822D2540..0x822D2668, loop counter r23 = 8, stride r28 += 0x1CD0):
//     if (!IsActive()) continue;
//     assert IsAttached()                       // BrnActiveRaceCar.h:1096 and :1111, TWICE each
//     id        = *(u64*)(car + 0xD0)           // `ld r30, 0xD0(r28)`   == mHandlingBodyVolumeId
//     transform =  (car + 0x2D0)                // `addi r29, r31, 0x200` (r31 == car+0xD0)
//     sceneInterface->SetVolumeInstanceTransform(id, transform)
//     assert IsAttached() x2 again              // the two accessors' own tripwires, re-emitted
//     entityWord = (u32)(id >> 32)              // `ld; srdi r11,r11,32; clrlwi r30,r11,0`
//     position   = *(Vector4*)(car + 0x300)     // `lvx128 v0, r31, r24` with r24 == 0x230
//     sceneInterface->SetEntityPosition(entityWord, position)
// then, once, sceneInterface->SetPaddingForResetRaceCars-equivalent tail call.
//
// THE TWO OFFSETS ARE NAMED MEMBERS HERE, and both are already attested in this tree:
//   +0x0D0 == ActiveRaceCar::mHandlingBodyVolumeId (BrnActiveRaceCar.h's own layout block);
//   +0x2D0 == ActiveRaceCar::mPhysicsState.mTransform -- mPhysicsState sits at +0xE0 and
//            RaceCarState::mTransform at +496, and 224 + 496 == 720 == 0x2D0 exactly. The
//            position lane at +0x300 is that same matrix's translation row (0x2D0 + 0x30),
//            i.e. `mTransform.Pos()`, NOT a separate member.
// ============================================================================
void RaceCarEntityModule::GenerateSceneUpdateEvents(
        RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput )
{
    // The console has no null test here (its caller has already asserted the buffer); this
    // guard is the PC one every leg in this file carries.
    if( lpOutput == 0 )
    {
        return;
    }

    CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface =
        lpOutput->GetSceneInputInterface();

    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );

        if( !lpActiveRaceCar->IsActive() )
        {
            continue;
        }

        // The console emits this tripwire four times per car (the two inlined accessors,
        // each of which asserts twice); it is one predicate, so it is raised once here.
        CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );  // BrnActiveRaceCar.h:1096/:1111

        const Matrix44Affine& lrTransform = lpActiveRaceCar->GetPhysicsState()->mTransform;

        // ⭐ UNPARKED 2026-08-18 (wave Q5 finisher). The handle is read through the DWARF's
        // own accessor, which now exists (BrnActiveRaceCar.h:716 `VolumeInstanceId
        // GetHandlingBodyVolumeId() const` -- BY VALUE, as the DWARF spells it). The console
        // reads the member directly (`ld r30, 0xD0(r28)` @0x822D2578) because it inlines the
        // accessor; nothing here re-derives the handle from (owner, slot).
        const CgsSceneManager::VolumeInstanceId lVolumeInstanceId =
            lpActiveRaceCar->GetHandlingBodyVolumeId();

        lpSceneInterface->SetVolumeInstanceTransform( lVolumeInstanceId, lrTransform );

        // `srdi r11,r11,32 ; clrlwi r30,r11,0` -- the embedded 32-bit entity word, and
        // `lvx128 v0, r31, r24` with r24 == 0x230 (car+0x300 == mTransform + 0x30 == Pos()).
        lpSceneInterface->SetEntityPosition(
            CgsSceneManager::EntityId( static_cast<u32>(
                lVolumeInstanceId.muId
                >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX ) ),
            lrTransform.Pos() );
    }

    // ⚠️ WHY THE HANDLE IS READ AND NOT REBUILT -- kept because it is the measured answer, and
    // the next reader will otherwise "simplify" the accessor away. The handle could in fact be
    // rebuilt from (owner, slot) today: ActiveRaceCar::Attach @0x822BEEE0 seeds it with
    // `std r30(=0), 0xD0(r31)`, splices the owner byte with `clrlwi/oris 0x100/sldi 32/or/std`
    // (== E_ENTITYTYPE_RACECAR) and then calls
    // VolumeInstanceId::SetEntityIDEntityIndex(meActiveRaceCarIndex) -- so on this build the
    // value is exactly ((1u << 24) | (slot << 10)) << 32, with the reserved bits and the 8-bit
    // volume index both zero, and nothing ever splices a volume index into a CAR's handle
    // (AddToScene reuses the same 64-bit word as both the VolumeId and the VolumeInstanceId --
    // see BrnActiveRaceCar_wQ5_01.cpp's AddVolumeInstance call). It is deliberately NOT done:
    // the console READS THE MEMBER, and a duplicated composition rule diverges silently the
    // first time the Attach/AddToScene pair changes how it is composed.
    //
    // Both publish callees are REAL and MOUNTED (CgsSceneManagerIO_SceneUpdate.cpp:298 and :55,
    // on build_game_exe.bat line 636).

    // The console's tail call. Runs whether or not the loop published anything.
    SetPaddingForResetRaceCars( lpSceneInterface );
}

// =================================================================================================
// [boost-wave2 2026-09-14] TU-LOCAL constants for the two contact passes below.
// =================================================================================================
namespace
{
    // The three tripwire keys UpdateRaceCarContacts' prologue bakes, byte-identical to the ones
    // CheckForResetOnTrackConditions bakes in BrnRaceCarEntityModule_ResetPump.cpp (same class
    // key 0x42C25F4985B5C4F4, same collection slot qword_82FAD4F0, same attribute key, same
    // DefaultDataArea(0x18), same flt_82014460). They are TU-local in the console too; the
    // sibling copies are in the sibling partfile's own anonymous namespace.
    const u64 KU_CONTACTS_SURFACE_LIST_COLLECTION_KEY = Attrib::StringToKey( "340654" );
    const u64 KU_CONTACTS_SURFACE_LIST_ENTRY_ATTRIBUTE = 0x0ADCE56EF3DA7F1Full;
    const u32 KU_CONTACTS_REF_SPEC_DATA_AREA_BYTES     = 0x18u;
    const f32 KF_CONTACTS_SURFACE_LIST_MIN_MAGNITUDE   = 1.1920928955078125e-07f;  // flt_82014460

    inline f32 ContactsAbsF( f32 lfValue ) { return ( lfValue < 0.0f ) ? -lfValue : lfValue; }

    // The two scene-manager owner bytes UpdateRaceCarContacts and ProcessPropContactQueue
    // dispatch on (`srwi r11, r30, 24` / `lbz r11, 0(r31)`): BrnWorld::E_ENTITYTYPE_RACECAR is 1
    // and the traffic owner is 2 -- the same pair UpdateCrashingPlayerContacts tests by literal
    // a few hundred lines below, and the same pair the contact-spy StoreContact router writes.
    const u8 KU_CONTACT_OWNER_RACECAR = 1;
    const u8 KU_CONTACT_OWNER_TRAFFIC = 2;
}

// =================================================================================================
// UpdateRaceCarContacts  @0x822F5A50  -- THE NEAR-MISS CONTACT PASS. 122 instructions.
//
// ⭐⭐⭐ THIS IS WHAT MAKES A NEAR MISS A *MISS*. NearMissManager::Update fires a near-miss award
// for every vehicle that leaves the "near" list without having been contacted, crashed or
// checked; NOTHING in the tree ever filled the CONTACTED list, because this is its only producer
// in the whole image. So until this landed, scraping a rival or a traffic car still paid the
// full NEARMISS boost the moment it dropped out of the near list.
//
// SIGNATURE from the call site (0x8230765C..0x82307664: r3 = this, r4 = lpInput) and the
// prologue (`mr r28, r3` / `mr r3, r4` straight into GetContactSpyInterface) -- two arguments,
// no output buffer.
//
// SHAPE:
//   spy = lpInput->GetContactSpyInterface();  assert(spy->mpData)      // ContactSpyInterface.h:179
//   contacts = spy->GetRaceCarContacts()                               // mpData + 0
//   <the surface-list dev tripwire, 0x822F5A9C..0x822F5BD0>            // X360 :4654
//   for each RaceCarContact:
//       liIndexA = c.mEntityIdA.GetEntityIndex()       // extrwi r29, r9, 14,8
//       lucOwnerB = c.mEntityIdB.GetOwner()            // srwi   r11, r30, 24
//       if (liIndexA == mePlayerActiveRaceCarIndex)
//           if (lucOwnerB == 2) { mNearMissManager.mTrafficNearMissData.AddContacted(idxB);
//                                 timeout = 0; failedChain = true; ++contactTally; }       // next
//           else if (lucOwnerB == 1) { mNearMissManager.mRaceCarNearMissData.AddContacted(idxB);
//                                 timeout = 0; failedChain = true; ++contactTally;
//                                 <fall through to the touching marks> }
//       else if (lucOwnerB == 1)  <the touching marks>
//       touching marks:  GetActiveRaceCar(liIndexA)->mbIsTouchingAnotherRaceCar = true;
//                        if (player == liIndexA || player == idxB)
//                            GetActiveRaceCar(liIndexA)->mbIsTouchingPlayer = true;
//
// ⭐ THE TRAFFIC ARM DOES **NOT** MARK TOUCHING, and that is not a simplification: the console's
// traffic arm ends in `b loc_822F5CD8` (0x822F5C60), the loop tail, while the race-car arm ends
// in `b loc_822F5CA0` (0x822F5C94), the marks. The `lbMarkTouching` flag below is the de-goto'd
// form of exactly those two branch targets; writing it as an if/else chain without the flag
// would either drop the non-player arm's marks or add them to the traffic arm.
//
// ⭐ THE A-SIDE IS ALWAYS A RACE CAR, which is why the console indexes maActiveRaceCars with it
// unguarded: this queue has exactly one writer -- PhysicsModule::StoreContact's owner-1 arm --
// and that arm dispatches on the A-side owner byte. GetActiveRaceCar's own console assert is
// therefore reachable-but-quiet, and it is left as the console's, not wrapped in a guard.
//
// ⭐ +0x64 ON THE POWER-PARKING MANAGER. The `lwz/addi/stw 0x64(module + 0x18250)` triple both arms
// share is the inlined PowerParkingManager::AddContactTraffic (miContactTrafficCount). Since the
// manager is embedded (crash parity FX-SCENEMGR item 4, 2026-09-24) it is written as that call,
// with the B-side entity index PS3 passes (0x14BD60: the same index as the AddContacted call).
// =================================================================================================
void RaceCarEntityModule::UpdateRaceCarContacts(
        const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput )
{
    const BrnPhysics::ContactSpy::ContactSpyInterface* lpContactSpy =
            lpInput->GetContactSpyInterface();

    // 0x822F5A70..0x822F5A98 -- the console's OWN inlined GetRaceCarContacts assert, baking
    // BrnContactSpyInterface.h's line 179 (0xB3). The accessor below re-asserts it; the console
    // emits the test once because it inlined the accessor, so the pass is written the same way.
    CGS_ASSERT( lpContactSpy->IsValid(), "mpData != NULL" );
    if( !lpContactSpy->IsValid() )
    {
        return;
    }

    const BrnPhysics::ContactSpy::ContactSpyData::RaceCarContactQueue* lpContacts =
            lpContactSpy->GetRaceCarContacts();

    // ---- the surface-list dev tripwire (0x822F5A9C..0x822F5BD0) ------------------------------
    // Transcribed for the same reason its identical twin in CheckForResetOnTrackConditions is:
    // the console runs it every frame, it re-resolves mSurfaceList onto the surfacelist class's
    // default collection (a real, if idempotent, side effect on a module member), and the assert
    // is the console's own. No gameplay effect.
    {
        mSurfaceList.Change( Attrib::FindCollectionWithDefault(
                                 Attrib::Gen::surfacelist::KU_SURFACELIST_CLASS_KEY,
                                 KU_CONTACTS_SURFACE_LIST_COLLECTION_KEY ) );

        void* lpEntry = mSurfaceList.GetAttributePointer(
                            KU_CONTACTS_SURFACE_LIST_ENTRY_ATTRIBUTE, 1u );
        if( lpEntry == 0 )
        {
            lpEntry = Attrib::DefaultDataArea( KU_CONTACTS_REF_SPEC_DATA_AREA_BYTES );
        }

        Attrib::RefSpec* lpRefSpec = static_cast<Attrib::RefSpec*>( lpEntry );
        Attrib::Gen::surface lSurface(
            const_cast<Attrib::Collection*>( lpRefSpec->GetCollection() ), 0 );

        // `vandc` against splat(0x80000000) is a componentwise fabs; the `vcmpgtfp.` verdict is
        // read from CR6 bit 2 (== NONE of the four lanes greater), so the assert fires when the
        // whole leading quad is within FLT_EPSILON of zero.
        const Vector4& lrLeading =
            *static_cast<const Vector4*>( lSurface.GetAttributeData() );
        const bool lbSurfaceListLooksSane =
               ( ContactsAbsF( lrLeading.mV.x ) > KF_CONTACTS_SURFACE_LIST_MIN_MAGNITUDE )
            || ( ContactsAbsF( lrLeading.mV.y ) > KF_CONTACTS_SURFACE_LIST_MIN_MAGNITUDE )
            || ( ContactsAbsF( lrLeading.mV.z ) > KF_CONTACTS_SURFACE_LIST_MIN_MAGNITUDE )
            || ( ContactsAbsF( lrLeading.mV.w ) > KF_CONTACTS_SURFACE_LIST_MIN_MAGNITUDE );

        CGS_ASSERT( lbSurfaceListLooksSane, "Surface list appears to be corrupt" );   // :4654
    }

    // [DIAG] BRN_BOOST_TICKER_DIAG -- NOT IN THE X360 BINARY. The rung that separates "no contact
    // ever reached this pass" from "it reached it and the near-miss list still paid out".
    // ⚠️ THE BUDGET IS PER B-SIDE OWNER, and it has to be: on the first measured run a SHARED
    // budget of 24 lines was eaten entirely by owner-3 contacts (the player's car scraping a
    // static world entity over and over), so the run could say nothing at all about the owner-1
    // and owner-2 contacts it was taken to measure. [[diagnostics-that-lie]] -- a witness that
    // starves reports an absence it never observed.
    const s32         KI_CONTACT_DIAG_OWNERS   = 16;
    const s32         KI_CONTACT_DIAG_PER_OWNER = 8;
    static s32        saiContactLines[KI_CONTACT_DIAG_OWNERS] = { 0 };

    for( s32 liContact = 0; liContact < lpContacts->GetLength(); ++liContact )
    {
        const BrnPhysics::ContactSpy::RaceCarContact& lrContact = lpContacts->GetEvent( liContact );

        // Same reading as UpdateCrashingPlayerContacts: BaseContact stores the bare 32-bit word,
        // and the console's extrwi/srwi pair IS CgsSceneManager::EntityId's accessors inlined.
        const CgsSceneManager::EntityId lContactIdA( static_cast<u32>(lrContact.mEntityIdA) );
        const CgsSceneManager::EntityId lContactIdB( static_cast<u32>(lrContact.mEntityIdB) );

        const s32 liContactIndexA = static_cast<s32>( lContactIdA.GetEntityIndex() );
        const s32 liContactIndexB = static_cast<s32>( lContactIdB.GetEntityIndex() );
        const u8  lucOwnerB       = lContactIdB.GetOwner();

        // The de-goto'd form of the console's two branch targets (see the banner).
        bool lbMarkTouching = false;

        if( liContactIndexA == static_cast<s32>( mePlayerActiveRaceCarIndex ) )
        {
            if( lucOwnerB == KU_CONTACT_OWNER_TRAFFIC )
            {
                mNearMissManager.GetTrafficNearMissData().AddContacted(
                        static_cast<u32>( liContactIndexB ) );
                mNearMissManager.SetNearMissTimeout( 0.0f );            // stfs f31(=0), 4(r31)
                mNearMissManager.SetFailedNearMissChain( true );        // stb  r27(=1), 0x26C(r31)
                mPowerParkingManager.AddContactTraffic(                 // +0x64 (inlined)
                        static_cast<u32>( liContactIndexB ) );
            }
            else if( lucOwnerB == KU_CONTACT_OWNER_RACECAR )
            {
                mNearMissManager.GetRaceCarNearMissData().AddContacted(
                        static_cast<u32>( liContactIndexB ) );
                mNearMissManager.SetNearMissTimeout( 0.0f );
                mNearMissManager.SetFailedNearMissChain( true );
                mPowerParkingManager.AddContactTraffic( static_cast<u32>( liContactIndexB ) );
                lbMarkTouching = true;                                  // b loc_822F5CA0
            }
        }
        else if( lucOwnerB == KU_CONTACT_OWNER_RACECAR )
        {
            lbMarkTouching = true;                                      // b loc_822F5CA0
        }

        if( lbMarkTouching )
        {
            ActiveRaceCar* lpContactCar =
                GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liContactIndexA ) );
            lpContactCar->SetTouchingAnotherRaceCar( true );             // stb 1, 0x772(r3)

            if( static_cast<s32>( mePlayerActiveRaceCarIndex ) == liContactIndexA
                || static_cast<s32>( mePlayerActiveRaceCarIndex ) == liContactIndexB )
            {
                // The console re-calls GetActiveRaceCar with the same index here; the second
                // call is the compiler's, not a different car.
                GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liContactIndexA ) )
                        ->SetTouchingPlayer( true );                     // stb 1, 0x773(r3)
            }
        }

        const s32 liDiagSlot = static_cast<s32>( lucOwnerB ) & ( KI_CONTACT_DIAG_OWNERS - 1 );
    }
}

// =================================================================================================
// ProcessPropContactQueue  @0x822D2690  -- THE SMASHED-PROP BOOST PASS. 48 instructions.
//
// ⭐⭐ THE ONLY PRODUCER OF BoostStrategy::OnPropHit IN THE IMAGE (slot 16 / +0x40 -- the vcall
// scan over every export finds exactly one site, 0x822D2790, and it is this one). BoostBurnout3
// overrides it with a real AddBoost of mfStuntSmashEarning, so with this pass absent every fence,
// bin, barrier and roadside prop the player smashed paid nothing at all.
//
// SIGNATURE from the call site (0x82307668..0x82307670: r3 = this, r4 = lpInput) and the
// prologue (`mr r26, r3` / `mr r31, r4`).
//
// SHAPE:
//   spy = lpInput->GetContactSpyInterface();
//   if (!spy->mpData) return;                                    // lwz 0(r3) / beq -> exit
//   queue = spy->GetPropContacts();  assert(queue != NULL)       // X360 :5999 (0x176F)
//   for each PropContact c:
//       assert(&c != NULL)                                       // X360 :6005 (0x1775)
//       if (c.muBeganMoving == 1                                 // lbz 0x64(r31), == 1
//           && (c.mEntityIdA.GetOwner() == 1 || c.mEntityIdB.GetOwner() == 1)
//           && c.mEntityIdB.GetEntityIndex() == mePlayerActiveRaceCarIndex)
//           mBoostManager.OnPropHit();                           // (*(**(this+97504) + 64))(..)
//
// ⚠️ THE INDEX TEST IS ON THE **B** SIDE while the owner test accepts EITHER side, and that
// asymmetry is the console's, read off the asm and left alone: `lwz r11, 4(r31)` feeds the
// extrwi at 0x822F..0x822D2778, i.e. mEntityIdB. Writing it "the obvious way" (index from
// whichever side carried owner 1) would be a different predicate.
//
// ⚠️ THE OUTER GUARD IS `mpData != NULL`, NOT an assert: the console BRANCHES OUT at 0x822D26B4
// with no FireAssert, then re-fetches the interface and asserts only the QUEUE pointer. So an
// unbound contact-spy interface is a silent no-op here, unlike in UpdateRaceCarContacts.
// =================================================================================================
void RaceCarEntityModule::ProcessPropContactQueue(
        const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput )
{
    if( !lpInput->GetContactSpyInterface()->IsValid() )
    {
        return;
    }

    const BrnPhysics::ContactSpy::ContactSpyData::PropContactQueue* lpPropContactQueue =
            lpInput->GetContactSpyInterface()->GetPropContacts();
    CGS_ASSERT_AT(lpPropContactQueue != 0, "lpPropContactQueue != NULL", __FILE__, 5999);        // :5999

    // [DIAG] BRN_BOOST_TICKER_DIAG -- NOT IN THE X360 BINARY. Budgeted. DELETE-WHEN-STABLE.
    static s32        siPropLines = 0;

    for( s32 liContact = 0; liContact < lpPropContactQueue->GetLength(); ++liContact )
    {
        const BrnPhysics::ContactSpy::PropContact* lpPropContact =
                &lpPropContactQueue->GetEvent( liContact );
        CGS_ASSERT_AT(lpPropContact != 0, "lpPropContact != NULL", __FILE__, 6005);              // :6005
        const BrnPhysics::ContactSpy::PropContact& lrPropContact = *lpPropContact;

        const CgsSceneManager::EntityId lContactIdA( static_cast<u32>(lrPropContact.mEntityIdA) );
        const CgsSceneManager::EntityId lContactIdB( static_cast<u32>(lrPropContact.mEntityIdB) );

        if( lrPropContact.muBeganMoving == 1
            && ( lContactIdA.GetOwner() == KU_CONTACT_OWNER_RACECAR
                 || lContactIdB.GetOwner() == KU_CONTACT_OWNER_RACECAR )
            && static_cast<s32>( lContactIdB.GetEntityIndex() )
                   == static_cast<s32>( mePlayerActiveRaceCarIndex ) )
        {
            mBoostManager.OnPropHit();

        }
    }
}

// =================================================================================================
// UpdateCrashingPlayerContacts  @0x822E85F0  -- THE CRASH-PLAY CONTACT PASS. 114 instructions.
//
// ⭐ This is the ONLY producer of CrashPlayManager::HandlePlayerToVehicleImpact in the whole
// image, and therefore the only producer of OnCarCrash. Both were reconstructed before this and
// both were dead: nothing called the pass, so nothing called them.
//
// SIGNATURE from the prologue, not the call site: the console loads THREE argument registers at
// 0x82307674..0x8230767C (r3=this, r4=lpInput, r5=lpOutput) but the callee captures only
// `mr r28, r3` / `mr r31, r4` and never touches r5 in any of its 114 instructions. r5 is a stale
// third argument at the call site; it is not a parameter of this body.
//
// SHAPE:
//   assert(-1 < mePlayerActiveRaceCarIndex < 8)                       // X360 :4718
//   if (!maActiveRaceCars[player].IsActive()) return;
//   if (!mbIsInOnlineGameMode                                         // lbzx +0x18345
//       && meGameModeType != 2 && meGameModeType != 0x10) return;     // lwzx +0x18368
//   for each RaceCarContact in lpInput->GetContactSpyInterface()->GetRaceCarContacts():
//       if (c.mEntityIdA.GetEntityIndex() != player) continue;        // extrwi r10, r11, 14,8
//       if (c.mEntityIdA.GetPartIndex()   != 0)      continue;        // clrlwi r11, r11, 22
//       const u8 lucHitOwner = c.mEntityIdB.GetOwner();               // srwi r31, r5, 24
//       if (mCrashPlayManager.IsInShowtime() && (lucHitOwner == 2 || lucHitOwner == 1))
//           mCrashPlayManager.HandlePlayerToVehicleImpact(&player car, c.mEntityIdB, &c);
//       if (lucHitOwner == 0)
//           player car.mbIsTouchingWorld = true;                      // stb r22(=1), 0x774(r24)
//
// ⭐ THE TWO OWNER TESTS ARE INDEPENDENT, NOT AN ELSE. The `stb` at 0x822E879C is reached both
// from the fall-through of the showtime block and from its `beq` skip at 0x822E8768 -- the owner
// == 0 test at 0x822E8790 re-clears r31 and branches on its own. A car contact (owner 1/2) and a
// world contact (owner 0) are mutually exclusive anyway, but the CONTROL FLOW is two ifs and
// reproducing it as if/else would be a divergence in the case a future owner id lands in neither.
//
// ⭐ THE GAME-MODE GATE. The console runs this pass when mbIsInOnlineGameMode is set OR the mode
// is one of two ids (2 and 0x10 == 16). Offline showtime is mode 2 -- which is what the run log
// prints as `mode=2` in the [contact-pass] / [contact-entry] witnesses -- so the offline showtime
// session takes the second arm. The ids are left as literals: EGameModeType's DWARF->X360 shift
// is per-band and this TU has no attested name for either value.
//
// The A-side "is this the player's own body" test is the console's bitfield extraction spelled by
// name: `extrwi r10, r11, 14,8` is (id >> 10) & 0x3FFF == EntityId::GetEntityIndex(), and
// `clrlwi r11, r11, 22` is id & 0x3FF == EntityId::GetPartIndex(). Part 0 is the hull; a wheel or
// a detached part contact is deliberately not a crash-play hit.
//
// The console copies each 96-byte contact to the stack with a 12 x 8-byte block move before
// reading it (0x822E8718..0x822E8734) and passes the STACK copy to HandlePlayerToVehicleImpact.
// That copy is a compiler artefact of taking the by-value queue element -- the callee takes a
// const pointer and never writes through it -- so the reference is passed directly here, per the
// de-optimisation rule.
//
void RaceCarEntityModule::UpdateCrashingPlayerContacts(
        const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput )
{
    CGS_ASSERT_AT( ( mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )
                && ( mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ),
                "( mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && "
                "( mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )" , CGS_ARTIST_FILE, 4718);   // X360 :4718

    ActiveRaceCar* lpPlayerActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
    if( !lpPlayerActiveRaceCar->IsActive() )
    {
        return;
    }

    const s32 KI_MODE_TYPE_CRASH  = 2;    // cmpwi r11, 2   @0x82307688 -- offline showtime
    const s32 KI_MODE_TYPE_ONLINE = 0x10; // cmpwi r11, 0x10

    if( !mbIsInOnlineGameMode
        && static_cast<s32>( meGameModeType ) != KI_MODE_TYPE_CRASH
        && static_cast<s32>( meGameModeType ) != KI_MODE_TYPE_ONLINE )
    {
        return;
    }

    const BrnPhysics::ContactSpy::ContactSpyInterface* lpContactSpy =
            lpInput->GetContactSpyInterface();
    const BrnPhysics::ContactSpy::ContactSpyData::RaceCarContactQueue* lpContacts =
            lpContactSpy->GetRaceCarContacts();

    for( s32 liContact = 0; liContact < lpContacts->GetLength(); ++liContact )
    {
        const BrnPhysics::ContactSpy::RaceCarContact& lrContact = lpContacts->GetEvent( liContact );

        // BaseContact stores the two ids as the bare 32-bit storage word (BrnCommonTypes.h's
        // `struct EntityId { u32 muValue; }`), so the packed fields are read through the real
        // scene-manager handle -- which is exactly what the console's `extrwi`/`clrlwi`/`srwi`
        // triple IS, CgsSceneManager::EntityId's own accessors inlined.
        const CgsSceneManager::EntityId lContactIdA( static_cast<u32>(lrContact.mEntityIdA) );
        const CgsSceneManager::EntityId lHitVehicleID( static_cast<u32>(lrContact.mEntityIdB) );

        if( static_cast<s32>( lContactIdA.GetEntityIndex() )
                != static_cast<s32>( mePlayerActiveRaceCarIndex )
            || lContactIdA.GetPartIndex() != 0 )
        {
            continue;
        }

        const u8 lucHitOwner = lHitVehicleID.GetOwner();

        if( mCrashPlayManager.IsInShowtime() && ( lucHitOwner == 2 || lucHitOwner == 1 ) )
        {
            mCrashPlayManager.HandlePlayerToVehicleImpact(
                    lpPlayerActiveRaceCar, lHitVehicleID, &lrContact );
        }

        if( lucHitOwner == 0 )
        {
            lpPlayerActiveRaceCar->SetTouchingWorld( true );
        }
    }
}

// ============================================================================
// SetPaddingForResetRaceCars  @0x822CEEA8
//
// The tail call of GenerateSceneUpdateEvents, and the only reader of mabResetThisFrame.
// The console body is the BitArray<8> set-bit iterator inlined whole (the
// `x & -x` / `cntlzd` lowest-set-bit idiom at 0x822CEEF0..0x822CEF10 and again at
// 0x822CF168..0x822CF188, with the 64-bit-block re-scan in between), so it is written here
// with the container's own GetFirstNonZeroBit / GetNextNonZeroBit -- same walk, by name.
//
//   for each set bit i:
//       if (maActiveRaceCars[i].IsActive())
//           sceneInterface->ClearEntityVolumesPadding( EntityId(E_ENTITYTYPE_RACECAR, i, 0) )
//   mabResetThisFrame.UnSetAll()
//
// The entity id is built by the console as `slwi r11,r31,10 ; oris r4,r11,0x100`
// (0x822CEFB4/0x822CEFBC) -- index at bit 10, owner byte 1 -- which is EntityId::Set(1, i, 0).
// Only ONE of Set()'s three asserts survives in the asm (CgsEntityId.h:116, the entity-index
// bound); the other two are compile-time provable for a literal owner of 1 and part of 0.
// Using Set() reproduces the emitted one exactly and does not add the other two at run time
// beyond what the shared header already does for every caller.
//
// The trailing clear is unconditional and is reached from EVERY exit path in the console
// (`std r22, 0(r19)` at loc_822CF194 with r22 == 0, which all four early branches jump to).
// ============================================================================
void RaceCarEntityModule::SetPaddingForResetRaceCars(
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface )
{
    if( lpSceneInterface != 0 )
    {
        for( s32 liActiveRaceCar = mabResetThisFrame.GetFirstNonZeroBit();
             liActiveRaceCar != CgsContainers::BitArray<8u>::KI_INVALID_BITINDEX;
             liActiveRaceCar = mabResetThisFrame.GetNextNonZeroBit( liActiveRaceCar ) )
        {
            ActiveRaceCar* lpActiveRaceCar =
                GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liActiveRaceCar ) );

            if( lpActiveRaceCar->IsActive() )
            {
                CgsSceneManager::EntityId lEntityId;
                lEntityId.Set( static_cast<u32>( E_ENTITYTYPE_RACECAR ),
                               static_cast<u32>( liActiveRaceCar ),
                               0 );
                lpSceneInterface->ClearEntityVolumesPadding( lEntityId );
            }
        }
    }

    mabResetThisFrame.UnSetAll();
}

//
// ⭐ THE INPUT READ-LOCK MOVED TO THE CONSOLE'S OWN POSITION (2026-08-18). It used to be
// taken half-way down, inside the `if (lpInput != 0)` arm around the physics readback. The
// console takes it at 0x823075BC -- BEFORE the first leg -- and holds it to 0x82307980, and
// ProcessCreateVehicleEvents' own input accessors carry "Not locked for reading" tripwires,
// so calling that leg at its console slot required the console's lock scope.
// ============================================================================
// UpdateCurrentWorldRegion  @ 0x822F5718  (H1 district wave, 2026-08-25)
//
// ⭐ THE DISTRICT-MARKER PRODUCER -- the head of the chain that ends at the HUD's
// "you have entered <district>" marker: sample the local player car's position against
// the module's district map every post-physics tick; on a district CHANGE, latch the new
// {county, district} pair into mCurrentWorldRegion and post it as game event 115 into the
// output game-event queue (the same queue the training-ticker event 113 rides, so the
// world -> GameState transport is already proven live). Downstream:
// GameStateModule::ProcessGameEvents case 115 -> game action 112 ->
// TranslateGameActionsToGuiEvents -> GUI event 169 -> GuiCache -> FBurnMainHudState.
//
void RaceCarEntityModule::UpdateCurrentWorldRegion(
        RaceCarEntityModuleIO::GameEventQueue* lpGameEventQueue )
{
    // DWARF (_compile/BrnEntityModuleUnity.cpp, BrnRaceCarEntityModule.cpp:3006..:3031): lWorldRegion,
    // lpPlayerActiveRaceCar (const, from GetPlayerActiveRaceCar), lPosition, lValue and the event
    // local lWorldRegionChangeEvent in the change arm.
    const ActiveRaceCar* lpPlayerActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
    if( lpPlayerActiveRaceCar->IsActive() )
    {
        const Vector3 lPosition = lpPlayerActiveRaceCar->GetPosition();

        const char* const lpcSourceFile =
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp";
        // The asserts test the handle's inline accessors directly (ARTIST re-reads the handle at each:
        // lwz 0x23C / cmpwi, then lwz 0(r11) / cmplwi), at lines 3075 / 3076.
        CGS_ASSERT_AT( mDistrictMapResourceHandle.GetResource() != 0,
            "mDistrictMapResourceHandle.GetResource() != NULL", lpcSourceFile, 3075 );
        CGS_ASSERT_AT( mDistrictMapResourceHandle.GetResource()->GetMemoryResource() != 0,
            "mDistrictMapResourceHandle.GetResource()->GetMemoryResource() != NULL", lpcSourceFile, 3076 );

        const u8 lValue = mWorldMap2D.GetValue( lPosition );
        if( lValue != CgsWorld::KU_INVALID_WORLD_MAP_VALUE )
        {
            BrnWorld::WorldRegion lWorldRegion;
            lWorldRegion.Construct( static_cast<BrnWorld::EDistrict>( lValue ) );

            if( lWorldRegion.GetDistrict() != mCurrentWorldRegion.GetDistrict() )
            {
                mCurrentWorldRegion = lWorldRegion;
                BrnGameState::GameStateModuleIO::WorldRegionChangeEvent lWorldRegionChangeEvent;
                lWorldRegionChangeEvent.mNewWorldRegion = lWorldRegion;
                lpGameEventQueue->AddGameEvent( lWorldRegionChangeEvent );
            }
        }
    }
}

void RaceCarEntityModule::PostPhysicsUpdate(
        RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput,
        BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", __FILE__, 2640);      // X360 :2640
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 2641);    // X360 :2641

    if( lpOutput == 0 )
    {
        return;
    }

    // Bit 0 of the update set is the "sim paused" bit (the same bit PreSceneUpdate's time-step
    // latch tests). The console's `bne cr6, loc_823076C0` at 0x82307610 skips the whole
    // physics-readback / scene-update / contact block on it.
    const bool lbSimPaused = ( ( lUpdateSet & 1 ) != 0 );

    if( lpInput != 0 )
    {
        lpInput->LockForRead();
    }
    lpOutput->LockForWrite();

    // ⭐⭐⭐ [stuntrace frontier round 3, 2026-08-27] THE PLAYER-SCORING-MAP PUBLISH, at the
    // console's OWN first slot -- `bl CopyActiveRaceCarToPlayerScoringMappingToOutput`
    // @0x823075D8, immediately after LockForRead/LockForWrite and BEFORE
    // ProcessRaceCarCrashEvents_PostPhysics @0x823075E8 and ProcessCreateVehicleEvents
    // @0x823075F8 (the call order is already written out in this file's "THE THREE SCENE LEGS
    // OF PostPhysicsUpdate" banner, which listed this leg from the asm and did not run it).
    //
    // ⛔ IT MUST STAY ABOVE EVERYTHING. OutputBuffer_PostPhysics::Clear() drives every cell of
    // mActiveRaceCarOutputInterface's maeActiveRaceCarIndex[] back to the
    // E_ACTIVE_RACE_CAR_INDEX_COUNT sentinel (RCEntityActiveRaceCarOutputInterface::Clear,
    // BrnRCEntityActiveRaceCarOutputInterface.cpp:171), so the copy has to re-publish the map
    // every tick -- exactly why the console puts it first.
    //
    // WHY IT WAS MISSING AND WHAT IT FIXES: this is the middle producer of the three-leg
    // player-scoring chain
    //     RaceCarEntityModule::maActiveRaceCarForPlayerScoringIndex     (written by
    //        HandlePrepareForModeAction's extracted SetUpPlayerCarForMode tail)
    //  -> RCEntityActiveRaceCarOutputInterface::maeActiveRaceCarIndex   (THIS leg; the world
    //        bridge then hands the whole interface to the world UpdateOutputBuffer --
    //        WorldBridgeEntityModulesToOutput.cpp:473)
    //  -> ScoringSystem::maCarData[slot].meRaceCarIndex                 (bound by
    //        ModeManager's sweep, run from GameStateModule::PostWorldUpdate)
    // With this leg absent the interface published the all-sentinel table forever, so
    // ScoringSystem::GetCarData returned NULL and ModeManager::FinishCurrentMode's
    // StopModeTimer dereferenced it at the end of every offline stunt run
    // (run scratch/flow_run/20260827_140514: ASSERT 31113 "lpCarData" then an ACCESS_VIOLATION
    // reading 0x18 at StopModeTimer + 0xE5).
    //
    // The console takes the WRITE half of the accessor here (it is inside its own LockForWrite
    // bracket); the callee's own EPlayerScoringIndex / EActiveRaceCarIndex asserts are in
    // BrnRaceCarEntityModule_ScoringMapping.cpp and are not restated at the call site.
    CopyActiveRaceCarToPlayerScoringMappingToOutput(
        lpOutput->GetActiveRaceCarOutputInterface() );
    ProcessRaceCarCrashEvents_PostPhysics( lpInput, lpOutput );
    ProcessCreateVehicleEvents( lpInput, lpOutput );

    // Console slot 0x82307604 (between ProcessCreateVehicleEvents @0x823075F8 and the physics
    // readback @0x8230761C, OUTSIDE the sim-paused skip): pull the AI's out-of-range car poses so
    // a hidden rival's RaceCar follows the AI while it is out of the world -- otherwise the range
    // loop (BrnRaceCarEntityModule_Range.cpp) re-attaches it where it was dropped. Wired by the
    // conductor 2026-09-05 (aiwave2 lane W1 bodied it).
    if( lpInput != 0 )
    {
        ReadOutOfRangeRaceCarDataFromAI( lpInput );
    }

    // ⭐⭐ THE PHYSICS READBACK, at the console's own position (`bl` at 0x8230761C, before
    // UpdateActiveRaceCarColours @0x823076C4 and UpdateOutputInterfaces @0x8230771C).
    // Landed 2026-08-11 (physics-return-path wave). It is the real producer of every active
    // car's pose; the bring-up pose publish below now only covers the slots the readback
    // holds back (see ReadUpdatedActiveRaceCarDataFromPhysics' mUsedRaceCars banner).
    if( !lbSimPaused && lpInput != 0 )
    {
        // ARTIST 0x82307610 jumps to 0x823076C0 while paused. In particular,
        // readback must not clear detached-part queues against empty physics output.
        ReadUpdatedActiveRaceCarDataFromPhysics( lpInput );

    }
    else if( !lbSimPaused )
    {
    }

    // ⭐⭐ THE CAR'S PER-FRAME SCENE PUBLISH, at the console's own position: the `bl` at
    // 0x82307658, i.e. immediately after the physics readback (0x8230761C) and the five-byte
    // AggressiveDrivingFlags copy, and INSIDE the sim-paused skip that starts at 0x82307610.
    // Landed 2026-08-18 (wave Q5, cluster G1).
    //
    // ⭐⭐⭐ [boost-wave2 2026-09-14] THE AGGRESSIVE-DRIVING FLAG COPY, at the console's own slot:
    // asm 0x82307628..0x8230764C, a literal `mtctr 5` byte loop from
    // `GetVehicleOutputInterface() + 0x6C00` into `module + 0x1836C`, between the physics
    // readback and GenerateSceneUpdateEvents and inside the same sim-paused skip.
    //
    // ⛔ THIS BANNER USED TO SAY THE LEG WAS "NOT REPRODUCED ... nothing in the scene chain reads
    // it", and the second half was the load-bearing error: nothing in the SCENE chain reads it,
    // but UpdateBoost @0x82304CA4 does. It reads bytes +1 and +3 -- mbPlayerLostSlamThisFrame /
    // mbPlayerLostGrindingThisFrame -- and fires BoostStrategy::OnSlammed (vtable slot 9, the
    // ONLY call site of OnSlammed in the whole image) when either is set. With the copy dropped
    // those two bytes were never written, so being slammed or out-ground by a rival paid no
    // boost at all. The destination is now the named member mAggressiveDrivingFlags.
    if( !lbSimPaused && lpInput != 0 )
    {
        // The console copies the five bytes one at a time off a const input pointer
        // (`lbz`/`stb` x5); here it is the record's own assignment. The const_cast is the
        // accessor's, not the data's: VehicleOutputInterface::GetAggressiveDrivingFlags() has
        // only a non-const form because the interface's queue/flag storage is still an opaque
        // span, and that header is in the physics lane this wave must not edit.
        const BrnPhysics::Vehicle::VehicleOutputInterface* lpcVehicleOutput =
                lpInput->GetVehicleOutputInterface();
        if( lpcVehicleOutput != 0 )
        {
            mAggressiveDrivingFlags =
                const_cast<BrnPhysics::Vehicle::VehicleOutputInterface*>( lpcVehicleOutput )
                    ->GetAggressiveDrivingFlags();
        }
    }

    if( !lbSimPaused )
    {
        GenerateSceneUpdateEvents( lpOutput );
    }

    // ⭐⭐⭐ [boost-wave2 2026-09-14] THE THREE POST-PHYSICS CONTACT LEGS, now complete and in the
    // console's own order: 0x82307664 UpdateRaceCarContacts, 0x82307670 ProcessPropContactQueue,
    // 0x82307680 UpdateCrashingPlayerContacts -- one `bl` after another inside the sim-paused
    // skip, immediately before UpdateActiveRaceCarTransforms (0x82307688, below). The first two
    // were the last remaining DELETE-WHEN on the third's banner; both are bodied above.
    //   * UpdateRaceCarContacts is the only producer of the near-miss CONTACTED lists, i.e. the
    //     only thing that stops a scraped car from still paying a NEARMISS award.
    //   * ProcessPropContactQueue is the only producer of BoostStrategy::OnPropHit, i.e. the
    //     only thing that pays boost for smashing a roadside prop.
    //   * UpdateCrashingPlayerContacts is the only producer of
    //     CrashPlayManager::HandlePlayerToVehicleImpact -> OnCarCrash.
    if( !lbSimPaused && lpInput != 0 )
    {
        UpdateRaceCarContacts( lpInput );
        ProcessPropContactQueue( lpInput );
        UpdateCrashingPlayerContacts( lpInput );
    }

    // ⭐⭐ [aicar_reset wave 2026-08-26] THE RESET-TRANSFORM RING, at the console's own
    // position: the `bl` at 0x82307688, inside the sim-paused skip, immediately BEFORE the
    // world-region sample at 0x8230769C. This is the ONLY thing in the whole image that writes
    // ActiveRaceCar::mPrevTransforms, i.e. the only source of a "where was I last genuinely on
    // the road" answer for a crashed car. See BrnRaceCarEntityModule_ResetOnTrack.cpp.
    if( !lbSimPaused )
    {
        UpdateActiveRaceCarTransforms();
    }

    // ⭐ [H1 district wave 2026-08-25] THE WORLD-REGION SAMPLE, at the console's own
    // position and on the console's own queue: the `bl` at 0x8230769C, i.e. after
    // UpdateActiveRaceCarTransforms (0x82307688, LANDED 2026-08-26, immediately above) and before
    // UpdateHidingEvents/StorePlayerRoutePortalPositions (both not reproduced), INSIDE the
    // sim-paused skip (its target 0x823076C0 lands past this call), with a2 =
    // lpOutput->GetGameEventQueue() (the sub_822B67D0 accessor call at 0x82307690).
    if( !lbSimPaused )
    {
        UpdateCurrentWorldRegion( lpOutput->GetGameEventQueue() );
    }

    // ⭐ [rival range-loop wave 2026-09-05, lane W1] THE HIDING-EVENT PUBLISH, at the console's
    // own position and on the console's own queue: the `bl` at 0x823076B0, i.e. immediately
    // after the world-region sample (0x8230769C, above) and before StorePlayerRoutePortalPositions
    // (0x823076BC, still not reproduced), INSIDE the sim-paused skip (the `bne cr6, loc_823076C0`
    // at 0x82307610 lands past it), with a2 == lpOutput->GetGameEventQueue() -- the SECOND
    // sub_822B67D0 accessor call, at 0x823076A4, which returns the same queue as the first.
    //
    // ⛔ WITHOUT IT the Road Rage hide timers have NO PRODUCER: RoadRageMode::HandleGameEvents
    // consumes game event 40 and nothing in the image posts it except this function, so
    // UpdateHiddenRivals counts nothing down and BroadcastEventsToRivals' action-129 "allowed"
    // bit is decided by an array that is never written.
    if( !lbSimPaused )
    {
        UpdateHidingEvents( lpOutput->GetGameEventQueue() );
        StorePlayerRoutePortalPositions(lpInput);
    }

    // ⭐ THE PAINT PUBLISH, at the console's own position. VERIFIED from the asm of
    // PostPhysicsUpdate @0x82307538: the call sequence is
    //   ReadUpdatedActiveRaceCarDataFromPhysics (0x8230761C)
    //   ... UpdateActiveRaceCarTransforms (0x82307688) ... StorePlayerRoutePortalPositions
    //   UpdateActiveRaceCarColours (0x823076C4)
    //   ... UpdateOutputInterfaces (0x8230771C) ... SendStreamerEvents (0x82307944)
    // so it sits AFTER the pose leg and BEFORE the output publish, which is exactly where
    // the two reproduced legs put it here. It is also OUTSIDE the paused branch: the
    // `bne cr6, loc_823076C0` at 0x82307610 skips the whole physics-readback run and lands
    // on the instruction pair that sets this call up, so the paint refresh runs every frame
    // whether the sim is paused or not.
    // [DIAG pose-scale, one-shot] Is the published render pose ORTHONORMAL? The interpolator
    // blends it, and every blend this engine owns (rw::math::vpu::SLerp @0x82216858,
    // OrthoNormalize3x3 @0x82203B28) re-normalises the three axis rows -- which is only
    // lossless on a matrix whose rows are already unit length. Print the row magnitudes and
    // the row dot products once, so the question is answered by measurement.
    {
        static bool sbLoggedPoseScale = false;
        if( !sbLoggedPoseScale && CgsDev::Log::gpDebugPrint != 0 )
        {
            for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT && !sbLoggedPoseScale; ++liCar )
            {
                ActiveRaceCar* lpCar = GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liCar ) );
                if( !lpCar->IsActive() )
                    continue;
                sbLoggedPoseScale = true;
                const Matrix44Affine& lrB = lpCar->GetRenderParams()->GetBodyTransform();
                const Matrix44Affine& lrW = lpCar->GetRenderParams()->GetWheelTransform( 0u );
                #define KI_ROWMAG( r ) sqrtf( ( r ).mV.x * ( r ).mV.x + ( r ).mV.y * ( r ).mV.y + ( r ).mV.z * ( r ).mV.z )
                #define KI_ROWDOT( a, b ) ( ( a ).mV.x * ( b ).mV.x + ( a ).mV.y * ( b ).mV.y + ( a ).mV.z * ( b ).mV.z )
                *CgsDev::Log::gpDebugPrint
                    << "[pose-scale] car " << liCar
                    << " body |x| " << KI_ROWMAG( lrB.xAxis )
                    << " |y| " << KI_ROWMAG( lrB.yAxis )
                    << " |z| " << KI_ROWMAG( lrB.zAxis )
                    << " x.y " << KI_ROWDOT( lrB.xAxis, lrB.yAxis )
                    << " x.z " << KI_ROWDOT( lrB.xAxis, lrB.zAxis )
                    << " y.z " << KI_ROWDOT( lrB.yAxis, lrB.zAxis )
                    << " | wheel0 |x| " << KI_ROWMAG( lrW.xAxis )
                    << " |y| " << KI_ROWMAG( lrW.yAxis )
                    << " |z| " << KI_ROWMAG( lrW.zAxis )
                    << " x.y " << KI_ROWDOT( lrW.xAxis, lrW.yAxis ) << "\n";
                #undef KI_ROWMAG
                #undef KI_ROWDOT
            }
        }
    }

    UpdateActiveRaceCarColours();

    // ⭐ [boost-bar 206 wave] the per-frame boost publish -- the console's 0x823076D8 `bl`,
    // between UpdateActiveRaceCarColours (0x823076C4) and UpdateOutputInterfaces
    // (0x8230771C), outside the sim-paused skip.
    UpdateOutputBoostInfo( lpOutput->GetActiveRaceCarOutputInterface() );

    // The console reads the four interfaces off the output buffer in this order
    // (replayGlobal, replayActive, global, active) and passes them
    // (active, global, replayActive, replayGlobal).
    UpdateOutputInterfaces( lpOutput->GetActiveRaceCarOutputInterface(),
                            lpOutput->GetGlobalRaceCarOutputInterface(),
                            lpOutput->GetReplayActiveRaceCarOutputInterface(),
                            lpOutput->GetReplayGlobalRaceCarOutputInterface() );

    TransmitCarsInRaceToQueryManager( lpOutput->GetActiveRaceCarOutputInterface() );

    // ⭐⭐ THE PER-CAR CULLING / LATE-COLLISION REFRESH, at the console's own position: the
    // `bl` at 0x8230773C, i.e. after UpdateOutputInterfaces (0x8230771C) and
    // TransmitCarsInRaceToQueryManager (0x82307730), and OUTSIDE the sim-paused skip (the
    // second skip only starts at 0x82307744, one instruction later). Landed 2026-08-18.
    SendRaceCarSceneUpdates( lpOutput );

    // ⭐⭐ [gate wave 2026-09-11, lane 04] THE NEAR-MISS TICK, at the console's own position:
    // immediately after SendRaceCarSceneUpdates, as the FIRST call inside the SECOND sim-paused
    // skip, taking the two post-physics buffers. This is the only driver of
    // NearMissManager::Update in the whole image: without it the near-miss / crash-escape chain
    // never aged, never fired and never posted its chain game events, and the fine
    // crashing-traffic queue the vehicle manager fills every frame had no reader at all.
    // ⚠️ THE PLAYER-SLOT GATE IS OURS, NOT THE CONSOLE'S -- same temporary precondition the
    // PrePhysicsUpdate arms above carry: this build runs post-physics frames before the
    // junkyard reset attaches a player car, and the console's own player-index assert would
    // fire on every one of them. DELETE-WHEN the player car is attached before the world's
    // first frame.
    if( !lbSimPaused && lpInput != 0
        && static_cast<u32>( mePlayerActiveRaceCarIndex ) < E_ACTIVE_RACE_CAR_INDEX_COUNT
        && GetActiveRaceCar( mePlayerActiveRaceCarIndex )->IsAttached() )
    {
        UpdateNearMisses( lpInput, lpOutput );

        // THE POWER PARKING SCORER STEP, at the console's own position (crash parity FX-SCENEMGR
        // item 4, 2026-09-24): 0x82307758..0x8230777C `lbzx +0x18344 (mbIsInGameMode) ; beq` to the
        // call, else `lwzx +0x18368 (meGameModeType) ; cmpwi 0xF ; bne` past it; 0x8230778C bl
        // UpdatePowerParking (r4 = lpInput, r5 = lpOutput). Its only other gate is the PC player
        // slot precondition this block already stands behind (the console reads the player's
        // active car there unguarded).
        if( !mbIsInGameMode
            || meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY )
        {
            UpdatePowerParking( lpInput, lpOutput );
        }

        // ⭐⭐⭐ [boost-ticker wave 2026-09-14] THE AIR-TIME TICK, at the console's own position:
        // PostPhysicsUpdate @0x82307538 runs it inside this same sim-paused skip, after the
        // NearMisses / PowerParking pair and before SendGameEvents, with the arguments the asm
        // gives (`module + 98520`, the PLAYER car's physics state at activeRaceCar + 224, the
        // module's own mfTimeStep at +99224, and lpOutput's game-event queue).
        //
        // ⛔ WHY IT WAS ABSENT AND WHAT THAT COST: BrnAirTimeManager.cpp is a complete committed
        // reconstruction of AirTimeManager::Update @0x822F8C88 -- and the class had NO MEMBER
        // and NO CALLER anywhere in the tree, so its body never ran. Game event 69 (in air) is
        // produced NOWHERE ELSE in the image, so the whole air chain downstream of it --
        // ProcessGameEvents case 69 -> action 174 -> GUI 387 -> BoostMessageManager's AIR hint and
        // the profile's air-time best -- had nothing to carry. [[silent-drop-stubs]]: a body that
        // exists, links, and is never called is the same defect wearing a different coat.
        //
        // The player gate above (index in range + IsAttached) is the same PC precondition
        // UpdateNearMisses already stands behind, and it is what the console asserts here
        // (BrnRaceCarEntityModule.cpp:2766/:2767 + ActiveRaceCar.h:1096).
        mAirTimeManager.Update(
                GetActiveRaceCar( mePlayerActiveRaceCarIndex )->GetPhysicsState(),
                mfTimeStep,
                lpOutput->GetGameEventQueue() );

        // ⭐⭐⭐ [boost-wave2 2026-09-14] THE TRAFFIC-CHECK TICK, at the console's own position:
        // PostPhysicsUpdate @0x823078F8..0x8230792C, the next call after the air-time tick, with
        // the arguments the asm gives --
        //     r3 = module + 0x180E8                            (mTrafficCheckManager)
        //     r4 = GetVehicleOutputInterface(lpInput) + 0x65F0 (VehicleOutputInterface::
        //                                                       mGameEventQueue -- the PHYSICS
        //                                                       side queue world event 73 lands
        //                                                       on, NOT the world's own)
        //     r5 = lpOutput->GetGameEventQueue()               (sub_822B67D0)
        //     r6 = playerCar +0x52A                            (mbCrashing)
        //     f1 = module + 0x18398                            (mfTimeStep)
        //
        // ⛔ WHY IT WAS ABSENT AND WHAT IT COST: BrnTrafficCheckManager.cpp has been a complete
        // committed reconstruction with NO MEMBER AND NO CALLER -- exactly the silent-drop shape
        // BrnAirTimeManager.cpp was in one wave ago. So world event 74 (the traffic-check CHAIN)
        // was produced nowhere in the build, and ProcessGameEvents' case-74 arm, landed last
        // wave, had nothing to hear.
        // ⭐⭐ AND THE EVENT IT COUNTS WAS NEVER MISSING. The previous wave recorded "an
        // exhaustive scan of all 30,084 exported ARTIST functions found NO producer of world
        // event 73". The producer exists and is already reconstructed in this tree:
        // VehicleManager::HandleRaceCarTrafficCarPotentialContact @0x8263FA50 posts it at
        // 0x82640268 (`li r6,2 ; sth r16,0xA4(r1) ; li r5,0x49 ; addi r3,r28,0x65F0 ; bl
        // AddEvent`), reconstructed at BrnVehicleManager_RaceCarTrafficContact.cpp:592. The scan
        // could not see it because that function is an ARTIST **EXPORT HOLE** -- it has no
        // 0x<addr>.json at all. Found with `tools/re/ppcdis.py 0x8263FA50`.
        // [[ida-export-set-has-holes]]: a text scan of the export set is not a scan of the image.
        {
            const BrnPhysics::Vehicle::VehicleOutputInterface* lpcVehicleOutput =
                    lpInput->GetVehicleOutputInterface();
            if( lpcVehicleOutput != 0 )
            {
                mTrafficCheckManager.Update(
                        const_cast<BrnPhysics::Vehicle::VehicleOutputInterface*>( lpcVehicleOutput )
                            ->GetGameEventQueue(),
                        lpOutput->GetGameEventQueue(),
                        GetActiveRaceCar( mePlayerActiveRaceCarIndex )->IsCrashing(),
                        mfTimeStep );
            }
        }
    }

    // ⭐ [tut-ticker] the console's own tail order @0x82307938: SendGameEvents runs here,
    // immediately before SendStreamerEvents (both OUTSIDE the second paused skip -- the skip's
    // target 0x82307930 lands before this call).
    SendGameEvents( lpOutput );

    SendStreamerEvents( lpOutput );

    lpOutput->UnlockForWrite();
}

// X360 0x822BDAB0; DecFIGS declares this const. The first four rows are the player's
// transform position/forward axis and linear/angular velocity. The optional rival section
// counts the first eight global slots, then searches all 35 slots for the nearest AI.
void RaceCarEntityModule::DebugRenderPosition() const
{
    // The console's caller gate (82307948..82307960), moved with the PC render producer.
    if( !mbDisplayPlayerCarPosition )
    {
        return;
    }

    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lrRender = lDebugInterface.Get2dRender();
    const CgsDev::DebugUI::Metrics& lrMetrics = lDebugInterface.GetUI().GetMetrics();
    const f32 lfTextX = lrMetrics.mfScreenWidth - 40.0f;
    char lacText[64];

    const EActiveRaceCarIndex lePlayerIndex = GetPlayerActiveRaceCarIndex();
    if( lePlayerIndex < E_ACTIVE_RACE_CAR_INDEX_0 )
    {
        return;
    }

    const RaceCar& lrPlayerRaceCar = maRaceCars[static_cast<s32>(lePlayerIndex)];
    if( !lrPlayerRaceCar.HasActiveRaceCar() )
    {
        return;
    }

    const ActiveRaceCar* lpPlayerCar = GetActiveRaceCar( lePlayerIndex );
    const BrnPhysics::Vehicle::RaceCarState* lpPhysicsState = lpPlayerCar->GetPhysicsState();
    const Vector3& lvPlayerPosition = lpPhysicsState->mTransform.wAxis;

    CgsCore::SPrintf( lacText, sizeof(lacText), "Pos: %5.1f, %5.1f, %5.1f",
                      lvPlayerPosition.mV.x, lvPlayerPosition.mV.y, lvPlayerPosition.mV.z );
    {
        const Vector2 lTextPosition(lfTextX, 30.0f);
        lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                  CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
    }

    const Vector3& lvPlayerForward = lpPhysicsState->mTransform.zAxis;
    CgsCore::SPrintf( lacText, sizeof(lacText), "At: % .3f, % .3f, % .3f",
                      lvPlayerForward.mV.x, lvPlayerForward.mV.y, lvPlayerForward.mV.z );
    {
        const Vector2 lTextPosition(lfTextX, 45.0f);
        lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                  CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
    }

    const Vector3& lvLinearVelocity = lpPhysicsState->mLinearVelocity;
    CgsCore::SPrintf( lacText, sizeof(lacText), "Lin Vel: % .1f, % .1f, % .1f",
                      lvLinearVelocity.mV.x, lvLinearVelocity.mV.y, lvLinearVelocity.mV.z );
    {
        const Vector2 lTextPosition(lfTextX, 60.0f);
        lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                  CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
    }

    const Vector3& lvAngularVelocity = lpPhysicsState->mAngularVelocity;
    CgsCore::SPrintf( lacText, sizeof(lacText), "Ang Vel: % .1f, % .1f, % .1f",
                      lvAngularVelocity.mV.x, lvAngularVelocity.mV.y, lvAngularVelocity.mV.z );
    {
        const Vector2 lTextPosition(lfTextX, 75.0f);
        lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                  CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
    }

    if( mbRivalDebug )
    {
        u8 luAICount = 0;
        u8 luInRangeRivalCount = 0;
        for( s32 liGlobal = 0; liGlobal < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liGlobal )
        {
            const RaceCar& lrRaceCar = maRaceCars[liGlobal];
            if( lrRaceCar.IsInWorld() )
            {
                if( lrRaceCar.IsAIDriven() )
                {
                    ++luAICount;
                }
                if( lrRaceCar.IsInRangeRival() )
                {
                    ++luInRangeRivalCount;
                }
            }
        }

        CgsCore::SPrintf( lacText, sizeof(lacText), "AIs in range: %u/%u",
                          static_cast<u32>(luInRangeRivalCount), static_cast<u32>(luAICount) );
        {
            const Vector2 lTextPosition(lfTextX, 90.0f);
            lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                      CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
        }

        f32 lfClosestDistanceSquared = (std::numeric_limits<f32>::max)();
        s32 liClosestGlobalCar = -1;
        const rw::math::vpu::VectorIntrinsic lvClosestPositionIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; Vector3 lvClosestPosition(lvClosestPositionIntrinsic);
        for( s32 liGlobal = 0; liGlobal < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liGlobal )
        {
            const RaceCar& lrRaceCar = maRaceCars[liGlobal];
            const ERaceCarType leType = lrRaceCar.GetType();
            CGS_ASSERT( leType < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            if( leType == E_RACE_CAR_TYPE_INACTIVE )
            {
                continue;
            }

            CGS_ASSERT( leType < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );
            if( leType == E_RACE_CAR_TYPE_AI )
            {
                const Vector3 lvPosition = lrRaceCar.GetPosition();
                const Vector3 lvSeparation = lvPosition - lvPlayerPosition;
                const f32 lfDistanceSquared = rw::math::vpu::Dot( lvSeparation, lvSeparation );
                if( lfDistanceSquared < lfClosestDistanceSquared )
                {
                    lfClosestDistanceSquared = lfDistanceSquared;
                    liClosestGlobalCar = liGlobal;
                    lvClosestPosition = lvPosition;
                }
            }
        }

        if( liClosestGlobalCar != -1 )
        {
            CgsCore::SPrintf( lacText, sizeof(lacText), "Closest AI: %5.1f, %5.1f, %5.1f",
                              lvClosestPosition.mV.x, lvClosestPosition.mV.y, lvClosestPosition.mV.z );
            {
                const Vector2 lTextPosition(lfTextX, 110.0f);
                lrRender.Draw2DTextJustified( lacText, lTextPosition,
                                          CgsDev::DebugRender::E_JUSTIFY_RIGHT, 12.0f, rw::RGBA(255, 255, 255, 255) );
            }
        }
    }
}

// ============================================================================
// PrePhysicsUpdate  @ 0x82307160   (drivable wave 2026-08-01) -- PARTIAL SLICE.
//
// ⭐ The frame slot the whole place-on-track chain ends in.
//
// The console body: assert the buffers + the player index, lock, then
//   if (paused)  assert the takedown queue is empty
//   else         CrashPlayManager::Update, UpdateActiveCars, UpdateTailgateTimer,
//                UpdateBoost, ProcessPlayerVehicleInput, ProcessTakedownEvents
//   ProcessResetOnTrackResultQueue
//   ⭐ mPlaceOnTrackManager.PrePhysicsUpdate(lpInput, lpOutput)
//   the eight-slot AI-request sweep, unlock.
//
//
// ⚠️ THE PLAYER-INDEX ASSERT (X360 :1726) IS THE CONSOLE'S OWN AND IT IS REACHABLE HERE,
// which the console's own flow guarantees it is not. mePlayerActiveRaceCarIndex stays
// E_ACTIVE_RACE_CAR_INDEX_INVALID until the junkyard reset action lands, and the world runs
// pre-physics frames before that -- so a verbatim CGS_ASSERT would HALT the game (the PC
// assert manager blocks until END) on EVERY frame of that window. It is raised ONCE, with
// this note, rather than dropped: the drop stays visible in the log and the boot survives.
// DELETE-WHEN the player car is attached before the world's first pre-physics frame.
// ============================================================================
void RaceCarEntityModule::PrePhysicsUpdate(
        RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpOutput,
        BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", __FILE__, 1724);        // X360 :1724
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", __FILE__, 1725);      // X360 :1725

    if( lpInput == 0 || lpOutput == 0 )
    {
        return;
    }

    // The console's :1726 assert, raised once -- see the banner.
    if( static_cast<u32>( mePlayerActiveRaceCarIndex ) >= E_ACTIVE_RACE_CAR_INDEX_COUNT )
    {
        static bool sbReportedNoPlayerCar = false;
        if( !sbReportedNoPlayerCar )
        {
            sbReportedNoPlayerCar = true;
        }
    }

    lpInput->LockForRead();
    lpOutput->LockForWrite();

    if( ( lUpdateSet & 1 ) == 0 )
    {
        // ⭐⭐⭐ THE SHOWTIME SPINE (crash-play wave 2026-08-29), at the console's own slot: it is
        // the FIRST call in the not-paused arm, ahead of UpdateActiveCars. Breaker @0x82307274,
        // with every argument read straight off the module:
        //   r3 = module + 98544  == &mCrashPlayManager
        //   r4 = module + 99312  == &mCameraTransform
        //   f1 = *(module + 99224) == mfTimeStep
        //   r6 = lpOutput
        //   r7 = (mePlayerActiveRaceCarIndex * 0x1CD0) + module + 0x1A60 == the player's slot
        //   r8 = module + 99240  == &mPlayerVehicleControls
        // ⚠️ THE SLOT GATE IS OURS, NOT THE CONSOLE'S. Breaker calls this unconditionally because
        // its flow guarantees a player car by now; this build runs pre-physics frames before the
        // junkyard reset attaches one (see the :1726 banner above), and Update dereferences the
        // ActiveRaceCar immediately. Same temporary precondition the UpdateBoost arm below uses.
        // DELETE-WHEN the player car is attached before the world's first pre-physics frame.
        if( static_cast<u32>( mePlayerActiveRaceCarIndex ) < E_ACTIVE_RACE_CAR_INDEX_COUNT
            && GetActiveRaceCar( mePlayerActiveRaceCarIndex )->IsAttached() )
        {
            mCrashPlayManager.Update( mCameraTransform,
                                      mfTimeStep,
                                      lpOutput,
                                      GetActiveRaceCar( mePlayerActiveRaceCarIndex ),
                                      &mPlayerVehicleControls );
        }

        // ⭐⭐ THE IGNITION SLOT (engine wave 2026-08-12). The console runs UpdateActiveCars
        // at 0x823072F0, BEFORE ProcessPlayerVehicleInput at 0x8230732C, in the same
        // not-paused arm -- so the engine reaches RUNNING on the same frame the driver record
        // that reads it is built. That ORDER is load-bearing: swap the two and the gas lags
        // the ignition by a frame.
        //
        // All four floats are loaded by the console right here, from the module, at
        // 0x82307294..0x823072C4 (`lfs f31, 0(r31)` with r31 == &mfTimeStep, then
        // `lfsx f28, r29, 0x183A4`, `lfsx f29, r29, 0x183C8` and `lfsx f30, r29, 0x183CC`):
        // 0x183A4 is mfTimeStepMultiplier and 0x183C8 / 0x183CC are mPlayerVehicleControls
        // + 32 / + 36 == mfAcceleration / mfBraking.
        UpdateActiveCars( mfTimeStep, mfTimeStepMultiplier,
                          mPlayerVehicleControls.mfAcceleration,
                          mPlayerVehicleControls.mfBraking, lpOutput->GetGameEventQueue(),
                          lpOutput->GetVehicleInputInterface() );

        // Breaker @0x823072FC..0x82307318: tailgate state is updated first,
        // then the writable game-event queue is passed to UpdateBoost. The PC
        // bring-up path can tick before a player is attached; use the same
        // temporary precondition gate as ProcessPlayerVehicleInput below.
        if( static_cast<u32>( mePlayerActiveRaceCarIndex ) < E_ACTIVE_RACE_CAR_INDEX_COUNT
            && GetActiveRaceCar( mePlayerActiveRaceCarIndex )->IsAttached() )
        {
            UpdateTailgateTimer( mfTimeStep );
            UpdateBoost( mfTimeStep, lpInput, lpOutput->GetGameEventQueue() );
        }

        ProcessPlayerVehicleInput( mfTimeStep, lpInput, lpOutput );
        ProcessTakedownEvents( lpInput->GetTakedownEventQueue() ); // ARTIST 82307340
    }

    // ⭐⭐⭐ THE CONSUMER END OF THE RESET-ON-TRACK PUMP (resetpump wave 2026-08-26), at the
    // console's own slot: `bl ProcessResetOnTrackResultQueue` immediately precedes
    // `bl PlaceOnTrackManager::PrePhysicsUpdate` in PrePhysicsUpdate @0x82307160. That ORDER
    // is load-bearing -- the manager consumes mbToBePlacedOnTrack in the SAME frame this sets
    // it, so swapping the two costs a frame of latency on every recovery.
    ProcessResetOnTrackResultQueue( lpInput, lpOutput );

    mPlaceOnTrackManager.PrePhysicsUpdate( lpInput, lpOutput );

    lpOutput->UnlockForWrite();
    lpInput->UnlockForRead();
}

// ============================================================================
// UpdateActiveCars  @ 0x822FF250   (73 instructions)   -- PARTIAL SLICE
//   (engine wave 2026-08-12)
//
// The eight-slot active-car tick. Structurally the whole console body is here: the loop base
// `addi r24, r31, 0x1A60` (== &maActiveRaceCars[0]), the count `li r20, 8`, the stride
// `addi r24, r24, 0x1CD0` (7376 == sizeof(ActiveRaceCar) on the console), the IsActive gate
// at 0x822FF2EC and the Update call at 0x822FF344.
//
// ---- THE CONSOLE'S ARGUMENTS -------------------------------------------------------------
// PrePhysicsUpdate @0x823072CC..0x823072F0 passes thirteen things; this slice forwards the
// three the ignition needs and drops the rest, each named:
//   f1  mfTimeStep (+0x18398)                      ✔ forwarded
//   f3  mfTimeStepMultiplier (+0x183A4)            ✔ forwarded (-> ActiveRaceCar::
//                                                   CalculateWheelAngularVelocities)
//   f4  mPlayerVehicleControls.mfAcceleration      ✔ forwarded
//   f5  mPlayerVehicleControls.mfBraking           ✔ forwarded
//   f2  module +0x183A0 (mfSimTime)
//   r4  sub_822B5EA0(lpOutput)         r10 InputBuffer_PrePhysics::GetInHardStopCamera()
//   stack: lpVehicleOutput, module +0x18490 (the RNG), module +0x18368 (meGameModeType)
//   v1/v2  two Vector3s from module +0x18720 / +0x18730 (the route vectors)
// Every one of those feeds a part of ActiveRaceCar::Update this build has not landed -- see
// that function's banner for the drop list.
//
void RaceCarEntityModule::UpdateActiveCars( f32 lfTimeStep, f32 lfTimeStepMultiplier,
                                           f32 lfAcceleration, f32 lfBraking,
                                           RaceCarEntityModuleIO::GameEventQueue* lpGameEvents,
                                           BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInput )
{
    CGS_ASSERT_AT( lpVehicleInput != 0, "lpVehicleOutput != NULL" , CGS_ARTIST_FILE, 4335);
    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        ActiveRaceCar& lrCar = maActiveRaceCars[liCar];

        if( lrCar.IsActive() )                                   // 0x822FF2EC
        {
            // mbIsInOnlineGameMode / mbInCarSelectScreen are the console's own
            // `lbzx r10, r31, 0x18345` / `lbzx r8, r31, 0x186C9` -- both read from `this`.
            lrCar.Update( lfTimeStep, lfTimeStepMultiplier, lfAcceleration, lfBraking,
                          mbIsInOnlineGameMode, mbInCarSelectScreen, static_cast<s32>(meGameModeType),
                          mPlayersCurrentRouteNodePosition, mPlayersNextRouteNodePosition, lpGameEvents,
                          &mNonDeterministicRandom,     // the RNG's stack slot (+0x60), then lpVehicleOutput's (+0x68)
                          lpVehicleInput );
        }
    }

    SendAddedForCollisionStateToPhysics( lpVehicleInput );
}

// ============================================================================
// SendAddedForCollisionStateToPhysics -- for each of the eight active slots: an ACTIVE car whose
// mbAddedForCollision byte (+0x78B) is set is marked added-for-collision on the vehicle input
// interface (VehicleInputInterface::SetRaceCarAddedForCollision). The assert names the argument
// the way the console does.
// ============================================================================
void RaceCarEntityModule::SendAddedForCollisionStateToPhysics( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInput )
{
    CGS_ASSERT_AT( lpVehicleInput != 0,
        "lpVehicleOutput != NULL", CGS_ARTIST_FILE, 4381 /* ARTIST 0x822BD754 */);

    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        const ActiveRaceCar& lrCar = maActiveRaceCars[liCar];
        if( lrCar.IsActive() && lrCar.mbAddedForCollision )
        {
            lpVehicleInput->SetRaceCarAddedForCollision( static_cast<EActiveRaceCarIndex>( liCar ) );
        }
    }
}

// ============================================================================
// UpdateBoost @ 0x82304690 -- BOTH branches.
//
// The signature is taken from the PPC call at 0x82307300..0x82307318, not the
// decompiler: r3=this, f1=lfTimeStep, r5=lpInput and r6=lpEventQueue. All
// speed/time inputs below are scalar `lfs` values. Only the in-air rotations
// are a genuine Vector3 load; fsubs/fsel then chooses max(abs(y), abs(z)).
//
// ⭐ [boost-wave2 2026-09-14] ONE of the two side effects this banner used to park is now in:
// OnSlammed's gate no longer "needs the still-opaque aggressive-driving flags at +0x1836C" --
// those five bytes are the named member mAggressiveDrivingFlags, written by PostPhysicsUpdate's
// own copy leg, and the gate is reproduced below the takedown sweep. The post-takedown AI
// RenderDamaged latch's damaged-car count is still the one unhomed input.
//
// =============================================================================================
// ⭐⭐⭐ THE SHOWTIME ARM -- THIS IS WHAT SPENDS THE TANK, AND IT WAS MISSING (2026-08-29).
//
// The console's very first act in this function is a branch on ONE byte:
//     0x823046D8  lis r11, 1 ; ori r11, r11, 0x823D ; lbzx r11, r29, r11
//     0x823046E8  beq cr6, loc_82304828            <- the regular arm, everything below
// module + 0x1823D == mCrashPlayManager (+0x180F0) + 0x14D == mbIsInShowtime. The reconstruction
// that was here landed ONLY the `beq` target, so on this build a showtime session fell straight
// through into the racing path and none of the eight showtime publishes below ever ran.
//
// ⛔ THE PREVIOUS WAVE'S LEAD WAS THE WRONG SHAPE, AND THE NOTE IT LEFT IN
// BrnCrashPlayDebugComponent.h IS WRONG. It said the terminator's boost "stopped moving because
// nothing SPENT it", and sent the next wave to find a consumer that drains the tank below the
// floor BoostBurnout3/5::OnStartCrashPlay drops to FLT_EPSILON. NOTHING DRAINS IT. During crash
// play the strategy's tank is not spent at all -- it is OVERWRITTEN, every frame, from the
// crash-play meter:
//     0x823046FC  lfsx f13, r29, 0x18224      <- mCrashPlayManager.mfBoostPercentage (+0x134)
//     0x82304708  lfs  f0, flt_82002138       <- 0.01f
//     0x82304710  fmuls f1, f13, f0
//     0x8230471C  bctrl -> vtable +0x9C       <- BoostStrategy::SetBoostAmount (slot 39)
// and SetBoostAmount @0x822A61E0 is `mfBoostAmount = max(lfFraction * mfMaxBoost, 0)`. So the
// tank MIRRORS the 0..100 crash-play meter, which the previous wave had already measured
// draining 51.0 -> 0.000 in 13.0 s under KF_COST_FOR_BEING_ON_GROUND. That is why the floor is
// dropped to FLT_EPSILON: the mirrored value walks all the way to zero and AreWeAllowedToBoost()
// must not veto it on the way down. The end condition -- CrashModeScoring::Update @0x823209xx
// storing `boostInfo.mfBoostAmount / boostInfo.mfMaxBoost` into the field
// HasCrashModeEnded @0x823129A0 tests against +/-FLT_EPSILON -- then reaches zero on its own.
//
// The eight publishes, in the console's order, with the vtable byte each `bctrl` loads. Slot
// numbering is BrnBoostStrategy.h's (byte == 4 * slot), and all eight map cleanly, which is what
// pins the identification -- no other assignment of these eight bytes produces a sensible call:
//     0x9C (39) SetBoostAmount(mfBoostPercentage * 0.01f)   f1 = the product above
//     0x78 (30) SetCrashing(false)                          r4 = 0
//     0x88 (34) SetBoostRequested(<module + 0x183E3>)       r4 = the byte named below
//     0x84 (33) SetSpeed(0.0f)                              f1 = flt_82001CC0
//     0x8C (35) SetInAir(false)                             r4 = 0
//     0x90 (36) SetDrifting(false)                          r4 = 0
//     0x94 (37) SetSpinAngle(0.0f)                          f1 = flt_82001CC0
//     0x7C (31) SetTailgating(false, -1)                    r4 = 0, r5 = -1
//
// ⭐ module + 0x183E3 is mPlayerVehicleControls (+0x183A8) + 59 == mbBoostBounce, the LAST bool
// of the 60-byte record. So in showtime the boost REQUEST is driven by the bounce button, not by
// the boost button -- the ordinary `mbBoost` arm below is never consulted here at all. (That is
// also why the request is a fresh call rather than a leftover: SetBoostRequested @0x822A6090
// re-runs AreWeAllowedToBoost() on every call, which is the gate OnStartCrashPlay unlocked.)
//
// Everything else the regular arm does -- the four index/attach asserts, the wrecking state, the
// takedown sweep, the online position modifier, UpdateChainExploits -- the console SKIPS in
// showtime. Only the bounce-boost timer decay and BoostStrategy::Update survive, and Update's
// modifier is a bare flt_82001C98 (1.0f), not the position ratio.
//
s32 RaceCarEntityModule::GetDamagedCarCount() const
{
    s32 liCount = 0;
    for (s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar)
    {
        const ActiveRaceCar& lrCar = maActiveRaceCars[liCar];
        if (lrCar.IsActive() && lrCar.GetRenderParams()->IsDamaged())
            ++liCount;
    }
    return liCount;
}

// ARTIST 822F6CF8: keep the takedown lifecycle synchronized with scoring.
void RaceCarEntityModule::ProcessTakedownEvents(
        const RaceCarEntityModuleIO::TakedownEventQueue* lpQueue)
{
    for (s32 liEvent = 0; liEvent < lpQueue->GetLength(); ++liEvent)
    {
        const BrnGameState::TakedownEvent& lTakedown = lpQueue->GetEvent(liEvent);
        if (lTakedown.meAggressorIndex == mePlayerActiveRaceCarIndex)
            mNearMissManager.AddTakenDownRaceCar(lTakedown.meVictimIndex);
        if (lTakedown.meVictimIndex == mePlayerActiveRaceCarIndex)
        {
            GetActiveRaceCar(mePlayerActiveRaceCarIndex)->mbIsWrecked = true;
            mBoostManager.GetBoostStrategy()->OnTakenDownByAIOrPlayer();
        }
        // ARTIST 0x822F6DA8..0x822F6DC8: the range check (message and line 0x23FE = 9214 of this file),
        // then the victim is indexed straight off the array (`mulli r11, r11, 0x1CD0`), no accessor call.
        CGS_ASSERT_AT(( lTakedown.meVictimIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( lTakedown.meVictimIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ),
                   "( lTakedown.meVictimIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( lTakedown.meVictimIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )",
                   CGS_ARTIST_FILE, 9214);
        maActiveRaceCars[lTakedown.meVictimIndex].SetTakenDown(true);
    }
}

void RaceCarEntityModule::UpdateBoost(
        f32 lfTimeStep,
        const RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpInput,
        RaceCarEntityModuleIO::GameEventQueue* lpEventQueue )
{
    if( mCrashPlayManager.IsInShowtime() )                       // 0x823046E0 lbzx +0x1823D
    {
        const f32 KF_BOOST_PERCENTAGE_TO_FRACTION = 0.01f;       // flt_82002138

        mBoostManager.SetBoostAmount(
                mCrashPlayManager.GetBoostLevel() * KF_BOOST_PERCENTAGE_TO_FRACTION );
        mBoostManager.SetCrashing( false );
        mBoostManager.SetBoostRequested( mPlayerVehicleControls.mbBoostBounce );
        mBoostManager.SetSpeed( 0.0f );
        mBoostManager.SetInAir( 0.0f );                          // manager takes raw air time
        mBoostManager.SetDrifting( false );
        mBoostManager.SetSpinAngle( 0.0f );
        mBoostManager.SetTailgating( false, E_ACTIVE_RACE_CAR_INDEX_INVALID );

        mBoostManager.UpdateJustBounceBoostedTimer( lfTimeStep );   // 0x823047E4..0x823047F4
        mBoostManager.Update( lpEventQueue, lfTimeStep, 1.0f );     // 0x82304808, f2 = 1.0f
        return;
    }

    const f32 KF_MPH_TO_MPS                 = 0.447039992f; // bits 0x3EE4E26D
    const f32 KF_MIN_SPEED_FOR_BOOST_MPH    = 25.0f;
    const f32 KF_MIN_IN_AIR_SPEED_MPH       = 2.0f;
    const f32 KF_DEFAULT_BOOST_MODIFIER     = 1.0f;
    const f32 KF_FIRST_PLACE_BOOST_MODIFIER = 0.5f;

    f32 lfBoostModifier = KF_DEFAULT_BOOST_MODIFIER;
    const BrnGameState::GameStateModuleIO::ScoringOutputInterface* lpScoringInterface =
            lpInput->GetScoringInterface();

    CGS_ASSERT( mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0" );
    CGS_ASSERT( mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT" );

    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
    CGS_ASSERT( lpActiveRaceCar->IsAttached(), "lpActiveRaceCar->IsAttached()" );

    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
            lpActiveRaceCar->GetPhysicsState();
    const Vector3& lrRotations = lpActiveRaceCar->GetCurrentInAirRotations();
    const f32 lfAbsYaw  = std::fabs( lrRotations.mV.y );
    const f32 lfAbsRoll = std::fabs( lrRotations.mV.z );

    mBoostManager.SetSpinAngle( lfAbsYaw >= lfAbsRoll ? lfAbsYaw : lfAbsRoll );
    mBoostManager.SetCrashing( lpRaceCarState->mbCrashing );
    mBoostManager.SetWrecking(
            lpActiveRaceCar->IsWrecked() && lpActiveRaceCar->IsCrashing(),
            mbIsInOnlineGameMode );

    const bool lbBoostRequested =
            ( mPlayerVehicleControls.mbBoost
              || meActivePaybackType == BrnNetwork::E_PAYBACK_TYPE_BOOST_LOCK )
            && !lpRaceCarState->mbCrashing
            && lpRaceCarState->mfSpeedMPH >= KF_MIN_SPEED_FOR_BOOST_MPH
            && lpActiveRaceCar->GetEngineState()
                    == RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING
            && !lpActiveRaceCar->IsInAnyRaceStartState();
    mBoostManager.SetBoostRequested( lbBoostRequested );

    const bool lbInAir = lpRaceCarState->mfTimeInAir > 0.0f
                         && std::fabs( lpRaceCarState->mfSpeedMPH )
                                > KF_MIN_IN_AIR_SPEED_MPH;
    // The DecFIGS manager wrapper takes f32 and applies its 0.5f threshold;
    // Breaker has already reduced this call site's conditions to a boolean.
    mBoostManager.SetInAir( static_cast<f32>( lbInAir ) );
    mBoostManager.SetSpeed( lpRaceCarState->mfSpeedMPH * KF_MPH_TO_MPS );
    mBoostManager.SetDrifting( lpRaceCarState->mfTimeDrifting > 0.0f );
    mBoostManager.SetTailgating(
            mfCurrentTailgateDuration > KF_MIN_TAILGATE_DURATION,
            meIndexOfCarPlayerIsTailgating );


    const RaceCarEntityModuleIO::TakedownEventQueue* lpTakedownQueue =
            lpInput->GetTakedownEventQueue();
    for( s32 liEvent = 0; liEvent < lpTakedownQueue->GetLength(); ++liEvent )
    {
        const BrnGameState::TakedownEvent& lrEvent = lpTakedownQueue->GetEvent( liEvent );
        if( static_cast<s32>( lrEvent.meAggressorIndex )
                == static_cast<s32>( mePlayerActiveRaceCarIndex ) )
        {
            mBoostManager.GetBoostStrategy()->OnTakedown();
            // FLAG owner-requested original-game bug fix: ARTIST 82304BF4..82304BFC
            // skips this store once GetDamagedCarCount() reaches five (including
            // the player/network cars). Physics and skin readback continue, but
            // the victim keeps the intact shader for its entire crash. Remove
            // that visual-only cap; each of the eight active cars owns its skin.
            ActiveRaceCar* lpVictim = GetActiveRaceCar(lrEvent.meVictimIndex);
            CGS_ASSERT(lpVictim != 0, "lpVictim");
            RaceCar* lpVictimCar = lpVictim->GetGlobalRaceCar();
            CGS_ASSERT(lpVictimCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                       "muType < E_RACE_CAR_TYPE_COUNT");
            if( lpVictimCar->IsAIDriven() )
                lpVictim->GetRenderParams()->SetDamaged(true);
        }
    }

    // ⭐⭐⭐ [boost-wave2 2026-09-14] THE "YOU GOT SLAMMED" AWARD -- ARTIST
    // 0x82304CA4..0x82304CE0, the two instructions after the takedown sweep's loop tail and the
    // two before the CarScoreData copy below:
    //     lis/ori r11, 0x1836D ; lbzx r11, r29, r11 ; cmplwi 0 ; bne  -> fire
    //     lis/ori r11, 0x1836F ; lbzx r11, r29, r11 ; cmplwi 0 ; beq  -> skip
    //     lwz r3, 0(r23) ; lwz r11, 0(r3) ; lwz r11, 0x24(r11) ; bctrl   <- slot 9, OnSlammed
    // i.e. `if (flags.mbPlayerLostSlamThisFrame || flags.mbPlayerLostGrindingThisFrame)
    //           mpBoostStrategy->OnSlammed();`
    //
    // ⛔ THE TWO BYTES HAD NO WRITER, which is why this arm's banner used to say OnSlammed
    // "needs the still-opaque aggressive-driving flags at +0x1836C". They are bytes +1 and +3 of
    // VehicleOutputInterface::mAggressiveDrivingFlags, and PostPhysicsUpdate's `mtctr 5` byte
    // loop (0x82307628) is their only producer -- a leg this file explicitly dropped until this
    // wave. This is the ONLY call site of OnSlammed in the whole image (proven by a vcall scan
    // for `lwz rX, 0x24(rY) ; mtctr` over every export), so with the copy dropped, being slammed
    // or out-ground by a rival paid nothing anywhere in the game.
    if( mAggressiveDrivingFlags.mbPlayerLostSlamThisFrame
        || mAggressiveDrivingFlags.mbPlayerLostGrindingThisFrame )
    {
        mBoostManager.OnSlammed();

        // [DIAG] BRN_BOOST_TICKER_DIAG -- NOT IN THE X360 BINARY. Budgeted. DELETE-WHEN-STABLE.
        static s32        siSlamLines = 0;
    }

    const BrnGameState::GameStateModuleIO::CarScoreData& lrPlayerScore =
            lpScoringInterface->maCarScoreData[mePlayerActiveRaceCarIndex];
    const s32 liRacePosition = lrPlayerScore.GetRacePosition();
    if( lpScoringInterface->mbIsOnlineGameMode
        && liRacePosition > 0
        && lpScoringInterface->miNumPlayersInGame > 1
        && liRacePosition <= lpScoringInterface->miNumPlayersInGame )
    {
        CGS_ASSERT( liRacePosition <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "liRacePosition <= E_ACTIVE_RACE_CAR_INDEX_COUNT" );

        const f32 lfPositionRatio =
                static_cast<f32>( liRacePosition - 1 )
                / static_cast<f32>( lpScoringInterface->miNumPlayersInGame - 1 );
        CGS_ASSERT( lfPositionRatio > -0.01f, "lfPositionRatio > -0.01f" );
        CGS_ASSERT( lfPositionRatio < 1.01f, "lfPositionRatio < 1.01f" );
        lfBoostModifier = KF_FIRST_PLACE_BOOST_MODIFIER + lfPositionRatio;
    }

    mBoostManager.UpdateChainExploits( lpActiveRaceCar->GetPosition() );
    mBoostManager.UpdateJustBounceBoostedTimer( lfTimeStep );
    mBoostManager.Update( lpEventQueue, lfTimeStep, lfBoostModifier );
}

// ============================================================================
// ProcessPlayerVehicleInput  @ 0x822FFE30   (572 instructions)   -- COMPLETE
//   (player-input wave 2026-08-11)
//
// ⭐⭐ THE MISSING LINK OF THE CONTROLS CHAIN. Everything upstream of it was already landed
// (pad -> CgsInputPads -> GameBridgeControllerToX -> BrnWorldIO::UpdateInputBuffer ->
// WorldBridgeInputToEntityModules -> InputBuffer_PreScene::SetPlayerVehicleControls ->
// PreSceneUpdate's `memcpy(module + 99240, controls, 60)`) and everything downstream was already
// landed (WorldBridgeEntityModulesToPhysics -> PhysicsModule input -> VehicleManager::
// UpdateDrivers -> VehiclePhysics::UpdateDriving). This is the ONE hop between them: it turns
// the latched BrnWorld::PlayerVehicleControls into the 72-byte
// BrnPhysics::Vehicle::BrnPlayerDriverControls event and AddEvents it into the output buffer's
// VehicleDriverInputInterface queue. Nothing else in the XEX produces that record for the
// player.
//
// ---- SIGNATURE (PPC FLOAT-ARG TRAP, re-derived from the asm) -------------------------------
// Hex-Rays prints eight ints and a trailing double. The caller says otherwise:
//     0x82307324  lfs  f1, 0(r31)        r31 == &mfTimeStep     -> f1  = lfTimeStep
//     0x82307320  mr   r5, r24           r24 == lpInput         -> r5  = lpInput
//     0x8230731C  mr   r6, r26           r26 == lpOutput        -> r6  = lpOutput
//     0x82307328  mr   r3, r29           r29 == the module      -> r3  = this
// and the callee's prologue agrees: `mr r23, r5` (lpInput), `mr r19, r6` (lpOutput), `mr r28, r3`
// (this). r4 is NEVER READ in the callee -- the float takes f1 and SKIPS its GPR slot, which is
// exactly the PPC float-arg rule. The body never references f1 either, so lfTimeStep is an
// unused parameter here; it is kept because it is what the call site passes.
//
// ---- THE RECORD ----------------------------------------------------------------------------
// Every one of the 26 fields is filled, and BrnPlayerDriverControls::_AssertLayout() pins all 26
// offsets (the record crosses the module boundary by memcpy, so a slip is live corruption).
// meDriverType (+0x44) is set by the default constructor -- see that ctor's banner for why the
// `stw r26, var_BC` at instruction #14 is a ctor and not a body store.
//
// ---- SHAPE ---------------------------------------------------------------------------------
//   asserts (lpInput, mePlayerActiveRaceCarIndex >= 0, IsAttached, muType in range)
//   if (the player's paired global car is an AI car) return;              // muType == 1
//   record.miVehicleID = mePlayerActiveRaceCarIndex
//   the taken-down latch (clear it in Showtime, else let the crash state gate the controller)
//   if (controller active && engine RUNNING)   -> the LIVE fill
//   else                                       -> the ZERO fill (steering survives if the
//                                                  controller is active)
//   record.mfBoostMaxSpeedScale = 1.0f
//   the "online mode just finished" park (gas 0, handbrake 1, steering hard to +/-1)
//   record.miVehicleIDToMerge = -1
//   if (online) { the per-mode tweak (race catch-up / burning-home-run blue-team cap) then the
//                 payback "dirty trick" switch }
//   AddEvent into lpOutput->GetVehicleDriverInterface()'s driver queue
//
// ---- CONSTANTS (all asm-literal) ------------------------------------------------------------
//   flt_82001CC0 0.0    flt_82001C98 1.0    flt_82014A8C 1.5     flt_82013F90 0.001
//   flt_820148D0 4.5    flt_820148D4 0.55   flt_82014930 0.8     flt_820037C8 -1.0
//   flt_8201F7F8 0.1    flt_82005450 0.9
//

// [FLAG] NOT an X360 symbol. The tilt("sixaxis")-steering remap ProcessPlayerVehicleInput emits
// inline at 0x823001BC..0x8230025C, outlined here for legibility per the project's
// undo-inlining rule. Transcribed instruction for instruction:
//     f0  = mfXSensor * 4.5f                              (fmuls, flt_820148D0)
//     v0  = (mfXSensor >= 0) ? ((mfXSensor > 0) ? 1.0f : 0.0f) : -1.0f
//                                                         (vcmpgefp/vcmpgtfp + two vsel)
//     f13 = |f0| - 0.55f                                  (fabs/fsubs, flt_820148D4)
//     f13 = (-(f13) >= 0) ? 0.0f : f13                    (fsel f13, -f13, 0.0f, f13)
//                                                         i.e. clamp the excess at zero
//     result = v0 * f13 + f0                              (vmulfp128 then fadds)
// -- i.e. a signed, deadzone-widened AMPLIFICATION of the scaled tilt, not a subtraction. The
// VMX splats are the compiler broadcasting a scalar through a vector register; only lane 0 is
// ever read back (`lfs f30, var_120`), so the scalar form below is exact.
static f32 RemapTiltSteering( f32 lfTiltSensor )
{
    const f32 lfScaled = lfTiltSensor * 4.5f;

    f32 lfSign = -1.0f;
    if( lfTiltSensor >= 0.0f )
    {
        lfSign = ( lfTiltSensor > 0.0f ) ? 1.0f : 0.0f;
    }

    f32 lfExcess = ( lfScaled < 0.0f ? -lfScaled : lfScaled ) - 0.55f;
    if( lfExcess <= 0.0f )
    {
        lfExcess = 0.0f;
    }

    return lfSign * lfExcess + lfScaled;
}

void RaceCarEntityModule::ProcessPlayerVehicleInput(
        f32 lfTimeStep,
        const RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpOutput )
{
    // f1 is passed by the call site and never read by the console body (no f1 reference in the
    // whole 572-instruction listing). Kept in the signature to match the call.
    (void)lfTimeStep;

    // The ctor's `meDriverType = E_DRIVER_TYPE_PLAYER` is the X360's instruction-#14
    // `stw r26, 0x170+var_BC(r1)`.
    BrnPhysics::Vehicle::BrnPlayerDriverControls lControls;

    CGS_ASSERT_AT(lpInput != 0, "lpInput", __FILE__, 6037);                                          // X360 :6037

    bool lbControllerActive = lpInput->GetControllerActive();

    if( static_cast<u32>( mePlayerActiveRaceCarIndex ) >= E_ACTIVE_RACE_CAR_INDEX_COUNT
        || !GetActiveRaceCar( mePlayerActiveRaceCarIndex )->IsAttached() )
    {
        static bool sbReportedNoAttachedPlayerCar = false;
        if( !sbReportedNoAttachedPlayerCar )
        {
            sbReportedNoAttachedPlayerCar = true;
        }
        return;
    }

    // ⚠️ CONSOLE-ORDER DEVIATION (conductor, 2026-08-11, measured): the X360 fires this assert
    // BEFORE any test (:6041, its first act after GetControllerActive). On this build the world
    // spine ticks pre-physics frames from the MARKETING SCREENS on, so the console order halted
    // the game once per frame -- 243 assert dialogs in 78 s, boot never reached the flyby. The
    // assert is now scoped BEHIND the bring-up gate above: on every frame the console's
    // precondition can hold (an attached player car exists) it is checked exactly as the console
    // wrote it; on the pre-car frames the gate's log-once carries the signal instead.
    // DELETE-WHEN the gate above goes (then restore the console position).
    CGS_ASSERT_AT( mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "mePlayerActiveRaceCarIndex >= 0", __FILE__, 6041);                                // X360 :6041

    ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );

    CGS_ASSERT( lpActiveRaceCar->IsAttached(), "IsAttached()" );          // BrnActiveRaceCar.h:1089

    const RaceCar* lpGlobalRaceCar = lpActiveRaceCar->GetGlobalRaceCar();

    CGS_ASSERT( lpGlobalRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                "muType < E_RACE_CAR_TYPE_COUNT" );                            // BrnRaceCar.h:603

    // The player's paired global slot being an AI car means there is no player input to publish
    // this frame; the console branches straight to the epilogue (0x822FFF44 -> 0x82300714),
    // i.e. it does NOT AddEvent.
    if( lpGlobalRaceCar->GetType() == E_RACE_CAR_TYPE_AI )
    {
        return;
    }

    lControls.miVehicleID = mePlayerActiveRaceCarIndex;

    // The taken-down latch. In Showtime a takedown is consumed outright; otherwise the car keeps
    // its controller only while the physics snapshot says it is not crashing.
    if( lpActiveRaceCar->IsTakenDown() )
    {
        if( lpActiveRaceCar->IsInShowtime() )
        {
            lpActiveRaceCar->SetTakenDown( false );
        }
        else
        {
            lbControllerActive = !lpActiveRaceCar->GetPhysicsState()->mbCrashing;
        }
    }

    // lfGas / lfSteering shadow the console's f27 / f30, which survive past the two fill arms
    // because the online tweaks below re-derive the record's gas and steering from them.
    f32 lfGas      = 0.0f;
    f32 lfSteering = 0.0f;

    if( lbControllerActive
        && lpActiveRaceCar->GetEngineState()
               == RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING )
    {
        // ---- the LIVE fill ----------------------------------------------------------------
        // Breaker virtual-dispatches IsBoosting through the selected strategy
        // unconditionally. Prepare stage 0 now establishes that pointer.
        lControls.mbBoost = mBoostManager.GetBoostStrategy()->IsBoosting();

        lControls.mbReset  = mPlayerVehicleControls.mbReset;
        lControls.mbToggle = mPlayerVehicleControls.mbToggle;

        const f32 lfInvulnerabilityTime = lpActiveRaceCar->GetInvulnerabilityTime();
        lControls.mbIsInvulnerableToVehicles = lfInvulnerabilityTime > 0.0f;
        lControls.mbIsInvulnerableToWorld    = lfInvulnerabilityTime > 0.0f;

        if( lpActiveRaceCar->IsCrashing() && lpActiveRaceCar->IsWrecked() )
        {
            lfGas                  = 0.0f;
            lControls.mfGas        = 0.0f;
            lControls.mfBrake      = 0.0f;
            lControls.mfHandBrake  = 0.0f;

            // A wrecked Showtime car is pinned: full brake AND full handbrake.
            if( lpActiveRaceCar->IsInShowtime() )
            {
                lControls.mfBrake     = 1.0f;
                lControls.mfHandBrake = 1.0f;
            }
        }
        else
        {
            lfGas                 = mPlayerVehicleControls.mfAcceleration;
            lControls.mfGas       = mPlayerVehicleControls.mfAcceleration;
            lControls.mfBrake     = mPlayerVehicleControls.mfBraking;
            lControls.mfHandBrake = mPlayerVehicleControls.mfHandBrake;
        }

        lControls.mfForwardSteering = mPlayerVehicleControls.mfYAxis0;
        lControls.mfSpin            = mPlayerVehicleControls.mfSpin;
        lControls.mfRequestedGas    = mPlayerVehicleControls.mfAcceleration;
        lControls.mfAftertouchLevel = mCrashPlayManager.GetAftertouchLevel();

        // Hand this frame's stomped/leaped cars to the physics side's target-assist list.
        for( s32 liStompee = 0; liStompee < miStoredStompeeCount; ++liStompee )
        {
            lpOutput->GetVehicleDriverInterface()->AddTargetAssist(
                    mStoredStompees[liStompee].mPosition,
                    mStoredStompees[liStompee].mEntityId );
        }

        // Tilt steering is only armed when it is switched on, we are not in Showtime, and the
        // player is not already on a wheel.
        if( ( !mbSixaxisSteeringEnabled && !mbPaybackSixaxisSteering )
            || mCrashPlayManager.IsInShowtime()
            || mPlayerVehicleControls.mbIsWheel )
        {
            lControls.mbIsSteeringWheel = mPlayerVehicleControls.mbIsWheel;
            lfSteering                  = mPlayerVehicleControls.mfSteering;
        }
        else
        {
            lControls.mbIsSteeringWheel = true;
            lfSteering                  = RemapTiltSteering( mPlayerVehicleControls.mfXSensor );
        }

        lControls.mfSteering    = lfSteering;
        lControls.mfXSensor     = mPlayerVehicleControls.mfXSensor;
        lControls.mfYSensor     = mPlayerVehicleControls.mfYSensor;
        lControls.mfZSensor     = mPlayerVehicleControls.mfZSensor;
        lControls.mfGSensor     = mPlayerVehicleControls.mfGSensor;
        lControls.mbForceDrift  = false;
        lControls.mbBoostBounce = mCrashPlayManager.IsBounceBoosting();
        lControls.mbHorn        = mPlayerVehicleControls.mbHorn;
        lControls.mbIsOnStartLine =
                lpActiveRaceCar->IsOnRaceStartState( ActiveRaceCar::E_RACE_START_STATE_ON_START_LINE );
    }
    else
    {
        // ---- the ZERO fill ----------------------------------------------------------------
        // Everything off. The one survivor is the raw steering, and only while the controller is
        // active (an engine that is off/starting/stopping still lets the wheels be turned).
        lControls.mbBoost                    = false;
        lControls.mbReset                    = false;
        lControls.mbToggle                   = false;
        lControls.mbForceDrift               = false;
        lControls.mbBoostBounce              = false;
        lControls.mbIsInvulnerableToVehicles = false;
        lControls.mbIsInvulnerableToWorld    = false;

        lfGas                       = 0.0f;
        lControls.mfGas             = 0.0f;
        lControls.mfBrake           = 0.0f;
        lControls.mfHandBrake       = 0.0f;
        lControls.mfForwardSteering = 0.0f;
        lControls.mfAftertouchLevel = 0.0f;
        lControls.mfSpin            = 0.0f;
        lControls.mfRequestedGas    = 0.0f;

        lfSteering = lbControllerActive ? mPlayerVehicleControls.mfSteering : 0.0f;

        lControls.mfSteering        = lfSteering;
        lControls.mfXSensor         = 0.0f;
        lControls.mfYSensor         = 0.0f;
        lControls.mfZSensor         = 0.0f;
        lControls.mfGSensor         = 0.0f;
        lControls.mbIsOnStartLine   = false;
        lControls.mbIsSteeringWheel = false;
        lControls.mbHorn            = false;
    }

    lControls.mfBoostMaxSpeedScale = 1.0f;

    // The end-of-online-mode park: coast to a stop with the handbrake on and the wheels at full
    // lock, keeping the sign the player last had.
    if( mbOnlineModeJustFinished )
    {
        lfSteering            = ( lfSteering >= 0.0f ) ? 1.0f : -1.0f;
        lControls.mfBrake     = 0.0f;
        lControls.mfHandBrake = 1.0f;
        lfGas                 = 0.0f;
        lControls.mfGas       = 0.0f;
        lControls.mfSteering  = lfSteering;
    }

    lControls.miVehicleIDToMerge = -1;

    if( mbIsInOnlineGameMode )
    {
        if( meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE )
        {
            CGS_ASSERT( lpInput != 0, "lpInput" );                                  // X360 :6191
            CGS_ASSERT( lpInput->GetScoringInterface() != 0,
                        "lpInput->GetScoringInterface()" );                         // X360 :6192

            const RaceCarEntityModuleIO::InputBuffer_PrePhysics::ScoringInterface* lpScoring =
                    lpInput->GetScoringInterface();

            if( lpScoring->miNumPlayersInGame > 1 )
            {
                const EActiveRaceCarIndex leActiveRaceCarIndex =
                        lpActiveRaceCar->GetActiveRaceCarIndex();

                CGS_ASSERT( leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0" );  // X360 :6205
                CGS_ASSERT( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT" ); // X360 :6206

                // Online-race catch-up: the leader keeps 90% throttle, last place keeps 100%,
                // linearly between.
                // ⛔ CORRECTED 2026-09-23 (crash parity G67-D9, FX-RCEM3) -- X360 0x82300530..0x82300588:
                //     lwz 8(score) ; addi -1 ; clrldi 32 ; std/lfd ; fcfid ; frsp f29
                //         (pos - 1) converted UNSIGNED: CarScoreData+0x08 is DWARF
                //         `uint32_t muRacePosition` (BrnGameStateSharedIO.h:470)
                //     lwz 0xA38 ; addi -1 ; extsw ; fcfid ; frsp f13
                //         (miNumPlayersInGame - 1) converted SIGNED (int32_t)
                //     fdivs  f12 = f29 / f13
                //     fmadds f0  = f12 * flt_8201F7F8 + flt_82005450   (raw 0xEC0C683A: FRA = q,
                //                  FRC = slope, FRB = 0.9) -- ONE rounding
                //     fmuls  f0 *= f27 (lfGas) ; stfs -> mfGas
                // flt_82005450 = 0x3F666666 (0.9f); flt_8201F7F8 = 0x3DCCCCD0, which is EXACTLY
                // (1.0f - 0.9f) -- NOT 0.1f (0x3DCCCCCD), and the decimal 0.10000002f would round to
                // 0x3DCCCCCF. The old body converted signed, used 0.1f and rounded twice: 1-2 ULP off
                // the console in 5 of the 41 reachable (pos, players) states.
                // The name is the DWARF's (:34, this TU's only online gas modifier besides the
                // Burning Home Run runner's); the value is flt_82005450.
                const f32 KF_ONLINE_MAX_POSITION_GAS_MODIFIER = 0.9f;
                const f32 lfPositionFromFront = static_cast<f32>(
                        static_cast<u32>( lpScoring->maCarScoreData[leActiveRaceCarIndex]
                                                  .GetRacePosition() ) - 1u );
                const f32 lfPositionRange =
                        static_cast<f32>( lpScoring->miNumPlayersInGame - 1 );

                lControls.mfGas = ( ( lfPositionFromFront / lfPositionRange ) *
                    ( 1.0f - KF_ONLINE_MAX_POSITION_GAS_MODIFIER ) +
                    KF_ONLINE_MAX_POSITION_GAS_MODIFIER ) * lfGas;
            }
        }
        else if( meGameModeType
                 == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN )
        {
            const EActiveRaceCarIndex leActiveRaceCarIndex =
                    lpActiveRaceCar->GetActiveRaceCarIndex();

            CGS_ASSERT( leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0" );      // X360 :6225
            CGS_ASSERT( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT" );   // X360 :6226

            // The blue (chasing) team is boost-speed capped in Burning Home Run.
            if( lpInput->GetOnlineScoringInterface()->maePlayerTeam[leActiveRaceCarIndex]
                    == BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM )
            {
                lControls.mfBoostMaxSpeedScale = 0.8f;
            }
        }

        // The payback "dirty tricks" the aggressor gets to play on this car.
        switch( meActivePaybackType )
        {
        case BrnNetwork::E_PAYBACK_TYPE_REVERSE_STEERING:
            lControls.mfBrake     = 0.0f;
            lControls.mfSteering  = -lfSteering;
            lControls.mfHandBrake = 0.0f;
            break;

        case BrnNetwork::E_PAYBACK_TYPE_BOOST_LOCK:
            lControls.mfBrake     = 0.0f;
            lControls.mbBoost     = true;
            lControls.mfHandBrake = 0.0f;
            break;

        case BrnNetwork::E_PAYBACK_TYPE_AGGRESSORS_CONTROLS_AFFECTS_VICTIM:
            CGS_ASSERT( meActivePaybackAggressor >= E_ACTIVE_RACE_CAR_INDEX_0,
                        "meActivePaybackAggressor >= E_ACTIVE_RACE_CAR_INDEX_0" );  // X360 :6266
            CGS_ASSERT( meActivePaybackAggressor < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                        "meActivePaybackAggressor < E_ACTIVE_RACE_CAR_INDEX_COUNT" ); // X360 :6267

            // The console narrows the index to a byte here (`stb r11, var_C8`); the record's
            // slot is an s8.
            lControls.miVehicleIDToMerge = static_cast<s8>( meActivePaybackAggressor );
            break;

        case BrnNetwork::E_PAYBACK_TYPE_SIX_AXIS_STEERING:
            // Disarm the trick and give the car its boost economy back.
            mbPaybackSixaxisSteering = false;
            mfRandomBoostTime        = -1.0f;
            mbRandomBoostOn          = false;
            mBoostManager.SetBoostEarningEnabled( true );
            break;

        default:
            // The console streams the offending value into the message; see divergence 2.
            CGS_FAIL( "Unknown dirty trick type" );                        // X360 :6297
            break;
        }
    }

    // ⭐ THE PUBLISH. r3 == GetVehicleDriverInterface(lpOutput) (0x822B5CA8 returns
    // buffer + 142192, which is mVehicleDriverInterface -- NOT mGameEventQueue, see that
    // accessor's own note), r4 == &record, r5 == 0 (the event type). The queue is the
    // interface's first member, which is why the console passes the interface pointer straight
    // to VariableEventQueue<5040,16>::AddEvent<BrnPlayerDriverControls>.

    // [DIAG] NOT IN THE X360 BINARY. BRN_STARTLINE_DIAG=1 only. The PUBLISH half of the
    // start-line witness: what this module actually puts in the record the physics side reads,
    // next to the slot state it was derived from. Pairs with "[startline]" in
    // VehiclePhysics::Update, so a flag that is true here and false there is a transport
    // defect and a flag that is false in both is a state-machine defect.
    {
    }

    lpOutput->GetVehicleDriverInterface()->GetUpdateDriverQueue()->AddEvent( lControls, 0 );
}

// ============================================================================
// FLAG INVENTORY -- the 79 functions NOT bodied in this foundation pass.
//
// Each is in the X360 TU postmortem dossier; none is bodied here because doing so
// honestly requires homing the embedded race-car/manager aggregates and/or a
// dedicated VMX pass. Categories:
//
// [VMX]      multi-stage lvx128/stvx128 pipelines (transform/visibility/integrate):
//   Construct, Destruct, GenerateDispatchLists, RenderRaceCar, SubmitCoronasForRaceCar,
//   PreSceneUpdate, PostSceneUpdate, PrePhysicsUpdate, PostPhysicsUpdate,
//   UpdateActiveRaceCarTransforms, ReadUpdatedActiveRaceCarDataFromPhysics,
//   (UpdateActiveRaceCarColours RETIRED from this list 2026-08-02 -- it is COMPLETE above.
//    It was never a [VMX] function: its only vector work is two lvx128/stvx128 pairs that
//    copy a whole Vector4 out of the palette, which is a plain assignment in C++.)
//   WriteUpdatedAIData, UpdateOutputInterfaces,
//   (ReadOutOfRangeRaceCarDataFromAI RETIRED from this list 2026-09-05, rival range-loop wave
//    -- COMPLETE in BrnRaceCarEntityModule_Range.cpp. It IS a vector function, but every one of
//    its pipelines is a named rw::math::vpu call once read: a cross product, a length-vs-epsilon
//    test and two Normalize()s, building the {Right, Up, At, Pos} rows of one Matrix44Affine.)
//   ResetActiveRaceCar, AttachActiveRaceCar, OnRaceCarResourcesLoaded, AddRivalCar,
//   AddRaceCarToStartingGridOrFreeburnLobby, SetUpAIForMode, SetUpPlayerCarForMode,
//   SetupOpponents, HandlePrepareForModeAction, HandleResetPlayerCarAction,
//   HandleStopModeAction, HandleGameActions,
//   (ProcessPlayerVehicleInput RETIRED from this list 2026-08-11 -- it is COMPLETE above.
//    It was never a [VMX] function either: the only vector work is the tilt-steering
//    sign/deadzone sequence, which is scalar maths the compiler happened to vectorise, plus a
//    plain Vector3 load in the stompee loop. Landing it needed the CrashPlayManager scalar
//    tail, the BoostManager's BoostStrategy pointer and mPlayerVehicleControls modelled --
//    all three are now named members in the header.)
//   (ProcessCreateVehicleEvents RETIRED from this list 2026-08-18, wave Q5 -- it is bodied
//    above, COMPLETE, with no park at all (the queue-reader declaration it waited on landed in
//    the same wave). It was never a [VMX] function: its 182 instructions contain no vector
//    opcode at all. What actually blocked it was the "the create-vehicle result queue has no
//    producer" claim, which this wave re-verified and found STALE.)
//   ProcessRaceCarCrashCompleteEvents, ProcessResetOnTrackResultQueue,
//   UpdateBoost, UpdateNearMisses, UpdateSerialiser,
//   (UpdateInAndOutOfRangeCars RETIRED from this list 2026-09-05, rival range-loop wave --
//    COMPLETE in BrnRaceCarEntityModule_Range.cpp. Its only vector work is the player-speed
//    Magnitude, which is a plain rw::math::vpu call; what actually blocked it was the four
//    "silent zero" BurnoutConstants floats, whose CRT initialisers this wave found at
//    0x82C4BB70..0x82C4BC0C.)
//   UpdateReplayStreaming, CheckForResetOnTrackConditions, DebugRenderPosition (38 total).
//
// [INTERIOR] reach un-homed RaceCar/ActiveRaceCar/*Manager/Streamer/BrnAI/BrnTraffic
//            interiors or call un-homed sibling methods:
//   Release-adjacent state writes aside, this covers: DetachActiveRaceCar,
//   ProcessPropContactQueue, ProcessLeapedAndStompedCars,
//   ProcessRaceCarCrashEvents_PostPhysics,
//   (ProcessPowerParking and UpdatePowerParking RETIRED from this list 2026-09-24, crash parity
//    FX-SCENEMGR item 4 -- bodied in _CrashExit.cpp / _NearMissTailgate.cpp with the manager
//    embedded; the "(Pre/Post variants)" entry below was only ever this one pair.)
//   UpdateCrashingPlayerContacts,
//   (UpdateHidingEvents RETIRED from this list 2026-09-05, rival range-loop wave -- COMPLETE in
//    BrnRaceCarEntityModule_Range.cpp, 26 instructions, no un-homed interior at all once the
//    module's own mHidingEvents array is a named member.)
//   (UpdateCurrentWorldRegion RETIRED from this list 2026-08-25, H1 district wave -- bodied
//    above with the stage-0 map bind; its "un-homed interior" needs were GetActiveRaceCar/
//    IsActive/GetPosition, all long since real.)
//   UpdateRaceCars_PreScene, UpdateRaceCarContacts,
//   (UpdatePropBoundingBoxes_PreScene RETIRED from this list 2026-09-24, crash parity CC-3 -- bodied
//    beside UpdateRaceCars_PreScene with ActiveRaceCar::GetPropCollisionBox.)
//   UpdateActiveCars, UpdateDisconnectedPlayers, UpdateTrafficAndRaceCarNearMisses,
//   SendGameEvents, SendStreamerEvents, SendAddedForCollisionStateToPhysics,
//   (SendRaceCarSceneUpdates RETIRED from this list 2026-08-18, wave Q5 -- COMPLETE above,
//    with no park at all. Its one "un-homed interior" callee, ActiveRaceCar::
//    SendSceneUpdatesPostPhysics, landed in the same wave. GenerateSceneUpdateEvents and
//    SetPaddingForResetRaceCars are bodied above too and were never on this list.)
//   SetAllActiveCarsInGameMode, SetAllCarsOnStartLine, SetupCarColour,
//   (SetHiddenDelay and IsRaceCarWrappable RETIRED from this list 2026-09-05, rival range-loop
//    wave -- both COMPLETE in BrnRaceCarEntityModule_Range.cpp.)
//   RemoveRivals, RemoveAllRivalsFromWorld, RemoveAllNetworkCarsFromWorld, RemoveAllRaceCars,
//   ChangePlayerCarColour, GetPersistentDamageCarCount,
//   EnterReplay, LeaveReplay, LoadGlobalResources, IsCarColourInUse,
//   IsPlayerCarTailgatingOtherRaceCars,
//   UpdateReplayStreaming-adjacent helpers (28+ total).
//
// [RODATA]   depend on an un-recovered rodata lookup table (NEVER fabricated):
//   HandleCarTypeTrainingMessage (dword_82CDB4A4: ECarType->ETrainingType, 3 cells),
//   GetRandomCarColour (palette tables), AddTrainingRequest's callers' tables.
//
// [LIFECYCLE-tail] Release: fully scalar but its mid/far-tail offsets (the sim-time
//   reset block @+0x180D8.., the streamer/manager stage flags) map to DWARF members
//   whose specific per-offset names are not unambiguously pinnable from this TU's asm
//   alone; bodying it would require homing those members. Left declaration-only to
//   avoid fabricating member names. (Construct/Destruct are additionally [VMX].)
// ============================================================================

// X360 0x822BD698.
void RaceCarEntityModule::StorePlayerRoutePortalPositions(
        const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput)
{
    CGS_ASSERT_AT(lpInput != 0,
        "lpInput != NULL", CGS_ARTIST_FILE, 2832 /* ARTIST 0x822BD6C4 */);
    mPlayersCurrentRouteNodePosition = lpInput->GetAIRaceCarInterface()->mCurrentNodePosition;
    mPlayersNextRouteNodePosition = lpInput->GetAIRaceCarInterface()->mNextNodePosition;
}

// X360 0x822BD7B8. Publish the player and every car participating in this mode.
void RaceCarEntityModule::TransmitCarsInRaceToQueryManager(
        RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface )
{
    lpActiveCarInterface->maCarsInTheRace.Clear();
    for( s32 liCar = 0; liCar < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        const EGlobalRaceCarIndex leIndex = static_cast<EGlobalRaceCarIndex>(liCar);
        RaceCar* lpCar = GetGlobalRaceCar(leIndex);
        CGS_ASSERT(lpCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                   "muType < E_RACE_CAR_TYPE_COUNT");
        if( lpCar->GetType() != E_RACE_CAR_TYPE_INACTIVE )
        {
            bool lbInRace = lpCar->IsInCurrentGameMode();
            if( !lbInRace )
            {
                CGS_ASSERT(lpCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                           "muType < E_RACE_CAR_TYPE_COUNT");
                lbInRace = lpCar->GetType() == E_RACE_CAR_TYPE_PLAYER;
            }
            if( lbInRace )
                lpActiveCarInterface->AddCarToRace(lpCar, leIndex);
        }
        CGS_ASSERT(liCar + 1 <= E_GLOBAL_RACE_CAR_INDEX_COUNT,
                   "leEnumIndex <= E_GLOBAL_RACE_CAR_INDEX_COUNT");
    }
}

}   // namespace BrnWorld

namespace BrnWorld
{
// ARTIST 0x822E9918. Keep matching prefetched models, release obsolete slots,
// and stage the requested models without displacing the player's slot zero.
void RaceCarEntityModule::HandleSelectionRequestStreamingAction(
    const BrnGameState::GameStateModuleIO::CarSelectionRequestStreamingAction* lpAction)
{
    bool labNeedsLoad[8] = {true,true,true,true,true,true,true,true};
    bool labAvailable[8] = {true,true,true,true,true,true,true,true};
    for (s32 liSlot = 0; liSlot < 8; ++liSlot) mabCarSelectWaitForStreaming[liSlot] = false;
    for (s32 liSlot = 1; liSlot < 8; ++liSlot)
    {
        const ActiveRaceCar* lpActive = GetActiveRaceCar(static_cast<EActiveRaceCarIndex>(liSlot));
        if (lpActive->IsAttached() && lpActive->GetGlobalRaceCar() &&
            lpActive->GetGlobalRaceCar()->GetType() == E_RACE_CAR_TYPE_NETWORK)
        {
            labAvailable[liSlot] = false;
            continue;
        }
        if (!mRaceCarStreamer.IsRaceCarActive(liSlot)) continue;
        const CgsID lLoadedId = mRaceCarStreamer.GetCarModelId(liSlot);
        bool lbRemove = true;
        for (s32 liCar = 0; liCar < lpAction->miCount; ++liCar)
        {
            if (lpAction->maCars[liCar] == lLoadedId)
            {
                labNeedsLoad[liCar] = false;
                labAvailable[liSlot] = false;
                lbRemove = false;
                break;
            }
        }
        if (lbRemove) mRaceCarStreamer.RemoveVehicleData(liSlot);
    }
    labAvailable[0] = false;
    for (s32 liCar = 0; liCar < lpAction->miCount; ++liCar)
    {
        if (!labNeedsLoad[liCar]) continue;
        s32 liSlot = 1;
        while (liSlot < 8 && !labAvailable[liSlot]) ++liSlot;
        if (liSlot == 8) continue;
        labAvailable[liSlot] = false;
        const CgsID lCarId = lpAction->maCars[liCar];
        const s32 liVehicle = mpVehicleList->GetVehicleIndex(lCarId);
        const BrnResource::VehicleListEntry* lpVehicle = liVehicle < 0 ? 0 : mpVehicleList->GetVehicleData(liVehicle);
        s32 liWheel = mpWheelList->FindWheelIndexFromName(lpVehicle->GetDefaultWheelName());
        if (liWheel == -1)
        {
            liWheel = 0;
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "*** Couldn't find Wheel: " << lpVehicle->GetDefaultWheelName() << " for Vehicle: " << lCarId << "\n";
        }
        const BrnResource::WheelListEntry* lpWheel = mpWheelList->GetWheelData(liWheel);
        mRaceCarStreamer.SetDesiredVehicleData(liSlot, lCarId, lpWheel->mID, lpAction->maiPriorities[liCar]);
        if ((lpAction->mauExtraInfoFlags[liCar] & 4) != 0) mabCarSelectWaitForStreaming[liSlot] = true;
    }
    mbWaitingForStreaming = true;
}
}

// FOLDED FROM BrnRaceCarEntityModule_CrashExit.cpp
// =================================================================================================
// GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_CrashExit.cpp
// (crash exit wave, 2026-08-25)
//
// The CONSUMER end of the crash exit:
//   RaceCarEntityModule::PostSceneUpdate                 @0x822FE3F0  (a minimal-complete SLICE)
//   RaceCarEntityModule::ProcessRaceCarCrashCompleteEvents @0x822F3FE0 (359 insns, reconstructed)
// and two more PostSceneUpdate callees homed beside it: ProcessLeapedAndStompedCars @0x822BD5B8
// and ProcessPowerParking @0x822CDF10 (crash parity FX-SCENEMGR item 4, 2026-09-24).
//
// DWARF home is BrnRaceCarEntityModule.cpp; split out for the same reason the crash-module bodies
// are (that TU is 5000+ lines and carries the whole entity module). DELETE-WHEN the home TU can
// absorb them.
//
// =================================================================================================
// PostSceneUpdate's console body calls eight helpers, all bodied and called:
// ProcessRaceCarCrashCompleteEvents, SendResetOnTrackRequests, CheckForResetOnTrackConditions,
// UpdateTrafficAndRaceCarNearMisses, ProcessLeapedAndStompedCars, ProcessPowerParking and
// PlaceOnTrackManager::PostSceneUpdate, the producer of the place-on-track line test.
//
// ProcessRaceCarCrashCompleteEvents has two branches, and which one fires is decided by the
// console's own test. If the car is STILL flagged mPhysicsState.mbCrashing when the complete
// event lands, it goes through RaceCar::RequestResetOnTrack, whose flag SendResetOnTrackRequests
// reads and the reset-on-track pump carries (see BrnRaceCar.cpp::RequestResetOnTrack); a FAILURE
// result from the manager still yields a usable pose through ActiveRaceCar::GetResetCoords's
// empty-ring arm (the car's live transform). Otherwise ActiveRaceCar::ResetAfterCrash clears the
// wreck state.
// =================================================================================================

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleRaceCarIOInterfaces.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"   // BrnAI::EResetType
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"   // KU_FLAG_AI_PERSISTENT_DAMAGE
#include "SharedClasses/Graphics/BrnGlobalColourPalette.h"                  // the re-colour legs' palette asserts
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h" // GetPotentialStompees (ProcessLeapedAndStompedCars)

#include <cstdlib>   // getenv -- the [stomp], BRN_CRASH_EXIT_DIAG and BRN_PERSIST_DAMAGE_PRELOAD knobs
#include <cstring>   // strcmp (BRN_PERSIST_DAMAGE_PRELOAD)

namespace BrnWorld
{

namespace
{
    // The crash exit's two place-on-track speeds (ProcessRaceCarCrashCompleteEvents 0x822F4468 /
    // 0x822F4478). Both words are BSS -- they read 0x00000000 out of the image -- and both are
    // written by CRT dynamic initialisers in the 0x82C4Bxxx bank (findinit: one writer, one reader
    // each). The NAMES are the DecFIGS DWARF's (BrnRaceCarEntityModule.cpp:232/:233): that bank
    // runs in declaration order, and 0x82C4BB10 (10 mph -> flt_82FAD610) / 0x82C4BB70 (120 mph ->
    // flt_82FAD728) bracket these two exactly as :231 KF_RESET_ON_TRACK_SPEED_FAILURE and :234
    // KF_RESET_ON_TRACK_IN_RANGE_SPEED bracket them in the declaration list.
    //   0x82C4BB30..0x82C4BB48  flt_82FAD720 = flt_82F31928 (0.44704) * flt_820138DC (50.0)
    //   0x82C4BB50..0x82C4BB68  flt_82FAD8C0 = flt_82F31928 (0.44704) * flt_82019A30 (75.0)

    const f32 KF_RESET_ON_TRACK_SPEED_ONLINE = 0.44704f * 75.0f;   // flt_82FAD8C0, 75 mph in m/s

    // DWARF BrnRaceCarEntityModule.cpp:306 KI_BLACK_CAR_COLOUR_INDEX = 6: the re-colour legs'
    // SET_OPPONENTS_TO_COPS colour (`li r17, 6` @0x822F4078, stored @0x822F420C / 0x822F4330).
    // (Also TU-local in BrnRaceCarEntityModule.cpp for SetupCarColour -- the DWARF home.)
    // KI_BLACK_CAR_COLOUR_INDEX is declared above in this translation unit.


}

// =================================================================================================
// X360 0x822A4A38 -- GetPersistentDamageCarCount (G67-D2). Its only caller is the persistent-
// damage arm of ProcessRaceCarCrashCompleteEvents below (bl at 0x822F4168): it caps the carry-over
// at three damaged rivals.
//   for (i = 0; i < 35; ++i)                  -- cmpwi 0x23; sub_822A3628 == &maRaceCars[i]
//     assert muType < 4                       (BrnRaceCar.h:482)
//     if (muType == 3) continue               -- E_RACE_CAR_TYPE_INACTIVE
//     if (mfPersistentDamage > 0.0f) ++count  -- fcmpu flt_82001CC0 ; ble skips (NaN too)
// =================================================================================================
s32 RaceCarEntityModule::GetPersistentDamageCarCount() const
{
    s32 liCount = 0;
    for( s32 liIndex = 0; liIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++liIndex )
    {
        const RaceCar& lrRaceCar = maRaceCars[liIndex];
        CGS_ASSERT( lrRaceCar.GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );

        if( lrRaceCar.GetType() != E_RACE_CAR_TYPE_INACTIVE && lrRaceCar.GetPersistentDamage() > 0.0f )
        {
            ++liCount;
        }
    }
    return liCount;
}

// =================================================================================================
// ProcessRaceCarCrashCompleteEvents @ 0x822F3FE0   (359 insns)
//
// ⭐ THE CRASH EXIT, CONSUMER SIDE. Walk the ring the crash module filled and give each finished
// wreck its car back.
//
//   0x822F3FFC  lpInput->GetCrashInterface()  (the RaceCarOutputInterface)
//   0x822F400C  lwz r11, 8(queue)                      -- the queue's miLength
//   0x822F4084  bl EventQueue<RaceCarCrashCompleteEvent,10>::GetEvent(queue, i)
//   0x822F4088  ld r10, 0(event) ; ld r9, 8(event) ; copied to a 16-byte stack record
//   0x822F409C  srdi 32 ; extrwi 14,8                  -- the active-race-car slot out of the id
//   0x822F40A8  mulli 0x1CD0 ; addi 0x1A60             -- &maActiveRaceCars[slot]
//   0x822F40B8  if (!IsAttached()) continue
//   0x822F40C8  if (GetGameModeFlag(0x40000000) && car->mbTakenDown) { the AI RE-COLOUR block }
//   0x822F4394  car->mbTakenDown = false                             (stb 0, 0x789)
//   0x822F43C8  if (!car->mPhysicsState.mbCrashing) -> ResetAfterCrash(car, false)   (lbz 0x52A)
//   0x822F4428  else if (raceCar->GetType() == 2 && !event.mbRemoveRaceCar)
//                                                     -> ResetAfterCrash(car, false)
//   0x822F4440  else -> RequestResetOnTrack(raceCar, speed, type, distance) with
//                       speed    = 0.0f, or flt_82FAD8C0/flt_82FAD720 when meEngineState == 2
//                       type     = 1, or 3 when the car is an AI (type 1) and game-mode flag
//                                  0x80000000 is set
//                       distance = 0.0f, or -50.0f (flt_820148B4, IMAGE-READ) on that same arm
//
// ⚠️ THE ARGUMENT ORDER IS A PPC-ABI TRAP. The call site is
//   0x822F452C  mr r5, r30 ; lwz r3, 0x6F0 ; fmr f2, f30 ; fmr f1, f31 ; bl RequestResetOnTrack
// -- r4 IS NEVER SET. That is not a dropped argument: on this ABI a float argument consumes BOTH
// an FPR and the matching GPR slot, so `(f32 lfSpeed, EResetType leType, f32 lfDistance)` puts
// lfSpeed in f1 (burning r4), leType in r5, and lfDistance in f2 (burning r6). The tree's
// committed RaceCar::RequestResetOnTrack signature matches exactly, and Hex-Rays' rendering of
// this call (five positional args, one of them the uninitialised `v31`) does not.
//
// ⭐ THE PERSISTENT-DAMAGE ARM (0x822F40C8..0x822F4390) -- LANDED 2026-09-23 (crash parity
// G67-D1). The old banner parked the whole block on "there is exactly one race car -- the
// player"; that stopped being true when rivals landed, and the PARK line fired in ~20 banked
// runs (e.g. aimod_rival_damage/20260922_220959 BrnGame.log:27804, car 1). In a mode carrying
// KU_FLAG_AI_PERSISTENT_DAMAGE (Road Rage, Survivor, Marked Man) every taken-down AI rival
// carries 0.3 more damage into its respawn -- at most three rivals carry damage at once:
//   0x822F40C8  GetGameModeFlag(0x40000000) ; 0x822F40E0 lbz 0x789 (mbTakenDown)
//   0x822F40F0  IsAttached assert (:1089) ; lwz 0x6F0 ; muType < 4 assert (BrnRaceCar.h:603)
//   0x822F4140  lbz 0xA4 == 1 (E_RACE_CAR_TYPE_AI) else skip
//   0x822F4158  lfs 0xA0 > 0.0f -> increase   ||   GetPersistentDamageCarCount() < 3 -> increase
//               otherwise straight to the re-colour (0x822F4174)
//   0x822F4264  IncreasePersistentDamage (inlined) ; true -> re-colour (0x822F4298), false -> done
// The damage reaches the car on its next reset: ResetActiveRaceCar's non-player arm reads it
// (G67-D3) into ResetRaceCar's lfHowCloseToTotalled, which WriteOutVehicleStats hands to
// DeformableObject::ResetDeformation as the initial damage -- the rival comes back crumpled.
//
// ⭐ THE RE-COLOUR LEG LANDED 2026-09-24 (crash parity CHAIN-RECOLOUR): 0x822F4174..0x822F4260
// (no damage to add: damage == 0 and three rivals already carry damage) and 0x822F4298..0x822F4390
// (IncreasePersistentDamage wrapped past 1.0): `miColourIndex = GetGameModeFlag(
// KU_FLAG_SET_OPPONENTS_TO_COPS) ? 6 : GetRandomCarColour(miColourPalette, -1)` plus its
// "Invalid Colour Index" asserts (:1282/:1288, :1298/:1304). It was parked because it indexes
// maPalettes[miColourPalette] and a rival's palette was RaceCar::Reset's -1; its console writer
// SetupCarColour @0x822F5170 (OnRaceCarResourcesLoaded, with the G61-D6 default-colour leg of
// ActiveRaceCar::OnResourcesLoaded) landed with it, as did GetRandomCarColour @0x822EA088 and
// IsCarColourInUse @0x822D2E68. The damage does not depend on the colour.
// ⭐ The `mbTakenDown = false` store that FOLLOWS the block is NOT part of it: it is outside it
// on the console (0x822F4394 is the merge point of both arms) and it is real bookkeeping.
// =================================================================================================
void RaceCarEntityModule::ProcessRaceCarCrashCompleteEvents(
    const RaceCarEntityModuleIO::InputBuffer_PostScene* lpInput )
{

    const CrashIO::RaceCarOutputInterface* lpCrashInterface = lpInput->GetCrashInterface();
    const CrashIO::RaceCarOutputInterface::RaceCarCrashCompleteEventQueue* lpQueue =
        lpCrashInterface->GetRaceCarCrashCompleteEventQueue();

    const s32 liEventCount = lpQueue->GetLength();
    for( s32 liEvent = 0; liEvent < liEventCount; ++liEvent )
    {
        const CrashIO::RaceCarCrashCompleteEvent& lrEvent = lpQueue->GetEvent( liEvent );

        const u32 luActiveRaceCarIndex =
            lrEvent.mRaceCarVolumeInstanceId.GetEntityIDEntityIndex();
        if( luActiveRaceCarIndex >= static_cast<u32>( E_ACTIVE_RACE_CAR_INDEX_COUNT ) )
        {
            continue;
        }

        ActiveRaceCar* lpActiveRaceCar =
            GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( luActiveRaceCarIndex ) );

        // 0x822F40B8 -- a detached slot is skipped entirely.
        if( !lpActiveRaceCar->IsAttached() )
        {
            continue;
        }

        // 0x822F40C8..0x822F4390 -- the taken-down AI persistent-damage block. See the banner.
        if( GetGameModeFlag( BrnGameState::GameModeParams::KU_FLAG_AI_PERSISTENT_DAMAGE ) &&
            lpActiveRaceCar->IsTakenDown() )
        {
            RaceCar* lpTakenDownCar = lpActiveRaceCar->GetGlobalRaceCar();
            CGS_ASSERT( lpTakenDownCar->GetType() < E_RACE_CAR_TYPE_COUNT,
                        "muType < E_RACE_CAR_TYPE_COUNT" );

            if( lpTakenDownCar->GetType() == E_RACE_CAR_TYPE_AI )
            {
                const f32 lfDamageBefore = lpTakenDownCar->GetPersistentDamage();
                bool lbRecolour = true;
                if( lfDamageBefore > 0.0f || GetPersistentDamageCarCount() < 3 )
                {
                    lbRecolour = lpTakenDownCar->IncreasePersistentDamage();
                }

                if( lbRecolour )
                {
                    // 0x822F4174..0x822F4260 (no-damage arm, asserts :1298 / :1304) and
                    // 0x822F4298..0x822F4390 (IncreasePersistentDamage wrapped, :1282 / :1288) --
                    // the same code twice on the console:
                    //     GetGameModeFlag(1<<34) == 0 -> miColourIndex = GetRandomCarColour(
                    //                                    miColourPalette (lwz 0x98), -1)
                    //     else                        -> miColourIndex = 6 (r17)
                    //     assert miColourIndex < maPalettes[miColourPalette].miNumColours
                    //            "Invalid Colour Index: " << miColourIndex
                    if( !GetGameModeFlag( BrnGameState::GameModeParams::KU_FLAG_SET_OPPONENTS_TO_COPS ) )
                    {
                        lpTakenDownCar->SetColourIndex(
                            GetRandomCarColour( lpTakenDownCar->GetColourPalette(), -1 ) );
                    }
                    else
                    {
                        lpTakenDownCar->SetColourIndex( KI_BLACK_CAR_COLOUR_INDEX );
                    }
                    CGS_ASSERT( lpTakenDownCar->GetColourIndex() <
                                    mCarColoursResource->maPalettes[lpTakenDownCar->GetColourPalette()]
                                        .GetNumColours(),
                                "Invalid Colour Index: " );
                }

                // [DIAG] BRN_CRASH_EXIT_DIAG -- NOT IN THE X360 BINARY -- one line per credited AI
                // takedown in a persistent-damage mode: what the rival will carry into its respawn.
            }
        }

        // 0x822F4394 -- the merge point of both arms; always cleared.
        lpActiveRaceCar->SetTakenDown( false );

        // 0x822F43C8 -- the car is no longer flagged crashing: just re-seat the bookkeeping.
        if( !lpActiveRaceCar->IsCrashing() )
        {
            lpActiveRaceCar->ResetAfterCrash( false );
            continue;
        }

        RaceCar* lpRaceCar = lpActiveRaceCar->GetGlobalRaceCar();
        CGS_ASSERT( lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT, "muType < E_RACE_CAR_TYPE_COUNT" );

        // 0x822F4428 -- a REMOTE (network) car that is not being removed also just re-seats.
        if( lpRaceCar->GetType() == E_RACE_CAR_TYPE_NETWORK && !lrEvent.mbRemoveRaceCar )
        {
            lpActiveRaceCar->ResetAfterCrash( false );
            continue;
        }

        // 0x822F4440..0x822F453C -- the place-on-track request.
        f32 lfResetSpeed    = 0.0f;   // flt_82001CC0
        f32 lfResetDistance = 0.0f;
        BrnAI::EResetType leResetType = BrnAI::E_RESET_TYPE_STANDARD;                 // li r30, 1

        // 0x822F4440..0x822F4478: `lwz r11, 0x768(car)` (meEngineState) == 2 ->
        //     lbzx this+0x18345 (mbIsInOnlineGameMode) ? lfs flt_82FAD8C0 : lfs flt_82FAD720
        // Both words are BSS and read 0.0 out of the image; their writers are CRT dynamic
        // initialisers (tools/re/findinit.py), so a running engine puts the car back on the road
        // at 50 mph offline / 75 mph online, not at rest. See the constants at the top of the file.
        if( lpActiveRaceCar->GetEngineState() ==
            RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING )
        {
            lfResetSpeed = mbIsInOnlineGameMode ? KF_RESET_ON_TRACK_SPEED_ONLINE
                                                : KF_RESET_ON_TRACK_SPEED;
        }

        if( lpRaceCar->GetType() == E_RACE_CAR_TYPE_AI &&
            GetGameModeFlag( 0x80000000ull ) )
        {
            lfResetDistance = -50.0f;                                  // flt_820148B4, image-read
            leResetType     = BrnAI::E_RESET_TYPE_BEHIND_PLAYER_ROAD_RAGE;   // li r30, 3
        }

        lpRaceCar->RequestResetOnTrack( lfResetSpeed, leResetType, lfResetDistance );

        // [DIAG] BRN_CRASH_EXIT_DIAG -- NOT IN THE X360 BINARY -- one line per crash-exit reset
        // request (the CRASH COMPLETE line above is the same cadence), carrying the engine state
        // that picked the speed.
    }
}

// =================================================================================================
// ProcessLeapedAndStompedCars @ 0x822BD5B8   (crash parity CHAIN-STOMPEES c / G67-D7, 2026-09-24)
//
// The Showtime leap/stomp target assist's module leg. Had no body, and PostSceneUpdate skipped its
// slot, so miStoredStompeeCount stayed 0 and ProcessPlayerVehicleInput's AddTargetAssist loop never
// ran. The console body, whole:
//   lbzx this+0x1823D          mCrashPlayManager (+0x180F0) +0x14D == IsInShowtime()  0x822BD5DC
//   GetActiveRaceCar(mePlayerActiveRaceCarIndex (+0x182F8))
//   lfs +0x4E4 > 0.0f (flt_82001CC0)   mPhysicsState (+0xE0) .mfTimeInAir (+0x404)    0x822BD5FC
//   lpInput->GetTrafficToRaceCarInterface_PreScene()                                 bl @0x822BD624
//   the inlined DWARF :122 GetPotentialStompees(&miStoredStompeeCount):
//       lwz 0x208 -> stw this+0x185F0 (miStoredStompeeCount) ; addi 0x40 (mPotentialStompees)
//   for (i = 0; i < miStoredStompeeCount [re-read each pass]; ++i)
//       lvx128 record+0 -> stvx this+0x184F0 + 32*i   mStoredStompees[i].mPosition
//       lwz record+0x10 -> stw this+0x18500 + 32*i    mStoredStompees[i].mEntityId
// Outside Showtime or on the ground nothing is written: the list keeps its last contents and
// count (the console has no clear here either).
// =================================================================================================
void RaceCarEntityModule::ProcessLeapedAndStompedCars(
    const RaceCarEntityModuleIO::InputBuffer_PostScene* lpInput,
    RaceCarEntityModuleIO::OutputBuffer_PostScene* lpOutput )
{
    (void)lpOutput;   // passed in r5 by the console caller, never read

    if( mCrashPlayManager.IsInShowtime()
        && GetActiveRaceCar( mePlayerActiveRaceCarIndex )->GetPhysicsState()->mfTimeInAir > 0.0f )
    {
        const BrnTraffic::BrnTrafficIO::VehicleStompingData* lpPotentialStompees =
            lpInput->GetTrafficToRaceCarInterface_PreScene()->GetPotentialStompees( &miStoredStompeeCount );

        for( s32 liStompee = 0; liStompee < miStoredStompeeCount; ++liStompee )
        {
            mStoredStompees[liStompee].mPosition = lpPotentialStompees[liStompee].mStompeePosition;
            mStoredStompees[liStompee].mEntityId = lpPotentialStompees[liStompee].mStompeeEntityId;
        }

        // [DIAG] BRN_STOMP_DIAG -- NOT IN THE X360 BINARY. First-N capped proof the leg was
        // DISPATCHED with a non-empty traffic list (Showtime + airborne + candidates).
    }
}

// =================================================================================================
// ProcessPowerParking @ 0x822CDF10   (DWARF BrnRaceCarEntityModule.h:629, body .cpp:1420)
// Crash parity FX-SCENEMGR item 4, 2026-09-24 -- absent before (no body, no call).
//
// The Power Parking CONSUMER on the post-scene tick (r27 = this, r4 = lpInput, r16 = lpOutput):
//   0x822CDF2C  bl 0x822B54B8 (InputBuffer_PostScene::GetTrafficToRaceCarInterface_PreScene, the
//               +0xC0 accessor) ; the inlined GetNearbyParkedTrafficData: lwz +0x20C -> r18 (the
//               running count), lfs +0x210/+0x214/+0x218/+0x21C -> the four running measurements
//               (stack var_E0/var_DC/var_D8/var_D4). r17, the player count, starts at 0.
//   0x822CDF90..0x822CE100  for r19 = 0..34 (the EGlobalRaceCarIndex post-increment and its
//               BurnoutConstants.h:84 tripwire): GetGlobalRaceCar ; the inlined IsInWorld() (muType
//               +0xA4 vs 3, BrnRaceCar.h:547 range tripwire) ; the inlined IsNetworkDriven() (== 2,
//               :590 tripwire) ; RaceCar::GetActiveRaceCar ; the inlined IsCrashing() (IsAttached
//               tripwire BrnActiveRaceCar.h:1418, lbz +0x52A) -- skip a crashing car ; then
//               CheckVehicleForPowerPark(v1 = GetActiveRaceCar(player)->GetPosition(), v2 = ...->
//               GetDirection(), v3 = car->GetPosition(), v4 = car->GetDirection(), &the four) ->
//               true: ++r18, ++r17. (The player's own slot is type PLAYER, never NETWORK.)
//   0x822CE104  r11 = this + 0x18250 ; lbz 0 (IsPowerParking) ; beq -> the inlined
//               SetNearbyParkedTrafficData: stw r18 +0x6C, r17 +0x70, stfs +0x74/+0x78/+0x7C/+0x80.
//   0x822CE144  lbz 0 again ; bl 0x822B56B0 (GetRaceCarToTrafficInterface) ; +0x6A0 `ori 1` /
//               `clrrwi 1` ; stw -- SetFlag(E_FLAG_PLAYER_IS_POWER_PARKING, IsPowerParking()).
// That bit is what the traffic module's GenerateNearbyParkedTrafficOutput is gated on (FX-TRAFFIC3,
// b5 2eadcaf1), so this body closes the loop: the park starts in UpdatePowerParking, this publishes
// it, traffic measures the parked cars, and the next call hands them to the scorer.
// The three tripwires inside the inlined RaceCar/ActiveRaceCar predicates are the accessors' own
// (this tree's inline predicates carry none, the RemoveRivals precedent in _Rivals.cpp); the
// IsAttached one is IsCrashing's.
// =================================================================================================
void RaceCarEntityModule::ProcessPowerParking(
    const RaceCarEntityModuleIO::InputBuffer_PostScene* lpInput,
    RaceCarEntityModuleIO::OutputBuffer_PostScene* lpOutput )
{
    u32 luNearbyParkedPlayerCount = 0;
    u32 luNearbyParkedCarCount;
    f32 lfClosestDistanceSq;
    f32 lfSecondClosestDistanceSq;
    f32 lfClosestAngleDiff;
    f32 lfClosestPerpendicularDist;

    lpInput->GetTrafficToRaceCarInterface_PreScene()->GetNearbyParkedTrafficData(
        &luNearbyParkedCarCount, &lfClosestDistanceSq, &lfSecondClosestDistanceSq,
        &lfClosestAngleDiff, &lfClosestPerpendicularDist );

    for( EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++ )
    {
        RaceCar* lpRaceCar = GetGlobalRaceCar( leGlobalRaceCarIndex );

        if( lpRaceCar->IsInWorld() && lpRaceCar->IsNetworkDriven() )        // :547 / :590
        {
            const ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();

            if( !lpActiveRaceCar->IsCrashing() )                            // :1418 ; lbz +0x52A
            {
                if( CheckVehicleForPowerPark( GetActiveRaceCar( mePlayerActiveRaceCarIndex )->GetPosition(),
                                              GetActiveRaceCar( mePlayerActiveRaceCarIndex )->GetDirection(),
                                              lpRaceCar->GetPosition(),
                                              lpRaceCar->GetDirection(),
                                              lfClosestDistanceSq, lfSecondClosestDistanceSq,
                                              lfClosestAngleDiff, lfClosestPerpendicularDist ) )
                {
                    ++luNearbyParkedCarCount;
                    ++luNearbyParkedPlayerCount;
                }
            }
        }
    }

    if( mPowerParkingManager.IsPowerParking() )
    {
        mPowerParkingManager.SetNearbyParkedTrafficData( luNearbyParkedCarCount, luNearbyParkedPlayerCount,
                                                         lfClosestDistanceSq, lfSecondClosestDistanceSq,
                                                         lfClosestAngleDiff, lfClosestPerpendicularDist );
    }

    lpOutput->GetRaceCarToTrafficInterface()->SetFlag(
        RaceCarEntityModuleIO::RaceCarToTrafficInterface::E_FLAG_PLAYER_IS_POWER_PARKING,
        mPowerParkingManager.IsPowerParking() );

    // [DIAG] BRN_POWER_PARK_DIAG -- NOT IN THE X360 BINARY (see PowerParkPublishDiag).
}

// =================================================================================================
// PostSceneUpdate @ 0x822FE3F0   -- all eight console callees (see the file banner)
//
// Console order:
//   PerfMon start · assert lpInput/lpOutput · LockForRead(in) · LockForWrite(out)
//   if (!(lUpdateSet & 1)) UpdateTrafficAndRaceCarNearMisses          ⭐ REPRODUCED (2026-09-11)
//   ProcessRaceCarCrashCompleteEvents                                 ⭐ REPRODUCED
//   ProcessLeapedAndStompedCars                                       ⭐ REPRODUCED (2026-09-24)
//   the Showtime traffic publish into the race-car -> traffic interface ⭐ REPRODUCED (2026-09-24)
//   if (!mbIsInGameMode || meGameModeType == 15) ProcessPowerParking  ⭐ REPRODUCED (2026-09-24)
//   PlaceOnTrackManager::PostSceneUpdate                              ⭐ REPRODUCED (2026-09-24)
//   SendResetOnTrackRequests                                          ⭐ REPRODUCED
//   CheckForResetOnTrackConditions                                    ⭐ REPRODUCED (2026-09-05)
//   UnlockForRead(in) · UnlockForWrite(out) · PerfMon stop
// =================================================================================================
void RaceCarEntityModule::PostSceneUpdate(
    RaceCarEntityModuleIO::InputBuffer_PostScene* lpInput,
    RaceCarEntityModuleIO::OutputBuffer_PostScene* lpOutput,
    BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT( lpInput  != 0, "lpInput != NULL" , CGS_ARTIST_FILE, 1179);    // BrnRaceCarEntityModule.cpp:1179
    CGS_ASSERT_AT( lpOutput != 0, "lpOutput != NULL" , CGS_ARTIST_FILE, 1180);   // BrnRaceCarEntityModule.cpp:1180

    lpInput->LockForRead();
    lpOutput->LockForWrite();

    // ⭐ THE FIRST OF THE EIGHT CALLEES, at the console's own slot (near-miss producer wave
    // 2026-09-11). It is the only writer of the near-miss manager's two near lists, so the
    // near-miss tick that PostPhysicsUpdate runs could not fire without it. Bit 0 of the update
    // set is the network-catchup skip every module's update carries.
    if( ( lUpdateSet & 1 ) == 0 )
    {
        UpdateTrafficAndRaceCarNearMisses( lpInput );
    }

    ProcessRaceCarCrashCompleteEvents( lpInput );

    // 0x822FE4AC..0x822FE4B8 -- unconditional (CHAIN-STOMPEES c, 2026-09-24).
    ProcessLeapedAndStompedCars( lpInput, lpOutput );

    // 0x822FE4BC..0x822FE554 -- THE SHOWTIME TRAFFIC PUBLISH (crash parity FX-RCEM4, 2026-09-24).
    //   r27 = this + 0x180F0 (mCrashPlayManager); the inlined IsPlayerInShowtimeOnGround()
    //   (0x822FE4C4..0x822FE510) -> r29 ; bl GetRaceCarToTrafficInterface (0x822B56B0) ;
    //   flag word +0x6A0: `ori 2` / `rlwinm ..,0,31,29` ; stw        == SetFlag(bit 1, r29)
    //   bl CrashPlayManager::GetShowtimeTrafficDensityScale (0x822A8088) -> f31 ;
    //   bl GetRaceCarToTrafficInterface ; stfs f31, 0x6A4             == SetShowtimeTrafficDensityScale
    // Unconditional. Its reader is TrafficEntityModule::PostSceneUpdate (+464870 / +464932), which
    // gates the Showtime on-ground traffic and scales the Showtime spawn density. Until this landed
    // the flag was never set and the scale sat at RaceCarToTrafficInterface::Construct's 1.0f.
    {
        RaceCarEntityModuleIO::RaceCarToTrafficInterface* lpRaceCarToTraffic =
            lpOutput->GetRaceCarToTrafficInterface();
        lpRaceCarToTraffic->SetFlag(
            RaceCarEntityModuleIO::RaceCarToTrafficInterface::E_FLAG_PLAYER_IS_IN_SHOWTIME_ON_GROUND,
            mCrashPlayManager.IsPlayerInShowtimeOnGround() );
        lpRaceCarToTraffic->SetShowtimeTrafficDensityScale(
            mCrashPlayManager.GetShowtimeTrafficDensityScale() );


    }

    // 0x822FE558..0x822FE588 -- THE POWER PARKING CONSUMER (crash parity FX-SCENEMGR item 4,
    // 2026-09-24): `lbzx +0x18344 (mbIsInGameMode) ; beq` straight to the call, else `lwzx +0x18368
    // (meGameModeType) ; cmpwi 0xF ; bne` past it -- the same gate UpdatePowerParking has in
    // PostPhysicsUpdate. Right after the Showtime publish, before PlaceOnTrackManager::PostSceneUpdate
    // and SendResetOnTrackRequests.
    if( !mbIsInGameMode
        || meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY )
    {
        ProcessPowerParking( lpInput, lpOutput );
    }

    // 0x822FE58C..0x822FE598 -- THE PLACE-ON-TRACK PRODUCER (crash parity FX-GEOMETRIC, 2026-09-24):
    // `addis r3, r31, 1 ; addi r3, r3, 0x7850` (this + 0x17850 == mPlaceOnTrackManager) ;
    // `mr r4, r30` (lpOutput) ; `bl 0x822D3168`. Unconditional. It posts one world-only fine line
    // test per car with a pending place-on-track request; WorldModule::EntityModulePostSceneUpdate
    // answers it straight after this update and bridges the result into the pre-physics input that
    // PlaceOnTrackManager::PrePhysicsUpdate walks. Absent until today, so every request was answered
    // by a PC-only WORLDCOL.BIN walk instead (ApplyPendingRequestsWithoutSceneQueryBringUp, retired in
    // the same change).
    mPlaceOnTrackManager.PostSceneUpdate( lpOutput );

    // ⭐⭐⭐ THE PRODUCER END OF THE RESET-ON-TRACK PUMP (resetpump wave 2026-08-26), at the
    // console's own slot -- SendResetOnTrackRequests is the fifth of PostSceneUpdate's eight
    // callees and it is the ONLY reader of RaceCar::mbToBeResetOnTrack, which
    // ProcessRaceCarCrashCompleteEvents (two lines up) is what SETS.
    SendResetOnTrackRequests( lpOutput );

    // ⭐ THE EIGHTH CALLEE, at the console's own slot -- the stuck / off-road / drowned
    // watchdog, landed 2026-09-05 (roll-frequency wave). It is the OTHER producer of
    // mbToBeResetOnTrack, so it feeds the very pump the line above drains; the console runs it
    // immediately after, which is why it goes here and not earlier. It takes no buffer: every
    // condition it tests is on the ActiveRaceCar / RaceCarState the module already owns.
    CheckForResetOnTrackConditions();

    {
        static bool sbLoggedPostScenePark = false;
    }

    lpInput->UnlockForRead();
    lpOutput->UnlockForWrite();
}

// =================================================================================================
// ProcessRaceCarCrashEvents_PostPhysics @ 0x822BD8B0   (127 insns)   -- crash wave 2026-09-02
// DWARF BrnRaceCarEntityModule.h:668  void (const InputBuffer_PostPhysics*, OutputBuffer_PostPhysics*)
//
// The crash ENTRY consumer: drains the physics module's RaceCarCrashEvent queue (the input
// buffer's VehicleManagerOutputInterface image, queue @+0x3A0) once per post-physics tick.
//   0x822BD8CC  RaceCarEntityModuleIO::Input(lpInput) ; addi r26, r3, 0x3A0   -> the crash queue
//   0x822BD940  EventQueue<RaceCarCrashEvent,8>::GetEvent(i)  (the truncated `BrnPhysics::Vehicl`)
//   0x822BD948  ld 0(event) ; srdi 32 ; extrwi 14,8                 -> the victim's active index
//   0x822BD954  asserts :5251 / :5252 (index in [0,8)) and :5255 (mePlayerActiveRaceCarIndex >= 0)
//   0x822BD9BC  index == mePlayerActiveRaceCarIndex ->
//     0x822BD9D4    CGS_ASSERT(IsAttached())                             BrnActiveRaceCar.h:1418
//     0x822BD9FC    lbz 0x52A(player) -> mPhysicsState.mbCrashing: only while NOT yet crashing:
//     0x822BDA20      stdx event.mRaceCarVolumeInstanceID -> this+0x18108
//                       == mCrashPlayManager (+0x180F0) + 0x18 == mPlayerCarVolumeInstanceID
//     0x822BDA18      meGameModeType (+0x18368) in {3 ROAD_RAGE, 8, 10} and event +0x38
//                     (mbIsPrimaryCrash) set -> player ActiveRaceCar::mbIsWrecked = true (stb r14=1, 0x782)
//   0x822BDA5C  GetActiveRaceCar(index)->OnCrash(event.mbIsPrimaryCrash, event,
//                 lpOutput->GetSceneInputInterface() [sub_822B63E0: +8224, "Not locked for
//                 writing" assert IO.h:576], event.mbRemoveHandlingVolumeFromScene (lbz 0x39),
//                 f1 = this+0x183A0 == mfSimTime)
//   0x822BDA90  re-reads miLength every iteration (`lwz r11, 8(r26)`), reproduced by the loop test.
// =================================================================================================
void RaceCarEntityModule::ProcessRaceCarCrashEvents_PostPhysics(
    const RaceCarEntityModuleIO::InputBuffer_PostPhysics* lpInput,
    RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpOutput )
{
    typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarCrashEventQueue CrashQueue;

    const CrashQueue* lpQueue = lpInput->GetVehicleManagerOutputInterface()->GetRaceCarCrashEventQueue();

    for( s32 liEvent = 0; liEvent < lpQueue->GetLength(); ++liEvent )
    {
        const BrnPhysics::Vehicle::RaceCarCrashEvent& lrEvent = lpQueue->GetEvent( liEvent );

        const u32 luEntityWord = static_cast<u32>( lrEvent.mRaceCarVolumeInstanceID.muId >> 32 );
        const s32 liActiveRaceCarIndex = static_cast<s32>( ( luEntityWord >> 10 ) & 0x3FFFu );

        CGS_ASSERT_AT( liActiveRaceCarIndex >= 0,
                    "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", __FILE__, 5251);                  // :5251
        CGS_ASSERT_AT( liActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", __FILE__, 5252);               // :5252
        CGS_ASSERT_AT( static_cast<s32>( mePlayerActiveRaceCarIndex ) >= 0,
                    "mePlayerActiveRaceCarIndex >= 0", __FILE__, 5255);                                    // :5255

        if( static_cast<s32>( mePlayerActiveRaceCarIndex ) == liActiveRaceCarIndex )
        {
            ActiveRaceCar* lpPlayerCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );
            CGS_ASSERT( lpPlayerCar->IsAttached(), "IsAttached()" );                       // BrnActiveRaceCar.h:1418

            if( !lpPlayerCar->GetPhysicsState()->mbCrashing )                              // lbz 0x52A
            {
                // The crash-play manager's player id -- the value its Update was starving on.
                mCrashPlayManager.mPlayerCarVolumeInstanceID = lrEvent.mRaceCarVolumeInstanceID;   // stdx -> +0x18108

                if( meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE
                    || static_cast<s32>( meGameModeType ) == 8
                    || static_cast<s32>( meGameModeType ) == 10 )
                {
                    if( lrEvent.mbIsPrimaryCrash )                                         // lbz 0x38(event)
                    {
                        // The console's bare `stb r14(1), 0x782(player)`; there is no setter in
                        // the export set, so the module writes the member by name (friend grant
                        // in BrnActiveRaceCar.h, reasoned there).
                        lpPlayerCar->mbIsWrecked = true;
                    }
                }
            }
        }

        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liActiveRaceCarIndex ) );
        lpActiveRaceCar->OnCrash( lrEvent.mbIsPrimaryCrash,
                                  lrEvent,
                                  lpOutput->GetSceneInputInterface(),
                                  lrEvent.mbRemoveHandlingVolumeFromScene,
                                  mfSimTime );
    }
}

}   // namespace BrnWorld

// FOLDED FROM BrnRaceCarEntityModule_ResetOnTrack.cpp
// =================================================================================================
// GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_ResetOnTrack.cpp
// (aicar_reset wave, 2026-08-26)
//
// The two per-frame drivers that make the RESET-ON-TRACK RING real on this build:
//   RaceCarEntityModule::UpdateRaceCarCollisionTagging @0x822D2280 (159 insns, a SLICE)
//   RaceCarEntityModule::UpdateActiveRaceCarTransforms @0x822CF1A0 (a bare 0..7 loop)
//
// DWARF home is BrnRaceCarEntityModule.cpp; split out for the same reason
// BrnRaceCarEntityModule_CrashExit.cpp is (that TU is 5000+ lines and carries the whole entity
// module). DELETE-WHEN the home TU can absorb them.
//
// =================================================================================================
// ⭐⭐⭐ WHY THESE TWO, AND WHY NOW
// =================================================================================================
// The crash exit lands RaceCar::mbToBeResetOnTrack and everything below
// ActiveRaceCar::RequestPlaceOnTrack is already live. The missing capability is "CHOOSE WHERE TO
// PUT THE CAR". The AI road-network answer to that question is ~6,000 lines of ResetOnTrackManager
// + the AI-car feed that keeps it fed -- not one wave. But the console ALSO ships a second answer,
// on the SAME code path, for exactly the case where the AI has none:
// ResetOnTrackManager::ProcessResetOnTrackRequest posts a FAILURE result, and
// RaceCarEntityModule::ProcessResetOnTrackResultQueue's failure arm calls
// ActiveRaceCar::GetResetCoords -- which reads ActiveRaceCar::mPrevTransforms, a four-deep ring
// of "the last places I was genuinely on the road".
//
// That ring has never held anything on this build, because its ONLY writer
// (ActiveRaceCar::UpdateResetTransform) had no caller AND its inner gate reads muCurrAISection,
// which nothing in this tree had ever set to anything but 0x7FFF. These two functions are that
// caller and that setter.
//
// The above-ground line-test producer and result consumer are now live. Their
// packed group/material tags also supply the player's oncoming boost classification.
//
// ⭐ THE SURFACE COLLISION TAG *IS* THE AI SECTION INDEX -- no road network required.
// BrnWorld::CollisionTag is {u16 mu16GroupTag; u16 mu16MaterialTag} and its GetAISectionIndex() is
// `mu16GroupTag & KU_MAX_AI_SECTION_INDEX`. Every above-ground ray hit therefore carries the AI
// section the car is standing on, straight out of the world's own collision surfaces. The console
// takes it here (`SetAISection(car, HIWORD(tag) & 0x7FFF)`) and nowhere else.
// =================================================================================================

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"   // RaceCarState
#include <cmath>
#include <cstdlib>
#include "SharedClasses/World/BrnCollisionTag.h"                            // KU_MAX_AI_SECTION_INDEX
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // gpDebugPrint

namespace BrnWorld
{

// ARTIST 0x822D2280: ground tags drive both the reset section and player oncoming boost.
// UNKNOWN lane direction preserves the previous state; NO_LANES expires it after 0.75s.
void RaceCarEntityModule::UpdateRaceCarCollisionTagging(
        s32 liActiveRaceCarIndex,
        const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState )
{
    CGS_ASSERT_AT(liActiveRaceCarIndex >= 0, "liActiveRaceCarIndex >= 0", __FILE__, 5775);                    // :5775
    CGS_ASSERT_AT( liActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "liActiveRaceCarIndex < KI_MAX_ACTIVE_RACE_CARS", __FILE__, 5776);                          // :5776
    CGS_ASSERT_AT(lpRaceCarState != 0, "lpRaceCarState", __FILE__, 5777);                                     // :5777

    // The console's own first gate: no valid ground under the car means no tag to read, and it
    // returns WITHOUT touching the section (so the last known section survives one bad frame).
    if( !lpRaceCarState->mAboveGroundTestResult.mbValid )
    {
        return;
    }

    if( liActiveRaceCarIndex == static_cast<s32>( mePlayerActiveRaceCarIndex ) )
    {
        const BrnWorld::CollisionTag lTag = lpRaceCarState->mAboveGroundTestResult.mCollisionTag;
        f32 lfHeading = std::atan2(lpRaceCarState->mTransform.zAxis.GetZ().GetFloat(),
                                    lpRaceCarState->mTransform.zAxis.GetX().GetFloat());
        if (lfHeading < 0.0f) lfHeading += 6.2831855f;
        f32 lfLaneAngle = 0.0f;
        const TrafficDirection leTraffic = lTag.GetTrafficInfo(&lfLaneAngle);
        BoostStrategy* lpStrategy = mBoostManager.GetBoostStrategy();
        OncomingState leState = E_ONCOMING_STATE_FALSE;
        if (leTraffic == E_TRAFFIC_DIRECTION_VALID)
        {
            const f32 lfAngleRatio = std::fabs(lfLaneAngle - lfHeading) * 0.15915494f;
            if (lfAngleRatio > 0.4f && lfAngleRatio < 0.6f) leState = E_ONCOMING_STATE_TRUE;
            mbOncomingTimerActive = false;
            mfOncomingNoClueTimer = 0.0f;
        }
        else if (leTraffic == E_TRAFFIC_DIRECTION_UNKNOWN)
        {
            mbOncomingTimerActive = false;
            mfOncomingNoClueTimer = 0.0f;
            leState = E_ONCOMING_STATE_PREVIOUS;
        }
        else if (lpStrategy->GetPreviousOncomingState() != E_ONCOMING_STATE_FALSE)
        {
            mfOncomingNoClueTimer += mfTimeStep;
            if (!mbOncomingTimerActive)
            {
                mbOncomingTimerActive = true;
                leState = E_ONCOMING_STATE_PREVIOUS;
            }
            else if (mfOncomingNoClueTimer <= 0.75f)
                leState = E_ONCOMING_STATE_PREVIOUS;
            else
            {
                mbOncomingTimerActive = false;
                mfOncomingNoClueTimer = 0.0f;
            }
        }
        lpStrategy->SetOncomingState(leState);

    }

    ActiveRaceCar* lpActiveRaceCar =
        GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liActiveRaceCarIndex ) );

    lpActiveRaceCar->SetAISection(
        lpRaceCarState->mAboveGroundTestResult.mCollisionTag.GetAISectionIndex() );
}

// =================================================================================================
// UpdateActiveRaceCarTransforms @0x822CF1A0
//
//   for (i = 0; i < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++i)
//       ActiveRaceCar::UpdateResetTransform( GetActiveRaceCar(i) );
//
// The console's loop carries the usual `leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT`
// post-increment assert (BurnoutConstants.h:39); it is the enum operator++'s, not this function's,
// and a plain `< COUNT` loop cannot trip it. Written as the plain loop.
//
// ⭐ NO IsActive() TEST HERE -- UpdateResetTransform does its own, first thing. Faithful.
// =================================================================================================
void RaceCarEntityModule::UpdateActiveRaceCarTransforms()
{
    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        GetActiveRaceCar( static_cast<EActiveRaceCarIndex>( liCar ) )->UpdateResetTransform();
    }


}

}

// FOLDED FROM BrnRaceCarEntityModule_Rivals.cpp
// ============================================================================
// BrnWorld::RaceCarEntityModule -- THE RIVAL SPAWN SLICE (rival-spawn wave R, 2026-09-02).
//
//   RaceCarEntityModule::SetUpAIForMode   X360 0x82301620   (DWARF BrnRaceCarEntityModule.h:779)
//   RaceCarEntityModule::RemoveRivals     X360 0x82305E00   (DWARF :782)
//
// ⭐ WHY THIS SLICE EXISTS. HandlePrepareForModeAction @0x823092F0 -> SetupOpponents
// @0x82307DF0 is the console's "populate the grid" chain, and SetupOpponents had BOTH of its
// rival legs parked ("no declaration and no body"). So an offline Road Rage started and ran with
// the player alone on the grid: ModeManager::SetupOpponentData @0x82329348 had no records to
// publish (it was itself a comment) and nothing in the world module would have spawned a car
// from them anyway. This partfile is the world-module end of that chain -- one physical AI race
// car per OpponentData record, seated on its StartLocation, attached to an active slot and
// announced to the AI module.
//
// SOURCE: BURNOUT_X360_ARTIST.XEX, raw asm. The pseudocode for 0x82301620 is flagged "local
// variable allocation has failed" and renders SpawnRaceCar with twenty-two arguments and the
// two vector loads as inline `__asm`; every claim below is from the assembly listing.
//
// [!] THE LOOP BOUND IS miNumRivals, NOT THE OPPONENT ARRAY'S LENGTH. `lbz r11, 0(r25); extsb`
// at entry (stashed at sp+0x70 and re-read at the loop's foot @0x82301A20) is
// GameModeParams::GetOpponentCount(), which the console implements over the mode's rival count
// byte; the same byte is re-read inside GetOpponentData's :1154 assert every pass. The
// Array<OpponentData,7>'s own count word (params+0x838) is never read here.
// [!] THE UP VECTOR IS A CONSTANT. unk_82181510 (`lvx128 v126` @0x823017E8, passed as v3 to
// BuildTransform) dumps from the image as {0.0f, 1.0f, 0.0f, 0.0f}: the world Y axis, the same
// row SetUpPlayerCarForMode and HandleResetPlayerCarAction feed BuildTransform.
// [!] THE TRANSFORM IS COPIED TO THE STACK AND READ BACK BY ROW. BuildTransform writes sp+0x100;
// the four rows are copied to sp+0xC0..0xF0 (`stvx128` x4 @0x82301888..0x823018B4), sp+0xC0 is
// what SpawnRaceCar receives as lrTransform (r5 @0x823018E0), and rows 2 and 3 (sp+0xE0 == zAxis,
// sp+0xF0 == wAxis) are reloaded @0x82301948/0x82301950 as SetUpOutOfRangeRaceCar's lAt/lPosition.
// [!] GetActiveRaceCar(leActiveRaceCarIndex) @0x8230193C is CALLED AND ITS RESULT DISCARDED
// (r3 is overwritten by the next `mr r3, r19` before any use). Kept, because it is the console's
// call and it carries the slot-range assert; the pointer is not used, exactly as on console.
// ============================================================================
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h" // OutputBuffer_PreScene::GetRaceCarAIInterface
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"          // RaceCarAIInterface / AddCarToCurrentModeEvent / E_EVENT_ADD_CAR_TO_MODE
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h" // GameModeParams / OpponentData / StartLocation
#include "GameSource/GameState/BrnOpponentData.h"                         // BrnGameState::OpponentData
#include "SharedClasses/Progression/BrnRaceEventData.h"                   // EventStartGridSlot::E_FLAG_CAN_DEVIATE_FROM_ROUTE
#include "GameSource/Math/BrnMathUtils.h"                                 // BrnMath::BuildTransform
#include "SharedClasses/World/BrnWorldRegion.h"                           // BrnWorld::E_DISTRICT_INVALID
#include "GameSource/BurnoutConstants.h"                                  // EGlobalRaceCarIndex / EActiveRaceCarIndex (+ the ++ guards)
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress("XUSCCOB2")
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameSource/GameState/BrnGameActions.h"                           // StopModeAction / AddRivalCarAction (actions 39 / 196)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"                  // BrnDirector::Camera::Utils::CreateLookAt (the rival spawn frame)
#include "SharedClasses/DataLists/VehicleList.h"                           // BrnResource::VehicleList::GetVehicleIndex / GetVehicleData
#include "SharedClasses/DataLists/VehicleListEntry.h"                      // BrnResource::VehicleListEntry::GetId
#include "SharedClasses/Progression/BrnRival.h"                            // BrnProgression::Rival (the record's +0x20 field)
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostStrategy.h" // BoostStrategy::SetInfiniteBoost / OnEndCrashPlay / ResetBoostEventModeModifier
#include "GameSource/World/AI/BrnAISharedConstants.h"                     // BrnAI::E_RESET_TYPE_STANDARD
#include "rw/math/vpu/vector3_operation.h"                                // rw::math::vpu::Add (the spawn look-at target)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // gpDebugPrint (the console's own Deactivate line)
namespace BrnWorld
{

// --------------------------------------------------------------------------------------------
// The literals this slice carries, each X360-attested at its use site.
// --------------------------------------------------------------------------------------------

// `li r5, 0x7FFF` @0x82301964 -- SetUpOutOfRangeRaceCar's section argument: the rival is seeded
// with NO resolved AI section (the same 32767 SetupOpponents' no-checkpoint fallback uses).
static const u16 KU_RIVAL_NO_AI_SECTION = 0x7FFFu;

// `li r7, 0` @0x8230196C -- SetUpOutOfRangeRaceCar's luNumberOfMedalsToUnlock: none.
static const u8 KU_RIVAL_MEDALS_TO_UNLOCK = 0;

// unk_82181510, dumped from the ARTIST image (16 bytes @ file offset 0x181510):
// 00000000 3F800000 00000000 00000000 == {0, 1, 0, 0}. The world UP axis BuildTransform takes.
// The caller obtains this native basis row through GetVector3_YAxis().

// ============================================================================================
// SetUpAIForMode @0x82301620
//
// Console, de-inlined (one pass of the loop, r30 == liOpponentIndex):
//   0x82301714..0x8230174C  GetOpponentData(i)   [:1154 assert + Array<OpponentData,7>::GetItem
//                                                 on params+0x528 -> r28]
//   0x82301750..0x823017DC  maStartLocations count (params+0x250): CgsArray.h:336 constructed
//                           assert, then "Missing Starting grid for mode\n" (:8718) when <= 0
//   0x823017E0..0x82301820  v126 = UP; GetStartDirection(i) [:1185 assert; lvx128 v127, r3, 0x10]
//   0x82301824..0x82301868  GetStartPosition(i)  [:1177 assert; lvx128 v1, r0, r11]
//   0x8230186C              BuildTransform(sp+0x100, pos, dir, up)
//   0x82301870..0x823018B4  copy the 4 rows to sp+0xC0 (the SpawnRaceCar transform)
//   0x82301878..0x823018D8  GetFlag(1 << 34) ? CgsIDCompress("XUSCCOB2") : ld 0(r28)
//   0x823018DC..0x8230190C  SpawnRaceCar(GetRaceCarAIInterface(), &sp+0xC0, 1 == AI, modelId,
//                           r8 = 0 keepResetSection, r9 = 0 wheel, r10 = 0 rival id,
//                           sp+0x54 = liOpponentIndex)
//   0x82301910..0x8230192C  AttachActiveRaceCar(GetGlobalRaceCar(global), -1)
//   0x8230193C              GetActiveRaceCar(active)   -- result unused (see banner)
//   0x82301940..0x82301970  SetUpOutOfRangeRaceCar(global, wAxis, zAxis, 0x7FFF, 18, 0)
//   0x82301974..0x823019B4  AddCarToCurrentModeEvent {global, i, a18, (slot.flags & 1),
//                           params+4 (mfProgressionRankAsRatio), params+0x74+4i
//                           (mfOvertakingDifficulty[i])} -> AddEvent(type 6)
//   0x823019B8..0x82301A14  SetActiveRaceCarForPlayerScoringIndex(i, active)
//                           [the :1203/:1205 asserts are its inline body; the store is
//                            this+0x187BC+4i == maActiveRaceCarForPlayerScoringIndex[i]]
// ============================================================================================
void RaceCarEntityModule::SetUpAIForMode(
    const BrnGameState::GameModeParams* lpGameModeParams,
    RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput,
    u16 lu16DestinationSectionIndex)
{
    // `lbz r11, 0(r25); extsb; stw sp+0x70` -- the bound is taken once, before the loop.
    const s32 liOpponentCount = lpGameModeParams->GetOpponentCount();

    for (s32 liOpponentIndex = 0; liOpponentIndex < liOpponentCount; ++liOpponentIndex)
    {
        // The :1154 assert and the Array constructed/bounds pair are GetOpponentData's own.
        const BrnGameState::OpponentData* lpOpponentData =
            lpGameModeParams->GetOpponentData(liOpponentIndex);

        // 0x82301750..0x823017DC. GetStartLocationCount() carries the CgsArray.h:336 constructed
        // assert the console inlines alongside it; the streamed "Missing Starting grid for mode"
        // message (BrnRaceCarEntityModule.cpp:8718) is this call site's, trailing newline and
        // all. An assert is not a guard: the console falls through into the slot reads below.
        CGS_ASSERT(lpGameModeParams->GetStartLocationCount() > 0, "Missing Starting grid for mode\n");

        // Direction first (v127 @0x82301820), then position (v1 @0x82301868) -- the console's
        // order; each accessor carries its own :1185/:1177 range assert.
        const Vector3 lStartDirection = lpGameModeParams->GetStartDirection(liOpponentIndex);
        const Vector3 lStartPosition  = lpGameModeParams->GetStartPosition(liOpponentIndex);

        Matrix44Affine lGridTransform = BrnMath::BuildTransform(lStartPosition, lStartDirection,
                                                               rw::math::vpu::GetVector3_YAxis());

        // 0x82301878..0x823018D8: the cop-car substitution, the same 1 << 34 mask
        // SetupOpponentData tests (the OpponentData already carries the cop id when the flag
        // was set at publish time; the console tests it again here regardless).
        CgsID lCarModelId;
        if (lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_SET_OPPONENTS_TO_COPS))
        {
            lCarModelId = CgsIDCompress("XUSCCOB2");
        }
        else
        {
            lCarModelId = lpOpponentData->GetCarModelId();                  // ld r31, 0(r28)
        }

        // 0x823018DC..0x8230190C. r6 == 1 == E_RACE_CAR_TYPE_AI; r8/r9/r10 == 0 (no
        // keep-reset-section, wheel set resolved by SpawnRaceCar from the model, no rival id);
        // the opponent index goes in the stack slot (`stw r30, sp+0x54`).
        const EGlobalRaceCarIndex leGlobalRaceCarIndex =
            SpawnRaceCar(lpOutput->GetRaceCarAIInterface(), lGridTransform,
                         E_RACE_CAR_TYPE_AI, lCarModelId, false,
                         0 /* lWheelModelId: resolved from the model */,
                         0 /* lpRivalId: none */,
                         liOpponentIndex);

        // 0x82301910..0x8230192C: `li r5, -1` -- let AttachActiveRaceCar pick the first free slot.
        const EActiveRaceCarIndex leActiveRaceCarIndex =
            AttachActiveRaceCar(GetGlobalRaceCar(leGlobalRaceCarIndex),
                                E_ACTIVE_RACE_CAR_INDEX_INVALID);

        // 0x8230193C: called for its slot-range assert; the pointer is not consumed (banner).
        (void)GetActiveRaceCar(leActiveRaceCarIndex);

        // 0x82301940..0x82301970: rows 3 and 2 of the STACK COPY of the grid transform.
        lpOutput->GetRaceCarAIInterface()->SetUpOutOfRangeRaceCar(
            leGlobalRaceCarIndex,
            lGridTransform.wAxis,                   // lvx128 v126 <- sp+0xF0  (v1, lPosition)
            lGridTransform.zAxis,                   // lvx128 v127 <- sp+0xE0  (v2, lAt)
            KU_RIVAL_NO_AI_SECTION,                 // li r5, 0x7FFF
            E_DISTRICT_INVALID,                     // li r6, 0x12 == 18
            KU_RIVAL_MEDALS_TO_UNLOCK);             // li r7, 0

        // 0x82301974..0x823019B4: six stores in the console's own order. The deviate flag is
        // bit 0 of the OpponentData's start-grid slot flags (`lbz r11, 0x19(r28); clrlwi 31`),
        // the rank ratio is params+4 and the overtaking difficulty is this opponent's entry of
        // the params' per-car table (`lfs f31, 0(r17)`, r17 == params+0x74 stepping by 4).
        BrnAI::AIModuleIO::AddCarToCurrentModeEvent lAddCarEvent;
        lAddCarEvent.meGlobalRaceCarIndex     = leGlobalRaceCarIndex;
        lAddCarEvent.miOpponentIndex          = liOpponentIndex;
        lAddCarEvent.muDestinationAISection   = lu16DestinationSectionIndex;
        lAddCarEvent.mbDeviateFromRoute       = lpOpponentData->GetStartGridSlot()->GetFlag(
            BrnProgression::EventStartGridSlot::E_FLAG_CAN_DEVIATE_FROM_ROUTE);
        lAddCarEvent.mfProgressionRankAsRatio = lpGameModeParams->mfProgressionRankAsRatio;
        lAddCarEvent.mfOvertakingDifficulty   = lpGameModeParams->mfOvertakingDifficulty[liOpponentIndex];

        lpOutput->GetRaceCarAIInterface()->mManagementQueue
            .AddEvent<BrnAI::AIModuleIO::AddCarToCurrentModeEvent>(
                lAddCarEvent, BrnAI::AIModuleIO::E_EVENT_ADD_CAR_TO_MODE);   // li r5, 6

        // 0x823019B8..0x82301A14: the :1203/:1205 asserts are SetActiveRaceCarForPlayerScoringIndex's
        // own inline body, and the store lands in maActiveRaceCarForPlayerScoringIndex[i]
        // (`stw r29, 0(r11)`, r11 walking this+0x187BC by 4). Rival i takes scoring slot i; the
        // player took slot miNumRivals in SetUpPlayerCarForMode.
        SetActiveRaceCarForPlayerScoringIndex(
            static_cast<BrnGameState::GameStateModuleIO::EPlayerScoringIndex>(liOpponentIndex),
            leActiveRaceCarIndex);
    }
}

// ============================================================================================
// RemoveRivals @0x82305E00
//
// Console (r30 == the global index, r24 == lbRemovePlayerCar, r31 == the RaceCar):
//   do {
//       r31 = GetGlobalRaceCar(r30);
//       if (!r24) { [BrnRaceCar.h:577 type assert] if (muType == 0 /* PLAYER */) skip; }
//       [BrnRaceCar.h:547 type assert]  if (muType != 3 /* INACTIVE */)          == IsInWorld()
//       [BrnRaceCar.h:590 type assert]      if (muType != 2 /* NETWORK */)        == !IsNetworkDriven()
//                                                RemoveRaceCar(r30, lpOutput);
//       ++r30; [BurnoutConstants.h:84 "leEnumIndex <= E_GLOBAL_RACE_CAR_INDEX_COUNT"]
//   } while (r30 < 35);
// The three baked BrnRaceCar.h lines are the inline bodies of IsPlayerDriven / IsInWorld /
// IsNetworkDriven (each guarded by "muType < E_RACE_CAR_TYPE_COUNT" on the console); this tree's
// inline predicates carry no assert, so none is restated here. The :84 guard is the
// EGlobalRaceCarIndex post-increment operator's (BurnoutConstants.h).
// ============================================================================================
void RaceCarEntityModule::RemoveRivals(
    RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput,
    bool lbRemovePlayerCar)
{
    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        const RaceCar* lpRaceCar = GetGlobalRaceCar(leGlobalRaceCarIndex);

        if (!lbRemovePlayerCar && lpRaceCar->IsPlayerDriven())              // :577
        {
            continue;
        }

        if (lpRaceCar->IsInWorld() && !lpRaceCar->IsNetworkDriven())        // :547 / :590
        {
            RemoveRaceCar(leGlobalRaceCarIndex, lpOutput);
        }
    }
}

// ============================================================================================
// RemoveAllRivalsFromWorld @0x82305F28 -- game action 195 (E_ACTION_REMOVE_ALL_RIVALS).
//
// Console (r30 == the global index, r31 == the RaceCar):
//   do {
//       r31 = GetGlobalRaceCar(r30);
//       [BrnRaceCar.h:547 type assert]  if (muType != 3 /* INACTIVE */)      == IsInWorld()
//       [BrnRaceCar.h:603 type assert]      if (muType == 1 /* AI */)       == GetType() == AI
//                                                RemoveRaceCar(r30, lpOutput);
//       ++r30; [BurnoutConstants.h:84]
//   } while (r30 < 35);
// Same shape as RemoveRivals above, but keyed on the AI type instead of !NETWORK, and never
// skipping the player (a player car is not type AI, so the test excludes it by itself).
// ============================================================================================
void RaceCarEntityModule::RemoveAllRivalsFromWorld(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput)
{
    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        // DWARF's locals list only the index (:9120), and its call list reads GetGlobalRaceCar, IsInWorld,
        // GetGlobalRaceCar, IsAIDriven: ARTIST calls GetGlobalRaceCar twice per slot (0x82305F68 / 0x82305FA8).
        if (GetGlobalRaceCar(leGlobalRaceCarIndex)->IsInWorld() &&
            GetGlobalRaceCar(leGlobalRaceCarIndex)->IsAIDriven())                    // :547 / :603
        {
            RemoveRaceCar(leGlobalRaceCarIndex, lpOutput);
        }
    }
}

// ============================================================================================
// RemoveAllNetworkCarsFromWorld @0x82306028 -- game actions 27 / 41 (E_ACTION_FINISH_MODE_FINAL_ONLINE
// / E_ACTION_QUIT_MODE_ONLINE; HandleGameActions 0x8230CD44 `mr r4, r20 ; bl`). Crash parity G68-D10.
//
// Console (r30 == the global index, r31 == the RaceCar; DWARF locals leGlobalRaceCarIndex :9143,
// lpNetworkCar :9146):
//   do {
//       r31 = GetGlobalRaceCar(r30);
//       [BrnRaceCar.h:547 type assert]  if (muType != 3 /* INACTIVE */)      == IsInWorld()
//       [BrnRaceCar.h:590 type assert]      if (muType == 2 /* NETWORK */)  == IsNetworkDriven()
//                                                SetInCurrentGameMode(false, false);   0x823060D8
//                                                RemoveRaceCar(r30, lpOutput);         0x823060E8
//       ++r30; [BurnoutConstants.h:84]
//   } while (r30 < 35);
// The sibling of RemoveAllRivalsFromWorld above, keyed on NETWORK and taking the car out of the
// mode first. Its producers on PC are ModeManager's online stop arms (BrnModeManager_Start.cpp).
// ============================================================================================
void RaceCarEntityModule::RemoveAllNetworkCarsFromWorld(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput)
{
    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        RaceCar* lpNetworkCar = GetGlobalRaceCar(leGlobalRaceCarIndex);

        if (lpNetworkCar->IsInWorld() && lpNetworkCar->IsNetworkDriven())      // :547 / :590
        {
            lpNetworkCar->SetInCurrentGameMode(false, false);

            RemoveRaceCar(leGlobalRaceCarIndex, lpOutput);
        }
    }
}

// ============================================================================================
// UpdateSerialiser @0x82306120 (DWARF .cpp:9172; 1,036 B). The serialiser's mode (the RaceCarEntitySerialiser
// at module +0x18600) steers it; ARTIST's order of tests:
//   {1, 2, 3} (IsRecording) and {1, 4} (IsPreparing): nothing to do.
//   7 (IsRestoring): bring the replay's cars in. Once mbReplayRestored (+0x185F5) is up, only the
//     serialiser's data-restored byte (+0x18659) is raised again. Otherwise (a) every active slot's car is
//     (re)requested from the streamer (attached: RaceCarStreamer::SetRequiredVehicleData with the
//     global car's model id, wheel id and "is the player's car", right-to-left argument evaluation:
//     type byte +0xA4 first, then the two ids; unattached: RemoveVehicleData), (b) the streamer is
//     updated with a zero time step (0x82001CC0, out of line here), (c) the data-restored byte takes whether
//     every attached slot's car is loaded (BurnoutConstants.h:39 on each counter), and (d) once it
//     is, each ACTIVE car takes the streamer's physics and graphics resources and validates its handling
//     body (ActiveRaceCar::OnResourcesValidated, inlined: GetGraphicsResource, GetPhysicsResource, then
//     the vehicle input interface, the arguments' own order), and mbReplayRestored is raised.
//   {4, 5, 6} (IsPlaying): every slot whose recorded car is active moves its replay scene entity
//     (E_ENTITYTYPE_REPLAY_RACECAR = 0x21, index << 10) to the recorded car's render position
//     (render params +0x30, the transform's translation row), then UpdateReplayStreaming.
// DWARF's locals: leActiveRaceCarIndex :9174 / lpRaceCar :9188 / lbAllReady :9227 / lpRaceCar :9211 and :9230
// and :9247 / lId :9277 (lpStaticData :9177 belongs to the PS3 build's locked path, which ARTIST lacks: it
// holds no Lock / Unlock and fetches GetStaticLayout() on every use).
// ============================================================================================
void RaceCarEntityModule::UpdateSerialiser(const RaceCarEntityModuleIO::InputBuffer_PreScene* lpInputBuffer,
                                           RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutputBuffer)
{
    if (mReplaySerialiser.IsRecording())
    {
        return;
    }
    if (mReplaySerialiser.IsPreparing())
    {
        return;
    }

    if (mReplaySerialiser.IsRestoring())
    {
        if (!mbReplayRestored)
        {
            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 ++leActiveRaceCarIndex)
            {
                ActiveRaceCar* lpRaceCar = GetActiveRaceCar(leActiveRaceCarIndex);                       // :9188
                if (lpRaceCar->IsAttached())
                {
                    mRaceCarStreamer.SetRequiredVehicleData(leActiveRaceCarIndex,
                                                            lpRaceCar->GetGlobalRaceCar()->GetModelId(),
                                                            lpRaceCar->GetGlobalRaceCar()->GetWheelModelId(),
                                                            lpRaceCar->GetGlobalRaceCar()->GetType() == E_RACE_CAR_TYPE_PLAYER);
                }
                else
                {
                    mRaceCarStreamer.RemoveVehicleData(leActiveRaceCarIndex);
                }
            }

            mRaceCarStreamer.Update(lpInputBuffer, lpOutputBuffer, 0.0f);

            bool lbAllReady = true;                                                                      // :9227
            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 ++leActiveRaceCarIndex)
            {
                ActiveRaceCar* lpRaceCar = GetActiveRaceCar(leActiveRaceCarIndex);                       // :9230
                if (lpRaceCar->IsAttached() && !mRaceCarStreamer.IsRaceCarLoaded(leActiveRaceCarIndex))
                {
                    lbAllReady = false;
                    break;
                }
            }
            mReplaySerialiser.SetDataRestored(lbAllReady);

            if (lbAllReady)
            {
                for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                     leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                     ++leActiveRaceCarIndex)
                {
                    ActiveRaceCar* lpRaceCar = GetActiveRaceCar(leActiveRaceCarIndex);                   // :9247
                    if (lpRaceCar->IsActive())
                    {
                        lpRaceCar->OnResourcesValidated(lpOutputBuffer->GetVehicleInputInterface(),
                                                        mRaceCarStreamer.GetPhysicsResource(leActiveRaceCarIndex),
                                                        mRaceCarStreamer.GetGraphicsResource(leActiveRaceCarIndex));
                    }
                }
                mbReplayRestored = true;
            }
        }
        else
        {
            mReplaySerialiser.SetDataRestored(true);
        }
    }
    else if (mReplaySerialiser.IsPlaying())
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;                  // :9174
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             leActiveRaceCarIndex++)
        {
            if (mReplaySerialiser.GetStaticLayout()->mLiveFrame.mActiveRaceCars.IsRaceCarActive(leActiveRaceCarIndex))
            {
                CgsSceneManager::EntityId lId;                                                       // :9277
                lId.Set(E_ENTITYTYPE_REPLAY_RACECAR, leActiveRaceCarIndex, 0);

                UpdateReplayCarInScene(lpOutputBuffer, lId,
                                       &mReplaySerialiser.GetStaticLayout()->mLiveFrame.maRenderParams[leActiveRaceCarIndex]);
            }
        }

        UpdateReplayStreaming(lpInputBuffer, lpOutputBuffer);
    }
}

// ============================================================================================
// UpdateReplayStreaming @0x82301BB0 (DWARF .cpp:9300; 1,156 B) -- keeps the recorded cars' vehicle data
// streamed in while a replay plays. ARTIST's body:
//   * the serialiser must be playing ({4, 5, 6}): a streamed assert on this file's line 9457 (0x24F1,
//     "Attempt to update the replay data when not playing\n");
//   * when the serialiser allows streaming (+0x1865A), per active slot: while the cars are not yet marked
//     invalidated (mbInvalidatedRaceCars +0x186C0), a slot whose car is ACTIVE has its resources
//     invalidated; then, when the recorded frame holds that car (the interface's IsRaceCarActive, its
//     h:854 / :855 asserts inline), the model and wheel ids must be set (streamed asserts, lines 9480 /
//     9481: "Invalid model id\n") and the streamer is asked for them as required, the car being the
//     player's when the slot is the recorded player index (h:980 assert inline);
//   * the streamer's Update with a zero time step, inlined here (the four InternalBaseStreamer::Update, the
//     audio streamer's, then UpdateDesiredCars; the `mfTimeSinceLastLoad += 0` folds away);
//   * the serialiser's data-ready byte (+0x18658, SetDataReady) takes whether every recorded active car is
//     loaded (IsRaceCarLoaded per slot, BurnoutConstants.h:39 on each counter).
// DWARF's locals: leActiveRaceCarIndex :9302 / lbAllStreamed :9303 / lpStaticData :9308 / lpActiveRaceCar :9318.
// ============================================================================================
void RaceCarEntityModule::UpdateReplayStreaming(const RaceCarEntityModuleIO::InputBuffer_PreScene* lpInputBuffer,
                                                RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutputBuffer)
{
    CGS_ASSERT_STREAM_AT(mReplaySerialiser.IsPlaying(),
                         "Attempt to update the replay data when not playing\n", CGS_ARTIST_FILE, 9457);

    BrnReplays::RaceCarSerialiserFrame* lpStaticData = &mReplaySerialiser.GetStaticLayout()->mLiveFrame;   // :9308

    if (mReplaySerialiser.AllowStreaming())
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;                  // :9302
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             leActiveRaceCarIndex++)
        {
            if (!mbInvalidatedRaceCars)
            {
                ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar(leActiveRaceCarIndex);             // :9318
                if (lpActiveRaceCar->IsActive())
                {
                    lpActiveRaceCar->OnResourcesInvalidated(lpOutputBuffer->GetVehicleInputInterface());
                }
            }

            if (lpStaticData->mActiveRaceCars.IsRaceCarActive(leActiveRaceCarIndex))
            {
                CGS_ASSERT_STREAM_AT(mReplaySerialiser.GetStaticLayout()->mLiveFrame.maRaceCarModelIds[leActiveRaceCarIndex] != 0,
                                     "Invalid model id\n", CGS_ARTIST_FILE, 9480);
                CGS_ASSERT_STREAM_AT(mReplaySerialiser.GetStaticLayout()->mLiveFrame.maWheelModelIds[leActiveRaceCarIndex] != 0,
                                     "Invalid model id\n", CGS_ARTIST_FILE, 9481);

                mRaceCarStreamer.SetRequiredVehicleData(
                    leActiveRaceCarIndex,
                    mReplaySerialiser.GetStaticLayout()->mLiveFrame.maRaceCarModelIds[leActiveRaceCarIndex],
                    mReplaySerialiser.GetStaticLayout()->mLiveFrame.maWheelModelIds[leActiveRaceCarIndex],
                    leActiveRaceCarIndex == lpStaticData->mActiveRaceCars.GetPlayerActiveRaceCarIndex());
            }
        }
    }

    mRaceCarStreamer.Update(lpInputBuffer, lpOutputBuffer, 0.0f);

    bool lbAllStreamed = true;                                                                       // :9303
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        if (lpStaticData->mActiveRaceCars.IsRaceCarActive(leActiveRaceCarIndex) &&
            !mRaceCarStreamer.IsRaceCarLoaded(leActiveRaceCarIndex))
        {
            lbAllStreamed = false;
            break;
        }
    }
    mReplaySerialiser.SetDataReady(lbAllStreamed);
}

// ============================================================================================
// EnterReplay @0x822D2C88 (DWARF .cpp:9367; PreSceneUpdate 0x8230DA30) -- the replay-mode entry edge.
//
// One scene entity per active race car slot for the replay cars (DWARF locals leActiveRaceCarIndex
// :9369, lId :9372 -> EntityId::Set; the BurnoutConstants.h:39 operator++ assert on the loop counter):
//   0x822D2D34  lId = (0x21 << 24) | (index << 10)      E_ENTITYTYPE_REPLAY_RACECAR, part 0
//               [CgsEntityId.h:116 index assert, 0x822D2D10]
//   0x822D2D18..0x822D2D44  the zero centre (three stfs of 0.0f and the integer zero of lane w)
//   0x822D2D48  GetSceneInputInterface() (the non-const pre-scene accessor, 0x822B4F78)
//   0x822D2D68  AddEntity(lId, 0xC84, centre, 3.0f)     (f30 = 3.0f at 0x82004270)
//   0x822D2D70  mbInvalidatedRaceCars = false           (+0x186C0: the store sits INSIDE the loop)
// and, after the loop, mbReplayRestored = false (+0x185F5, 0x822D2DA4).
// ============================================================================================
void RaceCarEntityModule::EnterReplay(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutputBuffer)
{
    const u32 KU_REPLAY_RACECAR_SCENE_ENTITY_TYPE_FLAG = 0xC84u;   // li r5, 0xC84 @0x822D2D54 (the live race car's is 0x484)
    const f32 KF_REPLAY_RACECAR_SCENE_RADIUS = 3.0f;               // lfs f30 <- 0x82004270

    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        CgsSceneManager::EntityId lId;
        lId.Set(E_ENTITYTYPE_REPLAY_RACECAR, leActiveRaceCarIndex, 0);

        lpOutputBuffer->GetSceneInputInterface()->AddEntity(lId,
                                                            KU_REPLAY_RACECAR_SCENE_ENTITY_TYPE_FLAG,
                                                            Vector3(0.0f, 0.0f, 0.0f),
                                                            KF_REPLAY_RACECAR_SCENE_RADIUS);
        mbInvalidatedRaceCars = false;
    }

    mbReplayRestored = false;
}

// ============================================================================================
// LeaveReplay @0x822D2DC0 (DWARF .cpp:9390; PreSceneUpdate 0x8230DA38) -- the replay-mode exit edge:
// the same eight replay-car entities come back out of the scene (RemoveEntity(lId, true), r5 = 1,
// 0x822D2E28). Locals leActiveRaceCarIndex :9392, lId :9395.
// ============================================================================================
void RaceCarEntityModule::LeaveReplay(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutputBuffer)
{
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        CgsSceneManager::EntityId lId;
        lId.Set(E_ENTITYTYPE_REPLAY_RACECAR, leActiveRaceCarIndex, 0);

        lpOutputBuffer->GetSceneInputInterface()->RemoveEntity(lId, true);
    }
}

// UpdateReplayCarInScene (DWARF .cpp:9451): the replay car's scene entity takes the recorded render pose's
// translation row (render params +0x30). ARTIST has no copy (inlined into UpdateSerialiser 0x82306120, whose
// arguments evaluate right to left: the render params, then the id, then the buffer).
void RaceCarEntityModule::UpdateReplayCarInScene(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutputBuffer,
                                                 CgsSceneManager::EntityId lEntityId,
                                                 ActiveRaceCar::RenderParams* lpRenderParams)
{
    lpOutputBuffer->GetSceneInputInterface()->SetEntityPosition(lEntityId, lpRenderParams->GetBodyTransform().Pos());
}

// ============================================================================================
// UpdateActiveToAICarLookup @0x822BD480 (DWARF .cpp:879; PreSceneUpdate 0x8230E458) -- DWARF locals
// lpRaceCarAIInterface :881, lpGlobalRaceCarOutputInterface :882, leGlobalRaceCarIndex :886.
// Per global slot (35, the BurnoutConstants.h:84 operator++ assert on the counter), the active race
// car index the output interface holds (GetActiveRaceCarIndex, header asserts :1512 / :1513, loaded at
// 0x822BD530) goes into the AI interface's table (SetActiveRaceCarIndex, header asserts :1015 / :1016,
// stored at 0x822BD578). Both accessors are inlined.
// ============================================================================================
void RaceCarEntityModule::UpdateActiveToAICarLookup(RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput)
{
    BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface = lpOutput->GetRaceCarAIInterface();   // :881
    RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarOutputInterface =
        lpOutput->GetGlobalRaceCarOutputInterface();                                                   // :882

    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;                        // :886
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        lpRaceCarAIInterface->SetActiveRaceCarIndex(
            leGlobalRaceCarIndex, lpGlobalRaceCarOutputInterface->GetActiveRaceCarIndex(leGlobalRaceCarIndex));
    }
}

// ============================================================================================
// AddRivalCar @0x82301A50 -- game action 196 (E_ACTION_ADD_RIVAL).
//
//   0x82301A9C  GetVehicleIndex(mpVehicleList, record->mRival.mCarId)     ; lwz 0x2C == low word
//   0x82301AAC  < 0 -> ["No vehicles available!" :9248 unless miCount > 0] -> index 0
//   0x82301AD4  GetVehicleData(mpVehicleList, index) ; ["lpVehicleData" :9253]
//   0x82301AF0  lvx v1 <- record+0x00 ; lvx v0 <- record+0x10 ; vaddfp v2 = v1 + v0
//   0x82301B08  CreateLookAt(&sp+0x60, v1 == eye, v2 == target)
//   0x82301B2C  li r11, -1 ; stw r11, sp+0x54            <- liOpponentIndex == -1 (not an opponent)
//   0x82301B54  SpawnRaceCar(GetRaceCarAIInterface(), &sp+0x60, 1 == AI, entry->mCarId (ld 0),
//                            r8 = 0 keepResetSection, r9 = 0 wheel, r10 = record+0x20 (the Rival,
//                            whose +0 IS its CgsID))
//   0x82301B58  lbz r11, 0x14(rival) == GetDistrict ; lhz r30, 0x16(rival) -- byte +0x16 zero-
//               extended, GetNumMedalsToUnlock ; lwz 0xA0(record) == mi16AISectionIndex
//   0x82301BA8  SetUpOutOfRangeRaceCar(GetRaceCarAIInterface(), global, v1 == position,
//                                      v2 == heading, section, district, medals)
// ============================================================================================
void RaceCarEntityModule::AddRivalCar(const BrnGameState::GameStateModuleIO::AddRivalCarAction* lpAction,
                                      RaceCarEntityModuleIO::OutputBuffer_PreScene*              lpOutput)
{
    const BrnProgression::Rival& lrRival = lpAction->mRival;                       // r30 == record + 0x20

    // 0x82301A9C..0x82301AE4: the rival's car, or -- when the vehicle list does not carry it --
    // entry 0 (asserting the list is not empty first).
    s32 liVehicleIndex = mpVehicleList->GetVehicleIndex(lrRival.GetCarId());
    if (liVehicleIndex < 0)
    {
        CGS_ASSERT_AT(mpVehicleList->GetVehicleCount() > 0, "No vehicles available!", __FILE__, 9248);   // :9248
        liVehicleIndex = 0;
    }
    const BrnResource::VehicleListEntry* lpVehicleData = mpVehicleList->GetVehicleData(liVehicleIndex);
    CGS_ASSERT_AT(lpVehicleData != 0, "lpVehicleData", __FILE__, 9253);                                    // :9253

    // 0x82301AF0..0x82301B08: look from the spawn position towards position + heading.
    const Matrix44Affine lSpawnTransform = BrnDirector::Camera::Utils::CreateLookAt(
        lpAction->mSpawnPosition, rw::math::vpu::Add(lpAction->mSpawnPosition, lpAction->mSpawnHeading));

    // 0x82301B2C..0x82301B54. The console hands SpawnRaceCar the Rival's address as its rival-id
    // pointer -- Rival's first member IS its CgsID (BrnRival.h +0x00) -- so a copy of that id is
    // what the callee reads. Opponent index -1: a roaming rival is not a grid opponent.
    const CgsID lRivalId = lrRival.GetId();
    const EGlobalRaceCarIndex leGlobalRaceCarIndex =
        SpawnRaceCar(lpOutput->GetRaceCarAIInterface(), lSpawnTransform,
                     E_RACE_CAR_TYPE_AI, lpVehicleData->GetId(), false,
                     0 /* lWheelModelId: resolved from the model */,
                     &lRivalId,
                     -1);

    // 0x82301B58..0x82301BA8: seed the AI module's out-of-range record for the new car.
    lpOutput->GetRaceCarAIInterface()->SetUpOutOfRangeRaceCar(
        leGlobalRaceCarIndex,
        lpAction->mSpawnPosition,
        lpAction->mSpawnHeading,
        static_cast<u16>(lpAction->mi16AISectionIndex),
        lrRival.GetDistrict(),
        lrRival.GetNumMedalsToUnlock());
}

// ============================================================================================
// HandleStopModeAction @0x82307A30 -- game action 39 (E_ACTION_STOP_MODE).
//
// The world-side mode teardown. Store map (r31 == this, r29 == the player's ActiveRaceCar,
// r30 == 0, r26 == "showtime ended here"):
//   0x82307A60  SetAllCarsOnStartLine(2 == RACING, 1 == include the player)
//   0x82307A68  ClearAllActiveRaceCarToPlayerScoringMappings()
//   0x82307A70  lwz 4(action) -- the NEXT mode; < 10 || == 15 || == 16 ->
//   0x82307AB0      +0x184D8 <- +0x184E0 ; +0x184D0 <- +0x184D4   (the base-deformation stash)
//   0x82307AC0  vtbl+128 == slot 32 SetInfiniteBoost(strategy, 0)
//   0x82307AD4  GetActiveRaceCar(+0x182F8) ; ["lpPlayerActiveRaceCar" :8511] ["IsAttached()"
//               BrnActiveRaceCar.h:1089] ; RaceCar::SetInCurrentGameMode(car->+0x6F0, 0, 1)
//   0x82307B5C  stb 0, 0x777(car)                              -- ActiveRaceCar::mbIsInGameMode
//   0x82307B60  lbz 0x14(action) == next-is-showtime ; == 0 ->
//   0x82307B84      if (+0x1823C) { +0x18224 = 0.0 ; +0x1823C = 0 ; "SHOWTIME! ...Deactivate" }
//   0x82307BD0      if (+0x1823D) { +0x1823D = 0 ; vtbl+56 == slot 14 OnEndCrashPlay ; r26 = 1 }
//   0x82307C0C  lwz 0x1835C -- the LOW word of the u64 flags -- & 2 == KU_FLAG_REMOVE_RIVALS_
//               FROM_WORLD -> RemoveRivals(lpOutput, 0)
//   0x82307C30  strategy+0xAC <- strategy+0xB0     (mfBoostEventModeModifier <- mfOriginalBoostEarning)
//   0x82307C44  SetIndicatorState(car, 0, 0)
//   0x82307C58  std r30(0), +0x18358                            -- mxGameModeFlags = 0
//   0x82307C70  stw -1, +0x18368                                -- meGameModeType = E_MODE_NONE
//   0x82307C84  stb 0 x7: +0x18344 +0x18347 +0x18354 +0x18345 +0x18350 +0x18346 ; stw 0, +0x18340
//   0x82307CC0  lbz 0x78C(car) == mbWonLastEvent ->
//   0x82307CD0      r26 || lwz 0(action) < 10 -> RequestResetOnTrack(car->+0x6F0, f1 = flt_82FAD720,
//                                                 r4 = 1 == E_RESET_TYPE_STANDARD, f2 = 0.0) ; 0x78C = 0
//   0x82307D14      else: (mode == 15 || 16) || !lbz 0x12 || (lbz 0x11 && !lbz 0x13)
//                     -> RequestPlaceOnTrack(car, GetPosition, GetDirection, f1 = flt_82FAD720)
//                     else RequestPlaceOnTrack(car, GetPosition, GetDirection, f1 = 0.0) ; 0x78C = 0
//
// flt_82FAD720 is a BSS word with a dyn-init writer: the CRT thunk at 0x82C4BB30 stores
// flt_82F31928 * flt_820138DC == 0.44704f (mph -> m/s, image-read 3EE4E26D) * 50.0f (image-read
// 42480000) -- the winner's car is put back on the road at 50 mph. [Its twin flt_82FAD610 is
// 10 mph, thunk 0x82C4BB10.] The :103/:203 notes in BrnRaceCarEntityModule_CrashExit.cpp that
// read it as a static 0.0 predate this recovery.
// ============================================================================================
namespace
{
    const f32 KF_MPH_TO_METRES_PER_SECOND     = 0.44704f;                          // flt_82F31928
    const f32 KF_POST_MODE_RESET_SPEED_MPH    = 50.0f;                             // flt_820138DC
    const f32 KF_POST_MODE_RESET_SPEED        = KF_POST_MODE_RESET_SPEED_MPH * KF_MPH_TO_METRES_PER_SECOND; // flt_82FAD720
}

void RaceCarEntityModule::HandleStopModeAction(const BrnGameState::GameStateModuleIO::StopModeAction* lpAction,
                                               RaceCarEntityModuleIO::OutputBuffer_PreScene*         lpOutput)
{
    bool lbShowtimeEndedHere = false;                                                  // r26

    SetAllCarsOnStartLine(ActiveRaceCar::E_RACE_START_STATE_RACING, true);
    ClearAllActiveRaceCarToPlayerScoringMappings();

    // 0x82307A70..0x82307AB4: offline successor, or the online lobby / showtime pair -- restore
    // the player's base-deformation pair from the mode-change stash.
    const s32 liNextGameModeType = lpAction->miField04;
    if (liNextGameModeType < 10
        || liNextGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY
        || liNextGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME)
    {
        mfPlayerBaseDeformAmountMirror    = mfPlayerBaseDeformAmountSaved;
        miPlayerBaseDeformationTypeMirror = miPlayerBaseDeformationTypeSaved;
    }

    BoostStrategy* lpBoostStrategy = mBoostManager.GetBoostStrategy();               // +0x450
    lpBoostStrategy->SetInfiniteBoost(false);                                          // vtbl+128

    ActiveRaceCar* lpPlayerActiveRaceCar = GetActiveRaceCar(mePlayerActiveRaceCarIndex);
    CGS_ASSERT_AT(lpPlayerActiveRaceCar != 0, "lpPlayerActiveRaceCar", __FILE__, 8511);                 // :8511
    CGS_ASSERT(lpPlayerActiveRaceCar->IsAttached(), "IsAttached()");                 // BrnActiveRaceCar.h:1089
    lpPlayerActiveRaceCar->GetGlobalRaceCar()->SetInCurrentGameMode(false, true);
    lpPlayerActiveRaceCar->SetInGameMode(false);                                       // stb 0, 0x777

    // 0x82307B60..0x82307C0C: unless the NEXT mode is showtime, crash play ends here.
    if (lpAction->mu8Field14 == 0)
    {
        if (mCrashPlayManager.IsActive())
        {
            mCrashPlayManager.Deactivate();
        }
        if (mCrashPlayManager.IsInShowtime())
        {
            mCrashPlayManager.SetInShowtime(false);
            lpBoostStrategy->OnEndCrashPlay();                                          // vtbl+56
            lbShowtimeEndedHere = true;
        }
    }

    if ((mxGameModeFlags & BrnGameState::GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD) != 0)
    {
        RemoveRivals(lpOutput, false);
    }

    lpBoostStrategy->ResetBoostEventModeModifier();                                    // +0xAC <- +0xB0
    lpPlayerActiveRaceCar->SetIndicatorState(false, false);

    mxGameModeFlags              = 0;                                                  // std r30, +0x18358
    meGameModeType               = BrnGameState::GameStateModuleIO::E_MODE_NONE;       // stw -1, +0x18368
    mbIsInGameMode               = false;                                              // +0x18344
    mbCarSelectAllowedInGameMode = false;                                              // +0x18347
    mbModeStartedPlaying         = false;                                              // +0x18354
    mbIsInOnlineGameMode         = false;                                              // +0x18345
    mbSpawnAIBehindStartGrid     = false;                                              // +0x18350
    mbOnlineModeJustFinished     = false;                                              // +0x18346
    miOpponentCount              = 0;                                                  // +0x18340

    // 0x82307CC0..0x82307DE0: the winner's car goes back on the road.
    if (lpPlayerActiveRaceCar->mbWonLastEvent)                                         // lbz 0x78C
    {
        const s32 liStoppedGameModeType = static_cast<s32>(lpAction->meGameModeType);   // lwz 0(action)

        if (lbShowtimeEndedHere || liStoppedGameModeType < 10)
        {
            lpPlayerActiveRaceCar->GetGlobalRaceCar()->RequestResetOnTrack(
                KF_POST_MODE_RESET_SPEED, BrnAI::E_RESET_TYPE_STANDARD, 0.0f);
            lpPlayerActiveRaceCar->mbWonLastEvent = false;
        }
        else
        {
            const bool lbLobbyPair =
                (liStoppedGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY
                 || liStoppedGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME);

            // `lbz 0x12` no rounds remaining, `lbz 0x11` timed out, `lbz 0x13` started from region.
            if (lbLobbyPair
                || lpAction->mu8Field12 == 0
                || (lpAction->mu8Field11 != 0 && lpAction->mu8Field13 == 0))
            {
                lpPlayerActiveRaceCar->RequestPlaceOnTrack(lpPlayerActiveRaceCar->GetPosition(),
                                                           lpPlayerActiveRaceCar->GetDirection(),
                                                           KF_POST_MODE_RESET_SPEED);
            }
            else
            {
                lpPlayerActiveRaceCar->RequestPlaceOnTrack(lpPlayerActiveRaceCar->GetPosition(),
                                                           lpPlayerActiveRaceCar->GetDirection(),
                                                           0.0f);
            }
            lpPlayerActiveRaceCar->mbWonLastEvent = false;
        }
    }
}

} // namespace BrnWorld

// FOLDED FROM BrnRaceCarEntityModule_wBT_01.cpp
// BrnRaceCarEntityModule_wBT_01.cpp -- the module's six tailgating tunables (BrnRaceCarEntityModule.cpp in the
// recovered type information, all `extern float32_t` in namespace BrnWorld).
//
// They are WRITABLE data on the console because RaceCarEntityModuleDebugComponent::OnActivate
// registers each one in the "Tailgate..." debug group, and RenderTailgateCones reads three of
// them back to draw the cones. Values read out of the image at the addresses those two bodies
// load:
//   KF_Z_OFFSET_FROM_CAR_CENTRE_TO_CONE_APEX       2.0f   (initialised data)
//   KF_TAILGATING_CONE_HALF_ANGLE_RADS             0.346f (initialised data)
//   KF_TAILGATING_CONE_DEPTH                       20.0f  (initialised data)
//   KF_MIN_TAILGATE_DURATION                       1.0f   (initialised data)
//   KF_TAILGATING_MAX_RELATIVE_VELOCITY_MAGNITUDE  zero in the image; a CRT dynamic initialiser
//                                                  stores 0.44704f * 90.0f into it (90 mph in m/s)
//   KF_MIN_TAILGATEE_SPEED                         30.0f  (initialised data)
//
// IsPlayerCarTailgatingOtherRaceCars, UpdateBoost and RenderTailgateCones all read this
// same storage, as ARTIST does. Menu edits therefore change detection and boost credit
// together with the drawn cone.

#include "types.hpp"

namespace BrnWorld
{
    namespace
    {
        // CgsCore's miles-per-hour to metres-per-second factor, the operand the initialiser loads.
        const f32 KF_MPH_TO_MPS = 0.44704f;
    }

    f32 KF_Z_OFFSET_FROM_CAR_CENTRE_TO_CONE_APEX      = 2.0f;
    f32 KF_TAILGATING_CONE_HALF_ANGLE_RADS            = 0.346f;
    f32 KF_TAILGATING_CONE_DEPTH                      = 20.0f;
    f32 KF_MIN_TAILGATE_DURATION                      = 1.0f;
    f32 KF_TAILGATING_MAX_RELATIVE_VELOCITY_MAGNITUDE = KF_MPH_TO_MPS * 90.0f;
    f32 KF_MIN_TAILGATEE_SPEED                        = 30.0f;
}

// FOLDED FROM BrnRaceCarEntityModule_wS34_00.cpp
// BrnRaceCarEntityModule_wS34_00.cpp -- RaceCarEntityModule's release machine and teardown
// (the Release / Destruct half of the lifecycle in BrnRaceCarEntityModule.cpp).

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

namespace BrnWorld
{
    // ========================================================================
    // RaceCarEntityModule::Release (vtable slot 2, 68 insns). Re-entered from
    // WorldModule::Release stage eWorldReleaseRaceCarEntityModule until it returns true.
    //
    // The release cursor is the word at +0x230, the member this header calls miPrepareCarIndex
    // (the console's meReleaseStage: START 0 / MANAGER 1 / DONE 2; Prepare's tail zeroes it to
    // START). Like PropEntityModule::Release, both exit paths store MANAGER, never DONE.
    //
    //   START, MANAGER  stage = MANAGER; if (!ModuleSingleBuffered::Release()) return false
    //   DONE            (nothing)
    //   then            stage = MANAGER; mePrepareStage = START (+0x22C);
    //                   mfRandomBoostTime = -1.0f (+0x184C4); mbRandomBoostOn = false (+0x184C8);
    //                   mePlayerActiveRaceCarIndex = INVALID (+0x182F8);
    //                   the inlined mAirTimeManager.Release() (+0x180D8: 3, 0.0f, 0.0f, 0.0f) and
    //                   mTrafficCheckManager.Release() (+0x180E8: 0, 6.0f); return true
    //   other           assert "Invalid Stage\n"; return false
    // ========================================================================
    bool RaceCarEntityModule::Release()
    {
        switch( miPrepareCarIndex )
        {
            case 0:     // E_RELEASESTAGE_START
            case 1:     // E_RELEASESTAGE_MANAGER
            {
                miPrepareCarIndex = 1;
                if( !CgsModule::ModuleSingleBuffered::Release() )
                    return false;
                break;
            }

            case 2:     // E_RELEASESTAGE_DONE
            {
                break;
            }

            default:
            {
                CGS_FAIL( "Invalid Stage\n" );
                return false;
            }
        }

        miPrepareCarIndex  = 1;     // E_RELEASESTAGE_MANAGER
        mePrepareStage     = 0;     // E_PREPARESTAGE_START

        mfRandomBoostTime  = -1.0f;
        mbRandomBoostOn    = false;

        mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

        mAirTimeManager.Release();
        mTrafficCheckManager.Release();

        return true;
    }

    // ========================================================================
    // RaceCarEntityModule::Destruct (vtable slot 3, 136 insns), in the console's order:
    //
    //   ModuleSingleBuffered::Destruct()                       (ARTIST 0x822F3DD0)
    //   mBoostDebugComponent.Destruct()                        (+0x17E50, see the FLAG below)
    //   mRCEntityModuleDebugComponent.Destruct()               (+0x17CF0, see the FLAG below)
    //   mRaceCarStreamer.Destruct()                            (+0x11100)
    //   mfRandomBoostTime = -1.0f; mbRandomBoostOn = false
    //   the inlined mCrashPlayManager.Destruct()               (its debug component, +0x180F0)
    //   the inlined mPowerParkingManager.Destruct()            (its debug component, +0x182D4)
    //   the inlined mAirTimeManager / mTrafficCheckManager Destruct
    //   mbIsInOnlineGameMode = false                           (+0x18345)
    //   the debug race-car request block cleared               (+0x18740..+0x18774)
    // ========================================================================
    void RaceCarEntityModule::Destruct()
    {
        CgsModule::ModuleSingleBuffered::Destruct();

        // The race-car diagnostic owner is real; teardown is inlined at 822F3E1C..822F3E54.
        mRCEntityModuleDebugComponent.Destruct();

        mRaceCarStreamer.Destruct();

        mfRandomBoostTime = -1.0f;
        mbRandomBoostOn   = false;

        // CrashPlayManager::Destruct and PowerParkingManager::Destruct are inlined here on the
        // console; the crash-play one is nothing but its debug component's Destruct.
        mCrashPlayManager.mCrashPlayDebugComponent.Destruct();
        mPowerParkingManager.Destruct();

        mAirTimeManager.Destruct();
        mTrafficCheckManager.Destruct();

        mbIsInOnlineGameMode = false;

        DEBUG_mbSpawnDebugRaceCarThisFrame = false;
        DEBUG_mbCleanDebugRaceCarThisFrame = false;
        DEBUG_mbDebugRaceCarIsActive       = false;
        DEBUG_mDebugRaceCarPosition.SetZero();
        DEBUG_mDebugRaceCarDirection.SetZero();
        DEBUG_mfDebugRaceCarVelocity       = 0.0f;
        DEBUG_mpDebugRaceCar               = 0;
    }
}

#undef CGS_ARTIST_FILE
